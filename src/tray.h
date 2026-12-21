#ifndef BLINK_TRAY_H
#define BLINK_TRAY_H

#include "timer.h"

#include <stdint.h>

typedef struct BlinkTray BlinkTray;

typedef struct {
    void (*on_toggle_pause)(void *user_data);
    void (*on_pause_for)(int64_t seconds, void *user_data);
    void (*on_break_now)(void *user_data);
    void (*on_stats)(void *user_data);
    void (*on_settings)(void *user_data);
    void (*on_quit)(void *user_data);
    void *user_data;
} BlinkTrayCallbacks;

BlinkTray *blink_tray_new(const BlinkTrayCallbacks *callbacks);
void blink_tray_update(BlinkTray *tray,
                       BlinkTimerState state,
                       uint32_t pause_reasons,
                       bool break_deferred,
                       int64_t remaining_seconds,
                       int64_t pause_remaining_seconds);
void blink_tray_free(BlinkTray *tray);

#endif /* BLINK_TRAY_H */
