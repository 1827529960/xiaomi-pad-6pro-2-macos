// SPDX-License-Identifier: BSD-2-Clause-Patent
// For drivers/ShengNovatekTouch in the start stage, which has no C library: start.c defines these.
#ifndef START_STRING_H
#define START_STRING_H
#include <stddef.h>
void *memcpy(void *to, const void *from, size_t n);
void *memset(void *to, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
#endif
