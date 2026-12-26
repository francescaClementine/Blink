#include "timer.h"

#include <limits.h>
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

static BlinkTimerConfig short_config(void) {
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 10, 4, 6));
    return cfg;
}

static void test_init_and_validation(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;

    CHECK(!blink_timer_config_from_seconds(NULL, 10, 4, 6));
    CHECK(!blink_timer_config_from_seconds(&cfg, 0, 4, 6));
    CHECK(!blink_timer_config_from_seconds(&cfg, 10, -1, 6));
    CHECK(!blink_timer_config_from_seconds(&cfg, 10, 4, 0));
    CHECK(!blink_timer_config_from_seconds(&cfg, INT64_MAX / 1000 + 1, 4, 6));

    CHECK(!blink_timer_init(NULL, NULL, 0));
    cfg.work_ms = 0;
    cfg.break_ms = 1000;
    cfg.snooze_ms = 1000;
    CHECK(!blink_timer_init(&timer, &cfg, 0));

    CHECK(blink_timer_init(&timer, NULL, 1000));
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 1000) == 1200000);
    CHECK(blink_timer_remaining_seconds(&timer, 1000) == 1200);
    CHECK(blink_timer_total_ms(&timer) == 1200000);
    CHECK(timer.config.break_ms == 20000);
    CHECK(timer.config.snooze_ms == 300000);
}

