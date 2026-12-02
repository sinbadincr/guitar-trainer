# Quickstart: Validate the Chromatic Tuner

Runbook proving the slice works end to end. Setup of the host and device is in
`docs/dev-setup.md`; formats are in [contracts/](contracts/).

## Prerequisites

- VM toolchain installed (JDK, SDK, NDK, SDK CMake) per `docs/dev-setup.md`.
- Redmi 9T connected (`adb devices -l` shows `device`).
- For dataset checks: recordings in `testdata/recordings/` and labels in `testdata/labels/`.

## 1. Host tests (no device)

```bash
CMAKE="$ANDROID_HOME/cmake/<pinned>/bin/cmake"
$CMAKE -S native -B build/host -G Ninja -DGT_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
$CMAKE --build build/host
ctest --test-dir build/host --output-on-failure
build/host/tools/gt_eval/gt_eval --synthetic
```

Expected: all tests pass; `gt_eval --synthetic` reports SC-003 PASS (every semitone E2–E6
within ±1 cent). Dataset tests are reported as skipped when recordings are absent.

## 2. Build and install

```bash
./gradlew :app:testDebugUnitTest
./gradlew :app:installDebug
```

Expected: unit tests pass; the app installs; `aapt dump permissions` (or the merged manifest)
lists `RECORD_AUDIO` and not `INTERNET`.

## 3. Manual tuner checks (debug build, on device)

| Check | Expected |
|---|---|
| First launch | Microphone permission prompt with on-device explanation |
| Deny, relaunch | Explanation + grant (or open settings when permanently denied) |
| Play open A at 110 Hz | "A2", ≈ 0 cents, in-tune shown |
| Play a note ~20 cents sharp | +20 cents, needle on sharp side, no in-tune |
| Mute the string | Rest state within 1 s |
| Launch with permission granted, then play a note | First reading within 2 s of launch (SC-009) |
| 60 s silence in a room at ≤ 40 dBA (check with a sound-level meter app) | No reading appears (SC-010) |
| Strum a chord | Rest, or one stable note; no rapid flipping |
| Leave the app / screen off / incoming call | Listening stops; resumes on return |
| Tuner visible for > system timeout | Screen stays on |
| System language Vietnamese | All text in Vietnamese; note names unchanged |

## 4. Record and evaluate the dataset (debug build)

1. Record per FR-025: on each string, open and frets 5, 7, 12, 17, each plucked 3 times.
2. Pull recordings (contracts/dev-commands.md), write labels (contracts/recording-format.md).
3. Run:

   ```bash
   build/host/tools/gt_eval/gt_eval --labels testdata/labels --recordings testdata/recordings
   ```

Expected: coverage complete; SC-004 (≥ 98% correct note, ≥ 95% within ±3 cents) and SC-005
(octave errors ≤ 1%) PASS.

## 5. Latency acceptance (release build, constitution measurement conditions)

1. `./gradlew :app:installRelease` (release build, profileable, signed with the debug key for
   development).
2. Unplug USB, close scrcpy, no debugger. Start measurement mode over wireless ADB
   (contracts/dev-commands.md).
3. Start `tools/display_latency.sh <appId> out/display.json` on the host (it samples the
   compositor over the wireless ADB connection).
4. Play at least 200 notes covering all six strings.
5. Stop the app and the display script, pull the CSV, and summarize:

   ```bash
   python3 tools/latency_summary.py out/measurements/<file>.csv --display out/display.json
   ```

Expected: app-controlled p95 ≤ 45 ms; end-to-end estimate p95 ≤ 100 ms (provisional);
xruns = 0. Record battery level and device temperature with the result.

## 6. Soak tests (release build)

- **Audio stability (SC-006)**: measurement mode, 10 minutes of continuous playing → footer
  `xruns=0`.
- **Memory (SC-007)**: `tools/soak_meminfo.sh <appId> 30` samples `dumpsys meminfo` every
  minute for 30 minutes → PSS at minute 30 within 10% of minute 1, no crash.

## 7. Usability check (SC-011)

Detune all six strings, then tune them with the app only. Expected: all strings within ±3 cents
in under 2 minutes.
