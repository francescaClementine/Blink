package io.github.francescaclementine.blink.ui.theme

import androidx.compose.ui.graphics.Color

// Indigo Night design tokens (issue #48).
val BlinkBg = Color(0xFF0C0D18)
val BlinkSurface = Color(0xFF141626)
val BlinkSurfaceHover = Color(0xFF1C1F33)
val BlinkBorder = Color(0xFF262A45)
val BlinkBorderStrong = Color(0xFF363B60)
val BlinkText = Color(0xFFEEF2FF)
val BlinkTextMuted = Color(0xFFA5ABCF)
val BlinkTextSubtle = Color(0xFF7C82A8)
val BlinkAccent = Color(0xFF818CF8)
val BlinkAccentSoft = Color(0x24818CF8)
val BlinkAccentBorder = Color(0x70818CF8)

/** Unfilled portion of progress rings, derived from the text color. */
val BlinkRingTrack = BlinkText.copy(alpha = 0.13f)
