# Contract: Measurement CSV

UTF-8 text. Header comment lines start with `#` as `key=value`. Then a CSV header row and one row
per onset. Final comment lines form the footer.

```text
# format=gt-latency/1
# app_version=0.1.0
# build_type=release
# device=Xiaomi M2010J19SG
# android=12
# started=2026-12-02T16:24:00+07:00
# sample_rate=48000
# burst_frames=96
# buffer_frames=192
# sharing=exclusive
onset_id,midi_note,capture_ns,deliver_ns,result_ns,ui_frame_ns,ui_submit_ns,input_path
1,45,123456789000,123478000000,123501000000,123509000000,123514000000,exclusive
...
# ended=2026-12-02T16:34:00+07:00
# xruns=0
```

Rules:

- All `*_ns` are CLOCK_MONOTONIC nanoseconds, same clock on native and Kotlin sides.
- A row is written only when all stamps for the onset are known; onsets whose reading never
  reached the UI are counted in a footer line `# dropped_onsets=<n>`.
- Readers must ignore unknown header keys (forward compatibility).

## `tools/latency_summary.py`

```bash
python3 tools/latency_summary.py <file.csv> [--display <display.json> | --display-latency-ms <x>]
```

`--display` reads the file written by `tools/display_latency.sh`; `--display-latency-ms` takes a
single manual value instead. They are mutually exclusive; without either, the end-to-end
estimate is reported as NOT EVALUATED.

Prints, per stage (input, analysis, handoff, render) and for the app-controlled total: count,
p50, p95, max in milliseconds; the end-to-end estimate (input + app-controlled + display p95)
when display latency is available; xrun count; and PASS/FAIL against the budgets (app p95 ≤ 45 ms, end-to-end p95 ≤ 100
ms, xruns = 0). Exit code 0 on PASS, 1 on FAIL, 2 on malformed input.

## Display latency file: `display.json`

Written by `tools/display_latency.sh <appId> <out.json>`, which samples
`adb shell dumpsys SurfaceFlinger --latency <app layer>` about once per second during a
measurement session and stops on Ctrl-C.

```json
{
  "format": "gt-display/1",
  "device": "Xiaomi M2010J19SG",
  "layer": "com.guitartrainer/com.guitartrainer.MainActivity#0",
  "refresh_period_ns": 16666666,
  "frames": 3600,
  "present_delay_ms": { "p50": 24.1, "p95": 33.0, "max": 41.7 }
}
```

- `present_delay_ms` is actual present time minus frame-ready time per frame, from the
  SurfaceFlinger latency columns; frames with pending fences are skipped.
- `frames` is the number of frames used; the summary tool treats fewer than 300 as
  insufficient and reports the end-to-end estimate as NOT EVALUATED.
- Sampling runs over wireless ADB; record this in the measurement conditions.
