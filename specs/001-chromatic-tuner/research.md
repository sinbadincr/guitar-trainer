# Research: Chromatic Guitar Tuner

Phase 0 output for [plan.md](plan.md). Each entry records the decision, why, and what else was
considered.

## R1. Audio input API

- **Decision**: Oboe (Google's C++ audio library over AAudio/OpenSL ES), consumed as a prefab AAR
  pinned in the version catalog. Stream: input, `PerformanceMode::LowLatency`,
  `SharingMode::Exclusive`, 48000 Hz, mono, float, `InputPreset::Unprocessed` (fall back to
  `VoiceRecognition` if Unprocessed is not supported), data callback.
- **Rationale**: Matches the configuration validated with OboeTester on the reference device
  (`docs/device-baseline.md`). Oboe handles the Exclusive → Shared fallback, stream disconnects
  (headset plugged, mic taken by another app), and exposes `getTimestamp()` and
  `getXRunCount()`, which measurement needs. The Unprocessed preset disables AGC and noise
  suppression that would distort pitch and level.
- **Alternatives**: Raw AAudio (no fallback/disconnect helpers; more code for the same result);
  Java `AudioRecord` (crosses the JNI boundary per buffer, violating Principle III).

## R2. Pitch detection algorithm

- **Decision**: McLeod Pitch Method (MPM): normalized square difference function (NSDF) computed
  through FFT-based autocorrelation, key-maximum peak picking with threshold k = 0.93, parabolic
  interpolation of the chosen peak. Clarity (NSDF peak height, 0..1) is the confidence value.
- **Rationale**: MPM is accurate for monophonic string instruments, resists octave errors better
  than plain autocorrelation (key-maximum rule), and gives a natural confidence measure. The
  FFT-based autocorrelation produces the windowed frame and FFT that later slices reuse for
  spectral features (Principle V).
- **Alternatives**: YIN (similar accuracy, time-domain cumulative difference; cost O(N·L) unless
  also done via FFT, no clear advantage); harmonic product spectrum (poor resolution at low
  notes without very long windows); ML pitch models such as CREPE (out of scope for this slice,
  too heavy for the budget).
- **Risk**: at the top of the range (E6, period ≈ 36 samples) 1 cent ≈ 0.02 samples of lag, at
  the edge of what parabolic interpolation achieves. SC-003 tests every semitone up to E6. If the
  top octave fails, refine high notes with a frequency-domain estimate around the detected
  harmonic (decided only if tests show the need).

## R3. Analysis window, hop, and progressive detection

- **Decision**: Analysis buffer of 1200 samples (25 ms) at 48 kHz, FFT size 2048 (zero padded
  for linear autocorrelation), hop 256 samples (5.33 ms). After an onset, detection runs on the
  post-onset samples only, and a reading is published as soon as the post-onset span holds at
  least two periods of the detected pitch and clarity passes the threshold. High notes therefore
  resolve in about 5–10 ms; E2 (period 12.1 ms) needs the full 25 ms.
- **Rationale**: Two periods of E2 plus margin is the minimum for a reliable MPM estimate, and
  25 ms is exactly the analysis-window share of the app-controlled budget
  (`docs/device-baseline.md`). A 256-sample hop keeps hop-alignment delay ≤ 5.3 ms. Progressive
  detection keeps p95 latency well below the worst case for most of the fretboard.
- **Alternatives**: 2048-sample window (42.7 ms, over budget); fixed short window (fails E2–A2);
  multi-resolution filter bank (more complex, not needed yet).

## R4. FFT library

- **Decision**: PFFFT (BSD-style license, single C file, NEON on ARM, SSE on x86), vendored
  under `native/third_party/pffft/` at a pinned commit.
- **Rationale**: Small, fast on the reference SoC (Cortex-A73/A53 with NEON), supports size 2048,
  builds identically on host and device (Principle VI). Vendoring keeps builds reproducible and
  offline.
- **Alternatives**: KissFFT (simpler, slower, no SIMD); pocketfft (header-only C++, slower on
  NEON); FFTW (GPL, heavy for Android).

## R5. Threading and hand-off

- **Decision**:
  - **Audio thread** (Oboe callback): copies samples into a single-producer/single-consumer
    lock-free ring buffer (capacity 8192 samples, preallocated), records the frame position and
    the callback's monotonic time, and calls `sem_post` on a POSIX semaphore when at least one
    hop is available. Nothing else.
  - **Analysis thread** (native `std::thread`, raised priority via `setpriority`): waits on the
    semaphore, drains hops, runs gate → onset → MPM → note mapping → stabilizer, and publishes
    the latest `PitchReading` through a seqlock (single writer, wait-free readers with retry).
  - **UI thread** (Kotlin): once per display frame (`withFrameNanos`), calls one JNI function
    that copies the latest reading into a preallocated primitive array. No allocation per frame.
- **Rationale**: Keeps the callback minimal and deterministic (Principle II: no allocation, no
  locks, no JNI). `sem_post` never blocks the poster. The analysis thread is the pattern later
  slices use for heavier work (chroma, ML). The seqlock gives the UI a coherent snapshot without
  locks (Principle VIII). Crossing the boundary once per display frame, not per audio buffer,
  satisfies Principle III.
- **Alternatives**: DSP inside the callback (lower wake-up delay but couples DSP cost to callback
  deadline and does not scale to later slices); `std::condition_variable` notify from the
  callback (may take a mutex internally); Kotlin callbacks from native per reading (JNI attach on
  the analysis thread, more boundary traffic).

## R6. Gating, onset, stability, and resting state

- **Decision**:
  - Level gate on hop RMS with hysteresis: opens at −50 dBFS, closes at −56 dBFS (tunable
    constants, calibrated with recordings).
  - Onset: gate opening, or a rise of ≥ 9 dB in hop RMS against the previous 20 ms while open
    (re-pluck). Each onset gets an increasing `onsetId`.
  - Confidence: clarity ≥ 0.90 to show a reading, ≥ 0.80 to keep showing it.
  - Note change while sounding requires 2 consecutive hops agreeing on the new note, except right
    after an onset.
  - Display stabilizer: the first reading after an onset is published unsmoothed (latency); after
    that, cents are the median of the last 5 hops (~27 ms).
  - Resting: if confidence or level stays below the keep thresholds for 300 ms, the state becomes
    Resting (FR-008 requires ≤ 1 s).
  - Range: readings outside 82.41–1318.51 Hz (with a ±50 cent margin for E2 flat / E6 sharp) are
    treated as no reading.
- **Rationale**: Hysteresis on level and confidence prevents flicker (FR-007, SC-010); the
  unsmoothed first reading keeps latency low while the median keeps the needle steady (SC-008).
- **Alternatives**: EMA smoothing (adds lag to every reading); fixed hold time without hysteresis
  (flickers at the threshold).

## R7. Note naming and cents

- **Decision**: `m = 69 + 12·log2(f / 440)`; nearest note `n = floor(m + 0.5)` (ties go to the
  higher note, per spec edge case); `cents = 100·(m − n)` in [−50, +50); names use sharps;
  octave = `floor(n / 12) − 1`. In-tune when `|cents| ≤ 3`.
- **Rationale**: Standard 12-TET with A4 = 440 Hz and scientific pitch notation (FR-004, FR-006).

## R8. Latency instrumentation and clocks

- **Decision**: All timestamps use `CLOCK_MONOTONIC` (equal to Kotlin `System.nanoTime()` on
  Android). Per onset the measurement record holds:
  1. `captureNs`: capture time of the onset sample, from Oboe `getTimestamp()` (frame position ↔
     time) extrapolated to the onset frame index.
  2. `deliverNs`: monotonic time of the callback that delivered the onset sample.
  3. `resultNs`: when the analysis thread published the first reading for the onset.
  4. `uiFrameNs`: the frame time (`withFrameNanos`) at which the UI first consumed that reading.
  5. `uiSubmitNs`: end of that frame's work, from `FrameMetrics` (intended vsync + total
     duration).
  Kotlin writes one CSV line per onset (it owns the UI stamps) on a background coroutine to
  app-specific external storage. Display present delay is collected best-effort on the host with
  `adb shell dumpsys SurfaceFlinger --latency <layer>` during the session.