static void test_work_break_cycle_and_suspend_jump(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg = short_config();
    CHECK(blink_timer_init(&timer, &cfg, 1000));

    CHECK(blink_timer_tick(&timer, 10999) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 10999) == 1);

    /* Exact deadline enters break. */
    CHECK(blink_timer_tick(&timer, 11000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
    CHECK(blink_timer_remaining_ms(&timer, 11000) == 4000);
    CHECK(blink_timer_total_ms(&timer) == 4000);

    CHECK(blink_timer_tick(&timer, 14999) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);

    /* Large jump (e.g. suspend) grants a full fresh work interval from now. */
    CHECK(blink_timer_tick(&timer, 100000) == BLINK_TIMER_EVENT_BREAK_FINISHED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 100000) == 10000);

    /* Large jump during work still grants a full break interval from now. */
    CHECK(blink_timer_tick(&timer, 500000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
    CHECK(blink_timer_remaining_ms(&timer, 500000) == 4000);
}

static void test_skip_and_snooze(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg = short_config();
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Skip and snooze are no-ops during work. */
    CHECK(blink_timer_skip(&timer, 1000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_snooze(&timer, 1000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);

    /* Enter break and skip. */
    CHECK(blink_timer_tick(&timer, 10000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_skip(&timer, 11500) == BLINK_TIMER_EVENT_BREAK_SKIPPED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 11500) == 10000);

    /* Enter break and snooze. */
    CHECK(blink_timer_tick(&timer, 21500) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_snooze(&timer, 22000) == BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_SNOOZED);
    CHECK(blink_timer_remaining_ms(&timer, 22000) == 6000);
    CHECK(blink_timer_total_ms(&timer) == 6000);

    /* Skip/snooze are no-ops while snoozed. */
    CHECK(blink_timer_skip(&timer, 23000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_snooze(&timer, 23000) == BLINK_TIMER_EVENT_NONE);

    /* Snooze expires back into break. */
    CHECK(blink_timer_tick(&timer, 27999) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 28000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
    CHECK(blink_timer_remaining_ms(&timer, 28000) == 4000);
}

static void test_pause_resume_and_break_now(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg = short_config();
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Resume while running is a no-op. */
    CHECK(blink_timer_resume(&timer, 1000) == BLINK_TIMER_EVENT_NONE);

    /* Pause during work preserves remaining time. */
    CHECK(blink_timer_pause(&timer, 3500) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_is_paused(&timer));
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 3500) == 6500);
    CHECK(blink_timer_remaining_ms(&timer, 90000) == 6500);
    CHECK(blink_timer_next_wakeup_ms(&timer, 90000) == 0);
    CHECK(blink_timer_pause(&timer, 90000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 90000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_skip(&timer, 90000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_snooze(&timer, 90000) == BLINK_TIMER_EVENT_NONE);

    CHECK(blink_timer_resume(&timer, 90000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 90000) == 6500);
    CHECK(blink_timer_tick(&timer, 96499) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 96500) == BLINK_TIMER_EVENT_BREAK_STARTED);

    /* Break now during active break is a no-op. */
    CHECK(blink_timer_break_now(&timer, 97000) == BLINK_TIMER_EVENT_NONE);

    /* Pause during break cancels break and resumes with fresh work interval. */
    CHECK(blink_timer_pause(&timer, 97000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 97000) == 10000);
    CHECK(blink_timer_resume(&timer, 100000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 100000) == 10000);

    /* Break now from paused starts break and unpauses. */
    CHECK(blink_timer_pause(&timer, 101000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_break_now(&timer, 105000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 105000) == 4000);

    /* Pause during snooze preserves snooze state and remaining time. */
    CHECK(blink_timer_snooze(&timer, 106000) ==
          BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_pause(&timer, 108500) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_SNOOZED);
    CHECK(blink_timer_remaining_ms(&timer, 120000) == 3500);
    CHECK(blink_timer_resume(&timer, 120000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_SNOOZED);
    CHECK(blink_timer_tick(&timer, 123500) == BLINK_TIMER_EVENT_BREAK_STARTED);

    /* Break now from snoozed jumps straight into break. */
    CHECK(blink_timer_snooze(&timer, 124000) ==
          BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_break_now(&timer, 125000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);

    /* Pausing at/past deadline preserves 0 ms and triggers on next tick. */
    CHECK(blink_timer_skip(&timer, 126000) == BLINK_TIMER_EVENT_BREAK_SKIPPED);
    CHECK(blink_timer_pause(&timer, 140000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_remaining_ms(&timer, 140000) == 0);
    CHECK(blink_timer_resume(&timer, 150000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(blink_timer_next_wakeup_ms(&timer, 150000) == 0);
    CHECK(blink_timer_tick(&timer, 150000) == BLINK_TIMER_EVENT_BREAK_STARTED);
}

static void test_monotonic_guard_and_helpers(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 5000));

    CHECK(blink_timer_tick(&timer, 7000) == BLINK_TIMER_EVENT_NONE);
    /* Backwards timestamp must not rewind remaining time. */
    CHECK(blink_timer_remaining_ms(&timer, 1000) == 1198000);
    CHECK(blink_timer_tick(&timer, 2000) == BLINK_TIMER_EVENT_NONE);
    CHECK(timer.last_now_ms == 7000);

    /* Ceiling rounding for countdown display. */
    CHECK(blink_timer_remaining_seconds(&timer, 7000) == 1198);
    CHECK(blink_timer_remaining_seconds(&timer, 7001) == 1198);
    CHECK(blink_timer_remaining_seconds(&timer, 7999) == 1198);
    CHECK(blink_timer_remaining_seconds(&timer, 8000) == 1197);

    /* Wakeup alignment: 10 s outside final minute, 1 s inside final minute. */
    CHECK(blink_timer_next_wakeup_ms(&timer, 8000) == 7000);
    CHECK(blink_timer_next_wakeup_ms(&timer, 8250) == 6750);
    CHECK(blink_timer_next_wakeup_ms(&timer, 15000) == 10000);
    CHECK(blink_timer_next_wakeup_ms(&timer, 1145000) == 1000);
    CHECK(blink_timer_next_wakeup_ms(&timer, 1145250) == 750);
    CHECK(blink_timer_next_wakeup_ms(&timer, 1205000) == 0);

    char buf[16];
    blink_timer_format_remaining(-5, buf, sizeof(buf));
    CHECK(strcmp(buf, "00:00") == 0);
    blink_timer_format_remaining(0, buf, sizeof(buf));
    CHECK(strcmp(buf, "00:00") == 0);
    blink_timer_format_remaining(5, buf, sizeof(buf));
    CHECK(strcmp(buf, "00:05") == 0);
    blink_timer_format_remaining(65, buf, sizeof(buf));
    CHECK(strcmp(buf, "01:05") == 0);
    blink_timer_format_remaining(1200, buf, sizeof(buf));
    CHECK(strcmp(buf, "20:00") == 0);
    blink_timer_format_remaining(3661, buf, sizeof(buf));
    CHECK(strcmp(buf, "1:01:01") == 0);

    char tiny[4];
    blink_timer_format_remaining(1200, tiny, sizeof(tiny));
    CHECK(strlen(tiny) == 3);

    int64_t t1 = blink_timer_monotonic_ms();
    int64_t t2 = blink_timer_monotonic_ms();
    CHECK(t1 >= 0);
    CHECK(t2 >= t1);
}

static void test_idle_rules(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Defaults are 2 min pause, 5 min reset. */
    CHECK(timer.idle_pause_ms == 120000);
    CHECK(timer.idle_reset_ms == 300000);
    CHECK(!blink_timer_set_idle_thresholds_ms(&timer, 0, 300000));
    CHECK(!blink_timer_set_idle_thresholds_ms(&timer, 200000, 100000));

    /* Below 2 min idle: stays running. */
    CHECK(blink_timer_update_idle(&timer, 119999, 300000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 300000) == 900000);

    /* Exact 2 min idle: pauses, keeps polling at 1s, freezes remaining. */
    CHECK(blink_timer_update_idle(&timer, 120000, 300000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_is_paused(&timer));
    CHECK(blink_timer_is_idle_paused(&timer));
    CHECK(!blink_timer_is_manually_paused(&timer));
    CHECK(blink_timer_next_wakeup_ms(&timer, 300000) == 5000);
    CHECK(blink_timer_remaining_ms(&timer, 350000) == 900000);
    CHECK(blink_timer_update_idle(&timer, 200000, 380000) ==
          BLINK_TIMER_EVENT_NONE);

    /* Return before 5 min: auto-resumes with preserved remaining time. */
    CHECK(blink_timer_update_idle(&timer, 500, 400000) ==
          BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 400000) == 900000);
    CHECK(blink_timer_tick(&timer, 1299999) == BLINK_TIMER_EVENT_NONE);

    /* Idle reaching 299999ms pauses only (no reset yet). */
    CHECK(blink_timer_update_idle(&timer, 299999, 1299999) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_remaining_ms(&timer, 1299999) == 1);

    /* Exact 5 min idle: resets saved work duration once, stays paused. */
    CHECK(blink_timer_update_idle(&timer, 300000, 1300000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_is_paused(&timer));
    CHECK(blink_timer_is_idle_paused(&timer));
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 1300000) == 1200000);
    CHECK(blink_timer_update_idle(&timer, 600000, 1600000) ==
          BLINK_TIMER_EVENT_NONE);

    /* Return after 5+ min idle: resumes with fresh full work interval. */
    CHECK(blink_timer_update_idle(&timer, 0, 1600000) ==
          BLINK_TIMER_EVENT_RESUMED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 1600000) == 1200000);

    /* Direct jump from running to >= 5 min pauses and resets in one step. */
    CHECK(blink_timer_tick(&timer, 2000000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_update_idle(&timer, 400000, 2000000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_is_idle_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 2000000) == 1200000);
    CHECK(blink_timer_update_idle(&timer, 100, 2005000) ==
          BLINK_TIMER_EVENT_RESUMED);

    /* Idle during snooze preserves snooze before 5 min, resets to work at 5. */
    CHECK(blink_timer_break_now(&timer, 2006000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_snooze(&timer, 2007000) ==
          BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_update_idle(&timer, 120000, 2010000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_SNOOZED);
    CHECK(blink_timer_remaining_ms(&timer, 2010000) == 297000);
    CHECK(blink_timer_update_idle(&timer, 300000, 2200000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 2200000) == 1200000);
    CHECK(blink_timer_update_idle(&timer, 0, 2201000) ==
          BLINK_TIMER_EVENT_RESUMED);

    /* Idle during break pauses and saves fresh work interval. */
    CHECK(blink_timer_break_now(&timer, 2202000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_update_idle(&timer, 120000, 2203000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 2203000) == 1200000);

    /* Manual pause while idle-paused prevents auto-resume on return. */
    CHECK(blink_timer_pause(&timer, 2204000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_is_manually_paused(&timer));
    CHECK(blink_timer_next_wakeup_ms(&timer, 2204000) == 0);
    CHECK(blink_timer_update_idle(&timer, 0, 2205000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_paused(&timer));

    /* Manual resume clears both manual and idle pause. */
    CHECK(blink_timer_resume(&timer, 2206000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_is_paused(&timer));

    /* Manual pause protects remaining time from idle reset. */
    CHECK(blink_timer_tick(&timer, 2306000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_pause(&timer, 2306000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_remaining_ms(&timer, 2306000) == 1100000);
    CHECK(blink_timer_update_idle(&timer, 500000, 2806000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_remaining_ms(&timer, 2806000) == 1100000);
    CHECK(blink_timer_update_idle(&timer, 0, 2807000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_paused(&timer));
}

static void test_fullscreen_delay_and_idle(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg = short_config();
    CHECK(blink_timer_init(&timer, &cfg, 0));

    CHECK(blink_timer_set_fullscreen(&timer, true, 1000) ==
          BLINK_TIMER_EVENT_NONE);

    /* No input while fullscreen never pauses or resets. */
    CHECK(blink_timer_update_idle(&timer, 500000, 5000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(!blink_timer_is_paused(&timer));

    /* Break due while fullscreen is deferred until fullscreen exits. */
    CHECK(blink_timer_tick(&timer, 10000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_is_break_deferred(&timer));
    CHECK(blink_timer_next_wakeup_ms(&timer, 10000) == 5000);

    CHECK(blink_timer_set_fullscreen(&timer, false, 15000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
    CHECK(!blink_timer_is_break_deferred(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 15000) == 4000);

    /* Manual break_now also works during fullscreen and clears deferred. */
    CHECK(blink_timer_skip(&timer, 16000) == BLINK_TIMER_EVENT_BREAK_SKIPPED);
    CHECK(blink_timer_set_fullscreen(&timer, true, 17000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 26000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_break_deferred(&timer));
    CHECK(blink_timer_break_now(&timer, 27000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(!blink_timer_is_break_deferred(&timer));

    /* Deferred snooze triggers on exiting fullscreen. */
    CHECK(blink_timer_snooze(&timer, 28000) ==
          BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_tick(&timer, 34000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_break_deferred(&timer));
    CHECK(blink_timer_set_fullscreen(&timer, false, 36000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_BREAK);
}

static void test_suspend_reset(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 1000));

    /* Establish boottime baseline. */
    CHECK(blink_timer_check_suspend(&timer, 1000, 5000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 601000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_remaining_ms(&timer, 601000) == 600000);

    /* Short suspend (< 5 min) does not reset remaining work time. */
    CHECK(blink_timer_check_suspend(&timer, 602000, 726000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_remaining_ms(&timer, 602000) == 599000);

    /* Long suspend (>= 5 min) resets to full work interval. */
    CHECK(blink_timer_tick(&timer, 610000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_check_suspend(&timer, 611000, 1135000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 611000) == 1200000);

    /* Long suspend during break cancels break and starts fresh work. */
    CHECK(blink_timer_break_now(&timer, 612000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_handle_suspend(&timer, 300000, 613000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 613000) == 1200000);

    /* Long suspend clears idle pause and deferred fullscreen flag. */
    CHECK(blink_timer_update_idle(&timer, 120000, 700000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_handle_suspend(&timer, 300000, 705000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 705000) == 1200000);

    /* Explicit manual pause survives suspend. */
    CHECK(blink_timer_tick(&timer, 805000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_pause(&timer, 805000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_remaining_ms(&timer, 805000) == 1100000);
    CHECK(blink_timer_handle_suspend(&timer, 900000, 810000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_manually_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 810000) == 1100000);

    int64_t b1 = blink_timer_boottime_ms();
    int64_t b2 = blink_timer_boottime_ms();
    CHECK(b1 >= 0);
    CHECK(b2 >= b1);
}

static void test_screen_lock(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Unlock while not locked is a no-op. */
    CHECK(blink_timer_set_locked(&timer, false, 1000, 1000) ==
          BLINK_TIMER_EVENT_NONE);

    /* Lock pauses timer and disables polling wakeups. */
    CHECK(blink_timer_tick(&timer, 100000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_set_locked(&timer, true, 100000, 100000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_is_locked(&timer));
    CHECK(blink_timer_is_paused(&timer));
    CHECK(blink_timer_next_wakeup_ms(&timer, 100000) == 0);
    CHECK(blink_timer_set_locked(&timer, true, 110000, 110000) ==
          BLINK_TIMER_EVENT_NONE);

    /* Short unlock (< 5 min) resumes remaining time. */
    CHECK(blink_timer_set_locked(&timer, false, 220000, 220000) ==
          BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_is_locked(&timer));
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 220000) == 1100000);

    /* Lock during break cancels break and saves fresh work. */
    CHECK(blink_timer_break_now(&timer, 230000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_set_locked(&timer, true, 231000, 231000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_active_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 231000) == 1200000);

    /* Long unlock (>= 5 min) resets to full work even if fullscreen active. */
    CHECK(blink_timer_set_fullscreen(&timer, true, 232000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_set_locked(&timer, false, 532000, 532000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 532000) == 1200000);

    /* Manual pause survives lock and long unlock. */
    CHECK(blink_timer_tick(&timer, 632000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_pause(&timer, 632000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_remaining_ms(&timer, 632000) == 1100000);
    CHECK(blink_timer_set_locked(&timer, true, 633000, 633000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_set_locked(&timer, false, 1233000, 1233000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_manually_paused(&timer));
    CHECK(!blink_timer_is_locked(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 1233000) == 1100000);
}

static void test_pre_break_warning(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 60, 10, 30));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Outside 10 s window: no warning. */
    CHECK(!blink_timer_consume_warning(&timer, 49999));

    /* Inside 10 s window: fires exactly once per cycle. */
    CHECK(blink_timer_consume_warning(&timer, 50000));
    CHECK(!blink_timer_consume_warning(&timer, 55000));

    /* Break itself does not warn; next cycle warns again. */
    CHECK(blink_timer_tick(&timer, 60000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(!blink_timer_consume_warning(&timer, 61000));
    CHECK(blink_timer_skip(&timer, 62000) == BLINK_TIMER_EVENT_BREAK_SKIPPED);
    CHECK(!blink_timer_consume_warning(&timer, 111999));

    /* Suppressed during fullscreen, fires when fullscreen exits in window. */
    CHECK(blink_timer_set_fullscreen(&timer, true, 112000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(!blink_timer_consume_warning(&timer, 115000));
    CHECK(blink_timer_set_fullscreen(&timer, false, 116000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_consume_warning(&timer, 116000));
    CHECK(!blink_timer_consume_warning(&timer, 117000));

    /* Not triggered while paused. */
    CHECK(blink_timer_tick(&timer, 122000) == BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_snooze(&timer, 123000) ==
          BLINK_TIMER_EVENT_BREAK_SNOOZED);
    CHECK(blink_timer_pause(&timer, 145000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(!blink_timer_consume_warning(&timer, 145000));
    CHECK(blink_timer_resume(&timer, 150000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(blink_timer_consume_warning(&timer, 150000));
}

static void test_timed_pause(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    CHECK(blink_timer_pause_for(&timer, 0, 1000) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_pause_for(&timer, -5, 1000) == BLINK_TIMER_EVENT_NONE);

    /* Pause for 30 min counts down and auto-resumes into fresh work. */
    CHECK(blink_timer_pause_for(&timer, (int64_t)BLINK_PAUSE_30_MIN_SECONDS * 1000,
                                10000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_is_manually_paused(&timer));
    CHECK(blink_timer_pause_remaining_ms(&timer, 10000) == 1800000);
    CHECK(blink_timer_pause_remaining_seconds(&timer, 10001) == 1800);
    CHECK(blink_timer_next_wakeup_ms(&timer, 10000) == 60000);
    CHECK(blink_timer_next_wakeup_ms(&timer, 10250) == 59750);
    CHECK(blink_timer_next_wakeup_ms(&timer, 1750000) == 1000);

    /* Idle does not disturb timed manual pause. */
    CHECK(blink_timer_update_idle(&timer, 600000, 500000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 1809999) == BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_is_manually_paused(&timer));

    CHECK(blink_timer_tick(&timer, 1810000) == BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_is_paused(&timer));
    CHECK(blink_timer_state(&timer) == BLINK_TIMER_WORK);
    CHECK(blink_timer_remaining_ms(&timer, 1810000) == 1200000);
    CHECK(blink_timer_pause_remaining_ms(&timer, 1810000) == 0);

    /* Pause for 1 hour can be switched to indefinite pause. */
    CHECK(blink_timer_pause_for(&timer, (int64_t)BLINK_PAUSE_1_HOUR_SECONDS * 1000,
                                1820000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_pause_remaining_ms(&timer, 1820000) == 3600000);
    CHECK(blink_timer_pause(&timer, 1830000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_pause_remaining_ms(&timer, 1830000) == 0);
    CHECK(blink_timer_next_wakeup_ms(&timer, 1830000) == 0);
    CHECK(blink_timer_resume(&timer, 1840000) == BLINK_TIMER_EVENT_RESUMED);

    /* Timed pause expiring while locked resets work and stays locked. */
    CHECK(blink_timer_pause_for(&timer, (int64_t)BLINK_PAUSE_30_MIN_SECONDS * 1000,
                                1850000) == BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_set_locked(&timer, true, 1860000, 1860000) ==
          BLINK_TIMER_EVENT_NONE);
    CHECK(blink_timer_tick(&timer, 3650000) == BLINK_TIMER_EVENT_RESET);
    CHECK(blink_timer_is_locked(&timer));
    CHECK(!blink_timer_is_manually_paused(&timer));
    CHECK(blink_timer_remaining_ms(&timer, 3650000) == 1200000);
}

static void test_apply_config(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    CHECK(!blink_timer_apply_config(NULL, &cfg, 0));
    CHECK(!blink_timer_apply_config(&timer, NULL, 0));

    /* Shortening work clamps remaining time immediately. */
    BlinkTimerConfig shorter;
    CHECK(blink_timer_config_from_seconds(&shorter, 600, 15, 180));
    CHECK(blink_timer_apply_config(&timer, &shorter, 10000));
    CHECK(blink_timer_remaining_ms(&timer, 10000) == 600000);
    CHECK(timer.config.break_ms == 15000);
    CHECK(timer.config.snooze_ms == 180000);

    /* Lengthening work preserves current countdown without jumping upward. */
    BlinkTimerConfig longer;
    CHECK(blink_timer_config_from_seconds(&longer, 1800, 30, 600));
    CHECK(blink_timer_apply_config(&timer, &longer, 20000));
    CHECK(blink_timer_remaining_ms(&timer, 20000) == 590000);
}

static void test_stretch_reminder(void) {
    BlinkTimer timer;
    BlinkTimerConfig cfg;
    CHECK(blink_timer_config_from_seconds(&cfg, 1200, 20, 300));
    CHECK(blink_timer_init(&timer, &cfg, 0));

    /* Disabled by default. */
    CHECK(!blink_timer_consume_stretch_reminder(&timer, 3600000));

    blink_timer_set_stretch_enabled(&timer, true);
    CHECK(!blink_timer_consume_stretch_reminder(&timer, 1800000));

    /* Short eye breaks do not reset the 60 min stretch counter. */
    CHECK(blink_timer_break_now(&timer, 1800000) ==
          BLINK_TIMER_EVENT_BREAK_STARTED);
    CHECK(blink_timer_skip(&timer, 1820000) == BLINK_TIMER_EVENT_BREAK_SKIPPED);

    CHECK(!blink_timer_consume_stretch_reminder(&timer, 1799999));
    CHECK(blink_timer_consume_stretch_reminder(&timer, 1));
    CHECK(timer.stretch_active_ms == 0);

    /* 5 min idle reset clears accumulated stretch time. */
    CHECK(!blink_timer_consume_stretch_reminder(&timer, 1200000));
    CHECK(blink_timer_update_idle(&timer, 300000, 3600000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(timer.stretch_active_ms == 0);

    /* Disabling clears accumulated stretch time. */
    CHECK(blink_timer_update_idle(&timer, 0, 3610000) ==
          BLINK_TIMER_EVENT_RESUMED);
    CHECK(!blink_timer_consume_stretch_reminder(&timer, 600000));
    blink_timer_set_stretch_enabled(&timer, false);
    CHECK(timer.stretch_active_ms == 0);

    /* Long suspend and long lock reset stretch counter. */
    blink_timer_set_stretch_enabled(&timer, true);
    CHECK(!blink_timer_consume_stretch_reminder(&timer, 900000));
    CHECK(blink_timer_handle_suspend(&timer, 300000, 3620000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(timer.stretch_active_ms == 0);

    CHECK(!blink_timer_consume_stretch_reminder(&timer, 900000));
    CHECK(blink_timer_set_locked(&timer, true, 3630000, 3630000) ==
          BLINK_TIMER_EVENT_PAUSED);
    CHECK(blink_timer_set_locked(&timer, false, 3930000, 3930000) ==
          BLINK_TIMER_EVENT_RESET);
    CHECK(timer.stretch_active_ms == 0);
}

static void test_break_prompts(void) {
    size_t count = blink_timer_break_prompt_count();
    CHECK(count >= 2);
    const char *first = blink_timer_break_prompt(true, 0);
    CHECK(strcmp(first, "Look far away and blink.") == 0);

    for (size_t i = 0; i < count; i++) {
        CHECK(strcmp(blink_timer_break_prompt(false, i), first) == 0);
    }

    const char *second = blink_timer_break_prompt(true, 1);
    CHECK(strcmp(second, first) != 0);
    CHECK(strcmp(blink_timer_break_prompt(true, count), first) == 0);
    BlinkTimer timer = {0};
    timer.movement_break_active = true;
    timer.state = BLINK_TIMER_BREAK;
    timer.phase_started_ms = 1000;
    CHECK(strstr(blink_timer_movement_cue(&timer, 1000), "Neck tilt") != NULL);
    CHECK(strstr(blink_timer_movement_cue(&timer, 31000), "Shoulder roll") != NULL);
    CHECK(strstr(blink_timer_movement_cue(&timer, 91000), "Stand and walk") != NULL);
    CHECK(strstr(blink_timer_movement_safety_text(), "not medical advice") != NULL);
}

int main(void) {
    test_init_and_validation();
    test_work_break_cycle_and_suspend_jump();
    test_skip_and_snooze();
    test_pause_resume_and_break_now();
    test_monotonic_guard_and_helpers();
    test_idle_rules();
    test_fullscreen_delay_and_idle();
    test_suspend_reset();
    test_screen_lock();
    test_pre_break_warning();
    test_timed_pause();
    test_apply_config();
    test_stretch_reminder();
    test_break_prompts();
    printf("All timer tests passed.\n");
    return 0;
}
