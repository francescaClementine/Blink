#include "config.h"

#include "timer.h"

#include <errno.h>
#include <gio/gio.h>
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

static void sanitize_hook_cmd(char *buf, size_t capacity) {
    if (buf == NULL || capacity == 0) {
        return;
    }
    buf[capacity - 1] = '\0';
    if (strpbrk(buf, "\r\n") != NULL || !g_utf8_validate(buf, -1, NULL)) {
        buf[0] = '\0';
        return;
    }
    g_strstrip(buf);
}

static void read_hook_cmd(GKeyFile *kf,
                          const char *key,
                          char *dst,
                          size_t capacity) {
    if (!g_key_file_has_key(kf, BLINK_CONFIG_GROUP, key, NULL)) {
        return;
    }

    GError *str_err = NULL;
    char *val = g_key_file_get_string(kf, BLINK_CONFIG_GROUP, key, &str_err);
    if (str_err != NULL) {
        g_warning("blink: invalid string for '%s': %s; using default", key,
                  str_err->message);
        g_error_free(str_err);
        return;
    }
    if (val != NULL) {
        if (strlen(val) >= capacity) {
            g_warning("blink: '%s' exceeds max length; ignoring", key);
        } else if (strpbrk(val, "\r\n") != NULL ||
                   !g_utf8_validate(val, -1, NULL)) {
            g_warning("blink: '%s' must be a single valid UTF-8 line; ignoring",
                      key);
        } else {
            g_strlcpy(dst, val, capacity);
            g_strstrip(dst);
        }
        g_free(val);
    }
}

/* Store a single line of valid UTF-8, limited by characters rather than bytes. */
void blink_config_set_break_note(BlinkConfig *cfg, const char *text) {
    if (cfg == NULL) {
        return;
    }
    char result[BLINK_BREAK_NOTE_CAPACITY] = {0};
    if (text != NULL && g_utf8_validate(text, -1, NULL)) {
        size_t used = 0;
        unsigned int count = 0;
        bool space_pending = false;
        for (const char *p = text; *p != '\0' && count < BLINK_BREAK_NOTE_MAX_CHARS;
             p = g_utf8_next_char(p)) {
            gunichar ch = g_utf8_get_char(p);
            if (g_unichar_isspace(ch)) {
                space_pending = used > 0;
                continue;
            }
            if (space_pending) {
                result[used++] = ' ';
                count++;
                space_pending = false;
                if (count == BLINK_BREAK_NOTE_MAX_CHARS) {
                    break;
                }
            }
            used += (size_t)g_unichar_to_utf8(ch, result + used);
            count++;
        }
        if (used > 0 && result[used - 1] == ' ') {
            used--;
        }
        result[used] = '\0';
    }
    memcpy(cfg->break_note, result, sizeof(result));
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
    cfg->sound_path[0] = '\0';
    cfg->strict_mode = false;
    cfg->stretch_reminder_enabled = false;
    cfg->rotating_prompts = true;
    cfg->start_on_login = false;
    cfg->break_note[0] = '\0';
    cfg->on_break_start[0] = '\0';
    cfg->on_break_end[0] = '\0';
}

void blink_config_sanitize(BlinkConfig *cfg) {
    if (cfg == NULL) {
        return;
    }

    cfg->break_note[BLINK_BREAK_NOTE_CAPACITY - 1] = '\0';
    blink_config_set_break_note(cfg, cfg->break_note);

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

    cfg->sound_path[sizeof(cfg->sound_path) - 1] = '\0';
    sanitize_hook_cmd(cfg->on_break_start, sizeof(cfg->on_break_start));
    sanitize_hook_cmd(cfg->on_break_end, sizeof(cfg->on_break_end));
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
    if (g_key_file_has_key(kf, BLINK_CONFIG_GROUP, "sound_path", NULL)) {
        GError *str_err = NULL;
        char *sound_path =
            g_key_file_get_string(kf, BLINK_CONFIG_GROUP, "sound_path", &str_err);
        if (str_err != NULL) {
            g_warning("blink: invalid string for 'sound_path': %s; using default",
                      str_err->message);
            g_error_free(str_err);
        } else if (sound_path != NULL) {
            if (strlen(sound_path) >= sizeof(cfg->sound_path)) {
                g_warning("blink: 'sound_path' exceeds max length; using default");
            } else {
                g_strlcpy(cfg->sound_path, sound_path, sizeof(cfg->sound_path));
            }
            g_free(sound_path);
        }
    }
    cfg->strict_mode = read_bool_safe(kf, "strict_mode", false);
    cfg->stretch_reminder_enabled =
        read_bool_safe(kf, "stretch_reminder_enabled", false);
    cfg->rotating_prompts = read_bool_safe(kf, "rotating_prompts", true);
    cfg->start_on_login = read_bool_safe(kf, "start_on_login", false);
    char *note = g_key_file_get_string(kf, BLINK_CONFIG_GROUP, "break_note", NULL);
    blink_config_set_break_note(cfg, note);
    g_free(note);
    read_hook_cmd(kf, "on_break_start", cfg->on_break_start,
                  sizeof(cfg->on_break_start));
    read_hook_cmd(kf, "on_break_end", cfg->on_break_end,
                  sizeof(cfg->on_break_end));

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
    if (clean.sound_path[0] != '\0') {
        g_key_file_set_string(kf, BLINK_CONFIG_GROUP, "sound_path",
                              clean.sound_path);
    }
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "strict_mode",
                           clean.strict_mode);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "stretch_reminder_enabled",
                           clean.stretch_reminder_enabled);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "rotating_prompts",
                           clean.rotating_prompts);
    g_key_file_set_boolean(kf, BLINK_CONFIG_GROUP, "start_on_login",
                           clean.start_on_login);

    g_key_file_set_string(kf, BLINK_CONFIG_GROUP, "break_note", clean.break_note);
    if (clean.on_break_start[0] != '\0') {
        g_key_file_set_string(kf, BLINK_CONFIG_GROUP, "on_break_start",
                              clean.on_break_start);
    }
    if (clean.on_break_end[0] != '\0') {
        g_key_file_set_string(kf, BLINK_CONFIG_GROUP, "on_break_end",
                              clean.on_break_end);
    }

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

