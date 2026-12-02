package com.guitartrainer.tuner

import androidx.compose.animation.core.CubicBezierEasing
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.LifecycleResumeEffect
import com.guitartrainer.R
import com.guitartrainer.ui.LocalStateColors
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.roundToInt

/**
 * The tuner screen in all its states (FR-004 to FR-011). Stateless: the caller passes the
 * [TunerUiState] and the three actions.
 */
@Composable
fun TunerScreen(
    state: TunerUiState,
    onRequestPermission: () -> Unit,
    onOpenSettings: () -> Unit,
    onRetry: () -> Unit,
    modifier: Modifier = Modifier,
) {
    // The screen stays on only while the tuner can be heard and seen (FR-027).
    if (state !is TunerUiState.NeedsPermission) KeepScreenOn()

    Surface(modifier.fillMaxSize(), color = MaterialTheme.colorScheme.background) {
        when (state) {
            is TunerUiState.NeedsPermission ->
                if (state.permanentlyDenied) {
                    MessagePane(
                        title = stringResource(R.string.permission_denied_title),
                        body = stringResource(R.string.permission_blocked_explanation),
                        action = stringResource(R.string.permission_open_settings),
                        onAction = onOpenSettings,
                    )
                } else {
                    MessagePane(
                        title = stringResource(R.string.permission_title),
                        body = stringResource(R.string.permission_explanation),
                        action = stringResource(R.string.permission_grant),
                        onAction = onRequestPermission,
                    )
                }

            TunerUiState.MicUnavailable -> MessagePane(
                title = stringResource(R.string.mic_unavailable_title),
                body = stringResource(R.string.mic_unavailable_explanation),
                action = stringResource(R.string.mic_unavailable_retry),
                onAction = onRetry,
            )

            is TunerUiState.Resting -> TunerPane(reading = null)
            is TunerUiState.Reading -> TunerPane(reading = state)
        }
    }
}

@Composable
private fun KeepScreenOn() {
    val view = LocalView.current
    LifecycleResumeEffect(view) {
        view.keepScreenOn = true
        onPauseOrDispose { view.keepScreenOn = false }
    }
}

