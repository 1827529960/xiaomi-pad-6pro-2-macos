/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* What UsbLog.c does with its port: sends the kernel message buffer from its oldest byte, then what is added to it, then the panic
 * screen's text, and takes one command. No kernel headers, so package/tests/usb_log_host.c runs it on a computer. */
#ifndef LIUQIN_USB_LOG_SESSION_H
#define LIUQIN_USB_LOG_SESSION_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "usb/Dwc3.h"

/* The leading fields of struct msgbuf (bsd/sys/msgbuf.h), as BootLog.c reads them. */
struct usb_log_messages {int magic, size, next, read; char *bytes;};

struct usb_log {
    struct dwc3 *port;
    struct usb_log_messages **messages;     /* msgbufp */
    const char *panic_text;                 /* NUL-terminated, or NULL without a panic screen */
    size_t panic_room;
    int (*restart)(char *text, unsigned room);   /* into the bootloader; comes back only when refused, with the reason in text */
    const char *bytes;                      /* the buffer the position belongs to: the kernel may replace it by a larger one */
    int size, at, backlog;                  /* backlog: bytes still to read of the round the buffer held when the port opened */
    int open;
    size_t panic_bytes;
    unsigned panic_polls;
    char line[32];
    unsigned line_bytes, line_too_long;
    uint32_t errors, opened;
};

enum {UsbLogPanicPolls = 50, UsbLogChunk = 512};

/* Copies up to `room` message bytes and returns how many. Bytes that were never written are NUL: skipped. */
static inline size_t usb_log_read(struct usb_log *s, char *out, size_t room) {
    const volatile struct usb_log_messages *m = *s->messages;
    const char *bytes = m ? m->bytes : NULL;
    const int size = m ? m->size : 0, next = m ? m->next : 0;
    size_t n = 0;
    if (!bytes || size <= 0 || next < 0 || next >= size) return 0;
    if (s->bytes != bytes || s->size != size) {s->bytes = bytes; s->size = size; s->at = next; s->backlog = size;}
    while (n < room && (s->backlog || s->at != next)) {
        const char c = ((const volatile char *)bytes)[s->at];
        s->at = s->at + 1 == size ? 0 : s->at + 1;
        if (s->backlog) --s->backlog;
        if (c) out[n++] = c;
    }
    return n;
}

static inline size_t usb_log_room(const struct usb_log *s) {return DWC3_TX_BYTES - dwc3_queued(s->port);}
static inline void usb_log_say(struct usb_log *s, const char *text) {(void)dwc3_queue(s->port, text, strlen(text));}

/* The panic screen writes its text while it draws: whole once it has stopped growing. Sent once each time the port opens. */
static inline void usb_log_panic(struct usb_log *s) {
    if (!s->panic_text || s->panic_polls > UsbLogPanicPolls) return;
    const size_t bytes = strnlen(s->panic_text, s->panic_room);
    if (!bytes) return;
    if (bytes != s->panic_bytes) {s->panic_bytes = bytes; s->panic_polls = 0; return;}
    if (s->panic_polls < UsbLogPanicPolls) {++s->panic_polls; return;}
    if (usb_log_room(s) < bytes + 32) return;
    usb_log_say(s, "\n[panic] ");
    (void)dwc3_queue(s->port, s->panic_text, bytes);
    usb_log_say(s, "\n[panic end]\n");
    ++s->panic_polls;
}

static inline void usb_log_command(struct usb_log *s) {
    char refused[160] = "";
    if (s->line_too_long || strcmp(s->line, "fastboot") || !s->restart) {
        usb_log_say(s, "\n[usb log] the only command is: fastboot\n");
        return;
    }
    s->restart(refused, sizeof refused);
    refused[sizeof refused - 1] = 0;
    usb_log_say(s, "\n[usb log] ");
    usb_log_say(s, refused);
    usb_log_say(s, "\n");
}

static inline void usb_log_poll(struct usb_log *s) {
    uint8_t c;
    if (dwc3_poll(s->port, 64) < 0) {++s->errors; (void)dwc3_recover(s->port);}
    const int open = dwc3_ready(s->port);
    if (open && !s->open) {   /* a terminal opened the port: everything from the start */
        s->bytes = NULL; s->panic_bytes = 0; s->panic_polls = 0; s->line_bytes = s->line_too_long = 0;
        ++s->opened;
    }
    s->open = open;
    if (!open) return;
    while (dwc3_read(s->port, &c, 1)) {
        if (c == '\r' || c == '\n') {
            s->line[s->line_bytes] = 0;
            if (s->line_bytes) usb_log_command(s);
            s->line_bytes = s->line_too_long = 0;
        } else if (s->line_bytes + 1 < sizeof s->line) s->line[s->line_bytes++] = (char)c;
        else s->line_too_long = 1;
    }
    char chunk[UsbLogChunk];
    size_t n = sizeof chunk;
    while (n == sizeof chunk && usb_log_room(s) >= sizeof chunk) {
        n = usb_log_read(s, chunk, sizeof chunk);
        (void)dwc3_queue(s->port, chunk, n);
    }
    if (n < sizeof chunk) usb_log_panic(s);
}
#endif
