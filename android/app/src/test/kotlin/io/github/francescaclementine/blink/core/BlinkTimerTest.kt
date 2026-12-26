package io.github.francescaclementine.blink.core

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class BlinkTimerTest {
    @Test
    fun workWarnsThenStartsAndCompletesBreak() {
        val timer = BlinkTimer(workSeconds = 20, breakSeconds = 5, snoozeSeconds = 10, awayResetSeconds = 30)
        timer.start(1000L)
        assertEquals(BlinkPhase.WORK, timer.phase)

        val early = timer.tick(5000L)
        assertTrue(early.events.isEmpty())
        assertEquals(4000L, early.activeDeltaMs)

        val warn = timer.tick(12_000L)
        assertEquals(listOf(BlinkEvent.WARN_PRE_BREAK), warn.events)

        val startBreak = timer.tick(21_000L)
        assertEquals(listOf(BlinkEvent.START_BREAK), startBreak.events)
        assertEquals(BlinkPhase.BREAK, timer.phase)
        assertEquals(5L, timer.remainingSeconds(21_000L))

        val done = timer.tick(26_000L)
        assertEquals(listOf(BlinkEvent.BREAK_COMPLETED), done.events)
        assertEquals(BlinkPhase.WORK, timer.phase)
    }

    @Test
    fun screenOffPausesAndResetsAfterAwayThreshold() {
        val timer = BlinkTimer(workSeconds = 60, breakSeconds = 10, awayResetSeconds = 30)
        timer.start(0L)
        timer.tick(20_000L)
        timer.onScreenOff(20_000L)
        assertEquals(BlinkPhase.AWAY, timer.phase)

        // Short screen-off resumes where it left off.
        timer.onScreenOn(35_000L)
        assertEquals(BlinkPhase.WORK, timer.phase)
        assertEquals(40L, timer.remainingSeconds(35_000L))

        // Long screen-off resets to a fresh work cycle.
        timer.onScreenOff(40_000L)
        timer.onScreenOn(80_000L)
        assertEquals(BlinkPhase.WORK, timer.phase)
        assertEquals(60L, timer.remainingSeconds(80_000L))
    }

    @Test
    fun timedPauseResumesAutomatically() {
        val timer = BlinkTimer(workSeconds = 60, breakSeconds = 10)
        timer.start(0L)
        timer.tick(10_000L)
        timer.pause(10_000L, durationSeconds = 30)
        assertEquals(BlinkPhase.PAUSED, timer.phase)
        assertTrue(timer.tick(30_000L).events.isEmpty())
        assertEquals(BlinkPhase.PAUSED, timer.phase)

        timer.tick(40_000L)
        assertEquals(BlinkPhase.WORK, timer.phase)
        assertEquals(50L, timer.remainingSeconds(40_000L))
    }

    @Test
    fun skipAndSnoozeWorkAndStretchFires() {
        val timer = BlinkTimer(
            workSeconds = 1200,
            breakSeconds = 20,
            snoozeSeconds = 300,
            stretchReminderEnabled = true,
        )
        timer.start(0L)
        timer.breakNow(5000L)
        assertEquals(BlinkPhase.BREAK, timer.phase)
        timer.snooze(6000L)
        assertEquals(BlinkPhase.WORK, timer.phase)
        assertEquals(300L, timer.remainingSeconds(6000L))
        timer.skip(7000L)
        assertEquals(1200L, timer.remainingSeconds(7000L))

        val res = timer.tick(7000L + 3_600_000L)
        assertTrue(res.events.contains(BlinkEvent.STRETCH_REMINDER))
    }

    @Test
    fun movementCuesAdvanceEveryThirtySeconds() {
        assertTrue(BlinkTimer.movementCue(0L).contains("Neck tilt"))
        assertTrue(BlinkTimer.movementCue(30000L).contains("Shoulder roll"))
        assertTrue(BlinkTimer.movementCue(90000L).contains("Stand and walk"))
        assertTrue(BlinkTimer.movementCue(0L).contains("not medical advice"))
    }

    @Test
    fun breakPromptsRotateAndFallbackWhenDisabled() {
        val prompts = BlinkTimer.BREAK_PROMPTS
        assertTrue(prompts.size >= 2)
        assertEquals("Look far away and blink.", prompts.first())

        for (i in 0..prompts.size * 2) {
            assertEquals("Look far away and blink.", BlinkTimer.breakPrompt(rotating = false, breakIndex = i))
            assertEquals(prompts[i % prompts.size], BlinkTimer.breakPrompt(rotating = true, breakIndex = i))
        }
    }
}
