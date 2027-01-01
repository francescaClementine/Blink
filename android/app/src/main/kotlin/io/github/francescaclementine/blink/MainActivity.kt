package io.github.francescaclementine.blink

import androidx.compose.foundation.layout.navigationBarsPadding
import java.time.LocalDate
import kotlin.time.Duration.Companion.milliseconds
import android.Manifest
import android.app.Activity
import android.content.Intent
import android.content.pm.PackageManager
import android.media.RingtoneManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.Settings
import androidx.annotation.StringRes
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.MaterialTheme
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.selection.selectable
import androidx.compose.ui.semantics.Role
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.animation.core.tween
import io.github.francescaclementine.blink.ui.theme.BlinkRadius
import io.github.francescaclementine.blink.ui.theme.BlinkRingTrack
import io.github.francescaclementine.blink.ui.theme.rememberReducedMotion
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import kotlinx.coroutines.delay
import kotlin.math.ceil
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import androidx.core.content.IntentCompat
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import io.github.francescaclementine.blink.core.AndroidBreakSoundController
import io.github.francescaclementine.blink.core.BlinkConfig
import io.github.francescaclementine.blink.core.BlinkConfigStore
import io.github.francescaclementine.blink.core.BlinkPhase
import io.github.francescaclementine.blink.core.BlinkRuntime
import io.github.francescaclementine.blink.core.BlinkSnapshot
import io.github.francescaclementine.blink.core.BlinkStatsModel
import io.github.francescaclementine.blink.core.BlinkTimer
import io.github.francescaclementine.blink.core.BreakMode
import io.github.francescaclementine.blink.core.FocusSession
import io.github.francescaclementine.blink.core.FocusSessionState
import io.github.francescaclementine.blink.core.Hydration
import io.github.francescaclementine.blink.core.HydrationStore
import io.github.francescaclementine.blink.core.DailyStats
import io.github.francescaclementine.blink.core.StatsSummary
import io.github.francescaclementine.blink.service.BlinkService
import io.github.francescaclementine.blink.ui.theme.BlinkAccent
import io.github.francescaclementine.blink.ui.theme.BlinkAccentBorder
import io.github.francescaclementine.blink.ui.theme.BlinkAccentSoft
import io.github.francescaclementine.blink.ui.theme.BlinkBg
import io.github.francescaclementine.blink.ui.theme.BlinkBorder
import io.github.francescaclementine.blink.ui.theme.BlinkBorderStrong
import io.github.francescaclementine.blink.ui.theme.BlinkSurface
import io.github.francescaclementine.blink.ui.theme.BlinkText
import io.github.francescaclementine.blink.ui.theme.BlinkTextMuted
import io.github.francescaclementine.blink.ui.theme.BlinkTextSubtle
import io.github.francescaclementine.blink.ui.theme.BlinkTheme
import java.time.format.DateTimeFormatter

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(android.graphics.Color.parseColor("#0C0D18")),
            navigationBarStyle = SystemBarStyle.dark(android.graphics.Color.parseColor("#0C0D18")),
        )
        BlinkRuntime.ensureLoaded(this)
        setContent {
            BlinkTheme {
                BlinkAppRoot()
            }
        }
    }
}

private enum class BlinkTab(@param:StringRes val labelRes: Int) {
    TIMER(R.string.tab_timer),
    STATS(R.string.tab_stats),
    WATER(R.string.tab_water),
    SETTINGS(R.string.tab_settings),
}

