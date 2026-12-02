# Reference Device Baseline

Measured characteristics of the reference device (constitution, Principle IV). Later
measurements are compared against these numbers.

## Device

| Field | Value |
|---|---|
| Model | Xiaomi Redmi 9T (M2010J19SG) |
| SoC | Qualcomm Snapdragon 662, 8 cores, max 2.0 GHz |
| RAM | 6 GB |
| Android | 12 (SKQ1.211202.001), security patch 2023-03-01 |
| MIUI | MIUI Global 14.0.3.0 (SJQMIXM) |
| Display | 60 Hz |

## Audio round-trip (OboeTester)

Measured 2026-12-02 with OboeTester's round-trip latency test (built-in speaker to built-in
mic).

| Field | Value |
|---|---|
| Performance mode | LOW_LATENCY |
| Sharing mode | Exclusive (requested and granted, so the MMAP path is available) |
| Sample rate | 48000 Hz |
| Channels | mono |
| Format | float |
| Round-trip latency | 49.35 ms |
| Confidence | 0.932 |

Not recorded: OboeTester version, buffer size and burst size. Record them on the next run.

### Conclusions

- The app requests the same stream configuration: Exclusive, LOW_LATENCY, 48 kHz, mono,
  float. It must fall back to Shared if Exclusive is refused (for example, when another app
  holds the microphone).
- 48 kHz is the device's native rate, so no resampling is needed.
- The input share of the round-trip is estimated at about 22 ms (half of 49.35 ms). Input and
  output are not necessarily symmetric. The exact input latency is measured by the app from
  audio API timestamps.

## Latency budget breakdown

Budgets come from the constitution, Principle II (v2.0.0). All values are p95 on this device.

| Stage | Budget / estimate | Source |
|---|---|---|
| Input: sound to audio callback | ~22 ms (fixed by device) | OboeTester, estimated |
| Pitch analysis window | ≤ 25 ms | Algorithm; low E (82 Hz) is the worst case |
| DSP computation | ≤ 3 ms | |
| UI waits for next read | ≤ 17 ms | 60 Hz display |
| **App-controlled subtotal** | **≤ 45 ms** | Constitution |
| Render, compositor, scan-out | ~33 ms (estimate) | Not yet measured |
| **End-to-end** | **≤ 100 ms (provisional)** | Constitution |

## Pending measurements

- [ ] Exact input latency from AAudio timestamps (first vertical slice).
- [ ] Display present delay from compositor frame timestamps
      (`adb shell dumpsys SurfaceFlinger --latency <layer>`).
- [ ] Hardware end-to-end validation, e.g. a mic + photodiode rig recorded as stereo on the
      PC (constitution TODO(E2E_HW_VALIDATION)). No second high-speed camera is available.
- [ ] OboeTester buffer and burst sizes.
