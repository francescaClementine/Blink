#include "config.h"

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

static void assert_defaults(const BlinkConfig *cfg) {
    CHECK(cfg->work_seconds == 1200);
    CHECK(cfg->break_seconds == 20);
    CHECK(cfg->snooze_seconds == 300);
    CHECK(cfg->idle_pause_seconds == 120);
    CHECK(cfg->idle_reset_seconds == 300);
    CHECK(!cfg->sound_enabled);
    CHECK(cfg->sound_path[0] == '\0');
    CHECK(!cfg->strict_mode);
    CHECK(!cfg->stretch_reminder_enabled);
    CHECK(cfg->rotating_prompts);
    CHECK(!cfg->start_on_login);
    CHECK(cfg->break_note[0] == '\0');
    CHECK(!cfg->care_breathing);
    CHECK(!cfg->care_hydration);
    CHECK(cfg->desk_check == 0);
}

static void test_defaults_and_null_guards(void) {
    BlinkConfig cfg;
    blink_config_set_defaults(&cfg);
    assert_defaults(&cfg);

    blink_config_set_defaults(NULL);
    blink_config_sanitize(NULL);
    CHECK(!blink_config_load(NULL, "/nonexistent"));
    CHECK(!blink_config_save(NULL, "/nonexistent"));

    char *path = blink_config_default_path();
    CHECK(path != NULL);
    CHECK(g_str_has_suffix(path, "/blink/config.ini"));
    g_free(path);
}

static void test_save_and_load_roundtrip(const char *tmp_dir) {
    char *path = g_build_filename(tmp_dir, "nested", "blink", "config.ini",
                                  NULL);
    BlinkConfig saved = {
        .work_seconds = 1500,
        .break_seconds = 30,
        .snooze_seconds = 600,
        .idle_pause_seconds = 180,
        .idle_reset_seconds = 420,
        .sound_enabled = true,
        .sound_path = "/usr/share/sounds/freedesktop/stereo/complete.oga",
        .strict_mode = true,
        .stretch_reminder_enabled = true,
        .rotating_prompts = false,
        .start_on_login = true,
    };

    CHECK(blink_config_save(&saved, path));

    BlinkConfig loaded;
    CHECK(blink_config_load(&loaded, path));
    CHECK(loaded.work_seconds == 1500);
    CHECK(loaded.break_seconds == 30);
    CHECK(loaded.snooze_seconds == 600);
    CHECK(loaded.idle_pause_seconds == 180);
    CHECK(loaded.idle_reset_seconds == 420);
    CHECK(loaded.sound_enabled);
    CHECK(strcmp(loaded.sound_path,
                 "/usr/share/sounds/freedesktop/stereo/complete.oga") == 0);
    CHECK(loaded.strict_mode);
    CHECK(loaded.stretch_reminder_enabled);
    CHECK(!loaded.rotating_prompts);
    CHECK(loaded.start_on_login);

    /* Save sanitizes out-of-range values before writing. */
    BlinkConfig bad = {
        .work_seconds = -10,
        .break_seconds = 99999,
        .snooze_seconds = 0,
        .idle_pause_seconds = 600,
        .idle_reset_seconds = 100,
        .sound_enabled = true,
        .strict_mode = false,
        .start_on_login = false,
    };
    CHECK(blink_config_save(&bad, path));
    CHECK(blink_config_load(&loaded, path));
    CHECK(loaded.work_seconds == 1200);
    CHECK(loaded.break_seconds == 20);
    CHECK(loaded.snooze_seconds == 300);
    CHECK(loaded.idle_pause_seconds == 600);
    CHECK(loaded.idle_reset_seconds == 600);
    CHECK(loaded.sound_enabled);
    CHECK(loaded.sound_path[0] == '\0');

    g_unlink(path);
    char *nested_blink = g_path_get_dirname(path);
    char *nested = g_path_get_dirname(nested_blink);
    g_rmdir(nested_blink);
    g_rmdir(nested);
    g_free(nested);
    g_free(nested_blink);
    g_free(path);
}

