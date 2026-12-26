package io.github.francescaclementine.blink.service

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.media.AudioManager
import android.media.ToneGenerator
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager
import android.os.SystemClock
import android.provider.Settings
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import io.github.francescaclementine.blink.BreakActivity
import io.github.francescaclementine.blink.MainActivity
import io.github.francescaclementine.blink.R
import io.github.francescaclementine.blink.core.BlinkConfig
import io.github.francescaclementine.blink.core.BlinkConfigStore
import io.github.francescaclementine.blink.core.BlinkEvent
import io.github.francescaclementine.blink.core.BlinkPhase
import io.github.francescaclementine.blink.core.BlinkRuntime
import io.github.francescaclementine.blink.core.BlinkStatsModel
import io.github.francescaclementine.blink.core.BlinkStatsStore
import io.github.francescaclementine.blink.core.BlinkTimer
import io.github.francescaclementine.blink.core.BreakMode
import java.time.LocalDate

class BlinkService : Service() {
    private val handler = Handler(Looper.getMainLooper())
    private lateinit var nm: NotificationManager
    private lateinit var configStore: BlinkConfigStore
    private lateinit var statsStore: BlinkStatsStore
    private lateinit var config: BlinkConfig
    private lateinit var stats: BlinkStatsModel
    private lateinit var timer: BlinkTimer
    private lateinit var overlay: BlinkOverlayController

    private var lastStatsSaveMs = 0L
    private var receiverRegistered = false
    private var breakPromptIndex = 0
    private var currentBreakPrompt = BlinkTimer.BREAK_PROMPTS.first()

