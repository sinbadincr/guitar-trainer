# Feature Specification: Guitar Tuner (open strings)

**Feature Branch**: `001-chromatic-tuner` (no git repository yet; directory name only)

**Created**: 2026-12-02

**Status**: Draft (scope revised 2026-12-02: open strings only; see Clarifications. The directory and branch name `001-chromatic-tuner` are kept so links and task IDs stay stable.)

**Input**: User description: "Guitar tuner for the six open strings: the first end-to-end
vertical slice of Guitar Trainer (Android). The user opens the app, grants microphone
permission, and plucks an open string of a standard-tuned guitar. The app shows, in real time,
which string it heard (number, note name and octave), how far it is from that string's target
pitch in cents, and whether the signal is confident enough to show a reading. The user can tap a
string to lock the tuner to it. When nothing is played, the display rests instead of jumping
between values. A4 = 440 Hz fixed, noise gating, latency budgets from the constitution, built-in
latency instrumentation, debug-only WAV recording through the app's own audio path, and an
offline test harness. Minimum Android 10."
(Original input was a chromatic tuner for the whole fretboard E2–E6; narrowed on 2026-12-02.)

## Clarifications

### Session 2026-12-02

- Q: How is "pitch error ≤ ±3 cents" on real guitar recordings measured? → A: At least 95% of
  frames in the sustained part of each note are within ±3 cents of the labeled pitch.
- Q: What minimum labeled dataset is required for accuracy acceptance? → A: On each of the six
  strings: open, fret 5, 7, 12, and 17 (where the guitar has it), each plucked 3 times
  (about 90 notes).
  (Superseded on 2026-12-02: FR-025 now asks for the six open strings only; see below.)
- Q: Within how many cents does the app show the in-tune indication? → A: ±3 cents.
- Q: Which language is the UI text in? → A: English and Vietnamese, following the system
  language, with English as the default.
- Q: May the screen turn off on the system timeout while the tuner is open? → A: No. The
  screen stays on for as long as the tuner is visible in the foreground.
- Q: (raised during planning) Where does the 45 ms app-controlled budget start? → A: When the
  audio containing the onset is delivered to the app, not at its capture timestamp
  (constitution v2.0.1). Input latency is measured separately and counts toward end-to-end.

### Session 2026-12-02 (scope revision after on-device testing)

- Q: Should the tuner cover the whole fretboard (E2–E6, chromatic) or only the six open
  strings? → A: Only the six open strings of a standard-tuned guitar (E2 82.41, A2 110.00,
  D3 146.83, G3 196.00, B3 246.94, E4 329.63 Hz). Chromatic mode is dropped entirely, not kept
  as an option. Reason: on the reference device the low E2 string was read as B3 (its third
  harmonic, about 247 Hz, almost equals the open B3 string) because the phone microphone
  suppresses low fundamentals, so a tuner that must name any note cannot be trusted there, and
  guitarists tune open strings.
- Q: How does the tuner decide which string is being tuned? → A: Automatically, by the nearest
  open-string pitch; the user can tap a string on screen to lock the tuner to it, which makes it
  look only around that string and ignore the others. Tapping the locked string again returns to
  automatic.
- Q: (assumption, review) How far off may a string be and still be recognised? → A (default,
  open to change): within 200 cents (two semitones) of the string's target pitch. The nearest
  strings are at least 400 cents apart, so the choice is unambiguous. The deviation is shown as a
  number over that whole window; the visual indicator covers -50 to +50 cents and stays at its
  end beyond that.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - See which string I played and how far off it is (Priority: P1)

A guitarist opens the app, allows microphone access once, and plucks an open string. The screen
immediately shows which string it heard (number, note name and octave), how many cents sharp or
flat it is from that string's target pitch, and whether it is in tune. If the app picks the wrong
string, the guitarist taps the string they mean to lock the tuner to it. When the guitarist
stops playing, the display settles into a resting state instead of showing random values.

**Why this priority**: This is the product value of the slice and the only user-facing part. It
also exercises the whole pipeline from sound capture to on-screen feedback, which is the
purpose of the first vertical slice (constitution, Principle VII).

**Independent Test**: Install the app on the reference device, grant microphone access, pluck
each open string in tune and deliberately detuned, in automatic and in locked mode, and compare
the readings with a trusted reference tuner or with known reference tones.

