package io.github.francescaclementine.blink.core

import android.content.Context

enum class BreakMode {
    NOTIFICATION,
    OVERLAY,
}

data class BlinkConfig(
    val workSeconds: Int = DEFAULT_WORK_SECONDS,
    val breakSeconds: Int = DEFAULT_BREAK_SECONDS,
    val snoozeSeconds: Int = DEFAULT_SNOOZE_SECONDS,
    val awayResetSeconds: Int = DEFAULT_AWAY_RESET_SECONDS,
    val breakMode: BreakMode = BreakMode.NOTIFICATION,
    val soundEnabled: Boolean = false,
    val strictMode: Boolean = false,
    val stretchReminderEnabled: Boolean = false,
    val rotatingPrompts: Boolean = true,
    val startOnBoot: Boolean = false,
) {
    fun sanitized(): BlinkConfig = copy(
        workSeconds = workSeconds.coerceIn(MIN_WORK_SECONDS, MAX_WORK_SECONDS),
        breakSeconds = breakSeconds.coerceIn(MIN_BREAK_SECONDS, MAX_BREAK_SECONDS),
        snoozeSeconds = snoozeSeconds.coerceIn(MIN_SNOOZE_SECONDS, MAX_SNOOZE_SECONDS),
        awayResetSeconds = awayResetSeconds.coerceIn(MIN_AWAY_RESET_SECONDS, MAX_AWAY_RESET_SECONDS),
    )

    companion object {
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
        val modeName = prefs.getString(KEY_BREAK_MODE, BreakMode.NOTIFICATION.name)
        val mode = BreakMode.entries.firstOrNull { it.name == modeName } ?: BreakMode.NOTIFICATION
        return BlinkConfig(
            workSeconds = prefs.getInt(KEY_WORK_SECONDS, BlinkConfig.DEFAULT_WORK_SECONDS),
            breakSeconds = prefs.getInt(KEY_BREAK_SECONDS, BlinkConfig.DEFAULT_BREAK_SECONDS),
            snoozeSeconds = prefs.getInt(KEY_SNOOZE_SECONDS, BlinkConfig.DEFAULT_SNOOZE_SECONDS),
            awayResetSeconds = prefs.getInt(KEY_AWAY_RESET_SECONDS, BlinkConfig.DEFAULT_AWAY_RESET_SECONDS),
            breakMode = mode,
            soundEnabled = prefs.getBoolean(KEY_SOUND_ENABLED, false),
            strictMode = prefs.getBoolean(KEY_STRICT_MODE, false),
            stretchReminderEnabled = prefs.getBoolean(KEY_STRETCH_ENABLED, false),
            rotatingPrompts = prefs.getBoolean(KEY_ROTATING_PROMPTS, true),
            startOnBoot = prefs.getBoolean(KEY_START_ON_BOOT, false),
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
            .putBoolean(KEY_STRICT_MODE, clean.strictMode)
            .putBoolean(KEY_STRETCH_ENABLED, clean.stretchReminderEnabled)
            .putBoolean(KEY_ROTATING_PROMPTS, clean.rotatingPrompts)
            .putBoolean(KEY_START_ON_BOOT, clean.startOnBoot)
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
        const val KEY_STRICT_MODE = "strict_mode"
        const val KEY_STRETCH_ENABLED = "stretch_reminder_enabled"
        const val KEY_ROTATING_PROMPTS = "rotatingPrompts"
        const val KEY_START_ON_BOOT = "start_on_boot"
    }
}
