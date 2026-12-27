/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* What ath11k-recovery.patch adds to ath11k for the case that the radio's firmware dies (PongRecovery.c). */
#ifndef PONG_RECOVERY_H
#define PONG_RECOVERY_H

struct ath11k_base;

/* From the link's callback, at any depth and with any lock held. */
void pong_recovery_firmware_died(struct ath11k_base *ab);
/* From the driver's thread between two rounds of work, with no lock held; ab is NULL before the radio is known. */
void pong_recovery_step(struct ath11k_base *ab);
#endif
