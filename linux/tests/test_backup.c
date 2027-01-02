#include "backup.h"

#include <glib.h>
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

static const BlinkDate TODAY = {2027, 1, 1};

static BlinkBackupSettings default_settings(void) {
    BlinkBackupSettings settings = {.water_enabled = false,
                                    .water_goal_ml = 2000};
    blink_config_set_defaults(&settings.config);
    return settings;
}

static BlinkStats sample_stats(void) {
    BlinkStats stats;
    blink_stats_init(&stats, TODAY);
    const BlinkDailyStats days[] = {
        {{2026, 12, 30}, 7, 1, 0, 9000},
        {{2026, 12, 31}, 10, 5, 1, 20000},
    };
    g_array_append_vals(stats.days, days, G_N_ELEMENTS(days));
    return stats;
}

static void check_day(const BlinkStats *stats,
                      BlinkDate date,
                      int64_t completed,
                      int64_t skipped,
                      int64_t snoozed,
                      int64_t active) {
    const BlinkDailyStats *day = blink_stats_get_day(stats, date);
    CHECK(day != NULL);
    CHECK(day->completed_breaks == completed);
    CHECK(day->skipped_breaks == skipped);
    CHECK(day->snoozed_breaks == snoozed);
    CHECK(day->active_seconds == active);
}

/* Plans an import over defaults and sample_stats(). */
static bool plan_text(BlinkBackupPlan *plan, const char *json, GError **error) {
    BlinkBackupSettings settings = default_settings();
    BlinkStats stats = sample_stats();
    bool ok = blink_backup_plan(plan, json, strlen(json), &settings, &stats,
                                error);
    /* Planning must never touch the current stats. */
    CHECK(stats.days->len == 2);
    check_day(&stats, (BlinkDate){2026, 12, 30}, 7, 1, 0, 9000);
    check_day(&stats, (BlinkDate){2026, 12, 31}, 10, 5, 1, 20000);
    blink_stats_clear(&stats);
    return ok;
}

static void check_rejected(const char *json, int code) {
    BlinkBackupPlan plan;
    GError *error = NULL;
    if (plan_text(&plan, json, &error)) {
        fprintf(stderr, "FAIL accepted: %.200s\n", json);
        exit(1);
    }
    CHECK(g_error_matches(error, BLINK_BACKUP_ERROR, code));
    CHECK(error->message[0] != '\0');
    CHECK(plan.stats.days == NULL && plan.setting_changes == NULL);
    g_error_free(error);
}

/* The Android tests read the same file, so both apps agree on the format. */
static void test_shared_sample(const char *path) {
    char *json = NULL;
    CHECK(g_file_get_contents(path, &json, NULL, NULL));
    BlinkBackupPlan plan;
    CHECK(plan_text(&plan, json, NULL));

    const BlinkConfig *cfg = &plan.settings.config;
    CHECK(cfg->work_seconds == 1500);
    CHECK(cfg->break_seconds == 30);
    CHECK(cfg->snooze_seconds == 600);
    CHECK(cfg->idle_reset_seconds == 420);
    CHECK(cfg->idle_pause_seconds == 180);
    CHECK(cfg->sound_enabled && cfg->strict_mode);
    CHECK(cfg->stretch_reminder_enabled && !cfg->rotating_prompts);
    CHECK(cfg->start_on_login);
    CHECK(plan.settings.water_enabled && plan.settings.water_goal_ml == 2500);
    CHECK(strcmp(cfg->break_note, "Rest your eyes \"now\" · 👀") == 0);
    CHECK(plan.setting_changes->len == 13);
    CHECK(strcmp(g_ptr_array_index(plan.setting_changes, 0),
                 "Work interval: 20 min → 25 min") == 0);
    CHECK(plan.settings_skipped == 0);

    CHECK(plan.days_in_file == 2);
    CHECK(plan.days_added == 1 && plan.days_updated == 1);
    CHECK(plan.stats.days->len == 3);
    check_day(&plan.stats, (BlinkDate){2026, 12, 30}, 7, 1, 0, 9000);
    check_day(&plan.stats, (BlinkDate){2026, 12, 31}, 12, 5, 1, 20000);
    check_day(&plan.stats, (BlinkDate){2027, 1, 1}, 5, 0, 3, 7200);

    /* Importing the same file again changes nothing. */
    BlinkBackupPlan again;
    CHECK(blink_backup_plan(&again, json, strlen(json), &plan.settings,
                            &plan.stats, NULL));
    CHECK(!blink_backup_plan_has_changes(&again));
    blink_backup_plan_clear(&again);
    blink_backup_plan_clear(&plan);
    g_free(json);
}

