package io.github.francescaclementine.blink.core

import kotlin.math.ceil

enum class BlinkPhase {
    STOPPED,
    WORK,
    BREAK,
    PAUSED,
    AWAY,
}

enum class BlinkEvent {
    WARN_PRE_BREAK,
    START_BREAK,
    BREAK_COMPLETED,
    STRETCH_REMINDER,
}

data class BlinkTickResult(
    val events: List<BlinkEvent>,
    val activeDeltaMs: Long,
)

/**
 * Pure Kotlin monotonic state machine mirroring Blink desktop's src/timer.c.
 * Zero Android framework imports so all transitions run as fast JVM unit tests.
 */
class BlinkTimer(
    workSeconds: Int = BlinkConfig.DEFAULT_WORK_SECONDS,
    breakSeconds: Int = BlinkConfig.DEFAULT_BREAK_SECONDS,
    snoozeSeconds: Int = BlinkConfig.DEFAULT_SNOOZE_SECONDS,
    awayResetSeconds: Int = BlinkConfig.DEFAULT_AWAY_RESET_SECONDS,
    stretchReminderEnabled: Boolean = false,
) {
    var workMs: Long = workSeconds.coerceAtLeast(1) * 1000L
        private set
    var breakMs: Long = breakSeconds.coerceAtLeast(1) * 1000L
        private set
    var snoozeMs: Long = snoozeSeconds.coerceAtLeast(1) * 1000L
        private set
    var awayResetMs: Long = awayResetSeconds.coerceAtLeast(1) * 1000L
        private set
    var stretchReminderEnabled: Boolean = stretchReminderEnabled

    var phase: BlinkPhase = BlinkPhase.STOPPED
        private set

    var phaseDurationMs: Long = workMs
        private set

    private var deadlineMs: Long = 0L
    private var pausedRemainingMs: Long = workMs
    private var timedPauseDeadlineMs: Long = 0L
    private var awayStartedMs: Long = 0L
    private var phaseBeforeAway: BlinkPhase = BlinkPhase.STOPPED
    private var lastNowMs: Long = 0L
    private var warnedThisCycle: Boolean = false
    private var stretchAccumMs: Long = 0L
    var movementBreakPending: Boolean = false
    var movementBreakActive: Boolean = false
    var eyeBreaksSinceMovement: Int = 0

    fun updateDurations(
        workSeconds: Int,
        breakSeconds: Int,
        snoozeSeconds: Int,
        awayResetSeconds: Int,
        stretchEnabled: Boolean,
        nowMs: Long,
    ) {
        workMs = workSeconds.coerceAtLeast(1) * 1000L
        breakMs = breakSeconds.coerceAtLeast(1) * 1000L
        snoozeMs = snoozeSeconds.coerceAtLeast(1) * 1000L
        awayResetMs = awayResetSeconds.coerceAtLeast(1) * 1000L
        stretchReminderEnabled = stretchEnabled
        if (!stretchEnabled) {
            stretchAccumMs = 0L
        }
        when (phase) {
            BlinkPhase.STOPPED -> {
                phaseDurationMs = workMs
                pausedRemainingMs = workMs
            }
            BlinkPhase.WORK -> {
                val rem = remainingMs(nowMs).coerceAtMost(workMs)
                phaseDurationMs = workMs
                deadlineMs = nowMs + rem
                warnedThisCycle = rem <= PRE_BREAK_WARN_MS
            }
            BlinkPhase.BREAK -> {
                val rem = remainingMs(nowMs).coerceAtMost(breakMs)
                phaseDurationMs = if (movementBreakActive) 120000L else breakMs
                deadlineMs = nowMs + rem
            }
            BlinkPhase.PAUSED -> {
                pausedRemainingMs = pausedRemainingMs.coerceAtMost(workMs)
                phaseDurationMs = workMs
            }
            BlinkPhase.AWAY -> Unit
        }
    }

    fun start(nowMs: Long) {
        phase = BlinkPhase.WORK
        phaseDurationMs = workMs
        deadlineMs = nowMs + workMs
        timedPauseDeadlineMs = 0L
        warnedThisCycle = false
        lastNowMs = nowMs
    }

    fun stop() {
        phase = BlinkPhase.STOPPED
        phaseDurationMs = workMs
        pausedRemainingMs = workMs
        deadlineMs = 0L
        timedPauseDeadlineMs = 0L
        awayStartedMs = 0L
        phaseBeforeAway = BlinkPhase.STOPPED
        warnedThisCycle = false
        stretchAccumMs = 0L
    }

    fun pause(nowMs: Long, durationSeconds: Int = 0) {
        when (phase) {
            BlinkPhase.WORK, BlinkPhase.BREAK -> {
                pausedRemainingMs = remainingMs(nowMs).coerceAtLeast(1000L)
                if (phase == BlinkPhase.BREAK) {
                    pausedRemainingMs = workMs
                    phaseDurationMs = workMs
                }
                phase = BlinkPhase.PAUSED
                timedPauseDeadlineMs = if (durationSeconds > 0) nowMs + durationSeconds * 1000L else 0L
                lastNowMs = nowMs
            }
            BlinkPhase.PAUSED -> {
                timedPauseDeadlineMs = if (durationSeconds > 0) nowMs + durationSeconds * 1000L else 0L
                lastNowMs = nowMs
            }
            BlinkPhase.STOPPED, BlinkPhase.AWAY -> Unit
        }
    }

    fun resume(nowMs: Long) {
        if (phase != BlinkPhase.PAUSED) return
        val rem = pausedRemainingMs.coerceIn(1000L, workMs)
        phase = BlinkPhase.WORK
        phaseDurationMs = workMs
        deadlineMs = nowMs + rem
        timedPauseDeadlineMs = 0L
        warnedThisCycle = rem <= PRE_BREAK_WARN_MS
        lastNowMs = nowMs
    }

    fun breakNow(nowMs: Long) {
        if (phase == BlinkPhase.STOPPED) {
            lastNowMs = nowMs
        }
        eyeBreaksSinceMovement++
        movementBreakActive = stretchReminderEnabled && (movementBreakPending || eyeBreaksSinceMovement >= 4)
        if (movementBreakActive) { movementBreakPending = false; eyeBreaksSinceMovement = 0; stretchAccumMs = 0L }
        phase = BlinkPhase.BREAK
        phaseDurationMs = if (movementBreakActive) 120000L else breakMs
        deadlineMs = nowMs + phaseDurationMs
        timedPauseDeadlineMs = 0L
        warnedThisCycle = true
        lastNowMs = nowMs
    }

    fun skip(nowMs: Long) {
        start(nowMs)
    }

    fun snooze(nowMs: Long) {
        phase = BlinkPhase.WORK
        phaseDurationMs = snoozeMs
        deadlineMs = nowMs + snoozeMs
        timedPauseDeadlineMs = 0L
        warnedThisCycle = snoozeMs <= PRE_BREAK_WARN_MS
        lastNowMs = nowMs
    }

    fun onScreenOff(nowMs: Long) {
        if (phase == BlinkPhase.STOPPED || phase == BlinkPhase.AWAY || phase == BlinkPhase.PAUSED) {
            return
        }
        phaseBeforeAway = phase
        pausedRemainingMs = if (phase == BlinkPhase.WORK) {
            remainingMs(nowMs).coerceIn(1000L, workMs)
        } else {
            workMs
        }
        awayStartedMs = nowMs
        phase = BlinkPhase.AWAY
        lastNowMs = nowMs
    }

    fun onScreenOn(nowMs: Long) {
        if (phase != BlinkPhase.AWAY) return
        val awayDuration = (nowMs - awayStartedMs).coerceAtLeast(0L)
        val shouldReset = awayDuration >= awayResetMs || phaseBeforeAway == BlinkPhase.BREAK
        if (shouldReset) {
            stretchAccumMs = 0L
            start(nowMs)
        } else {
            phase = BlinkPhase.WORK
            phaseDurationMs = workMs
            deadlineMs = nowMs + pausedRemainingMs.coerceIn(1000L, workMs)
            warnedThisCycle = pausedRemainingMs <= PRE_BREAK_WARN_MS
            lastNowMs = nowMs
        }
        awayStartedMs = 0L
        phaseBeforeAway = BlinkPhase.STOPPED
    }

    fun tick(nowMs: Long): BlinkTickResult {
        val dt = if (lastNowMs > 0L && nowMs > lastNowMs) nowMs - lastNowMs else 0L
        lastNowMs = nowMs
        val events = mutableListOf<BlinkEvent>()
        var activeDelta = 0L

        when (phase) {
            BlinkPhase.WORK -> {
                activeDelta = dt
                if (stretchReminderEnabled && dt > 0L) {
                    stretchAccumMs += dt
                    if (stretchAccumMs >= STRETCH_INTERVAL_MS) {
                        movementBreakPending = true            
                        stretchAccumMs -= STRETCH_INTERVAL_MS
                        events += BlinkEvent.STRETCH_REMINDER
                    }
                }
                val rem = deadlineMs - nowMs
                if (rem <= 0L) {
                    eyeBreaksSinceMovement++
        movementBreakActive = stretchReminderEnabled && (movementBreakPending || eyeBreaksSinceMovement >= 4)
        if (movementBreakActive) { movementBreakPending = false; eyeBreaksSinceMovement = 0; stretchAccumMs = 0L }
        phase = BlinkPhase.BREAK
                    phaseDurationMs = if (movementBreakActive) 120000L else breakMs
                    deadlineMs = nowMs + phaseDurationMs
                    warnedThisCycle = true
                    events += BlinkEvent.START_BREAK
                } else if (
                    !warnedThisCycle &&
                    phaseDurationMs > PRE_BREAK_WARN_MS &&
                    rem <= PRE_BREAK_WARN_MS
                ) {
                    warnedThisCycle = true
                    events += BlinkEvent.WARN_PRE_BREAK
                }
            }

            BlinkPhase.BREAK -> {
                if (nowMs >= deadlineMs) {
                    start(nowMs)
                    events += BlinkEvent.BREAK_COMPLETED
                }
            }

            BlinkPhase.PAUSED -> {
                if (timedPauseDeadlineMs > 0L && nowMs >= timedPauseDeadlineMs) {
                    resume(nowMs)
                }
            }

            BlinkPhase.STOPPED, BlinkPhase.AWAY -> Unit
        }

        return BlinkTickResult(events = events, activeDeltaMs = activeDelta)
    }

    fun remainingMs(nowMs: Long): Long = when (phase) {
        BlinkPhase.STOPPED -> workMs
        BlinkPhase.WORK, BlinkPhase.BREAK -> (deadlineMs - nowMs).coerceAtLeast(0L)
        BlinkPhase.PAUSED, BlinkPhase.AWAY -> pausedRemainingMs.coerceAtLeast(0L)
    }

    fun remainingSeconds(nowMs: Long): Long {
        val rem = remainingMs(nowMs)
        return if (rem <= 0L) 0L else ceil(rem / 1000.0).toLong()
    }

    fun timedPauseRemainingSeconds(nowMs: Long): Long {
        if (phase != BlinkPhase.PAUSED || timedPauseDeadlineMs <= 0L) return 0L
        val rem = (timedPauseDeadlineMs - nowMs).coerceAtLeast(0L)
        return if (rem <= 0L) 0L else ceil(rem / 1000.0).toLong()
    }

    fun progress(nowMs: Long): Float {
        if (phaseDurationMs <= 0L) return 0f
        val rem = remainingMs(nowMs).toFloat()
        return (rem / phaseDurationMs.toFloat()).coerceIn(0f, 1f)
    }

    companion object {
        const val PRE_BREAK_WARN_MS = 10_000L
        const val STRETCH_INTERVAL_MS = 60L * 60L * 1000L

        fun formatRemaining(seconds: Long): String {
            val s = seconds.coerceAtLeast(0L)
            val mins = s / 60L
            val secs = s % 60L
            return "%d:%02d".format(mins, secs)
        }

        fun formatDurationWords(seconds: Int): String {
            val s = seconds.coerceAtLeast(1)
            return when {
                s % 60 == 0 -> {
                    val mins = s / 60
                    if (mins == 1) "1 minute" else "$mins minutes"
                }
                s < 60 -> if (s == 1) "1 second" else "$s seconds"
                else -> "${s / 60} min ${s % 60} s"
            }
        }

        fun formatRuleText(workSeconds: Int, breakSeconds: Int): String =
            "20-20-20: Every ${formatDurationWords(workSeconds)}, look at something 20 feet (6 m) away for ${formatDurationWords(breakSeconds)}."

        val BREAK_PROMPTS: List<String> = listOf(
            "Look far away and blink.",
            "Blink slowly a few times.",
            "Relax your shoulders and unclench your jaw.",
            "Soften your gaze on a distant object.",
            "Rest your eyes closed for a moment.",
            "Check your posture and drop your shoulders.",
        )

        const val MOVEMENT_SAFETY_TEXT = "Move gently. Stop any cue that causes pain, numbness, dizziness, or sharp discomfort. Skip movements that do not suit your body. This guidance is general information and is not medical advice."
        val MOVEMENT_CUES = listOf(
            "Step 1 of 4. Neck tilt. Slowly tilt your head toward one shoulder. Switch sides halfway. Keep the range small and comfortable.",
            "Step 2 of 4. Shoulder roll. Roll both shoulders slowly in a comfortable circle. Breathe slowly and keep your neck relaxed.",
            "Step 3 of 4. Wrist stretch. Extend one arm and gently draw the fingers back with the other hand. Switch sides halfway. Use light pressure only.",
            "Step 4 of 4. Stand and walk. Stand if you are able. Walk at an easy pace and look far away. Sit again if you feel unsteady."
        )
        fun movementCue(elapsedMs: Long): String = MOVEMENT_CUES[((elapsedMs / 30000L).toInt()).coerceIn(0, 3)] + " " + MOVEMENT_SAFETY_TEXT
        fun breakPrompt(rotating: Boolean, breakIndex: Int): String {
            if (!rotating || BREAK_PROMPTS.isEmpty()) {
                return BREAK_PROMPTS.first()
            }
            val idx = ((breakIndex % BREAK_PROMPTS.size) + BREAK_PROMPTS.size) % BREAK_PROMPTS.size
            return BREAK_PROMPTS[idx]
        }
    }
}
