# Research: Guitar Tuner (open strings)

Phase 0 output for [plan.md](plan.md). Each entry records the decision, why, and what else was
considered.

> **Revision 2026-12-02.** The spec now covers the six open strings only, with automatic string
> choice and tap-to-lock (FR-003/004/005/007, FR-028 to FR-030, SC-012). On-device logs showed the
> low E string read as B3 (its third harmonic). **R14 is new and governs pitch decisions; where R2,
> R3, R6 or R7 below conflict with R14, R14 wins.** The notes marked "Revised" in those entries
> say what changed. Decision IDs are unchanged.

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
- **Revised (R14)**: the FFT autocorrelation and NSDF stay (they are the shared `SpectralFrame`
  work). The key-maximum peak picking and the parabolic interpolation of the first qualifying peak
  are replaced by a search per open string; see R14.
- **Risk (original, chromatic scope)**: at the top of the range (E6, period ≈ 36 samples) 1 cent ≈ 0.02 samples of lag, at
  the edge of what parabolic interpolation achieves. SC-003 tests every semitone up to E6. If the
  top octave fails, refine high notes with a frequency-domain estimate around the detected
  harmonic (decided only if tests show the need).

## R3. Analysis window, hop, and progressive detection

- **Decision (original)**: Analysis buffer of 1200 samples (25 ms) at 48 kHz, FFT size 2048 (zero padded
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
- **Revised (R14)**: the window grows to 1320 samples (27.5 ms) so that the ±200 cent window of
  E2 (lag up to 654, two periods = 1308) fits; the 2048 FFT still gives an exact linear
  autocorrelation up to lag 728. A reading is published for a string only once the span holds
  two periods of every hypothesis that string could be hiding (R14 step 4), which for E2, B3 and
  E4 is about 1170 to 1310 samples.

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
- **Revised (R14)**: the stabilizer keys on the string, not the MIDI note; the range check becomes
  the six string windows; a switch to a string harmonically related to the current one is blocked
  within an onset, and a switch to an unrelated string needs 3 agreeing hops. The in-tune rule
  (|cents| ≤ 3) and the 300 ms rest time are unchanged.

## R7. Note naming and cents

- **Decision**: `m = 69 + 12·log2(f / 440)`; nearest note `n = floor(m + 0.5)` (ties go to the
  higher note, per spec edge case); `cents = 100·(m − n)` in [−50, +50); names use sharps;
  octave = `floor(n / 12) − 1`. In-tune when `|cents| ≤ 3`.
- **Rationale**: Standard 12-TET with A4 = 440 Hz and scientific pitch notation (FR-004, FR-006).
- **Revised (R14)**: cents are now measured from the recognised open string's target frequency
  (`100·log2(f / f_target)·12`), over the whole ±200 cent window; names and octaves come from the
  string table (E2 A2 D3 G3 B3 E4). Rounding to the nearest semitone is no longer used for the
  display. The in-tune zone is still ±3 cents.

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

## R12 addendum. Testing the real failure (R14)

- **Decision**: add a plucked-string synthesizer to `native/tests/support/tone_generator.h`:
  partials k = 1..16 at `k·f0·sqrt(1 + B·k²)` (stiffness B = 1e-4 for E2 and A2, 3e-5 for the
  others), amplitudes proportional to `|sin(π·k·p)| / k²` with pluck position p = 0.13, per-partial
  decay `τ_k = 3 s / (1 + 0.02·k²)`, a +20 cent attack glide decaying with τ = 80 ms, a 3 ms noise
  burst at the attack, and a phone-microphone model (4th-order Butterworth high-pass near 180 Hz,
  about −27 dB at 82 Hz) with a variant that removes the fundamental entirely. A re-pluck variant
  damps partials 1, 2, 4 and 5 for the 100 ms before the second attack.
- **First step**: a red test showing that the pre-R14 pipeline reads B3 or C4 on this signal. The
  earlier synthetic tests (strong fundamental) pass and did not reproduce the failure.
- **Assertions** (all six strings at ±{0, 10, 25, 50, 100, 190} cents, auto mode): no published
  reading names a wrong string, including the first one; cents error ≤ 1 on sustained frames after
  150 ms; first reading time within the R14 span rule plus one hop; rest within 1 s of a mute with
  no string change during the fade; a real B3 or E4 (with and without the high-pass) is never read
  as E2 or A2; locked mode follows the R14 matrix; damped back-to-back re-plucks never show B3.
- **Real recordings still required**: all six strings in tune and at ±10/25/50/100/200 cents,
  pick and finger, bridge and neck position, fast re-plucks, strums, silence; two phones if
  possible. They feed SC-004, SC-005, SC-012 and give the measured microphone response used to
  fit the synthetic filter.

## R14. Open-string detection (added 2026-12-02)

- **Context (evidence)**: on the reference device, about 70 plucks of the open low E string
  (log summarised in the session notes) were read first as B3 or C4 (246 to 260 Hz, three times
  the E2 fundamental), usually settled on E2 (82.0 to 82.8 Hz, clarity about 0.93) after several
  hops, flipped back to about 250 Hz 60 to 150 ms before the next onset in many plucks, and in
  17 short re-plucks never reached E2. Two separate causes: (a) the structural attack problem:
  `maxLag = n/2` hides lag 582 (E2) until the span reaches 1164 samples, so the first hops can
  only see a harmonic; (b) the tail problem: the phone microphone suppresses the E2 fundamental,
  the harmonics dominate, and MPM's first-peak-above-0.93 rule prefers the shorter period.
  Other observations: the first E2 readings are about +20 cents (attack pitch glide, real), the
  harmonic readings are 1 to 3 percent sharp of 3·f0 (interpolation bias on neighbouring
  partials), E2 jitters by about ±10 cents within one pluck (relevant to SC-008), and the current
  1200-sample window cannot see E2 flatter than −51 cents. These readings are the advisor's
  analysis of the log and are confirmed only by synthetic reproduction and real recordings (R12
  addendum).
- **Decision (auto mode)**:
  1. Window 1320 samples, FFT 2048 (unchanged); exact autocorrelation to lag 728.
  2. Per string, search only its lag window `48000/f_s · 2^(±200/1200)`:
     E2 519–654, A2 389–490, D3 291–367, G3 218–275, B3 173–218, E4 130–163. A string is visible
     when the span holds two periods of its longest lag. Take the highest interpolated NSDF peak
     `c_s` per visible string; the candidate is the string with the highest `c_s ≥ 0.90`.
  3. Sub-harmonic check: for m = 2..5, if `f_s/m` lies inside a lower string's window L (B3 and E2
     via m = 3, E4 and E2 via m = 4, E4 and A2 via m = 3, and the octave edges), wait until the
     span covers `2·m·ℓ_s`, then choose L when `c_L ≥ 0.85` and the share of harmonic energy not
     divisible by m, `ρ_m`, is at least 0.03 (about −15 dB). `ρ_m` is read from the shared FFT:
     the maximum `|X|²` within ±1 bin of `k·f/m` for k = 1..8, k not a multiple of m, divided by
     all harmonic energy. A real B3 has nothing at 82, 165, 330 or 412 Hz; a phone-microphone E2
     has strong 2nd, 4th and 5th partials even with a −30 dB fundamental.
  4. Cents are taken from the lag of the chosen string, never from a harmonic divided by m.
  5. Cost per hop is under 5 µs (six window scans, 24 bin reads). If SC-008 fails on recordings, the
     second step is a longer post-reading span (2400 samples, FFT 4096), about 60 to 150 µs per
     hop (3 percent of one core at most).
