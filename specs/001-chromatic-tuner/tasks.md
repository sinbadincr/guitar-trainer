---

description: "Task list for the chromatic tuner slice"
---

# Tasks: Chromatic Guitar Tuner

**Input**: Design documents from `/specs/001-chromatic-tuner/`

**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md

**Tests**: Included. The spec makes offline verification a user story (US4), and the
constitution (Principle VI, Development Workflow) requires offline tests for every DSP and
recognition change. Host tests are written before or alongside the code they cover.

**Revision 2026-12-02**: the scope is now the six open strings with a string lock (spec FR-003/004/005/007, FR-028 to FR-030, SC-012; plan R14). `[X]` marks work built at the baseline commit. Tasks marked *Revised* or *Reworked* keep their ID and checkbox; the new tasks T065 to T078 do the rework (Phase 3a, plus T076 to T078 in their phases).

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

- [X] T011 [P] Implement the SPSC lock-free ring buffer (preallocated, power-of-two capacity, acquire/release atomics, no allocation after construction) in native/common/include/gt/common/spsc_ring_buffer.h, with ownership notes per data-model.md "Threading, ownership, and lifetimes"
- [X] T012 [P] Implement the single-writer seqlock for a trivially copyable struct in native/common/include/gt/common/seqlock.h
- [X] T013 [P] Write host tests for the ring buffer and seqlock, including a two-thread stress test with no lost or torn data, in native/tests/common_test.cpp

### DSP pipeline (host-testable, no Android dependencies)

- [X] T014 [P] Implement the note mapper per research R7, producing data-model.md `PitchReading.midiNote`, `PitchReading.noteName`, `PitchReading.octave`, `PitchReading.cents`, and `PitchReading.inTune`, in native/dsp/include/gt/dsp/note_mapper.h and native/dsp/src/note_mapper.cpp *Revised 2026-12-02: kept as the cents and sharp-name math (R7); the display now takes string and cents from T066 and T068.*
- [X] T015 [P] Write note mapper tests (A4 = 440 Hz, E2 and E6 boundaries, ±50-cent tie goes to the higher note, sharps naming, octave numbering, in-tune at exactly ±3 cents) in native/tests/note_mapper_test.cpp *Revised 2026-12-02: still valid as a test of the cents math.*
- [X] T016 [P] Implement `SpectralFrame` (window buffer of 1200 samples, zero-padded FFT size 2048 via PFFFT, preallocated, reusable FFT output for later slices) in native/dsp/include/gt/dsp/spectral_frame.h and native/dsp/src/spectral_frame.cpp (research R3, R4; constitution Principle V)
- [X] T017 [P] Implement a synthetic tone generator (sine and harmonic-rich tones, cents offset, decay envelope, added noise at a given SNR) in native/tests/support/tone_generator.h
- [X] T018 Implement the McLeod pitch detector on `SpectralFrame` (NSDF through FFT autocorrelation, key-maximum threshold 0.93, parabolic interpolation, clarity output for data-model.md `PitchReading.clarity`) in native/dsp/include/gt/dsp/mpm_pitch.h and native/dsp/src/mpm_pitch.cpp (research R2)
- [X] T019 Write MPM tests over every semitone E2–E6 at 0, ±10, ±25 cents for sine and harmonic tones, asserting error ≤ ±1 cent (SC-003), no octave errors on harmonic tones, and graceful failure on noise, in native/tests/mpm_pitch_test.cpp *Revised 2026-12-02: kept as a regression test of the NSDF primitive; its chromatic every-semitone scope is superseded by T072 (open strings, weak fundamental).*
- [X] T020 [P] Implement the level gate (−50/−56 dBFS hysteresis) and onset detector (gate opening or ≥ 9 dB rise over 20 ms, increasing onset ids for data-model.md `PitchReading.onsetId`) in native/dsp/include/gt/dsp/level_gate.h, native/dsp/include/gt/dsp/onset_detector.h and native/dsp/src/ (research R6)
- [X] T021 Implement the stabilizer and tuner state machine (Resting/Detecting/Reading per data-model.md "Tuner state machine"; clarity thresholds 0.90/0.80; 2-hop note change; unsmoothed first reading then median of 5 hops for data-model.md `PitchReading.cents`; 300 ms to Resting for data-model.md `PitchReading.state`) in native/dsp/include/gt/dsp/stabilizer.h and native/dsp/src/stabilizer.cpp *Reworked by T070 (keyed by string).*
- [X] T022 Implement `TunerPipeline` (hop 256 samples; gate → onset → progressive post-onset MPM → range check for data-model.md `PitchReading.frequencyHz` → note mapper → stabilizer; increments data-model.md `PitchReading.seq` on publish) in native/dsp/include/gt/dsp/tuner_pipeline.h and native/dsp/src/tuner_pipeline.cpp (research R3, R6) *Reworked by T071 (string detector, span rule).*
- [X] T023 Write pipeline tests: silence and noise give no reading (SC-010), rest within 1 s after a note stops (FR-008), steady note varies ≤ ±1 cent over 1 s (SC-008), no rapid note flipping, out-of-range notes give no reading, first reading for E2 within 25 ms of samples and for notes ≥ E4 within 10 ms, in native/tests/tuner_pipeline_test.cpp *Extended by T072; the chromatic range assertions are replaced by the open-string ones.*

