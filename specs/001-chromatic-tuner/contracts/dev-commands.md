# Contract: Developer Commands

Developer-only ways to drive the app. `<appId>` is the application id (placeholder
`com.guitartrainer`; debug builds use the suffix `.debug`).

## Measurement mode (all build types)

```bash
adb shell am start -n <appId>/com.guitartrainer.MainActivity --ez gt.measure true
```

- Enables latency records (one CSV line per onset) and shows a small "MEASURING" badge.
- Output: `/sdcard/Android/data/<appId>/files/measurements/<yyyyMMdd-HHmmss>.csv`
  (format: [measurement-csv.md](measurement-csv.md)).
- The session ends when the activity stops; the footer with the xrun count is then written.
- Without the extra, nothing is recorded and no badge is shown.

## Recording (debug builds only)

- Record/Stop controls appear on the tuner screen in debug builds only.
- Output: `/sdcard/Android/data/<appId>/files/recordings/<yyyyMMdd-HHmmss>.wav` plus
  `<same name>.json` (format: [recording-format.md](recording-format.md)).

## Retrieving files

```bash
adb pull /sdcard/Android/data/<appId>/files/measurements ./out/
adb pull /sdcard/Android/data/<appId>/files/recordings ./testdata/recordings/
```
