#include "backup.h"

#include "hydration.h"

#include <json-glib/json-glib.h>
#include <stddef.h>
#include <string.h>

#define MAX_NESTING 32
#define MAX_COUNT G_MAXINT32

G_DEFINE_QUARK(blink-backup-error-quark, blink_backup_error)

typedef enum { UNIT_SECONDS, UNIT_ML } Unit;

typedef struct {
    const char *key;
    const char *label;
    size_t offset;
    int64_t min;
    int64_t max;
} SecondsField;

typedef struct {
    const char *key;
    const char *label;
    size_t offset;
} BoolField;

#define SETTING(member) offsetof(BlinkBackupSettings, member)

static const SecondsField DURATIONS[] = {
    {"work_seconds", "Work interval", SETTING(config.work_seconds),
     BLINK_CONFIG_MIN_WORK_SECONDS, BLINK_CONFIG_MAX_WORK_SECONDS},
    {"break_seconds", "Break duration", SETTING(config.break_seconds),
     BLINK_CONFIG_MIN_BREAK_SECONDS, BLINK_CONFIG_MAX_BREAK_SECONDS},
    {"snooze_seconds", "Snooze duration", SETTING(config.snooze_seconds),
     BLINK_CONFIG_MIN_SNOOZE_SECONDS, BLINK_CONFIG_MAX_SNOOZE_SECONDS},
    {"away_reset_seconds", "Reset after being away",
     SETTING(config.idle_reset_seconds), BLINK_CONFIG_MIN_IDLE_SECONDS,
     BLINK_CONFIG_MAX_IDLE_SECONDS},
    {"idle_pause_seconds", "Pause when idle",
     SETTING(config.idle_pause_seconds), BLINK_CONFIG_MIN_IDLE_SECONDS,
     BLINK_CONFIG_MAX_IDLE_SECONDS},
};

static const BoolField BOOLS[] = {
    {"sound_enabled", "Break sound", SETTING(config.sound_enabled)},
    {"strict_mode", "Strict mode", SETTING(config.strict_mode)},
    {"stretch_reminder_enabled", "Stretch reminder",
     SETTING(config.stretch_reminder_enabled)},
    {"rotating_prompts", "Rotate break prompts",
     SETTING(config.rotating_prompts)},
    {"start_automatically", "Start on login", SETTING(config.start_on_login)},
    {"water_enabled", "Water tracking", SETTING(water_enabled)},
};

static const struct {
    const char *key;
    size_t offset;
} COUNTERS[] = {
    {"completed_breaks", offsetof(BlinkDailyStats, completed_breaks)},
    {"skipped_breaks", offsetof(BlinkDailyStats, skipped_breaks)},
    {"snoozed_breaks", offsetof(BlinkDailyStats, snoozed_breaks)},
    {"active_seconds", offsetof(BlinkDailyStats, active_seconds)},
};

static int64_t *int64_at(void *base, size_t offset) {
    return (int64_t *)(void *)((char *)base + offset);
}

static int64_t int64_value(const void *base, size_t offset) {
    return *(const int64_t *)(const void *)((const char *)base + offset);
}

static bool *bool_at(void *base, size_t offset) {
    return (bool *)(void *)((char *)base + offset);
}

static bool bool_value(const void *base, size_t offset) {
    return *(const bool *)(const void *)((const char *)base + offset);
}

