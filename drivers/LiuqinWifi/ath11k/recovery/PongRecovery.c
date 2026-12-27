/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* The radio's firmware died: say why, start it again, and give mac80211 its hardware back.
 *
 * Linux's ath11k_core_reset() is written for two threads: it waits until mac80211's restart has reached ath11k_mac_op_start(), which in turn
 * waits until the firmware runs again. Ath12kWifi has one thread, on which both waited for each other: in start 29 the radio was
 * lost for good 2.5 s into an AirDrop transfer. Here the firmware comes first, as ath11k does it for chips without a link to switch off:
 * its last message (FW_INIT_DONE) queues ath11k_core_restart(), which with is_reset unset restarts mac80211 afterwards. */
#include <linux/mhi.h>
#include "core.h"
#include "ce.h"
#include "debug.h"
#include "dp.h"
#include "hif.h"
#include "mhi.h"
#include "pci.h"
#include "wmi.h"
#include "pong_recovery.h"
#include "PongCrashText.h"

#define PONG_DUMP_MS	3000	/* for the firmware to write out its memory */
#define PONG_UP_MS	30000	/* for the radio to be back */
#define PONG_QUICK	3	/* deaths in a row that are answered at once */
#define PONG_ROW_MS	60000	/* a death within this time of the last return is one in a row */
#define PONG_PAUSE_MS	30000	/* before each further one is answered */

static struct ath11k_base *pong_dead;	/* the firmware died and has not been started again */
static struct ath11k_base *pong_rising;	/* it has, and mac80211 is not back yet */
static unsigned long pong_died, pong_returned;
static unsigned int pong_deaths, pong_row;
static bool pong_told;	/* the reason for the present death is in the log */
static bool pong_wanted;	/* a death as a test */

/* Whatever waits for the firmware goes on now, and nothing waits for it from here on: with these flags every command fails at once. */
void pong_recovery_firmware_died(struct ath11k_base *ab)
{
	int i;

	set_bit(ATH11K_FLAG_CRASH_FLUSH, &ab->dev_flags);
	set_bit(ATH11K_FLAG_RECOVERY, &ab->dev_flags);
	for (i = 0; i < ab->num_radios; i++) {
		struct ath11k *ar = ab->pdevs[i].ar;

		if (!ar)
			continue;
		complete(&ar->scan.started);
		complete_all(&ar->scan.completed);
		complete(&ar->scan.on_channel);
		complete(&ar->peer_assoc_done);
		complete(&ar->peer_delete_done);
		complete(&ar->install_key_done);
		complete(&ar->vdev_setup_done);
		complete(&ar->vdev_delete_done);
		complete(&ar->bss_survey_done);
		wake_up(&ar->dp.tx_empty_waitq);
		wake_up(&ar->txmgmt_empty_waitq);
	}
	wake_up(&ab->wmi_ab.tx_credits_wq);
	wake_up(&ab->peer_mapping_wq);
	if (!pong_dead)
		pong_died = jiffies;
	pong_dead = ab;
}

static void pong_dump_read(void *context, u32 offset, u8 *to, u32 n)
{
	const struct image_info *dump = context;
	u32 i;

	/* The last entry is the table of the others. */
	for (i = 0; i + 1 < dump->entries && n; i++) {
		const struct mhi_buf *part = &dump->mhi_buf[i];
		u32 now;

		if (offset >= part->len) {
			offset -= part->len;
			continue;
		}
		now = min_t(u32, n, part->len - offset);
		memcpy(to, (u8 *)part->buf + offset, now);
		to += now;
		n -= now;
		offset = 0;
	}
	memset(to, 0, n);
}

static void pong_dump_say(void *context, const char *line)
{
	lx_log(3, "wifi: firmware's reason: %s", line);
}

static void pong_say_why(struct ath11k_base *ab)
{
	struct mhi_controller *mhi = ath11k_pci_priv(ab)->mhi_ctrl;
	const u32 usual = mhi->timeout_ms;
	struct pong_crash *crash;
	int ret = -ENOENT;
	u32 i;

	if (mhi->rddm_image) {
		mhi->timeout_ms = PONG_DUMP_MS;
		ret = mhi_download_rddm_image(mhi, false);
		mhi->timeout_ms = usual;
	}
	if (ret) {
		lx_log(3, "wifi: the firmware left no memory dump: %d", ret);
		return;
	}
	crash = kzalloc(sizeof(*crash), GFP_KERNEL);
	if (!crash)
		return;
	crash->read = pong_dump_read;
	crash->say = pong_dump_say;
	crash->context = mhi->rddm_image;
	crash->serial = mhi->serial_number;
	for (i = 0; i + 1 < mhi->rddm_image->entries; i++)
		crash->size += mhi->rddm_image->mhi_buf[i].len;
	if (!pong_crash_reason(crash) && !pong_crash_places(crash))
		lx_log(3, "wifi: the firmware's dump of %u bytes names no reason", crash->size);
	kfree(crash);
}