@Composable
private fun BlinkAppRoot() {
    val context = LocalContext.current
    val snapshot by BlinkRuntime.state.collectAsState()
    var activeTab by remember { mutableStateOf(BlinkTab.TIMER) }
    val waterStore = remember { HydrationStore(context) }
    var water by remember { mutableStateOf(waterStore.load(LocalDate.now())) }
    fun saveWater(updated: Hydration) {
        water = updated
        waterStore.save(updated)
    }
    LaunchedEffect(Unit) {
        while (true) {
            delay(30_000.milliseconds)
            water = water.on(LocalDate.now())
        }
    }
    var hasOverlayPermission by remember { mutableStateOf(Settings.canDrawOverlays(context)) }
    var hasNotificationPermission by remember {
        mutableStateOf(
            Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU ||
                    ContextCompat.checkSelfPermission(context, Manifest.permission.POST_NOTIFICATIONS) ==
                    PackageManager.PERMISSION_GRANTED,
        )
    }

    val notifLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.RequestPermission(),
    ) { granted ->
        hasNotificationPermission = granted
    }

    val lifecycleOwner = LocalLifecycleOwner.current
    DisposableEffect(lifecycleOwner) {
        val observer = LifecycleEventObserver { _, event ->
            if (event == Lifecycle.Event.ON_RESUME) {
                hasOverlayPermission = Settings.canDrawOverlays(context)
                hasNotificationPermission = Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU ||
                        ContextCompat.checkSelfPermission(context, Manifest.permission.POST_NOTIFICATIONS) ==
                        PackageManager.PERMISSION_GRANTED
                BlinkRuntime.refreshStats(context)
                water = waterStore.load(LocalDate.now())
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }

    val requestNotificationsIfNeeded = {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU && !hasNotificationPermission) {
            notifLauncher.launch(Manifest.permission.POST_NOTIFICATIONS)
        }
    }

    Scaffold(
        containerColor = BlinkBg,
        bottomBar = {
            BlinkBottomBar(
                activeTab = activeTab,
                onSelect = { activeTab = it },
            )
        },
    ) { innerPadding ->
        val reducedMotion = rememberReducedMotion()
        AnimatedContent(
            targetState = activeTab,
            modifier = Modifier
                .fillMaxSize()
                .background(BlinkBg)
                .padding(innerPadding),
            transitionSpec = {
                if (reducedMotion) {
                    fadeIn(tween(0)) togetherWith fadeOut(tween(0))
                } else {
                    val forward = targetState.ordinal > initialState.ordinal
                    val direction = if (forward) 1 else -1
                    (fadeIn(tween(220)) + slideInHorizontally(tween(220)) { width -> direction * width / 12 }) togetherWith
                        (fadeOut(tween(160)) + slideOutHorizontally(tween(160)) { width -> -direction * width / 12 })
                }
            },
            label = "tabTransition",
        ) { tab ->
            when (tab) {
                BlinkTab.TIMER -> TimerScreen(
                    snapshot = snapshot,
                    hasOverlayPermission = hasOverlayPermission,
                    onOpenOverlaySettings = {
                        val intent = Intent(
                            Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                            Uri.parse("package:${context.packageName}"),
                        )
                        context.startActivity(intent)
                    },
                    onStart = {
                        requestNotificationsIfNeeded()
                        BlinkService.sendAction(context, BlinkService.ACTION_START)
                    },
                    onStop = { BlinkService.sendAction(context, BlinkService.ACTION_STOP) },
                    onPause = { BlinkService.sendAction(context, BlinkService.ACTION_PAUSE) },
                    onPause30m = { BlinkService.sendAction(context, BlinkService.ACTION_PAUSE_30M) },
                    onPause1h = { BlinkService.sendAction(context, BlinkService.ACTION_PAUSE_1H) },
                    onResume = { BlinkService.sendAction(context, BlinkService.ACTION_RESUME) },
                    onBreakNow = {
                        requestNotificationsIfNeeded()
                        BlinkService.sendAction(context, BlinkService.ACTION_BREAK_NOW)
                    },
                    onSkip = { BlinkService.sendAction(context, BlinkService.ACTION_SKIP) },
                    onSnooze = { BlinkService.sendAction(context, BlinkService.ACTION_SNOOZE) },
                    onStartFocus = { workSeconds, breakSeconds ->
                        BlinkService.sendFocusAction(context, workSeconds, breakSeconds)
                    },
                    onPauseFocus = { BlinkService.sendAction(context, BlinkService.ACTION_PAUSE_FOCUS) },
                    onResumeFocus = { BlinkService.sendAction(context, BlinkService.ACTION_RESUME_FOCUS) },
                    onStopFocus = { BlinkService.sendAction(context, BlinkService.ACTION_STOP_FOCUS) },
                )

                BlinkTab.STATS -> StatsScreen(snapshot = snapshot)

                BlinkTab.WATER -> HydrationScreen(
                    enabled = water.enabled,
                    totalMl = water.totalMl,
                    goalMl = water.goalMl,
                    onEnabledChange = { saveWater(water.on(LocalDate.now()).copy(enabled = it)) },
                    onGoalChange = { saveWater(water.on(LocalDate.now()).copy(goalMl = it)) },
                    onAddGlass = {
                        val today = water.on(LocalDate.now())
                        saveWater(today.copy(totalMl = (today.totalMl + it).coerceAtLeast(0)))
                    },
                )

                BlinkTab.SETTINGS -> SettingsScreen(
                    currentConfig = snapshot.config,
                    hasOverlayPermission = hasOverlayPermission,
                    hasNotificationPermission = hasNotificationPermission,
                    onRequestNotifications = { requestNotificationsIfNeeded() },
                    onOpenOverlaySettings = {
                        val intent = Intent(
                            Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                            Uri.parse("package:${context.packageName}"),
                        )
                        context.startActivity(intent)
                    },
                    onSave = { updated ->
                        val saved = BlinkConfigStore(context).save(updated)
                        BlinkRuntime.publishConfig(saved)
                        BlinkService.sendAction(context, BlinkService.ACTION_RELOAD_CONFIG)
                    },
                )
            }
        }
    }
}

@Composable
private fun BlinkBottomBar(
    activeTab: BlinkTab,
    onSelect: (BlinkTab) -> Unit,
) {
    Surface(
        color = BlinkSurface,
        border = BorderStroke(1.dp, BlinkBorder),
        modifier = Modifier
            .fillMaxWidth()
            .navigationBarsPadding()
            .padding(horizontal = 16.dp, vertical = 12.dp),
        shape = RoundedCornerShape(999.dp),
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(6.dp),
            horizontalArrangement = Arrangement.spacedBy(6.dp),
        ) {
            BlinkTab.entries.forEach { tab ->
                val selected = tab == activeTab
                Box(
                    modifier = Modifier
                        .weight(1f)
                        .clip(RoundedCornerShape(999.dp))
                        .background(if (selected) BlinkAccentSoft else Color.Transparent)
                        .selectable(
                            selected = selected,
                            role = Role.Tab,
                            onClick = { onSelect(tab) },
                        )
                        .heightIn(min = 48.dp)
                        .padding(vertical = 10.dp),
                    contentAlignment = Alignment.Center,
                ) {
                    Text(
                        text = stringResource(tab.labelRes),
                        color = if (selected) BlinkAccent else BlinkTextMuted,
                        fontSize = 14.sp,
                        fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Medium,
                    )
                }
            }
        }
    }
}