### Audio engine and bridge (Android)

- [X] T024 Implement `AudioInput` with Oboe (Exclusive + LowLatency, 48 kHz, mono, float, Unprocessed preset with VoiceRecognition fallback, Shared fallback, disconnect handling with reopen, xrun count). The callback only writes samples to the ring, records `{framePosition, deliverNs}`, and calls `sem_post`. Files: native/engine/audio_input.h and native/engine/audio_input.cpp (research R1, R5)
- [X] T025 Implement `AnalysisWorker` (raised-priority thread waiting on the semaphore, draining hops into `TunerPipeline`, publishing `PitchReading` through the seqlock) in native/engine/analysis_worker.h and native/engine/analysis_worker.cpp (research R5)
- [X] T026 Implement `AudioEngine` owning the ring buffers, semaphore, worker, and stream with the creation/destruction order in data-model.md "Threading, ownership, and lifetimes", in native/engine/audio_engine.h and native/engine/audio_engine.cpp
- [X] T027 Implement the JNI functions `create`, `start`, `stop`, `destroy`, `readLatest`, `status` with the array layouts and status codes in contracts/jni-bridge.md, in native/engine/jni_bridge.cpp
- [X] T028 Implement the Kotlin facade with preallocated `LongArray(8)`/`FloatArray(4)`/`IntArray` buffers and idempotent `destroy`, in app/src/main/kotlin/com/guitartrainer/nativebridge/NativeTuner.kt (contracts/jni-bridge.md)

**Checkpoint**: `ctest` passes on the host; on the device the engine starts, and `readLatest` returns readings for played notes (checked from a log line in the placeholder activity).

---

## Phase 3a: Open-string detection and string lock (US1 blocker, added 2026-12-02)

**Purpose**: Replace the chromatic pitch decision with the open-string decision of research.md
R14, because on the reference device the low E string was read as B3. User Story 1 cannot close
(T035, T038, T075) until this phase passes. Built so far at the baseline: the NSDF/FFT primitives,
the gate, onset detector, stabilizer, pipeline and engine (T011–T028); "Reworks" below means the
baseline code changes.

