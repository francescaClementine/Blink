package io.github.francescaclementine.blink

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.foundation.layout.heightIn
import io.github.francescaclementine.blink.ui.theme.rememberReducedMotion
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.francescaclementine.blink.core.HydrationDefaults
import io.github.francescaclementine.blink.ui.theme.BlinkAccent
import io.github.francescaclementine.blink.ui.theme.BlinkBg
import io.github.francescaclementine.blink.ui.theme.BlinkBorder
import io.github.francescaclementine.blink.ui.theme.BlinkText
import kotlin.math.PI
import kotlin.math.sin

@Composable
fun HydrationScreen(
    enabled: Boolean,
    totalMl: Int,
    goalMl: Int,
    onEnabledChange: (Boolean) -> Unit,
    onGoalChange: (Int) -> Unit,
    onAddGlass: (Int) -> Unit,
) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Text(stringResource(R.string.tab_water), style = MaterialTheme.typography.headlineSmall, color = BlinkText)

        BlinkCard {
            SwitchRow(stringResource(R.string.track_water), enabled, onEnabledChange)
        }

        if (enabled) {
            BlinkCard {
                Column(
                    verticalArrangement = Arrangement.spacedBy(14.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    WaterCircle(totalMl, goalMl)
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(12.dp),
                    ) {
                        OutlinedButton(
                            onClick = { onAddGlass(-HydrationDefaults.GLASS_ML) },
                            enabled = totalMl > 0,
                            modifier = Modifier
                                .weight(1f)
                                .heightIn(min = 48.dp),
                        ) {
                            Text(stringResource(R.string.undo))
                        }
                        Button(
                            onClick = { onAddGlass(HydrationDefaults.GLASS_ML) },
                            modifier = Modifier
                                .weight(1f)
                                .heightIn(min = 48.dp),
                            colors = ButtonDefaults.buttonColors(
                                containerColor = BlinkAccent,
                                contentColor = BlinkBg,
                            ),
                        ) {
                            Text(stringResource(R.string.add_water, HydrationDefaults.GLASS_ML))
                        }
                    }
                }
            }

            BlinkCard {
                StepperRow(
                    label = stringResource(R.string.daily_goal),
                    valueLabel = "$goalMl",
                    onMinus = {
                        onGoalChange(
                            (goalMl - HydrationDefaults.GLASS_ML)
                                .coerceAtLeast(HydrationDefaults.MIN_GOAL_ML),
                        )
                    },
                    onPlus = {
                        onGoalChange(
                            (goalMl + HydrationDefaults.GLASS_ML)
                                .coerceAtMost(HydrationDefaults.MAX_GOAL_ML),
                        )
                    },
                )
            }
        }
    }
}

@Composable
private fun WaterCircle(totalMl: Int, goalMl: Int) {
    val reducedMotion = rememberReducedMotion()
    val level by animateFloatAsState(
        targetValue = (totalMl.toFloat() / goalMl).coerceIn(0f, 1f),
        animationSpec = tween(if (reducedMotion) 0 else 600),
        label = "waterLevel",
    )
    val animatedPhase by rememberInfiniteTransition(label = "wave").animateFloat(
        initialValue = 0f,
        targetValue = (2 * PI).toFloat(),
        animationSpec = infiniteRepeatable(tween(2000, easing = LinearEasing)),
        label = "wavePhase",
    )
    // Keep the water still when the system asks for reduced motion.
    val phase = if (reducedMotion) 0f else animatedPhase
    Box(Modifier.size(220.dp), contentAlignment = Alignment.Center) {
        Canvas(Modifier.fillMaxSize()) {
            val circle = Path().apply { addOval(Rect(Offset.Zero, size)) }
            val top = size.height * (1f - level)
            val height = if (level > 0f && level < 1f) 6.dp.toPx() else 0f
            val wave = Path().apply {
                moveTo(0f, size.height)
                for (i in 0..60) {
                    val x = size.width * i / 60
                    val angle = (2 * PI * i / 60).toFloat() + phase
                    lineTo(x, top + height * sin(angle))
                }
                lineTo(size.width, size.height)
                close()
            }
            clipPath(circle) {
                drawPath(wave, BlinkAccent.copy(alpha = 0.45f))
            }
            drawCircle(color = BlinkBorder, style = Stroke(width = 10.dp.toPx()))
        }
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Text(stringResource(R.string.water_total, totalMl), fontSize = 40.sp, color = BlinkText)
            Text(stringResource(R.string.water_goal_today, goalMl), fontSize = 13.sp, color = BlinkText)
        }
    }
}