static void test_roundtrip(void) {
    BlinkBackupSettings settings = default_settings();
    settings.config.work_seconds = 90;
    settings.config.strict_mode = true;
    settings.water_goal_ml = 750;
    blink_config_set_break_note(&settings.config, "Tab\\ \"quoted\" é 👀");
    BlinkStats stats = sample_stats();
    char *json = blink_backup_serialize(&settings, &stats);

    BlinkBackupSettings fresh = default_settings();
    BlinkStats empty;
    blink_stats_init(&empty, TODAY);
    BlinkBackupPlan plan;
    CHECK(blink_backup_plan(&plan, json, strlen(json), &fresh, &empty, NULL));
    CHECK(plan.days_added == 2 && plan.days_updated == 0);
    char *copy = blink_backup_serialize(&plan.settings, &plan.stats);
    CHECK(strcmp(json, copy) == 0);
    g_free(copy);
    g_free(json);
    blink_backup_plan_clear(&plan);

    /* A first-run export has no stats and can still be imported. */
    json = blink_backup_serialize(&fresh, &empty);
    CHECK(blink_backup_plan(&plan, json, strlen(json), &fresh, &empty, NULL));
    CHECK(!blink_backup_plan_has_changes(&plan));
    blink_backup_plan_clear(&plan);
    g_free(json);
    blink_stats_clear(&empty);
    blink_stats_clear(&stats);
}

/* The sound file and its path belong to one device. */
static void test_sound_path_stays_on_device(void) {
    BlinkBackupSettings settings = default_settings();
    g_strlcpy(settings.config.sound_path, "/home/me/chime.ogg",
              sizeof(settings.config.sound_path));
    BlinkStats stats = sample_stats();
    char *json = blink_backup_serialize(&settings, &stats);
    CHECK(strstr(json, "chime") == NULL);
    BlinkBackupPlan plan;
    CHECK(blink_backup_plan(&plan, json, strlen(json), &settings, &stats, NULL));
    CHECK(strcmp(plan.settings.config.sound_path, "/home/me/chime.ogg") == 0);
    blink_backup_plan_clear(&plan);
    g_free(json);
    blink_stats_clear(&stats);
}

static void test_partial_and_unknown_fields(void) {
    BlinkBackupPlan plan;
    CHECK(plan_text(&plan,
                    "{\"schema_version\": 1, \"future\": {\"a\": [1]},"
                    " \"settings\": {\"strict_mode\": true, \"new\": null}}",
                    NULL));
    CHECK(plan.settings.config.strict_mode);
    CHECK(plan.settings.config.work_seconds == 1200);
    CHECK(plan.setting_changes->len == 1);
    CHECK(plan.days_in_file == 0 && plan.stats.days->len == 2);
    blink_backup_plan_clear(&plan);

    CHECK(plan_text(&plan,
                    "{\"schema_version\": 1, \"daily_stats\":"
                    " [{\"date\": \"2024-02-29\", \"mood\": \"ok\"}]}",
                    NULL));
    CHECK(plan.setting_changes->len == 0 && plan.days_added == 1);
    check_day(&plan.stats, (BlinkDate){2024, 2, 29}, 0, 0, 0, 0);
    blink_backup_plan_clear(&plan);
}

static void test_unsupported_values_keep_current(void) {
    BlinkBackupPlan plan;
    CHECK(plan_text(&plan,
                    "{\"schema_version\": 1, \"settings\":"
                    " {\"work_seconds\": 0, \"break_seconds\": 999999999999,"
                    "  \"water_goal_ml\": -5, \"snooze_seconds\": 120}}",
                    NULL));
    CHECK(plan.settings_skipped == 3);
    CHECK(plan.settings.config.work_seconds == 1200);
    CHECK(plan.settings.config.break_seconds == 20);
    CHECK(plan.settings.water_goal_ml == 2000);
    CHECK(plan.settings.config.snooze_seconds == 120);
    CHECK(plan.setting_changes->len == 1);
    blink_backup_plan_clear(&plan);
}