- [X] T065 [P] [US1] Add a plucked-string synthesizer to native/tests/support/tone_generator.h per research.md R12 addendum: stiff partials, pluck-position amplitudes, per-partial decay, a +20 cent attack glide with a 3 ms noise burst, a phone-microphone model (4th-order Butterworth high-pass near 180 Hz) with a no-fundamental variant, and a damped re-pluck variant
- [X] T066 [P] [US1] Add the OpenString table (six strings, target Hz, ±200 cent recognition windows and lag windows for a given sample rate) in native/dsp/include/gt/dsp/open_strings.h and native/dsp/src/open_strings.cpp per data-model.md `OpenString.string` and `OpenString.midiNote`, with a `nearestString` helper that returns the string and the cents from its target (data-model.md `PitchReading.string`, `PitchReading.cents`), ties going to the lower string; tests in native/tests/open_strings_test.cpp (windows touch at G3/B3 but never overlap)
- [X] T067 [US1] Write the red test that reproduces the failure in native/tests/string_detector_test.cpp: feed the T065 phone-microphone E2 at 0, ±10 and ±25 cents through the current `TunerPipeline` and assert that no published reading names a wrong string; it MUST be seen failing against the pre-R14 pipeline before T068 starts *Done: the test failed against the pre-R14 pipeline (reads B3 or C4 on the resonance model) and passes since T071. The model is a stand-in chosen to reproduce the device log: 19 dB, Q 3.5 resonance at 249 Hz plus a 180 Hz high-pass; real recordings (T054) must confirm it.*
- [X] T068 [US1] Implement the string detector (research.md R14 steps 1–4) in native/dsp/include/gt/dsp/string_detector.h and native/dsp/src/string_detector.cpp: window 1320 (`SpectralFrame::kWindowSize`), the highest NSDF peak per string in its lag window, candidate = the highest peak with clarity ≥ 0.90, the sub-harmonic check with ρ_m read from `SpectralFrame::spectrum()` (m = 2..5, thresholds 0.85 and 0.03), cents from the chosen string's lag; results feed data-model.md `PitchReading.string`, `PitchReading.frequencyHz`, `PitchReading.cents` and `PitchReading.clarity`; `MpmPitch` stays as the NSDF provider and its tests (T019) are adjusted for the new window *Built with deviations recorded in research.md R14: candidates within 0.10 of the highest peak prefer the shortest lag; sub-harmonic hypotheses are limited to ±130 cents; the harmonic-energy test (Hann spectrum, nearest bin per partial, threshold 0.025 on the synthetic model) runs only on the full 1320-sample window; a pitch with a clear shorter period outside the string windows (above E4 +200 cents) is rejected. The NSDF-gain criterion was dropped.*
- [X] T069 [US1] Add locked mode to the string detector (research.md R14 locked mode) in native/dsp/src/string_detector.cpp: search only the locked string's window, accept when clarity ≥ 0.90 and either the automatic decision equals the lock or the sound is a harmonic m·f_lock with ρ_m ≥ 0.01; tests for the four-case matrix (locked E2 with E2 or B3 played, locked B3 with E2 or B3 played) in native/tests/string_detector_test.cpp
- [X] T070 [US1] Rework the stabilizer (T021) to key on the string in native/dsp/include/gt/dsp/stabilizer.h and native/dsp/src/stabilizer.cpp per the data-model.md tuner state machine: 3 consecutive agreeing hops to switch strings, ignore within one onset a switch to a harmonically related string (ratio m or 1/m, m = 2..5, within ±35 cents), ties to the lower string with a 15 cent edge hysteresis while a reading is shown, a lock change resets to Detecting; the in-tune rule stays exactly |cents| ≤ 3.0 with no hysteresis (data-model.md `PitchReading.inTune`, FR-006); tests in native/tests/stabilizer_test.cpp *Done with one change: the harmonic block applies only after the first 20 hops (about 107 ms) of an onset, so a first reading spoiled by pick noise can still be corrected after 3 hops.*
- [X] T071 [US1] Rework `TunerPipeline` (T022) in native/dsp/include/gt/dsp/tuner_pipeline.h and native/dsp/src/tuner_pipeline.cpp: use the string detector, replace the E2–E6 range check by the six windows, publish nothing until the span rule of research.md R14 step 4 is met, evaluate every 128 samples for 64 ms after an onset and every 256 afterwards, accept the locked string; keep data-model.md `PitchReading.state`, `PitchReading.seq` and `PitchReading.onsetId` semantics. Depends on T068–T070 *Deferred: the 128-sample evaluation for 64 ms after an onset. The analysis thread receives whole 256-sample hops, so evaluating a prefix of a hop that has already arrived gains no latency; revisit only if the per-string latency measurement (T077) exceeds the budget, by changing the worker's hop size instead.*
- [X] T072 [US1] Extend the pipeline and detector tests (T023) in native/tests/tuner_pipeline_test.cpp and native/tests/string_detector_test.cpp with the research.md R12 addendum assertions: all six strings at ±{0, 10, 25, 50, 100, 190} cents on the T065 signal in automatic mode name the right string on every published reading (including the first), error ≤ 1 cent on sustained frames after 150 ms, first-reading time within the span rule plus one hop, rest within 1 s of a mute with no string change during the fade, a real B3 or E4 (with and without the high-pass) never read as E2 or A2, damped re-plucks never show B3, silence and noise give no reading (SC-010). T067 MUST now pass *Host suite later extended with the calibrated-signal tests (native/tests/calibrated_signal_test.cpp, T079 to T081 are its open gaps). Host suite: 49 tests, all passing. First reading after the note start: A2 19 ms, D3 and G3 14 ms, E2 25 ms, B3 and E4 30 ms.*
- [X] T073 [US1] Add the string lock to the engine and bridge: `AudioEngine::setLockedString` with one relaxed `std::atomic<int>` read by the analysis worker each hop (data-model.md threading table, "String lock"), cleared by `stop`, in native/engine/audio_engine.h/.cpp and analysis_worker.h/.cpp; JNI `setLockedString`, `readLatest` out[7] = string and `status` out[7] = locked string per contracts/jni-bridge.md in native/engine/jni_bridge.cpp; Kotlin `NativeBridge.setLockedString` and `NativeTuner.setLockedString` in app/src/main/kotlin/com/guitartrainer/nativebridge/NativeTuner.kt *Done: lock is one relaxed atomic read once per hop by the worker; a lock change resets the pipeline and publishes Resting; `stop` clears it.*
- [X] T074 [US1] Extend the Kotlin state: `TunerUiState` (`Resting(lockedString)`, `Reading(string, note, octave, cents, inTune, lockedString)`, cents over ±200) and `mapTunerState`, the matching cases in `TunerUiStateTest`, and tap handling in `TunerViewModel` (tapping a chip locks it, tapping the locked chip sends 0), in app/src/main/kotlin/com/guitartrainer/tuner/TunerUiState.kt, TunerViewModel.kt and app/src/test/kotlin/com/guitartrainer/tuner/TunerUiStateTest.kt, per data-model.md `PitchReading.string`, `PitchReading.cents` and the UI state table *Done: 14 JVM tests in TunerUiStateTest pass. The string chips that call `onStringTapped` are part of T035.*
- [ ] T075 [US1] Check Phase 3a on the Redmi 9T: install the debug build, pluck E2 (in tune and about ±20 cents), B3 and E4, confirm string 6 is never shown as B3 and the lock behaves as in quickstart.md section 3; if it is still wrong, keep the evidence (logcat, or a debug recording once T050 exists), adjust the R14 parameters and record the results in specs/001-chromatic-tuner/validation.md. Depends on T071–T074

