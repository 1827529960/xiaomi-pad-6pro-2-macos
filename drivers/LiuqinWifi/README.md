# LiuqinWifi

Wi-Fi of the Xiaomi Pad 6 Pro: a QCA6490 on the SM8475's PCIe port 0.

| Part | Where from |
| --- | --- |
| `LiuqinWifiPlatform.cpp`: supplies, clocks, PCIe link, SMMU, interrupts, memory, firmware files | jcs66's port for this model (UniXNU-liuqin-ipados27) |
| `ath11k/PongAth11k.c`: starting ath11k and one round of its work | after UniXNU/Ath12kWifi's `src/nw_wifi.c`, which does this for ath12k |
| `ath11k/compat/`: what ath11k needs of Linux's headers | jcs66's port |
| `WifiControlSocket.cpp`: the socket between the kernel and the supplicant | official UniXNU-sheng (`package/WifiProbe.cpp`) |
| ath11k, MHI, mac80211, cfg80211 | Linux v7.0.14, pinned in `scripts/liuqin_wifi_sources.py`; not in this repository |
| the kernel interface under them | UniXNU/Ath12kWifi, pinned there too |
| the password handshakes | wpa_supplicant 2.12 with Ath12kWifi's driver, run by launchd (`scripts/build-wifi-userspace.py`) |
| the network interface en0 | `package/WifiNet.cpp`, `package/ShengEthernet.cpp` (official UniXNU-sheng) |

The firmware is read from the tablet's own modem partition and is never written.
en0 keeps the address it had before the radio came, so macOS keeps its settings.

The driver starts with `wifi=1`, the default. Networks are chosen in macOS; it
hands the name and password to the supplicant over the control socket, and no
file holds them. The stack is built for open, WPA, WPA2 and WPA3 networks. There
is no AWDL (AirDrop).

On the tablet this stack has scanned but joined no network yet (2026-12-26,
start 14); the cause is corrected in `scripts/build-liuqin-ath11k.py` and has not
run there. The one before it, with a station of its own in the kernel for open
and WPA2 networks, joined (2026-12-26, starts 9 to 13): a 5 GHz network at
80 MHz, one of the chip's two spatial streams.

Licensed under BSD-2-Clause-Patent (see `LICENSE`). The Linux sources are
BSD-3-Clause-Clear (ath11k) and GPL-2.0 (MHI, mac80211, cfg80211 and headers): an image built with
them is for the owner's own tablet, not for distribution.