@Composable
private fun TimerScreen(
    snapshot: BlinkSnapshot,
    hasOverlayPermission: Boolean,
    onOpenOverlaySettings: () -> Unit,
    onStart: () -> Unit,
    onStop: () -> Unit,
    onPause: () -> Unit,
    onPause30m: () -> Unit,
    onPause1h: () -> Unit,
    onResume: () -> Unit,
    onBreakNow: () -> Unit,
    onSkip: () -> Unit,
    onSnooze: () -> Unit,
    onStartFocus: (Int, Int) -> Unit,
    onPauseFocus: () -> Unit,
    onResumeFocus: () -> Unit,
    onStopFocus: () -> Unit,
) {
    var liveNowMs by remember { mutableLongStateOf(SystemClock.elapsedRealtime()) }
    var customFocusMinutes by remember { mutableStateOf("25") }
    val focusRunning = snapshot.focusState == FocusSessionState.RUNNING
    val focusPaused = snapshot.focusState == FocusSessionState.PAUSED
    val focusActive = focusRunning || focusPaused
    val activeDeadlineMs = if (focusRunning) {
        snapshot.focusDeadlineElapsedMs
    } else {
        snapshot.deadlineElapsedMs
    }
    val activeDurationMs = if (focusRunning) snapshot.focusDurationMs else snapshot.phaseDurationMs
    LaunchedEffect(snapshot.phase, snapshot.deadlineElapsedMs, snapshot.focusState, snapshot.focusDeadlineElapsedMs) {
        while (
            ((focusRunning || snapshot.phase == BlinkPhase.WORK || snapshot.phase == BlinkPhase.BREAK)) &&
            activeDeadlineMs > 0L
        ) {
            liveNowMs = SystemClock.elapsedRealtime()
            val rem = (activeDeadlineMs - liveNowMs).coerceAtLeast(0L)
            if (rem <= 0L) break
            val waitMs = (rem % 1000L).let { if (it == 0L) 1000L else it }.coerceAtMost(1000L)
            delay(waitMs)
        }
    }

    val isLiveTicking = (focusRunning || snapshot.phase == BlinkPhase.WORK || snapshot.phase == BlinkPhase.BREAK) &&
            activeDeadlineMs > 0L
    val displayRemainingSeconds = if (focusPaused) {
        snapshot.focusRemainingSeconds
    } else if (isLiveTicking) {
        val rem = (activeDeadlineMs - liveNowMs).coerceAtLeast(0L)
        if (rem <= 0L) 0L else ceil(rem / 1000.0).toLong()
    } else {
        snapshot.remainingSeconds
    }
    val displayProgress = if (focusPaused && snapshot.focusDurationMs > 0L) {
        (snapshot.focusRemainingMs.toFloat() / snapshot.focusDurationMs.toFloat()).coerceIn(0f, 1f)
    } else if (isLiveTicking && activeDurationMs > 0L) {
        ((activeDeadlineMs - liveNowMs).coerceAtLeast(0L).toFloat() /
                activeDurationMs.toFloat()).coerceIn(0f, 1f)
    } else {
        snapshot.progress
    }

    val (statusLabel, statusColor) = when {
        focusRunning -> stringResource(R.string.focus_session) to BlinkAccent
        focusPaused -> stringResource(R.string.focus_paused) to BlinkTextMuted
        snapshot.focusRestActive -> stringResource(R.string.focus_restorative_break) to BlinkAccent
        else -> when (snapshot.phase) {
        BlinkPhase.STOPPED -> stringResource(R.string.status_ready) to BlinkTextMuted
        BlinkPhase.WORK -> stringResource(R.string.status_focusing) to BlinkAccent
        BlinkPhase.BREAK -> stringResource(R.string.status_eye_break) to BlinkAccent
        BlinkPhase.PAUSED -> if (snapshot.timedPauseRemainingSeconds > 0L) {
            stringResource(R.string.status_paused_remaining, BlinkTimer.formatRemaining(snapshot.timedPauseRemainingSeconds)) to BlinkTextMuted
        } else {
            stringResource(R.string.status_paused) to BlinkTextMuted
        }
        BlinkPhase.AWAY -> stringResource(R.string.status_screen_off) to BlinkTextMuted
        }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 24.dp, vertical = 20.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            Column {
                Text(stringResource(R.string.app_name), style = MaterialTheme.typography.headlineMedium, color = BlinkText)
                Text(
                    text = if (snapshot.config.breakMode == BreakMode.OVERLAY) {
                        stringResource(R.string.mode_overlay)
                    } else {
                        stringResource(R.string.mode_notification)
                    },
                    fontSize = 12.sp,
                    color = BlinkTextSubtle,
                )
            }
            Surface(
                shape = RoundedCornerShape(999.dp),
                color = BlinkSurface,
                border = BorderStroke(1.dp, BlinkBorder),
            ) {
                Row(
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    Box(
                        modifier = Modifier
                            .size(8.dp)
                            .clip(CircleShape)
                            .background(statusColor),
                    )
                    Text(statusLabel, fontSize = 12.sp, color = BlinkText)
                }
            }
        }

        if (snapshot.config.breakMode == BreakMode.OVERLAY && !hasOverlayPermission) {
            Spacer(Modifier.height(18.dp))
            Surface(
                color = BlinkSurface,
                border = BorderStroke(1.dp, BlinkAccentBorder),
                shape = RoundedCornerShape(BlinkRadius.card),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Column(
                    modifier = Modifier.padding(14.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    Text(
                        text = stringResource(R.string.overlay_permission_prompt),
                        fontSize = 13.sp,
                        color = BlinkText,
                    )
                    OutlinedButton(
                        onClick = onOpenOverlaySettings,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text(stringResource(R.string.enable_full_screen_breaks), color = BlinkAccent, fontSize = 13.sp)
                    }
                }
            }
        }

        Spacer(Modifier.height(28.dp))

        Box(
            modifier = Modifier.size(250.dp),
            contentAlignment = Alignment.Center,
        ) {
            Canvas(modifier = Modifier.fillMaxSize()) {
                val stroke = 11.dp.toPx()
                val r = (size.minDimension - stroke * 2f) / 2f
                val center = Offset(size.width / 2f, size.height / 2f)
                drawCircle(
                    color = BlinkAccent.copy(alpha = 0.08f),
                    radius = r - stroke * 0.7f,
                    center = center,
                )
                drawArc(
                    color = BlinkRingTrack,
                    startAngle = 0f,
                    sweepAngle = 360f,
                    useCenter = false,
                    topLeft = Offset(center.x - r, center.y - r),
                    size = Size(r * 2f, r * 2f),
                    style = Stroke(width = stroke, cap = StrokeCap.Round),
                )
                if (displayProgress > 0.001f) {
                    drawArc(
                        color = if (snapshot.phase == BlinkPhase.PAUSED || snapshot.phase == BlinkPhase.STOPPED) {
                            BlinkBorderStrong
                        } else {
                            BlinkAccent
                        },
                        startAngle = -90f,
                        sweepAngle = displayProgress.coerceIn(0f, 1f) * 360f,
                        useCenter = false,
                        topLeft = Offset(center.x - r, center.y - r),
                        size = Size(r * 2f, r * 2f),
                        style = Stroke(width = stroke, cap = StrokeCap.Round),
                    )
                }
            }
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                Text(
                    text = BlinkTimer.formatRemaining(displayRemainingSeconds),
                    style = MaterialTheme.typography.displayMedium,
                    color = BlinkText,
                )
                Text(
                    text = if (focusActive) {
                        stringResource(R.string.focus_remaining_label)
                    } else if (snapshot.phase == BlinkPhase.BREAK) {
                        stringResource(R.string.look_far_and_blink)
                    } else {
                        stringResource(R.string.until_next_break)
                    },
                    fontSize = 13.sp,
                    color = BlinkTextMuted,
                )
            }
        }

        Spacer(Modifier.height(24.dp))

        Text(
            text = if (focusActive) {
                stringResource(R.string.focus_mode_description)
            } else {
                formatRuleText(snapshot.config.workSeconds, snapshot.config.breakSeconds)
            },
            color = BlinkTextMuted,
            fontSize = 14.sp,
            lineHeight = 20.sp,
            textAlign = TextAlign.Center,
            modifier = Modifier.padding(horizontal = 8.dp),
        )

        Spacer(Modifier.height(28.dp))

        if (focusActive) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                if (focusRunning) {
                    OutlinedButton(
                        onClick = onPauseFocus,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier.weight(1f).height(48.dp),
                    ) {
                        Text(stringResource(R.string.pause), color = BlinkTextMuted)
                    }
                } else {
                    Button(
                        onClick = onResumeFocus,
                        shape = RoundedCornerShape(999.dp),
                        colors = ButtonDefaults.buttonColors(containerColor = BlinkAccent, contentColor = BlinkBg),
                        modifier = Modifier.weight(1f).height(48.dp),
                    ) {
                        Text(stringResource(R.string.resume), fontWeight = FontWeight.SemiBold)
                    }
                }
                OutlinedButton(
                    onClick = onStopFocus,
                    shape = RoundedCornerShape(999.dp),
                    border = BorderStroke(1.dp, BlinkBorderStrong),
                    modifier = Modifier.weight(1f).height(48.dp),
                ) {
                    Text(stringResource(R.string.stop_focus), color = BlinkTextMuted)
                }
            }
        } else when (snapshot.phase) {
            BlinkPhase.STOPPED -> {
                Button(
                    onClick = onStart,
                    shape = RoundedCornerShape(999.dp),
                    colors = ButtonDefaults.buttonColors(
                        containerColor = BlinkAccent,
                        contentColor = BlinkBg,
                    ),
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(50.dp),
                ) {
                    Text(stringResource(R.string.start_blink), fontSize = 15.sp, fontWeight = FontWeight.SemiBold)
                }
            }

            BlinkPhase.WORK, BlinkPhase.AWAY -> {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    Button(
                        onClick = onBreakNow,
                        shape = RoundedCornerShape(999.dp),
                        colors = ButtonDefaults.buttonColors(
                            containerColor = BlinkAccentSoft,
                            contentColor = BlinkText,
                        ),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(stringResource(R.string.break_now), fontWeight = FontWeight.Medium)
                    }
                    OutlinedButton(
                        onClick = onPause,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(stringResource(R.string.pause), color = BlinkTextMuted)
                    }
                }
                Spacer(Modifier.height(10.dp))
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    OutlinedButton(
                        onClick = onPause30m,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorder),
                        modifier = Modifier
                            .weight(1f)
                            .heightIn(min = 48.dp),
                    ) {
                        Text(stringResource(R.string.pause_30m), color = BlinkTextMuted, fontSize = 13.sp)
                    }
                    OutlinedButton(
                        onClick = onPause1h,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorder),
                        modifier = Modifier
                            .weight(1f)
                            .heightIn(min = 48.dp),
                    ) {
                        Text(stringResource(R.string.pause_1h), color = BlinkTextMuted, fontSize = 13.sp)
                    }
                }
                Spacer(Modifier.height(8.dp))
                TextButton(onClick = onStop) {
                    Text(stringResource(R.string.stop_timer), color = BlinkTextSubtle, fontSize = 13.sp)
                }
            }

            BlinkPhase.PAUSED -> {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    Button(
                        onClick = onResume,
                        shape = RoundedCornerShape(999.dp),
                        colors = ButtonDefaults.buttonColors(
                            containerColor = BlinkAccent,
                            contentColor = BlinkBg,
                        ),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(stringResource(R.string.resume), fontWeight = FontWeight.SemiBold)
                    }
                    OutlinedButton(
                        onClick = onStop,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(stringResource(R.string.stop), color = BlinkTextMuted)
                    }
                }
            }

            BlinkPhase.BREAK -> {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    OutlinedButton(
                        onClick = onSnooze,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(stringResource(R.string.snooze), color = BlinkTextMuted)
                    }
                    if (!snapshot.config.strictMode) {
                        OutlinedButton(
                            onClick = onSkip,
                            shape = RoundedCornerShape(999.dp),
                            border = BorderStroke(1.dp, BlinkBorderStrong),
                            modifier = Modifier
                                .weight(1f)
                                .height(48.dp),
                        ) {
                            Text(stringResource(R.string.skip), color = BlinkTextMuted)
                        }
                    }
                }
            }
        }

        if (!focusActive && !snapshot.focusRestActive &&
            (snapshot.phase == BlinkPhase.STOPPED || snapshot.phase == BlinkPhase.WORK)
        ) {
            Spacer(Modifier.height(8.dp))
            BlinkCard {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Text(
                        stringResource(R.string.focus_session_optional),
                        color = BlinkText,
                        fontWeight = FontWeight.SemiBold,
                    )
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedButton(
                            onClick = {
                                onStartFocus(
                                    FocusSession.POMODORO_WORK_SECONDS,
                                    FocusSession.POMODORO_BREAK_SECONDS,
                                )
                            },
                            modifier = Modifier.weight(1f),
                        ) {
                            Text(stringResource(R.string.focus_pomodoro), color = BlinkTextMuted, fontSize = 12.sp)
                        }
                        OutlinedButton(
                            onClick = {
                                onStartFocus(
                                    FocusSession.DEEP_WORK_SECONDS,
                                    FocusSession.DEEP_WORK_BREAK_SECONDS,
                                )
                            },
                            modifier = Modifier.weight(1f),
                        ) {
                            Text(stringResource(R.string.focus_deep_work), color = BlinkTextMuted, fontSize = 12.sp)
                        }
                    }
                    Row(
                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        OutlinedTextField(
                            value = customFocusMinutes,
                            onValueChange = { value ->
                                if (value.length <= 3 && value.all(Char::isDigit)) {
                                    customFocusMinutes = value
                                }
                            },
                            label = { Text(stringResource(R.string.custom_focus_minutes)) },
                            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
                            singleLine = true,
                            modifier = Modifier.weight(1f),
                        )
                        OutlinedButton(
                            onClick = {
                                customFocusMinutes.toIntOrNull()
                                    ?.takeIf { it in 1..480 }
                                    ?.let { onStartFocus(it * 60, FocusSession.POMODORO_BREAK_SECONDS) }
                            },
                            enabled = customFocusMinutes.toIntOrNull() in 1..480,
                        ) {
                            Text(stringResource(R.string.start_focus), color = BlinkAccent)
                        }
                    }
                    Text(
                        stringResource(R.string.focus_custom_break_note),
                        color = BlinkTextSubtle,
                        fontSize = 12.sp,
                    )
                }
            }
        }

        Spacer(Modifier.height(20.dp))

        BlinkCard {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                MiniStat(stringResource(R.string.completed), snapshot.todayStats.completedBreaks.toString(), accent = true)
                MiniStat(stringResource(R.string.skipped), snapshot.todayStats.skippedBreaks.toString())
                MiniStat(stringResource(R.string.snoozed), snapshot.todayStats.snoozedBreaks.toString())
                MiniStat(stringResource(R.string.active), BlinkStatsModel.formatActiveTime(snapshot.todayStats.activeSeconds))
            }
        }
    }
}

