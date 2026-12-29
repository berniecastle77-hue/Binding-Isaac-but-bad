package com.example.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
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
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.example.R
import com.example.game.GameUiSnapshot
import com.example.ui.theme.BloodCrimson
import com.example.ui.theme.CandleGold
import com.example.ui.theme.CryptBorder
import com.example.ui.theme.CryptSurface
import com.example.ui.theme.CryptSurfaceElevated
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.ParchmentBone
import com.example.ui.theme.ParchmentMuted
import com.example.ui.theme.TearCyan
import java.util.Locale

@Composable
fun PauseOverlay(
    snapshot: GameUiSnapshot,
    onResume: () -> Unit,
    onRestart: () -> Unit,
    onMenu: () -> Unit,
    onToggleSound: () -> Unit,
) {
    OverlayScrim {
        Surface(
            color = CryptSurfaceElevated,
            shape = RoundedCornerShape(22.dp),
            border = BorderStroke(1.5.dp, CryptBorder),
            modifier = Modifier
                .widthIn(max = 380.dp)
                .fillMaxWidth(0.9f),
        ) {
            Column(
                modifier = Modifier
                    .padding(20.dp)
                    .verticalScroll(rememberScrollState()),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Text(
                    text = stringResource(R.string.pause_title),
                    style = MaterialTheme.typography.headlineLarge,
                    color = CandleGold,
                )

                // Compact run stats grid
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceEvenly,
                ) {
                    MiniStat(stringResource(R.string.stat_damage), String.format(Locale.US, "%.1f", snapshot.playerDamage), CandleGold)
                    MiniStat(stringResource(R.string.stat_tears), String.format(Locale.US, "%.1f", snapshot.playerFireRate), TearCyan)
                    MiniStat(stringResource(R.string.stat_speed), String.format(Locale.US, "%.1f", snapshot.playerSpeed), ParchmentBone)
                }

                HorizontalDivider(color = CryptBorder)

                Text(
                    text = stringResource(R.string.pause_items),
                    style = MaterialTheme.typography.titleMedium,
                    color = ParchmentBone,
                    modifier = Modifier.align(Alignment.Start),
                )
                if (snapshot.relics.isEmpty()) {
                    Text(
                        text = stringResource(R.string.pause_no_items),
                        style = MaterialTheme.typography.bodyMedium,
                        color = ParchmentMuted,
                    )
                } else {
                    Column(
                        modifier = Modifier.fillMaxWidth(),
                        verticalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        for (relic in snapshot.relics) {
                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(8.dp),
                            ) {
                                Box(
                                    modifier = Modifier
                                        .size(10.dp)
                                        .clip(CircleShape)
                                        .background(relic.accentColor),
                                )
                                Text(
                                    text = "${relic.title} (${relic.shortEffect})",
                                    style = MaterialTheme.typography.bodyMedium,
                                    color = ParchmentBone,
                                )
                            }
                        }
                    }
                }

                Spacer(Modifier.height(4.dp))

                Button(
                    onClick = onResume,
                    shape = RoundedCornerShape(12.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = TearCyan, contentColor = CryptVoid),
                    modifier = Modifier
                        .testTag("resume_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Text(stringResource(R.string.pause_resume), style = MaterialTheme.typography.labelLarge)
                }

                OutlinedButton(
                    onClick = onToggleSound,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                    modifier = Modifier
                        .testTag("pause_sound_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Icon(
                        imageVector = if (snapshot.soundEnabled) Icons.AutoMirrored.Filled.VolumeUp else Icons.AutoMirrored.Filled.VolumeOff,
                        contentDescription = null,
                        tint = if (snapshot.soundEnabled) TearCyan else ParchmentMuted,
                        modifier = Modifier.size(18.dp),
                    )
                    Spacer(Modifier.size(8.dp))
                    Text(
                        text = stringResource(if (snapshot.soundEnabled) R.string.menu_sound_on else R.string.menu_sound_off),
                        style = MaterialTheme.typography.bodyMedium,
                        color = ParchmentBone,
                    )
                }

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    OutlinedButton(
                        onClick = onRestart,
                        shape = RoundedCornerShape(12.dp),
                        border = BorderStroke(1.dp, CryptBorder),
                        modifier = Modifier
                            .testTag("pause_restart_button")
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(
                            text = stringResource(R.string.pause_restart),
                            style = MaterialTheme.typography.labelSmall,
                            color = CandleGold,
                            maxLines = 1,
                        )
                    }
                    OutlinedButton(
                        onClick = onMenu,
                        shape = RoundedCornerShape(12.dp),
                        border = BorderStroke(1.dp, CryptBorder),
                        modifier = Modifier
                            .testTag("pause_menu_button")
                            .weight(1f)
                            .height(48.dp),
                    ) {
                        Text(
                            text = stringResource(R.string.pause_menu),
                            style = MaterialTheme.typography.labelSmall,
                            color = ParchmentMuted,
                            maxLines = 1,
                        )
                    }
                }
            }
        }
    }
}

