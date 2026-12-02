package com.guitartrainer.tuner

import com.guitartrainer.nativebridge.NativeTuner
import com.guitartrainer.permission.MicAccess

/** What the tuner screen shows (data-model.md "UI state (Kotlin)"). */
sealed interface TunerUiState {
    /** `RECORD_AUDIO` is not granted. */
    data class NeedsPermission(val permanentlyDenied: Boolean) : TunerUiState

    /** The input stream could not be opened, or was lost and could not be reopened. */
    data object MicUnavailable : TunerUiState

    /** Engine running, nothing confident to show. [lockedString] is 0 in automatic mode. */
    data class Resting(val lockedString: Int = 0) : TunerUiState

    /**
     * A confident reading of an open string. [string] is 6 (low E) to 1 (high E); [note] is the
     * sharp-notation name without octave ("A"); [cents] is from that string's target, in
     * [-200, +200]; [lockedString] is 0 in automatic mode.
     */
    data class Reading(
        val string: Int,
        val note: String,
        val octave: Int,
        val cents: Float,
        val inTune: Boolean,
        val lockedString: Int = 0,
    ) : TunerUiState
}

private val NOTE_NAMES = arrayOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")

/** In tune means within this many cents (FR-006). */
const val IN_TUNE_CENTS = 3f

// Indices into the arrays filled by NativeTuner.readLatest (contracts/jni-bridge.md).
private const val LONG_STATE = 1
private const val LONG_MIDI_NOTE = 2
private const val LONG_STRING = 7
private const val FLOAT_CENTS = 1
private const val READING_STATE_READING = 1L

/**
 * Maps permission, engine status and the latest native reading to a UI state.
 *
 * @param engineState one of `NativeTuner.ENGINE_*`; pass [NativeTuner.ENGINE_UNAVAILABLE] when
 * starting the engine failed
 */
fun mapTunerState(
    access: MicAccess,
    engineState: Int,
    readingLongs: LongArray,
    readingFloats: FloatArray,
    lockedString: Int = 0,
): TunerUiState {
    if (access != MicAccess.Granted) {
        return TunerUiState.NeedsPermission(permanentlyDenied = access == MicAccess.PermanentlyDenied)
    }
    if (engineState == NativeTuner.ENGINE_UNAVAILABLE) return TunerUiState.MicUnavailable
    if (engineState != NativeTuner.ENGINE_RUNNING) return TunerUiState.Resting(lockedString)
    if (readingLongs[LONG_STATE] != READING_STATE_READING) return TunerUiState.Resting(lockedString)

    val midi = readingLongs[LONG_MIDI_NOTE].toInt()
    val cents = readingFloats[FLOAT_CENTS]
    return TunerUiState.Reading(
        string = readingLongs[LONG_STRING].toInt(),
        note = NOTE_NAMES[Math.floorMod(midi, 12)],
        octave = Math.floorDiv(midi, 12) - 1,
        cents = cents,
        inTune = Math.abs(cents) <= IN_TUNE_CENTS + 1e-4f,
        lockedString = lockedString,
    )
}