**Acceptance Scenarios**:

1. **Given** the app is opened for the first time, **When** the main screen appears, **Then**
   the app asks for microphone access and explains that audio is used only on the device to
   detect pitch.
2. **Given** microphone access is granted, **When** the guitarist plucks the open A string
   tuned exactly to 110 Hz, **Then** the screen shows string 5, "A2", a deviation of 0 cents
   (within the accuracy limits in Success Criteria), and an in-tune indication.
3. **Given** a string is being played 20 cents sharp, **When** the reading is shown, **Then** the
   deviation indicator shows +20 cents and points to the sharp side, and no in-tune indication
   is shown.
4. **Given** a string is ringing, **When** the guitarist mutes it and the room is quiet,
   **Then** within 1 second the display returns to its resting state and shows no note.
5. **Given** the guitar is silent and the room is quiet, **When** 60 seconds pass, **Then** no
   note reading appears.
6. **Given** microphone access was denied, **When** the main screen appears, **Then** the app
   explains that the tuner needs the microphone and offers a way to grant access.
7. **Given** the guitarist plucks the open low E string, **When** the reading is shown, **Then**
   it names string 6 (E2), not the open B string whose pitch matches that string's third
   harmonic.
8. **Given** the tuner is in automatic mode, **When** the guitarist taps a string on the screen,
   **Then** that string is shown as locked and the tuner reports only that string; sounds that
   belong to other strings give no reading.
9. **Given** a string is locked, **When** the guitarist taps it again or uses the clear control,
   **Then** the tuner returns to automatic mode.
10. **Given** a string is more than 200 cents away from every open-string pitch (for example a
    fretted note), **When** it is played, **Then** no reading is shown.

---

### User Story 2 - Measure the tuner's latency on the reference device (Priority: P2)

A developer switches the app into a measurement mode, plays a series of notes, then retrieves a
measurement file from the device to a development computer. A summary shows how long each stage
took (p50, p95, max) and whether the latency budgets are met.

**Why this priority**: Latency budgets are hard constraints (constitution, Principle II). Without
measurement, the slice cannot be accepted.

**Independent Test**: Enable measurement mode on a release-like build, play at least 200 notes
across all six strings with no cable or screen mirroring attached, retrieve the file, run the
summary, and compare against the budgets.

**Acceptance Scenarios**:

1. **Given** measurement mode is enabled, **When** a note onset is detected, **Then** a record
   is written containing the time of each processing stage for that onset.
2. **Given** a measurement session has ended, **When** the developer retrieves the file and runs
   the summary on the development computer, **Then** it reports p50, p95, and max for each stage
   and for the app-controlled total, and states pass or fail against the budgets.
3. **Given** a normal user runs the app, **When** they use the tuner, **Then** measurement mode
   is not visible and does not affect behavior.

---

### User Story 3 - Record reference audio through the app's own input path (Priority: P3)

A developer uses a debug build to record raw guitar audio, exactly as the tuner receives it, and
retrieves the recordings to build a labeled reference dataset.

**Why this priority**: Offline accuracy testing (Principle VI) needs recordings that match what
the tuner actually hears. Recordings from other apps may apply processing such as automatic gain
or noise suppression, so they do not match.

**Independent Test**: In a debug build, start and stop a recording, retrieve the file, open it on
the development computer, and confirm it plays back correctly with the expected sample rate and
duration.

**Acceptance Scenarios**:

1. **Given** a debug build, **When** the developer starts and stops recording, **Then** an
   uncompressed audio file is saved on the device containing the raw input for that period.
2. **Given** a recording exists, **When** the developer retrieves it to the development
   computer, **Then** the file plays back correctly and its sample rate and length match the
   recording.
3. **Given** a release build, **When** any user runs the app, **Then** recording is not
   available.

---

### User Story 4 - Verify accuracy offline without a device (Priority: P4)

A developer runs the pitch detection on the development computer against synthesized reference
tones and labeled guitar recordings, and gets an accuracy report with pass or fail per
criterion.

**Why this priority**: Makes accuracy measurable and repeatable, and catches regressions without
needing the phone (Principle VI).

