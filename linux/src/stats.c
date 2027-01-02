#include "stats.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define BLINK_STATS_CSV_HEADER \
    "date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds"

BlinkDate blink_stats_local_today(void) {
    time_t now = time(NULL);
    struct tm local_tm;
    if (localtime_r(&now, &local_tm) == NULL) {
        return (BlinkDate){.year = 1970, .month = 1, .day = 1};
    }
    return (BlinkDate){
        .year = local_tm.tm_year + 1900,
        .month = local_tm.tm_mon + 1,
        .day = local_tm.tm_mday,
    };
}

int blink_date_compare(BlinkDate a, BlinkDate b) {
    if (a.year != b.year) {
        return a.year < b.year ? -1 : 1;
    }
    if (a.month != b.month) {
        return a.month < b.month ? -1 : 1;
    }
    if (a.day != b.day) {
        return a.day < b.day ? -1 : 1;
    }
    return 0;
}

BlinkDate blink_date_add_days(BlinkDate date, int days) {
    if (!g_date_valid_dmy((GDateDay)date.day, (GDateMonth)date.month,
                          (GDateYear)date.year)) {
        return date;
    }

    GDate gd;
    g_date_clear(&gd, 1);
    g_date_set_dmy(&gd, (GDateDay)date.day, (GDateMonth)date.month,
                   (GDateYear)date.year);

    if (days > 0) {
        g_date_add_days(&gd, (guint)days);
    } else if (days < 0) {
        g_date_subtract_days(&gd, (guint)(-days));
    }

    return (BlinkDate){
        .year = (int)g_date_get_year(&gd),
        .month = (int)g_date_get_month(&gd),
        .day = (int)g_date_get_day(&gd),
    };
}

void blink_date_format(BlinkDate date, char *buf, size_t buf_size) {
    if (buf == NULL || buf_size == 0) {
        return;
    }
    snprintf(buf, buf_size, "%04d-%02d-%02d", date.year, date.month, date.day);
}

bool blink_date_parse(const char *str, BlinkDate *out) {
    if (str == NULL || out == NULL) {
        return false;
    }
    if (strlen(str) != 10 || str[4] != '-' || str[7] != '-') {
        return false;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (str[i] < '0' || str[i] > '9') {
            return false;
        }
    }

    int year = 0;
    int month = 0;
    int day = 0;
    if (sscanf(str, "%4d-%2d-%2d", &year, &month, &day) != 3) {
        return false;
    }
    if (year < 1 || month < 1 || month > 12 || day < 1 || day > 31) {
        return false;
    }
    if (!g_date_valid_dmy((GDateDay)day, (GDateMonth)month, (GDateYear)year)) {
        return false;
    }

    out->year = year;
    out->month = month;
    out->day = day;
    return true;
}

void blink_stats_init(BlinkStats *stats, BlinkDate today) {
    if (stats == NULL) {
        return;
    }

    stats->days = g_array_new(FALSE, TRUE, sizeof(BlinkDailyStats));
    stats->today = today;
    stats->active_ms_remainder = 0;
}

void blink_stats_clear(BlinkStats *stats) {
    if (stats == NULL) {
        return;
    }

    if (stats->days != NULL) {
        g_array_free(stats->days, TRUE);
        stats->days = NULL;
    }
    stats->active_ms_remainder = 0;
}

static BlinkDailyStats *get_or_create_day(BlinkStats *stats, BlinkDate date) {
    if (stats == NULL || stats->days == NULL) {
        return NULL;
    }

    guint insert_idx = stats->days->len;
    for (guint i = 0; i < stats->days->len; i++) {
        BlinkDailyStats *entry =
            &g_array_index(stats->days, BlinkDailyStats, i);
        int cmp = blink_date_compare(entry->date, date);
        if (cmp == 0) {
            return entry;
        }
        if (cmp > 0) {
            insert_idx = i;
            break;
        }
    }

    BlinkDailyStats empty = {.date = date};
    g_array_insert_val(stats->days, insert_idx, empty);
    return &g_array_index(stats->days, BlinkDailyStats, insert_idx);
}

static bool parse_nonneg_int64(const char *str, int64_t *out) {
    if (str == NULL || out == NULL || str[0] == '\0') {
        return false;
    }

    errno = 0;
    char *end = NULL;
    gint64 val = g_ascii_strtoll(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || val < 0) {
        return false;
    }

    *out = (int64_t)val;
    return true;
}

