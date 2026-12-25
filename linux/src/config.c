#include "config.h"

#include "timer.h"

#include <errno.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>

#define BLINK_CONFIG_GROUP "blink"

static int64_t sanitize_range(int64_t value,
                              int64_t min_val,
                              int64_t max_val,
                              int64_t fallback) {
    if (value < min_val || value > max_val) {
        return fallback;
    }
    return value;
}

static int64_t read_int64_clamped(GKeyFile *kf,
                                  const char *key,
                                  int64_t min_val,
                                  int64_t max_val,
                                  int64_t fallback) {
    if (!g_key_file_has_key(kf, BLINK_CONFIG_GROUP, key, NULL)) {
        return fallback;
    }

    GError *error = NULL;
    gint64 val = g_key_file_get_int64(kf, BLINK_CONFIG_GROUP, key, &error);
    if (error != NULL) {
        g_warning("blink: invalid integer for '%s': %s; using default", key,
                  error->message);
        g_error_free(error);
        return fallback;
    }

    return sanitize_range((int64_t)val, min_val, max_val, fallback);
}

static bool read_bool_safe(GKeyFile *kf, const char *key, bool fallback) {
    if (!g_key_file_has_key(kf, BLINK_CONFIG_GROUP, key, NULL)) {
        return fallback;
    }

    GError *error = NULL;
    gboolean val = g_key_file_get_boolean(kf, BLINK_CONFIG_GROUP, key, &error);
    if (error != NULL) {
        g_warning("blink: invalid boolean for '%s': %s; using default", key,
                  error->message);
        g_error_free(error);
        return fallback;
    }

    return val != FALSE;
}

void blink_config_set_defaults(BlinkConfig *cfg) {
    if (cfg == NULL) {
        return;
    }

    cfg->work_seconds = BLINK_DEFAULT_WORK_SECONDS;
    cfg->break_seconds = BLINK_DEFAULT_BREAK_SECONDS;
    cfg->snooze_seconds = BLINK_DEFAULT_SNOOZE_SECONDS;
    cfg->idle_pause_seconds = BLINK_DEFAULT_IDLE_PAUSE_SECONDS;
    cfg->idle_reset_seconds = BLINK_DEFAULT_IDLE_RESET_SECONDS;
    cfg->sound_enabled = false;
    cfg->strict_mode = false;
    cfg->stretch_reminder_enabled = false;
    cfg->rotating_prompts = true;
    cfg->start_on_login = false;
}

void blink_config_sanitize(BlinkConfig *cfg) {
    if (cfg == NULL) {
        return;
    }

    cfg->work_seconds = sanitize_range(
        cfg->work_seconds, BLINK_CONFIG_MIN_WORK_SECONDS,
        BLINK_CONFIG_MAX_WORK_SECONDS, BLINK_DEFAULT_WORK_SECONDS);
    cfg->break_seconds = sanitize_range(
        cfg->break_seconds, BLINK_CONFIG_MIN_BREAK_SECONDS,
        BLINK_CONFIG_MAX_BREAK_SECONDS, BLINK_DEFAULT_BREAK_SECONDS);
    cfg->snooze_seconds = sanitize_range(
        cfg->snooze_seconds, BLINK_CONFIG_MIN_SNOOZE_SECONDS,
        BLINK_CONFIG_MAX_SNOOZE_SECONDS, BLINK_DEFAULT_SNOOZE_SECONDS);
    cfg->idle_pause_seconds = sanitize_range(
        cfg->idle_pause_seconds, BLINK_CONFIG_MIN_IDLE_SECONDS,
        BLINK_CONFIG_MAX_IDLE_SECONDS, BLINK_DEFAULT_IDLE_PAUSE_SECONDS);
    cfg->idle_reset_seconds = sanitize_range(
        cfg->idle_reset_seconds, BLINK_CONFIG_MIN_IDLE_SECONDS,
        BLINK_CONFIG_MAX_IDLE_SECONDS, BLINK_DEFAULT_IDLE_RESET_SECONDS);

    if (cfg->idle_reset_seconds < cfg->idle_pause_seconds) {
        cfg->idle_reset_seconds =
            BLINK_DEFAULT_IDLE_RESET_SECONDS >= cfg->idle_pause_seconds
                ? BLINK_DEFAULT_IDLE_RESET_SECONDS
                : cfg->idle_pause_seconds;
    }
}

