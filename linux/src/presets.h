#ifndef BLINK_PRESETS_H
#define BLINK_PRESETS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { GENTLE, BALANCED, FOCUS } BlinkPreset;

typedef struct {
    int work_minutes;
    int break_seconds;
    int snooze_minutes;
} BlinkDurations;

static inline BlinkDurations blink_preset(BlinkPreset preset) {
    switch (preset) {
    case GENTLE:
        return (BlinkDurations){15, 30, 5};
    case FOCUS:
        return (BlinkDurations){45, 45, 10};
    case BALANCED:
    default:
        return (BlinkDurations){20, 20, 5};
    }
}

/* Finds the preset matching a schedule; false leaves *out untouched. */
static inline bool blink_preset_find(int64_t work_seconds,
                                     int64_t break_seconds,
                                     int64_t snooze_seconds,
                                     BlinkPreset *out) {
    for (int i = GENTLE; i <= FOCUS; i++) {
        BlinkDurations d = blink_preset((BlinkPreset)i);
        if (work_seconds == (int64_t)d.work_minutes * 60 &&
            break_seconds == d.break_seconds &&
            snooze_seconds == (int64_t)d.snooze_minutes * 60) {
            *out = (BlinkPreset)i;
            return true;
        }
    }
    return false;
}

#endif
