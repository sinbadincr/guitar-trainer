---

description: "Task list for the chromatic tuner slice"
---

# Tasks: Chromatic Guitar Tuner

**Input**: Design documents from `/specs/001-chromatic-tuner/`

**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md

**Tests**: Included. The spec makes offline verification a user story (US4), and the
constitution (Principle VI, Development Workflow) requires offline tests for every DSP and
recognition change. Host tests are written before or alongside the code they cover.

**Organization**: Tasks are grouped by user story so each story can be implemented and tested
on its own after the Foundational phase.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: User story the task belongs to (US1–US4)
- Paths follow the structure in plan.md (`app/`, `native/`, `tools/`, `testdata/`)

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Toolchain, build skeleton, and a first app running on the reference device.

- [X] T001 Install the SDK packages in the VM with `sdkmanager` per docs/dev-setup.md section 5.2 (platform-tools, latest stable platform, matching build-tools, latest NDK LTS, latest `cmake;<ver>` ≥ 3.28), and note the exact versions chosen for T002 (research R11)
- [X] T002 Create the Gradle build: wrapper (gradlew, gradle/wrapper/), settings.gradle.kts, root build.gradle.kts, gradle.properties, and gradle/libs.versions.toml pinning AGP, Kotlin, Compose BOM, AndroidX Activity/Lifecycle, Oboe prefab AAR, and the versions from T001
- [X] T003 Configure app/build.gradle.kts: applicationId `com.guitartrainer`, minSdk 29, compileSdk/targetSdk from T001, pinned `ndkVersion` and `externalNativeBuild.cmake.version`, ABIs arm64-v8a and armeabi-v7a, Compose enabled, prefab enabled for Oboe, build types `debug` (applicationIdSuffix `.debug`, `GT_ENABLE_RECORDING=ON`) and `release` (debug signing for development, `GT_ENABLE_RECORDING=OFF`)
- [X] T004 Write app/src/main/AndroidManifest.xml: `RECORD_AUDIO` only, `INTERNET` removed with `tools:node="remove"`, `<profileable android:shell="true"/>`, single `MainActivity` (research R13, constitution Principle I)
- [X] T005 [P] Create native/CMakeLists.txt: C++20, `-Wall -Wextra -Werror` for project targets, libraries `gt_common` (header-only), `gt_dsp`, Android-only `gt_engine`, option `GT_BUILD_TESTS`, option `GT_ENABLE_RECORDING`; and app/src/main/cpp/CMakeLists.txt that adds `native/` and builds the shared library `gtnative` linking Oboe
- [X] T006 [P] Vendor PFFFT at a pinned commit into native/third_party/pffft/ with its LICENSE and a VERSION file naming the commit (research R4)
- [X] T007 [P] Vendor nlohmann/json (single header, pinned release) into native/third_party/json/ with LICENSE and VERSION, for label and report files in gt_eval
- [X] T008 [P] Add GoogleTest via `FetchContent` pinned to a release URL with SHA-256 in native/tests/CMakeLists.txt (research R12)
- [X] T009 [P] Add repository config: .clangd pointing at the host build's compile_commands.json (build/host), and extend .gitignore with `out/` and `testdata/recordings/`
- [X] T010 Create a minimal app/src/main/kotlin/com/guitartrainer/MainActivity.kt with a Compose placeholder that loads `gtnative` and shows its version string; build with `./gradlew :app:installDebug` and confirm it runs on the Redmi 9T (toolchain end-to-end check)

**Checkpoint**: The app builds from the CLI, installs on the device, and loads native code.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Lock-free primitives, the DSP pipeline, the audio engine, and the JNI bridge. Every
user story depends on these.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

### Concurrency primitives

- [ ] T011 [P] Implement the SPSC lock-free ring buffer (preallocated, power-of-two capacity, acquire/release atomics, no allocation after construction) in native/common/include/gt/common/spsc_ring_buffer.h, with ownership notes per data-model.md "Threading, ownership, and lifetimes"
- [ ] T012 [P] Implement the single-writer seqlock for a trivially copyable struct in native/common/include/gt/common/seqlock.h
- [ ] T013 [P] Write host tests for the ring buffer and seqlock, including a two-thread stress test with no lost or torn data, in native/tests/common_test.cpp