char *blink_backup_serialize(const BlinkBackupSettings *settings,
                             const BlinkStats *stats) {
    g_autoptr(JsonBuilder) builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "schema_version");
    json_builder_add_int_value(builder, BLINK_BACKUP_SCHEMA_VERSION);

    json_builder_set_member_name(builder, "settings");
    json_builder_begin_object(builder);
    for (size_t i = 0; i < G_N_ELEMENTS(DURATIONS); i++) {
        json_builder_set_member_name(builder, DURATIONS[i].key);
        json_builder_add_int_value(builder,
                                   int64_value(settings, DURATIONS[i].offset));
    }
    for (size_t i = 0; i < G_N_ELEMENTS(BOOLS); i++) {
        json_builder_set_member_name(builder, BOOLS[i].key);
        json_builder_add_boolean_value(builder,
                                       bool_value(settings, BOOLS[i].offset));
    }
    json_builder_set_member_name(builder, "water_goal_ml");
    json_builder_add_int_value(builder, settings->water_goal_ml);
    json_builder_set_member_name(builder, "break_note");
    json_builder_add_string_value(builder, settings->config.break_note);
    json_builder_end_object(builder);

    json_builder_set_member_name(builder, "daily_stats");
    json_builder_begin_array(builder);
    for (guint i = 0; stats->days != NULL && i < stats->days->len; i++) {
        const BlinkDailyStats *day =
            &g_array_index(stats->days, BlinkDailyStats, i);
        char date[16];
        blink_date_format(day->date, date, sizeof(date));
        json_builder_begin_object(builder);
        json_builder_set_member_name(builder, "date");
        json_builder_add_string_value(builder, date);
        for (size_t c = 0; c < G_N_ELEMENTS(COUNTERS); c++) {
            json_builder_set_member_name(builder, COUNTERS[c].key);
            json_builder_add_int_value(
                builder,
                CLAMP(int64_value(day, COUNTERS[c].offset), 0, MAX_COUNT));
        }
        json_builder_end_object(builder);
    }
    json_builder_end_array(builder);
    json_builder_end_object(builder);

    g_autoptr(JsonNode) root = json_builder_get_root(builder);
    g_autoptr(JsonGenerator) generator = json_generator_new();
    json_generator_set_root(generator, root);
    json_generator_set_pretty(generator, TRUE);
    return json_generator_to_data(generator, NULL);
}

static bool invalid(GError **error, const char *format, ...) G_GNUC_PRINTF(2, 3);

static bool invalid(GError **error, const char *format, ...) {
    va_list args;
    va_start(args, format);
    g_autofree char *message = g_strdup_vprintf(format, args);
    va_end(args);
    g_set_error_literal(error, BLINK_BACKUP_ERROR, BLINK_BACKUP_ERROR_INVALID,
                        message);
    return false;
}

/* Some json-glib versions recurse without a limit, so check before parsing. */
static bool nesting_is_safe(const char *data, gsize length) {
    int depth = 0;
    bool in_string = false;
    for (gsize i = 0; i < length; i++) {
        char c = data[i];
        if (in_string) {
            if (c == '\\') {
                i++;
            } else if (c == '"') {
                in_string = false;
            }
        } else if (c == '"') {
            in_string = true;
        } else if (c == '{' || c == '[') {
            if (++depth > MAX_NESTING) {
                return false;
            }
        } else if (c == '}' || c == ']') {
            depth--;
        }
    }
    return true;
}

/* False means the key has the wrong type. A missing key leaves *found false. */
static bool read_int(JsonObject *object,
                     const char *key,
                     int64_t *value,
                     bool *found,
                     GError **error) {
    JsonNode *node = json_object_get_member(object, key);
    *found = node != NULL;
    if (node == NULL) {
        return true;
    }
    if (!JSON_NODE_HOLDS_VALUE(node) ||
        json_node_get_value_type(node) != G_TYPE_INT64) {
        return invalid(error, "“%s” must be a whole number.", key);
    }
    *value = json_node_get_int(node);
    return true;
}

static bool read_settings(JsonObject *object,
                          BlinkBackupSettings *settings,
                          int *skipped,
                          GError **error) {
    int64_t value = 0;
    bool found = false;
    for (size_t i = 0; i < G_N_ELEMENTS(DURATIONS); i++) {
        const SecondsField *field = &DURATIONS[i];
        if (!read_int(object, field->key, &value, &found, error)) {
            return false;
        }
        if (found && value >= field->min && value <= field->max) {
            *int64_at(settings, field->offset) = value;
        } else if (found) {
            (*skipped)++;
        }
    }

    if (!read_int(object, "water_goal_ml", &value, &found, error)) {
        return false;
    }
    if (found && value >= HYDRATION_MIN_GOAL_ML &&
        value <= HYDRATION_MAX_GOAL_ML) {
        settings->water_goal_ml = (int)value;
    } else if (found) {
        (*skipped)++;
    }

    for (size_t i = 0; i < G_N_ELEMENTS(BOOLS); i++) {
        JsonNode *node = json_object_get_member(object, BOOLS[i].key);
        if (node == NULL) {
            continue;
        }
        if (!JSON_NODE_HOLDS_VALUE(node) ||
            json_node_get_value_type(node) != G_TYPE_BOOLEAN) {
            return invalid(error, "“%s” must be true or false.", BOOLS[i].key);
        }
        *bool_at(settings, BOOLS[i].offset) = json_node_get_boolean(node);
    }

    JsonNode *note = json_object_get_member(object, "break_note");
    if (note != NULL) {
        if (!JSON_NODE_HOLDS_VALUE(note) ||
            json_node_get_value_type(note) != G_TYPE_STRING) {
            return invalid(error, "“break_note” must be text.");
        }
        blink_config_set_break_note(&settings->config,
                                    json_node_get_string(note));
    }
    blink_config_sanitize(&settings->config);
    return true;
}