- **Decision (locked mode)**: search only the locked string's window and take the highest peak
  there. Accept when `c ≥ 0.90` and either the auto decision equals the locked string, or the
  sound is a harmonic `m·f_lock` with `ρ_m ≥ 0.01` (looser). Locked E2 plus an E2 pluck always
  reads E2; locked E2 plus a real B3 gives no reading (ρ_3 about 0); locked B3 plus an E2 pluck
  gives no reading (auto picks E2).
- **Decision (progressive detection and latency)**: nothing is published for a string until its
  own two-period span and the spans of all its sub-harmonic hypotheses are reached (E2 1164 to
  1308 samples; B3 and E4 about 1166 because of the E2 check; A2, D3 and G3 as before). The state
  stays "awaiting first" with no provisional string shown. For 64 ms after an onset the pipeline
  evaluates every 128 samples instead of 256, halving the alignment wait (2.7 ms at most).
  Estimated app-controlled time for E2, B3 and E4: 24.3 ms of audio, minus the post-attack audio
  already in the onset burst, plus up to 2.7 ms alignment, 0.5 ms compute and up to 16.7 ms to the
  next frame: about 30 ms typical and 44 ms worst case, which is tight against the 45 ms p95
  budget. `gt_eval` therefore reports p95 per string. If the budget is exceeded, publish at span
  `≥ 1.8·ℓ` for the first reading only.
