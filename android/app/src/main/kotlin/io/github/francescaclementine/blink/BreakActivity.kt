package io.github.francescaclementine.blink

import android.os.Bundle
import android.os.SystemClock
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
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
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.layout.heightIn
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import io.github.francescaclementine.blink.ui.theme.BlinkRingTrack
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import kotlinx.coroutines.delay
import kotlin.math.ceil
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.francescaclementine.blink.core.BlinkPhase
import io.github.francescaclementine.blink.core.BlinkRuntime
import io.github.francescaclementine.blink.core.BlinkTimer
import io.github.francescaclementine.blink.service.BlinkService
import io.github.francescaclementine.blink.ui.theme.BlinkAccent
import io.github.francescaclementine.blink.ui.theme.BlinkBg
import io.github.francescaclementine.blink.ui.theme.BlinkText
import io.github.francescaclementine.blink.ui.theme.BlinkTextMuted
import io.github.francescaclementine.blink.ui.theme.BlinkTextSubtle
import io.github.francescaclementine.blink.ui.theme.BlinkTheme

class BreakActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        enableEdgeToEdge()
        BlinkRuntime.ensureLoaded(this)

        setContent {
            BlinkTheme {
                val snapshot by BlinkRuntime.state.collectAsState()
                val dismiss = {
                    BlinkService.sendAction(this, BlinkService.ACTION_SKIP)
                    finish()
                }
                val snooze = {
                    BlinkService.sendAction(this, BlinkService.ACTION_SNOOZE)
                    finish()
                }

                BackHandler(onBack = dismiss)

                LaunchedEffect(snapshot.phase) {
                    if (snapshot.phase != BlinkPhase.BREAK) {
                        finish()
                    }
                }

                var nowMs by remember { mutableLongStateOf(SystemClock.elapsedRealtime()) }
                LaunchedEffect(snapshot.phase, snapshot.deadlineElapsedMs) {
                    while (snapshot.phase == BlinkPhase.BREAK && snapshot.deadlineElapsedMs > 0L) {
                        nowMs = SystemClock.elapsedRealtime()
                        val rem = (snapshot.deadlineElapsedMs - nowMs).coerceAtLeast(0L)
                        if (rem <= 0L) break
                        delay((rem % 1000L).let { if (it == 0L) 1000L else it }.coerceAtMost(1000L))
                    }
                }

                val liveRemainingSeconds = if (snapshot.phase == BlinkPhase.BREAK && snapshot.deadlineElapsedMs > 0L) {
                    val rem = (snapshot.deadlineElapsedMs - nowMs).coerceAtLeast(0L)
                    if (rem <= 0L) 0L else ceil(rem / 1000.0).toLong()
                } else {
                    snapshot.remainingSeconds
                }
                val liveProgress = if (snapshot.phase == BlinkPhase.BREAK && snapshot.deadlineElapsedMs > 0L && snapshot.phaseDurationMs > 0L) {
                    ((snapshot.deadlineElapsedMs - nowMs).coerceAtLeast(0L).toFloat() / snapshot.phaseDurationMs.toFloat()).coerceIn(0f, 1f)
                } else {
                    snapshot.progress
                }

                BreakFullScreenContent(
                    ruleText = formatRuleText(
                        snapshot.config.workSeconds,
                        snapshot.config.breakSeconds,
                    ).let {
                        if (snapshot.focusRestActive) getString(R.string.focus_break_title) else it
                    },
                    cueText = snapshot.config.breakCaption(snapshot.breakPrompt),
                    remainingSeconds = liveRemainingSeconds,
                    progress = liveProgress,
                    snoozeSeconds = snapshot.config.snoozeSeconds,
                    strictMode = snapshot.config.strictMode,
                    onSkip = dismiss,
                    onSnooze = snooze,
                )
            }
        }
    }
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

@Composable
private fun BreakFullScreenContent(
    ruleText: String,
    cueText: String,
    remainingSeconds: Long,
    progress: Float,
    snoozeSeconds: Int,
    strictMode: Boolean,
    onSkip: () -> Unit,
    onSnooze: () -> Unit,
) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(BlinkBg)
            .padding(horizontal = 28.dp, vertical = 36.dp),
    ) {
        TextButton(
            onClick = onSkip,
            modifier = Modifier.align(Alignment.TopEnd),
        ) {
            Text("×", fontSize = 26.sp, color = BlinkTextMuted)
        }

        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(top = 48.dp, bottom = 12.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Text(
                text = ruleText,
                color = BlinkText,
                fontSize = 21.sp,
                lineHeight = 29.sp,
                fontWeight = FontWeight.Medium,
                textAlign = TextAlign.Center,
            )

            Spacer(Modifier.weight(1f))

            Box(
                modifier = Modifier.size(250.dp),
                contentAlignment = Alignment.Center,
            ) {
                Canvas(modifier = Modifier.fillMaxSize()) {
                    val stroke = 10.dp.toPx()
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
                    if (progress > 0.001f) {
                        drawArc(
                            color = BlinkAccent,
                            startAngle = -90f,
                            sweepAngle = progress.coerceIn(0f, 1f) * 360f,
                            useCenter = false,
                            topLeft = Offset(center.x - r, center.y - r),
                            size = Size(r * 2f, r * 2f),
                            style = Stroke(width = stroke, cap = StrokeCap.Round),
                        )
                    }
                }
                Text(
                    text = if (remainingSeconds < 60L) {
                        remainingSeconds.toString()
                    } else {
                        BlinkTimer.formatRemaining(remainingSeconds)
                    },
                    color = BlinkText,
                    style = MaterialTheme.typography.displayLarge,
                )
            }

            Spacer(Modifier.height(28.dp))

            Text(
                text = cueText,
                color = BlinkTextMuted,
                fontSize = 17.sp,
                textAlign = TextAlign.Center,
            )

            Spacer(Modifier.weight(1f))

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
            ) {
                val snoozeLabel = when {
                    snoozeSeconds % 60 == 0 -> stringResource(R.string.snooze_minutes, snoozeSeconds / 60)
                    snoozeSeconds < 60 -> stringResource(R.string.snooze_seconds, snoozeSeconds)
                    else -> stringResource(R.string.snooze_minutes_seconds, snoozeSeconds / 60, snoozeSeconds % 60)
                }
                OutlinedButton(
                    onClick = onSnooze,
                    shape = RoundedCornerShape(999.dp),
                    modifier = Modifier.heightIn(min = 48.dp),
                ) {
                    Text(snoozeLabel, color = BlinkTextMuted)
                }
                if (!strictMode) {
                    OutlinedButton(
                        onClick = onSkip,
                        shape = RoundedCornerShape(999.dp),
                        modifier = Modifier.heightIn(min = 48.dp),
                    ) {
                        Text(stringResource(R.string.skip), color = BlinkTextMuted)
                    }
                }
            }

            Spacer(Modifier.height(10.dp))
            Text(
                text = stringResource(if (strictMode) R.string.strict_dismiss_hint else R.string.dismiss_hint),
                color = BlinkTextSubtle,
                fontSize = 12.sp,
            )
        }
    }
}