@Composable
private fun MiniStat(label: String, value: String, accent: Boolean = false) {
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Text(
            text = value,
            fontSize = 18.sp,
            fontWeight = FontWeight.SemiBold,
            color = if (accent) BlinkAccent else BlinkText,
        )
        Text(label, fontSize = 11.sp, color = BlinkTextSubtle)
    }
}

private enum class StatsRange { TODAY, WEEK, MONTH }

@Composable
private fun StatsScreen(snapshot: BlinkSnapshot) {
    var range by remember { mutableStateOf(StatsRange.TODAY) }
    val dateFmt = remember { DateTimeFormatter.ofPattern("EEE dd") }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp, vertical = 20.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Text(stringResource(R.string.tab_stats), style = MaterialTheme.typography.headlineSmall, color = BlinkText)
        Text(stringResource(R.string.stats_storage_note), fontSize = 12.sp, color = BlinkTextSubtle)

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterPill(stringResource(R.string.today), selected = range == StatsRange.TODAY, onClick = { range = StatsRange.TODAY })
            FilterPill(stringResource(R.string.seven_days), selected = range == StatsRange.WEEK, onClick = { range = StatsRange.WEEK })
            FilterPill(stringResource(R.string.thirty_days), selected = range == StatsRange.MONTH, onClick = { range = StatsRange.MONTH })
        }

        if (range == StatsRange.MONTH) {
            MonthStats(snapshot.monthStats)
        } else if (range == StatsRange.TODAY) {
            BlinkCard {
                Column(verticalArrangement = Arrangement.spacedBy(14.dp)) {
                    Column {
                        Text(
                            text = snapshot.todayStats.completedBreaks.toString(),
                            style = MaterialTheme.typography.titleLarge,
                            color = BlinkText,
                        )
                        Text(stringResource(R.string.completed_breaks_today), fontSize = 13.sp, color = BlinkTextMuted)
                    }
                    HorizontalDivider(color = BlinkBorder)
                    StatRow(stringResource(R.string.active_screen_time), BlinkStatsModel.formatActiveTime(snapshot.todayStats.activeSeconds), accent = true)
                    StatRow(stringResource(R.string.skipped_breaks), snapshot.todayStats.skippedBreaks.toString())
                    StatRow(stringResource(R.string.snoozed_breaks), snapshot.todayStats.snoozedBreaks.toString())
                }
            }
        } else {
            val rows = snapshot.weekStats
            val totalDone = rows.sumOf { it.completedBreaks }
            val totalSkip = rows.sumOf { it.skippedBreaks }
            val totalSnooze = rows.sumOf { it.snoozedBreaks }
            val totalActive = rows.sumOf { it.activeSeconds }

            BlinkCard {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Row(modifier = Modifier.fillMaxWidth()) {
                        TableHeader(stringResource(R.string.table_day), Modifier.weight(1.4f))
                        TableHeader(stringResource(R.string.table_done), Modifier.weight(0.7f), TextAlign.End)
                        TableHeader(stringResource(R.string.table_skip), Modifier.weight(0.7f), TextAlign.End)
                        TableHeader(stringResource(R.string.table_snooze), Modifier.weight(0.7f), TextAlign.End)
                        TableHeader(stringResource(R.string.table_active), Modifier.weight(1f), TextAlign.End)
                    }
                    HorizontalDivider(color = BlinkBorder)
                    rows.forEachIndexed { idx, row ->
                        val isToday = idx == rows.lastIndex
                        val color = if (isToday) BlinkText else BlinkTextMuted
                        Row(modifier = Modifier.fillMaxWidth()) {
                            Text(
                                text = if (isToday) stringResource(R.string.today) else row.date.format(dateFmt),
                                color = color,
                                fontSize = 13.sp,
                                fontWeight = if (isToday) FontWeight.Medium else FontWeight.Normal,
                                modifier = Modifier.weight(1.4f),
                            )
                            Text(row.completedBreaks.toString(), color = color, fontSize = 13.sp, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                            Text(row.skippedBreaks.toString(), color = color, fontSize = 13.sp, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                            Text(row.snoozedBreaks.toString(), color = color, fontSize = 13.sp, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                            Text(BlinkStatsModel.formatActiveTime(row.activeSeconds), color = color, fontSize = 13.sp, textAlign = TextAlign.End, modifier = Modifier.weight(1f))
                        }
                    }
                    HorizontalDivider(color = BlinkBorder)
                    Row(modifier = Modifier.fillMaxWidth()) {
                        Text(stringResource(R.string.total), color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1.4f))
                        Text(totalDone.toString(), color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                        Text(totalSkip.toString(), color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                        Text(totalSnooze.toString(), color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.End, modifier = Modifier.weight(0.7f))
                        Text(BlinkStatsModel.formatActiveTime(totalActive), color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.End, modifier = Modifier.weight(1f))
                    }
                }
            }
        }
    }
}

@Composable
private fun MonthStats(days: List<DailyStats>) {
    val summary = remember(days) { StatsSummary.of(days) }

    BlinkCard {
        Column(verticalArrangement = Arrangement.spacedBy(14.dp)) {
            Column {
                Text(
                    text = summary.completedBreaks.toString(),
                    style = MaterialTheme.typography.titleLarge,
                    color = BlinkText,
                )
                Text(stringResource(R.string.completed_breaks_month), fontSize = 13.sp, color = BlinkTextMuted)
                Text(
                    text = if (summary.completedBreaks > 0) {
                        stringResource(R.string.month_note)
                    } else {
                        stringResource(R.string.month_note_empty)
                    },
                    fontSize = 12.sp,
                    color = BlinkTextSubtle,
                )
            }
            MonthChart(days)
            HorizontalDivider(color = BlinkBorder)
            StatRow(stringResource(R.string.average_daily_screen_time), BlinkStatsModel.formatActiveTime(summary.averageActiveSeconds))
            StatRow(stringResource(R.string.days_with_completed_break), summary.daysWithBreak.toString(), accent = true)
        }
    }
}

/** Completed breaks per day, oldest on the left. Days without breaks keep a quiet mark. */
@Composable
private fun MonthChart(days: List<DailyStats>) {
    val description = stringResource(R.string.month_chart_description)
    val max = days.maxOfOrNull { it.completedBreaks }?.coerceAtLeast(1) ?: 1
    Canvas(
        modifier = Modifier
            .fillMaxWidth()
            .height(72.dp)
            .semantics { contentDescription = description },
    ) {
        if (days.isEmpty()) return@Canvas
        val step = size.width / days.size
        val barWidth = step * 0.62f
        days.forEachIndexed { idx, day ->
            val hasBreaks = day.completedBreaks > 0
            val barHeight = if (hasBreaks) {
                (size.height * day.completedBreaks / max).coerceAtLeast(4.dp.toPx())
            } else {
                2.dp.toPx()
            }
            drawRect(
                color = if (hasBreaks) BlinkAccent else BlinkBorderStrong,
                topLeft = Offset(step * idx + (step - barWidth) / 2f, size.height - barHeight),
                size = Size(barWidth, barHeight),
            )
        }
    }
}

@Composable
private fun TableHeader(text: String, modifier: Modifier, align: TextAlign = TextAlign.Start) {
    Text(
        text = text,
        color = BlinkTextSubtle,
        fontSize = 11.sp,
        fontWeight = FontWeight.SemiBold,
        textAlign = align,
        modifier = modifier,
    )
}

@Composable
private fun StatRow(label: String, value: String, accent: Boolean = false) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(label, fontSize = 14.sp, color = BlinkTextMuted)
        Text(
            text = value,
            fontSize = 15.sp,
            fontWeight = FontWeight.SemiBold,
            color = if (accent) BlinkAccent else BlinkText,
        )
    }
}

