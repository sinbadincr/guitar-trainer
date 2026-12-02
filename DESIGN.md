---
name: Guitar Trainer
description: A chromatic tuner dressed as the label on a master reel box: one stamped note, one colour-banded strip.
colors:
  tape-ink: "#14161A"
  label-off-white: "#EDEBE4"
  ruler-grey: "#A9ADB4"
  slate-stroke: "#5A606A"
  slate-hairline: "#32363D"
  reel-paper: "#E9ECEF"
  ruler-grey-deep: "#454B54"
  pencil-stroke: "#7C838D"
  pencil-hairline: "#C3C8CE"
  flat-blue: "#6C9BFF"
  sharp-orange: "#FF8F4D"
  in-tune-green: "#4CD08A"
  flat-blue-light: "#1F5BD8"
  sharp-orange-light: "#B8480A"
  in-tune-green-light: "#16784A"
  ink-variant: "#23272D"
  ink-raised: "#2A2E35"
  paper-variant: "#DDE1E5"
  paper-raised: "#D5D9DE"
  green-container: "#1F3A2D"
  green-container-light: "#C6E8D5"
  orange-container: "#4A2A18"
  orange-container-light: "#F6D6C4"
typography:
  note:
    fontFamily: "Barlow Condensed, sans-serif"
    fontSize: "168sp"
    fontWeight: 700
    lineHeight: "168sp"
    letterSpacing: "-1sp"
  cents:
    fontFamily: "Barlow Condensed, sans-serif"
    fontSize: "64sp"
    fontWeight: 700
    lineHeight: "68sp"
    fontFeature: "tnum"
  octave:
    fontFamily: "Barlow Condensed, sans-serif"
    fontSize: "56sp"
    fontWeight: 700
    lineHeight: "56sp"
    fontFeature: "tnum"
  headline:
    fontFamily: "Barlow Condensed, sans-serif"
    fontSize: "40sp"
    fontWeight: 600
    lineHeight: "44sp"
  zone-word:
    fontFamily: "Barlow Condensed, sans-serif"
    fontSize: "26sp"
    fontWeight: 600
    lineHeight: "30sp"
    letterSpacing: "0.5sp"
  body:
    fontFamily: "system default (Material 3 bodyLarge)"
    fontSize: "16sp"
    fontWeight: 400
    lineHeight: "24sp"
  button-label:
    fontFamily: "system default (Material 3 titleMedium)"
    fontSize: "16sp"
    fontWeight: 500
    lineHeight: "24sp"
rounded:
  marker: "4px"
  button: "28px"
spacing:
  xs: "4px"
  sm: "8px"
  md: "16px"
  gutter: "24px"
  xl: "32px"
components:
  button-primary:
    backgroundColor: "{colors.label-off-white}"
    textColor: "{colors.tape-ink}"
    typography: "{typography.button-label}"
    rounded: "{rounded.button}"
    height: "56px"
  button-primary-light:
    backgroundColor: "{colors.tape-ink}"
    textColor: "{colors.reel-paper}"
    typography: "{typography.button-label}"
    rounded: "{rounded.button}"
    height: "56px"
  tuning-strip:
    backgroundColor: "{colors.slate-stroke}"
    height: "96px"
  tuning-strip-zone-off:
    backgroundColor: "{colors.slate-hairline}"
    height: "96px"
  tuning-strip-marker:
    backgroundColor: "{colors.label-off-white}"
    rounded: "{rounded.marker}"
    width: "8px"
---

# Design System: Guitar Trainer

## Overview

**Creative North Star: "The Master Reel Label"**

The tuner is the label on a master reel box: one stamped note and a colour-banded strip that says which way to turn the peg. There is no semicircular needle and no tonal card. A near-black ink ground carries tape-label off-white type, and the only colour on the screen is the three state hues taken from tape-box colour coding: flat blue, sharp orange, in-tune green. Each one is a committed field, not an accent.

The screen is read at arm's length while the hands are busy, so it is quiet until a string sounds. At rest the strip is grey and a prompt replaces the note. On a reading the note stamps in, the marker sits left or right of centre, and the words under the strip say the same thing the colour says. Inside plus or minus 3 cents the whole strip floods green, the note itself turns the same green, and the marker locks to centre.

Light and dark are both designed, not inverted: dark is ink, light is cool grey paper. Dynamic Color is deliberately off, because the state hues are the point of the screen and must stay fixed.

**Key Characteristics:**
- One stamped note (up to 168sp condensed bold, shrinking to fit) at the visual centre; one 96dp strip in the lower third.
- Three state hues, each doing field-level work; everything else is ink and off-white.
- Position, words and colour always agree; colour is never the only signal.
- Flat by default: no shadows, no cards, no outlines on surfaces.
- Material 3 structure and roles for the pieces that are not the strip (Surface, filled Button, text roles).

## Colors

Restrained and cool: two inks, one paper, a grey ruler scale, and three saturated state fields that are tuned separately for dark and light so each holds contrast on its ground.

