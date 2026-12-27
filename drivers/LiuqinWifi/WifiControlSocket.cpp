/* SPDX-License-Identifier: BSD-2-Clause-Patent */
// The control socket between the wireless stack in the kernel and the supplicant in user space (scripts/build-wifi-userspace.py), which
// does all password handshakes. A system control that only root may open; the messages are Ath12kWifi's (nw_control.h) and go to and
// from the Wi-Fi thread through its queue. From UniXNU-sheng's package/WifiProbe.cpp.
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <sys/kern_control.h>
#include <sys/kern_control_private.h>
#include <sys/kpi_mbuf.h>
#include <sys/errno.h>
#include "nw_control_endpoint.h"

extern "C" void sheng_wifi_wake(void);
extern "C" int liuqin_wifi_control_start(void);
extern "C" void liuqin_wifi_control_check(void);
extern "C" void native_wifi_logf(int level, const char *fmt, ...) __printflike(2, 3);

namespace {
struct ControlClient {uint64_t session; uint32_t unit;};
kern_ctl_ref gControlRef;
IOLock *gControlLock;
ControlClient *gControlClient;
bool gControlRetry;
errno_t controlError(int status) {
    switch (status) {
        case NW_CONTROL_OK: return 0;
        case NW_CONTROL_INVALID: return EINVAL;
        case NW_CONTROL_BUSY: return EWOULDBLOCK;
        case NW_CONTROL_NOT_READY: return ENXIO;
        case NW_CONTROL_AUTH_FAILED: return EACCES;
        case NW_CONTROL_TIMED_OUT: return ETIMEDOUT;
        case NW_CONTROL_UNSUPPORTED: return EOPNOTSUPP;
        case NW_CONTROL_NO_MEMORY: return ENOBUFS;
        case NW_CONTROL_NOT_FOUND: return ENOENT;
        case NW_CONTROL_STALE: return ESTALE;
        default: return EIO;
    }
}
errno_t controlConnect(kern_ctl_ref, sockaddr_ctl *address, void **information) {
    auto *owner = static_cast<ControlClient *>(IOMalloc(sizeof(ControlClient)));
    if (!owner) return ENOMEM;
    const int status = nw_wifi_control_attach(&owner->session);
    if (status) {IOFree(owner, sizeof(*owner)); return controlError(status);}
    owner->unit = address->sc_unit;
    IOLockLock(gControlLock); gControlClient = owner; IOLockUnlock(gControlLock);
    *information = owner; return 0;
}
errno_t controlDisconnect(kern_ctl_ref, uint32_t, void *information) {
    // XNU invokes disconnect after a failed connect, with no client context.
    if (!information) return 0;
    auto *owner = static_cast<ControlClient *>(information);
    nw_wifi_control_detach(owner->session);
    IOLockLock(gControlLock); if (gControlClient == owner) gControlClient = nullptr; IOLockUnlock(gControlLock);
    IOFree(owner, sizeof(*owner)); return 0;
}
int controlReadMbuf(void *source, void *destination, size_t length) {
    return mbuf_copydata(static_cast<mbuf_t>(source), 0, length, destination);
}
errno_t controlReceive(kern_ctl_ref, uint32_t, void *information, mbuf_t packet, int) {
    auto *owner = static_cast<ControlClient *>(information);
    const int status = nw_wifi_control_receive(owner->session, mbuf_pkthdr_len(packet), controlReadMbuf, packet);
    mbuf_freem(packet); return controlError(status);
}
void controlReceived(kern_ctl_ref, uint32_t, void *information, int) {
    nw_wifi_control_writable(static_cast<ControlClient *>(information)->session);
}
errno_t controlGetOption(kern_ctl_ref, uint32_t, void *information, int option, void *bytes, size_t *length) {
    if (option != NW_CONTROL_GET_SESSION) return ENOPROTOOPT;
    if (!length) return EINVAL;
    if (!bytes || *length < sizeof(uint64_t)) {*length = sizeof(uint64_t); return EMSGSIZE;}
    const uint64_t session = static_cast<ControlClient *>(information)->session;
    memcpy(bytes, &session, sizeof(session)); *length = sizeof(session); return 0;
}
int controlSend(void *, uint64_t session, const void *bytes, size_t length) {
    IOLockLock(gControlLock);
    const bool active = gControlClient && gControlClient->session == session;
    const uint32_t unit = active ? gControlClient->unit : 0;
    IOLockUnlock(gControlLock);
    if (!active) return NW_CONTROL_SEND_CLOSED;
    // No adapter lock is held while the socket layer takes its own locks.
    const errno_t result = ctl_enqueuedata(gControlRef, unit, const_cast<void *>(bytes), length, CTL_DATA_EOR);
    if (!result) return NW_CONTROL_SEND_OK;
    if (result == ENOBUFS || result == EWOULDBLOCK) return NW_CONTROL_SEND_AGAIN;
    // No network buffer free at this moment, not a dead socket. Nobody calls when there is one: liuqin_wifi_control_check() tries again.
    if (result == ENOMEM) {__atomic_store_n(&gControlRetry, true, __ATOMIC_RELEASE); return NW_CONTROL_SEND_AGAIN;}
    native_wifi_logf(4, "wifi: the supplicant's socket refused %lu bytes: %d", static_cast<unsigned long>(length), result);
    return NW_CONTROL_SEND_CLOSED;
}
void controlWake(void *) {sheng_wifi_wake();}
}  // namespace

