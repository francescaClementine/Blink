package io.github.francescaclementine.blink

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.provider.Settings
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
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.OutlinedButton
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
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.ContextCompat
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import io.github.francescaclementine.blink.core.BlinkConfig
import io.github.francescaclementine.blink.core.BlinkConfigStore
import io.github.francescaclementine.blink.core.BlinkPhase
import io.github.francescaclementine.blink.core.BlinkRuntime
import io.github.francescaclementine.blink.core.BlinkSnapshot
import io.github.francescaclementine.blink.core.BlinkStatsModel
import io.github.francescaclementine.blink.core.BlinkTimer
import io.github.francescaclementine.blink.core.BreakMode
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
            statusBarStyle = SystemBarStyle.dark(android.graphics.Color.parseColor("#0F1115")),
            navigationBarStyle = SystemBarStyle.dark(android.graphics.Color.parseColor("#0F1115")),
        )
        BlinkRuntime.ensureLoaded(this)
        setContent {
            BlinkTheme {
                BlinkAppRoot()
            }
        }
    }
}

private enum class BlinkTab(val label: String) {
    TIMER("Timer"),
    STATS("Stats"),
    SETTINGS("Settings"),
}

@Composable
private fun BlinkAppRoot() {
    val context = LocalContext.current
    val snapshot by BlinkRuntime.state.collectAsState()
    var activeTab by remember { mutableStateOf(BlinkTab.TIMER) }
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
        Box(
            modifier = Modifier
                .fillMaxSize()
                .background(BlinkBg)
                .padding(innerPadding),
        ) {
            when (activeTab) {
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
                )

                BlinkTab.STATS -> StatsScreen(snapshot = snapshot)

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
                        .clickable { onSelect(tab) }
                        .padding(vertical = 10.dp),
                    contentAlignment = Alignment.Center,
                ) {
                    Text(
                        text = tab.label,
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
) {
    var liveNowMs by remember { mutableLongStateOf(SystemClock.elapsedRealtime()) }
    LaunchedEffect(snapshot.phase, snapshot.deadlineElapsedMs) {
        while (
            (snapshot.phase == BlinkPhase.WORK || snapshot.phase == BlinkPhase.BREAK) &&
            snapshot.deadlineElapsedMs > 0L
        ) {
            liveNowMs = SystemClock.elapsedRealtime()
            val rem = (snapshot.deadlineElapsedMs - liveNowMs).coerceAtLeast(0L)
            if (rem <= 0L) break
            val waitMs = (rem % 1000L).let { if (it == 0L) 1000L else it }.coerceAtMost(1000L)
            delay(waitMs)
        }
    }

    val isLiveTicking = (snapshot.phase == BlinkPhase.WORK || snapshot.phase == BlinkPhase.BREAK) &&
        snapshot.deadlineElapsedMs > 0L
    val displayRemainingSeconds = if (isLiveTicking) {
        val rem = (snapshot.deadlineElapsedMs - liveNowMs).coerceAtLeast(0L)
        if (rem <= 0L) 0L else ceil(rem / 1000.0).toLong()
    } else {
        snapshot.remainingSeconds
    }
    val displayProgress = if (isLiveTicking && snapshot.phaseDurationMs > 0L) {
        ((snapshot.deadlineElapsedMs - liveNowMs).coerceAtLeast(0L).toFloat() /
            snapshot.phaseDurationMs.toFloat()).coerceIn(0f, 1f)
    } else {
        snapshot.progress
    }

    val (statusLabel, statusColor) = when (snapshot.phase) {
        BlinkPhase.STOPPED -> "Ready" to BlinkTextMuted
        BlinkPhase.WORK -> "Focusing" to BlinkAccent
        BlinkPhase.BREAK -> "Eye break" to BlinkAccent
        BlinkPhase.PAUSED -> if (snapshot.timedPauseRemainingSeconds > 0L) {
            "Paused · ${BlinkTimer.formatRemaining(snapshot.timedPauseRemainingSeconds)}" to BlinkTextMuted
        } else {
            "Paused" to BlinkTextMuted
        }
        BlinkPhase.AWAY -> "Screen off" to BlinkTextMuted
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
                Text("Blink", fontSize = 26.sp, fontWeight = FontWeight.SemiBold, color = BlinkText)
                Text(
                    text = if (snapshot.config.breakMode == BreakMode.OVERLAY) {
                        "Full-screen overlay mode"
                    } else {
                        "Notification mode"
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
                shape = RoundedCornerShape(14.dp),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Column(
                    modifier = Modifier.padding(14.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    Text(
                        text = "Allow full-screen breaks so Blink can pop up over other apps when it's time to rest.",
                        fontSize = 13.sp,
                        color = BlinkText,
                    )
                    OutlinedButton(
                        onClick = onOpenOverlaySettings,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text("Enable full-screen breaks", color = BlinkAccent, fontSize = 13.sp)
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
                    color = Color(0x22E8EDF2),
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
                    fontSize = 54.sp,
                    fontWeight = FontWeight.Light,
                    color = BlinkText,
                )
                Text(
                    text = if (snapshot.phase == BlinkPhase.BREAK) {
                        "Look far away & blink"
                    } else {
                        "until next break"
                    },
                    fontSize = 13.sp,
                    color = BlinkTextMuted,
                )
            }
        }

        Spacer(Modifier.height(24.dp))

        Text(
            text = BlinkTimer.formatRuleText(
                snapshot.config.workSeconds,
                snapshot.config.breakSeconds,
            ),
            color = BlinkTextMuted,
            fontSize = 14.sp,
            lineHeight = 20.sp,
            textAlign = TextAlign.Center,
            modifier = Modifier.padding(horizontal = 8.dp),
        )

        Spacer(Modifier.height(28.dp))

        when (snapshot.phase) {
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
                    Text("Start Blink", fontSize = 15.sp, fontWeight = FontWeight.SemiBold)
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
                        Text("Break now", fontWeight = FontWeight.Medium)
                    }
                    OutlinedButton(
                        onClick = onPause,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text("Pause", color = BlinkTextMuted)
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
                        modifier = Modifier.weight(1f),
                    ) {
                        Text("Pause 30m", color = BlinkTextMuted, fontSize = 13.sp)
                    }
                    OutlinedButton(
                        onClick = onPause1h,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorder),
                        modifier = Modifier.weight(1f),
                    ) {
                        Text("Pause 1h", color = BlinkTextMuted, fontSize = 13.sp)
                    }
                }
                Spacer(Modifier.height(8.dp))
                TextButton(onClick = onStop) {
                    Text("Stop timer", color = BlinkTextSubtle, fontSize = 13.sp)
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
                        Text("Resume", fontWeight = FontWeight.SemiBold)
                    }
                    OutlinedButton(
                        onClick = onStop,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkBorderStrong),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text("Stop", color = BlinkTextMuted)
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
                        Text("Snooze", color = BlinkTextMuted)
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
                            Text("Skip", color = BlinkTextMuted)
                        }
                    }
                }
            }
        }

        Spacer(Modifier.height(20.dp))

        BlinkCard {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                MiniStat("Completed", snapshot.todayStats.completedBreaks.toString(), accent = true)
                MiniStat("Skipped", snapshot.todayStats.skippedBreaks.toString())
                MiniStat("Snoozed", snapshot.todayStats.snoozedBreaks.toString())
                MiniStat("Active", BlinkStatsModel.formatActiveTime(snapshot.todayStats.activeSeconds))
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

@Composable
private fun StatsScreen(snapshot: BlinkSnapshot) {
    var showWeek by remember { mutableStateOf(false) }
    val dateFmt = remember { DateTimeFormatter.ofPattern("EEE dd") }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp, vertical = 20.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Text("Stats", fontSize = 24.sp, fontWeight = FontWeight.SemiBold, color = BlinkText)
        Text("Stored locally as CSV · zero network access", fontSize = 12.sp, color = BlinkTextSubtle)

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterPill("Today", selected = !showWeek, onClick = { showWeek = false })
            FilterPill("7 days", selected = showWeek, onClick = { showWeek = true })
        }

        if (!showWeek) {
            BlinkCard {
                Column(verticalArrangement = Arrangement.spacedBy(14.dp)) {
                    Column {
                        Text(
                            text = snapshot.todayStats.completedBreaks.toString(),
                            fontSize = 44.sp,
                            fontWeight = FontWeight.Light,
                            color = BlinkText,
                        )
                        Text("completed breaks today", fontSize = 13.sp, color = BlinkTextMuted)
                    }
                    HorizontalDivider(color = BlinkBorder)
                    StatRow("Active screen time", BlinkStatsModel.formatActiveTime(snapshot.todayStats.activeSeconds), accent = true)
                    StatRow("Skipped breaks", snapshot.todayStats.skippedBreaks.toString())
                    StatRow("Snoozed breaks", snapshot.todayStats.snoozedBreaks.toString())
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
                        TableHeader("DAY", Modifier.weight(1.4f))
                        TableHeader("DONE", Modifier.weight(0.7f), TextAlign.End)
                        TableHeader("SKIP", Modifier.weight(0.7f), TextAlign.End)
                        TableHeader("SNZ", Modifier.weight(0.7f), TextAlign.End)
                        TableHeader("ACTIVE", Modifier.weight(1f), TextAlign.End)
                    }
                    HorizontalDivider(color = BlinkBorder)
                    rows.forEachIndexed { idx, row ->
                        val isToday = idx == rows.lastIndex
                        val color = if (isToday) BlinkText else BlinkTextMuted
                        Row(modifier = Modifier.fillMaxWidth()) {
                            Text(
                                text = if (isToday) "Today" else row.date.format(dateFmt),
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
                        Text("Total", color = BlinkAccent, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1.4f))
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
    var strictMode by remember(currentConfig) { mutableStateOf(currentConfig.strictMode) }
    var stretchEnabled by remember(currentConfig) { mutableStateOf(currentConfig.stretchReminderEnabled) }
    var rotatingPrompts by remember(currentConfig) { mutableStateOf(currentConfig.rotatingPrompts) }
    var startOnBoot by remember(currentConfig) { mutableStateOf(currentConfig.startOnBoot) }
    var savedBanner by remember { mutableStateOf(false) }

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
        Text("Settings", fontSize = 24.sp, fontWeight = FontWeight.SemiBold, color = BlinkText)

        BlinkCard {
            Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Text("BREAK STYLE", fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    FilterPill(
                        label = "Notification",
                        selected = breakMode == BreakMode.NOTIFICATION,
                        onClick = { breakMode = BreakMode.NOTIFICATION },
                    )
                    FilterPill(
                        label = "Full-screen overlay",
                        selected = breakMode == BreakMode.OVERLAY,
                        onClick = { breakMode = BreakMode.OVERLAY },
                    )
                }
                if (breakMode == BreakMode.OVERLAY && !hasOverlayPermission) {
                    Text(
                        "Overlay permission is needed to draw the break screen over other apps. Until granted, Blink falls back to notifications.",
                        fontSize = 12.sp,
                        color = BlinkTextMuted,
                    )
                    OutlinedButton(
                        onClick = onOpenOverlaySettings,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text("Grant overlay permission", color = BlinkAccent, fontSize = 13.sp)
                    }
                }
                if (!hasNotificationPermission && Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                    OutlinedButton(
                        onClick = onRequestNotifications,
                        shape = RoundedCornerShape(999.dp),
                        border = BorderStroke(1.dp, BlinkAccentBorder),
                    ) {
                        Text("Allow notifications", color = BlinkAccent, fontSize = 13.sp)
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
                    Text("TIMERS", fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        TextButton(onClick = {
                            workSeconds = 15
                            breakSeconds = 5
                            snoozeSeconds = 20
                        }) {
                            Text("Test 15s/5s", color = BlinkAccent, fontSize = 12.sp)
                        }
                        TextButton(onClick = {
                            workSeconds = BlinkConfig.DEFAULT_WORK_SECONDS
                            breakSeconds = BlinkConfig.DEFAULT_BREAK_SECONDS
                            snoozeSeconds = BlinkConfig.DEFAULT_SNOOZE_SECONDS
                            awayResetSeconds = BlinkConfig.DEFAULT_AWAY_RESET_SECONDS
                        }) {
                            Text("20-20-20", color = BlinkTextMuted, fontSize = 12.sp)
                        }
                    }
                }
                StepperRow(
                    label = "Work interval",
                    valueLabel = formatSecondsShort(workSeconds),
                    onMinus = { workSeconds = (workSeconds - if (workSeconds <= 60) 5 else 60).coerceAtLeast(BlinkConfig.MIN_WORK_SECONDS) },
                    onPlus = { workSeconds = (workSeconds + if (workSeconds < 60) 5 else 60).coerceAtMost(BlinkConfig.MAX_WORK_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = "Break duration",
                    valueLabel = formatSecondsShort(breakSeconds),
                    onMinus = { breakSeconds = (breakSeconds - 5).coerceAtLeast(BlinkConfig.MIN_BREAK_SECONDS) },
                    onPlus = { breakSeconds = (breakSeconds + 5).coerceAtMost(BlinkConfig.MAX_BREAK_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = "Snooze duration",
                    valueLabel = formatSecondsShort(snoozeSeconds),
                    onMinus = { snoozeSeconds = (snoozeSeconds - if (snoozeSeconds <= 60) 5 else 60).coerceAtLeast(BlinkConfig.MIN_SNOOZE_SECONDS) },
                    onPlus = { snoozeSeconds = (snoozeSeconds + if (snoozeSeconds < 60) 5 else 60).coerceAtMost(BlinkConfig.MAX_SNOOZE_SECONDS) },
                )
                HorizontalDivider(color = BlinkBorder)
                StepperRow(
                    label = "Reset after screen off",
                    valueLabel = formatSecondsShort(awayResetSeconds),
                    onMinus = { awayResetSeconds = (awayResetSeconds - 30).coerceAtLeast(BlinkConfig.MIN_AWAY_RESET_SECONDS) },
                    onPlus = { awayResetSeconds = (awayResetSeconds + 30).coerceAtMost(BlinkConfig.MAX_AWAY_RESET_SECONDS) },
                )
            }
        }

        BlinkCard {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text("BEHAVIOR", fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = BlinkTextSubtle, letterSpacing = 0.8.sp)
                SwitchRow("Break chime sound", soundEnabled) { soundEnabled = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow("Strict mode (hide Skip, keep ×/Back)", strictMode) { strictMode = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow("60-min stretch reminder", stretchEnabled) { stretchEnabled = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow("Rotate break prompts", rotatingPrompts) { rotatingPrompts = it }
                HorizontalDivider(color = BlinkBorder)
                SwitchRow("Start automatically on boot", startOnBoot) { startOnBoot = it }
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
                        strictMode = strictMode,
                        stretchReminderEnabled = stretchEnabled,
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
                text = if (savedBanner) "Saved" else "Save settings",
                fontWeight = FontWeight.SemiBold,
            )
        }
    }
}

@Composable
private fun StepperRow(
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
    Surface(
        shape = CircleShape,
        color = BlinkBg,
        border = BorderStroke(1.dp, BlinkBorderStrong),
        modifier = Modifier
            .size(34.dp)
            .clip(CircleShape)
            .clickable(onClick = onClick),
    ) {
        Box(contentAlignment = Alignment.Center) {
            Text(label, color = BlinkText, fontSize = 18.sp)
        }
    }
}

@Composable
private fun SwitchRow(label: String, checked: Boolean, onCheckedChange: (Boolean) -> Unit) {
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
            .clickable(onClick = onClick),
    ) {
        Text(
            text = label,
            color = if (selected) BlinkText else BlinkTextMuted,
            fontSize = 13.sp,
            fontWeight = FontWeight.Medium,
            modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp),
        )
    }
}

@Composable
private fun BlinkCard(content: @Composable () -> Unit) {
    Surface(
        color = BlinkSurface,
        border = BorderStroke(1.dp, BlinkBorder),
        shape = RoundedCornerShape(14.dp),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Box(modifier = Modifier.padding(16.dp)) {
            content()
        }
    }
}

private fun formatSecondsShort(seconds: Int): String = when {
    seconds % 60 == 0 -> "${seconds / 60} min"
    seconds < 60 -> "$seconds s"
    else -> "${seconds / 60}m ${seconds % 60}s"
}