@Composable
private fun TunerPane(reading: TunerUiState.Reading?) {
    // Keep the last reading so the note fades out instead of vanishing when the string stops.
    var last by remember { mutableStateOf(reading) }
    if (reading != null) last = reading

    // The note is stamped in: a short settle from slightly large with an exponential ease-out.
    // With "Remove animations" on, Compose makes this instant.
    val stamp by animateFloatAsState(
        if (reading != null) 1f else 0f,
        tween(140, easing = CubicBezierEasing(0.16f, 1f, 0.3f, 1f)),
        label = "stamp",
    )

    Column(
        Modifier
            .fillMaxSize()
            .windowInsetsPadding(WindowInsets.safeDrawing)
            .padding(top = 8.dp, bottom = 16.dp),
    ) {
        // Reference line. The debug-only controls (T052, T043) get the right-hand end of this row.
        Row(
            Modifier
                .fillMaxWidth()
                .heightIn(min = 48.dp)
                .padding(horizontal = 24.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(
                stringResource(R.string.tuner_reference),
                style = MaterialTheme.typography.labelLarge,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }

        BoxWithConstraints(
            Modifier
                .weight(1f)
                .fillMaxWidth()
                .padding(horizontal = 24.dp),
            contentAlignment = Alignment.Center,
        ) {
            val density = LocalDensity.current
            val maxW = with(density) { maxWidth.toPx() }
            val maxH = with(density) { maxHeight.toPx() }
            RestingBlock(Modifier.alpha(1f - stamp))
            last?.let {
                ReadingBlock(
                    it, maxW, maxH,
                    Modifier.graphicsLayer {
                        alpha = stamp
                        // Lands from slightly large on entry; the exit is a plain fade.
                        val k = if (reading != null) 1f + 0.06f * (1f - stamp) else 1f
                        scaleX = k
                        scaleY = k
                    },
                )
            }
        }

        TuningStrip(
            cents = reading?.cents,
            inTune = reading?.inTune == true,
            modifier = Modifier.testTag("tuner_strip"),
        )
        Spacer(Modifier.height(8.dp))
        ZoneWords(reading)
    }
}

@Composable
private fun RestingBlock(modifier: Modifier = Modifier) {
    Column(
        modifier.testTag("tuner_resting"),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(
            stringResource(R.string.tuner_resting_title),
            style = MaterialTheme.typography.headlineMedium,
            color = MaterialTheme.colorScheme.onSurface,
            textAlign = TextAlign.Center,
        )
        Text(
            stringResource(R.string.tuner_resting_hint),
            style = MaterialTheme.typography.bodyLarge,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            textAlign = TextAlign.Center,
        )
    }
}

@Composable
private fun ReadingBlock(
    reading: TunerUiState.Reading,
    maxWidthPx: Float,
    maxHeightPx: Float,
    modifier: Modifier = Modifier,
) {
    val states = LocalStateColors.current
    val tone = when {
        reading.inTune -> states.inTune
        reading.cents < 0f -> states.flat
        else -> states.sharp
    }
    val cents = displayCents(reading)
    val deviation = when {
        reading.inTune -> stringResource(R.string.tuner_deviation_in_tune)
        reading.cents < 0f -> stringResource(R.string.tuner_deviation_flat, abs(cents))
        else -> stringResource(R.string.tuner_deviation_sharp, abs(cents))
    }
    val spoken = stringResource(
        R.string.tuner_reading_description,
        reading.note + reading.octave,
        deviation,
    )

    // The type sizes are the design's; the available space and the system font scale can only
    // shrink them (large fonts, small windows), never grow them.
    val density = LocalDensity.current
    val noteStyle = MaterialTheme.typography.displayLarge
    val centsStyle = MaterialTheme.typography.displayMedium
    val notePx = minOf(with(density) { noteStyle.fontSize.toPx() }, maxWidthPx / 1.4f, maxHeightPx * 0.5f)
    val centsPx = minOf(with(density) { centsStyle.fontSize.toPx() }, maxHeightPx * 0.2f)
    val noteSp = with(density) { notePx.toSp() }
    val centsSp = with(density) { centsPx.toSp() }
    val octaveSp = with(density) { (notePx * 0.33f).toSp() }
    val octaveLift = with(density) { (notePx * 0.12f).toDp() }
    // The number never changes width, so "-9" to "-15" does not shove the unit sideways.
    val centsSlot = with(density) { (centsPx * 1.45f).toDp() }

    Column(
        modifier.clearAndSetSemantics { contentDescription = spoken },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Row(verticalAlignment = Alignment.Bottom) {
            Text(
                reading.note,
                style = noteStyle.copy(fontSize = noteSp, lineHeight = noteSp),
                // In tune is carried by the note as well as the strip.
                color = if (reading.inTune) states.inTune else MaterialTheme.colorScheme.onSurface,
                maxLines = 1,
                softWrap = false,
            )
            Text(
                reading.octave.toString(),
                style = MaterialTheme.typography.displaySmall.copy(fontSize = octaveSp, lineHeight = octaveSp),
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.padding(start = 4.dp, bottom = octaveLift),
            )
        }
        Row(verticalAlignment = Alignment.Bottom, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(
                signedCents(cents),
                style = centsStyle.copy(fontSize = centsSp, lineHeight = centsSp),
                color = tone,
                textAlign = TextAlign.End,
                maxLines = 1,
                softWrap = false,
                modifier = Modifier.width(centsSlot),
            )
            Text(
                stringResource(R.string.tuner_cents_unit),
                style = MaterialTheme.typography.titleLarge,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.padding(bottom = 10.dp),
            )
        }
    }
}

/**
 * Whole cents for the display. Out of tune always shows at least 4 (rounded up) and in tune at
 * most 3 (rounded), so the number never contradicts the in-tune state at the ±3 boundary.
 */
internal fun displayCents(reading: TunerUiState.Reading): Int {
    val magnitude = abs(reading.cents)
    val whole = if (reading.inTune) magnitude.roundToInt() else ceil(magnitude).toInt()
    return if (reading.cents < 0f) -whole else whole
}

internal fun signedCents(cents: Int): String = when {
    cents > 0 -> "+$cents"
    cents < 0 -> "−${-cents}"  // a real minus sign, the same width as the plus
    else -> "0"
}

/** The three zone words under the strip; the active one is lit. */
@Composable
private fun ZoneWords(reading: TunerUiState.Reading?) {
    val states = LocalStateColors.current
    val dim = MaterialTheme.colorScheme.onSurfaceVariant
    val flatOn = reading != null && !reading.inTune && reading.cents < 0f
    val sharpOn = reading != null && !reading.inTune && reading.cents > 0f
    val tunedOn = reading?.inTune == true

    Row(Modifier.fillMaxWidth().padding(horizontal = 24.dp)) {
        ZoneWord(stringResource(R.string.tuner_flat), flatOn, states.flat, dim, TextAlign.Start, Modifier.weight(1f))
        ZoneWord(stringResource(R.string.tuner_in_tune), tunedOn, states.inTune, dim, TextAlign.Center, Modifier.weight(1f))
        ZoneWord(stringResource(R.string.tuner_sharp), sharpOn, states.sharp, dim, TextAlign.End, Modifier.weight(1f))
    }
}

@Composable
private fun ZoneWord(text: String, on: Boolean, lit: Color, dim: Color, align: TextAlign, modifier: Modifier) {
    Text(
        text,
        modifier = modifier.clearAndSetSemantics { },
        style = MaterialTheme.typography.titleLarge,
        color = if (on) lit else dim.copy(alpha = 0.7f),
        textAlign = align,
        maxLines = 1,
    )
}

/** Permission and microphone problems: one message, one action. */
@Composable
private fun MessagePane(title: String, body: String, action: String, onAction: () -> Unit) {
    Column(
        Modifier
            .fillMaxSize()
            .windowInsetsPadding(WindowInsets.safeDrawing)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 24.dp, vertical = 24.dp),
        verticalArrangement = Arrangement.Center,
    ) {
        Text(
            title,
            style = MaterialTheme.typography.headlineMedium,
            color = MaterialTheme.colorScheme.onSurface,
        )
        Spacer(Modifier.height(16.dp))
        Text(
            body,
            style = MaterialTheme.typography.bodyLarge,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        Spacer(Modifier.height(32.dp))
        Button(
            onClick = onAction,
            modifier = Modifier
                .fillMaxWidth()
                .heightIn(min = 56.dp),
            colors = ButtonDefaults.buttonColors(),
        ) {
            Text(action, style = MaterialTheme.typography.titleMedium)
        }
    }
}
