#include "timer.h"

#include <limits.h>
#include <stdio.h>
#include <time.h>

static int64_t clamp_now(int64_t last_now_ms, int64_t now_ms) {
    return now_ms < last_now_ms ? last_now_ms : now_ms;
}

static int64_t add_duration_clamped(int64_t now_ms, int64_t duration_ms) {
    if (duration_ms > 0 && now_ms > INT64_MAX - duration_ms) {
        return INT64_MAX;
    }
    return now_ms + duration_ms;
}

static void enter_state(BlinkTimer *timer,
                        BlinkTimerState state,
                        int64_t duration_ms,
                        int64_t now_ms) {
    timer->state = state;
    timer->resume_state = state;
    timer->pause_reasons = BLINK_PAUSE_NONE;
    timer->manual_pause_until_ms = 0;
    timer->idle_reset_done = false;
    timer->warning_sent = false;
    timer->break_deferred = false;
    timer->remaining_ms = duration_ms;
    timer->deadline_ms = add_duration_clamped(now_ms, duration_ms);
    timer->last_now_ms = now_ms;
    timer->phase_started_ms = now_ms;
}

static void reset_to_work_paused(BlinkTimer *timer, int64_t effective_now) {
    timer->resume_state = BLINK_TIMER_WORK;
    timer->warning_sent = false;
    timer->break_deferred = false;
    timer->stretch_active_ms = 0;
    timer->remaining_ms = timer->config.work_ms;
    timer->last_now_ms = effective_now;
}

static bool pause_with_reason(BlinkTimer *timer,
                              BlinkPauseReason reason,
                              int64_t effective_now) {
    bool was_paused = (timer->state == BLINK_TIMER_PAUSED);
    timer->pause_reasons |= (uint32_t)reason;

    if (!was_paused) {
        if (timer->state == BLINK_TIMER_BREAK) {
            timer->resume_state = BLINK_TIMER_WORK;
            timer->remaining_ms = timer->config.work_ms;
        } else {
            int64_t rem = timer->deadline_ms - effective_now;
            timer->resume_state = timer->state;
            timer->remaining_ms = rem > 0 ? rem : 0;
        }
        timer->state = BLINK_TIMER_PAUSED;
    }

    timer->last_now_ms = effective_now;
    return !was_paused;
}

static bool resume_if_unblocked(BlinkTimer *timer, int64_t effective_now) {
    if (timer->state != BLINK_TIMER_PAUSED ||
        timer->pause_reasons != BLINK_PAUSE_NONE) {
        timer->last_now_ms = effective_now;
        return false;
    }

    timer->state = timer->resume_state;
    timer->deadline_ms = add_duration_clamped(effective_now, timer->remaining_ms);
    timer->last_now_ms = effective_now;
    timer->has_boot_baseline = false;
    return true;
}

static int64_t duration_for_state(const BlinkTimer *timer,
                                  BlinkTimerState state) {
    switch (state) {
    case BLINK_TIMER_BREAK:
        return timer->movement_break_active ? 120000 : timer->config.break_ms;
    case BLINK_TIMER_SNOOZED:
        return timer->config.snooze_ms;
    case BLINK_TIMER_WORK:
    case BLINK_TIMER_PAUSED:
    default:
        return timer->config.work_ms;
    }
}

int64_t blink_timer_monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

int64_t blink_timer_boottime_ms(void) {
#ifdef CLOCK_BOOTTIME
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME, &ts) == 0) {
        return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
    }
#endif
    return blink_timer_monotonic_ms();
}

bool blink_timer_config_from_seconds(BlinkTimerConfig *out,
                                     int64_t work_seconds,
                                     int64_t break_seconds,
                                     int64_t snooze_seconds) {
    if (out == NULL) {
        return false;
    }
    if (work_seconds <= 0 || break_seconds <= 0 || snooze_seconds <= 0) {
        return false;
    }
    const int64_t max_seconds = INT64_MAX / 1000;
    if (work_seconds > max_seconds || break_seconds > max_seconds ||
        snooze_seconds > max_seconds) {
        return false;
    }
    out->work_ms = work_seconds * 1000;
    out->break_ms = break_seconds * 1000;
    out->snooze_ms = snooze_seconds * 1000;
    return true;
}