- **Start point of the app-controlled budget**: delivery (`deliverNs`), not capture. Capture →
  delivery is the device's input latency (~22 ms on the reference device), reported separately
  and used in the end-to-end estimate. Fixed in constitution v2.0.1 and spec SC-001/FR-013 after
  this was found during planning.

## R9. Developer-only triggers

- **Decision**:
  - Measurement mode: launch with an intent extra,
    `adb shell am start -n <appId>/.MainActivity --ez gt.measure true`. Available in all build
    types, invisible in the UI except a small "MEASURING" badge.
  - Recording: debug build only. A debug source set adds Record/Stop controls to the tuner screen.
    Release builds contain no recording code path (FR-020).
- **Rationale**: Measurement must run on release-like builds (constitution); an intent extra
  needs no UI and is not discoverable by normal users. Recording is interactive (start/stop while
  playing), so on-screen controls are simpler than adb commands.
- **Alternatives**: hidden gesture (discoverable by accident); separate measurement app (extra
  project, different code path).

## R10. File formats and storage

- **Decision**: Files go to app-specific external storage
  (`/sdcard/Android/data/<appId>/files/`), which `adb pull` reads without root and which needs no
  storage permission. Measurements: CSV with a header comment block. Recordings: 32-bit float
  mono WAV (IEEE float, format tag 3) plus a JSON sidecar. Labels: JSON written on the host. See
  `contracts/`.