    private val screenReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            val now = SystemClock.elapsedRealtime()
            when (intent.action) {
                Intent.ACTION_SCREEN_OFF -> {
                    handler.removeCallbacks(tickRunnable)
                    overlay.dismiss()
                    dismissBreakNotification()
                    timer.onScreenOff(now)
                    statsStore.save(stats)
                    publishAndNotify(now)
                }
                Intent.ACTION_SCREEN_ON -> {
                    timer.onScreenOn(now)
                    publishAndNotify(now)
                    scheduleNextTick(now)
                }
            }
        }
    }

    private val tickRunnable = Runnable { onTick() }

    override fun onCreate() {
        super.onCreate()
        nm = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        configStore = BlinkConfigStore(this)
        statsStore = BlinkStatsStore(this)
        config = configStore.load()
        stats = statsStore.load()
        timer = BlinkTimer(
            workSeconds = config.workSeconds,
            breakSeconds = config.breakSeconds,
            snoozeSeconds = config.snoozeSeconds,
            awayResetSeconds = config.awayResetSeconds,
            stretchReminderEnabled = config.stretchReminderEnabled,
        )
        overlay = BlinkOverlayController(
            context = this,
            onSkip = { handleSkip() },
            onSnooze = { handleSnooze() },
        )
        createChannels()

        val filter = IntentFilter().apply {
            addAction(Intent.ACTION_SCREEN_OFF)
            addAction(Intent.ACTION_SCREEN_ON)
        }
        ContextCompat.registerReceiver(
            this,
            screenReceiver,
            filter,
            ContextCompat.RECEIVER_NOT_EXPORTED,
        )
        receiverRegistered = true
        BlinkRuntime.ensureLoaded(this)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val now = SystemClock.elapsedRealtime()
        when (intent?.action) {
            ACTION_START -> {
                config = configStore.load()
                timer.updateDurations(
                    config.workSeconds,
                    config.breakSeconds,
                    config.snoozeSeconds,
                    config.awayResetSeconds,
                    config.stretchReminderEnabled,
                    now,
                )
                if (timer.phase == BlinkPhase.STOPPED) {
                    timer.start(now)
                    val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
                    if (!pm.isInteractive) {
                        timer.onScreenOff(now)
                    }
                }
                enterForeground(buildStatusNotification(now))
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_STOP -> {
                handler.removeCallbacks(tickRunnable)
                overlay.dismiss()
                dismissBreakNotification()
                dismissWarningNotification()
                timer.stop()
                statsStore.save(stats)
                BlinkRuntime.publish(timer, config, stats, now)
                stopForeground(STOP_FOREGROUND_REMOVE)
                stopSelf()
                return START_NOT_STICKY
            }
            ACTION_PAUSE -> {
                overlay.dismiss()
                dismissBreakNotification()
                dismissWarningNotification()
                timer.pause(now)
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_PAUSE_30M -> {
                overlay.dismiss()
                dismissBreakNotification()
                dismissWarningNotification()
                timer.pause(now, 30 * 60)
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_PAUSE_1H -> {
                overlay.dismiss()
                dismissBreakNotification()
                dismissWarningNotification()
                timer.pause(now, 60 * 60)
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_RESUME -> {
                timer.resume(now)
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_BREAK_NOW -> {
                dismissWarningNotification()
                timer.breakNow(now)
                advanceBreakPrompt()
                enterForeground(buildStatusNotification(now))
                presentBreak(now)
                publishAndNotify(now)
                scheduleNextTick(now)
            }
            ACTION_SKIP -> handleSkip()
            ACTION_SNOOZE -> handleSnooze()
            ACTION_RELOAD_CONFIG -> {
                config = configStore.load()
                timer.updateDurations(
                    config.workSeconds,
                    config.breakSeconds,
                    config.snoozeSeconds,
                    config.awayResetSeconds,
                    config.stretchReminderEnabled,
                    now,
                )
                publishAndNotify(now)
                if (timer.phase != BlinkPhase.STOPPED) {
                    scheduleNextTick(now)
                }
            }
            else -> {
                if (timer.phase == BlinkPhase.STOPPED) {
                    timer.start(now)
                }
                enterForeground(buildStatusNotification(now))
                publishAndNotify(now)
                scheduleNextTick(now)
            }
        }
        return START_STICKY
    }

    private fun handleSkip() {
        val now = SystemClock.elapsedRealtime()
        overlay.dismiss()
        dismissBreakNotification()
        dismissWarningNotification()
        if (timer.phase == BlinkPhase.BREAK) {
            stats.recordSkipped(LocalDate.now())
            statsStore.save(stats)
        }
        timer.skip(now)
        publishAndNotify(now)
        scheduleNextTick(now)
    }

    private fun handleSnooze() {
        val now = SystemClock.elapsedRealtime()
        overlay.dismiss()
        dismissBreakNotification()
        dismissWarningNotification()
        if (timer.phase == BlinkPhase.BREAK) {
            stats.recordSnoozed(LocalDate.now())
            statsStore.save(stats)
        }
        timer.snooze(now)
        publishAndNotify(now)
        scheduleNextTick(now)
    }

    private fun onTick() {
        val now = SystemClock.elapsedRealtime()
        val result = timer.tick(now)
        if (result.activeDeltaMs > 0L) {
            stats.addActiveMs(LocalDate.now(), result.activeDeltaMs)
            if (now - lastStatsSaveMs >= 60_000L) {
                statsStore.save(stats)
                lastStatsSaveMs = now
            }
        }

        for (event in result.events) {
            when (event) {
                BlinkEvent.WARN_PRE_BREAK -> postWarningNotification()
                BlinkEvent.START_BREAK -> {
                    dismissWarningNotification()
                    advanceBreakPrompt()
                    presentBreak(now)
                }
                BlinkEvent.BREAK_COMPLETED -> {
                    overlay.dismiss()
                    dismissBreakNotification()
                    stats.recordCompleted(LocalDate.now())
                    statsStore.save(stats)
                    playChimeIfEnabled()
                }
                BlinkEvent.STRETCH_REMINDER -> postStretchNotification()
            }
        }

        publishAndNotify(now)
        scheduleNextTick(now)
    }

    private fun scheduleNextTick(now: Long) {
        handler.removeCallbacks(tickRunnable)
        val delayMs = when (timer.phase) {
            BlinkPhase.STOPPED, BlinkPhase.AWAY -> return
            BlinkPhase.BREAK -> 1000L
            BlinkPhase.WORK -> {
                val rem = timer.remainingMs(now)
                when {
                    rem <= 15_000L -> 1000L
                    rem <= 60_000L -> ((rem - 10_000L).coerceIn(1000L, 5000L))
                    else -> 10_000L
                }
            }
            BlinkPhase.PAUSED -> {
                val timed = timer.timedPauseRemainingSeconds(now)
                if (timed <= 0L) return
                (timed * 1000L).coerceAtMost(30_000L)
            }
        }
        handler.postDelayed(tickRunnable, delayMs)
    }

    private fun advanceBreakPrompt() {
        currentBreakPrompt = BlinkTimer.breakPrompt(config.rotatingPrompts, breakPromptIndex)
        if (config.rotatingPrompts) {
            breakPromptIndex++
        }
    }

    private fun presentBreak(now: Long) {
        playChimeIfEnabled()
        val remMs = timer.remainingMs(now)
        val useOverlay = config.breakMode == BreakMode.OVERLAY && Settings.canDrawOverlays(this)
        if (useOverlay) {
            overlay.show(config, remMs, if (timer.movementBreakActive) BlinkTimer.movementCue(120000L - remMs) else currentBreakPrompt)
        } else {
            postBreakNotification()
            if (config.breakMode == BreakMode.OVERLAY) {
                runCatching {
                    startActivity(
                        Intent(this, BreakActivity::class.java).apply {
                            flags = Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP
                        },
                    )
                }
            }
        }
    }

    private fun playChimeIfEnabled() {
        if (!config.soundEnabled) return
        runCatching {
            val tg = ToneGenerator(AudioManager.STREAM_NOTIFICATION, 45)
            tg.startTone(ToneGenerator.TONE_PROP_BEEP, 160)
            handler.postDelayed({ runCatching { tg.release() } }, 350L)
        }
    }

    private fun enterForeground(notification: Notification) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(
                NOTIF_STATUS_ID,
                notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE,
            )
        } else {
            startForeground(NOTIF_STATUS_ID, notification)
        }
    }

    private fun publishAndNotify(now: Long) {
        BlinkRuntime.publish(timer, config, stats, now, currentBreakPrompt)
        if (timer.phase != BlinkPhase.STOPPED) {
            runCatching { nm.notify(NOTIF_STATUS_ID, buildStatusNotification(now)) }
        }
    }

    private fun buildStatusNotification(now: Long): Notification {
        val rem = timer.remainingSeconds(now)
        val (title, text) = when (timer.phase) {
            BlinkPhase.WORK -> "Blink · ${BlinkTimer.formatRemaining(rem)}" to "Next eye break in ${BlinkTimer.formatRemaining(rem)}"
            BlinkPhase.BREAK -> "Eye break · ${rem} s" to "Look 20 feet (6 m) away and blink."
            BlinkPhase.PAUSED -> {
                val timed = timer.timedPauseRemainingSeconds(now)
                if (timed > 0L) {
                    "Blink · Paused" to "Resumes in ${BlinkTimer.formatRemaining(timed)}"
                } else {
                    "Blink · Paused" to "Tap Resume when ready"
                }
            }
            BlinkPhase.AWAY -> "Blink · Away" to "Paused while screen is off"
            BlinkPhase.STOPPED -> "Blink" to "Stopped"
        }

        val openIntent = PendingIntent.getActivity(
            this,
            10,
            Intent(this, MainActivity::class.java),
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )

        val builder = NotificationCompat.Builder(this, CHANNEL_STATUS)
            .setSmallIcon(R.drawable.ic_stat_blink)
            .setContentTitle(title)
            .setContentText(text)
            .setContentIntent(openIntent)
            .setOngoing(true)
            .setOnlyAlertOnce(true)
            .setSilent(true)
            .setPriority(NotificationCompat.PRIORITY_LOW)
            .setCategory(NotificationCompat.CATEGORY_SERVICE)

        if (timer.phase == BlinkPhase.PAUSED) {
            builder.addAction(0, "Resume", servicePendingIntent(ACTION_RESUME, 11))
        } else if (timer.phase == BlinkPhase.WORK) {
            builder.addAction(0, "Pause", servicePendingIntent(ACTION_PAUSE, 12))
            builder.addAction(0, "Break now", servicePendingIntent(ACTION_BREAK_NOW, 13))
        }
        builder.addAction(0, "Stop", servicePendingIntent(ACTION_STOP, 14))
        return builder.build()
    }

    private fun postWarningNotification() {
        val notif = NotificationCompat.Builder(this, CHANNEL_ALERTS)
            .setSmallIcon(R.drawable.ic_stat_blink)
            .setContentTitle("Eye break in 10 s")
            .setContentText("Look far away soon.")
            .setAutoCancel(true)
            .setTimeoutAfter(10_000L)
            .setPriority(NotificationCompat.PRIORITY_DEFAULT)
            .build()
        runCatching { nm.notify(NOTIF_WARNING_ID, notif) }
    }

    private fun postStretchNotification() {
        val notif = NotificationCompat.Builder(this, CHANNEL_ALERTS)
            .setSmallIcon(R.drawable.ic_stat_blink)
            .setContentTitle("Time to stretch")
            .setContentText("You've been active for 60 minutes. Stand up and relax your shoulders.")
            .setAutoCancel(true)
            .setPriority(NotificationCompat.PRIORITY_DEFAULT)
            .build()
        runCatching { nm.notify(NOTIF_STRETCH_ID, notif) }
    }

    private fun postBreakNotification() {
        val breakIntent = PendingIntent.getActivity(
            this,
            20,
            Intent(this, BreakActivity::class.java).apply {
                flags = Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP
            },
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )

        val builder = NotificationCompat.Builder(this, CHANNEL_BREAK)
            .setSmallIcon(R.drawable.ic_stat_blink)
            .setContentTitle("Time for a 20-20-20 eye break")
            .setContentText("Look 20 feet (6 m) away for ${config.breakSeconds} seconds.")
            .setContentIntent(breakIntent)
            .setFullScreenIntent(breakIntent, true)
            .setPriority(NotificationCompat.PRIORITY_HIGH)
            .setCategory(NotificationCompat.CATEGORY_ALARM)
            .setOngoing(true)
            .setAutoCancel(false)
            .addAction(0, "Snooze", servicePendingIntent(ACTION_SNOOZE, 21))

        if (!config.strictMode) {
            builder.addAction(0, "Skip", servicePendingIntent(ACTION_SKIP, 22))
        }
        runCatching { nm.notify(NOTIF_BREAK_ID, builder.build()) }
    }

    private fun dismissBreakNotification() {
        nm.cancel(NOTIF_BREAK_ID)
    }

    private fun dismissWarningNotification() {
        nm.cancel(NOTIF_WARNING_ID)
    }

    private fun servicePendingIntent(action: String, requestCode: Int): PendingIntent {
        val intent = Intent(this, BlinkService::class.java).apply { this.action = action }
        return PendingIntent.getService(
            this,
            requestCode,
            intent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )
    }

    private fun createChannels() {
        nm.createNotificationChannel(
            NotificationChannel(CHANNEL_STATUS, "Timer Status", NotificationManager.IMPORTANCE_LOW).apply {
                description = "Ongoing countdown notification while Blink is active"
                setShowBadge(false)
            },
        )
        nm.createNotificationChannel(
            NotificationChannel(CHANNEL_BREAK, "Eye Break Reminders", NotificationManager.IMPORTANCE_HIGH).apply {
                description = "Alerts when it is time for a 20-20-20 break"
                setSound(null, null)
            },
        )
        nm.createNotificationChannel(
            NotificationChannel(CHANNEL_ALERTS, "Warnings & Stretch", NotificationManager.IMPORTANCE_DEFAULT).apply {
                description = "10-second pre-break warnings and 60-minute stretch reminders"
            },
        )
    }

    override fun onDestroy() {
        handler.removeCallbacks(tickRunnable)
        overlay.dismiss()
        if (receiverRegistered) {
            runCatching { unregisterReceiver(screenReceiver) }
            receiverRegistered = false
        }
        statsStore.save(stats)
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null

    companion object {
        const val ACTION_START = "io.github.francescaclementine.blink.START"
        const val ACTION_STOP = "io.github.francescaclementine.blink.STOP"
        const val ACTION_PAUSE = "io.github.francescaclementine.blink.PAUSE"
        const val ACTION_PAUSE_30M = "io.github.francescaclementine.blink.PAUSE_30M"
        const val ACTION_PAUSE_1H = "io.github.francescaclementine.blink.PAUSE_1H"
        const val ACTION_RESUME = "io.github.francescaclementine.blink.RESUME"
        const val ACTION_BREAK_NOW = "io.github.francescaclementine.blink.BREAK_NOW"
        const val ACTION_SKIP = "io.github.francescaclementine.blink.SKIP"
        const val ACTION_SNOOZE = "io.github.francescaclementine.blink.SNOOZE"
        const val ACTION_RELOAD_CONFIG = "io.github.francescaclementine.blink.RELOAD_CONFIG"

        private const val CHANNEL_STATUS = "blink_status"
        private const val CHANNEL_BREAK = "blink_break"
        private const val CHANNEL_ALERTS = "blink_alerts"

        private const val NOTIF_STATUS_ID = 1001
        private const val NOTIF_BREAK_ID = 1002
        private const val NOTIF_WARNING_ID = 1003
        private const val NOTIF_STRETCH_ID = 1004

        fun sendAction(context: Context, action: String) {
            val intent = Intent(context, BlinkService::class.java).apply { this.action = action }
            if (action == ACTION_START || action == ACTION_BREAK_NOW) {
                ContextCompat.startForegroundService(context, intent)
            } else {
                context.startService(intent)
            }
        }
    }
}
