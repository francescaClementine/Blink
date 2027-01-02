#include "presets.h"
#include <assert.h>

static void check(BlinkPreset id, int work, int rest, int snooze) {
    BlinkDurations d = blink_preset(id);
    assert(d.work_minutes == work);
    assert(d.break_seconds == rest);
    assert(d.snooze_minutes == snooze);
}

int main(void) {
    check(GENTLE, 15, 30, 5);
    check(BALANCED, 20, 20, 5);
    check(FOCUS, 45, 45, 10);

    BlinkPreset found = GENTLE;
    assert(blink_preset_find(1200, 20, 300, &found) && found == BALANCED);
    assert(blink_preset_find(2700, 45, 600, &found) && found == FOCUS);
    assert(blink_preset_find(900, 30, 300, &found) && found == GENTLE);
    assert(!blink_preset_find(1200, 20, 600, &found) && found == GENTLE);
    return 0;
}