- [ ] T079 [US1] Improve the precision of the shown cents with the measured noise floor so the disabled test `CalibratedSignals.DISABLED_CentsAreWithinThreeOnNinetyFivePercentOfFramesWithTheMeasuredNoise` passes (SC-004, SC-008): on the calibrated signals the 95th percentile error is 6.8 to 9.5 cents (3 without noise it is under 1, E2 under 3), so the limit is noise, not the estimator. Try longer averaging of a steady note with a fast path for real changes (adaptive smoothing in native/dsp/src/stabilizer.cpp), and a longer analysis window or spectral refinement once the note is steady (native/dsp/src/string_detector.cpp); keep the in-tune rule |cents| <= 3 with no hysteresis (data-model.md `PitchReading.cents`, `PitchReading.inTune`) and the first reading unsmoothed *Partial 2026-12-02: the shown cents are now the average of up to 48 hops with a restart when the reading moves more than 8 cents for 3 hops (native/dsp/src/stabilizer.cpp); on the calibrated signals the 95th percentile error with the measured noise went from 6.8-9.5 to 3.2-8.7 cents (frames at least 400 ms after the onset and above -54 dBFS). Still not 3, so the disabled target test stays disabled; T082 is the next step.*
- [ ] T082 [US1] Reach the 3 cent target with the measured noise by a spectral estimate of the steady note: the error of the current estimator is far above the Cramer-Rao bound for a 250 ms stretch at 15 dB signal to noise (under 0.1 cent), so a better estimator exists. Keep a longer history (8192 samples) in native/dsp/src/tuner_pipeline.cpp, take a Hann-windowed FFT of it in native/dsp/src/string_detector.cpp every few hops once the string has been steady, refine the peaks of the first partials near the lag-based estimate with parabolic interpolation, and combine them weighted by level with a correction for the stiffness of the string; enables `CalibratedSignals.DISABLED_CentsAreWithinThreeOnNinetyFivePercentOfFramesWithTheMeasuredNoise` and the SC-008 steadiness check
- [ ] T080 [US1] Fix the plucks that open no reading when the previous note's tail keeps the gate open (two of six E2 plucks in session 2, rise only about 6 dB against the 9 dB bar; lowering the thresholds doubled the onsets, so a different detector is needed): add an onset detector on the change of the spectrum (spectral flux) or on a rise relative to the decay trend in native/dsp/include/gt/dsp/onset_detector.h, with tests on the calibrated signals played back to back (native/tests/calibrated_signal_test.cpp) and a check on testdata/recordings/session2.wav
- [ ] T081 [US1] Bring the first-reading time tail under the budget: with the measured noise the low E waits up to 57 ms for a confident peak (median 25 ms; other strings 14 to 30 ms), see the disabled test `CalibratedSignals.DISABLED_FirstReadingComesWithin32MillisecondsWithTheMeasuredNoise`; options in research.md R14 (publish at span >= 1.8 lags for the first reading only, a lower clarity bar for the first hop, a smaller hop)

