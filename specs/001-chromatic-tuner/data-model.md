# Data Model: Guitar Tuner (open strings)

Phase 1 output for [plan.md](plan.md). Entities come from the spec's Key Entities; numeric rules
from [research.md](research.md). Revised 2026-12-02 for the open-string scope (R14).

## OpenString (constant table)

| `string` | Note | `midiNote` | Target Hz | Recognition window (±200 cents) | Lag window at 48 kHz |
|---|---|---|---|---|---|
| 6 | E2 | 40 | 82.41 | 73.4 – 92.5 Hz | 519 – 654 |
| 5 | A2 | 45 | 110.00 | 98.0 – 123.5 Hz | 389 – 490 |
| 4 | D3 | 50 | 146.83 | 130.8 – 164.8 Hz | 291 – 367 |
| 3 | G3 | 55 | 196.00 | 174.6 – 220.0 Hz | 218 – 275 |
| 2 | B3 | 59 | 246.94 | 220.0 – 277.2 Hz | 173 – 218 |
| 1 | E4 | 64 | 329.63 | 293.7 – 370.0 Hz | 130 – 163 |

Windows never overlap (the nearest strings, G3 and B3, are 400 cents apart). `string = 0` means
none.

## PitchReading

Published by the analysis thread, read by the UI once per display frame.

| Field | Type | Rule |
|---|---|---|
| `seq` | uint64 | Increments on every publish |
| `state` | enum `Resting` / `Reading` | `Resting` ⇒ other pitch fields are undefined |
| `string` | int32 | 1..6 (see OpenString), 0 when Resting |
| `frequencyHz` | float | Within the recognised string's ±200 cent window |
| `midiNote` | int32 | The string's note: 40, 45, 50, 55, 59 or 64 (kept for the existing layout) |
| `noteName`, `octave` | derived | From the string table (E2 A2 D3 G3 B3 E4), sharps only |
| `cents` | float | [−200, +200] from the string's target; median of the last 5 hops after the first reading of an onset. The UI indicator saturates at ±50 |
| `inTune` | bool | `abs(cents) ≤ 3` |
| `clarity` | float | 0..1, MPM peak height |
| `onsetId` | uint32 | Onset that produced this reading; 0 when Resting |
| `onsetCaptureNs`, `onsetDeliverNs`, `resultNs` | int64 | CLOCK_MONOTONIC; measurement only |

## Tuner state machine (analysis thread)

```
            level ≥ open (−50 dBFS)               confident string, span rule met (R14)
 Resting ───────────────────────────► Detecting ─────────────────────────────► Reading
   ▲                                     │  ▲                                    │
   │      300 ms below keep thresholds   │  │ re-pluck (≥ 9 dB rise) → new onset  │
   └─────────────────────────────────────┴──┴────────────────────────────────────┘
          (level < close −56 dBFS, or clarity < 0.80, or outside every string window)
```

- `Detecting` is internal; the UI sees it as `Resting` until the first confident reading, and no
  provisional string is shown while the span rule (R14 step 4) is still being met.
- In `Reading`, a different string is accepted only after 3 consecutive agreeing hops, except for
  the first reading after an onset. Within one onset, a switch to a string harmonically related to
  the current one (ratio m or 1/m, m = 2..5, within ±35 cents) is ignored. At touching window edges
  the lower string wins ties, with a 15 cent hysteresis band while a reading is shown.
- **Lock state**: `lockedString` (0 = automatic, 1..6) is written by the UI thread and read by the
  analysis thread each hop (one relaxed atomic int). While locked, only that string's window is
  searched (R14 locked mode); changing the lock resets the stabilizer to `Detecting`.

## UI state (Kotlin)

| State | When | Shows |
|---|---|---|
| `NeedsPermission(permanentlyDenied)` | `RECORD_AUDIO` not granted | Explanation + grant button (or open-settings button) |
| `MicUnavailable` | Stream open failed or disconnected and reopen failed | Message, retry |
| `Resting(lockedString)` | Engine running, reading `Resting` | Neutral strip, six string chips, no note |
| `Reading(string, note, octave, cents, inTune, lockedString)` | Engine running, reading `Reading` | String chip lit, note, octave, cents number (±200) and strip (indicator saturates at ±50), in-tune highlight |

`lockedString` (0 = automatic) is part of both tuner states so the string chips can show the lock;
tapping a chip calls `setLockedString` (contracts/jni-bridge.md); tapping the locked chip again
sends 0.

