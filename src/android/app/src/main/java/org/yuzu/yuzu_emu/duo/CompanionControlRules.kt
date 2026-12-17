// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.duo

/**
 * What a frontend may ask of the running game's companion (CompanionControlProvider), and what it is told.
 * Pure rules, so the answers can be tested without a device.
 */
object CompanionControlRules {
    /** The launch extra a frontend sets to start a game with its companion hidden. */
    const val EXTRA_COMPANION = "companion"
    const val VALUE_HIDDEN = "hidden"

    /** [org.yuzu.yuzu_emu.NativeLibrary.isCompanionIdle]: the companion is in use. */
    const val COMPANION_IN_USE = 0

    /** What a frontend is told: [available] a companion could be shown now, [shown] it is on screen now. */
    data class Status(val available: Boolean, val shown: Boolean)

    val NOT_RUNNING = Status(available = false, shown = false)

    fun launchedHidden(extra: String?): Boolean = extra == VALUE_HIDDEN

    /**
     * A companion is available when a game runs with a second screen to put it on, its companion is loaded (the
     * idle page of a game without one is not a companion) and the window is not turned off in the settings. It
     * is shown while available and not hidden.
     */
    fun status(
        running: Boolean,
        window: CompanionWindow,
        hasSecondScreen: Boolean,
        companionIdle: Int,
        hiddenByUser: Boolean
    ): Status {
        val available = running &&
            window == CompanionWindow.SHOWN_WHEN_WANTED &&
            hasSecondScreen &&
            companionIdle == COMPANION_IN_USE
        return Status(available = available, shown = available && !hiddenByUser)
    }

    /** Whether [wantHidden] differs from the state the companion is in, so one toggle gets it there. */
    fun needsToggle(wantHidden: Boolean, hiddenByUser: Boolean): Boolean = wantHidden != hiddenByUser
}