char *blink_stats_default_path(void) {
    return g_build_filename(g_get_user_data_dir(), "blink", "stats.csv", NULL);
}

bool blink_stats_load(BlinkStats *stats, const char *path) {
    if (stats == NULL || stats->days == NULL) {
        return false;
    }

    g_array_set_size(stats->days, 0);
    stats->active_ms_remainder = 0;

    char *owned_path = NULL;
    const char *target_path = path;
    if (target_path == NULL) {
        owned_path = blink_stats_default_path();
        target_path = owned_path;
    }

    char *contents = NULL;
    gsize length = 0;
    GError *error = NULL;
    if (!g_file_get_contents(target_path, &contents, &length, &error)) {
        if (error != NULL &&
            !g_error_matches(error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
            g_warning("blink: failed to load stats '%s': %s", target_path,
                      error->message);
        }
        g_clear_error(&error);
        g_free(owned_path);
        return false;
    }

    char **lines = g_strsplit(contents, "\n", -1);
    for (size_t i = 0; lines != NULL && lines[i] != NULL; i++) {
        char *line = g_strstrip(lines[i]);
        if (line[0] == '\0' || strcmp(line, BLINK_STATS_CSV_HEADER) == 0) {
            continue;
        }

        char **cols = g_strsplit(line, ",", -1);
        guint ncols = g_strv_length(cols);
        if (ncols == 5) {
            BlinkDate date;
            int64_t completed = 0;
            int64_t skipped = 0;
            int64_t snoozed = 0;
            int64_t active = 0;
            if (blink_date_parse(cols[0], &date) &&
                parse_nonneg_int64(cols[1], &completed) &&
                parse_nonneg_int64(cols[2], &skipped) &&
                parse_nonneg_int64(cols[3], &snoozed) &&
                parse_nonneg_int64(cols[4], &active)) {
                BlinkDailyStats *day = get_or_create_day(stats, date);
                if (day != NULL) {
                    day->completed_breaks += completed;
                    day->skipped_breaks += skipped;
                    day->snoozed_breaks += snoozed;
                    day->active_seconds += active;
                }
            }
        }
        g_strfreev(cols);
    }

    g_strfreev(lines);
    g_free(contents);
    g_free(owned_path);
    return true;
}

bool blink_stats_save(const BlinkStats *stats, const char *path) {
    if (stats == NULL || stats->days == NULL) {
        return false;
    }

    char *owned_path = NULL;
    const char *target_path = path;
    if (target_path == NULL) {
        owned_path = blink_stats_default_path();
        target_path = owned_path;
    }

    char *dir = g_path_get_dirname(target_path);
    if (g_mkdir_with_parents(dir, 0755) != 0) {
        g_warning("blink: failed to create stats directory '%s'", dir);
        g_free(dir);
        g_free(owned_path);
        return false;
    }
    g_free(dir);

    GString *csv = g_string_new(BLINK_STATS_CSV_HEADER "\n");
    for (guint i = 0; i < stats->days->len; i++) {
        const BlinkDailyStats *day =
            &g_array_index(stats->days, BlinkDailyStats, i);
        char date_buf[16];
        blink_date_format(day->date, date_buf, sizeof(date_buf));
        g_string_append_printf(csv, "%s,%lld,%lld,%lld,%lld\n", date_buf,
                               (long long)day->completed_breaks,
                               (long long)day->skipped_breaks,
                               (long long)day->snoozed_breaks,
                               (long long)day->active_seconds);
    }

    GError *error = NULL;
    bool ok =
        g_file_set_contents(target_path, csv->str, (gssize)csv->len, &error);
    if (!ok && error != NULL) {
        g_warning("blink: failed to save stats '%s': %s", target_path,
                  error->message);
    }

    g_clear_error(&error);
    g_string_free(csv, TRUE);
    g_free(owned_path);
    return ok;
}

void blink_stats_record_completed(BlinkStats *stats) {
    if (stats == NULL) {
        return;
    }
    BlinkDailyStats *day = get_or_create_day(stats, stats->today);
    if (day != NULL) {
        day->completed_breaks++;
    }
}

void blink_stats_record_skipped(BlinkStats *stats) {
    if (stats == NULL) {
        return;
    }
    BlinkDailyStats *day = get_or_create_day(stats, stats->today);
    if (day != NULL) {
        day->skipped_breaks++;
    }
}

void blink_stats_record_snoozed(BlinkStats *stats) {
    if (stats == NULL) {
        return;
    }
    BlinkDailyStats *day = get_or_create_day(stats, stats->today);
    if (day != NULL) {
        day->snoozed_breaks++;
    }
}

void blink_stats_add_active_ms(BlinkStats *stats, int64_t delta_ms) {
    if (stats == NULL || delta_ms <= 0) {
        return;
    }

    stats->active_ms_remainder += delta_ms;
    int64_t add_seconds = stats->active_ms_remainder / 1000;
    stats->active_ms_remainder %= 1000;

    if (add_seconds > 0) {
        BlinkDailyStats *day = get_or_create_day(stats, stats->today);
        if (day != NULL) {
            day->active_seconds += add_seconds;
        }
    }
}

BlinkStatsDayChange blink_stats_merge_day(BlinkStats *stats,
                                          const BlinkDailyStats *day) {
    bool is_new = blink_stats_get_day(stats, day->date) == NULL;
    BlinkDailyStats *mine = get_or_create_day(stats, day->date);
    if (mine == NULL) {
        return BLINK_STATS_DAY_UNCHANGED;
    }

    BlinkDailyStats merged = {
        .date = mine->date,
        .completed_breaks = MAX(mine->completed_breaks, day->completed_breaks),
        .skipped_breaks = MAX(mine->skipped_breaks, day->skipped_breaks),
        .snoozed_breaks = MAX(mine->snoozed_breaks, day->snoozed_breaks),
        .active_seconds = MAX(mine->active_seconds, day->active_seconds),
    };
    bool changed = merged.completed_breaks != mine->completed_breaks ||
                   merged.skipped_breaks != mine->skipped_breaks ||
                   merged.snoozed_breaks != mine->snoozed_breaks ||
                   merged.active_seconds != mine->active_seconds;
    *mine = merged;
    if (is_new) {
        return BLINK_STATS_DAY_ADDED;
    }
    return changed ? BLINK_STATS_DAY_UPDATED : BLINK_STATS_DAY_UNCHANGED;
}

bool blink_stats_rollover(BlinkStats *stats, BlinkDate current_date) {
    if (stats == NULL) {
        return false;
    }
    if (blink_date_compare(current_date, stats->today) > 0) {
        stats->today = current_date;
        stats->active_ms_remainder = 0;
        return true;
    }
    return false;
}

const BlinkDailyStats *blink_stats_get_day(const BlinkStats *stats,
                                           BlinkDate date) {
    if (stats == NULL || stats->days == NULL) {
        return NULL;
    }

    for (guint i = 0; i < stats->days->len; i++) {
        const BlinkDailyStats *entry =
            &g_array_index(stats->days, BlinkDailyStats, i);
        int cmp = blink_date_compare(entry->date, date);
        if (cmp == 0) {
            return entry;
        }
        if (cmp > 0) {
            break;
        }
    }
    return NULL;
}

const BlinkDailyStats *blink_stats_today(const BlinkStats *stats) {
    if (stats == NULL) {
        return NULL;
    }
    return blink_stats_get_day(stats, stats->today);
}

void blink_stats_get_last_n_days(const BlinkStats *stats,
                                 BlinkDate end_date,
                                 size_t n,
                                 BlinkDailyStats *out_days) {
    if (out_days == NULL || n == 0) {
        return;
    }

    for (size_t i = 0; i < n; i++) {
        int offset = -((int)(n - 1 - i));
        BlinkDate date = blink_date_add_days(end_date, offset);
        const BlinkDailyStats *found = blink_stats_get_day(stats, date);
        if (found != NULL) {
            out_days[i] = *found;
        } else {
            out_days[i] = (BlinkDailyStats){.date = date};
        }
    }
}

BlinkStatsSummary blink_stats_summarize(const BlinkDailyStats *days, size_t n) {
    BlinkStatsSummary summary = {0};
    if (days == NULL) {
        return summary;
    }

    int64_t total_active = 0;
    int64_t active_days = 0;
    for (size_t i = 0; i < n; i++) {
        summary.completed_breaks += days[i].completed_breaks;
        if (days[i].completed_breaks > 0) {
            summary.days_with_break++;
        }
        /* Days away from the screen should not drag the average down. */
        if (days[i].active_seconds > 0) {
            total_active += days[i].active_seconds;
            active_days++;
        }
    }
    if (active_days > 0) {
        summary.average_active_seconds = total_active / active_days;
    }
    return summary;
}