**Independent Test**: Run the offline test suite on the development computer with no device
connected and confirm it produces a report covering every accuracy criterion.

**Acceptance Scenarios**:

1. **Given** the synthesized tone set, **When** the offline tests run, **Then** they report the
   pitch error for every tone and pass only if all errors are within the threshold.
2. **Given** a set of labeled recordings, **When** the offline tests run, **Then** they report
   the correct-note rate, pitch error, and octave-error rate over the sustained part of each
   note, and pass or fail against the thresholds.
3. **Given** no Android device is connected, **When** the offline tests run, **Then** they run
   to completion.

### Edge Cases

- **Note that is not an open-string pitch** (a fretted note, a drop tuning, a note below E2 or
  above E4 by more than the 200-cent capture window): no reading is shown; the display stays at
  rest. A fretted note that falls within 200 cents of an open string is read as that string
  being sharp or flat; fretted notes are not supported. Alternate tunings are out of scope.
- **Several strings ringing at once** (a strummed chord): the tuner shows a reading only if one
  string's pitch is confidently dominant; otherwise it stays at rest. It must not alternate
  rapidly between strings.
- **Strong harmonics or a played harmonic**: the reading must name the string whose fundamental
  is sounding, never a harmonic of another string (for example the third harmonic of E2 is
  nearly the pitch of the open B string). Harmonic errors are limited by SC-005.
- **Note decaying slowly**: the reading stays stable while the note is above the confidence
  threshold, then returns to rest; it must not drift to another string as the sound fades.
- **Speech or background noise**: no reading is shown unless it forms a confident, stable pitch.
- **Deviation near ±50 cents or at the edge of the 200-cent window**: the string and the number
  must not flip between values from frame to frame; the nearest string is chosen by pitch, with
  ties going to the lower string.
- **String locked, a different string played**: no reading is shown for the other string; the
  lock stays until the user clears it or the app leaves the foreground.
- **Microphone in use by another app, or low-latency input unavailable**: the tuner still works
  through the standard input path. If no microphone input is available at all, the app shows a
  clear message. Measurement records note which input path was used.
- **App moved to the background, screen turned off, or a phone call**: listening stops and the
  microphone is released; it resumes when the app returns to the foreground.
- **Microphone access revoked while the app is in use**: the app returns to the
  explanation-and-grant state without crashing.
- **Headset or external microphone connected**: the tuner uses whatever input the system
  provides; accuracy targets apply to the built-in microphone only.

## Requirements *(mandatory)*

### Functional Requirements

**Tuner (User Story 1)**

- **FR-001**: The app MUST request microphone access before listening and explain that audio is
  processed only on the device.
- **FR-002**: If microphone access is denied or revoked, the app MUST explain why it is needed
  and provide a way to grant it, including when access has been permanently denied.
- **FR-003**: The app MUST detect the fundamental pitch of a single plucked open string of a
  standard-tuned guitar: E2 (82.41 Hz), A2 (110.00 Hz), D3 (146.83 Hz), G3 (196.00 Hz),
  B3 (246.94 Hz) and E4 (329.63 Hz), with A4 = 440 Hz. A string is recognised when its pitch is
  within 200 cents of its target.
- **FR-004**: The app MUST display the recognised string (number 6 to 1) with its note name
  (using sharps) and octave in scientific pitch notation (for example "6 · E2"). Chromatic
  reading of arbitrary notes is not provided.
- **FR-005**: The app MUST display the deviation from that string's target pitch in cents, as a
  number and as a visual indicator showing flat or sharp. The number covers the whole
  recognition window (-200 to +200 cents); the indicator covers -50 to +50 cents and stays at its
  end beyond that.
- **FR-006**: The app MUST show an in-tune indication when the deviation is within ±3 cents.
- **FR-007**: The app MUST show a reading only when the detected pitch is confident and inside
  the recognition window of an open string (or of the locked string); otherwise it MUST show a
  resting state with no string and no note.
- **FR-008**: After the note stops (signal falls below the confidence threshold), the display
  MUST return to the resting state within 1 second.
- **FR-009**: For a steady sustained note, the displayed note name MUST NOT change and the
  displayed deviation MUST stay steady (see SC-008).
