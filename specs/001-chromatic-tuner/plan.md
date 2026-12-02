# Implementation Plan: Guitar Tuner (open strings)

**Branch**: `001-chromatic-tuner` | **Date**: 2026-12-02 (revised 2026-12-02: open-string scope) | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `/specs/001-chromatic-tuner/spec.md`

## Summary

First end-to-end vertical slice: a tuner for the six open strings of a standard guitar (E2 A2 D3
G3 B3 E4) that captures microphone audio through a low-latency native input stream, decides
which string is sounding and how many cents it is off, with the McLeod NSDF over the shared FFT
plus a per-string search that tells a string's fundamental from other strings' harmonics (R14), on a
dedicated analysis thread, and hands finished readings to a Kotlin/Compose UI through a
lock-free snapshot read once per display frame. The user can tap a string to lock the tuner to it
(FR-028 to FR-030). The slice also delivers the measurement and
verification tooling the constitution requires: in-app latency instrumentation with a host
summary tool, debug-only raw recording to WAV, and a host-runnable DSP test suite with an
evaluation CLI for labeled recordings. See [research.md](research.md) for decisions.

**Scope revision (2026-12-02).** Open strings only, no chromatic mode. Reason: on the reference
device the low E string was read as B3 (its third harmonic) because the phone microphone
suppresses the fundamental; the spec was narrowed and R14 added. Status of the work: Phases 1
and 2 are built and host-tested with the earlier chromatic pipeline; the Phase 3 screen is built
and needs the string chips; the detector, the stabilizer and the tests that reproduce the failure
are the new work (see tasks.md).

## Technical Context

**Language/Version**: C++20 (NDK, clang) for audio/DSP; Kotlin 2.x for UI; Python 3 (stdlib
only) for host summary scripts

**Primary Dependencies**: Oboe (audio I/O), PFFFT (vendored FFT), Jetpack Compose (BOM) +
AndroidX Lifecycle/Activity; GoogleTest (host tests only)

**Storage**: Files only, in app-specific external storage: measurement CSV, debug WAV + JSON
sidecars. No database, no user data persistence (out of scope).

**Testing**: GoogleTest on host (x86_64) for all DSP and concurrency primitives; `gt_eval` CLI
for labeled recordings; JUnit for Kotlin state mapping; one instrumented smoke test; scripted
device acceptance runs (quickstart.md)

**Target Platform**: Android 10+ (API 29), ABIs arm64-v8a and armeabi-v7a; reference device
Redmi 9T (Snapdragon 662, Android 12); development host Ubuntu 24.04 VM

**Project Type**: Mobile app (single Android app module) with a native core that also builds
standalone on the host

**Performance Goals**: App-controlled latency p95 ≤ 45 ms, from audio delivery to UI frame
submission (tight for E2, B3 and E4 because R14 waits for about 1170 to 1310 samples; reported
per string); analysis thread < 10% of one core on the reference device; zero xruns in 10 min;
60 fps UI

**Constraints**: No allocation, locks, or JNI in the audio callback; one JNI call per display
frame for readings; no network permission; offline; memory stable within 10% over 30 min;
pitch error ≤ ±1 cent on synthesized tones; no reading that names the wrong string

**Scale/Scope**: One screen (tuner with six string chips) plus debug recording controls; a
36-note labeled dataset (6 strings × 6 plucks); 2 locales (en, vi)

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | How this plan complies | Status |
|---|---|---|
| I. On-device and offline | All processing native on device; manifest has `RECORD_AUDIO` only, `INTERNET` removed with `tools:node="remove"`; files stay in app storage and leave only via `adb pull` | ✅ |
| II. Real-time audio | Callback only copies to a preallocated SPSC ring, stores timestamps, `sem_post`; Oboe callback thread is high priority; analysis on a separate raised-priority thread; budgets measured per onset | ✅ |
| III. C++ core, Kotlin UI | Audio I/O, DSP in `native/`; Kotlin only renders; one coarse JNI read per display frame; control calls (start/stop) are rare | ✅ |
| IV. Budget hardware | Acceptance on Redmi 9T; analysis cost budgeted (< 10% of one core); armeabi-v7a also built for older phones | ✅ |
| V. One DSP layer, two consumers | The NSDF uses FFT-based autocorrelation and the sub-harmonic check of R14 reads the same `SpectralFrame` spectrum (no second FFT); the frame stays a separate, reusable component that the chroma/ML slices will consume. The window grows to 1320 samples; the 2048 FFT is unchanged | ✅ |
| VI. Testable DSP | `native/dsp` and `native/common` have no Android dependencies, build and test on the host with the SDK's CMake; `gt_eval` runs the identical pipeline on WAV files. The synthetic suite gains a plucked-string, phone-microphone model that reproduces the E2/B3 failure (R12 addendum); real recordings are still required for SC-004, SC-005 and SC-012 | ✅ |
| VII. Vertical delivery | This slice covers capture → DSP → hand-off → UI end to end | ✅ |
| VIII. Ownership and threading | SPSC ring and seqlock documented with owner/lifetime per hand-off in data-model.md; RAII for streams, threads, files; English identifiers | ✅ |
| Dev environment | Gradle wrapper + CMake only; versions pinned in version catalog and `ndkVersion`/CMake version; host tests use the SDK's CMake binary; measurement protocol in quickstart.md | ✅ |