// Once, after nw_wifi_set_platform and before nw_wifi_start.
extern "C" int liuqin_wifi_control_start(void) {
    if (gControlRef) return 0;
    if (!gControlLock) gControlLock = IOLockAlloc();
    if (!gControlLock) return ENOMEM;
    kern_ctl_reg registration{};
    snprintf(registration.ctl_name, sizeof(registration.ctl_name), "%s", NW_CONTROL_NAME);
    registration.ctl_flags = CTL_FLAG_PRIVILEGED | CTL_FLAG_REG_EXTENDED;
    registration.ctl_sendsize = 256 * 1024; registration.ctl_recvsize = 512 * 1024;
    registration.ctl_connect = controlConnect; registration.ctl_disconnect = controlDisconnect;
    registration.ctl_send = controlReceive; registration.ctl_getopt = controlGetOption; registration.ctl_rcvd = controlReceived;
    const errno_t result = ctl_register(&registration, &gControlRef);
    if (result) return result;
    const nw_control_transport transport{nullptr, controlSend, controlWake};
    const int status = nw_wifi_control_transport_set(&transport);
    if (status) {ctl_deregister(gControlRef); gControlRef = nullptr; return controlError(status);}
    return 0;
}

// From the Wi-Fi thread, about once a second. When nw_control.c ends a session of its own accord, the program at the other end has no way
// to know: it waits for ever, and nobody can join a network (start 30). A message that is none makes it stop (nw_control_client.c);
// launchd starts it again, with a new session.
extern "C" void liuqin_wifi_control_check(void) {
    if (!gControlRef) return;
    nw_control_stats stats{}; nw_wifi_control_stats_get(&stats);
    static uint64_t told;   // the session whose program has been told; one that has no room for it is told the next time
    IOLockLock(gControlLock);
    const uint64_t session = gControlClient ? gControlClient->session : 0;
    const uint32_t unit = gControlClient ? gControlClient->unit : 0;
    IOLockUnlock(gControlLock);
    if (session && session != stats.active_session && session != told) {
        uint8_t none = 0;
        const errno_t result = ctl_enqueuedata(gControlRef, unit, &none, sizeof(none), CTL_DATA_EOR);
        if (!result) told = session;
        native_wifi_logf(4, "wifi: the supplicant's session was ended: %llu messages found no room, %llu waited, %u wait now; told it: %d",
                         stats.tx_full, stats.send_retries, stats.tx_items, result);
    }
    if (__atomic_exchange_n(&gControlRetry, false, __ATOMIC_ACQ_REL)) nw_wifi_control_writable(stats.active_session);
}