### Primary
- **Flat Blue** (`flat-blue` #6C9BFF dark, `flat-blue-light` #1F5BD8 light): the string is below pitch. Fills the left zone, tints the cents number, lights the "Flat" word and, at 70%, draws the hairline on the left zone while it is off.

### Secondary
- **Sharp Orange** (`sharp-orange` #FF8F4D dark, `sharp-orange-light` #B8480A light): the string is above pitch. Fills the right zone, tints the cents number, lights "Sharp" and draws the right zone's off hairline. The dark value doubles as the Material error colour; the light value is #B3410A there.

### Tertiary
- **In-Tune Green** (`in-tune-green` #4CD08A dark, `in-tune-green-light` #16784A light): within plus or minus 3 cents. Floods the entire strip, tints the cents number and the note, lights "In tune" and draws the centre zone's off hairline. It is also the Material tertiary role.

### Neutral
- **Tape Ink** (#14161A): dark background and surface, text on the light-theme button, and the strip marker's outline in dark theme.
- **Label Off-White** (#EDEBE4): dark-theme text, the primary button fill in dark theme, and the marker core.
- **Cool Reel Paper** (#E9ECEF): light-theme background and surface; also the window background before Compose draws (`gt_background`, both themes).
- **Ruler Grey** (#A9ADB4 dark, #454B54 light): secondary text (onSurfaceVariant, also the secondary role), the reference line, the octave subscript, the cents unit, inactive zone words (at 70%) and ticks on unfilled zones (at 55%).
- **Slate Stroke** (#5A606A dark, #7C838D light): the outline role; at 28% it is the idle strip fill with no reading.
- **Slate Hairline** (#32363D dark, #C3C8CE light): the outlineVariant role; the neutral fill of every off zone while a reading is live.
- **Ink and paper containers** (`ink-variant` #23272D, `ink-raised` #2A2E35 dark; `paper-variant` #DDE1E5, `paper-raised` #D5D9DE light): the surfaceVariant and highest-container roles, also used for primary and secondary containers. The full surface-container ladder is defined in both schemes (dark #101215, #171A1E, #1B1E23, #21252A, #2A2E35; light #F4F6F8, #EEF0F3, #E5E8EB, #DDE1E5, #D5D9DE) so stock Material components stay on the palette. The tuner screen draws none of them.
- **Tinted containers** (`green-container` #1F3A2D, `orange-container` #4A2A18 dark; `green-container-light` #C6E8D5, `orange-container-light` #F6D6C4 light): tertiary and error containers, defined for stock components only and not drawn on the tuner screen.

### Named Rules
**The Committed Field Rule.** A state hue fills a zone; it is never a coloured icon or a loose accent line. Off zones during a reading are neutral (the outlineVariant fill), never a dimmed or tinted version of their hue. The one thin line is the 2dp hairline in the zone's own hue (70%) along the top edge of an off zone, there only to keep the three zones identifiable.

**The Fixed Hues Rule.** State hues are constants per theme and never come from wallpaper or Dynamic Color.

**The Never Alone Rule.** Flat, sharp and in tune are each carried by position on the ruler, a spoken word and a colour together. A new state needs all three.

## Typography

**Display Font:** Barlow Condensed (SemiBold 600, Bold 700, bundled in `res/font`)
**Body Font:** the system face through Material 3's default text roles
**Label/Mono Font:** none; tabular figures (`tnum`) on the numbers instead

**Character:** a stamped, condensed grotesque for the two things you read from a distance (the note and the cents), and the plain system face for everything that is prose. The condensed face is the label; the system face is the paperwork.

### Hierarchy
- **Display / note** (Bold, 168sp maximum, line height equal to size, -1sp tracking, `displayLarge`): the note name, one per screen, never wraps. Off-white, and the in-tune green at lock. It shrinks to the smallest of 168sp, the readout width divided by 1.4, and half the readout height; it never grows.
- **Display / cents** (Bold, 64sp maximum, line height equal to size, tnum, `displayMedium`): signed deviation in the state hue; uses a true minus sign so plus and minus are the same width. Shrinks to at most a fifth of the readout height. The number sits in a fixed-width slot (1.45 times its own size), right-aligned, so the unit beside it never moves.
- **Display / octave** (Bold, 56sp at full size, tnum, `displaySmall`): the octave as a subscript beside the note, in Ruler Grey, always a third of the note's current size and lifted 12% of it.
- **Headline** (SemiBold, 40sp, 44sp line, `headlineMedium`): the resting prompt and the permission or microphone pane titles.
- **Title** (SemiBold, 26sp, 30sp line, 0.5sp tracking, `titleLarge`): the three zone words and the "cents" unit.
- **Body** (Material 3 `bodyLarge`, system face): resting hint and pane explanations, in Ruler Grey.
- **Label** (Material 3 `labelLarge`, system face): the "A4 = 440 Hz" reference line; button text uses `titleMedium`.

### Named Rules
**The One Stamp Rule.** The condensed face is reserved for the note, the cents and the zone words, plus the headline of a message pane. Prose and controls stay in the system face.

**The Tabular Rule.** Any number that changes while reading uses tabular figures so it does not shimmer, and sits in a fixed-width right-aligned slot so its neighbours do not move.

**The Shrink Only Rule.** The stamped sizes are maxima. Narrow windows, short windows and large system font scales may shrink the note and cents to fit; nothing grows them.

## Layout

A single full-height column inside the safe-drawing insets (edge-to-edge). From the top: a reference row (min 48dp, 24dp side gutters, free at the right end for a future debug slot), a weighted middle with 24dp side gutters that holds the note readout centred (and the resting block, cross-faded in the same box; the readout sizes itself from this box's width and height), then the full-bleed strip, an 8dp gap, and the zone-word row with the same 24dp gutters, with 16dp bottom padding. The strip is the only element that ignores the gutter and runs edge to edge.

The strip is 96dp of fill plus 16dp of marker overshoot above and 8dp below (120dp total). Its ruler spans -50 to +50 cents, with a tick every 10 cents (2dp wide, 16dp long; 28dp at centre and both ends), and the centre zone is plus or minus 3 cents wide.

Message panes (permission, permanently denied, microphone unavailable) reuse the ground: a vertically centred, scrollable column with 24dp gutters, headline, 16dp gap, body, 32dp gap, then one full-width button at least 56dp tall. Spacing steps in use: 4, 8, 12, 16, 24, 32dp.

## Elevation & Depth

Flat, with no shadows anywhere. Depth is carried by tone and fill: the strip is a coloured field on the ink ground, and the marker is lifted off it by a 3dp ink outline (a 14dp ink bar behind an 8dp off-white core), not by a shadow. Surfaces use the same colour as the background; the Material Surface adds no tonal elevation.

### Named Rules
**The Flat Label Rule.** Nothing on the tuner casts a shadow or sits on a card. Separation comes from a colour field or the marker's ink outline.

## Shapes

Mostly square. The strip's zones are hard-edged rectangles and the ticks have butt caps, like printed ruling. The marker is the one soft form: a tall bar with 4dp-radius ends. The message-pane button keeps the Material 3 filled-button shape (fully rounded pill at the default 56dp height). No borders, no outlines on surfaces.

## Components

### Buttons
- **Shape:** Material 3 default filled button, min height 56dp, full width.
- **Primary:** colour from the scheme (`primary`/`onPrimary`): off-white on ink in dark theme, ink on off-white in light theme. Label in `titleMedium`.
- **Hover / Focus:** Material 3 defaults; no custom state treatment. It is the only action on any pane.

### Tuning Strip (signature component)
The strip is a Canvas of three zones (flat 44%, in tune 12%, sharp 44% of the width at plus or minus 3 cents), a ruler and a marker.
- **Resting:** all three zones at Slate Stroke 28%; ticks at Ruler Grey 55%; no marker.
- **Flat or sharp:** the active zone fills with its full state hue; the other two zones are neutral Slate Hairline, each with a 2dp top-edge hairline in its own hue at 70%. Ticks on filled zones are ink at 55%; ticks on neutral zones are Ruler Grey at 55%.
- **In tune:** all three zones fill with in-tune green (no hairlines) and the marker locks to centre.
- **Motion:** hue swaps are instant, so the strip never disagrees with the number and the zone words. The marker follows with 90ms FastOutSlowInEasing smoothing and fades 150ms.
- **Semantics:** the strip has a content description; the readout block announces note and deviation as one spoken string; zone words are hidden from accessibility.

### Note Readout
The note (up to 168sp, fitted to the box) with its octave as a bottom-aligned subscript, then the signed cents in the state hue, right-aligned in a fixed-width slot, with a "cents" unit in Ruler Grey. The note is off-white, and green at lock. The block stamps in over 140ms: scale 0.94 to 1 and opacity 0 to 1 with cubic-bezier(0.16, 1, 0.3, 1), reversed to fade out when the string stops (the last note stays on screen while it fades). With system animations off it is instant. When resting, a headline and a one-line hint cross-fade in the same box.

### Zone Words
Flat (start), In tune (centre), Sharp (end), each a third of the row. The active word takes its state hue; the others sit in Ruler Grey at 70%.

## Do's and Don'ts

### Do:
- **Do** keep the note as the largest thing on screen and the strip as the only full-bleed element.
- **Do** pair every state colour with position and a word.
- **Do** use the paired dark and light state values, not one hue for both themes.
- **Do** use a true minus sign and tabular figures for any signed number.
- **Do** keep message panes on the same ground and type with one filled button as the only action.
- **Do** leave the right end of the reference row free for the later debug slot.

### Don't:
- **Don't** use a semicircular needle gauge or a tonal card as the tuner's centrepiece.
- **Don't** enable Dynamic Color or let a state hue change with the wallpaper.
- **Don't** add shadows, cards or surface outlines; this is a flat label.
- **Don't** use the condensed face for paragraphs or buttons.
- **Don't** let a state hue appear as a loose accent; it fills a zone, tints the note or cents number, or draws the off-zone hairline.
- **Don't** dim an off zone with an alpha-tinted fill or tween hue swaps; off zones are neutral and swaps are instant.