static void test_break_note(const char *tmp_dir) {
    BlinkConfig cfg;
    blink_config_set_defaults(&cfg);
    blink_config_set_break_note(&cfg, "  Sit up\nstraight  ");
    CHECK(strcmp(cfg.break_note, "Sit up straight") == 0);
    blink_config_set_break_note(&cfg, " \t\n ");
    CHECK(cfg.break_note[0] == '\0');
    blink_config_set_break_note(&cfg, "\xff");
    CHECK(cfg.break_note[0] == '\0');

    GString *long_note = g_string_new(NULL);
    for (int i = 0; i < 130; i++) {
        g_string_append_unichar(long_note, 0x1f642);
    }
    blink_config_set_break_note(&cfg, long_note->str);
    CHECK(g_utf8_validate(cfg.break_note, -1, NULL));
    CHECK(g_utf8_strlen(cfg.break_note, -1) == BLINK_BREAK_NOTE_MAX_CHARS);
    g_string_free(long_note, TRUE);

    char *path = g_build_filename(tmp_dir, "note.ini", NULL);
    blink_config_set_break_note(&cfg, "Rest your jaw");
    CHECK(blink_config_save(&cfg, path));
    BlinkConfig loaded;
    CHECK(blink_config_load(&loaded, path));
    CHECK(strcmp(loaded.break_note, "Rest your jaw") == 0);
    blink_config_set_break_note(&loaded, "");
    CHECK(blink_config_save(&loaded, path));
    CHECK(blink_config_load(&cfg, path));
    CHECK(cfg.break_note[0] == '\0');
    CHECK(g_file_set_contents(path, "[blink]\nwork_seconds=900\n", -1, NULL));
    CHECK(blink_config_load(&cfg, path));
    CHECK(cfg.break_note[0] == '\0');
    g_unlink(path);
    g_free(path);
}

static void test_onboarding(const char *tmp_dir) {
    char *path = g_build_filename(tmp_dir, "onboarding.ini", NULL);
    BlinkConfig cfg;

    /* A fresh install has no file yet, so setup is offered. */
    CHECK(!blink_config_load(&cfg, path));
    CHECK(!cfg.onboarding_done);

    cfg.onboarding_done = true;
    cfg.care_breathing = true;
    cfg.care_hydration = true;
    cfg.desk_check = 0x5;
    CHECK(blink_config_save(&cfg, path));
    BlinkConfig loaded;
    CHECK(blink_config_load(&loaded, path));
    CHECK(loaded.onboarding_done);
    CHECK(loaded.care_breathing);
    CHECK(loaded.care_hydration);
    CHECK(loaded.desk_check == 0x5);

    cfg.onboarding_done = false;
    CHECK(blink_config_save(&cfg, path));
    CHECK(blink_config_load(&loaded, path));
    CHECK(!loaded.onboarding_done);

    /* Files from before onboarding belong to people who already use Blink. */
    CHECK(g_file_set_contents(path, "[blink]\nwork_seconds=1500\n", -1, NULL));
    CHECK(blink_config_load(&loaded, path));
    CHECK(loaded.onboarding_done);
    CHECK(loaded.work_seconds == 1500);

    CHECK(g_file_set_contents(path, "[blink]\ndesk_check=99\n", -1, NULL));
    CHECK(blink_config_load(&loaded, path));
    CHECK(loaded.desk_check == 0);

    GLogFunc old_handler =
        g_log_set_default_handler(ignore_warnings, NULL);
    CHECK(g_file_set_contents(path, "not a key file", -1, NULL));
    CHECK(!blink_config_load(&loaded, path));
    CHECK(loaded.onboarding_done);
    g_log_set_default_handler(old_handler, NULL);

    g_unlink(path);
    g_free(path);
}

static void test_missing_and_broken_configs(const char *tmp_dir) {
    BlinkConfig cfg;

    /* Missing file returns false and leaves defaults intact. */
    char *missing = g_build_filename(tmp_dir, "does-not-exist.ini", NULL);
    cfg.work_seconds = 99;
    CHECK(!blink_config_load(&cfg, missing));
    assert_defaults(&cfg);
    g_free(missing);

    guint handler_id = g_log_set_handler(NULL, G_LOG_LEVEL_WARNING,
                                         ignore_warnings, NULL);

    /* Malformed INI syntax falls back to defaults. */
    char *corrupt = g_build_filename(tmp_dir, "corrupt.ini", NULL);
    const char *garbage = "not valid ini [[[[\n=no-group\n";
    CHECK(g_file_set_contents(corrupt, garbage, -1, NULL));
    CHECK(!blink_config_load(&cfg, corrupt));
    assert_defaults(&cfg);
    g_unlink(corrupt);
    g_free(corrupt);

    /* Empty file succeeds with defaults. */
    char *empty = g_build_filename(tmp_dir, "empty.ini", NULL);
    CHECK(g_file_set_contents(empty, "", 0, NULL));
    CHECK(blink_config_load(&cfg, empty));
    assert_defaults(&cfg);
    g_unlink(empty);
    g_free(empty);

    /* Mixed valid + invalid keys keep valid keys and default broken ones. */
    char *partial = g_build_filename(tmp_dir, "partial.ini", NULL);
    const char *partial_ini = "[blink]\n"
                              "work_seconds=900\n"
                              "break_seconds=notanumber\n"
                              "snooze_seconds=-5\n"
                              "idle_pause_seconds=240\n"
                              "idle_reset_seconds=120\n"
                              "sound_enabled=maybe\n"
                              "rotating_prompts=notabool\n"
                              "strict_mode=true\n";
    CHECK(g_file_set_contents(partial, partial_ini, -1, NULL));
    CHECK(blink_config_load(&cfg, partial));
    CHECK(cfg.work_seconds == 900);
    CHECK(cfg.break_seconds == 20);
    CHECK(cfg.snooze_seconds == 300);
    CHECK(cfg.idle_pause_seconds == 240);
    CHECK(cfg.idle_reset_seconds == 300);
    CHECK(!cfg.sound_enabled);
    CHECK(cfg.rotating_prompts);
    CHECK(cfg.strict_mode);
    CHECK(!cfg.start_on_login);
    g_unlink(partial);
    g_free(partial);

    /* Directory path fails gracefully on load and save. */
    CHECK(!blink_config_load(&cfg, tmp_dir));
    assert_defaults(&cfg);
    CHECK(!blink_config_save(&cfg, tmp_dir));

    g_log_remove_handler(NULL, handler_id);
}