**Checkpoint**: The host suite names the right string for the synthetic phone-microphone model, and on the device the low E string is never shown as B3.

---

## Phase 3: User Story 1 - See which string I played and how far off it is (Priority: P1) 🎯 MVP

**Goal**: A guitarist sees which open string was heard, its note, the cents from the string's target, and the in-tune state in real time, can lock a string, and the display rests
when nothing is played.

**Independent Test**: Install the debug build on the Redmi 9T, grant the microphone, pluck each open string (in tune and detuned, automatic and locked) and run the manual checks in quickstart.md section 3. (Original text follows.) Play open
strings and fretted notes, and run the manual checks in quickstart.md section 3.

### Tests for User Story 1

- [X] T029 [P] [US1] Write JVM unit tests for mapping native reading arrays and engine status to UI states (`NeedsPermission`, `MicUnavailable`, `Resting`, `Reading`) in app/src/test/kotlin/com/guitartrainer/tuner/TunerUiStateTest.kt *Extended by T074.*
- [ ] T030 [P] [US1] Write an instrumented smoke test that launches `MainActivity` with `RECORD_AUDIO` granted and asserts the tuner screen shows the resting state, in app/src/androidTest/kotlin/com/guitartrainer/TunerSmokeTest.kt

### Implementation for User Story 1

