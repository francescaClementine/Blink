package io.github.francescaclementine.blink

import androidx.activity.compose.BackHandler
import androidx.annotation.StringRes
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CheckboxDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.RadioButton
import androidx.compose.material3.RadioButtonDefaults
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import io.github.francescaclementine.blink.core.BlinkConfig
import io.github.francescaclementine.blink.core.BreakMode
import io.github.francescaclementine.blink.core.BreakRhythm
import io.github.francescaclementine.blink.ui.theme.BlinkAccent
import io.github.francescaclementine.blink.ui.theme.BlinkAccentBorder
import io.github.francescaclementine.blink.ui.theme.BlinkBg
import io.github.francescaclementine.blink.ui.theme.BlinkBorderStrong
import io.github.francescaclementine.blink.ui.theme.BlinkText
import io.github.francescaclementine.blink.ui.theme.BlinkTextMuted
import io.github.francescaclementine.blink.ui.theme.BlinkTextSubtle

private enum class SetupStep(@param:StringRes val titleRes: Int, @param:StringRes val subtitleRes: Int) {
    CARE(R.string.setup_care_title, R.string.setup_care_subtitle),
    RHYTHM(R.string.setup_rhythm_title, R.string.setup_rhythm_subtitle),
    PERMISSIONS(R.string.setup_permissions_title, R.string.setup_permissions_subtitle),
    DESK(R.string.setup_desk_title, R.string.setup_desk_subtitle),
}

private val DESK_ITEMS = listOf(
    R.string.setup_desk_screen to R.string.setup_desk_screen_detail,
    R.string.setup_desk_distance to R.string.setup_desk_distance_detail,
    R.string.setup_desk_shoulders to R.string.setup_desk_shoulders_detail,
    R.string.setup_desk_brightness to R.string.setup_desk_brightness_detail,
)

