package io.github.francescaclementine.blink.core

import android.content.Context

enum class BreakMode {
    NOTIFICATION,
    OVERLAY,
}

/** Starting schedules offered during setup; same values as linux/src/presets.h. */
enum class BreakRhythm(val workSeconds: Int, val breakSeconds: Int, val snoozeSeconds: Int) {
    GENTLE(15 * 60, 30, 5 * 60),
    BALANCED(20 * 60, 20, 5 * 60),
    FOCUS(45 * 60, 45, 10 * 60),
}

data class BlinkConfig(
    val workSeconds: Int = DEFAULT_WORK_SECONDS,
    val breakSeconds: Int = DEFAULT_BREAK_SECONDS,
    val snoozeSeconds: Int = DEFAULT_SNOOZE_SECONDS,
    val awayResetSeconds: Int = DEFAULT_AWAY_RESET_SECONDS,
    val breakMode: BreakMode = BreakMode.OVERLAY,
    val soundEnabled: Boolean = false,
    val soundUri: String = "",
    val strictMode: Boolean = false,
    val stretchReminderEnabled: Boolean = false,
    val rotatingPrompts: Boolean = true,
    val startOnBoot: Boolean = false,
    val personalBreakNote: String = "",
    val onboardingDone: Boolean = false,
    val careBreathing: Boolean = false,
    val careHydration: Boolean = false,
    /** One bit per item of the desk checklist. */
    val deskCheck: Int = 0,
) {
    /** The rhythm matching this schedule, or null when it was tuned by hand. */
    fun rhythm(): BreakRhythm? = BreakRhythm.entries.firstOrNull {
        it.workSeconds == workSeconds && it.breakSeconds == breakSeconds && it.snoozeSeconds == snoozeSeconds
    }

    fun withRhythm(rhythm: BreakRhythm): BlinkConfig = copy(
        workSeconds = rhythm.workSeconds,
        breakSeconds = rhythm.breakSeconds,
        snoozeSeconds = rhythm.snoozeSeconds,
    )

    fun breakCaption(prompt: String): String =
        if (personalBreakNote.isBlank()) prompt else "$personalBreakNote\n$prompt"

    fun sanitized(): BlinkConfig = copy(
        workSeconds = workSeconds.coerceIn(MIN_WORK_SECONDS, MAX_WORK_SECONDS),
        breakSeconds = breakSeconds.coerceIn(MIN_BREAK_SECONDS, MAX_BREAK_SECONDS),
        snoozeSeconds = snoozeSeconds.coerceIn(MIN_SNOOZE_SECONDS, MAX_SNOOZE_SECONDS),
        awayResetSeconds = awayResetSeconds.coerceIn(MIN_AWAY_RESET_SECONDS, MAX_AWAY_RESET_SECONDS),
        soundUri = soundUri.trim(),
        personalBreakNote = limitBreakNote(personalBreakNote.trim()).trimEnd(),
        deskCheck = deskCheck and ((1 shl DESK_CHECK_COUNT) - 1),
    )

    companion object {
        const val MAX_NOTE_LENGTH = 120
        const val DESK_CHECK_COUNT = 4

        // Preserve spaces while typing and avoid cutting a surrogate pair in half.
        fun limitBreakNote(input: String): String {
            val line = input.lineSequence().joinToString(" ")
                .replace('\u2028', ' ').replace('\u2029', ' ')
            if (line.codePointCount(0, line.length) <= MAX_NOTE_LENGTH) return line
            return line.substring(0, line.offsetByCodePoints(0, MAX_NOTE_LENGTH))
        }

        const val DEFAULT_WORK_SECONDS = 1200
        const val DEFAULT_BREAK_SECONDS = 20
        const val DEFAULT_SNOOZE_SECONDS = 300
        const val DEFAULT_AWAY_RESET_SECONDS = 300

        const val MIN_WORK_SECONDS = 5
        const val MAX_WORK_SECONDS = 7200
        const val MIN_BREAK_SECONDS = 3
        const val MAX_BREAK_SECONDS = 600
        const val MIN_SNOOZE_SECONDS = 5
        const val MAX_SNOOZE_SECONDS = 3600
        const val MIN_AWAY_RESET_SECONDS = 10
        const val MAX_AWAY_RESET_SECONDS = 3600
    }
}