@Composable
fun GameOverOverlay(
    snapshot: GameUiSnapshot,
    onRetry: () -> Unit,
    onMenu: () -> Unit,
) {
    OverlayScrim {
        Surface(
            color = CryptSurface,
            shape = RoundedCornerShape(22.dp),
            border = BorderStroke(1.5.dp, BloodCrimson.copy(alpha = 0.7f)),
            modifier = Modifier
                .widthIn(max = 380.dp)
                .fillMaxWidth(0.9f),
        ) {
            Column(
                modifier = Modifier.padding(24.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Text(
                    text = stringResource(R.string.gameover_title),
                    style = MaterialTheme.typography.headlineLarge,
                    color = BloodCrimson,
                    textAlign = TextAlign.Center,
                )
                Text(
                    text = stringResource(R.string.gameover_subtitle),
                    style = MaterialTheme.typography.bodyMedium,
                    color = ParchmentMuted,
                    textAlign = TextAlign.Center,
                )
                if (snapshot.newRecord) {
                    Surface(
                        color = CandleGold.copy(alpha = 0.16f),
                        shape = RoundedCornerShape(8.dp),
                        border = BorderStroke(1.dp, CandleGold),
                    ) {
                        Row(
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 4.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp),
                        ) {
                            Icon(Icons.Filled.EmojiEvents, null, tint = CandleGold, modifier = Modifier.size(16.dp))
                            Text(
                                text = stringResource(R.string.gameover_new_record),
                                style = MaterialTheme.typography.labelSmall,
                                color = CandleGold,
                            )
                        }
                    }
                }

                HorizontalDivider(color = CryptBorder)
                ResultRow(stringResource(R.string.gameover_floor), "${snapshot.floor} (${snapshot.biome.label})")
                ResultRow(stringResource(R.string.gameover_enemies), snapshot.enemiesKilled.toString())
                ResultRow(stringResource(R.string.gameover_score), snapshot.score.toString())
                ResultRow(stringResource(R.string.gameover_best), snapshot.bestScore.toString())

                Spacer(Modifier.height(6.dp))

                Button(
                    onClick = onRetry,
                    shape = RoundedCornerShape(12.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = TearCyan, contentColor = CryptVoid),
                    modifier = Modifier
                        .testTag("retry_button")
                        .fillMaxWidth()
                        .height(50.dp),
                ) {
                    Text(stringResource(R.string.gameover_retry), style = MaterialTheme.typography.labelLarge)
                }

                OutlinedButton(
                    onClick = onMenu,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                    modifier = Modifier
                        .testTag("gameover_menu_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Text(stringResource(R.string.pause_menu), style = MaterialTheme.typography.labelLarge, color = ParchmentBone)
                }
            }
        }
    }
}

@Composable
fun FloorClearOverlay(
    snapshot: GameUiSnapshot,
    onContinue: () -> Unit,
    onMenu: () -> Unit,
) {
    OverlayScrim {
        Surface(
            color = CryptSurfaceElevated,
            shape = RoundedCornerShape(22.dp),
            border = BorderStroke(1.5.dp, CandleGold),
            modifier = Modifier
                .widthIn(max = 380.dp)
                .fillMaxWidth(0.9f),
        ) {
            Column(
                modifier = Modifier.padding(24.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Icon(
                    imageVector = Icons.Filled.EmojiEvents,
                    contentDescription = null,
                    tint = CandleGold,
                    modifier = Modifier.size(42.dp),
                )
                Text(
                    text = stringResource(R.string.victory_title),
                    style = MaterialTheme.typography.headlineMedium,
                    color = CandleGold,
                    textAlign = TextAlign.Center,
                )
                Text(
                    text = stringResource(R.string.victory_subtitle),
                    style = MaterialTheme.typography.bodyMedium,
                    color = ParchmentMuted,
                    textAlign = TextAlign.Center,
                )
                ResultRow(stringResource(R.string.gameover_score), snapshot.score.toString())
                ResultRow(stringResource(R.string.gameover_enemies), snapshot.enemiesKilled.toString())
                Spacer(Modifier.height(6.dp))
                Button(
                    onClick = onContinue,
                    shape = RoundedCornerShape(12.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = CandleGold, contentColor = CryptVoid),
                    modifier = Modifier
                        .testTag("continue_descend_button")
                        .fillMaxWidth()
                        .height(50.dp),
                ) {
                    Text(stringResource(R.string.victory_continue), style = MaterialTheme.typography.labelLarge)
                }
                OutlinedButton(
                    onClick = onMenu,
                    shape = RoundedCornerShape(12.dp),
                    border = BorderStroke(1.dp, CryptBorder),
                    modifier = Modifier
                        .testTag("victory_menu_button")
                        .fillMaxWidth()
                        .height(48.dp),
                ) {
                    Text(stringResource(R.string.victory_menu), style = MaterialTheme.typography.labelLarge, color = ParchmentBone)
                }
            }
        }
    }
}

@Composable
private fun OverlayScrim(content: @Composable () -> Unit) {
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(CryptVoid.copy(alpha = 0.78f)),
        contentAlignment = Alignment.Center,
    ) {
        content()
    }
}

@Composable
private fun MiniStat(label: String, value: String, color: Color) {
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Text(text = label, style = MaterialTheme.typography.labelSmall, color = ParchmentMuted)
        Text(text = value, style = MaterialTheme.typography.titleMedium, color = color)
    }
}

@Composable
private fun ResultRow(label: String, value: String) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(text = label, style = MaterialTheme.typography.bodyMedium, color = ParchmentMuted)
        Text(text = value, style = MaterialTheme.typography.labelMedium, color = ParchmentBone)
    }
}
