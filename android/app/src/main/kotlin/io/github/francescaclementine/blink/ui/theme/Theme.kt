package io.github.francescaclementine.blink.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable

private val BlinkColorScheme = darkColorScheme(
    primary = BlinkAccent,
    onPrimary = BlinkBg,
    primaryContainer = BlinkAccentSoft,
    onPrimaryContainer = BlinkText,
    secondary = BlinkAccent,
    onSecondary = BlinkBg,
    background = BlinkBg,
    onBackground = BlinkText,
    surface = BlinkSurface,
    onSurface = BlinkText,
    surfaceVariant = BlinkSurfaceHover,
    onSurfaceVariant = BlinkTextMuted,
    outline = BlinkBorder,
    outlineVariant = BlinkBorderStrong,
)

@Composable
fun BlinkTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = BlinkColorScheme,
        typography = Typography,
        shapes = BlinkShapes,
        content = content,
    )
}
