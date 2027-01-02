#ifndef BLINK_STATS_H
#define BLINK_STATS_H

#include <glib.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int year;
    int month;
    int day;
} BlinkDate;

typedef struct {
    BlinkDate date;
    int64_t completed_breaks;
    int64_t skipped_breaks;
    int64_t snoozed_breaks;
    int64_t active_seconds;
} BlinkDailyStats;

typedef struct {
    int64_t completed_breaks;
    int64_t average_active_seconds; /* Mean over days with screen time. */
    int days_with_break;
} BlinkStatsSummary;

typedef struct {
    GArray *days;
    BlinkDate today;
    int64_t active_ms_remainder;
} BlinkStats;

BlinkDate blink_stats_local_today(void);
int blink_date_compare(BlinkDate a, BlinkDate b);
BlinkDate blink_date_add_days(BlinkDate date, int days);
void blink_date_format(BlinkDate date, char *buf, size_t buf_size);
bool blink_date_parse(const char *str, BlinkDate *out);

void blink_stats_init(BlinkStats *stats, BlinkDate today);
void blink_stats_clear(BlinkStats *stats);

char *blink_stats_default_path(void);
bool blink_stats_load(BlinkStats *stats, const char *path);
bool blink_stats_save(const BlinkStats *stats, const char *path);

void blink_stats_record_completed(BlinkStats *stats);
void blink_stats_record_skipped(BlinkStats *stats);
void blink_stats_record_snoozed(BlinkStats *stats);
void blink_stats_add_active_ms(BlinkStats *stats, int64_t delta_ms);
typedef enum {
    BLINK_STATS_DAY_UNCHANGED,
    BLINK_STATS_DAY_UPDATED,
    BLINK_STATS_DAY_ADDED,
} BlinkStatsDayChange;

/* Keeps the larger value of each counter, so merging the same day twice
 * changes nothing and recorded breaks are never lost. */
BlinkStatsDayChange blink_stats_merge_day(BlinkStats *stats,
                                          const BlinkDailyStats *day);
bool blink_stats_rollover(BlinkStats *stats, BlinkDate current_date);

const BlinkDailyStats *blink_stats_get_day(const BlinkStats *stats,
                                           BlinkDate date);
const BlinkDailyStats *blink_stats_today(const BlinkStats *stats);
void blink_stats_get_last_n_days(const BlinkStats *stats,
                                 BlinkDate end_date,
                                 size_t n,
                                 BlinkDailyStats *out_days);
BlinkStatsSummary blink_stats_summarize(const BlinkDailyStats *days, size_t n);

#endif /* BLINK_STATS_H */
