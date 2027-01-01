#ifndef BLINK_ONBOARDING_H
#define BLINK_ONBOARDING_H

#include "config.h"

#include <stdbool.h>

typedef struct BlinkOnboarding BlinkOnboarding;

typedef struct {
    /* Finished: config holds the choices, with onboarding_done set. Water
     * tracking is separate because it is stored with the hydration data. */
    void (*on_finish)(const BlinkConfig *config, bool track_water,
                      void *user_data);
    /* Skipped or closed: nothing the user picked should be applied. */
    void (*on_skip)(void *user_data);
    void *user_data;
} BlinkOnboardingCallbacks;

BlinkOnboarding *blink_onboarding_new(const BlinkOnboardingCallbacks *callbacks);
void blink_onboarding_show(BlinkOnboarding *onboarding,
                           const BlinkConfig *current, bool tracks_water);
bool blink_onboarding_is_open(const BlinkOnboarding *onboarding);
void blink_onboarding_free(BlinkOnboarding *onboarding);

#endif /* BLINK_ONBOARDING_H */
