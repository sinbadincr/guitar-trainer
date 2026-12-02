<!--
Sync Impact Report
- Version change: 2.0.0 -> 2.0.1 (PATCH: wording aligned with intent)
- Modified principles:
  II. Real-Time Audio Is Sacred: the app-controlled budget now starts when the audio containing
  the onset is delivered to the app, not at its capture timestamp. Input latency (capture to
  delivery, ~22 ms on the reference device) was always meant to sit outside the 45 ms, as in
  docs/device-baseline.md; the old wording put it inside and made the budget unreachable.
- Added sections: none
- Removed sections: none
- Templates: none modified (dependent templates read this file at runtime)
- Conflict check: specs/001-chromatic-tuner SC-001 and FR-013 used the old start point and are
  updated to match in the same change
- Deferred TODOs:
  - TODO(E2E_HW_VALIDATION): confirm the end-to-end budget once display latency is measured
    with a hardware method (e.g. mic + photodiode rig); no second high-speed camera available
-->

# Guitar Trainer Constitution

## Core Principles

### I. On-Device and Offline

- All audio processing MUST run locally on the device.
- The app MUST NOT use cloud services, make network calls, or send telemetry.
- User audio, and any feature derived from it, MUST NOT leave the device.

**Rationale**: Users must be able to trust that their playing is never uploaded, and the app
must work with no connectivity.

### II. Real-Time Audio Is Sacred

- The audio callback path MUST never block.
- Inside the audio callback there MUST be no memory allocation, no locks, and no
  cross-language calls.
- Audio capture and playback MUST run on dedicated high-priority threads.
- Latency budgets are hard constraints, not goals. Both are measured at the 95th percentile
  (p95) on the reference device (Principle IV). Exceeding either one is a defect.
  - **App-controlled latency ≤ 45 ms**: from the time the audio data containing the onset is
    delivered to the app by the audio API, to the submission of the UI frame that shows the
    result. The device's input latency (capture to delivery) is excluded and is measured
    separately from audio API timestamps.
  - **End-to-end latency ≤ 100 ms**: from the string being plucked to the result being
    visible on screen. This budget is provisional until the display latency of the reference
    device has been measured (TODO(E2E_HW_VALIDATION)).
- Until a hardware measurement method is available, end-to-end latency is estimated as the
  audio input latency (from audio API timestamps) plus the app-controlled latency plus the
  display present delay (from the system compositor's frame timestamps).

**Rationale**: Dropouts and lag destroy the value of real-time feedback. Only these rules keep
the audio path deterministic. The budget is split because the input and display stages are
fixed by the device (input alone is about 22 ms on the reference device, see
`docs/device-baseline.md`), while the app-controlled stage is what this codebase owns and can
measure on every run. Visual feedback under about 100 ms is perceived as immediate.

### III. Performance-Critical Code in C++, UI in Kotlin

- Audio I/O, DSP, and ML inference MUST live in C++ (Android NDK).
- The UI layer MUST be Kotlin only.
- The native/UI boundary MUST be thin and coarse-grained: the native side computes finished
  results, and the UI reads them periodically.
- Code MUST NOT call across the boundary per audio frame.

**Rationale**: Keeps JNI and garbage-collection overhead out of the hot path, and keeps the
interface small enough to reason about and test.

### IV. Must Run on Budget Hardware

- The app MUST perform acceptably on a mid-to-low-range Android phone, not only on flagships.
- Latency and accuracy MUST be validated on a real low-end device. Results from an emulator
  or a high-end phone alone are not acceptance evidence.
- Reference device: Xiaomi Redmi 9T (model M2010J19SG), Qualcomm Snapdragon 662 (8 cores,
  max 2.0 GHz), 6 GB RAM, Android 12 (MIUI 14). A feature is accepted only after it meets
  its latency and accuracy targets on this device.

**Rationale**: Most learners do not own flagship phones.

### V. One DSP Layer, Two Consumers

- Feature extraction MUST produce both human-facing results (pitch, detected chord) and
  model-facing features (spectrogram-type representations).
- Shared intermediate results MUST be computed once and reused by both consumers, not
  computed twice.

**Rationale**: On budget hardware, duplicated spectral analysis wastes CPU, battery, and
latency headroom.

### VI. Testable Signal Processing

- Every DSP and recognition algorithm MUST be testable offline against recorded audio samples
  and known references (reference tones, labeled chords).
- These tests MUST run independently of the Android runtime.

**Rationale**: Audio bugs are hard to reproduce on a device. Offline tests against known
references make regressions visible and accuracy measurable.

### VII. Incremental, Vertical Delivery

- A working end-to-end slice MUST exist before breadth is added.
- The first shippable slice MUST exercise the entire pipeline, from audio capture to
  on-screen feedback.
- Each later capability MUST be added as a self-contained vertical slice.

**Rationale**: Integration (latency, threading, the native boundary, device quirks) is the
largest risk. Vertical slices surface it early.

### VIII. Explicit Ownership and Threading Model

- Data flow between the audio thread, worker threads, and the UI thread MUST use lock-free
  hand-off.
- Buffer ownership and lifetimes MUST be documented.
- C++ code MUST be modern C++ with clear RAII ownership.
- All code and identifiers MUST be in English.

**Rationale**: Concurrency bugs in real-time audio are intermittent and costly to diagnose.
Explicit ownership makes them preventable in review.

## Technical Constraints

- Platform: Android. Native code is built with the NDK; the UI is written in Kotlin.
- All models and reference data required at runtime MUST be bundled with the app.
- Development and acceptance testing MUST happen on real devices, including the low-end
  reference device.

## Development Workflow & Quality Gates

- Every implementation plan MUST include a Constitution Check that addresses each principle
  the feature touches.
- Any change touching the audio callback path MUST be reviewed against Principle II.
- Any change to DSP or recognition code MUST include or update offline tests
  (Principle VI).
- Latency and accuracy claims MUST be measured on the reference device (Principle IV).

## Development Environment

- The build MUST be fully reproducible from the command line (Gradle wrapper, CMake). No build,
  install, or test step may depend on an IDE.
- Toolchain versions (Android SDK platform, build-tools, NDK, CMake, JDK) MUST be pinned in the
  repository. The host-side DSP test build MUST use the same CMake major/minor version as the
  Android build.
- The host connects to the target device only through ADB (USB or Android wireless debugging).
  ADB is development tooling, not app networking: it does not relax Principle I, and the app
  still MUST NOT request the `INTERNET` permission. Legacy unauthenticated ADB over TCP
  (`adb tcpip`) MUST NOT be used.
- Recordings, logs, and measurements move from the device to the host only through ADB
  (`adb pull`, `adb logcat`), never through third-party services.
- Acceptance measurements (latency, accuracy, CPU) MUST be taken on the reference device with
  a release or profileable build, no debugger attached, no USB cable connected, and no screen
  mirroring running. The app records results to a file on the device; they are pulled after
  the run. Measurement conditions MUST be recorded alongside the results.
- Step-by-step setup instructions live in `docs/dev-setup.md`, which MUST stay consistent with
  this section.

## Governance

- This constitution supersedes all other practices. Every plan and implementation MUST
  comply.
- Amendments require a written rationale, an updated Sync Impact Report, and a version bump:
  - MAJOR: a principle is removed or redefined incompatibly.
  - MINOR: a principle or section is added or materially expanded.
  - PATCH: clarifications and wording fixes.
- Any justified deviation MUST be recorded in the plan's Complexity Tracking, together with
  the simpler alternative that was rejected.

**Version**: 2.0.1 | **Ratified**: 2026-12-02 | **Last Amended**: 2026-12-02
