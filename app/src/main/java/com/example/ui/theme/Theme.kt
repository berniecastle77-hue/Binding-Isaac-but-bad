package com.example.ui.theme

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.unit.dp

private val CryptDarkColorScheme = darkColorScheme(
    primary = TearCyan,
    onPrimary = CryptVoid,
    primaryContainer = TearCyanDark,
    onPrimaryContainer = ParchmentBone,
    secondary = CandleGold,
    onSecondary = CryptVoid,
    secondaryContainer = CryptSurfaceElevated,
    onSecondaryContainer = CandleGoldSoft,
    tertiary = BloodCrimson,
    onTertiary = ParchmentBone,
    background = CryptVoid,
    onBackground = ParchmentBone,
    surface = CryptSurface,
    onSurface = ParchmentBone,
    surfaceVariant = CryptSurfaceElevated,
    onSurfaceVariant = ParchmentMuted,
    outline = CryptBorder,
    outlineVariant = CryptOutlineSoft,
    error = BloodCrimson,
    onError = ParchmentBone,
)

private val CryptShapes = Shapes(
    small = RoundedCornerShape(8.dp),
    medium = RoundedCornerShape(14.dp),
    large = RoundedCornerShape(20.dp),
)

@Composable
fun CriptaDeLagrimasTheme(
    content: @Composable () -> Unit,
) {
    MaterialTheme(
        colorScheme = CryptDarkColorScheme,
        typography = Typography,
        shapes = CryptShapes,
        content = content,
    )
}