bool blink_timer_movement_break_active(const BlinkTimer *timer) { return timer != NULL && timer->movement_break_active && timer->state == BLINK_TIMER_BREAK; }
const char *blink_timer_movement_safety_text(void) { return "Move gently. Stop any cue that causes pain, numbness, dizziness, or sharp discomfort. Skip movements that do not suit your body. This guidance is general information and is not medical advice."; }
const char *blink_timer_movement_cue(const BlinkTimer *timer, int64_t now_ms) {
    static const char *const cues[] = {
        "Step 1 of 4. Neck tilt. Slowly tilt your head toward one shoulder. Switch sides halfway. Keep the range small and comfortable.",
        "Step 2 of 4. Shoulder roll. Roll both shoulders slowly in a comfortable circle. Breathe slowly and keep your neck relaxed.",
        "Step 3 of 4. Wrist stretch. Extend one arm and gently draw the fingers back with the other hand. Switch sides halfway. Use light pressure only.",
        "Step 4 of 4. Stand and walk. Stand if you are able. Walk at an easy pace and look far away. Sit again if you feel unsteady."
    };
    if (!blink_timer_movement_break_active(timer)) return cues[0];
    int64_t elapsed_ms = now_ms > timer->phase_started_ms ? now_ms - timer->phase_started_ms : 0;
    int64_t index = elapsed_ms / 30000;
    if (index > 3) index = 3;
    return cues[index];
}
bool blink_timer_init(BlinkTimer *timer,
                      const BlinkTimerConfig *config,
                      int64_t now_ms) {
    if (timer == NULL) {
        return false;
    }

    BlinkTimerConfig cfg;
    if (config == NULL) {
        cfg.work_ms = (int64_t)BLINK_DEFAULT_WORK_SECONDS * 1000;
        cfg.break_ms = (int64_t)BLINK_DEFAULT_BREAK_SECONDS * 1000;
        cfg.snooze_ms = (int64_t)BLINK_DEFAULT_SNOOZE_SECONDS * 1000;
    } else {
        if (config->work_ms <= 0 || config->break_ms <= 0 ||
            config->snooze_ms <= 0) {
            return false;
        }
        cfg = *config;
    }

    timer->config = cfg;
    timer->idle_pause_ms = (int64_t)BLINK_DEFAULT_IDLE_PAUSE_SECONDS * 1000;
    timer->idle_reset_ms = (int64_t)BLINK_DEFAULT_IDLE_RESET_SECONDS * 1000;
    timer->warning_ms = (int64_t)BLINK_DEFAULT_WARNING_SECONDS * 1000;
    timer->idle_reset_done = false;
    timer->warning_sent = false;
    timer->fullscreen_active = false;
    timer->break_deferred = false;
    timer->last_boot_ms = 0;
    timer->last_boot_mono_ms = 0;
    timer->has_boot_baseline = false;
    timer->lock_started_boot_ms = 0;
    timer->lock_has_start = false;
    timer->manual_pause_until_ms = 0;
    timer->stretch_interval_ms =
        (int64_t)BLINK_DEFAULT_STRETCH_INTERVAL_SECONDS * 1000;
    timer->stretch_active_ms = 0;
    timer->stretch_enabled = false;
    enter_state(timer, BLINK_TIMER_WORK, cfg.work_ms, now_ms);
    return true;
}

