package com.guitartrainer.permission

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat

/**
 * Microphone permission for one activity (FR-001, FR-002).
 *
 * Create it in `onCreate`, before the activity starts. [access] is Compose state. Android does
 * not say whether a denial is permanent until the prompt has been tried, so a request that
 * returns denied without a rationale flips [access] to [MicAccess.PermanentlyDenied], and the
 * screen then offers app settings instead.
 */
class MicPermission(private val activity: ComponentActivity, private val onChange: (MicAccess) -> Unit) {

    var access by mutableStateOf(current())
        private set

    private val launcher = activity.registerForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { granted ->
        update(
            when {
                granted -> MicAccess.Granted
                activity.shouldShowRequestPermissionRationale(Manifest.permission.RECORD_AUDIO) -> MicAccess.Denied
                else -> MicAccess.PermanentlyDenied
            },
        )
    }

    /** Shows the system prompt. Call it from the explanation screen's button. */
    fun request() {
        launcher.launch(Manifest.permission.RECORD_AUDIO)
    }

    /** Opens this app's settings page, where a permanently denied permission can be granted. */
    fun openSettings() {
        val intent = Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", activity.packageName, null))
        activity.startActivity(intent)
    }

    /**
     * Re-reads the system state. Call it from `onStart`: the user may have granted or revoked the
     * permission in settings while the app was in the background.
     */
    fun refresh() {
        val now = current()
        when {
            now == MicAccess.Granted -> update(MicAccess.Granted)
            // Revoked, or still not granted: keep "permanently denied" if we already learned it.
            access == MicAccess.PermanentlyDenied -> update(MicAccess.PermanentlyDenied)
            else -> update(MicAccess.Denied)
        }
    }

    private fun update(new: MicAccess) {
        if (new == access) return
        access = new
        onChange(new)
    }

    private fun current(): MicAccess =
        if (ContextCompat.checkSelfPermission(activity, Manifest.permission.RECORD_AUDIO) ==
            PackageManager.PERMISSION_GRANTED
        ) {
            MicAccess.Granted
        } else {
            MicAccess.Denied
        }
}