static void test_duplicate_dates(void) {
    BlinkBackupPlan plan;
    CHECK(plan_text(
        &plan,
        "{\"schema_version\": 1, \"daily_stats\": ["
        "{\"date\": \"2027-01-01\", \"completed_breaks\": 4},"
        "{\"date\": \"2026-12-31\", \"completed_breaks\": 3},"
        "{\"date\": \"2027-01-01\", \"completed_breaks\": 2,"
        " \"active_seconds\": 60}]}",
        NULL));
    CHECK(plan.days_in_file == 2);
    CHECK(plan.days_added == 1 && plan.days_updated == 0);
    check_day(&plan.stats, (BlinkDate){2027, 1, 1}, 4, 0, 0, 60);
    check_day(&plan.stats, (BlinkDate){2026, 12, 31}, 10, 5, 1, 20000);
    blink_backup_plan_clear(&plan);
}

static void test_rejects_bad_files(void) {
    const char *invalid[] = {
        "",
        "not json",
        "[]",
        "null",
        "{}",
        "{\"schema_version\": 1}",
        "{\"settings\": {}}",
        "{\"schema_version\": \"1\", \"settings\": {}}",
        "{\"schema_version\": 1.5, \"settings\": {}}",
        "{\"schema_version\": 0, \"settings\": {}}",
        "{\"schema_version\": 1, \"settings\": []}",
        "{\"schema_version\": 1, \"settings\": null}",
        "{\"schema_version\": 1, \"settings\": {\"work_seconds\": \"9\"}}",
        "{\"schema_version\": 1, \"settings\": {\"work_seconds\": null}}",
        "{\"schema_version\": 1, \"settings\": {\"strict_mode\": 1}}",
        "{\"schema_version\": 1, \"settings\": {\"break_note\": 5}}",
        "{\"schema_version\": 1, \"daily_stats\": {}}",
        "{\"schema_version\": 1, \"daily_stats\": [3]}",
        "{\"schema_version\": 1, \"daily_stats\": [{}]}",
        "{\"schema_version\": 1, \"daily_stats\": [{\"date\": 20270101}]}",
        "{\"schema_version\": 1, \"daily_stats\": [{\"date\": \"2027-02-29\"}]}",
        /* A bad last entry rejects the whole file. */
        "{\"schema_version\": 1, \"settings\": {\"strict_mode\": true},"
        " \"daily_stats\": [{\"date\": \"2027-01-01\", \"completed_breaks\": 1},"
        " {\"date\": \"2027-01-02\", \"completed_breaks\": -1}]}",
        "{\"schema_version\": 1, \"daily_stats\":"
        " [{\"date\": \"2027-01-01\", \"active_seconds\": 2147483648}]}",
        /* Cut off in the middle, as after an interrupted copy. */
        "{\"schema_version\": 1, \"daily_stats\": [{\"date\": \"2027-01-01\"",
        "{\"schema_version\": 1, \"settings\": {\"break_note\": \"\xff\"}}",
    };
    for (size_t i = 0; i < G_N_ELEMENTS(invalid); i++) {
        check_rejected(invalid[i], BLINK_BACKUP_ERROR_INVALID);
    }
    check_rejected("{\"schema_version\": 2, \"settings\": \"changed\"}",
                   BLINK_BACKUP_ERROR_NEWER_VERSION);

    char *nested = g_strnfill(1000000, '[');
    check_rejected(nested, BLINK_BACKUP_ERROR_INVALID);
    g_free(nested);
    char *large = g_strnfill(BLINK_BACKUP_MAX_BYTES + 1, ' ');
    check_rejected(large, BLINK_BACKUP_ERROR_TOO_LARGE);
    g_free(large);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    test_shared_sample(argv[1]);
    test_roundtrip();
    test_sound_path_stays_on_device();
    test_partial_and_unknown_fields();
    test_unsupported_values_keep_current();
    test_duplicate_dates();
    test_rejects_bad_files();
    printf("All backup tests passed\n");
    return 0;
}
