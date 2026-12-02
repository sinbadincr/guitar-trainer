package com.guitartrainer.tuner

import com.guitartrainer.nativebridge.NativeTuner
import com.guitartrainer.permission.MicAccess
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class TunerUiStateTest {

    private fun longs(state: Long, midi: Long, string: Long) = LongArray(8).also {
        it[1] = state
        it[2] = midi
        it[7] = string
    }

    private fun floats(cents: Float) = FloatArray(4).also { it[1] = cents }

    private fun map(
        access: MicAccess = MicAccess.Granted,
        engine: Int = NativeTuner.ENGINE_RUNNING,
        state: Long = 1,
        midi: Long = 45,
        string: Long = 5,
        cents: Float = 0f,
        locked: Int = 0,
    ) = mapTunerState(access, engine, longs(state, midi, string), floats(cents), locked)

    @Test
    fun missingPermissionNeedsPermission() {
        assertEquals(TunerUiState.NeedsPermission(false), map(access = MicAccess.Denied))
    }

    @Test
    fun permanentlyDeniedPermissionIsFlagged() {
        assertEquals(TunerUiState.NeedsPermission(true), map(access = MicAccess.PermanentlyDenied))
    }

    @Test
    fun permissionWinsOverEngineState() {
        val s = map(access = MicAccess.Denied, engine = NativeTuner.ENGINE_UNAVAILABLE)
        assertEquals(TunerUiState.NeedsPermission(false), s)
    }

    @Test
    fun unavailableEngineIsMicUnavailable() {
        assertEquals(TunerUiState.MicUnavailable, map(engine = NativeTuner.ENGINE_UNAVAILABLE))
    }

    @Test
    fun restingReadingIsResting() {
        assertEquals(TunerUiState.Resting(0), map(state = 0))
    }

    @Test
    fun stoppedEngineShowsResting() {
        assertEquals(TunerUiState.Resting(0), map(engine = NativeTuner.ENGINE_STOPPED))
    }

    @Test
    fun restingKeepsTheLockedString() {
        assertEquals(TunerUiState.Resting(6), map(state = 0, locked = 6))
    }

    @Test
    fun readingMapsStringNoteOctaveAndCents() {
        // String 5 is A2 (MIDI 45); string 4 is D3 (MIDI 50).
        assertEquals(TunerUiState.Reading(5, "A", 2, 12.5f, false), map(midi = 45, string = 5, cents = 12.5f))
        assertEquals(TunerUiState.Reading(4, "D", 3, -7f, false), map(midi = 50, string = 4, cents = -7f))
    }

    @Test
    fun allSixStringsHaveTheirNotes() {
        val expected = listOf(
            Triple(6L, 40L, "E" to 2), Triple(5L, 45L, "A" to 2), Triple(4L, 50L, "D" to 3),
            Triple(3L, 55L, "G" to 3), Triple(2L, 59L, "B" to 3), Triple(1L, 64L, "E" to 4),
        )
        for ((string, midi, note) in expected) {
            val r = map(midi = midi, string = string) as TunerUiState.Reading
            assertEquals(string.toInt(), r.string)
            assertEquals(note.first, r.note)
            assertEquals(note.second, r.octave)
        }
    }

    @Test
    fun centsKeepTheWholeWindow() {
        assertEquals(-190f, (map(cents = -190f) as TunerUiState.Reading).cents)
        assertEquals(190f, (map(cents = 190f) as TunerUiState.Reading).cents)
    }

    @Test
    fun readingCarriesTheLockedString() {
        assertEquals(6, (map(string = 6, midi = 40, locked = 6) as TunerUiState.Reading).lockedString)
        assertEquals(0, (map() as TunerUiState.Reading).lockedString)
    }

    @Test
    fun inTuneWithinThreeCentsInclusive() {
        assertTrue((map(cents = 3f) as TunerUiState.Reading).inTune)
        assertTrue((map(cents = -3f) as TunerUiState.Reading).inTune)
        assertTrue((map(cents = 0f) as TunerUiState.Reading).inTune)
        assertEquals(false, (map(cents = 3.2f) as TunerUiState.Reading).inTune)
        assertEquals(false, (map(cents = -20f) as TunerUiState.Reading).inTune)
    }
}