@Composable
private fun SettingsScreen(
    currentConfig: BlinkConfig,
    hasOverlayPermission: Boolean,
    hasNotificationPermission: Boolean,
    onRequestNotifications: () -> Unit,
    onOpenOverlaySettings: () -> Unit,
    onSave: (BlinkConfig) -> Unit,
) {
    var workSeconds by remember(currentConfig) { mutableIntStateOf(currentConfig.workSeconds) }
    var breakSeconds by remember(currentConfig) { mutableIntStateOf(currentConfig.breakSeconds) }
    var snoozeSeconds by remember(currentConfig) { mutableIntStateOf(currentConfig.snoozeSeconds) }
    var awayResetSeconds by remember(currentConfig) { mutableIntStateOf(currentConfig.awayResetSeconds) }
    var breakMode by remember(currentConfig) { mutableStateOf(currentConfig.breakMode) }
    var soundEnabled by remember(currentConfig) { mutableStateOf(currentConfig.soundEnabled) }
    var soundUri by remember(currentConfig) { mutableStateOf(currentConfig.soundUri) }
    var strictMode by remember(currentConfig) { mutableStateOf(currentConfig.strictMode) }
    var stretchEnabled by remember(currentConfig) { mutableStateOf(currentConfig.stretchReminderEnabled) }
    var personalBreakNote by remember(currentConfig) { mutableStateOf(currentConfig.personalBreakNote) }
    var rotatingPrompts by remember(currentConfig) { mutableStateOf(currentConfig.rotatingPrompts) }
    var startOnBoot by remember(currentConfig) { mutableStateOf(currentConfig.startOnBoot) }
    var savedBanner by remember { mutableStateOf(false) }

    val context = LocalContext.current
    val soundController = remember(context) {
        AndroidBreakSoundController(context, Handler(Looper.getMainLooper()))
    }
    DisposableEffect(soundController) {
        onDispose { soundController.stop() }
    }
    val ringtonePickerLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.StartActivityForResult(),
    ) { result ->
        if (result.resultCode == Activity.RESULT_OK) {
            val pickedUri = result.data?.let {
                IntentCompat.getParcelableExtra(
                    it,
                    RingtoneManager.EXTRA_RINGTONE_PICKED_URI,
                    Uri::class.java,
                )
            }
            soundUri = pickedUri?.toString().orEmpty()
        }
    }

    LaunchedEffect(savedBanner) {
        if (savedBanner) {
            kotlinx.coroutines.delay(1800L)
            savedBanner = false
        }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp, vertical = 20.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        Text(stringResource(R.string.tab_settings), style = MaterialTheme.typography.headlineSmall, color = BlinkText)

        BlinkCard {
            Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Text(stringResource(R.string.break_style), fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    FilterPill(
                        label = stringResource(R.string.notification),
                        selected = breakMode == BreakMode.NOTIFICATION,
                        onClick = { breakMode = BreakMode.NOTIFICATION },
                    )
                    FilterPill(
                        label = stringResource(R.string.full_screen_overlay),
                        selected = breakMode == BreakMode.OVERLAY,
                        onClick = { breakMode = BreakMode.OVERLAY },
                    )
                }
                if (breakMode == BreakMode.OVERLAY && !hasOverlayPermission) {
                    Text(
                        stringResource(R.string.overlay_permission_explanation),
                        fontSize = 12.sp,
                        color = BlinkTextMuted,
                    )
                    OutlinedButton(
                        onClick = onOpenOverlaySettings,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text(stringResource(R.string.grant_overlay_permission), color = BlinkAccent, fontSize = 13.sp)
                    }
                }
                if (!hasNotificationPermission && Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    OutlinedButton(
                        onClick = onRequestNotifications,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text(stringResource(R.string.allow_notifications), color = BlinkAccent, fontSize = 13.sp)
                    }
                }
            }
        }

        BlinkCard {
            Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Text(stringResource(R.string.timers), fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        TextButton(onClick = {
                            workSeconds = 15
                            breakSeconds = 5
                            snoozeSeconds = 20
                        }) {
                            Text(stringResource(R.string.test_15_5), color = BlinkAccent, fontSize = 12.sp)
                        }
                        TextButton(onClick = {
                            workSeconds = BlinkConfig.DEFAULT_WORK_SECONDS
                            breakSeconds = BlinkConfig.DEFAULT_BREAK_SECONDS
                            snoozeSeconds = BlinkConfig.DEFAULT_SNOOZE_SECONDS
                            awayResetSeconds = BlinkConfig.DEFAULT_AWAY_RESET_SECONDS
                        }) {
                            Text(stringResource(R.string.rule_20_20_20), color = BlinkTextMuted, fontSize = 12.sp)
                        }
                    }
                }
                StepperRow(
                    label = stringResource(R.string.work_interval),
                    valueLabel = formatSecondsShort(workSeconds),
                    onMinus = { workSeconds = (workSeconds - if (workSeconds <= 60) 5 else 60).coerceAtLeast(BlinkConfig.MIN_WORK_SECONDS) },
                    onPlus = { workSeconds = (workSeconds + if (workSeconds < 60) 5 else 60).coerceAtMost(BlinkConfig.MAX_WORK_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = stringResource(R.string.break_duration),
                    valueLabel = formatSecondsShort(breakSeconds),
                    onMinus = { breakSeconds = (breakSeconds - 5).coerceAtLeast(BlinkConfig.MIN_BREAK_SECONDS) },
                    onPlus = { breakSeconds = (breakSeconds + 5).coerceAtMost(BlinkConfig.MAX_BREAK_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = stringResource(R.string.snooze_duration),
                    valueLabel = formatSecondsShort(snoozeSeconds),
                    onMinus = { snoozeSeconds = (snoozeSeconds - if (snoozeSeconds <= 60) 5 else 60).coerceAtLeast(BlinkConfig.MIN_SNOOZE_SECONDS) },
                    onPlus = { snoozeSeconds = (snoozeSeconds + if (snoozeSeconds < 60) 5 else 60).coerceAtMost(BlinkConfig.MAX_SNOOZE_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = stringResource(R.string.reset_after_screen_off),
                    valueLabel = formatSecondsShort(awayResetSeconds),
                    onMinus = { awayResetSeconds = (awayResetSeconds - 30).coerceAtLeast(BlinkConfig.MIN_AWAY_RESET_SECONDS) },
                    onPlus = { awayResetSeconds = (awayResetSeconds + 30).coerceAtMost(BlinkConfig.MAX_AWAY_RESET_SECONDS) },
                )
            }
        }

        BlinkCard {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(stringResource(R.string.behavior), fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween,
                ) {
                    Text(stringResource(R.string.break_chime_sound), fontSize = 14.sp, color = BlinkText, modifier = Modifier.weight(1f).padding(end = 8.dp))
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(10.dp),
                    ) {
                        OutlinedButton(
                            onClick = { soundController.play(soundUri) },
                            shape = RoundedCornerShape(999.dp),
                            border = BorderStroke(1.dp, BlinkBorderStrong),
                            contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 12.dp, vertical = 4.dp),
                            modifier = Modifier.heightIn(min = 48.dp),
                        ) {
                            Text(stringResource(R.string.test_sound), color = BlinkTextMuted, fontSize = 12.sp)
                        }
                        Switch(
                            checked = soundEnabled,
                            onCheckedChange = { soundEnabled = it },
                            colors = SwitchDefaults.colors(
                                checkedThumbColor = BlinkText,
                                checkedTrackColor = BlinkAccent,
                                uncheckedThumbColor = BlinkText,
                                uncheckedTrackColor = BlinkBorder,
                                uncheckedBorderColor = BlinkBorderStrong,
                            ),
                        )
                    }
                }
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween,
                ) {
                    Column(modifier = Modifier.weight(1f).padding(end = 8.dp)) {
                        Text(stringResource(R.string.custom_break_chime), fontSize = 14.sp, color = BlinkText)
                        Text(
                            text = AndroidBreakSoundController.resolveToneTitle(context, soundUri),
                            fontSize = 12.sp,
                            color = BlinkTextMuted,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                        )
                    }
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        if (soundUri.isNotBlank()) {
                            TextButton(
                                onClick = { soundUri = "" },
                                contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 8.dp, vertical = 4.dp),
                                modifier = Modifier.heightIn(min = 48.dp),
                            ) {
                                Text(stringResource(R.string.reset), color = BlinkTextMuted, fontSize = 12.sp)
                            }
                        }
                        val pickerTitle = stringResource(R.string.choose_break_chime)
                        OutlinedButton(
                            onClick = {
                                val intent = Intent(RingtoneManager.ACTION_RINGTONE_PICKER).apply {
                                    putExtra(RingtoneManager.EXTRA_RINGTONE_TYPE, RingtoneManager.TYPE_NOTIFICATION)
                                    putExtra(RingtoneManager.EXTRA_RINGTONE_TITLE, pickerTitle)
                                    putExtra(RingtoneManager.EXTRA_RINGTONE_SHOW_DEFAULT, true)
                                    putExtra(RingtoneManager.EXTRA_RINGTONE_SHOW_SILENT, false)
                                    val existing = soundUri.takeIf { it.isNotBlank() }?.let { runCatching { Uri.parse(it) }.getOrNull() }
                                    putExtra(RingtoneManager.EXTRA_RINGTONE_EXISTING_URI, existing)
                                }
                                ringtonePickerLauncher.launch(intent)
                            },
                            shape = RoundedCornerShape(999.dp),
                            border = BorderStroke(1.dp, BlinkBorderStrong),
                            contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 12.dp, vertical = 4.dp),
                            modifier = Modifier.heightIn(min = 48.dp),
                        ) {
                            Text(stringResource(R.string.choose), color = BlinkAccent, fontSize = 12.sp)
                        }
                    }
                }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow(stringResource(R.string.strict_mode), strictMode) { strictMode = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow(stringResource(R.string.stretch_reminder), stretchEnabled) { stretchEnabled = it }
                HorizontalDivider(color = BlinkBorder)
                OutlinedTextField(
                    value = personalBreakNote,
                    onValueChange = { personalBreakNote = BlinkConfig.limitBreakNote(it) },
                    label = { Text(stringResource(R.string.personal_break_note_label)) },
                    placeholder = { Text(stringResource(R.string.personal_break_note_placeholder)) },
                    supportingText = {
                        val count = personalBreakNote.codePointCount(0, personalBreakNote.length)
                        Text(stringResource(R.string.personal_break_note_count, count, BlinkConfig.MAX_NOTE_LENGTH))
                    },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                )
                SwitchRow(stringResource(R.string.rotate_break_prompts), rotatingPrompts) { rotatingPrompts = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow(stringResource(R.string.start_on_boot), startOnBoot) { startOnBoot = it }
            }
        }

        Button(
            onClick = {
                onSave(
                    BlinkConfig(
                        workSeconds = workSeconds,
                        breakSeconds = breakSeconds,
                        snoozeSeconds = snoozeSeconds,
                        awayResetSeconds = awayResetSeconds,
                        breakMode = breakMode,
                        soundEnabled = soundEnabled,
                        soundUri = soundUri,
                        strictMode = strictMode,
                        stretchReminderEnabled = stretchEnabled,
                        personalBreakNote = personalBreakNote,
                        rotatingPrompts = rotatingPrompts,
                        startOnBoot = startOnBoot,
                    ),
                )
                savedBanner = true
            },
            shape = RoundedCornerShape(999.dp),
            colors = ButtonDefaults.buttonColors(
                containerColor = BlinkAccent,
                contentColor = BlinkBg,
            ),
            modifier = Modifier
                .fillMaxWidth()
                .height(48.dp),
        ) {
            Text(
                text = stringResource(if (savedBanner) R.string.saved else R.string.save_settings),
                fontWeight = FontWeight.SemiBold,
            )
        }
    }
}