Transitions are driven by lifecycle (`ON_START` start engine, `ON_STOP` stop engine), permission
results, engine status, and the per-frame reading.

## LatencyRecord (one per onset, measurement mode)

| Field | Source |
|---|---|
| `onsetId` | Native |
| `captureNs` | Native: Oboe timestamp extrapolated to onset frame |
| `deliverNs` | Native: callback time of the buffer containing the onset frame |
| `resultNs` | Native: first publish for the onset |
| `uiFrameNs` | Kotlin: `withFrameNanos` time when the reading was first consumed |
| `uiSubmitNs` | Kotlin: `FrameMetrics` intended vsync + total duration for that frame |
| `inputPath` | Native: `exclusive` / `shared` |
| `midiNote` | Native (the recognised string's note) |

Derived on host: `input = deliver − capture`, `analysis = result − deliver`,
`handoff = uiFrame − result`, `render = uiSubmit − uiFrame`, `app = uiSubmit − deliver` (the budgeted
app-controlled interval, constitution v2.0.1).

## MeasurementSession

Header of a measurement CSV: app version, build type, device model, Android version, start
time, stream config (sample rate, burst size, buffer size, sharing mode), and at session end
the xrun count. Format in [contracts/measurement-csv.md](contracts/measurement-csv.md).

## ReferenceRecording and RecordingLabel

**ReferenceRecording**: float32 mono WAV plus a JSON sidecar.

| Field | Type | Rule |
|---|---|---|
| `sampleRate` | int | Rate the stream actually ran at (48000 on the reference device) |
| `channels` | int | Always 1 |
| `started` | ISO-8601 timestamp | Wall-clock start of the recording |
| `inputPath` | enum `exclusive` / `shared` | Path the stream actually used |
| `device`, `appVersion` | string | Informational |

**RecordingLabel**: per recording, a list of segments; frames are evaluated only inside the
sustain span. Each segment names an open string; fretted notes are not labelled (FR-025).

| Field | Type | Rule |
|---|---|---|
| `note` | string | The string's note: E2, A2, D3, G3, B3 or E4 |
| `string` | int | 1–6, and it must match `note` |
| `fret` | int | Always 0 (open string) |
| `detune_cents` | float | Optional: how far the string was deliberately detuned (about −20, 0 or +20) |
| `startSec` | float | Pluck time, ≥ 0 |
| `sustainStartSec` | float | ≥ `startSec` |
| `sustainEndSec` | float | > `sustainStartSec`, within the recording |

JSON files use snake_case for the same fields (`sample_rate`, `input_path`,
`sustain_start_sec`, …). Formats in [contracts/recording-format.md](contracts/recording-format.md).

## AccuracyReport

Output of `gt_eval` and the host test suite: per criterion (SC-003 synthesized error and correct string, SC-004
correct-string rate and ±3-cent rate, SC-005 harmonic-error rate, SC-012 locked-mode rates) the measured value, threshold, and
pass/fail; plus dataset coverage against FR-025 and a first-reading latency p95 per string.

## Threading, ownership, and lifetimes (Principle VIII)

| Hand-off | Producer → consumer | Mechanism | Ownership / lifetime |
|---|---|---|---|
| Audio samples | Oboe callback → analysis thread | SPSC lock-free ring, 8192 float, preallocated | Owned by `AudioEngine`; created before the stream opens, destroyed after the stream is closed and the worker joined |
| Hop-available signal | Callback → analysis thread | POSIX semaphore (`sem_post` from callback) | Owned by `AudioEngine`, same lifetime as the ring |
| Onset timing | Callback → analysis thread | Per-callback `{framePosition, deliverNs}` entries in a small SPSC ring (64 entries) | Same as above |
| PitchReading | Analysis thread → UI thread | Seqlock over a POD struct (single writer, readers retry) | Owned by `AudioEngine`; UI copies into its own preallocated array |
| Debug recording samples | Analysis thread → WAV writer | Analysis thread appends drained hops to a preallocated block queue; writer thread flushes to file | Debug only; writer owns the file (RAII close) |
| String lock | UI thread → analysis thread | One `std::atomic<int>` (relaxed), 0 = automatic, 1..6 | Owned by `AudioEngine`; written by `setLockedString`, read once per hop; cleared by `stop` |
| Engine instance | Kotlin ↔ native | Opaque handle (`Long`) from `create`, released by `destroy` | Kotlin `NativeTuner` owns it; `destroy` is idempotent |

Audio callback rules: no allocation, no locks, no JNI, no logging, no file I/O.