- **FR-010**: The app MUST stop listening and release the microphone when it is not in the
  foreground, and resume listening when it returns.
- **FR-011**: If no microphone input can be opened, the app MUST show a clear message instead of
  a blank or frozen screen.
- **FR-026**: All user-facing text (permission explanation, messages, labels) MUST be available
  in English and Vietnamese, selected by the system language, with English used for any other
  language. Note names use the same notation in both languages.
- **FR-027**: The screen MUST stay on while the tuner is visible in the foreground, and the app
  MUST NOT keep the screen on once it leaves the foreground.
- **FR-028**: The app MUST show the six open strings on the tuner screen so that each can be
  tapped. Tapping a string while the tuner is in automatic mode MUST lock the tuner to it, and
  the locked string MUST be visibly marked.
- **FR-029**: While a string is locked, the tuner MUST report only that string: its recognition
  window is the same 200 cents, and pitches that belong to any other string MUST give no reading.
  Tapping the locked string again, or a clear control, MUST return the tuner to automatic mode.
- **FR-030**: In automatic mode the tuner MUST choose the string whose open-string pitch is the
  nearest to the detected fundamental, and it MUST NOT report a harmonic or sub-harmonic of a
  string as another string. The lock is not persisted: it ends when the app leaves the
  foreground.
- **FR-012**: All audio processing MUST happen on the device. The app MUST NOT transmit audio,
  derived data, or usage data, and MUST NOT store audio except in the debug recording mode
  (FR-018).

**Latency measurement (User Story 2)**

- **FR-013**: The app MUST provide a measurement mode that, for each detected note onset,
  records the time at which the audio was captured, the time the audio was delivered to the
  app, the time the result became available, and the time the screen frame showing the result
  was submitted.
