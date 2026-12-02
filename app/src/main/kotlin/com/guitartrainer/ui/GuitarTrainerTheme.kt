package com.guitartrainer.ui

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp
import com.guitartrainer.R

/**
 * The three tape-box state hues. They carry flat, sharp and in tune on the strip, always paired
 * with position and words, never alone.
 */
@Immutable
class StateColors(val flat: Color, val sharp: Color, val inTune: Color)

val LocalStateColors = staticCompositionLocalOf {
    StateColors(Color.Unspecified, Color.Unspecified, Color.Unspecified)
}

private val Condensed = FontFamily(
    Font(R.font.barlow_condensed_semibold, FontWeight.SemiBold),
    Font(R.font.barlow_condensed_bold, FontWeight.Bold),
)

private val Ink = Color(0xFF14161A)
private val Label = Color(0xFFEDEBE4)

private val DarkScheme: ColorScheme = darkColorScheme(
    primary = Label,
    onPrimary = Ink,
    background = Ink,
    onBackground = Label,
    surface = Ink,
    onSurface = Label,
    onSurfaceVariant = Color(0xFFA9ADB4),
    outline = Color(0xFF5A606A),
    outlineVariant = Color(0xFF32363D),
    error = Color(0xFFFF8F4D),
    onError = Ink,
    primaryContainer = Color(0xFF2A2E35),
    onPrimaryContainer = Label,
    secondary = Color(0xFFA9ADB4),
    onSecondary = Ink,
    secondaryContainer = Color(0xFF2A2E35),
    onSecondaryContainer = Label,
    tertiary = Color(0xFF4CD08A),
    onTertiary = Ink,
    tertiaryContainer = Color(0xFF1F3A2D),
    onTertiaryContainer = Label,
    errorContainer = Color(0xFF4A2A18),
    onErrorContainer = Label,
    surfaceVariant = Color(0xFF23272D),
    surfaceContainerLowest = Color(0xFF101215),
    surfaceContainerLow = Color(0xFF171A1E),
    surfaceContainer = Color(0xFF1B1E23),
    surfaceContainerHigh = Color(0xFF21252A),
    surfaceContainerHighest = Color(0xFF2A2E35),
    inverseSurface = Label,
    inverseOnSurface = Ink,
    inversePrimary = Ink,
    scrim = Color(0xFF000000),
)

private val LightScheme: ColorScheme = lightColorScheme(
    primary = Ink,
    onPrimary = Label,
    background = Color(0xFFE9ECEF),
    onBackground = Ink,
    surface = Color(0xFFE9ECEF),
    onSurface = Ink,
    onSurfaceVariant = Color(0xFF454B54),
    outline = Color(0xFF7C838D),
    outlineVariant = Color(0xFFC3C8CE),
    error = Color(0xFFB3410A),
    onError = Color(0xFFFFFFFF),
    primaryContainer = Color(0xFFD5D9DE),
    onPrimaryContainer = Ink,
    secondary = Color(0xFF454B54),
    onSecondary = Color(0xFFFFFFFF),
    secondaryContainer = Color(0xFFD5D9DE),
    onSecondaryContainer = Ink,
    tertiary = Color(0xFF16784A),
    onTertiary = Color(0xFFFFFFFF),
    tertiaryContainer = Color(0xFFC6E8D5),
    onTertiaryContainer = Ink,
    errorContainer = Color(0xFFF6D6C4),
    onErrorContainer = Ink,
    surfaceVariant = Color(0xFFDDE1E5),
    surfaceContainerLowest = Color(0xFFF4F6F8),
    surfaceContainerLow = Color(0xFFEEF0F3),
    surfaceContainer = Color(0xFFE5E8EB),
    surfaceContainerHigh = Color(0xFFDDE1E5),
    surfaceContainerHighest = Color(0xFFD5D9DE),
    inverseSurface = Ink,
    inverseOnSurface = Label,
    inversePrimary = Label,
    scrim = Color(0xFF000000),
)

private val DarkStates = StateColors(
    flat = Color(0xFF6C9BFF),
    sharp = Color(0xFFFF8F4D),
    inTune = Color(0xFF4CD08A),
)

private val LightStates = StateColors(
    flat = Color(0xFF1F5BD8),
    sharp = Color(0xFFB8480A),
    inTune = Color(0xFF16784A),
)

// The note and the cents are stamped in the condensed face; everything else keeps Material 3's
// type scale and the system face.
private val GtTypography = Typography().let { base ->
    base.copy(
        displayLarge = TextStyle(
            fontFamily = Condensed, fontWeight = FontWeight.Bold,
            fontSize = 168.sp, lineHeight = 168.sp, letterSpacing = (-1).sp,
        ),
        displayMedium = TextStyle(
            fontFamily = Condensed, fontWeight = FontWeight.Bold,
            fontSize = 64.sp, lineHeight = 68.sp, fontFeatureSettings = "tnum",
        ),
        displaySmall = TextStyle(
            fontFamily = Condensed, fontWeight = FontWeight.Bold,
            fontSize = 56.sp, lineHeight = 56.sp, fontFeatureSettings = "tnum",
        ),
        headlineMedium = TextStyle(
            fontFamily = Condensed, fontWeight = FontWeight.SemiBold,
            fontSize = 40.sp, lineHeight = 44.sp,
        ),
        titleLarge = TextStyle(
            fontFamily = Condensed, fontWeight = FontWeight.SemiBold,
            fontSize = 26.sp, lineHeight = 30.sp, letterSpacing = 0.5.sp,
        ),
    )
}

@Composable
fun GuitarTrainerTheme(darkTheme: Boolean = isSystemInDarkTheme(), content: @Composable () -> Unit) {
    // No Dynamic Color: the state hues are the point of the screen and must stay fixed.
    CompositionLocalProvider(LocalStateColors provides if (darkTheme) DarkStates else LightStates) {
        MaterialTheme(
            colorScheme = if (darkTheme) DarkScheme else LightScheme,
            typography = GtTypography,
            content = content,
        )
    }
}
