#ifndef PRESTO_DISC_PACING_H
#define PRESTO_DISC_PACING_H

#include "bbc.h"
#include "video.h"

/* DFS 1.20 occupies ROM 14 in run_beebjit. Only shorten a host sleep when
 * DFS has the bank selected and an ordinary 256-byte read is in progress.
 * A spinning drive alone includes writes and a long idle motor tail. */
static inline int
disc_pacing_active(struct bbc_struct* bbc) {
  return bbc && (bbc_get_romsel(bbc) & 15) == 14 && bbc_reading_disc_data(bbc);
}

/* Default beebjit tick is 2 ms. Spend at most half that budget, never more
 * than the available idle time. No change to 6502, FDC, NMI or video clocks. */
static inline uint32_t
disc_pacing_credit(uint64_t spare_us) {
  return spare_us < 1000 ? (uint32_t) spare_us : 1000;
}

/* Sample at emulated vsync. CRTC R8 display skew 3 suppresses display.
 * Count only intervals overlapping DFS reads. Wall time includes any
 * user pauses, and skipped time excludes explicit turbo. */
struct disc_blank_stats {
  uint64_t start_us, start_credit;
  uint64_t last_us, longest_us, last_skipped, longest_skipped;
  uint32_t count;
  int blank, saw_read;
};

static inline void
disc_blank_frame(struct disc_blank_stats* stats, struct bbc_struct* bbc,
                 uint64_t now, uint64_t credit) {
  uint8_t regs[k_video_crtc_num_registers];
  if (!bbc) return;
  video_get_crtc_registers(bbc_get_video(bbc), regs);
  if ((regs[8] & 0x30) == 0x30) {
    if (!stats->blank) {
      stats->blank = 1;
      stats->start_us = now;
      stats->start_credit = credit;
      stats->saw_read = 0;
    }
    if (disc_pacing_active(bbc)) stats->saw_read = 1;
  } else if (stats->blank) {
    stats->blank = 0;
    if (!stats->saw_read && credit == stats->start_credit) return;
    stats->count++;
    stats->last_us = now - stats->start_us;
    stats->last_skipped = credit - stats->start_credit;
    if (stats->last_us > stats->longest_us) {
      stats->longest_us = stats->last_us;
      stats->longest_skipped = stats->last_skipped;
    }
  }
}

#endif