### DSP pipeline (host-testable, no Android dependencies)

- [ ] T014 [P] Implement the note mapper per research R7, producing data-model.md `PitchReading.midiNote`, `PitchReading.noteName`, `PitchReading.octave`, `PitchReading.cents`, and `PitchReading.inTune`, in native/dsp/include/gt/dsp/note_mapper.h and native/dsp/src/note_mapper.cpp
- [ ] T015 [P] Write note mapper tests (A4 = 440 Hz, E2 and E6 boundaries, ±50-cent tie goes to the higher note, sharps naming, octave numbering, in-tune at exactly ±3 cents) in native/tests/note_mapper_test.cpp
- [ ] T016 [P] Implement `SpectralFrame` (window buffer of 1200 samples, zero-padded FFT size 2048 via PFFFT, preallocated, reusable FFT output for later slices) in native/dsp/include/gt/dsp/spectral_frame.h and native/dsp/src/spectral_frame.cpp (research R3, R4; constitution Principle V)
- [ ] T017 [P] Implement a synthetic tone generator (sine and harmonic-rich tones, cents offset, decay envelope, added noise at a given SNR) in native/tests/support/tone_generator.h
- [ ] T018 Implement the McLeod pitch detector on `SpectralFrame` (NSDF through FFT autocorrelation, key-maximum threshold 0.93, parabolic interpolation, clarity output for data-model.md `PitchReading.clarity`) in native/dsp/include/gt/dsp/mpm_pitch.h and native/dsp/src/mpm_pitch.cpp (research R2)
- [ ] T019 Write MPM tests over every semitone E2–E6 at 0, ±10, ±25 cents for sine and harmonic tones, asserting error ≤ ±1 cent (SC-003), no octave errors on harmonic tones, and graceful failure on noise, in native/tests/mpm_pitch_test.cpp
- [ ] T020 [P] Implement the level gate (−50/−56 dBFS hysteresis) and onset detector (gate opening or ≥ 9 dB rise over 20 ms, increasing onset ids for data-model.md `PitchReading.onsetId`) in native/dsp/include/gt/dsp/level_gate.h, native/dsp/include/gt/dsp/onset_detector.h and native/dsp/src/ (research R6)
- [ ] T021 Implement the stabilizer and tuner state machine (Resting/Detecting/Reading per data-model.md "Tuner state machine"; clarity thresholds 0.90/0.80; 2-hop note change; unsmoothed first reading then median of 5 hops for data-model.md `PitchReading.cents`; 300 ms to Resting for data-model.md `PitchReading.state`) in native/dsp/include/gt/dsp/stabilizer.h and native/dsp/src/stabilizer.cpp
- [ ] T022 Implement `TunerPipeline` (hop 256 samples; gate → onset → progressive post-onset MPM → range check for data-model.md `PitchReading.frequencyHz` → note mapper → stabilizer; increments data-model.md `PitchReading.seq` on publish) in native/dsp/include/gt/dsp/tuner_pipeline.h and native/dsp/src/tuner_pipeline.cpp (research R3, R6)
- [ ] T023 Write pipeline tests: silence and noise give no reading (SC-010), rest within 1 s after a note stops (FR-008), steady note varies ≤ ±1 cent over 1 s (SC-008), no rapid note flipping, out-of-range notes give no reading, first reading for E2 within 25 ms of samples and for notes ≥ E4 within 10 ms, in native/tests/tuner_pipeline_test.cpp

### Audio engine and bridge (Android)

- [ ] T024 Implement `AudioInput` with Oboe (Exclusive + LowLatency, 48 kHz, mono, float, Unprocessed preset with VoiceRecognition fallback, Shared fallback, disconnect handling with reopen, xrun count). The callback only writes samples to the ring, records `{framePosition, deliverNs}`, and calls `sem_post`. Files: native/engine/audio_input.h and native/engine/audio_input.cpp (research R1, R5)
- [ ] T025 Implement `AnalysisWorker` (raised-priority thread waiting on the semaphore, draining hops into `TunerPipeline`, publishing `PitchReading` through the seqlock) in native/engine/analysis_worker.h and native/engine/analysis_worker.cpp (research R5)
- [ ] T026 Implement `AudioEngine` owning the ring buffers, semaphore, worker, and stream with the creation/destruction order in data-model.md "Threading, ownership, and lifetimes", in native/engine/audio_engine.h and native/engine/audio_engine.cpp
- [ ] T027 Implement the JNI functions `create`, `start`, `stop`, `destroy`, `readLatest`, `status` with the array layouts and status codes in contracts/jni-bridge.md, in native/engine/jni_bridge.cpp
- [ ] T028 Implement the Kotlin facade with preallocated `LongArray(8)`/`FloatArray(4)`/`IntArray` buffers and idempotent `destroy`, in app/src/main/kotlin/com/guitartrainer/nativebridge/NativeTuner.kt (contracts/jni-bridge.md)

