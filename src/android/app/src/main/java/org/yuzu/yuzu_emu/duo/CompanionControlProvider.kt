// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

package org.yuzu.yuzu_emu.duo

import android.content.ContentProvider
import android.content.ContentValues
import android.content.Context
import android.content.pm.PackageManager
import android.database.Cursor
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import org.yuzu.yuzu_emu.utils.Log
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/**
 * Lets a frontend show and hide the running game's companion and follow it, without the user's gesture.
 *
 * `call()` on `content://<package>.control` with the method `show`, `hide` or `status` answers a Bundle with
 * `companion_available` and `companion_shown` (CompanionControlRules.Status). A frontend watches
 * `content://<package>.control/status` with a ContentObserver and asks again when it changes. Callers need the
 * permission `<package>.permission.CONTROL_COMPANION`.
 */
class CompanionControlProvider : ContentProvider() {
    override fun onCreate(): Boolean = true

    override fun call(method: String, arg: String?, extras: Bundle?): Bundle? {
        val context = context ?: return null
        if (context.checkCallingOrSelfPermission(permission(context)) != PackageManager.PERMISSION_GRANTED) {
            Log.warning("[CompanionControl] $method refused: the caller lacks ${permission(context)}")
            throw SecurityException("Controlling the companion needs ${permission(context)}")
        }
        val status = onMainThread {
            when (method) {
                METHOD_SHOW -> CompanionToggle.setHidden(false)
                METHOD_HIDE -> CompanionToggle.setHidden(true)
                METHOD_STATUS -> true
                else -> return@onMainThread null
            }
            CompanionToggle.controlStatus()
        } ?: return null
        Log.info("[CompanionControl] $method: available=${status.available} shown=${status.shown}")
        return Bundle().apply {
            putBoolean(KEY_AVAILABLE, status.available)
            putBoolean(KEY_SHOWN, status.shown)
        }
    }

    private fun <T> onMainThread(work: () -> T?): T? {
        if (Looper.myLooper() == Looper.getMainLooper()) return work()
        var result: T? = null
        val done = CountDownLatch(1)
        Handler(Looper.getMainLooper()).post {
            try {
                result = work()
            } finally {
                done.countDown()
            }
        }
        return if (done.await(MAIN_THREAD_WAIT_MS, TimeUnit.MILLISECONDS)) result else null
    }

    override fun query(
        uri: Uri,
        projection: Array<out String>?,
        selection: String?,
        selectionArgs: Array<out String>?,
        sortOrder: String?
    ): Cursor? = null

    override fun getType(uri: Uri): String? = null

    override fun insert(uri: Uri, values: ContentValues?): Uri? = null

    override fun delete(uri: Uri, selection: String?, selectionArgs: Array<out String>?): Int = 0

    override fun update(
        uri: Uri,
        values: ContentValues?,
        selection: String?,
        selectionArgs: Array<out String>?
    ): Int = 0

    companion object {
        const val METHOD_SHOW = "show"
        const val METHOD_HIDE = "hide"
        const val METHOD_STATUS = "status"
        const val KEY_AVAILABLE = "companion_available"
        const val KEY_SHOWN = "companion_shown"
        private const val MAIN_THREAD_WAIT_MS = 1500L

        fun permission(context: Context): String = "${context.packageName}.permission.CONTROL_COMPANION"

        private fun statusUri(context: Context): Uri =
            Uri.parse("content://${context.packageName}.control/status")

        /** Tells the frontends watching the status that it changed. */
        fun notifyChanged(context: Context) {
            context.contentResolver.notifyChange(statusUri(context), null)
        }
    }
}