/** Short setup shown on first run and from Settings. Nothing is saved until Done. */
@Composable
internal fun OnboardingScreen(
    currentConfig: BlinkConfig,
    tracksWater: Boolean,
    hasOverlayPermission: Boolean,
    hasNotificationPermission: Boolean,
    onRequestNotifications: () -> Unit,
    onOpenOverlaySettings: () -> Unit,
    onSkip: () -> Unit,
    onFinish: (config: BlinkConfig, trackWater: Boolean) -> Unit,
) {
    // Saveable, because the overlay permission page can outlive this activity.
    var stepIndex by rememberSaveable { mutableIntStateOf(0) }
    var movement by rememberSaveable { mutableStateOf(currentConfig.stretchReminderEnabled) }
    var breathing by rememberSaveable { mutableStateOf(currentConfig.careBreathing) }
    var hydration by rememberSaveable { mutableStateOf(tracksWater) }
    val currentRhythm = currentConfig.rhythm()
    var rhythm by rememberSaveable { mutableStateOf(currentRhythm) }
    var breakMode by rememberSaveable { mutableStateOf(currentConfig.breakMode) }
    var notificationsAsked by rememberSaveable { mutableStateOf(false) }
    var deskCheck by rememberSaveable { mutableIntStateOf(currentConfig.deskCheck) }

    val step = SetupStep.entries[stepIndex]
    val isLastStep = stepIndex == SetupStep.entries.lastIndex

    BackHandler { if (stepIndex > 0) stepIndex-- else onSkip() }

    Scaffold(
        containerColor = BlinkBg,
        bottomBar = {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .navigationBarsPadding()
                    .padding(horizontal = 20.dp, vertical = 12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                TextButton(onClick = onSkip) {
                    Text(
                        stringResource(if (currentConfig.onboardingDone) R.string.setup_close else R.string.setup_skip),
                        color = BlinkTextMuted,
                    )
                }
                Spacer(Modifier.weight(1f))
                if (stepIndex > 0) {
                    TextButton(onClick = { stepIndex-- }) {
                        Text(stringResource(R.string.setup_back), color = BlinkTextMuted)
                    }
                    Spacer(Modifier.width(8.dp))
                }
                Button(
                    onClick = {
                        if (isLastStep) {
                            val scheduled = rhythm?.let(currentConfig::withRhythm) ?: currentConfig
                            onFinish(
                                scheduled.copy(
                                    stretchReminderEnabled = movement,
                                    careBreathing = breathing,
                                    breakMode = breakMode,
                                    deskCheck = deskCheck,
                                ),
                                hydration,
                            )
                        } else {
                            stepIndex++
                        }
                    },
                    shape = RoundedCornerShape(999.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = BlinkAccent, contentColor = BlinkBg),
                ) {
                    Text(
                        stringResource(if (isLastStep) R.string.setup_done else R.string.setup_next),
                        fontWeight = FontWeight.SemiBold,
                    )
                }
            }
        },
    ) { innerPadding ->
        // Keyed so every step starts scrolled to the top.
        key(step) {
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .padding(innerPadding)
                    .verticalScroll(rememberScrollState())
                    .padding(20.dp),
                verticalArrangement = Arrangement.spacedBy(18.dp),
            ) {
                Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text(
                        stringResource(R.string.setup_progress, stepIndex + 1, SetupStep.entries.size),
                        fontSize = 11.sp,
                        fontWeight = FontWeight.SemiBold,
                        color = BlinkTextSubtle,
                        letterSpacing = 0.8.sp,
                    )
                    Text(stringResource(step.titleRes), fontSize = 24.sp, fontWeight = FontWeight.SemiBold, color = BlinkText)
                    Text(stringResource(step.subtitleRes), fontSize = 14.sp, color = BlinkTextMuted)
                }

                BlinkCard {
                    Column(verticalArrangement = Arrangement.spacedBy(14.dp)) {
                        when (step) {
                            SetupStep.CARE -> {
                                CheckRow(stringResource(R.string.setup_eyes), stringResource(R.string.setup_eyes_detail), checked = true, enabled = false) {}
                                CheckRow(stringResource(R.string.setup_movement), stringResource(R.string.setup_movement_detail), movement) { movement = it }
                                CheckRow(stringResource(R.string.setup_breathing), stringResource(R.string.setup_not_available_detail), breathing) { breathing = it }
                                CheckRow(stringResource(R.string.setup_hydration), stringResource(R.string.setup_hydration_detail), hydration) { hydration = it }
                            }

                            SetupStep.RHYTHM -> {
                                BreakRhythm.entries.forEach { option ->
                                    RadioRow(
                                        title = stringResource(option.labelRes()),
                                        detail = stringResource(R.string.setup_rhythm_detail, option.workSeconds / 60, option.breakSeconds),
                                        selected = rhythm == option,
                                        onSelect = { rhythm = option },
                                    )
                                }
                                // Never replace a hand-tuned schedule unless asked to.
                                if (currentRhythm == null) {
                                    RadioRow(
                                        title = stringResource(R.string.setup_rhythm_keep),
                                        detail = stringResource(R.string.setup_rhythm_keep_detail),
                                        selected = rhythm == null,
                                        onSelect = { rhythm = null },
                                    )
                                }
                            }

                            SetupStep.PERMISSIONS -> PermissionChoices(
                                breakMode = breakMode,
                                onBreakMode = { breakMode = it },
                                hasOverlayPermission = hasOverlayPermission,
                                onOpenOverlaySettings = onOpenOverlaySettings,
                                hasNotificationPermission = hasNotificationPermission,
                                notificationsAsked = notificationsAsked,
                                onRequestNotifications = {
                                    notificationsAsked = true
                                    onRequestNotifications()
                                },
                            )

                            SetupStep.DESK -> DESK_ITEMS.forEachIndexed { index, (title, detail) ->
                                val bit = 1 shl index
                                CheckRow(stringResource(title), stringResource(detail), deskCheck and bit != 0) { deskCheck = deskCheck xor bit }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun PermissionChoices(
    breakMode: BreakMode,
    onBreakMode: (BreakMode) -> Unit,
    hasOverlayPermission: Boolean,
    onOpenOverlaySettings: () -> Unit,
    hasNotificationPermission: Boolean,
    notificationsAsked: Boolean,
    onRequestNotifications: () -> Unit,
) {
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        FilterPill(stringResource(R.string.full_screen_overlay), selected = breakMode == BreakMode.OVERLAY) { onBreakMode(BreakMode.OVERLAY) }
        FilterPill(stringResource(R.string.notification), selected = breakMode == BreakMode.NOTIFICATION) { onBreakMode(BreakMode.NOTIFICATION) }
    }
    if (breakMode == BreakMode.OVERLAY) {
        if (hasOverlayPermission) {
            Text(stringResource(R.string.setup_overlay_allowed), fontSize = 13.sp, color = BlinkAccent)
        } else {
            Text(stringResource(R.string.setup_overlay_detail), fontSize = 13.sp, color = BlinkTextMuted)
            AllowButton(stringResource(R.string.setup_allow_overlay), onOpenOverlaySettings)
        }
    }
    when {
        hasNotificationPermission ->
            Text(stringResource(R.string.setup_notifications_allowed), fontSize = 13.sp, color = BlinkAccent)
        // Ask once. After a "no" Android may ignore further requests anyway.
        notificationsAsked ->
            Text(stringResource(R.string.setup_notifications_declined), fontSize = 13.sp, color = BlinkTextMuted)
        else -> {
            Text(stringResource(R.string.setup_notifications_detail), fontSize = 13.sp, color = BlinkTextMuted)
            AllowButton(stringResource(R.string.allow_notifications), onRequestNotifications)
        }
    }
}

@Composable
private fun AllowButton(label: String, onClick: () -> Unit) {
    OutlinedButton(
        onClick = onClick,
        shape = RoundedCornerShape(999.dp),
        border = BorderStroke(1.dp, BlinkAccentBorder),
    ) {
        Text(label, color = BlinkAccent, fontSize = 13.sp)
    }
}

@Composable
private fun CheckRow(
    title: String,
    detail: String,
    checked: Boolean,
    enabled: Boolean = true,
    onCheckedChange: (Boolean) -> Unit,
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .toggleable(value = checked, enabled = enabled, role = Role.Checkbox, onValueChange = onCheckedChange)
            .padding(vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        Checkbox(
            checked = checked,
            onCheckedChange = null,
            enabled = enabled,
            colors = CheckboxDefaults.colors(
                checkedColor = BlinkAccent,
                checkmarkColor = BlinkBg,
                uncheckedColor = BlinkBorderStrong,
                disabledCheckedColor = BlinkAccentBorder,
            ),
        )
        ChoiceText(title, detail)
    }
}

@Composable
private fun RadioRow(title: String, detail: String, selected: Boolean, onSelect: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .selectable(selected = selected, role = Role.RadioButton, onClick = onSelect)
            .padding(vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        RadioButton(
            selected = selected,
            onClick = null,
            colors = RadioButtonDefaults.colors(selectedColor = BlinkAccent, unselectedColor = BlinkBorderStrong),
        )
        ChoiceText(title, detail)
    }
}

@Composable
private fun ChoiceText(title: String, detail: String) {
    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
        Text(title, fontSize = 15.sp, color = BlinkText)
        Text(detail, fontSize = 12.sp, color = BlinkTextMuted)
    }
}

@StringRes
private fun BreakRhythm.labelRes(): Int = when (this) {
    BreakRhythm.GENTLE -> R.string.setup_rhythm_gentle
    BreakRhythm.BALANCED -> R.string.setup_rhythm_balanced
    BreakRhythm.FOCUS -> R.string.setup_rhythm_focus
}
