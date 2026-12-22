package io.github.francescaclementine.blink.service

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import io.github.francescaclementine.blink.core.BlinkConfigStore

class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        if (intent.action != Intent.ACTION_BOOT_COMPLETED) return
        val cfg = BlinkConfigStore(context).load()
        if (cfg.startOnBoot) {
            BlinkService.sendAction(context, BlinkService.ACTION_START)
        }
    }
}
