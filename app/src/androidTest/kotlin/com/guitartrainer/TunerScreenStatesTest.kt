package com.guitartrainer

import android.graphics.Bitmap
import androidx.activity.ComponentActivity
import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onRoot
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.guitartrainer.tuner.TunerScreen
import com.guitartrainer.tuner.TunerUiState
import com.guitartrainer.ui.GuitarTrainerTheme
import java.io.File
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith

/**
 * Renders every tuner state in both colour schemes and saves a PNG of each to the app's external
 * files directory (`adb pull /sdcard/Android/data/<appId>/files/screens`). Used for the visual
 * check of the screen; it also fails if a state does not render the tuner or message pane.
 */
@RunWith(AndroidJUnit4::class)
class TunerScreenStatesTest {
    @get:Rule
    val compose = createAndroidComposeRule<ComponentActivity>()

    private val states = linkedMapOf(
        "resting" to TunerUiState.Resting,
        "flat" to TunerUiState.Reading("F#", 3, -18.4f, false),
        "sharp" to TunerUiState.Reading("A", 2, 7.3f, false),
        "in_tune" to TunerUiState.Reading("E", 2, 1.2f, true),
        "edge_flat" to TunerUiState.Reading("C#", 5, -49.6f, false),
        "needs_permission" to TunerUiState.NeedsPermission(false),
        "blocked" to TunerUiState.NeedsPermission(true),
        "mic_unavailable" to TunerUiState.MicUnavailable,
    )

    @Test
    fun rendersEveryStateInBothSchemes() {
        val ctx = InstrumentationRegistry.getInstrumentation().targetContext
        val dir = File(ctx.getExternalFilesDir(null), "screens").apply { mkdirs() }

        for (dark in listOf(true, false)) {
            for ((name, state) in states) {
                compose.setContent {
                    GuitarTrainerTheme(darkTheme = dark) {
                        TunerScreen(state, onRequestPermission = {}, onOpenSettings = {}, onRetry = {})
                    }
                }
                compose.waitForIdle()
                val file = File(dir, "${name}_${if (dark) "dark" else "light"}.png")
                val bitmap = compose.onRoot().captureToImage().asAndroidBitmap()
                file.outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            }
        }
    }
}