- **Decision (stabilizer)**: see the revised R6. Within one onset, a switch to a string that is
  harmonically related to the current one (ratio m or 1/m, m = 2..5, within ±35 cents) is treated
  as not confident, which removes the tail flips to B3. Ties at touching window edges go to the
  lower string, with a 15 cent hysteresis band while a reading is shown. The ±3 cent in-tune rule
  has no hysteresis, as FR-006 states.
- **Rationale**: the known string pitches turn an open-ended pitch problem into a six-way decision
  where the only hard confusions (E2/B3, E2/E4, A2/E4, octave edges) can be settled by whether
  non-harmonic partials of the lower string exist. It reuses the existing FFT and NSDF (Principle V)
  and stays testable offline (Principle VI).
- **Alternatives**: raising MPM's key-maximum threshold to about 0.97 (a one-constant experiment,
  but it trades one error for another on other strings and does not fix the structural attack
  problem); harmonic-product or comb summation over the whole spectrum (poor resolution at
  80 Hz with a 27 ms window); locking only (rejected: the user asked for automatic detection with
  lock as the escape hatch); a learned classifier (out of scope for this slice).
- **Simplest fallback** if the sub-harmonic energy test fails on real data: decide the string
  once per onset at span ≥ 1308 using "longest-lag string whose `c` is at least 0.93 of the maximum
  wins", gated by `ρ_3` and `ρ_4` ≥ 0.03; freeze the string for the whole onset and update only the
  cents. A real B3 or E4 that is still misread is then handled by the user locking the string.
- **Risks**: `ρ` thresholds too low or too high (the tail of an E2 may be nearly a pure third
  harmonic; the within-onset harmonic block covers it); latency close to the budget for E2, B3 and
  E4; E2 precision (±10 cents jitter) needs the long sustained window; check which input preset
  the device actually grants (the VoiceRecognition fallback adds a high-pass filter) and report it
  in `status`.

### R14 as built (2026-12-02, host-tested on the synthetic microphone model)

What changed from the decision above while building and measuring it. Numbers are from the
synthetic plucked-string model (R12 addendum) and must be confirmed on real recordings.

- **Choosing the string**: candidates are the strings whose NSDF peak is at least 0.90; among those
  within 0.10 of the highest peak the shortest lag (the highest string) is taken first, because every
  periodic sound has peaks of nearly equal height at multiples of its period. A lower string wins
  only through the harmonic check below.
- **Harmonic check (m = 2..5)**: a lower string is chosen when its peak is at least 0.85 and the
  share of harmonic energy at partials that are not multiples of m is at least **0.025**. Measured:
  a real B3, E4, D3 or G3 gives at most 0.0014 in the usual case (0.017 in one extreme case, D3 at
  +190 cents), a low E under a strong 249 Hz resonance gives 0.042 to 0.068. The spectrum is Hann
  windowed, one nearest bin per partial; a ±1 bin search or a rectangular window raised the false
  readings of real strings to 4 to 7 percent.
