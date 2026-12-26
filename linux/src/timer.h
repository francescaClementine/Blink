#ifndef BLINK_TIMER_H
#define BLINK_TIMER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BLINK_DEFAULT_WORK_SECONDS 1200
#define BLINK_DEFAULT_BREAK_SECONDS 20
#define BLINK_DEFAULT_SNOOZE_SECONDS 300
#define BLINK_DEFAULT_IDLE_PAUSE_SECONDS 120
#define BLINK_DEFAULT_IDLE_RESET_SECONDS 300
#define BLINK_DEFAULT_WARNING_SECONDS 10
#define BLINK_PAUSE_30_MIN_SECONDS 1800
#define BLINK_PAUSE_1_HOUR_SECONDS 3600
#define BLINK_DEFAULT_STRETCH_INTERVAL_SECONDS 3600

typedef enum {
    BLINK_TIMER_WORK = 0,
    BLINK_TIMER_BREAK,
    BLINK_TIMER_SNOOZED,
    BLINK_TIMER_PAUSED,
} BlinkTimerState;

typedef enum {
    BLINK_PAUSE_NONE = 0,
    BLINK_PAUSE_MANUAL = 1u << 0,
    BLINK_PAUSE_IDLE = 1u << 1,
    BLINK_PAUSE_LOCK = 1u << 2,
} BlinkPauseReason;

typedef enum {
    BLINK_TIMER_EVENT_NONE = 0,
    BLINK_TIMER_EVENT_BREAK_STARTED,
    BLINK_TIMER_EVENT_BREAK_FINISHED,
    BLINK_TIMER_EVENT_BREAK_SKIPPED,
    BLINK_TIMER_EVENT_BREAK_SNOOZED,
    BLINK_TIMER_EVENT_PAUSED,
    BLINK_TIMER_EVENT_RESUMED,
    BLINK_TIMER_EVENT_RESET,
} BlinkTimerEvent;

typedef struct {
    int64_t work_ms;
    int64_t break_ms;
    int64_t snooze_ms;
} BlinkTimerConfig;

typedef struct {
    BlinkTimerConfig config;
    BlinkTimerState state;
    BlinkTimerState resume_state;
    uint32_t pause_reasons;
    int64_t idle_pause_ms;
    int64_t idle_reset_ms;
    int64_t warning_ms;
    bool idle_reset_done;
    bool warning_sent;
    bool fullscreen_active;
    bool break_deferred;
    int64_t deadline_ms;   
    int64_t phase_started_ms;
    int64_t remaining_ms;
    int64_t last_now_ms;
    int64_t last_boot_ms;
    int64_t last_boot_mono_ms;
    bool has_boot_baseline;
    int64_t lock_started_boot_ms;
    bool lock_has_start;
    int64_t manual_pause_until_ms;
    int64_t stretch_interval_ms;
    int64_t stretch_active_ms;
    bool stretch_enabled;
    bool movement_break_pending;
    bool movement_break_active;
    int eye_breaks_since_movement;
} BlinkTimer;

int64_t blink_timer_monotonic_ms(void);
int64_t blink_timer_boottime_ms(void);

bool blink_timer_config_from_seconds(BlinkTimerConfig *out,
                                     int64_t work_seconds,
                                     int64_t break_seconds,
                                     int64_t snooze_seconds);

bool blink_timer_movement_break_active(const BlinkTimer *timer);
const char *blink_timer_movement_cue(const BlinkTimer *timer, int64_t now_ms);
const char *blink_timer_movement_safety_text(void);
bool blink_timer_init(BlinkTimer *timer,
                      const BlinkTimerConfig *config,
                      int64_t now_ms);

bool blink_timer_apply_config(BlinkTimer *timer,
                              const BlinkTimerConfig *config,
                              int64_t now_ms);

bool blink_timer_set_idle_thresholds_ms(BlinkTimer *timer,
                                        int64_t idle_pause_ms,
                                        int64_t idle_reset_ms);

BlinkTimerEvent blink_timer_tick(BlinkTimer *timer, int64_t now_ms);
BlinkTimerEvent blink_timer_update_idle(BlinkTimer *timer,
                                        int64_t idle_ms,
                                        int64_t now_ms);
BlinkTimerEvent blink_timer_set_fullscreen(BlinkTimer *timer,
                                           bool fullscreen,
                                           int64_t now_ms);
BlinkTimerEvent blink_timer_handle_suspend(BlinkTimer *timer,
                                           int64_t slept_ms,
                                           int64_t now_ms);
BlinkTimerEvent blink_timer_check_suspend(BlinkTimer *timer,
                                          int64_t mono_now_ms,
                                          int64_t boot_now_ms);
BlinkTimerEvent blink_timer_set_locked(BlinkTimer *timer,
                                       bool locked,
                                       int64_t mono_now_ms,
                                       int64_t boot_now_ms);
BlinkTimerEvent blink_timer_skip(BlinkTimer *timer, int64_t now_ms);
BlinkTimerEvent blink_timer_snooze(BlinkTimer *timer, int64_t now_ms);
BlinkTimerEvent blink_timer_break_now(BlinkTimer *timer, int64_t now_ms);
BlinkTimerEvent blink_timer_pause(BlinkTimer *timer, int64_t now_ms);
BlinkTimerEvent blink_timer_pause_for(BlinkTimer *timer,
                                      int64_t duration_ms,
                                      int64_t now_ms);
BlinkTimerEvent blink_timer_resume(BlinkTimer *timer, int64_t now_ms);

BlinkTimerState blink_timer_state(const BlinkTimer *timer);
BlinkTimerState blink_timer_active_state(const BlinkTimer *timer);
uint32_t blink_timer_pause_reasons(const BlinkTimer *timer);
bool blink_timer_is_paused(const BlinkTimer *timer);
bool blink_timer_is_manually_paused(const BlinkTimer *timer);
bool blink_timer_is_idle_paused(const BlinkTimer *timer);
bool blink_timer_is_locked(const BlinkTimer *timer);
bool blink_timer_is_break_deferred(const BlinkTimer *timer);
bool blink_timer_consume_warning(BlinkTimer *timer, int64_t now_ms);

void blink_timer_set_stretch_enabled(BlinkTimer *timer, bool enabled);
bool blink_timer_consume_stretch_reminder(BlinkTimer *timer,
                                          int64_t active_delta_ms);

int64_t blink_timer_remaining_ms(const BlinkTimer *timer, int64_t now_ms);
int64_t blink_timer_remaining_seconds(const BlinkTimer *timer, int64_t now_ms);
int64_t blink_timer_pause_remaining_ms(const BlinkTimer *timer, int64_t now_ms);
int64_t blink_timer_pause_remaining_seconds(const BlinkTimer *timer,
                                            int64_t now_ms);
int64_t blink_timer_total_ms(const BlinkTimer *timer);
int64_t blink_timer_next_wakeup_ms(const BlinkTimer *timer, int64_t now_ms);

void blink_timer_format_remaining(int64_t seconds, char *buf, size_t buf_size);
size_t blink_timer_break_prompt_count(void);
const char *blink_timer_break_prompt(bool rotating, uint64_t break_index);

#endif /* BLINK_TIMER_H */