static bool read_day(JsonNode *node,
                     guint index,
                     BlinkDailyStats *day,
                     GError **error) {
    if (!JSON_NODE_HOLDS_OBJECT(node)) {
        return invalid(error, "Entry %u in “daily_stats” is not an object.",
                       index + 1);
    }
    JsonObject *object = json_node_get_object(node);
    JsonNode *date = json_object_get_member(object, "date");
    if (date == NULL || !JSON_NODE_HOLDS_VALUE(date) ||
        json_node_get_value_type(date) != G_TYPE_STRING ||
        !blink_date_parse(json_node_get_string(date), &day->date)) {
        return invalid(error, "Entry %u in “daily_stats” has no valid date.",
                       index + 1);
    }
    for (size_t i = 0; i < G_N_ELEMENTS(COUNTERS); i++) {
        int64_t value = 0;
        bool found = false;
        if (!read_int(object, COUNTERS[i].key, &value, &found, error)) {
            return false;
        }
        if (value < 0 || value > MAX_COUNT) {
            return invalid(error, "“%s” is out of range for %s.",
                           COUNTERS[i].key, json_node_get_string(date));
        }
        *int64_at(day, COUNTERS[i].offset) = value;
    }
    return true;
}

static bool read_days(JsonArray *array, BlinkStats *from_file, GError **error) {
    for (guint i = 0; i < json_array_get_length(array); i++) {
        BlinkDailyStats day = {0};
        if (!read_day(json_array_get_element(array, i), i, &day, error)) {
            return false;
        }
        (void)blink_stats_merge_day(from_file, &day);
    }
    return true;
}

static char *format_number(int64_t value, Unit unit) {
    if (unit == UNIT_ML) {
        return g_strdup_printf("%lld ml", (long long)value);
    }
    return value % 60 == 0
               ? g_strdup_printf("%lld min", (long long)(value / 60))
               : g_strdup_printf("%lld s", (long long)value);
}

static void add_number_change(GPtrArray *changes,
                              const char *label,
                              int64_t before,
                              int64_t after,
                              Unit unit) {
    if (before != after) {
        g_autofree char *old_text = format_number(before, unit);
        g_autofree char *new_text = format_number(after, unit);
        g_ptr_array_add(changes, g_strdup_printf("%s: %s → %s", label, old_text,
                                                 new_text));
    }
}

static GPtrArray *describe_changes(const BlinkBackupSettings *before,
                                   const BlinkBackupSettings *after) {
    GPtrArray *changes = g_ptr_array_new_with_free_func(g_free);
    for (size_t i = 0; i < G_N_ELEMENTS(DURATIONS); i++) {
        add_number_change(changes, DURATIONS[i].label,
                          int64_value(before, DURATIONS[i].offset),
                          int64_value(after, DURATIONS[i].offset),
                          UNIT_SECONDS);
    }
    add_number_change(changes, "Daily water goal", before->water_goal_ml,
                      after->water_goal_ml, UNIT_ML);
    for (size_t i = 0; i < G_N_ELEMENTS(BOOLS); i++) {
        bool now = bool_value(after, BOOLS[i].offset);
        if (bool_value(before, BOOLS[i].offset) != now) {
            g_ptr_array_add(changes, g_strdup_printf("%s: %s", BOOLS[i].label,
                                                     now ? "on" : "off"));
        }
    }
    if (strcmp(before->config.break_note, after->config.break_note) != 0) {
        g_ptr_array_add(changes,
                        after->config.break_note[0] == '\0'
                            ? g_strdup("Personal break note: removed")
                            : g_strdup_printf("Personal break note: “%s”",
                                              after->config.break_note));
    }
    return changes;
}

