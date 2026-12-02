# Contract: Recordings, Labels, and gt_eval

## Recording WAV

- RIFF/WAVE, format tag 3 (IEEE float), 32-bit, mono, sample rate as captured (48000 Hz on the
  reference device).
- Samples are exactly what the tuner pipeline receives (no gain, no processing).

## Recording sidecar: `<name>.json`

```json
{
  "format": "gt-recording/1",
  "sample_rate": 48000,
  "channels": 1,
  "started": "2026-12-02T16:24:00+07:00",
  "input_path": "exclusive",
  "input_preset": "unprocessed",
  "device": "Xiaomi M2010J19SG",
  "android": "12",
  "app_version": "0.1.0"
}
```

## Labels: `testdata/labels/<name>.labels.json`

Written on the host after listening to the recording.

```json
{
  "format": "gt-labels/1",
  "recording": "20261202-162400.wav",
  "guitar": "free text",
  "segments": [
    { "note": "A2", "string": 5, "fret": 0,
      "start_sec": 1.20, "sustain_start_sec": 1.35, "sustain_end_sec": 3.10 }
  ]
}
```

- `note` uses sharps and scientific pitch notation.
- Only frames between `sustain_start_sec` and `sustain_end_sec` count for SC-004/SC-005.

## `gt_eval` (host CLI)

```bash
gt_eval --labels testdata/labels --recordings testdata/recordings [--report out/report.json]
gt_eval --synthetic [--report out/synth.json]
```

- Runs the same `TunerPipeline` as the app.
- Prints per criterion: measured value, threshold, PASS/FAIL. Also reports dataset coverage
  against FR-025 (strings × frets 0/5/7/12/17 × 3 plucks) and marks SC-004/SC-005 as
  NOT EVALUATED if coverage is incomplete.
- Exit code 0 when all evaluated criteria pass, 1 on any failure, 2 on bad input.
