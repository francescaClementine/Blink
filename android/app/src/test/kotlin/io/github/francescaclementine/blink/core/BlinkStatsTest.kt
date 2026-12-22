package io.github.francescaclementine.blink.core

import org.junit.Assert.assertEquals
import org.junit.Test
import java.time.LocalDate

class BlinkStatsTest {
    @Test
    fun csvRoundTripAndCorruptLinesIgnored() {
        val model = BlinkStatsModel()
        val day1 = LocalDate.of(2026, 12, 21)
        val day2 = LocalDate.of(2026, 12, 22)

        model.recordCompleted(day1)
        model.recordCompleted(day1)
        model.recordSkipped(day1)
        model.recordSnoozed(day1)
        model.addActiveMs(day1, 1500L)
        model.addActiveMs(day1, 700L) // accumulates to 2s total
        model.recordCompleted(day2)

        val csv = model.toCsv()
        val loaded = BlinkStatsModel()
        loaded.loadCsv(csv + "\nbad,row\n2026-99-99,1,2,3,4\n2026-12-20,-1,0,0,0\n")

        assertEquals(DailyStats(day1, 2, 1, 1, 2), loaded.forDate(day1))
        assertEquals(DailyStats(day2, 1, 0, 0, 0), loaded.forDate(day2))
        assertEquals(7, loaded.lastDays(day2).size)
    }
}
