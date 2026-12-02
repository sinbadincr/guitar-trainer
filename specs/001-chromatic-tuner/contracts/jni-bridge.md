# Contract: Kotlin ↔ Native Bridge

The only JNI surface of the app. Kotlin class `com.guitartrainer.nativebridge.NativeTuner`.
All calls happen on the main thread unless noted. None is called from the audio callback.

| Kotlin function | Called | Behavior |
|---|---|---|
| `create(): Long` | Once per Activity lifetime | Allocates the engine (ring buffers, pipeline, seqlock). Returns a non-zero handle. |
| `start(handle: Long, measure: Boolean): Int` | `ON_START`, after permission granted | Opens the input stream (Exclusive → Shared fallback) and starts the analysis thread. Returns a status code (below). |
| `stop(handle: Long)` | `ON_STOP` | Stops and closes the stream, joins the analysis thread. Idempotent. |
| `destroy(handle: Long)` | `onDestroy` | Releases everything. Idempotent; handle invalid afterwards. |
| `readLatest(handle: Long, out: LongArray, outF: FloatArray): Boolean` | Once per display frame | Copies the latest `PitchReading` into caller-owned arrays without allocating. Returns `true` if `seq` changed since the previous call. |
| `status(handle: Long, out: IntArray)` | Once per second or on demand | Engine status, input path (exclusive/shared), xrun count, sample rate, burst size. |
| `startRecording(handle: Long, path: String): Int` | Debug builds only | Starts writing raw input to a WAV at `path`. |
| `stopRecording(handle: Long): Int` | Debug builds only | Finishes the WAV and writes the sidecar. |

`readLatest` layout:

- `out` (LongArray, size 8): `[0] seq, [1] state (0 Resting, 1 Reading), [2] midiNote,
  [3] onsetId, [4] onsetCaptureNs, [5] onsetDeliverNs, [6] resultNs, [7] reserved`
- `outF` (FloatArray, size 4): `[0] frequencyHz, [1] cents, [2] clarity, [3] reserved`

`status` layout (`out`, IntArray, size 8): `[0] engine state (0 stopped, 1 running, 2 unavailable),
[1] input path (0 none, 1 exclusive, 2 shared), [2] xruns, [3] sample rate, [4] burst frames,
[5] samples dropped because the analysis thread fell behind, [6] last failed open (oboe::Result),
[7] reserved`.

The `external` functions live in `com.guitartrainer.nativebridge.NativeBridge` (an internal
object); `NativeTuner` wraps them, owns the handle and the preallocated arrays.

Status codes: `0` OK, `1` permission missing (stream open denied), `2` no input device,
`3` stream open failed, `4` already started.

Rules:

- The native side computes finished results; Kotlin never processes audio (Principle III).
- `readLatest` is the only per-frame call; nothing is called per audio buffer.
- Recording functions are compiled out of release builds (no symbols, no Kotlin wrapper).
