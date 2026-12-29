package com.example.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.VolumeOff
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.EmojiEvents
import androidx.compose.material.icons.filled.Gamepad
import androidx.compose.material.icons.filled.HelpOutline
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.WaterDrop
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalInspectionMode
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import coil.compose.AsyncImage
import com.example.R
import com.example.game.GameUiSnapshot
import com.example.ui.theme.CandleGold
import com.example.ui.theme.CryptBorder
import com.example.ui.theme.CryptSurface
import com.example.ui.theme.CryptSurfaceElevated
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.ParchmentBone
import com.example.ui.theme.ParchmentMuted
import com.example.ui.theme.TearCyan

@Composable
fun MenuScreen(
    snapshot: GameUiSnapshot,
    onPlay: () -> Unit,
    onToggleSound: () -> Unit,
    onShowHelp: (Boolean) -> Unit,
) {
    var showPspDialog by remember { mutableStateOf(false) }

    val previewPainter = if (LocalInspectionMode.current) {
        painterResource(R.drawable.crypt_hero_banner_1798521412576)
    } else null

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(CryptVoid),
    ) {
        // Atmospheric generated hero dungeon background
        AsyncImage(
            model = R.drawable.crypt_hero_banner_1798521412576,
            contentDescription = stringResource(R.string.cd_hero_art),
            placeholder = previewPainter,
            error = previewPainter,
            contentScale = ContentScale.Crop,
            modifier = Modifier.fillMaxSize(),
        )

        // Deep dramatic gradient scrim for crisp foreground legibility
        Box(
            modifier = Modifier
                .fillMaxSize()
                .background(
                    Brush.verticalGradient(
                        colors = listOf(
                            CryptVoid.copy(alpha = 0.78f),
                            CryptVoid.copy(alpha = 0.48f),
                            CryptVoid.copy(alpha = 0.86f),
                            CryptVoid.copy(alpha = 0.96f),
                        )
                    )
                ),
        )

        // Top right audio toggle
        Box(
            modifier = Modifier
                .fillMaxSize()
                .safeDrawingPadding()
                .padding(horizontal = 16.dp, vertical = 12.dp),
        ) {
            IconButton(
                onClick = onToggleSound,
                modifier = Modifier
                    .align(Alignment.TopEnd)
                    .testTag("sound_toggle_button")
                    .background(CryptSurface.copy(alpha = 0.72f), CircleShape)
                    .border(1.dp, CryptBorder, CircleShape),
            ) {
                Icon(
                    imageVector = if (snapshot.soundEnabled) Icons.AutoMirrored.Filled.VolumeUp else Icons.AutoMirrored.Filled.VolumeOff,
                    contentDescription = stringResource(
                        if (snapshot.soundEnabled) R.string.menu_sound_on else R.string.menu_sound_off
                    ),
                    tint = if (snapshot.soundEnabled) TearCyan else ParchmentMuted,
                )
            }

            // Center title and actions stack
            Column(
                modifier = Modifier
                    .align(Alignment.Center)
                    .widthIn(max = 420.dp)
                    .fillMaxWidth()
                    .verticalScroll(rememberScrollState()),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(14.dp),
            ) {
                Icon(
                    imageVector = Icons.Filled.WaterDrop,
                    contentDescription = null,
                    tint = TearCyan,
                    modifier = Modifier.size(38.dp),
                )

                Text(
                    text = stringResource(R.string.app_name).uppercase(),
                    style = MaterialTheme.typography.displayLarge,
                    color = ParchmentBone,
                    textAlign = TextAlign.Center,
                )

                Text(
                    text = stringResource(R.string.menu_subtitle),
                    style = MaterialTheme.typography.bodyMedium,
                    color = CandleGold,
                    textAlign = TextAlign.Center,
                )

                Spacer(Modifier.height(6.dp))

                // Best run stats bar
                Row(
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    StatBadge(
                        label = stringResource(R.string.menu_best_floor),
                        value = "PISO ${snapshot.bestFloor}",
                        accent = TearCyan,
                    )
                    StatBadge(
                        label = stringResource(R.string.menu_best_score),
                        value = snapshot.bestScore.toString(),
                        accent = CandleGold,
                    )
                }

                Spacer(Modifier.height(10.dp))

                Button(
                    onClick = onPlay,
                    shape = RoundedCornerShape(14.dp),
                    colors = ButtonDefaults.buttonColors(
                        containerColor = TearCyan,
                        contentColor = CryptVoid,
                    ),
                    modifier = Modifier
                        .testTag("play_button")
                        .fillMaxWidth(0.84f)
                        .height(56.dp),
                ) {
                    Icon(
                        imageVector = Icons.Filled.PlayArrow,
                        contentDescription = null,
                        modifier = Modifier.size(26.dp),
                    )
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(R.string.menu_play),
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 18.sp),
                        fontWeight = FontWeight.Bold,
                    )
                }

                OutlinedButton(
                    onClick = { showPspDialog = true },
                    shape = RoundedCornerShape(14.dp),
                    border = BorderStroke(1.dp, CandleGold.copy(alpha = 0.7f)),
                    colors = ButtonDefaults.outlinedButtonColors(
                        containerColor = CryptSurface.copy(alpha = 0.72f),
                        contentColor = CandleGold,
                    ),
                    modifier = Modifier
                        .testTag("export_psp_button")
                        .fillMaxWidth(0.84f)
                        .height(48.dp),
                ) {
                    Icon(
                        imageVector = Icons.Filled.Gamepad,
                        contentDescription = null,
                        tint = CandleGold,
                        modifier = Modifier.size(20.dp),
                    )
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(R.string.psp_button),
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 13.sp),
                    )
                }

                OutlinedButton(
                    onClick = { onShowHelp(true) },
                    shape = RoundedCornerShape(14.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                    colors = ButtonDefaults.outlinedButtonColors(
                        containerColor = CryptSurface.copy(alpha = 0.65f),
                        contentColor = ParchmentBone,
                    ),
                    modifier = Modifier
                        .testTag("help_button")
                        .fillMaxWidth(0.84f)
                        .height(48.dp),
                ) {
                    Icon(
                        imageVector = Icons.Filled.HelpOutline,
                        contentDescription = null,
                        tint = TearCyan,
                        modifier = Modifier.size(20.dp),
                    )
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(R.string.menu_how_to_play),
                        style = MaterialTheme.typography.labelLarge.copy(fontSize = 13.sp),
                    )
                }

                Spacer(Modifier.height(4.dp))

                Text(
                    text = stringResource(R.string.menu_controls_hint),
                    style = MaterialTheme.typography.labelSmall,
                    color = ParchmentMuted,
                    textAlign = TextAlign.Center,
                )
            }
        }
    }

    if (snapshot.showHelp) {
        HelpDialog(onDismiss = { onShowHelp(false) })
    }
    if (showPspDialog) {
        PspExportDialog(onDismiss = { showPspDialog = false })
    }
}

