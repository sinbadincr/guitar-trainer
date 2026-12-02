package com.guitartrainer.tuner

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.lifecycle.ViewModel
import com.guitartrainer.nativebridge.NativeTuner
import com.guitartrainer.permission.MicAccess

/**
 * Owns the native engine and turns its readings into [TunerUiState].
 *
 * The activity starts the engine in `ON_START` and stops it in `ON_STOP` (FR-010). While the
 * screen is started, [pollFrames] reads the latest reading once per display frame and the engine
 * status once per second. Both run on the main thread; nothing here allocates per frame.
 */
class TunerViewModel : ViewModel() {

    private val tuner = NativeTuner().also { it.create() }

    private var access = MicAccess.Denied
    private var engineStarted = false
    private var startFailed = false
    private var lockedString = 0

    var state: TunerUiState by mutableStateOf(TunerUiState.NeedsPermission(permanentlyDenied = false))
        private set

    /** Call from `ON_START` with the current permission state. */
    fun onStart(current: MicAccess) {
        access = current
        startEngine()
        publish()
    }

    /** Call from `ON_STOP`: the microphone is released whenever the app is not in the foreground. */
    fun onStop() {
        tuner.stop()
        engineStarted = false
        startFailed = false
        lockedString = 0  // the lock ends when the app leaves the foreground (FR-030)
    }

    /** Call when the permission result arrives while the screen is started. */
    fun onAccessChanged(current: MicAccess) {
        access = current
        startEngine()
        publish()
    }

    /**
     * A string chip was tapped: lock to that string, or return to automatic when it is already
     * the locked one (FR-028, FR-029).
     */
    fun onStringTapped(string: Int) {
        val next = if (lockedString == string) 0 else string
        lockedString = next
        tuner.setLockedString(next)
        publish()
    }

    /** "Try again" on the microphone-unavailable screen. */
    fun retry() {
        tuner.stop()
        engineStarted = false
        startFailed = false
        lockedString = 0
        startEngine()
        publish()
    }

    /** Debug builds only (T052 adds the controls). */
    fun startRecording(path: String): Int = tuner.startRecording(path)

    fun stopRecording(): Int = tuner.stopRecording()

    /** Runs until cancelled. Collect it only while the screen is started. */
    suspend fun pollFrames() {
        var lastStatusNs = 0L
        while (true) {
            val frameNs = withFrameNanos { it }
            if (!engineStarted) continue

            var changed = tuner.readLatest()
            if (frameNs - lastStatusNs >= STATUS_INTERVAL_NS) {
                lastStatusNs = frameNs
                tuner.refreshStatus()
                changed = true
            }
            if (changed) publish()
        }
    }

    override fun onCleared() {
        tuner.destroy()
    }

    private fun startEngine() {
        if (access != MicAccess.Granted || engineStarted) return
        val code = tuner.start()
        if (code == NativeTuner.START_OK || code == NativeTuner.START_ALREADY_STARTED) {
            engineStarted = true
            startFailed = false
            tuner.refreshStatus()
        } else {
            startFailed = true
        }
    }

    private fun publish() {
        val engineState = when {
            startFailed -> NativeTuner.ENGINE_UNAVAILABLE
            engineStarted -> tuner.statusInts[0]
            else -> NativeTuner.ENGINE_STOPPED
        }
        val next = mapTunerState(access, engineState, tuner.readingLongs, tuner.readingFloats, lockedString)
        if (next != state) state = next
    }

    private companion object {
        const val STATUS_INTERVAL_NS = 1_000_000_000L
    }
}
