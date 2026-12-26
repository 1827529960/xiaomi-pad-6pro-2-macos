# LiuqinWifi

Wi-Fi of the Xiaomi Pad 6 Pro: a QCA6490 on the SM8475's PCIe port 0.

| Part | Where from |
| --- | --- |
| `LiuqinWifiPlatform.cpp`: supplies, clocks, PCIe link, SMMU, interrupts, memory, firmware files | jcs66's port for this model (UniXNU-liuqin-ipados27) |
| `ath11k/PongAth11k.c`, `ath11k/compat/`: the board's side of the station | the same port |
| ath11k and MHI | Linux v7.0.14, fetched and pinned by `scripts/build-liuqin-ath11k.py`; not in this repository |
| the shared station (scan, WPA2 handshake, data path) | UniXNU/Ath12kWifi, fetched and pinned by the same script |
| the network interface en0 | `package/WifiNet.cpp`, `package/ShengEthernet.cpp` (official UniXNU-sheng) |

The firmware is read from the tablet's own modem partition and is never written.
en0 keeps the address it had before the radio came, so macOS keeps its settings.

The driver starts with `wifi=1`, the default. It joins open and WPA2-PSK (CCMP)
networks. It has no WPA3, no TKIP and no AWDL (AirDrop). On the tablet the chip
has its power and the PCIe link comes up (2026-12-26); the firmware has not been
started yet.

Licensed under BSD-2-Clause-Patent (see `LICENSE`). The Linux sources are
BSD-3-Clause-Clear (ath11k) and GPL-2.0 (MHI and headers): an image built with
them is for the owner's own tablet, not for distribution.
