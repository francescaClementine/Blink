package io.github.francescaclementine.blink.ui.views

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.view.View
import kotlin.math.min

/**
 * Smooth Canvas progress ring matching desktop Blink's Cairo ring (Indigo Night #818cf8 accent).
 */
class ProgressRingView(context: Context) : View(context) {
    private val density = resources.displayMetrics.density
    private val strokePx = 10f * density
    private val arcRect = RectF()

    private val trackPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = strokePx
        strokeCap = Paint.Cap.ROUND
        color = 0x21EEF2FF
    }

    private val progressPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = strokePx
        strokeCap = Paint.Cap.ROUND
        color = 0xFF818CF8.toInt()
    }

    private val glowPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
        color = 0x10818CF8
    }

    var progress: Float = 1f
        set(value) {
            val clamped = value.coerceIn(0f, 1f)
            if (field != clamped) {
                field = clamped
                invalidate()
            }
        }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val size = min(width, height).toFloat()
        if (size <= strokePx * 2f) return
        val cx = width / 2f
        val cy = height / 2f
        val radius = (size / 2f) - strokePx

        canvas.drawCircle(cx, cy, radius - strokePx * 0.8f, glowPaint)
        arcRect.set(cx - radius, cy - radius, cx + radius, cy + radius)
        canvas.drawArc(arcRect, 0f, 360f, false, trackPaint)
        if (progress > 0.001f) {
            canvas.drawArc(arcRect, -90f, progress * 360f, false, progressPaint)
        }
    }
}