- **Rationale**: Float WAV preserves the exact samples the tuner sees; JSON/CSV are easy to read
  with standard tools.

## R11. Build, toolchain, and version pinning

- **Decision**:
  - Gradle wrapper; versions in `gradle/libs.versions.toml` (AGP, Kotlin, Compose BOM, Oboe,
    AndroidX). `compileSdk`/`targetSdk` = latest stable platform available via `sdkmanager` at
    scaffold time; `minSdk` = 29.
  - `ndkVersion` = latest NDK LTS release available via `sdkmanager` at scaffold time (r27 or
    newer); CMake = latest `cmake;<ver>` package from `sdkmanager` (≥ 3.28), pinned in
    `externalNativeBuild.cmake.version`.
  - Host tests use **the same CMake binary from the SDK** (`$ANDROID_HOME/cmake/<ver>/bin/cmake`),
    satisfying "same major/minor" in the constitution by construction.
  - C++20, `-Wall -Wextra -Werror` on project code; ABIs: `arm64-v8a` (reference device) and
    `armeabi-v7a` (older budget phones); host x86_64 for tests.
  - JDK: 21 (installed in the VM; supported by current AGP).
  - The exact version numbers are fixed in the first scaffold task and recorded in the version
    catalog; the plan does not guess them.
- **Rationale**: Constitution, Development Environment: CLI-only, pinned toolchain.

## R12. Testing

- **Decision**:
  - Host: GoogleTest (fetched by CMake `FetchContent` from a release URL pinned with SHA-256),
    test-only dependency. Suites: ring buffer and seqlock (incl. a two-thread stress test), note
    mapping, gate/onset/stabilizer state machine, MPM on synthesized tones (every semitone E2–E6
    at 0, ±10, ±25 cents; pure sine and harmonic-rich tones; added noise), dataset evaluation.
  - `gt_eval` host CLI: runs the same DSP pipeline over WAV + label files and prints/returns
    per-criterion pass/fail (FR-023, FR-024). Dataset tests are skipped (not failed) when the
    recordings are absent, since WAV files are not in git.
  - Kotlin: JVM unit tests for the reading-to-UI-state mapping; one instrumented smoke test that
    launches the activity with permission granted.
  - Device acceptance: scripted in `quickstart.md` (latency, xrun soak, memory soak).
- **Rationale**: Principle VI (offline, host-runnable), Development Workflow gates.

## R13. Localization, screen-on, lifecycle

- **Decision**: `values/strings.xml` (English) and `values-vi/strings.xml` (Vietnamese); note
  names are not translated (FR-026). Screen-on via `Modifier.keepScreenOn()`-equivalent
  (`View.keepScreenOn` from a Compose `DisposableEffect`) only while the tuner is composed and
  resumed (FR-027). Audio stream opened on `ON_START`, closed on `ON_STOP` (FR-010). Manifest
  declares only `RECORD_AUDIO`; `INTERNET` is explicitly removed with `tools:node="remove"` in
  case a dependency merges it (Principle I).