char *blink_config_default_path(void) {
    return g_build_filename(g_get_user_config_dir(), "blink", "config.ini",
                            NULL);
}

bool blink_config_load(BlinkConfig *cfg, const char *path) {
    if (cfg == NULL) {
        return false;
    }

    blink_config_set_defaults(cfg);

    char *owned_path = NULL;
    const char *target_path = path;
    if (target_path == NULL) {
        owned_path = blink_config_default_path();
        target_path = owned_path;
    }

    GKeyFile *kf = g_key_file_new();
    GError *error = NULL;
    if (!g_key_file_load_from_file(kf, target_path, G_KEY_FILE_NONE, &error)) {
        if (error != NULL &&
            !g_error_matches(error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
            g_warning("blink: failed to load config '%s': %s; using defaults",
                      target_path, error->message);
        }
        g_clear_error(&error);
        g_key_file_unref(kf);
        g_free(owned_path);
        return false;
    }

    cfg->work_seconds = read_int64_clamped(
        kf, "work_seconds", BLINK_CONFIG_MIN_WORK_SECONDS,
        BLINK_CONFIG_MAX_WORK_SECONDS, BLINK_DEFAULT_WORK_SECONDS);
    cfg->break_seconds = read_int64_clamped(
        kf, "break_seconds", BLINK_CONFIG_MIN_BREAK_SECONDS,
        BLINK_CONFIG_MAX_BREAK_SECONDS, BLINK_DEFAULT_BREAK_SECONDS);
    cfg->snooze_seconds = read_int64_clamped(
        kf, "snooze_seconds", BLINK_CONFIG_MIN_SNOOZE_SECONDS,
        BLINK_CONFIG_MAX_SNOOZE_SECONDS, BLINK_DEFAULT_SNOOZE_SECONDS);
    cfg->idle_pause_seconds = read_int64_clamped(
        kf, "idle_pause_seconds", BLINK_CONFIG_MIN_IDLE_SECONDS,
        BLINK_CONFIG_MAX_IDLE_SECONDS, BLINK_DEFAULT_IDLE_PAUSE_SECONDS);
    cfg->idle_reset_seconds = read_int64_clamped(
        kf, "idle_reset_seconds", BLINK_CONFIG_MIN_IDLE_SECONDS,
        BLINK_CONFIG_MAX_IDLE_SECONDS, BLINK_DEFAULT_IDLE_RESET_SECONDS);
    cfg->sound_enabled = read_bool_safe(kf, "sound_enabled", false);
    cfg->strict_mode = read_bool_safe(kf, "strict_mode", false);
    cfg->stretch_reminder_enabled =
        read_bool_safe(kf, "stretch_reminder_enabled", false);
    cfg->rotating_prompts = read_bool_safe(kf, "rotating_prompts", true);
    cfg->start_on_login = read_bool_safe(kf, "start_on_login", false);

    blink_config_sanitize(cfg);

    g_key_file_unref(kf);
    g_free(owned_path);
    return true;
}

bool blink_config_save(const BlinkConfig *cfg, const char *path) {
    if (cfg == NULL) {
        return false;
    }

    BlinkConfig clean = *cfg;
    blink_config_sanitize(&clean);

    char *owned_path = NULL;
    const char *target_path = path;
    if (target_path == NULL) {
        owned_path = blink_config_default_path();
        target_path = owned_path;
    }

    char *dir = g_path_get_dirname(target_path);
    if (g_mkdir_with_parents(dir, 0755) != 0) {
        g_warning("blink: failed to create config directory '%s'", dir);
        g_free(dir);
        g_free(owned_path);
        return false;
    }
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_set_int64(kf, BLINK_CONFIG_GROUP, "work_seconds",
                         clean.work_seconds);
    g_key_file_set_int64(kf, BLINK_CONFIG_GROUP, "break_seconds",
                         clean.break_seconds);
    g_key_file_set_int64(kf, BLINK_CONFIG_GROUP, "snooze_seconds",
                         clean.snooze_seconds);
    g_key_file_set_int64(kf, BLINK_CONFIG_GROUP, "idle_pause_seconds",
                         clean.idle_pause_seconds);
    g_key_file_set_int64(kf, BLINK_CONFIG_GROUP, "idle_reset_seconds",
                         clean.idle_reset_seconds);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "sound_enabled",
                           clean.sound_enabled);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "strict_mode",
                           clean.strict_mode);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "stretch_reminder_enabled",
                           clean.stretch_reminder_enabled);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "rotating_prompts",
                           clean.rotating_prompts);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "start_on_login",
                           clean.start_on_login);

    gsize length = 0;
    GError *error = NULL;
    char *data = g_key_file_to_data(kf, &length, &error);
    bool ok = false;
    if (data != NULL) {
        ok = g_file_set_contents(target_path, data, (gssize)length, &error);
        if (!ok && error != NULL) {
            g_warning("blink: failed to save config '%s': %s", target_path,
                      error->message);
        }
    }

    g_clear_error(&error);
    g_free(data);
    g_key_file_unref(kf);
    g_free(owned_path);
    return ok;
}

