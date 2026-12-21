#ifndef BLINK_STATS_WINDOW_H
#define BLINK_STATS_WINDOW_H

#include "stats.h"

typedef struct BlinkStatsWindow BlinkStatsWindow;

BlinkStatsWindow *blink_stats_window_new(void);
void blink_stats_window_show(BlinkStatsWindow *win, const BlinkStats *stats);
void blink_stats_window_free(BlinkStatsWindow *win);

#endif /* BLINK_STATS_WINDOW_H */