class BlinkConfigStore(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    fun load(): BlinkConfig {
        val modeName = prefs.getString(KEY_BREAK_MODE, BreakMode.OVERLAY.name)
        val mode = BreakMode.entries.firstOrNull { it.name == modeName } ?: BreakMode.OVERLAY
        return BlinkConfig(
            workSeconds = prefs.getInt(KEY_WORK_SECONDS, BlinkConfig.DEFAULT_WORK_SECONDS),
            breakSeconds = prefs.getInt(KEY_BREAK_SECONDS, BlinkConfig.DEFAULT_BREAK_SECONDS),
            snoozeSeconds = prefs.getInt(KEY_SNOOZE_SECONDS, BlinkConfig.DEFAULT_SNOOZE_SECONDS),
            awayResetSeconds = prefs.getInt(KEY_AWAY_RESET_SECONDS, BlinkConfig.DEFAULT_AWAY_RESET_SECONDS),
            breakMode = mode,
            soundEnabled = prefs.getBoolean(KEY_SOUND_ENABLED, false),
            soundUri = prefs.getString(KEY_SOUND_URI, "").orEmpty(),
            strictMode = prefs.getBoolean(KEY_STRICT_MODE, false),
            stretchReminderEnabled = prefs.getBoolean(KEY_STRETCH_ENABLED, false),
            rotatingPrompts = prefs.getBoolean(KEY_ROTATING_PROMPTS, true),
            startOnBoot = prefs.getBoolean(KEY_START_ON_BOOT, false),
            personalBreakNote = prefs.getString(KEY_PERSONAL_BREAK_NOTE, "").orEmpty(),
            // Settings saved before onboarding existed belong to an existing user.
            onboardingDone = prefs.getBoolean(KEY_ONBOARDING_DONE, prefs.contains(KEY_WORK_SECONDS)),
            careBreathing = prefs.getBoolean(KEY_CARE_BREATHING, false),
            careHydration = prefs.getBoolean(KEY_CARE_HYDRATION, false),
            deskCheck = prefs.getInt(KEY_DESK_CHECK, 0),
        ).sanitized()
    }

    fun save(config: BlinkConfig): BlinkConfig {
        val clean = config.sanitized()
        prefs.edit()
            .putInt(KEY_WORK_SECONDS, clean.workSeconds)
            .putInt(KEY_BREAK_SECONDS, clean.breakSeconds)
            .putInt(KEY_SNOOZE_SECONDS, clean.snoozeSeconds)
            .putInt(KEY_AWAY_RESET_SECONDS, clean.awayResetSeconds)
            .putString(KEY_BREAK_MODE, clean.breakMode.name)
            .putBoolean(KEY_SOUND_ENABLED, clean.soundEnabled)
            .putString(KEY_SOUND_URI, clean.soundUri)
            .putBoolean(KEY_STRICT_MODE, clean.strictMode)
            .putBoolean(KEY_STRETCH_ENABLED, clean.stretchReminderEnabled)
            .putBoolean(KEY_ROTATING_PROMPTS, clean.rotatingPrompts)
            .putBoolean(KEY_START_ON_BOOT, clean.startOnBoot)
            .putString(KEY_PERSONAL_BREAK_NOTE, clean.personalBreakNote)
            .putBoolean(KEY_ONBOARDING_DONE, clean.onboardingDone)
            .putBoolean(KEY_CARE_BREATHING, clean.careBreathing)
            .putBoolean(KEY_CARE_HYDRATION, clean.careHydration)
            .putInt(KEY_DESK_CHECK, clean.deskCheck)
            .apply()
        return clean
    }

    private companion object {
        const val PREFS_NAME = "blink_config"
        const val KEY_WORK_SECONDS = "work_seconds"
        const val KEY_BREAK_SECONDS = "break_seconds"
        const val KEY_SNOOZE_SECONDS = "snooze_seconds"
        const val KEY_AWAY_RESET_SECONDS = "away_reset_seconds"
        const val KEY_BREAK_MODE = "break_mode"
        const val KEY_SOUND_ENABLED = "sound_enabled"
        const val KEY_SOUND_URI = "sound_uri"
        const val KEY_STRICT_MODE = "strict_mode"
        const val KEY_STRETCH_ENABLED = "stretch_reminder_enabled"
        const val KEY_ROTATING_PROMPTS = "rotatingPrompts"
        const val KEY_PERSONAL_BREAK_NOTE = "personal_break_note"
        const val KEY_START_ON_BOOT = "start_on_boot"
        const val KEY_ONBOARDING_DONE = "onboarding_done"
        const val KEY_CARE_BREATHING = "care_breathing"
        const val KEY_CARE_HYDRATION = "care_hydration"
        const val KEY_DESK_CHECK = "desk_check"
    }
}