bool blink_timer_apply_config(BlinkTimer *timer,
                              const BlinkTimerConfig *config,
                              int64_t now_ms) {
    if (timer == NULL || config == NULL || config->work_ms <= 0 ||
        config->break_ms <= 0 || config->snooze_ms <= 0) {
        return false;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->config = *config;
    timer->last_now_ms = effective_now;

    if (timer->state == BLINK_TIMER_PAUSED) {
        int64_t max_rem = duration_for_state(timer, timer->resume_state);
        if (timer->remaining_ms > max_rem) {
            timer->remaining_ms = max_rem;
        }
        return true;
    }

    int64_t max_rem = duration_for_state(timer, timer->state);
    int64_t current_rem = timer->deadline_ms - effective_now;
    if (current_rem > max_rem) {
        timer->deadline_ms = add_duration_clamped(effective_now, max_rem);
    }
    return true;
}

bool blink_timer_set_idle_thresholds_ms(BlinkTimer *timer,
                                        int64_t idle_pause_ms,
                                        int64_t idle_reset_ms) {
    if (timer == NULL || idle_pause_ms <= 0 || idle_reset_ms < idle_pause_ms) {
        return false;
    }
    timer->idle_pause_ms = idle_pause_ms;
    timer->idle_reset_ms = idle_reset_ms;
    return true;
}

BlinkTimerEvent blink_timer_tick(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->last_now_ms = effective_now;

    if (timer->state == BLINK_TIMER_PAUSED) {
        if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0 &&
            timer->manual_pause_until_ms > 0 &&
            effective_now >= timer->manual_pause_until_ms) {
            timer->manual_pause_until_ms = 0;
            timer->pause_reasons &=
                ~(uint32_t)(BLINK_PAUSE_MANUAL | BLINK_PAUSE_IDLE);
            timer->idle_reset_done = false;

            if (timer->pause_reasons != BLINK_PAUSE_NONE) {
                reset_to_work_paused(timer, effective_now);
                return BLINK_TIMER_EVENT_RESET;
            }
            enter_state(timer, BLINK_TIMER_WORK, timer->config.work_ms,
                        effective_now);
            return BLINK_TIMER_EVENT_RESUMED;
        }
        return BLINK_TIMER_EVENT_NONE;
    }

    if (effective_now < timer->deadline_ms) {
        return BLINK_TIMER_EVENT_NONE;
    }

    switch (timer->state) {
    case BLINK_TIMER_WORK:
    case BLINK_TIMER_SNOOZED:
        if (timer->fullscreen_active) {
            timer->break_deferred = true;
            return BLINK_TIMER_EVENT_NONE;
        }
        timer->eye_breaks_since_movement++;
    timer->movement_break_active = timer->stretch_enabled && (timer->movement_break_pending || timer->eye_breaks_since_movement >= 4);
    if (timer->movement_break_active) { timer->movement_break_pending = false; timer->eye_breaks_since_movement = 0; timer->stretch_active_ms = 0; }
    enter_state(timer, BLINK_TIMER_BREAK, timer->movement_break_active ? 120000 : timer->config.break_ms,
                    effective_now);
        return BLINK_TIMER_EVENT_BREAK_STARTED;
    case BLINK_TIMER_BREAK:
        enter_state(timer, BLINK_TIMER_WORK, timer->config.work_ms,
                    effective_now);
        return BLINK_TIMER_EVENT_BREAK_FINISHED;
    case BLINK_TIMER_PAUSED:
    default:
        return BLINK_TIMER_EVENT_NONE;
    }
}

BlinkTimerEvent blink_timer_update_idle(BlinkTimer *timer,
                                        int64_t idle_ms,
                                        int64_t now_ms) {
    if (timer == NULL || idle_ms < 0) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);

    /* Never override an explicit manual pause. */
    if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0) {
        timer->last_now_ms = effective_now;
        return BLINK_TIMER_EVENT_NONE;
    }

    /* No input while the active window is fullscreen does not count as away. */
    if (timer->fullscreen_active) {
        idle_ms = 0;
    }

    if (idle_ms >= timer->idle_reset_ms) {
        pause_with_reason(timer, BLINK_PAUSE_IDLE, effective_now);
        if (!timer->idle_reset_done) {
            timer->idle_reset_done = true;
            reset_to_work_paused(timer, effective_now);
            return BLINK_TIMER_EVENT_RESET;
        }
        return BLINK_TIMER_EVENT_NONE;
    }

    if (idle_ms >= timer->idle_pause_ms) {
        if (pause_with_reason(timer, BLINK_PAUSE_IDLE, effective_now)) {
            return BLINK_TIMER_EVENT_PAUSED;
        }
        return BLINK_TIMER_EVENT_NONE;
    }

    timer->idle_reset_done = false;
    if ((timer->pause_reasons & BLINK_PAUSE_IDLE) != 0) {
        timer->pause_reasons &= ~(uint32_t)BLINK_PAUSE_IDLE;
        if (resume_if_unblocked(timer, effective_now)) {
            return BLINK_TIMER_EVENT_RESUMED;
        }
    }

    timer->last_now_ms = effective_now;
    return BLINK_TIMER_EVENT_NONE;
}

