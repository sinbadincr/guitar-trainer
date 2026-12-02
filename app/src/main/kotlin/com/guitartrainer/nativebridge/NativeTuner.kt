package com.guitartrainer.nativebridge

/**
 * The only JNI surface of the app (contracts/jni-bridge.md). Every call takes the opaque handle
 * returned by [create]. Nothing here runs on the audio callback.
 */
internal object NativeBridge {
    init {
        System.loadLibrary("gtnative")
    }

    @JvmStatic external fun create(): Long
    @JvmStatic external fun start(handle: Long, measure: Boolean): Int
    @JvmStatic external fun stop(handle: Long)
    @JvmStatic external fun destroy(handle: Long)
    @JvmStatic external fun readLatest(handle: Long, out: LongArray, outF: FloatArray): Boolean
    @JvmStatic external fun status(handle: Long, out: IntArray)
}

/**
 * Owns one native engine. Holds the arrays that [readLatest] and [refreshStatus] fill, so the
 * per-frame read allocates nothing. Use from the main thread only.
 */
class NativeTuner {
    private var handle = 0L

    // readLatest layout: seq, state, midiNote, onsetId, onsetCaptureNs, onsetDeliverNs, resultNs, reserved
    val readingLongs = LongArray(READING_LONGS)

    // readLatest layout: frequencyHz, cents, clarity, reserved
    val readingFloats = FloatArray(READING_FLOATS)

    // status layout: state, inputPath, xruns, sampleRate, burstFrames, ringOverflows, lastOpenError, reserved
    val statusInts = IntArray(STATUS_INTS)

    val isCreated: Boolean get() = handle != 0L

    /** Creates the engine if it does not exist yet. */
    fun create() {
        if (handle == 0L) handle = NativeBridge.create()
    }

    /** Opens the input stream. Returns one of the `START_*` codes. Needs microphone permission. */
    fun start(measure: Boolean = false): Int {
        check(handle != 0L) { "create() first" }
        return NativeBridge.start(handle, measure)
    }

    /** Stops and closes the stream. Safe to call when not started. */
    fun stop() {
        if (handle != 0L) NativeBridge.stop(handle)
    }

    /** Releases the engine. Safe to call more than once. */
    fun destroy() {
        val h = handle
        if (h == 0L) return
        handle = 0L
        NativeBridge.destroy(h)
    }

    /** Fills [readingLongs] and [readingFloats]. Returns true if the reading changed since the last call. */
    fun readLatest(): Boolean =
        handle != 0L && NativeBridge.readLatest(handle, readingLongs, readingFloats)

    /** Fills [statusInts]. */
    fun refreshStatus() {
        if (handle != 0L) NativeBridge.status(handle, statusInts)
    }

    companion object {
        const val START_OK = 0
        const val START_PERMISSION_MISSING = 1
        const val START_NO_INPUT_DEVICE = 2
        const val START_OPEN_FAILED = 3
        const val START_ALREADY_STARTED = 4

        const val ENGINE_STOPPED = 0
        const val ENGINE_RUNNING = 1
        const val ENGINE_UNAVAILABLE = 2

        const val READING_LONGS = 8
        const val READING_FLOATS = 4
        const val STATUS_INTS = 8
    }
}