bool blink_running_in_flatpak(void)
{
    const char *flatpak_id = g_getenv("FLATPAK_ID");
    return (flatpak_id != NULL && flatpak_id[0] != '\0') ||
           g_file_test("/.flatpak-info", G_FILE_TEST_EXISTS);
}

GVariant *blink_background_portal_options(bool enabled, const char *handle_token)
{
    GVariantBuilder builder;
    g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&builder, "{sv}", "handle_token",
                          g_variant_new_string(handle_token));
    g_variant_builder_add(&builder, "{sv}", "reason",
                          g_variant_new_string("Start Blink when you log in so eye break reminders run automatically."));
    g_variant_builder_add(&builder, "{sv}", "autostart",
                          g_variant_new_boolean(enabled));
    g_variant_builder_add(&builder, "{sv}", "dbus-activatable",
                          g_variant_new_boolean(FALSE));
    return g_variant_builder_end(&builder);
}

typedef struct {
    GDBusConnection *connection;
    guint subscription_id;
    gint ref_count;
    bool enabled;
    bool response_seen;
} BackgroundPortalRequest;

static void background_portal_request_finish(BackgroundPortalRequest *request,
                                             bool unsubscribe)
{
    if (unsubscribe && request->subscription_id != 0) {
        g_dbus_connection_signal_unsubscribe(request->connection,
                                             request->subscription_id);
        request->subscription_id = 0;
    }
    if (g_atomic_int_dec_and_test(&request->ref_count)) {
        g_object_unref(request->connection);
        g_free(request);
    }
}

static void reconcile_start_on_login(bool actual)
{
    BlinkConfig cfg;
    blink_config_load(&cfg, NULL);
    if (cfg.start_on_login != actual) {
        cfg.start_on_login = actual;
        blink_config_save(&cfg, NULL);
    }
}

static void on_background_portal_response(GDBusConnection *connection G_GNUC_UNUSED,
                                          const char *sender_name G_GNUC_UNUSED,
                                          const char *object_path G_GNUC_UNUSED,
                                          const char *interface_name G_GNUC_UNUSED,
                                          const char *signal_name G_GNUC_UNUSED,
                                          GVariant *parameters,
                                          gpointer user_data)
{
    BackgroundPortalRequest *request = user_data;
    guint32 response = 1;
    g_autoptr(GVariant) results = NULL;
    gboolean autostart = FALSE;
    g_variant_get(parameters, "(u@a{sv})", &response, &results);
    bool has_autostart = results != NULL &&
                         g_variant_lookup(results, "autostart", "b", &autostart);
    bool actual = has_autostart ? (bool)autostart : !request->enabled;
    request->response_seen = true;
    if (response != 0 || actual != request->enabled) {
        g_warning("blink: Background portal did not %s autostart",
                  request->enabled ? "enable" : "disable");
        reconcile_start_on_login(actual);
    }
    background_portal_request_finish(request, true);
}

static void on_background_portal_call(GObject *source,
                                      GAsyncResult *result,
                                      gpointer user_data)
{
    BackgroundPortalRequest *request = user_data;
    g_autoptr(GError) error = NULL;
    g_autoptr(GVariant) reply =
        g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &error);
    if (reply == NULL && !request->response_seen) {
        g_warning("blink: Background portal request failed: %s", error->message);
        reconcile_start_on_login(!request->enabled);
        background_portal_request_finish(request, true);
        return;
    }
    background_portal_request_finish(request, false);
}

static bool blink_autostart_set_enabled_portal(bool enabled)
{
    g_autoptr(GError) error = NULL;
    GDBusConnection *connection = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (connection == NULL) {
        g_warning("blink: could not connect to the session bus: %s", error->message);
        return false;
    }
    const char *unique_name = g_dbus_connection_get_unique_name(connection);
    if (unique_name == NULL || unique_name[0] != ':') {
        g_warning("blink: session bus connection has no unique name");
        g_object_unref(connection);
        return false;
    }
    g_autofree char *sender = g_strdup(unique_name + 1);
    g_strdelimit(sender, ".", '_');
    g_autofree char *token = g_strdup_printf("blink_%u", g_random_int());
    g_autofree char *request_path = g_strdup_printf(
        "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    BackgroundPortalRequest *request = g_new0(BackgroundPortalRequest, 1);
    request->connection = connection;
    request->enabled = enabled;
    request->ref_count = 2;
    request->subscription_id = g_dbus_connection_signal_subscribe(
        connection, "org.freedesktop.portal.Desktop",
        "org.freedesktop.portal.Request", "Response", request_path, NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_background_portal_response, request, NULL);
    g_dbus_connection_call(
        connection, "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Background",
        "RequestBackground",
        g_variant_new("(s@a{sv})", "",
                      blink_background_portal_options(enabled, token)),
        G_VARIANT_TYPE("(o)"), G_DBUS_CALL_FLAGS_NONE, -1, NULL,
        on_background_portal_call, request);
    return true;
}

bool blink_autostart_set_enabled(bool enabled,
                                 const char *exec_path,
                                 const char *desktop_path) {
    if (desktop_path == NULL && blink_running_in_flatpak()) {
        return blink_autostart_set_enabled_portal(enabled);
    }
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