- **Why the check waits for the full window**: a Hann window of L samples resolves partials about
  2·48000/L Hz apart; the partials of E2 are 82 Hz apart, so below about 1300 samples the test
  confuses neighbours. B3, E4 and E2 therefore publish no earlier than a 1300 sample span (27 ms);
  measured first reading after the note start: E2 25 ms, B3 and E4 30 ms, A2 19 ms, D3 and G3 14 ms.
- **Hypothesis window**: a string is treated as a possible harmonic of a lower string only when
  the implied lower pitch is within ±130 cents of that string, so D3 and G3 (whose halves land at the
  edge of the E2 and A2 windows) are not delayed. Known limit: a string far from its target with a
  resonance on one of its partials can still be named as a higher string.
- **Not a string**: a clear NSDF peak (≥ 0.85) at a lag shorter than E4's shortest lag, or at a
  sub-multiple of the chosen lag that belongs to no string window, rejects the result. Without it a
  400 Hz or 2 kHz tone was named as a string (it repeats at the lags of G3, D3 and A2).
- **Dropped**: the NSDF-gain criterion (lower peak higher than the upper one by 0.03) was removed
  because the narrower peak of a short lag is under-estimated by parabolic interpolation, which made
  real E4 and B3 look like lower strings.
- **Stabilizer**: the harmonic block applies only after the first 20 hops (about 107 ms) of an
  onset, because pick noise ringing a body resonance spoils some first readings (E4 read as E2) and
  they must be correctable; the tail flips the block exists for happen later.
- **Cents**: stiff-string partials pull the NSDF period about 1.7 cents sharp on the model; tests
  allow ±2 cents there and ±1 on clean tones. A spectral refinement is the next step if real
  recordings need it (SC-003, SC-008).
- **Deferred**: evaluating every 128 samples for 64 ms after an onset. The worker receives whole
  256-sample hops, so a prefix evaluation of an arrived hop gains no latency; a smaller hop would,
  and is the option if T077 shows the budget exceeded.

### R14 first real-device evidence (2026-12-02)

Two debug recordings through the app's own input path (the recorder of T050): session 1 (120 s,
free playing, 212 onsets) and session 2 (120 s, protocol order E2, A2, D3, G3, B3, E4, six plucks per
string; the E4 plucks were cut off because the buffer held two minutes). Input level: noise floor
about -65 dBFS, plucks about -42 to -50 dBFS (RMS per 256 hop), sample peak 0.04 to 0.05.

- **Real E2 does not look like the synthetic resonance model.** On the full 1320-sample window at
  0.12 s after the onset, the real E2 peak is 0.89 to 0.96 and there is no peak at the B3 lag at all
  (the synthetic model had E2 at 1.0 and B3 at 0.94). The B3-for-E2 confusion seen in the first log
  therefore comes from the short windows right after the attack, not from a persistent third
  harmonic. The resonance model remains a stress test, not a description of the device.
- **E2 clarity sits on the old 0.90 bar:** one of four real E2 windows measured 0.887 and was
  rejected. Lowering `kMinClarity` to 0.85 raised the E2 reading time on session 2 from 371 to 578 hops
  (and found the missed plucks) while changing the string inside a pluck 1 or 2 times out of 40.
- **Harmonic energy on real strings is not as small as on the model:** real D3 plucks gave up to
  0.022 for the E2 hypothesis (m = 2), real B3 plucks 0.002 to 0.009 for m = 3 (0.15 on one very
  quiet event), against 0.0014 on the model. The threshold was raised from 0.025 to 0.03 (the model's
  low E gives 0.042 to 0.068, but real E2 did not need the test).
- **Plucks without a reading:** two of six E2 plucks (and a few quiet B3 and D3 events) opened no
  reading. In those the previous note's tail kept the gate open (between -56 and -50 dBFS) and the new
  pluck rose only about 6 dB, below the 9 dB onset bar. Lowering the gate to -54/-60 and the rise
  to 6 dB doubled the number of onsets (37 to 62 on session 2), so it was not adopted; a better onset
  detector (spectral flux) is the open item.