@Composable
internal fun StepperRow(
    label: String,
    valueLabel: String,
    onMinus: () -> Unit,
    onPlus: () -> Unit,
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(label, fontSize = 14.sp, color = BlinkText)
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            StepCircleButton("−", onMinus)
            Text(
                text = valueLabel,
                fontSize = 14.sp,
                fontWeight = FontWeight.Medium,
                color = BlinkAccent,
                modifier = Modifier.width(56.dp),
                textAlign = TextAlign.Center,
            )
            StepCircleButton("+", onPlus)
        }
    }
}

@Composable
private fun StepCircleButton(label: String, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .size(48.dp)
            .clip(CircleShape)
            .clickable(role = Role.Button, onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Surface(
            shape = CircleShape,
            color = BlinkBg,
            border = BorderStroke(1.dp, BlinkBorderStrong),
            modifier = Modifier.size(36.dp),
        ) {
            Box(contentAlignment = Alignment.Center) {
                Text(label, color = BlinkText, fontSize = 18.sp)
            }
        }
    }
}

@Composable
internal fun SwitchRow(label: String, checked: Boolean, onCheckedChange: (Boolean) -> Unit) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(label, fontSize = 14.sp, color = BlinkText, modifier = Modifier.weight(1f).padding(end = 12.dp))
        Switch(
            checked = checked,
            onCheckedChange = onCheckedChange,
            colors = SwitchDefaults.colors(
                checkedThumbColor = BlinkText,
                checkedTrackColor = BlinkAccent,
                uncheckedThumbColor = BlinkText,
                uncheckedTrackColor = BlinkBorder,
                uncheckedBorderColor = BlinkBorderStrong,
            ),
        )
    }
}