static char *quote_desktop_exec(const char *exec_path) {
    GString *out = g_string_new(NULL);
    bool needs_quote = (strpbrk(exec_path, " \t\n\"'\\><~|&;$*?#()`") != NULL);

    if (needs_quote) {
        g_string_append_c(out, '"');
    }
    for (const char *p = exec_path; *p != '\0'; p++) {
        if (*p == '%') {
            g_string_append(out, "%%");
        } else if (needs_quote &&
                   (*p == '"' || *p == '`' || *p == '$' || *p == '\\')) {
            g_string_append_c(out, '\\');
            g_string_append_c(out, *p);
        } else {
            g_string_append_c(out, *p);
        }
    }
    if (needs_quote) {
        g_string_append_c(out, '"');
    }
    return g_string_free(out, FALSE);
}

char *blink_autostart_desktop_path(void) {
    return g_build_filename(g_get_user_config_dir(), "autostart",
                            "io.github.francescaclementine.blink.desktop", NULL);
}

bool blink_autostart_set_enabled(bool enabled,
                                 const char *exec_path,
                                 const char *desktop_path) {
    char *owned_path = NULL;
    const char *target_path = desktop_path;
    if (target_path == NULL) {
        owned_path = blink_autostart_desktop_path();
        target_path = owned_path;
    }

    if (!enabled) {
        int rc = g_unlink(target_path);
        bool ok = (rc == 0 || errno == ENOENT);
        if (!ok) {
            g_warning("blink: failed to remove autostart file '%s': %s",
                      target_path, g_strerror(errno));
        }
        g_free(owned_path);
        return ok;
    }

    char *owned_exec = NULL;
    const char *target_exec = exec_path;
    if (target_exec == NULL || target_exec[0] == '\0') {
        const char *appimage_path = g_getenv("APPIMAGE");
        if (appimage_path != NULL && appimage_path[0] != '\0') {
            target_exec = appimage_path;
        } else {
            owned_exec = g_file_read_link("/proc/self/exe", NULL);
            target_exec = (owned_exec != NULL) ? owned_exec : "blink";
        }
    }

    char *dir = g_path_get_dirname(target_path);
    if (g_mkdir_with_parents(dir, 0755) != 0) {
        g_warning("blink: failed to create autostart directory '%s'", dir);
        g_free(dir);
        g_free(owned_exec);
        g_free(owned_path);
        return false;
    }
    g_free(dir);

    char *quoted_exec = quote_desktop_exec(target_exec);
    char *content = g_strdup_printf(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Blink\n"
        "Comment=20-20-20 eye break reminder\n"
        "Exec=%s\n"
        "Terminal=false\n"
        "X-GNOME-Autostart-enabled=true\n",
        quoted_exec);

    GError *error = NULL;
    bool ok = g_file_set_contents(target_path, content, -1, &error);
    if (!ok && error != NULL) {
        g_warning("blink: failed to write autostart file '%s': %s", target_path,
                  error->message);
    }

    g_clear_error(&error);
    g_free(content);
    g_free(quoted_exec);
    g_free(owned_exec);
    g_free(owned_path);
    return ok;
}
