#ifndef BLINK_CONFIG_H
#define BLINK_CONFIG_H

#include <glib.h>
#include <stdbool.h>
#include <stdint.h>

#define BLINK_CONFIG_MIN_WORK_SECONDS 1
#define BLINK_CONFIG_MAX_WORK_SECONDS 86400
#define BLINK_CONFIG_MIN_BREAK_SECONDS 1
#define BLINK_CONFIG_MAX_BREAK_SECONDS 3600
#define BLINK_CONFIG_MIN_SNOOZE_SECONDS 1
#define BLINK_CONFIG_MAX_SNOOZE_SECONDS 7200
#define BLINK_CONFIG_MIN_IDLE_SECONDS 1
#define BLINK_CONFIG_MAX_IDLE_SECONDS 86400

typedef struct {
    int64_t work_seconds;
    int64_t break_seconds;
    int64_t snooze_seconds;
    int64_t idle_pause_seconds;
    int64_t idle_reset_seconds;
    bool sound_enabled;
    bool strict_mode;
    bool stretch_reminder_enabled;
    bool rotating_prompts;
    bool start_on_login;
} BlinkConfig;

void blink_config_set_defaults(BlinkConfig *cfg);
void blink_config_sanitize(BlinkConfig *cfg);
char *blink_config_default_path(void);
bool blink_config_load(BlinkConfig *cfg, const char *path);
bool blink_config_save(const BlinkConfig *cfg, const char *path);

char *blink_autostart_desktop_path(void);
bool blink_running_in_flatpak(void);
GVariant *blink_background_portal_options(bool enabled, const char *handle_token);
bool blink_autostart_set_enabled(bool enabled,
                                 const char *exec_path,
                                 const char *desktop_path);

#endif /* BLINK_CONFIG_H */
