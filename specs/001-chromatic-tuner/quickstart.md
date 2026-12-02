# Quickstart: Validate the Open-String Tuner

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

Expected: all tests pass, including the plucked-string tests that reproduce the E2/B3 failure;
`gt_eval --synthetic` reports SC-003 PASS (every open string, in tune and detuned, within ±1 cent
and named correctly). Dataset tests are reported as skipped when recordings are absent.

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
| Play open A at 110 Hz | String 5, "A2", ≈ 0 cents, in-tune shown |
| Play open low E (E2), in tune and ~20 cents flat/sharp | String 6, "E2", never B3 or C4, not even briefly (SC-005) |
| Play open B and E4 | Strings 2 and 1, never E2 or A2 |
| Play a string ~20 cents sharp | +20 cents, strip on the sharp side, no in-tune |
| Detune a string by about 1 semitone | The string is still named, number shows about ±100, indicator pegged at its end |
| Tap string 6, then play string 5 | No reading while string 6 is locked; tap again returns to automatic |
| Tap string 2 (B3), then play E2 | No reading (E2 is not B3) |
| Fret a note far from any open string | Rest |
| Mute the string | Rest state within 1 s |
| Launch with permission granted, then play a note | First reading within 2 s of launch (SC-009) |
| 60 s silence in a room at ≤ 40 dBA (check with a sound-level meter app) | No reading appears (SC-010) |
| Strum a chord | Rest, or one stable string; no rapid flipping |
| Leave and return to the app with a string locked | Back in automatic mode |
| Leave the app / screen off / incoming call | Listening stops; resumes on return |
| Tuner visible for > system timeout | Screen stays on |
| System language Vietnamese | All text in Vietnamese; note names and string numbers unchanged |

## 4. Record and evaluate the dataset (debug build)

1. Record per FR-025: on each of the six open strings, six plucks: two in tune, two about 20 cents
   flat, two about 20 cents sharp (36 notes). Also record the re-pluck, strum and silence cases
   of research R12 addendum for the failure analysis.
2. Pull recordings (contracts/dev-commands.md), write labels (contracts/recording-format.md).
3. Run:

   ```bash
   build/host/tools/gt_eval/gt_eval --labels testdata/labels --recordings testdata/recordings
   ```

Run it again with `--lock each` for SC-012.

Expected: coverage complete; SC-004 (≥ 98% correct string, ≥ 95% within ±3 cents), SC-005
(harmonic errors ≤ 1%, none on the low E string) and SC-012 (≥ 99.5% locked-string frames, ≤ 1% other
strings) PASS; per-string first-reading latency p95 is printed.

## 5. Latency acceptance (release build, constitution measurement conditions)

1. `./gradlew :app:installRelease` (release build, profileable, signed with the debug key for
   development).
2. Unplug USB, close scrcpy, no debugger. Start measurement mode over wireless ADB
   (contracts/dev-commands.md).
3. Start `tools/display_latency.sh <appId> out/display.json` on the host (it samples the
   compositor over the wireless ADB connection).
4. Play at least 200 plucks covering all six strings (E2, B3 and E4 are the tight ones, R14).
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