**Checkpoint**: `ctest` passes on the host; on the device the engine starts, and `readLatest` returns readings for played notes (checked from a log line in the placeholder activity).

---

## Phase 3: User Story 1 - See the pitch of any note I play (Priority: P1) 🎯 MVP

**Goal**: A guitarist sees note, octave, cents, and in-tune state in real time; the display rests
when nothing is played.

**Independent Test**: Install the debug build on the Redmi 9T, grant the microphone, play open
strings and fretted notes, and run the manual checks in quickstart.md section 3.

### Tests for User Story 1

- [ ] T029 [P] [US1] Write JVM unit tests for mapping native reading arrays and engine status to UI states (`NeedsPermission`, `MicUnavailable`, `Resting`, `Reading`) in app/src/test/kotlin/com/guitartrainer/tuner/TunerUiStateTest.kt
- [ ] T030 [P] [US1] Write an instrumented smoke test that launches `MainActivity` with `RECORD_AUDIO` granted and asserts the tuner screen shows the resting state, in app/src/androidTest/kotlin/com/guitartrainer/TunerSmokeTest.kt

### Implementation for User Story 1

- [ ] T031 [P] [US1] Implement `TunerUiState` and the mapping from `readLatest`/`status` output, per data-model.md "UI state (Kotlin)" and `PitchReading.state`, in app/src/main/kotlin/com/guitartrainer/tuner/TunerUiState.kt
- [ ] T032 [P] [US1] Implement microphone permission handling: request with an on-device explanation, denied and permanently-denied states with grant or open-settings actions, revocation while running (FR-001, FR-002), in app/src/main/kotlin/com/guitartrainer/permission/MicPermission.kt
- [ ] T033 [P] [US1] Add English and Vietnamese strings for all user-facing text, with note names left untranslated (FR-026), in app/src/main/res/values/strings.xml and app/src/main/res/values-vi/strings.xml
- [ ] T034 [US1] Implement `TunerViewModel`: start the engine on `ON_START` and stop it on `ON_STOP` (FR-010), poll `readLatest` once per frame with `withFrameNanos`, poll `status` once per second, and expose `MicUnavailable` on open or reopen failure (FR-011). File: app/src/main/kotlin/com/guitartrainer/tuner/TunerViewModel.kt
- [ ] T035 [US1] Design and implement `TunerScreen` in Compose with the impeccable skill (design direction first, then build): note name and octave, numeric cents and a needle or bar showing flat and sharp, in-tune highlight, resting state, permission and mic-unavailable states (FR-004 to FR-009). File: app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T036 [US1] Keep the screen on only while the tuner is composed and resumed (FR-027), via a `DisposableEffect` setting `View.keepScreenOn` in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T037 [US1] Wire `MainActivity` to `NativeTuner`, `TunerViewModel`, `MicPermission`, and `TunerScreen`, and remove the placeholder from T010, in app/src/main/kotlin/com/guitartrainer/MainActivity.kt
- [ ] T038 [US1] Run the manual checks in quickstart.md section 3 on the Redmi 9T, including time from launch to first reading ≤ 2 s (SC-009, timed from `am start -W` plus a played note) and 60 s of silence in a room at ≤ 40 dBA (SC-010), and record results in specs/001-chromatic-tuner/validation.md

**Checkpoint**: The tuner is usable end to end (MVP).

---

## Phase 4: User Story 2 - Measure the tuner's latency on the reference device (Priority: P2)

**Goal**: A developer measures per-stage latency on a release build and gets p50/p95/max with
pass or fail against the budgets.