BlinkTimerEvent blink_timer_set_fullscreen(BlinkTimer *timer,
                                           bool fullscreen,
                                           int64_t now_ms) {
    if (timer == NULL) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->fullscreen_active = fullscreen;
    timer->last_now_ms = effective_now;

    if (!fullscreen && timer->break_deferred &&
        (timer->state == BLINK_TIMER_WORK ||
         timer->state == BLINK_TIMER_SNOOZED)) {
        timer->eye_breaks_since_movement++;
    timer->movement_break_active = timer->stretch_enabled && (timer->movement_break_pending || timer->eye_breaks_since_movement >= 4);
    if (timer->movement_break_active) { timer->movement_break_pending = false; timer->eye_breaks_since_movement = 0; timer->stretch_active_ms = 0; }
    enter_state(timer, BLINK_TIMER_BREAK, timer->movement_break_active ? 120000 : timer->config.break_ms,
                    effective_now);
        return BLINK_TIMER_EVENT_BREAK_STARTED;
    }

    return BLINK_TIMER_EVENT_NONE;
}

BlinkTimerEvent blink_timer_handle_suspend(BlinkTimer *timer,
                                           int64_t slept_ms,
                                           int64_t now_ms) {
    if (timer == NULL || slept_ms < timer->idle_reset_ms) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0) {
        timer->last_now_ms = effective_now;
        return BLINK_TIMER_EVENT_NONE;
    }

    timer->pause_reasons &= ~(uint32_t)BLINK_PAUSE_IDLE;
    timer->idle_reset_done = false;
    timer->break_deferred = false;
    timer->stretch_active_ms = 0;

    if (timer->pause_reasons != BLINK_PAUSE_NONE) {
        reset_to_work_paused(timer, effective_now);
    } else {
        enter_state(timer, BLINK_TIMER_WORK, timer->config.work_ms,
                    effective_now);
    }
    return BLINK_TIMER_EVENT_RESET;
}

BlinkTimerEvent blink_timer_check_suspend(BlinkTimer *timer,
                                          int64_t mono_now_ms,
                                          int64_t boot_now_ms) {
    if (timer == NULL) {
        return BLINK_TIMER_EVENT_NONE;
    }

    if (!timer->has_boot_baseline) {
        timer->last_boot_ms = boot_now_ms;
        timer->last_boot_mono_ms = mono_now_ms;
        timer->has_boot_baseline = true;
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t prev_mono = timer->last_boot_mono_ms;
    int64_t prev_boot = timer->last_boot_ms;
    if (boot_now_ms > timer->last_boot_ms) {
        timer->last_boot_ms = boot_now_ms;
    }
    if (mono_now_ms > timer->last_boot_mono_ms) {
        timer->last_boot_mono_ms = mono_now_ms;
    }

    int64_t mono_delta = mono_now_ms - prev_mono;
    int64_t boot_delta = boot_now_ms - prev_boot;
    if (mono_delta < 0) {
        mono_delta = 0;
    }
    if (boot_delta <= mono_delta) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t sleep_gap_ms = boot_delta - mono_delta;
    return blink_timer_handle_suspend(timer, sleep_gap_ms, mono_now_ms);
}

BlinkTimerEvent blink_timer_set_locked(BlinkTimer *timer,
                                       bool locked,
                                       int64_t mono_now_ms,
                                       int64_t boot_now_ms) {
    if (timer == NULL) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, mono_now_ms);

    if (locked) {
        if ((timer->pause_reasons & BLINK_PAUSE_LOCK) != 0) {
            timer->last_now_ms = effective_now;
            return BLINK_TIMER_EVENT_NONE;
        }
        timer->lock_started_boot_ms = boot_now_ms;
        timer->lock_has_start = true;
        if (pause_with_reason(timer, BLINK_PAUSE_LOCK, effective_now)) {
            return BLINK_TIMER_EVENT_PAUSED;
        }
        return BLINK_TIMER_EVENT_NONE;
    }

    if ((timer->pause_reasons & BLINK_PAUSE_LOCK) == 0) {
        timer->last_now_ms = effective_now;
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t locked_ms = 0;
    if (timer->lock_has_start && boot_now_ms > timer->lock_started_boot_ms) {
        locked_ms = boot_now_ms - timer->lock_started_boot_ms;
    }
    timer->lock_has_start = false;
    timer->pause_reasons &= ~(uint32_t)(BLINK_PAUSE_LOCK | BLINK_PAUSE_IDLE);
    timer->idle_reset_done = false;

    if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0) {
        timer->last_now_ms = effective_now;
        return BLINK_TIMER_EVENT_NONE;
    }

    if (locked_ms >= timer->idle_reset_ms) {
        timer->stretch_active_ms = 0;
        enter_state(timer, BLINK_TIMER_WORK, timer->config.work_ms,
                    effective_now);
        return BLINK_TIMER_EVENT_RESET;
    }

    if (resume_if_unblocked(timer, effective_now)) {
        return BLINK_TIMER_EVENT_RESUMED;
    }
    return BLINK_TIMER_EVENT_NONE;
}

