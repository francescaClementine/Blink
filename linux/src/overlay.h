#ifndef BLINK_OVERLAY_H
#define BLINK_OVERLAY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct BlinkOverlay BlinkOverlay;

typedef struct {
    void (*on_skip)(void *user_data);
    void (*on_snooze)(void *user_data);
    void *user_data;
} BlinkOverlayCallbacks;

BlinkOverlay *blink_overlay_new(const BlinkOverlayCallbacks *callbacks,
                                int64_t snooze_seconds);
void blink_overlay_set_snooze_seconds(BlinkOverlay *overlay,
                                      int64_t snooze_seconds);
void blink_overlay_set_durations(BlinkOverlay *overlay,
                                 int64_t work_seconds,
                                 int64_t break_seconds);
void blink_overlay_set_strict_mode(BlinkOverlay *overlay, bool strict_mode);
void blink_overlay_set_cue_text(BlinkOverlay *overlay, const char *cue_text);
void blink_overlay_set_cycle_timing(BlinkOverlay *overlay,
                                    int64_t deadline_ms,
                                    int64_t total_ms);
void blink_overlay_show(BlinkOverlay *overlay,
                        int64_t remaining_seconds,
                        double progress);
void blink_overlay_update(BlinkOverlay *overlay,
                          int64_t remaining_seconds,
                          double progress);
void blink_overlay_hide(BlinkOverlay *overlay);
bool blink_overlay_is_visible(const BlinkOverlay *overlay);
void blink_overlay_show_warning(BlinkOverlay *overlay,
                                int64_t remaining_seconds);
void blink_overlay_hide_warning(BlinkOverlay *overlay);
bool blink_overlay_is_warning_visible(const BlinkOverlay *overlay);
void blink_overlay_free(BlinkOverlay *overlay);

#endif /* BLINK_OVERLAY_H */