static void pong_restart(struct ath11k_base *ab)
{
	int ret;

	/* Clears what the dead firmware owes an answer for, and tells mac80211 to hold its frames. */
	ath11k_core_pre_reconfigure_recovery(ab);
	ath11k_hif_irq_disable(ab);
	ath11k_hif_ce_irq_disable(ab);
	/* These write a ring's old position again some milliseconds later: not into the new firmware's rings. */
	ath11k_ce_stop_shadow_timers(ab);
	ath11k_dp_stop_shadow_timers(ab);
	ath11k_hif_power_down(ab, false);
	pong_dead = NULL;
	ret = ath11k_hif_power_up(ab);
	if (ret) {
		lx_log(3, "wifi: the radio does not start: %d", ret);
		pong_returned = jiffies;
		pong_recovery_firmware_died(ab);
		return;
	}
	lx_log(6, "wifi: firmware loaded again %u ms after it died", jiffies_to_msecs(jiffies - pong_died));
	pong_rising = ab;
}

static void pong_look_after_return(struct ath11k_base *ab)
{
	const struct ath11k *ar = ab->pdevs[0].ar;
	const u32 ms = jiffies_to_msecs(jiffies - pong_died);

	if (!test_bit(ATH11K_FLAG_RECOVERY, &ab->dev_flags) && ar &&
	    ar->state != ATH11K_STATE_RESTARTING && ar->state != ATH11K_STATE_RESTARTED) {
		lx_log(ar->state == ATH11K_STATE_WEDGED ? 3 : 4, "wifi: back %u ms after the firmware died, state %d", ms, ar->state);
	} else if (ms < PONG_UP_MS) {
		return;
	} else {
		lx_log(3, "wifi: not back %u ms after the firmware died: flags %lx, state %d", ms, ab->dev_flags, ar ? ar->state : -1);
	}
	pong_rising = NULL;
	pong_returned = jiffies;
}

static void pong_make_it_die(struct ath11k_base *ab)
{
	struct ath11k *ar = ab->pdevs[0].ar;
	int ret = -ENETDOWN;

	if (ar) {
		mutex_lock(&ar->conf_mutex);
		if (ar->state == ATH11K_STATE_ON)
			ret = ath11k_wmi_force_fw_hang_cmd(ar, ATH11K_WMI_FW_HANG_ASSERT_TYPE, ATH11K_WMI_FW_HANG_DELAY);
		mutex_unlock(&ar->conf_mutex);
	}
	lx_log(4, "wifi: asked the firmware to stop, as a test: %d", ret);
}

void pong_recovery_step(struct ath11k_base *ab)
{
	if (pong_rising && !pong_dead)
		pong_look_after_return(pong_rising);
	if (pong_wanted && !pong_dead && !pong_rising && ab) {
		pong_wanted = false;
		pong_make_it_die(ab);
	}
	if (!pong_dead)
		return;
	ab = pong_dead;
	if (!test_bit(ATH11K_FLAG_REGISTERED, &ab->dev_flags)) {
		lx_log(3, "wifi: the firmware died before the radio was up");
		pong_dead = NULL;
		return;
	}
	if (!pong_told) {
		pong_told = true;
		pong_rising = NULL;
		pong_row = pong_deaths && time_before(jiffies, pong_returned + msecs_to_jiffies(PONG_ROW_MS)) ? pong_row + 1 : 1;
		pong_deaths++;
		lx_log(3, "wifi: the firmware died: number %u since the start, %u in a row", pong_deaths, pong_row);
		pong_say_why(ab);
	}
	if (pong_row > PONG_QUICK && time_before(jiffies, pong_died + msecs_to_jiffies(PONG_PAUSE_MS)))
		return;
	pong_told = false;
	pong_restart(ab);
}

/* kern.unixnu_wifi_crash_test, for root alone: the firmware stops as it does by itself, and everything above runs. */
int nw_wifi_crash_test(void)
{
	pong_wanted = true;
	return 0;
}