BlinkTimerEvent blink_timer_skip(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL || timer->state != BLINK_TIMER_BREAK) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    enter_state(timer, BLINK_TIMER_WORK, timer->config.work_ms, effective_now);
    return BLINK_TIMER_EVENT_BREAK_SKIPPED;
}

BlinkTimerEvent blink_timer_snooze(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL || timer->state != BLINK_TIMER_BREAK) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    enter_state(timer, BLINK_TIMER_SNOOZED, timer->config.snooze_ms,
                effective_now);
    return BLINK_TIMER_EVENT_BREAK_SNOOZED;
}

BlinkTimerEvent blink_timer_break_now(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL || timer->state == BLINK_TIMER_BREAK) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->eye_breaks_since_movement++;
    timer->movement_break_active = timer->stretch_enabled && (timer->movement_break_pending || timer->eye_breaks_since_movement >= 4);
    if (timer->movement_break_active) { timer->movement_break_pending = false; timer->eye_breaks_since_movement = 0; timer->stretch_active_ms = 0; }
    enter_state(timer, BLINK_TIMER_BREAK, timer->movement_break_active ? 120000 : timer->config.break_ms,
                effective_now);
    return BLINK_TIMER_EVENT_BREAK_STARTED;
}

BlinkTimerEvent blink_timer_pause(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL) {
        return BLINK_TIMER_EVENT_NONE;
    }
    if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0 &&
        timer->manual_pause_until_ms == 0) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->manual_pause_until_ms = 0;
    pause_with_reason(timer, BLINK_PAUSE_MANUAL, effective_now);
    return BLINK_TIMER_EVENT_PAUSED;
}

BlinkTimerEvent blink_timer_pause_for(BlinkTimer *timer,
                                      int64_t duration_ms,
                                      int64_t now_ms) {
    if (timer == NULL || duration_ms <= 0) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    pause_with_reason(timer, BLINK_PAUSE_MANUAL, effective_now);
    timer->manual_pause_until_ms =
        add_duration_clamped(effective_now, duration_ms);
    return BLINK_TIMER_EVENT_PAUSED;
}

BlinkTimerEvent blink_timer_resume(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL || timer->state != BLINK_TIMER_PAUSED) {
        return BLINK_TIMER_EVENT_NONE;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    timer->pause_reasons &= ~(uint32_t)(BLINK_PAUSE_MANUAL | BLINK_PAUSE_IDLE);
    timer->manual_pause_until_ms = 0;
    timer->idle_reset_done = false;
    if (resume_if_unblocked(timer, effective_now)) {
        return BLINK_TIMER_EVENT_RESUMED;
    }
    return BLINK_TIMER_EVENT_NONE;
}

