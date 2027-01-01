package io.github.francescaclementine.blink.ui.theme

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Shapes
import androidx.compose.ui.unit.dp

/** Shared corner radii for the Indigo Night layout. */
object BlinkRadius {
    val card = 18.dp
    val control = 14.dp
}

val BlinkShapes = Shapes(
    small = RoundedCornerShape(10.dp),
    medium = RoundedCornerShape(BlinkRadius.control),
    large = RoundedCornerShape(BlinkRadius.card),
)