@Composable
private fun FilterPill(label: String, selected: Boolean, onClick: () -> Unit) {
    Surface(
        shape = RoundedCornerShape(999.dp),
        color = if (selected) BlinkAccentSoft else BlinkSurface,
        border = BorderStroke(1.dp, if (selected) BlinkAccentBorder else BlinkBorder),
        modifier = Modifier
            .clip(RoundedCornerShape(999.dp))
            .selectable(
                selected = selected,
                role = Role.Tab,
                onClick = onClick,
            )
            .heightIn(min = 48.dp),
    ) {
        Box(
            modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp),
            contentAlignment = Alignment.Center,
        ) {
            Text(
                text = label,
                color = if (selected) BlinkText else BlinkTextMuted,
                fontSize = 13.sp,
                fontWeight = FontWeight.Medium,
            )
        }
    }
}

@Composable
internal fun BlinkCard(content: @Composable () -> Unit) {
    Surface(
        color = BlinkSurface,
        border = BorderStroke(1.dp, BlinkBorder),
        shape = RoundedCornerShape(BlinkRadius.card),
        shadowElevation = 2.dp,
        modifier = Modifier.fillMaxWidth(),
    ) {
        Box(modifier = Modifier.padding(16.dp)) {
            content()
        }
    }
}

@Composable
private fun formatSecondsShort(seconds: Int): String = when {
    seconds % 60 == 0 -> stringResource(R.string.duration_minutes, seconds / 60)
    seconds < 60 -> stringResource(R.string.duration_seconds, seconds)
    else -> stringResource(R.string.duration_minutes_seconds, seconds / 60, seconds % 60)
}

@Composable
private fun formatRuleText(workSeconds: Int, breakSeconds: Int): String = stringResource(
    R.string.rule_text,
    formatDurationWords(workSeconds),
    formatDurationWords(breakSeconds),
)

@Composable
private fun formatDurationWords(seconds: Int): String = when {
    seconds % 60 == 0 -> pluralStringResource(R.plurals.duration_minute_words, seconds / 60, seconds / 60)
    seconds < 60 -> pluralStringResource(R.plurals.duration_second_words, seconds, seconds)
    else -> stringResource(R.string.duration_minutes_seconds_words, seconds / 60, seconds % 60)
}