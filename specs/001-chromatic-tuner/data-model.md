# Data Model: Chromatic Guitar Tuner

Phase 1 output for [plan.md](plan.md). Entities come from the spec's Key Entities; numeric rules
from [research.md](research.md).

## PitchReading

Published by the analysis thread, read by the UI once per display frame.

| Field | Type | Rule |
|---|---|---|
| `seq` | uint64 | Increments on every publish |
| `state` | enum `Resting` / `Reading` | `Resting` ⇒ other pitch fields are undefined |
| `frequencyHz` | float | 82.41 × 2^(−50/1200) ≤ f ≤ 1318.51 × 2^(50/1200) |
| `midiNote` | int32 | 40 (E2) … 88 (E6); `floor(m + 0.5)` |
| `noteName` | derived | From `midiNote % 12`, sharps only: C C# D D# E F F# G G# A A# B |
| `octave` | int32 | `floor(midiNote / 12) − 1` |
| `cents` | float | [−50, +50); median of last 5 hops after the first reading of an onset |
| `inTune` | bool | `abs(cents) ≤ 3` |
| `clarity` | float | 0..1, MPM peak height |
| `onsetId` | uint32 | Onset that produced this reading; 0 when Resting |
| `onsetCaptureNs`, `onsetDeliverNs`, `resultNs` | int64 | CLOCK_MONOTONIC; measurement only |

## Tuner state machine (analysis thread)

```
            level ≥ open (−50 dBFS)               clarity ≥ 0.90 and in range
 Resting ───────────────────────────► Detecting ─────────────────────────────► Reading
   ▲                                     │  ▲                                    │
   │      300 ms below keep thresholds   │  │ re-pluck (≥ 9 dB rise) → new onset  │
   └─────────────────────────────────────┴──┴────────────────────────────────────┘
          (level < close −56 dBFS, or clarity < 0.80, or out of range)
```

- `Detecting` is internal; the UI sees it as `Resting` until the first confident reading.
- In `Reading`, a different note is accepted only after 2 consecutive agreeing hops, except for
  the first reading after an onset.

## UI state (Kotlin)

| State | When | Shows |
|---|---|---|
| `NeedsPermission(permanentlyDenied)` | `RECORD_AUDIO` not granted | Explanation + grant button (or open-settings button) |
| `MicUnavailable` | Stream open failed or disconnected and reopen failed | Message, retry |
| `Resting` | Engine running, reading `Resting` | Neutral needle, no note |
| `Reading(note, octave, cents, inTune)` | Engine running, reading `Reading` | Note, octave, cents number and needle, in-tune highlight |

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
| `midiNote` | Native |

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
sustain span.

| Field | Type | Rule |
|---|---|---|
| `note` | string | Sharp notation with octave, E2…E6 (e.g. "F#3") |
| `string`, `fret` | int | 1–6, 0–24 |
| `startSec` | float | Pluck time, ≥ 0 |
| `sustainStartSec` | float | ≥ `startSec` |
| `sustainEndSec` | float | > `sustainStartSec`, within the recording |

JSON files use snake_case for the same fields (`sample_rate`, `input_path`,
`sustain_start_sec`, …). Formats in [contracts/recording-format.md](contracts/recording-format.md).

## AccuracyReport

Output of `gt_eval` and the host test suite: per criterion (SC-003 synthesized error, SC-004
correct-note rate and ±3-cent rate, SC-005 octave-error rate) the measured value, threshold, and
pass/fail; plus dataset coverage against FR-025.

## Threading, ownership, and lifetimes (Principle VIII)

| Hand-off | Producer → consumer | Mechanism | Ownership / lifetime |
|---|---|---|---|
| Audio samples | Oboe callback → analysis thread | SPSC lock-free ring, 8192 float, preallocated | Owned by `AudioEngine`; created before the stream opens, destroyed after the stream is closed and the worker joined |
| Hop-available signal | Callback → analysis thread | POSIX semaphore (`sem_post` from callback) | Owned by `AudioEngine`, same lifetime as the ring |
| Onset timing | Callback → analysis thread | Per-callback `{framePosition, deliverNs}` entries in a small SPSC ring (64 entries) | Same as above |
| PitchReading | Analysis thread → UI thread | Seqlock over a POD struct (single writer, readers retry) | Owned by `AudioEngine`; UI copies into its own preallocated array |
| Debug recording samples | Analysis thread → WAV writer | Analysis thread appends drained hops to a preallocated block queue; writer thread flushes to file | Debug only; writer owns the file (RAII close) |
| Engine instance | Kotlin ↔ native | Opaque handle (`Long`) from `create`, released by `destroy` | Kotlin `NativeTuner` owns it; `destroy` is idempotent |

Audio callback rules: no allocation, no locks, no JNI, no logging, no file I/O.
