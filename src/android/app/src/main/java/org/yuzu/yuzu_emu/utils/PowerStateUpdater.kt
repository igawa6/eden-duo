// SPDX-FileCopyrightText: Copyright 2025 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.utils

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import org.yuzu.yuzu_emu.NativeLibrary
import org.yuzu.yuzu_emu.YuzuApplication

/**
 * Keeps the native battery state current. The system sends ACTION_BATTERY_CHANGED whenever the
 * state changes, so nothing is polled: asking once per second cost a system_server call and a
 * main-thread wake-up each time, also while the app sat in the background.
 */
object PowerStateUpdater {

    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) = publish(context, intent)
    }
    private var isStarted = false

    fun start() {
        if (isStarted) {
            return
        }
        val context = YuzuApplication.appContext
        // The broadcast is sticky: registering returns the current state.
        val current = context.registerReceiver(
            receiver,
            IntentFilter(Intent.ACTION_BATTERY_CHANGED)
        )
        publish(context, current)
        isStarted = true
    }

    fun stop() {
        if (!isStarted) {
            return
        }
        YuzuApplication.appContext.unregisterReceiver(receiver)
        isStarted = false
    }

    private fun publish(context: Context, intent: Intent?) {
        val info = PowerStateUtils.getBatteryInfo(context, intent)
        NativeLibrary.updatePowerState(info[0], info[1] == 1, info[2] == 1)
    }
}