- [X] T031 [P] [US1] Implement `TunerUiState` and the mapping from `readLatest`/`status` output, per data-model.md "UI state (Kotlin)" and `PitchReading.state`, in app/src/main/kotlin/com/guitartrainer/tuner/TunerUiState.kt *Extended by T074 (string, lockedString, cents ±200).*
- [X] T032 [P] [US1] Implement microphone permission handling: request with an on-device explanation, denied and permanently-denied states with grant or open-settings actions, revocation while running (FR-001, FR-002), in app/src/main/kotlin/com/guitartrainer/permission/MicPermission.kt
- [X] T033 [P] [US1] Add English and Vietnamese strings for all user-facing text, with note names left untranslated (FR-026), in app/src/main/res/values/strings.xml and app/src/main/res/values-vi/strings.xml
- [X] T034 [US1] Implement `TunerViewModel`: start the engine on `ON_START` and stop it on `ON_STOP` (FR-010), poll `readLatest` once per frame with `withFrameNanos`, poll `status` once per second, and expose `MicUnavailable` on open or reopen failure (FR-011). File: app/src/main/kotlin/com/guitartrainer/tuner/TunerViewModel.kt
- [ ] T035 [US1] Design and implement `TunerScreen` in Compose with the impeccable skill (design direction first, then build): note name and octave, numeric cents and a needle or bar showing flat and sharp, in-tune highlight, resting state, permission and mic-unavailable states (FR-004 to FR-009). File: app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt *Revised 2026-12-02: add the six string chips (string number and note, 48 dp targets, lit when recognised, marked when locked, tap to lock, tap the locked chip or a clear control to return to automatic: FR-028 to FR-030) and the cents number over ±200 with the indicator saturating at ±50 (FR-005); update the surface brief, re-run the finish review and the documenter. Built so far: the strip, the note and cents stamp, resting, permission and microphone states (see DESIGN.md).*
- [X] T036 [US1] Keep the screen on only while the tuner is composed and resumed (FR-027), via a `DisposableEffect` setting `View.keepScreenOn` in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [X] T037 [US1] Wire `MainActivity` to `NativeTuner`, `TunerViewModel`, `MicPermission`, and `TunerScreen`, and remove the placeholder from T010, in app/src/main/kotlin/com/guitartrainer/MainActivity.kt
- [ ] T038 [US1] Run the manual checks in quickstart.md section 3 on the Redmi 9T, including time from launch to first reading ≤ 2 s (SC-009, timed from `am start -W` plus a played note) and 60 s of silence in a room at ≤ 40 dBA (SC-010), and record results in specs/001-chromatic-tuner/validation.md *Revised 2026-12-02: quickstart.md section 3 now includes the E2-not-B3, string-lock and detuned-string checks.*
- [ ] T078 [US1] Close the finish-review items left open on 2026-12-02: recapture the dark-scheme reading states, the permission, permanently-denied and microphone-unavailable panes in both schemes, and large font and landscape (on a device where font scale can be set), send them to the finish reviewer, then re-run the documenter so DESIGN.md matches the shipped code (note stamp 1.06 → 1, 3 dp hairline at full hue, inverse roles); outputs in .impeccable/review/ and DESIGN.md. The in-tune hysteresis question (FR-006) stays a user decision and is not part of this task.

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
- [ ] T042 [US2] Implement `MeasurementLogger`: one row per onset with data-model.md `LatencyRecord.onsetId`, `LatencyRecord.captureNs`, `LatencyRecord.deliverNs`, `LatencyRecord.resultNs`, `LatencyRecord.uiFrameNs` (from `withFrameNanos`), `LatencyRecord.uiSubmitNs` (from `FrameMetrics`), `LatencyRecord.inputPath` (`exclusive` or `shared` only), and `LatencyRecord.midiNote`, header and footer (including xruns and dropped onsets) per contracts/measurement-csv.md, written on a background coroutine to app-specific external storage. File: app/src/main/kotlin/com/guitartrainer/measurement/MeasurementLogger.kt Also write the input preset that was granted (T076).
- [ ] T043 [P] [US2] Show a small "MEASURING" badge only in measurement mode, styled with the impeccable skill to match the tuner screen, in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T044 [P] [US2] Implement tools/latency_summary.py (stdlib only): stage breakdown, p50/p95/max, end-to-end estimate from the display-latency summary of T045 (or a manual `--display-latency-ms` value), PASS/FAIL against app p95 ≤ 45 ms, end-to-end p95 ≤ 100 ms, xruns = 0, and exit codes per contracts/measurement-csv.md
- [ ] T045 [P] [US2] Implement tools/display_latency.sh: during a measurement session, sample `adb shell dumpsys SurfaceFlinger --latency <app layer>` periodically, compute per-frame present delay (actual present − frame ready), and write `display.json` per contracts/measurement-csv.md for tools/latency_summary.py `--display` (FR-017, SC-002, research R8)
- [ ] T046 [P] [US2] Implement tools/soak_meminfo.sh: sample `dumpsys meminfo <appId>` PSS every minute for N minutes and report minute-1 vs minute-N change (SC-007)
- [ ] T047 [US2] Run the latency acceptance (quickstart.md section 5) and soak tests (section 6) on a release build under the constitution's measurement conditions, and record results in specs/001-chromatic-tuner/validation.md
- [ ] T076 [US2] Report the input preset that was actually granted (Unprocessed or VoiceRecognition) from native/engine/audio_input.cpp through `status` and into the measurement CSV header (contracts/measurement-csv.md), so a high-pass preset on a device is visible in results

