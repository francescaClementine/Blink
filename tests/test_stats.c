#include "stats.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                            \
    do {                                                                       \
        if (!(expr)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);    \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

static void ignore_warnings(const gchar *log_domain,
                            GLogLevelFlags log_level,
                            const gchar *message,
                            gpointer user_data) {
    (void)log_domain;
    (void)log_level;
    (void)message;
    (void)user_data;
}

static void test_date_helpers(void) {
    BlinkDate d;
    CHECK(blink_date_parse("2024-02-29", &d));
    CHECK(d.year == 2024 && d.month == 2 && d.day == 29);

    char buf[16];
    blink_date_format(d, buf, sizeof(buf));
    CHECK(strcmp(buf, "2024-02-29") == 0);

    CHECK(!blink_date_parse("2023-02-29", &d));
    CHECK(!blink_date_parse("2026-13-01", &d));
    CHECK(!blink_date_parse("2026-1-01", &d));
    CHECK(!blink_date_parse("bad-date", &d));
    CHECK(!blink_date_parse(NULL, &d));

    BlinkDate next = blink_date_add_days((BlinkDate){2024, 2, 28}, 1);
    CHECK(blink_date_compare(next, (BlinkDate){2024, 2, 29}) == 0);
    BlinkDate mar = blink_date_add_days(next, 1);
    CHECK(blink_date_compare(mar, (BlinkDate){2024, 3, 1}) == 0);
    BlinkDate prev_year = blink_date_add_days((BlinkDate){2026, 1, 1}, -1);
    CHECK(blink_date_compare(prev_year, (BlinkDate){2025, 12, 31}) == 0);

    char *path = blink_stats_default_path();
    CHECK(path != NULL);
    CHECK(g_str_has_suffix(path, "/blink/stats.csv"));
    g_free(path);
}

static void test_recording_and_rollover(void) {
    BlinkStats stats;
    BlinkDate d1 = {2026, 12, 21};
    blink_stats_init(&stats, d1);

    CHECK(blink_stats_today(&stats) == NULL);

    blink_stats_record_completed(&stats);
    blink_stats_record_completed(&stats);
    blink_stats_record_skipped(&stats);
    blink_stats_record_snoozed(&stats);
    blink_stats_add_active_ms(&stats, 400);
    blink_stats_add_active_ms(&stats, 700);
    blink_stats_add_active_ms(&stats, -50);
    blink_stats_add_active_ms(&stats, 0);

    const BlinkDailyStats *today = blink_stats_today(&stats);
    CHECK(today != NULL);
    CHECK(today->completed_breaks == 2);
    CHECK(today->skipped_breaks == 1);
    CHECK(today->snoozed_breaks == 1);
    CHECK(today->active_seconds == 1);
    CHECK(stats.active_ms_remainder == 100);

    /* Backward date does not roll back. */
    CHECK(!blink_stats_rollover(&stats, (BlinkDate){2026, 12, 20}));
    CHECK(blink_date_compare(stats.today, d1) == 0);

    /* Midnight rollover clears remainder and preserves previous day. */
    BlinkDate d2 = {2026, 12, 22};
    CHECK(blink_stats_rollover(&stats, d2));
    CHECK(stats.active_ms_remainder == 0);
    CHECK(blink_stats_today(&stats) == NULL);

    blink_stats_add_active_ms(&stats, 900);
    CHECK(blink_stats_today(&stats) == NULL);
    blink_stats_add_active_ms(&stats, 100);
    blink_stats_record_completed(&stats);

    const BlinkDailyStats *prev = blink_stats_get_day(&stats, d1);
    CHECK(prev != NULL && prev->completed_breaks == 2 &&
          prev->active_seconds == 1);

    today = blink_stats_today(&stats);
    CHECK(today != NULL && today->completed_breaks == 1 &&
          today->active_seconds == 1);

    /* 7-day window returns oldest -> newest with zero-filled gaps. */
    BlinkDailyStats week[7];
    blink_stats_get_last_n_days(&stats, d2, 7, week);
    CHECK(blink_date_compare(week[0].date, (BlinkDate){2026, 12, 16}) == 0);
    CHECK(week[0].completed_breaks == 0 && week[0].active_seconds == 0);
    CHECK(blink_date_compare(week[5].date, d1) == 0);
    CHECK(week[5].completed_breaks == 2);
    CHECK(blink_date_compare(week[6].date, d2) == 0);
    CHECK(week[6].completed_breaks == 1);

    blink_stats_clear(&stats);
}

static void test_csv_roundtrip_and_broken_files(const char *tmp_dir) {
    char *path = g_build_filename(tmp_dir, "nested", "blink", "stats.csv",
                                  NULL);
    BlinkStats stats;
    blink_stats_init(&stats, (BlinkDate){2026, 12, 20});

    /* Missing file returns false cleanly. */
    CHECK(!blink_stats_load(&stats, path));

    blink_stats_record_completed(&stats);
    blink_stats_add_active_ms(&stats, 3600000);
    CHECK(blink_stats_rollover(&stats, (BlinkDate){2026, 12, 21}));
    blink_stats_record_skipped(&stats);
    blink_stats_record_snoozed(&stats);
    blink_stats_record_snoozed(&stats);
    blink_stats_add_active_ms(&stats, 125000);

    CHECK(blink_stats_save(&stats, path));

    BlinkStats loaded;
    blink_stats_init(&loaded, (BlinkDate){2026, 12, 21});
    CHECK(blink_stats_load(&loaded, path));

    const BlinkDailyStats *d20 =
        blink_stats_get_day(&loaded, (BlinkDate){2026, 12, 20});
    CHECK(d20 != NULL);
    CHECK(d20->completed_breaks == 1);
    CHECK(d20->skipped_breaks == 0);
    CHECK(d20->snoozed_breaks == 0);
    CHECK(d20->active_seconds == 3600);

    const BlinkDailyStats *d21 =
        blink_stats_get_day(&loaded, (BlinkDate){2026, 12, 21});
    CHECK(d21 != NULL);
    CHECK(d21->completed_breaks == 0);
    CHECK(d21->skipped_breaks == 1);
    CHECK(d21->snoozed_breaks == 2);
    CHECK(d21->active_seconds == 125);

    /* Corrupt/partial CSV skips bad lines and merges duplicate dates. */
    char *corrupt = g_build_filename(tmp_dir, "corrupt.csv", NULL);
    const char *raw =
        "wrong,header\n"
        "not-a-date,1,2,3,4\n"
        "2026-12-19,2,0,1,600\n"
        "2026-12-19,1,1,0,300\n"
        "2026-12-20,-1,0,0,10\n"
        "2026-12-20,1,2\n"
        "2026-12-21,3,abc,0,50\n"
        "\n";
    CHECK(g_file_set_contents(corrupt, raw, -1, NULL));
    CHECK(blink_stats_load(&loaded, corrupt));
    CHECK(loaded.days->len == 1);
    const BlinkDailyStats *merged =
        blink_stats_get_day(&loaded, (BlinkDate){2026, 12, 19});
    CHECK(merged != NULL);
    CHECK(merged->completed_breaks == 3);
    CHECK(merged->skipped_breaks == 1);
    CHECK(merged->snoozed_breaks == 1);
    CHECK(merged->active_seconds == 900);

    /* Directory path fails gracefully without crashing. */
    guint handler_id = g_log_set_handler(NULL, G_LOG_LEVEL_WARNING,
                                         ignore_warnings, NULL);
    CHECK(!blink_stats_load(&loaded, tmp_dir));
    CHECK(!blink_stats_save(&loaded, tmp_dir));
    g_log_remove_handler(NULL, handler_id);

    /* NULL guards. */
    blink_stats_record_completed(NULL);
    blink_stats_record_skipped(NULL);
    blink_stats_record_snoozed(NULL);
    blink_stats_add_active_ms(NULL, 1000);
    CHECK(!blink_stats_rollover(NULL, (BlinkDate){2026, 12, 22}));
    CHECK(!blink_stats_load(NULL, path));
    CHECK(!blink_stats_save(NULL, path));

    g_unlink(corrupt);
    g_free(corrupt);
    g_unlink(path);
    char *nested_blink = g_path_get_dirname(path);
    char *nested = g_path_get_dirname(nested_blink);
    g_rmdir(nested_blink);
    g_rmdir(nested);
    g_free(nested);
    g_free(nested_blink);
    g_free(path);

    blink_stats_clear(&loaded);
    blink_stats_clear(&stats);
}

int main(void) {
    char *tmp_dir = g_dir_make_tmp("blink-stats-test-XXXXXX", NULL);
    CHECK(tmp_dir != NULL);

    test_date_helpers();
    test_recording_and_rollover();
    test_csv_roundtrip_and_broken_files(tmp_dir);

    g_rmdir(tmp_dir);
    g_free(tmp_dir);
    printf("All stats tests passed.\n");
    return 0;
}