@Composable
private fun StatBadge(label: String, value: String, accent: Color) {
    Surface(
        color = CryptSurface.copy(alpha = 0.78f),
        shape = RoundedCornerShape(12.dp),
        border = BorderStroke(1.dp, CryptBorder),
    ) {
        Row(
            modifier = Modifier.padding(horizontal = 14.dp, vertical = 8.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Icon(
                imageVector = Icons.Filled.EmojiEvents,
                contentDescription = null,
                tint = accent,
                modifier = Modifier.size(16.dp),
            )
            Column {
                Text(
                    text = label,
                    style = MaterialTheme.typography.labelSmall.copy(fontSize = 10.sp),
                    color = ParchmentMuted,
                )
                Text(
                    text = value,
                    style = MaterialTheme.typography.labelMedium,
                    color = ParchmentBone,
                )
            }
        }
    }
}

@Composable
fun HelpDialog(onDismiss: () -> Unit) {
    Dialog(onDismissRequest = onDismiss) {
        Surface(
            color = CryptSurfaceElevated,
            shape = RoundedCornerShape(20.dp),
            border = BorderStroke(1.5.dp, CryptBorder),
        ) {
            Column(
                modifier = Modifier
                    .padding(20.dp)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                Text(
                    text = stringResource(R.string.help_title),
                    style = MaterialTheme.typography.headlineMedium,
                    color = CandleGold,
                )
                HelpBullet(stringResource(R.string.help_move))
                HelpBullet(stringResource(R.string.help_shoot))
                HelpBullet(stringResource(R.string.help_bomb))
                HelpBullet(stringResource(R.string.help_rooms))
                Text(
                    text = stringResource(R.string.help_note),
                    style = MaterialTheme.typography.bodyMedium,
                    color = TearCyan,
                )
                Spacer(Modifier.height(4.dp))
                Surface(
                    color = CryptSurface,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                ) {
                    Column(
                        modifier = Modifier.padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(4.dp),
                    ) {
                        Text(
                            text = stringResource(R.string.menu_note_title),
                            style = MaterialTheme.typography.titleMedium.copy(fontSize = 14.sp),
                            color = CandleGold,
                        )
                        Text(
                            text = stringResource(R.string.menu_note_body),
                            style = MaterialTheme.typography.bodyMedium,
                            color = ParchmentMuted,
                        )
                    }
                }
                Spacer(Modifier.height(6.dp))
                Button(
                    onClick = onDismiss,
                    shape = RoundedCornerShape(12.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = TearCyan, contentColor = CryptVoid),
                    modifier = Modifier
                        .testTag("close_help_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Text(
                        text = stringResource(R.string.menu_close),
                        style = MaterialTheme.typography.labelLarge,
                    )
                }
            }
        }
    }
}

@Composable
private fun HelpBullet(text: String) {
    Row(
        horizontalArrangement = Arrangement.spacedBy(8.dp),
        verticalAlignment = Alignment.Top,
    ) {
        Text("•", color = CandleGold, style = MaterialTheme.typography.bodyLarge)
        Text(text, color = ParchmentBone, style = MaterialTheme.typography.bodyMedium)
    }
}
