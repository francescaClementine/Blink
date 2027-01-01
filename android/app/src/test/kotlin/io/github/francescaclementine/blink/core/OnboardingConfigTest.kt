package io.github.francescaclementine.blink.core

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Test

class OnboardingConfigTest {
    @Test
    fun freshConfigOffersSetupWithBalancedRhythm() {
        val config = BlinkConfig()
        assertFalse(config.onboardingDone)
        assertEquals(BreakRhythm.BALANCED, config.rhythm())
    }

    @Test
    fun everyRhythmSurvivesSanitizingAndIsRecognised() {
        for (rhythm in BreakRhythm.entries) {
            val config = BlinkConfig().withRhythm(rhythm).sanitized()
            assertEquals(rhythm.workSeconds, config.workSeconds)
            assertEquals(rhythm.breakSeconds, config.breakSeconds)
            assertEquals(rhythm.snoozeSeconds, config.snoozeSeconds)
            assertEquals(rhythm, config.rhythm())
        }
    }

    @Test
    fun handTunedScheduleMatchesNoRhythm() {
        assertNull(BlinkConfig(workSeconds = 1500).rhythm())
        assertNull(BlinkConfig(snoozeSeconds = 600).rhythm())
    }

    @Test
    fun rhythmLeavesOtherSettingsAlone() {
        val config = BlinkConfig(strictMode = true, personalBreakNote = "Sit up", awayResetSeconds = 600)
        assertEquals(
            config.copy(workSeconds = 2700, breakSeconds = 45, snoozeSeconds = 600),
            config.withRhythm(BreakRhythm.FOCUS),
        )
    }

    @Test
    fun deskCheckKeepsOnlyKnownItems() {
        assertEquals(0b0101, BlinkConfig(deskCheck = 0b0101).sanitized().deskCheck)
        assertEquals(0b1111, BlinkConfig(deskCheck = -1).sanitized().deskCheck)
    }
}
