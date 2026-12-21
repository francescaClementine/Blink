#ifndef BLINK_ACTIVITY_H
#define BLINK_ACTIVITY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct BlinkActivity BlinkActivity;

BlinkActivity *blink_activity_new(void);
bool blink_activity_get_idle_ms(BlinkActivity *activity, int64_t *out_idle_ms);
bool blink_activity_is_fullscreen(BlinkActivity *activity);
void blink_activity_free(BlinkActivity *activity);

#endif /* BLINK_ACTIVITY_H */