**Independent Test**: Follow quickstart.md section 5 and get a PASS or FAIL summary from
`tools/latency_summary.py`.

### Tests for User Story 2

- [ ] T039 [P] [US2] Write tests for the summary tool against fixture CSVs (pass case, fail case, malformed file, dropped onsets) in tools/tests/test_latency_summary.py with fixtures in tools/tests/fixtures/

### Implementation for User Story 2

- [ ] T040 [US2] Fill data-model.md `PitchReading.onsetCaptureNs` (Oboe `getTimestamp` extrapolated to the onset frame), `PitchReading.onsetDeliverNs` (callback time of the buffer holding the onset frame), and `PitchReading.resultNs` (first publish for the onset) in native/engine/audio_input.cpp and native/engine/analysis_worker.cpp (research R8)
- [ ] T041 [US2] Read the `gt.measure` intent extra and pass it to `start(handle, measure)`, per contracts/dev-commands.md, in app/src/main/kotlin/com/guitartrainer/MainActivity.kt
- [ ] T042 [US2] Implement `MeasurementLogger`: one row per onset with data-model.md `LatencyRecord.onsetId`, `LatencyRecord.captureNs`, `LatencyRecord.deliverNs`, `LatencyRecord.resultNs`, `LatencyRecord.uiFrameNs` (from `withFrameNanos`), `LatencyRecord.uiSubmitNs` (from `FrameMetrics`), `LatencyRecord.inputPath` (`exclusive` or `shared` only), and `LatencyRecord.midiNote`, header and footer (including xruns and dropped onsets) per contracts/measurement-csv.md, written on a background coroutine to app-specific external storage. File: app/src/main/kotlin/com/guitartrainer/measurement/MeasurementLogger.kt
- [ ] T043 [P] [US2] Show a small "MEASURING" badge only in measurement mode, styled with the impeccable skill to match the tuner screen, in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T044 [P] [US2] Implement tools/latency_summary.py (stdlib only): stage breakdown, p50/p95/max, end-to-end estimate from the display-latency summary of T045 (or a manual `--display-latency-ms` value), PASS/FAIL against app p95 ≤ 45 ms, end-to-end p95 ≤ 100 ms, xruns = 0, and exit codes per contracts/measurement-csv.md
- [ ] T045 [P] [US2] Implement tools/display_latency.sh: during a measurement session, sample `adb shell dumpsys SurfaceFlinger --latency <app layer>` periodically, compute per-frame present delay (actual present − frame ready), and write `display.json` per contracts/measurement-csv.md for tools/latency_summary.py `--display` (FR-017, SC-002, research R8)
- [ ] T046 [P] [US2] Implement tools/soak_meminfo.sh: sample `dumpsys meminfo <appId>` PSS every minute for N minutes and report minute-1 vs minute-N change (SC-007)
- [ ] T047 [US2] Run the latency acceptance (quickstart.md section 5) and soak tests (section 6) on a release build under the constitution's measurement conditions, and record results in specs/001-chromatic-tuner/validation.md

**Checkpoint**: Latency and stability budgets are measured on the reference device.

---

## Phase 5: User Story 3 - Record reference audio through the app's own input path (Priority: P3)

**Goal**: A developer records raw input to float WAV from a debug build; release builds cannot
record.

**Independent Test**: Record, pull, and open a WAV on the host; confirm sample rate and length.
Confirm the release APK has no recording code (T053).

### Tests for User Story 3

- [ ] T048 [P] [US3] Write host tests for WAV float write/read round-trip (format tag 3, 32-bit, mono, header sizes after finalize) in native/tests/wav_io_test.cpp

### Implementation for User Story 3