- **Labelled plucks (28 aligned in session 2, testdata/labels/session2.labels.json):** the tuner
  named the labelled string on every published frame more than 100 ms after the onset (this is
  partly circular, because the alignment used the tuner's own dominant string); the measured cents of
  the "20 cents flat/sharp" plucks were -93 to +75 cents, so the real detune is unknown.
- **Built values after this check:** clarity bar 0.85, harmonic energy 0.03, everything else as in
  "R14 as built".

### R12 addendum 2. The calibrated standard signal (2026-12-02)

`measuredPluckSpec` in `native/tests/support/tone_generator.h` replaces the resonance stress model as
the main synthetic signal. It uses what the device measured on labelled plucks of session 2:
partial levels 1 to 10 per string in dB relative to the strongest partial (including the microphone's
response), the decay in dB per second, the RMS level 0.15 to 0.35 s after the attack (E2 -51, A2 -44.5,
D3 -47, G3 -46, B3 -47 dBFS), the noise floor (-62 dBFS RMS, white plus a low-frequency part) and a slow
beating of the partials; E4 reuses the G3 numbers (not recorded). The exact string and cents are known.

- **What the measurement showed about E2**: its fundamental is 18 dB below the strongest partials, which
  are the 2nd (165 Hz) and 4th (330 Hz); the 3rd is only 10 dB down. So the neighbours to fear are D3
  and E4, more than B3.
- **Calibration check**: NSDF peak height of the played string on the synthetic signal, full window,
  0.12 s after the attack: E2 0.94, A2 0.99, D3 0.98, G3 0.98, B3 0.98, E4 0.98, against 0.89 to 0.96 (E2),
  0.93 to 0.99 (A2, D3), 0.95 to 0.99 (G3) and 0.97 to 1.0 (B3) on the device. A pitch wobble was tried and
  did not move the peak; the per-string level (signal to noise) does.
- **Result with the current pipeline (20 random detunes of up to 100 cents per string, automatic and locked)**:
  no string named wrongly, no pluck without a reading, no string change; the first reading comes after
  a median of 14 ms (G3) to 30 ms (E2, B3, E4), with a tail of 57 ms on the low E. The cents error at 400 ms
  and later is 0.3 to 2.6 cents at the 95th percentile **without noise** and 6.8 to 9.5 cents **with the
  measured noise**: the error is limited by the noise floor, so SC-004 (95 percent within 3 cents) and
  SC-008 (variation within 1 cent) are not met yet. These are the disabled tests and T079 to T081.
- **What the model does not cover**: strums, sympathetic strings, onsets on a decaying tail, a string
  played with the finger or at another position. Real recordings stay necessary for those.

### R6 as built after the calibrated signals (T079, 2026-12-02)

- **Shown cents**: the average of up to 48 hops (about 0.25 s of steady note), unsmoothed for the first
  reading after an onset or a string change, restarting from the latest hops when the reading stays more
  than 8 cents from the average for 3 hops in a row (a peg being turned). It replaces the median of 5.
  A trimmed mean was tried and was no better than the plain mean.
- **Effect on the calibrated signals** (95th percentile of the cents error, frames at least 400 ms after
  the onset and louder than -54 dBFS, 20 random detunes per string): E2 4.0, A2 3.2, D3 6.2, G3 7.4, B3 8.7,
  E4 4.8 cents, against 6.8, 7.3, 8.8, 8.7, 9.5, 7.3 with the median of 5. Without noise the error is under
  1.5 cents. A different random draw moved single strings by 2 to 3 cents, so the numbers carry that margin.
- **Cost**: the average still holds some of the attack glide (+20 cents, 80 ms time constant) at 400 ms, so
  the noise-free bound in the tests is 2 cents, not 1.
- **Why it is not enough**: for 250 ms of a tone at 15 dB signal to noise the Cramer-Rao bound is under
  0.1 cent, so the shown error (3 to 9 cents) comes from the NSDF peak of a 27 ms window, not from the
  noise itself. A spectral estimate of the steady note is the next step (T082).