**Note — app-controlled latency start point (resolved).** The earlier wording of Principle II
and spec SC-001/FR-013 started the 45 ms budget at the audio capture timestamp, which would have
included the device's ~22 ms input latency and made the budget unreachable. Approved fix:
constitution v2.0.1 and the spec now start the budget when the audio is **delivered to the
app**. This plan records both `captureNs` and `deliverNs` per onset (research R8): delivery → UI
frame submission is the app-controlled interval; capture → delivery is input latency and feeds
the end-to-end estimate.

**Post-design re-check (after the 2026-12-02 revision)**: passes. The added `setLockedString` is a
control call (rare, main thread), the lock reaches the analysis thread through one relaxed atomic
(Principle VIII, documented in data-model.md), the callback path is untouched (Principle II), and
the detector stays in C++ (Principle III). The only pressure is the 45 ms budget for E2, B3 and E4
(R14), which is measured per string and has a stated fallback.

**Earlier post-design re-check (after Phase 1)**: passes. Contracts keep the JNI surface coarse
(contracts/jni-bridge.md), the threading model has no locks on the audio path (data-model.md),
and no artifact introduces network access.

## Project Structure

### Documentation (this feature)

```text
specs/001-chromatic-tuner/
├── plan.md              # This file
├── research.md          # Phase 0: decisions R1–R13
├── data-model.md        # Phase 1: entities, state machine, threading/ownership
├── quickstart.md        # Phase 1: validation and acceptance runbook
├── contracts/
│   ├── jni-bridge.md        # Kotlin ↔ native API
│   ├── dev-commands.md      # adb-triggered developer modes
│   ├── measurement-csv.md   # latency measurement file format
│   └── recording-format.md  # WAV + sidecar + label formats, gt_eval CLI
├── checklists/
│   └── requirements.md
└── tasks.md             # Phase 2 (/speckit-tasks, not created here)
```

### Source Code (repository root)

```text
settings.gradle.kts
build.gradle.kts
gradle.properties                # project-level (no machine-specific memory limits)
gradle/libs.versions.toml        # pinned versions
gradlew, gradle/wrapper/

app/
├── build.gradle.kts             # minSdk 29, ndkVersion, cmake version, ABIs, build types
├── src/main/
│   ├── AndroidManifest.xml      # RECORD_AUDIO; INTERNET removed; profileable shell
│   ├── kotlin/com/guitartrainer/
│   │   ├── MainActivity.kt
│   │   ├── tuner/TunerScreen.kt         # Compose UI: string chips, note, octave, cents strip, in-tune
│   │   ├── tuner/TunerViewModel.kt      # per-frame polling, UI state mapping
│   │   ├── tuner/TunerUiState.kt
│   │   ├── nativebridge/NativeTuner.kt  # the only JNI surface (contracts/jni-bridge.md)
│   │   ├── permission/MicPermission.kt
│   │   └── measurement/MeasurementLogger.kt
│   ├── cpp/CMakeLists.txt       # add_subdirectory(native) + JNI library target
│   └── res/values/strings.xml, res/values-vi/strings.xml
├── src/debug/kotlin/com/guitartrainer/debugtools/RecordingControls.kt
└── src/test/, src/androidTest/

native/
├── CMakeLists.txt               # host + Android; option GT_BUILD_TESTS
├── common/include/gt/common/    # spsc_ring_buffer.h, seqlock.h (header-only)
├── dsp/
│   ├── include/gt/dsp/          # spectral_frame.h, mpm_pitch.h, level_gate.h,
│   │                            # onset_detector.h, note_mapper.h (cents), open_strings.h and
│   │                            # string_detector.h (R14), stabilizer.h, tuner_pipeline.h
│   └── src/
├── engine/                      # Android-only
│   ├── audio_input.{h,cpp}      # Oboe stream, callback, timestamps
│   ├── analysis_worker.{h,cpp}  # thread, semaphore, pipeline, seqlock publish
│   ├── wav_writer.{h,cpp}       # debug recording (compiled only for debug)
│   └── jni_bridge.cpp
├── tools/gt_eval/               # host CLI over WAV + labels
├── tests/                       # GoogleTest suites
└── third_party/pffft/           # vendored, pinned

tools/
├── latency_summary.py           # CSV → p50/p95/max, pass/fail
├── soak_meminfo.sh              # 30-min memory sampling via dumpsys meminfo
└── adb_connect.sh               # wireless debugging reconnect helper (NAT)

testdata/
├── labels/*.labels.json         # committed
└── recordings/                  # WAV files, git-ignored
```

**Structure Decision**: One Android app module plus a top-level `native/` CMake project. The
app's CMake includes `native/` so device and host build the same DSP sources;
`native/engine` is the only Android-specific native code. Host tooling lives in `tools/` and
`native/tools/`. Package name `com.guitartrainer` is a placeholder and may change before
release.

## Complexity Tracking

No constitution violations requiring justification.