- [ ] T049 [P] [US3] Implement header-only WAV float reader and writer (shared with gt_eval) in native/common/include/gt/common/wav_io.h, per contracts/recording-format.md
- [ ] T050 [US3] Implement the recorder (preallocated block queue fed by the analysis thread, writer thread flushing to file, RAII file close), compiled only when `GT_ENABLE_RECORDING` is on, in native/engine/recorder.h and native/engine/recorder.cpp (data-model.md "Threading, ownership, and lifetimes", debug recording row)
- [ ] T051 [US3] Add JNI `startRecording`/`stopRecording` and write the JSON sidecar (format `gt-recording/1`) holding data-model.md `ReferenceRecording.sampleRate`, `ReferenceRecording.channels`, `ReferenceRecording.started`, and `ReferenceRecording.inputPath` (FR-019) under `#if GT_ENABLE_RECORDING` in native/engine/jni_bridge.cpp and native/engine/recorder.cpp
- [ ] T052 [US3] Add debug-only Record/Stop controls, designed with the impeccable skill, and their Kotlin wrapper in app/src/debug/kotlin/com/guitartrainer/debugtools/RecordingControls.kt. Expose them through a `DebugSlot` composable defined once per build type, never in `main` (a class in both `main` and `debug` fails the debug build with a duplicate class): the real one in app/src/debug/kotlin/com/guitartrainer/debugtools/DebugSlot.kt and a no-op in app/src/release/kotlin/com/guitartrainer/debugtools/DebugSlot.kt. Place the slot in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T053 [US3] Add tools/check_release.sh: build the release APK, then fail if the merged manifest contains `INTERNET` or if `libgtnative.so` exports recording symbols (FR-020, Principle I)
- [ ] T054 [US3] Record the FR-025 dataset (each string: open, frets 5, 7, 12, 17, three plucks each), pull it into testdata/recordings/, and write labels in testdata/labels/*.labels.json per contracts/recording-format.md, with data-model.md `RecordingLabel.note` in sharps/scientific notation and `RecordingLabel.sustainStartSec` < `RecordingLabel.sustainEndSec` inside each segment

**Checkpoint**: A labeled dataset captured through the tuner's own input path exists on the host.

---

## Phase 6: User Story 4 - Verify accuracy offline without a device (Priority: P4)

**Goal**: The host evaluates the pipeline on synthesized tones and labeled recordings and
reports pass or fail for SC-003 to SC-005.

**Independent Test**: With no device connected, run `gt_eval --synthetic` and
`gt_eval --labels ... --recordings ...` and get a report covering every criterion.

### Tests for User Story 4

- [ ] T055 [P] [US4] Write evaluator tests using generated WAV and label fixtures (correct-note rate, ±3-cent rate, octave-error rate, sustain-span filtering, incomplete coverage gives NOT EVALUATED) in native/tests/evaluator_test.cpp

### Implementation for User Story 4

- [ ] T056 [P] [US4] Implement the label loader for `gt-labels/1`, rejecting files where data-model.md `RecordingLabel.note` is not a sharp-notation note name or where `RecordingLabel.startSec` ≤ `RecordingLabel.sustainStartSec` < `RecordingLabel.sustainEndSec` does not hold, in native/tools/gt_eval/labels.h and native/tools/gt_eval/labels.cpp
- [ ] T057 [US4] Implement the evaluator: run `TunerPipeline` over each WAV, compare frames in sustain spans, compute data-model.md `AccuracyReport` metrics and FR-025 coverage, in native/tools/gt_eval/evaluator.h and native/tools/gt_eval/evaluator.cpp
- [ ] T058 [US4] Implement the `gt_eval` CLI (`--synthetic`, `--labels`, `--recordings`, `--report`; printed PASS/FAIL per criterion; exit codes per contracts/recording-format.md) in native/tools/gt_eval/main.cpp
- [ ] T059 [US4] Register a ctest that runs `gt_eval` on testdata/ and reports skipped (not failed) when recordings are absent, in native/tests/CMakeLists.txt
- [ ] T060 [US4] Run `gt_eval` on the dataset from T054 and tune the gate and clarity constants in native/dsp/src/ if needed, keeping T019 and T023 green; record results in specs/001-chromatic-tuner/validation.md

**Checkpoint**: SC-003 to SC-005 are evaluated and reproducible on the host.

---

## Phase 7: Polish & Cross-Cutting Concerns

- [ ] T061 [P] Add tools/adb_connect.sh: prompt for the current wireless-debugging port and run `adb connect <fixed-ip>:<port>` (docs/dev-setup.md section 7.2)
- [ ] T062 [P] Update docs/dev-setup.md (JDK 21, host tests use the SDK CMake binary, pinned versions from T001) and docs/device-baseline.md (measured input latency and display delay from T047)
- [ ] T063 Profile the analysis thread with simpleperf on the Redmi 9T, confirm < 10% of one core, and record the result in specs/001-chromatic-tuner/validation.md
- [ ] T064 Run the SC-011 usability check (quickstart.md section 7) and the full quickstart.md end to end, and record the outcome in specs/001-chromatic-tuner/validation.md

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: none. T001 → T002 → T003 → T010; T004–T009 can run alongside T002/T003.
- **Foundational (Phase 2)**: depends on Setup. Primitives and DSP (T011–T023) need only the
  host build; engine and bridge (T024–T028) also need T003–T005.
- **US1 (Phase 3)**: depends on Foundational.
- **US2 (Phase 4)**: depends on Foundational. T041–T043 touch files from US1 (MainActivity,
  TunerScreen), so in practice it follows US1.
- **US3 (Phase 5)**: depends on Foundational. T052 adds a slot to the tuner screen, so it follows
  US1 in practice. T054 needs a working tuner build to record.
- **US4 (Phase 6)**: depends on Foundational for T055–T059. T060 needs the dataset from T054.
- **Polish (Phase 7)**: after the stories it reports on (T062 after T047, T064 after all).

### User Story Dependencies

- **US1 (P1)**: independent after Foundational.
- **US2 (P2)**: independent logic; shares MainActivity and TunerScreen with US1.
- **US3 (P3)**: independent logic; the recording UI hooks into the US1 screen.
- **US4 (P4)**: code is independent (host only); final evaluation needs US3's dataset.

### Within Each Story

- Tests first, then models/state, then engine or UI, then integration, then on-device validation.

### Parallel Opportunities

- Setup: T005, T006, T007, T008, T009 in parallel.
- Foundational: T011, T012, T014, T016, T017, T020 in parallel (different files); their tests
  T013, T015 alongside.
- US1: T029, T030, T031, T032, T033 in parallel.
- US2: T039, T044, T045, T046 in parallel with T040–T042.
- US3: T048 and T049 in parallel.
- US4: T055 and T056 in parallel; the whole US4 code path (T055–T059) can proceed in parallel
  with US1–US3 because it is host-only.

---

## Parallel Example: Foundational DSP

```text
Task: "Implement the note mapper ... in native/dsp/src/note_mapper.cpp"
Task: "Implement SpectralFrame ... in native/dsp/src/spectral_frame.cpp"
Task: "Implement a synthetic tone generator ... in native/tests/support/tone_generator.h"
Task: "Implement the level gate and onset detector ... in native/dsp/src/"
```

## Parallel Example: User Story 1

```text
Task: "Write JVM unit tests ... in app/src/test/kotlin/com/guitartrainer/tuner/TunerUiStateTest.kt"
Task: "Implement TunerUiState ... in app/src/main/kotlin/com/guitartrainer/tuner/TunerUiState.kt"
Task: "Implement microphone permission handling ... in app/src/main/kotlin/com/guitartrainer/permission/MicPermission.kt"
Task: "Add English and Vietnamese strings ... in app/src/main/res/values*/strings.xml"
```

---

## Implementation Strategy

### MVP First (User Story 1)

1. Phase 1 Setup, ending with the app running on the Redmi 9T (T010).
2. Phase 2 Foundational, host tests green, engine producing readings on the device.
3. Phase 3 US1. **Stop and validate** with quickstart.md section 3.

### Incremental Delivery

1. US1: usable tuner (MVP).
2. US2: latency and stability measured against the constitution's budgets. The slice is not
   accepted until this passes.
3. US3: dataset recorded through the app's own input path.
4. US4: offline accuracy evaluation on that dataset (SC-004, SC-005).
5. Polish: docs, profiling, full quickstart run.

### Acceptance

The slice is accepted when validation.md shows PASS for SC-001 to SC-011 on the reference
device and host, under the constitution's measurement conditions.

---

## Notes

- [P] = different files, no dependency on incomplete tasks.
- Commit after each task or logical group.
- All UI design and build (TunerScreen, permission and error states, MEASURING badge, debug
  recording controls) uses the impeccable skill.
- Audio callback rules (no allocation, locks, JNI, logging, or file I/O) apply to every task
  that touches native/engine/audio_input.cpp; review against Principle II.
