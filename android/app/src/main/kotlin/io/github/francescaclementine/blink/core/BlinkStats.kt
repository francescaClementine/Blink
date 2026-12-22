package io.github.francescaclementine.blink.core

import android.content.Context
import java.io.File
import java.time.LocalDate

data class DailyStats(
    val date: LocalDate,
    val completedBreaks: Int = 0,
    val skippedBreaks: Int = 0,
    val snoozedBreaks: Int = 0,
    val activeSeconds: Long = 0L,
)

/**
 * Pure Kotlin daily stats tracker matching desktop Blink's CSV schema:
 * date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds
 */
class BlinkStatsModel {
    private val byDate = sortedMapOf<LocalDate, DailyStats>()
    private var activeMsRemainder: Long = 0L
    private var activeDate: LocalDate? = null

    private fun ensure(date: LocalDate): DailyStats {
        if (activeDate != null && activeDate != date) {
            activeMsRemainder = 0L
        }
        activeDate = date
        return byDate.getOrPut(date) { DailyStats(date) }
    }

    fun recordCompleted(date: LocalDate) {
        val cur = ensure(date)
        byDate[date] = cur.copy(completedBreaks = cur.completedBreaks + 1)
    }

    fun recordSkipped(date: LocalDate) {
        val cur = ensure(date)
        byDate[date] = cur.copy(skippedBreaks = cur.skippedBreaks + 1)
    }

    fun recordSnoozed(date: LocalDate) {
        val cur = ensure(date)
        byDate[date] = cur.copy(snoozedBreaks = cur.snoozedBreaks + 1)
    }

    fun addActiveMs(date: LocalDate, deltaMs: Long) {
        if (deltaMs <= 0L) return
        val cur = ensure(date)
        val totalMs = activeMsRemainder + deltaMs
        val wholeSecs = totalMs / 1000L
        activeMsRemainder = totalMs % 1000L
        if (wholeSecs > 0L) {
            byDate[date] = cur.copy(activeSeconds = cur.activeSeconds + wholeSecs)
        }
    }

    fun forDate(date: LocalDate): DailyStats = byDate[date] ?: DailyStats(date)

    fun lastDays(today: LocalDate, count: Int = 7): List<DailyStats> =
        (count - 1 downTo 0).map { offset ->
            val d = today.minusDays(offset.toLong())
            byDate[d] ?: DailyStats(d)
        }

    fun toCsv(): String = buildString {
        appendLine(CSV_HEADER)
        byDate.values.forEach { row ->
            append(row.date)
            append(',')
            append(row.completedBreaks)
            append(',')
            append(row.skippedBreaks)
            append(',')
            append(row.snoozedBreaks)
            append(',')
            appendLine(row.activeSeconds)
        }
    }

    fun loadCsv(raw: String) {
        byDate.clear()
        activeMsRemainder = 0L
        activeDate = null
        raw.lineSequence().forEachIndexed { idx, line ->
            val trimmed = line.trim()
            if (trimmed.isEmpty()) return@forEachIndexed
            if (idx == 0 && trimmed.startsWith("date,")) return@forEachIndexed
            val parts = trimmed.split(',')
            if (parts.size != 5) return@forEachIndexed
            val date = runCatching { LocalDate.parse(parts[0]) }.getOrNull() ?: return@forEachIndexed
            val completed = parts[1].toIntOrNull()?.takeIf { it >= 0 } ?: return@forEachIndexed
            val skipped = parts[2].toIntOrNull()?.takeIf { it >= 0 } ?: return@forEachIndexed
            val snoozed = parts[3].toIntOrNull()?.takeIf { it >= 0 } ?: return@forEachIndexed
            val active = parts[4].toLongOrNull()?.takeIf { it >= 0L } ?: return@forEachIndexed
            byDate[date] = DailyStats(date, completed, skipped, snoozed, active)
        }
    }

    companion object {
        const val CSV_HEADER = "date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds"

        fun formatActiveTime(seconds: Long): String {
            val totalMins = (seconds.coerceAtLeast(0L)) / 60L
            val h = totalMins / 60L
            val m = totalMins % 60L
            return if (h > 0L) "${h}h ${m}m" else "${m}m"
        }
    }
}

class BlinkStatsStore(context: Context) {
    private val file = File(context.applicationContext.filesDir, "stats.csv")

    fun load(): BlinkStatsModel {
        val model = BlinkStatsModel()
        if (file.exists()) {
            runCatching { model.loadCsv(file.readText()) }
        }
        return model
    }

    fun save(model: BlinkStatsModel) {
        runCatching {
            file.parentFile?.mkdirs()
            val tmp = File(file.parentFile, "stats.csv.tmp")
            tmp.writeText(model.toCsv())
            tmp.renameTo(file)
        }
    }
}