static bool read_document(JsonNode *root,
                          BlinkBackupSettings *settings,
                          BlinkStats *from_file,
                          int *skipped,
                          GError **error) {
    if (root == NULL || !JSON_NODE_HOLDS_OBJECT(root)) {
        return invalid(error, "This is not a Blink backup.");
    }
    JsonObject *object = json_node_get_object(root);

    int64_t version = 0;
    bool found = false;
    if (!read_int(object, "schema_version", &version, &found, error)) {
        return false;
    }
    if (!found || version < 1) {
        return invalid(error, "This is not a Blink backup.");
    }
    if (version > BLINK_BACKUP_SCHEMA_VERSION) {
        g_set_error_literal(
            error, BLINK_BACKUP_ERROR, BLINK_BACKUP_ERROR_NEWER_VERSION,
            "This backup was made by a newer version of Blink. Update Blink "
            "and try again.");
        return false;
    }

    JsonNode *settings_node = json_object_get_member(object, "settings");
    JsonNode *days_node = json_object_get_member(object, "daily_stats");
    if (settings_node == NULL && days_node == NULL) {
        return invalid(error, "This backup has no settings or stats.");
    }
    if (settings_node != NULL) {
        if (!JSON_NODE_HOLDS_OBJECT(settings_node)) {
            return invalid(error, "“settings” is not an object.");
        }
        if (!read_settings(json_node_get_object(settings_node), settings,
                           skipped, error)) {
            return false;
        }
    }
    if (days_node != NULL) {
        if (!JSON_NODE_HOLDS_ARRAY(days_node)) {
            return invalid(error, "“daily_stats” is not a list.");
        }
        return read_days(json_node_get_array(days_node), from_file, error);
    }
    return true;
}

bool blink_backup_plan(BlinkBackupPlan *plan,
                       const char *data,
                       gsize length,
                       const BlinkBackupSettings *current,
                       const BlinkStats *stats,
                       GError **error) {
    memset(plan, 0, sizeof(*plan));
    if (length > BLINK_BACKUP_MAX_BYTES) {
        g_set_error_literal(error, BLINK_BACKUP_ERROR,
                            BLINK_BACKUP_ERROR_TOO_LARGE,
                            "This file is too large to be a Blink backup.");
        return false;
    }
    if (length == 0 || !g_utf8_validate(data, (gssize)length, NULL) ||
        !nesting_is_safe(data, length)) {
        return invalid(error, "This is not a Blink backup.");
    }

    g_autoptr(JsonParser) parser = json_parser_new();
    if (!json_parser_load_from_data(parser, data, (gssize)length, NULL)) {
        return invalid(error, "This file is damaged or is not a Blink backup.");
    }

    BlinkBackupSettings settings = *current;
    BlinkStats from_file;
    blink_stats_init(&from_file, stats->today);
    int skipped = 0;
    bool ok = read_document(json_parser_get_root(parser), &settings, &from_file,
                            &skipped, error);
    if (ok) {
        plan->settings = settings;
        plan->settings_skipped = skipped;
        plan->setting_changes = describe_changes(current, &settings);
        plan->days_in_file = (int)from_file.days->len;
        blink_stats_init(&plan->stats, stats->today);
        plan->stats.active_ms_remainder = stats->active_ms_remainder;
        g_array_append_vals(plan->stats.days, stats->days->data,
                            stats->days->len);
        for (guint i = 0; i < from_file.days->len; i++) {
            switch (blink_stats_merge_day(
                &plan->stats,
                &g_array_index(from_file.days, BlinkDailyStats, i))) {
            case BLINK_STATS_DAY_ADDED:
                plan->days_added++;
                break;
            case BLINK_STATS_DAY_UPDATED:
                plan->days_updated++;
                break;
            case BLINK_STATS_DAY_UNCHANGED:
                break;
            }
        }
    }
    blink_stats_clear(&from_file);
    return ok;
}

bool blink_backup_plan_has_changes(const BlinkBackupPlan *plan) {
    return (plan->setting_changes != NULL && plan->setting_changes->len > 0) ||
           plan->days_added > 0 || plan->days_updated > 0;
}

void blink_backup_plan_clear(BlinkBackupPlan *plan) {
    if (plan == NULL) {
        return;
    }
    g_clear_pointer(&plan->setting_changes, g_ptr_array_unref);
    blink_stats_clear(&plan->stats);
}