static void test_autostart(const char *tmp_dir) {
    char *default_path = blink_autostart_desktop_path();
    CHECK(default_path != NULL);
    CHECK(g_str_has_suffix(default_path,
                           "/autostart/io.github.francescaclementine.blink.desktop"));
    g_free(default_path);

    char *desktop = g_build_filename(tmp_dir, "autostart", "blink.desktop",
                                     NULL);

    /* Disabling a missing file is a clean no-op. */
    CHECK(blink_autostart_set_enabled(false, NULL, desktop));

    /* Enabling creates directory and escapes spaces / %. */
    CHECK(blink_autostart_set_enabled(true, "/opt/my apps/100%/blink",
                                      desktop));
    char *content = NULL;
    CHECK(g_file_get_contents(desktop, &content, NULL, NULL));
    CHECK(strstr(content, "Type=Application\n") != NULL);
    CHECK(strstr(content, "Exec=\"/opt/my apps/100%%/blink\"\n") != NULL);
    CHECK(strstr(content, "X-GNOME-Autostart-enabled=true\n") != NULL);
    g_free(content);

    /* Disabling removes the desktop file. */
    CHECK(blink_autostart_set_enabled(false, NULL, desktop));
    CHECK(!g_file_test(desktop, G_FILE_TEST_EXISTS));

    /* Inside an AppImage, $APPIMAGE is written instead of /proc/self/exe. */
    CHECK(g_setenv("APPIMAGE", "/home/user/Apps/Blink 0.1.2.AppImage", TRUE));
    CHECK(blink_autostart_set_enabled(true, NULL, desktop));
    content = NULL;
    CHECK(g_file_get_contents(desktop, &content, NULL, NULL));
    CHECK(strstr(content,
                 "Exec=\"/home/user/Apps/Blink 0.1.2.AppImage\"\n") != NULL);
    g_free(content);
    g_unsetenv("APPIMAGE");
    CHECK(blink_autostart_set_enabled(false, NULL, desktop));

    char *autostart_dir = g_path_get_dirname(desktop);
    g_rmdir(autostart_dir);
    g_free(autostart_dir);
    g_free(desktop);
}

static void test_background_portal_options(void) {
    GVariant *options = blink_background_portal_options(true, "blink_test");
    const char *token = NULL;
    const char *reason = NULL;
    gboolean autostart = FALSE;
    gboolean dbus_activatable = TRUE;
    CHECK(g_variant_lookup(options, "handle_token", "&s", &token));
    CHECK(strcmp(token, "blink_test") == 0);
    CHECK(g_variant_lookup(options, "reason", "&s", &reason));
    CHECK(reason != NULL && reason[0] != '\0');
    CHECK(g_variant_lookup(options, "autostart", "b", &autostart));
    CHECK(autostart);
    CHECK(g_variant_lookup(options, "dbus-activatable", "b", &dbus_activatable));
    CHECK(!dbus_activatable);
    g_variant_unref(options);

    options = blink_background_portal_options(false, "blink_test");
    CHECK(g_variant_lookup(options, "autostart", "b", &autostart));
    CHECK(!autostart);
    g_variant_unref(options);

    CHECK(g_setenv("FLATPAK_ID", "io.github.francescaclementine.blink", TRUE));
    CHECK(blink_running_in_flatpak());
    g_unsetenv("FLATPAK_ID");
}

int main(void) {
    char *tmp_dir = g_dir_make_tmp("blink-config-test-XXXXXX", NULL);
    CHECK(tmp_dir != NULL);

    test_defaults_and_null_guards();
    test_save_and_load_roundtrip(tmp_dir);
    test_missing_and_broken_configs(tmp_dir);
    test_break_note(tmp_dir);
    test_onboarding(tmp_dir);
    test_autostart(tmp_dir);
    test_background_portal_options();

    g_rmdir(tmp_dir);
    g_free(tmp_dir);
    printf("All config tests passed.\n");
    return 0;
}
