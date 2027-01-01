// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.duo

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class CompanionControlRulesTest {
    private val wanted = CompanionWindow.SHOWN_WHEN_WANTED

    private fun status(
        running: Boolean = true,
        window: CompanionWindow = wanted,
        secondScreen: Boolean = true,
        idle: Int = CompanionControlRules.COMPANION_IN_USE,
        hidden: Boolean = false
    ) = CompanionControlRules.status(running, window, secondScreen, idle, hidden)

    @Test
    fun aLoadedCompanionIsAvailableAndShown() {
        assertEquals(CompanionControlRules.Status(available = true, shown = true), status())
    }

    @Test
    fun aHiddenCompanionIsAvailableButNotShown() {
        assertEquals(CompanionControlRules.Status(available = true, shown = false), status(hidden = true))
    }

    @Test
    fun noGameMeansNothing() {
        assertEquals(CompanionControlRules.NOT_RUNNING, status(running = false))
    }

    @Test
    fun theIdlePageOfAGameWithoutACompanionIsNotOne() {
        assertFalse(status(idle = 1).available)
        assertFalse(status(idle = 1).shown)
    }

    @Test
    fun aCompanionStillLoadingIsNotAvailableYet() {
        assertFalse(status(idle = -1).available)
    }

    @Test
    fun aCompanionTurnedOffOrWithoutAScreenIsNotAvailable() {
        assertFalse(status(window = CompanionWindow.NONE_ADDON_OFF).available)
        assertFalse(status(window = CompanionWindow.NONE_NO_COMPANION).available)
        assertFalse(status(secondScreen = false).available)
    }

    @Test
    fun onlyTheHiddenValueLaunchesHidden() {
        assertTrue(CompanionControlRules.launchedHidden("hidden"))
        assertFalse(CompanionControlRules.launchedHidden("shown"))
        assertFalse(CompanionControlRules.launchedHidden(null))
    }

    @Test
    fun aToggleIsNeededOnlyToChangeState() {
        assertTrue(CompanionControlRules.needsToggle(wantHidden = true, hiddenByUser = false))
        assertTrue(CompanionControlRules.needsToggle(wantHidden = false, hiddenByUser = true))
        assertFalse(CompanionControlRules.needsToggle(wantHidden = true, hiddenByUser = true))
        assertFalse(CompanionControlRules.needsToggle(wantHidden = false, hiddenByUser = false))
    }
}
