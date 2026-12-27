// SPDX-License-Identifier: BSD-2-Clause-Patent
// What lies behind the start stage in the boot image's kernel, as scripts/start_image.py writes it at 0x40 of the image. Offsets count from
// the image's first byte; a size of 0 says that the part is not there.
#ifndef START_TABLE_H
#define START_TABLE_H
#define START_MAGIC 0x315452415453514cull   // "LQSTART1", read as a number
struct start_part {unsigned long long at, bytes;};
struct start_table {
  unsigned long long magic, bytes;
  struct start_part macos;      // BootShim, the firmware and its payload
  struct start_part android;    // Android's kernel, an arm64 Image; the bytes count what it needs after it was entered
  struct start_part linux;      // the installer's kernel, gzip
  unsigned long long linuxImage;   // its bytes unpacked
  struct start_part initrd, dtb;
  struct start_part keep;       // what start_image.py needs to give Android its boot partition back; nothing reads it here
  struct start_part about;      // JSON for the installer: version, device number and where the data seed is
  char cmdline[1024];           // the installer's
};
#endif