BlinkTimerState blink_timer_state(const BlinkTimer *timer) {
    if (timer == NULL) {
        return BLINK_TIMER_WORK;
    }
    return timer->state;
}

BlinkTimerState blink_timer_active_state(const BlinkTimer *timer) {
    if (timer == NULL) {
        return BLINK_TIMER_WORK;
    }
    return timer->state == BLINK_TIMER_PAUSED ? timer->resume_state
                                              : timer->state;
}

uint32_t blink_timer_pause_reasons(const BlinkTimer *timer) {
    if (timer == NULL) {
        return BLINK_PAUSE_NONE;
    }
    return timer->pause_reasons;
}

bool blink_timer_is_paused(const BlinkTimer *timer) {
    return timer != NULL && timer->state == BLINK_TIMER_PAUSED;
}

bool blink_timer_is_manually_paused(const BlinkTimer *timer) {
    return timer != NULL && (timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0;
}

bool blink_timer_is_idle_paused(const BlinkTimer *timer) {
    return timer != NULL && (timer->pause_reasons & BLINK_PAUSE_IDLE) != 0;
}

bool blink_timer_is_locked(const BlinkTimer *timer) {
    return timer != NULL && (timer->pause_reasons & BLINK_PAUSE_LOCK) != 0;
}

bool blink_timer_is_break_deferred(const BlinkTimer *timer) {
    return timer != NULL && timer->break_deferred;
}

bool blink_timer_consume_warning(BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL || timer->warning_sent || timer->fullscreen_active ||
        timer->warning_ms <= 0) {
        return false;
    }
    if (timer->state != BLINK_TIMER_WORK &&
        timer->state != BLINK_TIMER_SNOOZED) {
        return false;
    }

    int64_t rem_ms = blink_timer_remaining_ms(timer, now_ms);
    if (rem_ms > 0 && rem_ms <= timer->warning_ms) {
        timer->warning_sent = true;
        return true;
    }
    return false;
}

void blink_timer_set_stretch_enabled(BlinkTimer *timer, bool enabled) {
    if (timer == NULL) {
        return;
    }
    timer->stretch_enabled = enabled;
    if (!enabled) {
        timer->stretch_active_ms = 0;
    }
}

bool blink_timer_consume_stretch_reminder(BlinkTimer *timer,
                                          int64_t active_delta_ms) {
    if (timer == NULL || !timer->stretch_enabled || active_delta_ms <= 0 ||
        timer->stretch_interval_ms <= 0) {
        return false;
    }

    timer->stretch_active_ms += active_delta_ms;
    if (timer->stretch_active_ms >= timer->stretch_interval_ms) {
        timer->movement_break_pending = true;
        timer->stretch_active_ms %= timer->stretch_interval_ms;
        return true;
    }
    return false;
}

int64_t blink_timer_remaining_ms(const BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL) {
        return 0;
    }
    if (timer->state == BLINK_TIMER_PAUSED) {
        return timer->remaining_ms > 0 ? timer->remaining_ms : 0;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    int64_t rem = timer->deadline_ms - effective_now;
    return rem > 0 ? rem : 0;
}

int64_t blink_timer_remaining_seconds(const BlinkTimer *timer, int64_t now_ms) {
    int64_t rem_ms = blink_timer_remaining_ms(timer, now_ms);
    if (rem_ms <= 0) {
        return 0;
    }
    if (rem_ms > INT64_MAX - 999) {
        return rem_ms / 1000;
    }
    return (rem_ms + 999) / 1000;
}

int64_t blink_timer_pause_remaining_ms(const BlinkTimer *timer,
                                       int64_t now_ms) {
    if (timer == NULL || (timer->pause_reasons & BLINK_PAUSE_MANUAL) == 0 ||
        timer->manual_pause_until_ms <= 0) {
        return 0;
    }

    int64_t effective_now = clamp_now(timer->last_now_ms, now_ms);
    int64_t rem = timer->manual_pause_until_ms - effective_now;
    return rem > 0 ? rem : 0;
}

