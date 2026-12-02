# Product

<!-- impeccable:product-schema 1 -->

## Platform

android

## Stack
Existing codebase: Kotlin, Jetpack Compose, one app module (`app/`), native C++ audio core behind JNI. Minimum Android 10, reference device Redmi 9T (Android 12, MIUI).

## Users
Guitarists practising at home, standing or sitting with the guitar, the phone on a stand or table 40 to 80 cm away, in ordinary room light that changes through the day. Their job is to bring a string to pitch: pluck, read which way to turn the tuning peg, pluck again. Hands are busy with the guitar, so the screen is read, not touched. Interface text follows the system language: English or Vietnamese.

## Product Purpose
Guitar Trainer is an on-device practice companion. This first slice is a chromatic tuner for E2 to E6 (A4 = 440 Hz fixed) that shows the detected note, its octave, and the deviation in cents in real time. It is the first end-to-end slice of a larger trainer; success is a tuner a guitarist trusts within a few seconds of opening the app.

## Positioning
Everything runs on the phone: no network permission, no account, no audio leaves the device. Latency and stability are measured budgets (app-controlled latency p95 ≤ 45 ms on the reference device), so the needle follows the string rather than lagging behind it.

## Operating Context
Used in short bursts between plucks. The screen stays on while the tuner is visible. Notes are shown in sharp notation with scientific octave ("F#3"); note names are not translated. In tune means within ±3 cents. When nothing is played the display rests instead of jumping. Microphone permission is requested with an on-device explanation.

## Capabilities and Constraints
- Single-note detection E2 to E6; reading shown only when confident, resting state otherwise; rest within 1 s of the note stopping.
- Cents shown as a number and as a visual flat/sharp indicator, range −50 to +50.
- States to design: needs permission, permanently denied permission, microphone unavailable, resting, reading, in tune.
- English and Vietnamese strings exist in `app/src/main/res/values/strings.xml` and `values-vi/`.
- Debug builds will later add recording controls and a "MEASURING" badge to this screen (US2, US3); leave room for a small debug slot.
- No network, no analytics.

## Brand Commitments
Working name "Guitar Trainer" (package `com.guitartrainer` is a placeholder). No logo, palette, or typeface has been chosen. The user asked for the impeccable skill to design all UI.

## Evidence on Hand
No user research, testimonials, or competitor benchmarks. Behavioural requirements are in `specs/001-chromatic-tuner/spec.md`.

## Product Principles
- Read it from across the arm's length: the one thing that matters while plucking (is it right, and which way to turn) is readable in a glance.
- A calm display: no flicker, no jumping numbers, a resting state that looks resting.
- Honest about uncertainty: no reading is better than a wrong reading.
- Private by construction: say plainly that sound stays on the phone.

## Accessibility & Inclusion
Follow system font scale and dark/light theme. Meaning is never carried by colour alone (flat, sharp, and in tune also differ in position, shape, and text). Touch targets at least 48 dp. Screen reader descriptions announce note and deviation.
