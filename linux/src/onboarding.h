#ifndef BLINK_ONBOARDING_H
#define BLINK_ONBOARDING_H

#include "config.h"

typedef struct BlinkOnboarding BlinkOnboarding;

typedef struct {
    /* Finished: config holds every choice, with onboarding_done set. */
    void (*on_finish)(const BlinkConfig *config, void *user_data);
    /* Skipped or closed: nothing the user picked should be applied. */
    void (*on_skip)(void *user_data);
    void *user_data;
} BlinkOnboardingCallbacks;

BlinkOnboarding *blink_onboarding_new(const BlinkOnboardingCallbacks *callbacks);
void blink_onboarding_show(BlinkOnboarding *onboarding,
                           const BlinkConfig *current);
bool blink_onboarding_is_open(const BlinkOnboarding *onboarding);
void blink_onboarding_free(BlinkOnboarding *onboarding);

#endif /* BLINK_ONBOARDING_H */
