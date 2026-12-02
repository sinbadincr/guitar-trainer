package com.guitartrainer.tuner

import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.unit.dp
import com.guitartrainer.R
import com.guitartrainer.ui.LocalStateColors

private const val RANGE_CENTS = 50f

/**
 * The label strip: a full-bleed ruler from -50 to +50 cents in three zones, like the colour-coded
 * band on a master reel's box. The zone the string is in fills with its colour; in tune floods the
 * whole strip green and locks the marker in the centre. With no reading the strip is grey and the
 * marker is gone.
 *
 * Colour is never the only signal: position along the ruler and the zone words under it say the
 * same thing.
 *
 * @param cents null when resting
 */
@Composable
fun TuningStrip(cents: Float?, inTune: Boolean, modifier: Modifier = Modifier) {
    val states = LocalStateColors.current
    val scheme = MaterialTheme.colorScheme
    val reading = cents != null

    val flatOn = cents != null && (inTune || cents < 0f)
    val sharpOn = cents != null && (inTune || cents > 0f)
    val centerOn = reading && inTune

    // Hue swaps are instant: the strip must never disagree with the number and the zone words.
    val idle = scheme.outline.copy(alpha = 0.28f)
    val off = scheme.outlineVariant
    val flatFill = when {
        inTune && reading -> states.inTune
        flatOn -> states.flat
        reading -> off
        else -> idle
    }
    val sharpFill = when {
        inTune && reading -> states.inTune
        sharpOn -> states.sharp
        reading -> off
        else -> idle
    }
    val centerFill = when {
        centerOn -> states.inTune
        reading -> off
        else -> idle
    }

    // Light smoothing only: the needle must follow the string, not trail behind it.
    val position by animateFloatAsState(
        (cents ?: 0f).coerceIn(-RANGE_CENTS, RANGE_CENTS),
        tween(durationMillis = 90, easing = FastOutSlowInEasing), label = "marker",
    )
    val markerAlpha by animateFloatAsState(if (reading) 1f else 0f, tween(150), label = "markerAlpha")

    val ground = scheme.background
    val markerColor = scheme.onSurface
    val tickOnFill = ground.copy(alpha = 0.55f)
    val tickOnIdle = scheme.onSurfaceVariant.copy(alpha = 0.55f)

    val description = stringResource(R.string.tuner_gauge_description)
    Canvas(
        modifier
            .fillMaxWidth()
            .height(STRIP_TOTAL_HEIGHT_DP.dp)
            .clearAndSetSemantics { contentDescription = description },
    ) {
        val w = size.width
        val half = w / 2f
        val top = MARKER_OVERSHOOT_DP.dp.toPx()
        val h = STRIP_HEIGHT_DP.dp.toPx()
        val zone = IN_TUNE_CENTS / RANGE_CENTS * half
        fun xOf(c: Float) = half + c / RANGE_CENTS * half

        if (centerOn) {
            // In tune is one field; three adjacent rects would show anti-aliased seams.
            drawRect(states.inTune, Offset(0f, top), Size(w, h))
        } else {
            drawRect(flatFill, Offset(0f, top), Size(half - zone, h))
            drawRect(centerFill, Offset(half - zone, top), Size(zone * 2f, h))
            drawRect(sharpFill, Offset(half + zone, top), Size(half - zone, h))
        }

        // An off zone is neutral; a hairline in its own hue keeps the three zones identifiable.
        if (reading) {
            val hair = 3.dp.toPx()
            if (!flatOn) drawRect(states.flat, Offset(0f, top), Size(half - zone, hair))
            if (!centerOn) drawRect(states.inTune, Offset(half - zone, top), Size(zone * 2f, hair))
            if (!sharpOn) drawRect(states.sharp, Offset(half + zone, top), Size(half - zone, hair))
        }

        // Ruler: a tick every 10 cents, longer at the centre and the ends.
        val stroke = 2.dp.toPx()
        for (i in -5..5) {
            val c = i * 10f
            val major = i == 0 || i == -5 || i == 5
            val len = (if (major) 28.dp else 16.dp).toPx()
            val x = xOf(c).coerceIn(stroke / 2f, w - stroke / 2f)
            val filled = when {
                c < -IN_TUNE_CENTS -> flatOn
                c > IN_TUNE_CENTS -> sharpOn
                else -> centerOn
            }
            drawLine(
                if (filled) tickOnFill else tickOnIdle,
                Offset(x, top + h - len), Offset(x, top + h), strokeWidth = stroke, cap = StrokeCap.Butt,
            )
        }

        if (markerAlpha > 0.01f) {
            val mx = xOf(position)
            val outer = 14.dp.toPx()
            val inner = 8.dp.toPx()
            val radius = CornerRadius(inner / 2f)
            val bottom = top + h + 8.dp.toPx()
            drawRoundRect(
                ground.copy(alpha = markerAlpha), Offset(mx - outer / 2f, 0f),
                Size(outer, bottom), radius,
            )
            drawRoundRect(
                markerColor.copy(alpha = markerAlpha), Offset(mx - inner / 2f, 3.dp.toPx()),
                Size(inner, bottom - 6.dp.toPx()), radius,
            )
        }
    }
}

private const val MARKER_OVERSHOOT_DP = 16
private const val STRIP_HEIGHT_DP = 96
private const val STRIP_TOTAL_HEIGHT_DP = MARKER_OVERSHOOT_DP + STRIP_HEIGHT_DP + 8