int64_t blink_timer_pause_remaining_seconds(const BlinkTimer *timer,
                                            int64_t now_ms) {
    int64_t rem_ms = blink_timer_pause_remaining_ms(timer, now_ms);
    if (rem_ms <= 0) {
        return 0;
    }
    if (rem_ms > INT64_MAX - 999) {
        return rem_ms / 1000;
    }
    return (rem_ms + 999) / 1000;
}

int64_t blink_timer_total_ms(const BlinkTimer *timer) {
    if (timer == NULL) {
        return 0;
    }
    return duration_for_state(timer, blink_timer_active_state(timer));
}

int64_t blink_timer_next_wakeup_ms(const BlinkTimer *timer, int64_t now_ms) {
    if (timer == NULL) {
        return 0;
    }
    if (timer->state == BLINK_TIMER_PAUSED) {
        if ((timer->pause_reasons & BLINK_PAUSE_LOCK) != 0) {
            return 0;
        }
        if ((timer->pause_reasons & BLINK_PAUSE_MANUAL) != 0) {
            if (timer->manual_pause_until_ms > 0) {
                int64_t pause_rem =
                    blink_timer_pause_remaining_ms(timer, now_ms);
                if (pause_rem <= 0) {
                    return 0;
                }
                if (pause_rem > 60000) {
                    int64_t mod_min = pause_rem % 60000;
                    return mod_min == 0 ? 60000 : mod_min;
                }
                int64_t mod = pause_rem % 1000;
                return mod == 0 ? 1000 : mod;
            }
            return 0;
        }
        if ((timer->pause_reasons & BLINK_PAUSE_IDLE) != 0) {
            return 5000;
        }
        return 0;
    }

    int64_t rem_ms = blink_timer_remaining_ms(timer, now_ms);
    if (rem_ms <= 0) {
        if (timer->break_deferred && timer->fullscreen_active) {
            return 5000;
        }
        return 0;
    }

    /* Outside the final minute of a multi-minute interval, poll every 10 s
     * instead of 1 Hz to reduce wakeups and D-Bus traffic. */
    if ((timer->state == BLINK_TIMER_WORK ||
         timer->state == BLINK_TIMER_SNOOZED) &&
        blink_timer_total_ms(timer) > 120000 && rem_ms > 60000) {
        int64_t to_last_minute = rem_ms - 60000;
        int64_t mod10 = rem_ms % 10000;
        int64_t step = mod10 == 0 ? 10000 : mod10;
        return step < to_last_minute ? step : to_last_minute;
    }

    int64_t mod = rem_ms % 1000;
    return mod == 0 ? 1000 : mod;
}

void blink_timer_format_remaining(int64_t seconds, char *buf, size_t buf_size) {
    if (buf == NULL || buf_size == 0) {
        return;
    }
    if (seconds < 0) {
        seconds = 0;
    }

    int64_t hours = seconds / 3600;
    int64_t mins = (seconds % 3600) / 60;
    int64_t secs = seconds % 60;

    if (hours > 0) {
        snprintf(buf, buf_size, "%lld:%02lld:%02lld", (long long)hours,
                 (long long)mins, (long long)secs);
    } else {
        snprintf(buf, buf_size, "%02lld:%02lld", (long long)mins,
                 (long long)secs);
    }
}

static const char *const BLINK_BREAK_PROMPTS[] = {
    "Look far away and blink.",
    "Blink slowly a few times.",
    "Relax your shoulders and unclench your jaw.",
    "Soften your gaze on a distant object.",
    "Rest your eyes closed for a moment.",
    "Check your posture and drop your shoulders.",
};

size_t blink_timer_break_prompt_count(void) {
    return sizeof(BLINK_BREAK_PROMPTS) / sizeof(BLINK_BREAK_PROMPTS[0]);
}

const char *blink_timer_break_prompt(bool rotating, uint64_t break_index) {
    if (!rotating) {
        return BLINK_BREAK_PROMPTS[0];
    }
    size_t count = blink_timer_break_prompt_count();
    return BLINK_BREAK_PROMPTS[break_index % count];
}
