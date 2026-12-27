/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Kernel entry points for macOS software AWDL (awdl0). */
#ifndef SHENG_WIFI_AWDL_H
#define SHENG_WIFI_AWDL_H

#include <stdint.h>
#ifdef KERNEL
#include <pexpert/pexpert.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifdef KERNEL
/* liuqin: AWDL (AirDrop) is on unless the boot argument awdl=0 says otherwise. */
static inline int sheng_wifi_awdl_wanted(void) {
  uint32_t on = 1;
  PE_parse_boot_argn("awdl", &on, sizeof on);
  return on != 0;
}
#endif

void sheng_wifi_awdl_start(const uint8_t primary_mac[6]);
void sheng_wifi_awdl_sleep_quiesce(void);
void sheng_wifi_awdl_radio_power(int on);

#ifdef __cplusplus
}
#endif

#endif /* SHENG_WIFI_AWDL_H */