- **FR-014**: Measurement mode MUST be available in release-like builds (so measurements meet
  the constitution's measurement conditions), MUST be enabled only through a developer-only
  action, and MUST NOT be visible to normal users.
- **FR-015**: Measurement records MUST include which input path was used (low-latency or
  standard) and MUST be written to a file on the device that a developer can retrieve.
- **FR-016**: A summary tool on the development computer MUST compute p50, p95, and max for each
  stage and for the app-controlled total, and report pass or fail against the budgets in
  SC-001.
- **FR-017**: The summary tool MUST also report the estimated end-to-end latency (input latency
  + app-controlled latency + display delay) when display timing data is available, per the
  constitution's interim estimation method.

**Reference recording (User Story 3)**

- **FR-018**: Debug builds MUST let a developer start and stop recording of the raw input audio,
  captured through the same input path and settings that the tuner uses, saved as uncompressed
  audio files on the device.
- **FR-019**: Each recording MUST record its sample rate, channel count, start time, and the
  input path used.
- **FR-020**: Recording MUST NOT be available in release builds.

**Offline verification (User Story 4)**

- **FR-021**: The pitch detection MUST be runnable on the development computer without an
  Android device or runtime.
- **FR-022**: The offline suite MUST generate synthesized reference tones for each of the six
  open-string pitches, including off-pitch variants (e.g. ±10, ±25, ±50 and ±100 cents), tones
  with harmonics, and tones with a weak or missing fundamental (as a phone microphone delivers
  the low strings), and report the pitch error for each, in automatic and in locked mode.
- **FR-023**: The offline suite MUST evaluate labeled recordings and report the correct-note
  rate, pitch-error distribution, and octave-error rate over the sustained part of each note.
- **FR-024**: The offline suite MUST report pass or fail for each criterion in SC-003 to SC-005.
- **FR-025**: The labeled acceptance dataset MUST contain, on each of the six open strings, six
  plucks: two in tune, two about 20 cents flat and two about 20 cents sharp (36 notes in all).
  No fretted notes are recorded. SC-004 and SC-005 are evaluated only on a dataset that meets this
  minimum, in automatic mode, and SC-012 in locked mode.

### Key Entities

- **Open String**: one of the six strings of a standard-tuned guitar: its number, note name,
  octave and target frequency.
- **Pitch Reading**: the tuner's result at a point in time: the recognised string, note name,
  octave, deviation in cents, confidence, whether it is in tune, and whether the display is at
  rest.
- **String Lock**: the user's choice of one open string (or none, meaning automatic); it lasts
  while the app is in the foreground.
- **Latency Record**: one measurement per detected onset: an identifier, the timestamps for each
  stage, and the input path used.
- **Measurement Session**: a set of latency records from one run, with the device, build type,
  and measurement conditions.
- **Reference Recording**: raw input audio from the device with its sample rate, channel count,
  start time, and input path.
- **Recording Label**: for a reference recording, the expected string and note and the time span
  of its sustained part, as segments.
- **Accuracy Report**: the offline suite's results per criterion, with pass or fail.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On the reference device, the time from the app receiving the audio of a note onset
  to the screen frame showing its result is at most 45 ms at p95, over at least 200 plucked notes
  covering all six strings. The device's own input delay before the app receives the audio is
  excluded here and counted in SC-002.
- **SC-002**: On the reference device, the estimated end-to-end time from pluck to visible result
  is at most 100 ms at p95 (provisional budget per the constitution).
- **SC-003**: For every synthesized reference tone at an open-string pitch (including the
  off-pitch and weak-fundamental variants of FR-022), the pitch error is within ±1 cent and the
  correct string is named.
- **SC-004**: On labeled guitar recordings, the correct string is shown on at least 98% of frames
  in the sustained part of each note, and at least 95% of those frames are within ±3 cents of the
  labeled pitch.
- **SC-005**: On labeled guitar recordings, harmonic errors (a harmonic or sub-harmonic of the
  plucked string shown as another string or an octave off, such as E2 read as B3) occur on at
  most 1% of sustained frames, and none on the low E string.
- **SC-006**: During 10 minutes of continuous use on the reference device, there are zero audio
  dropouts.
- **SC-007**: During 30 minutes of continuous use on the reference device, the app does not
  crash, and its memory use at 30 minutes is within 10% of its memory use at 1 minute.
- **SC-008**: For a steady sustained open string, the displayed string stays the same and the
  displayed deviation varies by no more than ±1 cent over 1 second.
- **SC-009**: With permission already granted, the tuner is ready to show a reading within
  2 seconds of opening the app.
- **SC-010**: In a quiet room (background noise ≤ 40 dBA), no reading appears during 60 seconds
  of silence.
- **SC-011**: A guitarist can tune all six strings of a detuned guitar to within ±3 cents using
  only the app, in under 2 minutes.
- **SC-012**: On the labeled recordings with a string locked, the locked string is shown on at
  least 99.5% of the sustained frames of that string, and playing any other string gives a
  reading on at most 1% of its frames.

## Assumptions

- **Target user**: a guitarist tuning or checking notes, playing a six-string guitar in standard
  tuning, in a reasonably quiet room, holding the phone within about 1 m of the guitar.
- **Reference device and accuracy targets**: success criteria apply to the reference device
  (Redmi 9T) and its built-in microphone. Other devices must work but are not acceptance
  targets for this slice.
- **Note naming**: sharps only (C#, not Db), scientific pitch notation (middle C = C4).
- **Recognition window**: 200 cents either side of each open string's target. This is a default
  chosen so a badly slack or tight string can still be tuned; the nearest strings are 400 cents
  apart (G3 to B3), so no pitch falls in two windows. Review it if it feels wrong on the device.
- **Out-of-window notes**: pitches outside every window, including most fretted notes and drop
  tunings, show no reading.
- **Labeling**: recordings are labeled on the development computer after retrieval. The label
  format is defined during planning.
- **Developer-only actions**: measurement mode and recording are reached through actions that
  only a developer would use (for example, a launch command over the debugging connection). The
  exact mechanism is decided during planning.
- **Dataset**: the developer records the labeled dataset defined in FR-025 with User Story 3.
  No third-party dataset is required for this slice.
- **Out of scope**: chromatic (any-note) tuning, fretted notes, chord detection, ML,
  model-facing spectrogram features, metronome or any audio playback, alternate tunings,
  adjustable A4 reference, settings, and persistence of user data (including the string lock).
- **Implementation choices already decided** (recorded here for the plan, not requirements of
  this spec): Kotlin + Jetpack Compose UI, C++ NDK audio and DSP, minimum Android 10 (API 29),
  low-latency exclusive input stream at 48 kHz mono float with shared-mode fallback.