**Checkpoint**: Latency and stability budgets are measured on the reference device.

---

## Phase 5: User Story 3 - Record reference audio through the app's own input path (Priority: P3)

**Goal**: A developer records raw input to float WAV from a debug build; release builds cannot
record.

**Independent Test**: Record, pull, and open a WAV on the host; confirm sample rate and length.
Confirm the release APK has no recording code (T053).

### Tests for User Story 3

- [X] T048 [P] [US3] Write host tests for WAV float write/read round-trip (format tag 3, 32-bit, mono, header sizes after finalize) in native/tests/wav_io_test.cpp *Done: 5 tests in native/tests/wav_io_test.cpp.*

### Implementation for User Story 3

- [X] T049 [P] [US3] Implement header-only WAV float reader and writer (shared with gt_eval) in native/common/include/gt/common/wav_io.h, per contracts/recording-format.md *Done: native/common/include/gt/common/wav_io.h (fmt chunk of 16 bytes, no fact chunk).*
- [X] T050 [US3] Implement the recorder (preallocated block queue fed by the analysis thread, writer thread flushing to file, RAII file close), compiled only when `GT_ENABLE_RECORDING` is on, in native/engine/recorder.h and native/engine/recorder.cpp (data-model.md "Threading, ownership, and lifetimes", debug recording row) *Done in a simpler form: one preallocated buffer of two minutes filled by the analysis thread (no block queue and no writer thread), saved as a WAV when the app leaves the foreground. A longer recording needs the queue. The sidecar of T051 and the controls of T052 are still open; until then the debug activity records by itself (marked TEMP-DIAG in MainActivity.kt and TunerViewModel.kt, to be removed with T052).*
- [ ] T051 [US3] Add JNI `startRecording`/`stopRecording` and write the JSON sidecar (format `gt-recording/1`) holding data-model.md `ReferenceRecording.sampleRate`, `ReferenceRecording.channels`, `ReferenceRecording.started`, and `ReferenceRecording.inputPath` (FR-019) under `#if GT_ENABLE_RECORDING` in native/engine/jni_bridge.cpp and native/engine/recorder.cpp
- [ ] T052 [US3] Add debug-only Record/Stop controls, designed with the impeccable skill, and their Kotlin wrapper in app/src/debug/kotlin/com/guitartrainer/debugtools/RecordingControls.kt. Expose them through a `DebugSlot` composable defined once per build type, never in `main` (a class in both `main` and `debug` fails the debug build with a duplicate class): the real one in app/src/debug/kotlin/com/guitartrainer/debugtools/DebugSlot.kt and a no-op in app/src/release/kotlin/com/guitartrainer/debugtools/DebugSlot.kt. Place the slot in app/src/main/kotlin/com/guitartrainer/tuner/TunerScreen.kt
- [ ] T053 [US3] Add tools/check_release.sh: build the release APK, then fail if the merged manifest contains `INTERNET` or if `libgtnative.so` exports recording symbols (FR-020, Principle I)
- [ ] T054 Record the FR-025 dataset (six open strings × six plucks: two in tune, two about 20 cents flat, two about 20 cents sharp; plus fast re-plucks, a strum and silence for the failure analysis of research.md R14), pull it into testdata/recordings/, and write labels in testdata/labels/*.labels.json per contracts/recording-format.md with data-model.md `RecordingLabel.note` (E2, A2, D3, G3, B3 or E4), `RecordingLabel.string` matching it, `RecordingLabel.fret` (always 0), `RecordingLabel.detune_cents`, and `RecordingLabel.sustainStartSec` < `RecordingLabel.sustainEndSec` inside each segment *Partial 2026-12-02: testdata/recordings/session2.wav with 28 labelled plucks (E2, A2, D3, G3, B3) in testdata/labels/session2.labels.json. Missing: E4 (cut off at 120 s), two E2 plucks without a reading, and the real detune values. Not a complete FR-025 dataset.*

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

- [ ] T056 [P] [US4] Implement the label loader for `gt-labels/1`, rejecting files where data-model.md `RecordingLabel.note` is not one of E2, A2, D3, G3, B3, E4, where `RecordingLabel.string` does not match `RecordingLabel.note`, where `RecordingLabel.fret` is not 0, or where `RecordingLabel.startSec` ≤ `RecordingLabel.sustainStartSec` < `RecordingLabel.sustainEndSec` does not hold, in native/tools/gt_eval/labels.h and native/tools/gt_eval/labels.cpp
- [ ] T057 [US4] Implement the evaluator: run `TunerPipeline` over each WAV in automatic mode and with each labelled string locked, compare frames in sustain spans, compute data-model.md `AccuracyReport` metrics (correct-string rate and ±3-cent rate for SC-004, harmonic-error rate for SC-005, locked and other-string rates for SC-012) and FR-025 coverage (6 strings × 6 plucks), in native/tools/gt_eval/evaluator.h and native/tools/gt_eval/evaluator.cpp
- [ ] T058 [US4] Implement the `gt_eval` CLI (`--synthetic`, `--labels`, `--recordings`, `--lock auto|1..6|each`, `--report`; printed PASS/FAIL per criterion; exit codes per contracts/recording-format.md) in native/tools/gt_eval/main.cpp
- [ ] T059 [US4] Register a ctest that runs `gt_eval` on testdata/ and reports skipped (not failed) when recordings are absent, in native/tests/CMakeLists.txt Covers SC-003 to SC-005 and SC-012.
- [ ] T060 [US4] Run `gt_eval` on the dataset from T054 and tune the R14 parameters (c thresholds 0.90/0.85, ρ thresholds 0.03/0.01, span rule) and the gate and clarity constants in native/dsp/src/ if needed, keeping T072 green; record results in specs/001-chromatic-tuner/validation.md
- [ ] T077 [US4] Add per-string first-reading latency (p50 and p95, from the onset frame to the first published reading) to the `gt_eval` report, in native/tools/gt_eval/evaluator.cpp and main.cpp, because research.md R14 makes E2, B3 and E4 tight against the 45 ms budget

**Checkpoint**: SC-003 to SC-005 and SC-012 are evaluated and reproducible on the host.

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
- **Phase 3a (open-string detection)**: depends on Foundational. T065 and T066 in parallel; T067 (red test) before T068; T069 and T070 after T068; T071 after T068–T070; T072 after T071; T073 after T071; T074 after T073; T075 after T071–T074.
- **US1 (Phase 3)**: depends on Foundational; it cannot close (T035, T038, T078) until Phase 3a passes (T075).
- **US2 (Phase 4)**: depends on Foundational. T041–T043 touch files from US1 (MainActivity,
  TunerScreen), so in practice it follows US1.
- **US3 (Phase 5)**: depends on Foundational. T052 adds a slot to the tuner screen, so it follows
  US1 in practice. T054 needs a working tuner build to record.
- **US4 (Phase 6)**: depends on Foundational for T055–T059 and on Phase 3a for the pipeline it evaluates (T077 also needs T071). T060 needs the dataset from T054.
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
- Phase 3a: T065, T066 in parallel; then T069 and T070 in parallel after T068.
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
3. Phase 3a (open-string detection, string lock), then Phase 3 US1. **Stop and validate** with quickstart.md section 3, in particular the E2-not-B3 and string-lock checks.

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
