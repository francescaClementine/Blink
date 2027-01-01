package io.github.francescaclementine.blink.service

import android.content.Context
import android.graphics.Color
import android.graphics.PixelFormat
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.provider.Settings
import android.util.TypedValue
import android.view.Choreographer
import android.view.Gravity
import android.view.KeyEvent
import android.view.View
import android.view.WindowManager
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import io.github.francescaclementine.blink.R
import io.github.francescaclementine.blink.core.BlinkConfig
import io.github.francescaclementine.blink.core.BlinkTimer
import io.github.francescaclementine.blink.ui.views.ProgressRingView
import kotlin.math.ceil

/**
 * Full-screen dark break overlay mirroring Blink desktop's layout.
 * Never traps the user: Back key and top-right dismiss button always work, even in strict mode.
 */
class BlinkOverlayController(
    private val context: Context,
    private val onSkip: () -> Unit,
    private val onSnooze: () -> Unit,
) {
    private val wm = context.getSystemService(Context.WINDOW_SERVICE) as WindowManager
    private var rootView: View? = null
    private var ringView: ProgressRingView? = null
    private var countdownText: TextView? = null
    private var totalMs: Long = 20_000L
    private var startFrameNs: Long = 0L
    private var animating: Boolean = false

    private val frameCallback = object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
            if (!animating || rootView == null) return
            if (startFrameNs == 0L) startFrameNs = frameTimeNanos
            val elapsedMs = (frameTimeNanos - startFrameNs) / 1_000_000L
            val remMs = (totalMs - elapsedMs).coerceAtLeast(0L)
            ringView?.progress = if (totalMs > 0L) remMs.toFloat() / totalMs.toFloat() else 0f
            val secs = if (remMs <= 0L) 0L else ceil(remMs / 1000.0).toLong()
            countdownText?.text = if (secs < 60L) secs.toString() else BlinkTimer.formatRemaining(secs)
            if (remMs > 0L) {
                Choreographer.getInstance().postFrameCallback(this)
            }
        }
    }

    val isShowing: Boolean
        get() = rootView != null

    fun show(
        config: BlinkConfig,
        remainingMs: Long,
        cueText: String = context.resources.getStringArray(R.array.break_prompts).first(),
        restorative: Boolean = false,
        totalDurationMs: Long = config.breakSeconds * 1000L,
    ) {
        if (!Settings.canDrawOverlays(context)) return
        dismiss()

        totalMs = totalDurationMs.coerceAtLeast(1000L)
        val alreadyElapsed = (totalMs - remainingMs).coerceAtLeast(0L)
        startFrameNs = System.nanoTime() - alreadyElapsed * 1_000_000L

        val d = context.resources.displayMetrics.density
        fun dp(v: Int): Int = (v * d).toInt()

        val root = object : FrameLayout(context) {
            override fun dispatchKeyEvent(event: KeyEvent): Boolean {
                if (event.keyCode == KeyEvent.KEYCODE_BACK && event.action == KeyEvent.ACTION_UP) {
                    onSkip()
                    return true
                }
                return super.dispatchKeyEvent(event)
            }
        }.apply {
            setBackgroundColor(Color.parseColor("#0C0D18"))
            isFocusableInTouchMode = true
            alpha = 0f
        }

        // Top-right quiet close button so Back/dismiss is always accessible even in strict mode.
        val closeBtn = TextView(context).apply {
            text = "×"
            setTextColor(Color.parseColor("#A5ABCF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 28f)
            gravity = Gravity.CENTER
            contentDescription = context.getString(R.string.dismiss_break)
            setPadding(dp(16), dp(12), dp(16), dp(12))
            setOnClickListener { onSkip() }
        }
        root.addView(
            closeBtn,
            FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.TOP or Gravity.END,
            ).apply { setMargins(0, dp(24), dp(12), 0) },
        )

        val column = LinearLayout(context).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER_HORIZONTAL
            setPadding(dp(28), dp(48), dp(28), dp(40))
        }

        val ruleView = TextView(context).apply {
            text = if (restorative) {
                context.getString(R.string.focus_break_title)
            } else {
                formatRuleText(config.workSeconds, config.breakSeconds)
            }
            setTextColor(Color.parseColor("#EEF2FF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 21f)
            gravity = Gravity.CENTER
            setLineSpacing(dp(4).toFloat(), 1f)
        }
        column.addView(
            ruleView,
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT,
            ).apply { topMargin = dp(24) },
        )

        val spacerTop = View(context)
        column.addView(spacerTop, LinearLayout.LayoutParams(0, 0, 1f))

        val ringSize = dp(260)
        val ringContainer = FrameLayout(context)
        val ring = ProgressRingView(context).apply {
            progress = (remainingMs.toFloat() / totalMs.toFloat()).coerceIn(0f, 1f)
        }
        val count = TextView(context).apply {
            val initSecs = ceil(remainingMs / 1000.0).toLong().coerceAtLeast(0L)
            text = if (initSecs < 60L) initSecs.toString() else BlinkTimer.formatRemaining(initSecs)
            setTextColor(Color.parseColor("#EEF2FF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 72f)
            typeface = Typeface.create("sans-serif-light", Typeface.NORMAL)
            fontFeatureSettings = "tnum"
            gravity = Gravity.CENTER
        }
        ringContainer.addView(ring, FrameLayout.LayoutParams(ringSize, ringSize, Gravity.CENTER))
        ringContainer.addView(count, FrameLayout.LayoutParams(ringSize, ringSize, Gravity.CENTER))
        column.addView(ringContainer, LinearLayout.LayoutParams(ringSize, ringSize))

        val cueView = TextView(context).apply {
            text = config.breakCaption(cueText)
            setTextColor(Color.parseColor("#A5ABCF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 17f)
            gravity = Gravity.CENTER
        }
        column.addView(
            cueView,
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT,
            ).apply { topMargin = dp(28) },
        )

        val spacerBottom = View(context)
        column.addView(spacerBottom, LinearLayout.LayoutParams(0, 0, 1f))

        val btnRow = LinearLayout(context).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
        }

        fun makePillButton(label: String, onClick: () -> Unit): Button = Button(context).apply {
            text = label
            isAllCaps = false
            setTextColor(Color.parseColor("#A5ABCF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f)
            background = GradientDrawable().apply {
                shape = GradientDrawable.RECTANGLE
                cornerRadius = dp(999).toFloat()
                setColor(Color.TRANSPARENT)
                setStroke(dp(1), Color.parseColor("#33EEF2FF"))
            }
            setPadding(dp(24), dp(12), dp(24), dp(12))
            minimumHeight = dp(46)
            setOnClickListener { onClick() }
        }

        val snoozeLabel = when {
            config.snoozeSeconds % 60 == 0 -> context.getString(R.string.snooze_minutes, config.snoozeSeconds / 60)
            config.snoozeSeconds < 60 -> context.getString(R.string.snooze_seconds, config.snoozeSeconds)
            else -> context.getString(R.string.snooze_minutes_seconds, config.snoozeSeconds / 60, config.snoozeSeconds % 60)
        }
        btnRow.addView(
            makePillButton(snoozeLabel, onSnooze),
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT,
            ).apply { marginEnd = if (config.strictMode) 0 else dp(12) },
        )

        if (!config.strictMode) {
            btnRow.addView(
                makePillButton(context.getString(R.string.skip), onSkip),
                LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT,
                    LinearLayout.LayoutParams.WRAP_CONTENT,
                ),
            )
        }

        column.addView(btnRow)
        val hintView = TextView(context).apply {
            text = context.getString(if (config.strictMode) R.string.strict_dismiss_hint else R.string.dismiss_hint)
            setTextColor(Color.parseColor("#697485"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            gravity = Gravity.CENTER
        }
        column.addView(
            hintView,
            LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT,
            ).apply { topMargin = dp(14) },
        )

        root.addView(
            column,
            FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT,
            ),
        )

        val params = WindowManager.LayoutParams(
            WindowManager.LayoutParams.MATCH_PARENT,
            WindowManager.LayoutParams.MATCH_PARENT,
            WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
            WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
                WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS or
                WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON,
            PixelFormat.TRANSLUCENT,
        )

        runCatching {
            wm.addView(root, params)
            rootView = root
            ringView = ring
            countdownText = count
            root.requestFocus()
            root.animate().alpha(1f).setDuration(220L).start()
            animating = true
            Choreographer.getInstance().postFrameCallback(frameCallback)
        }
    }

    fun dismiss() {
        animating = false
        Choreographer.getInstance().removeFrameCallback(frameCallback)
        val view = rootView ?: return
        rootView = null
        ringView = null
        countdownText = null
        view.animate().cancel()
        runCatching { wm.removeView(view) }
    }

    private fun formatRuleText(workSeconds: Int, breakSeconds: Int): String = context.getString(
        R.string.rule_text,
        formatDurationWords(workSeconds),
        formatDurationWords(breakSeconds),
    )

    private fun formatDurationWords(seconds: Int): String = when {
        seconds % 60 == 0 -> context.resources.getQuantityString(
            R.plurals.duration_minute_words,
            seconds / 60,
            seconds / 60,
        )
        seconds < 60 -> context.resources.getQuantityString(
            R.plurals.duration_second_words,
            seconds,
            seconds,
        )
        else -> context.getString(R.string.duration_minutes_seconds_words, seconds / 60, seconds % 60)
    }
}
