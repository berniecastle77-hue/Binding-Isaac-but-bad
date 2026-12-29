package com.example.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Key
import androidx.compose.material.icons.filled.LocalFireDepartment
import androidx.compose.material.icons.filled.MonetizationOn
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.minimumInteractiveComponentSize
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.R
import com.example.game.MinimapRoomInfo
import com.example.game.RelicId
import com.example.game.RoomType
import com.example.ui.theme.BloodCrimson
import com.example.ui.theme.CandleGold
import com.example.ui.theme.CryptBorder
import com.example.ui.theme.CryptSurface
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.ParchmentBone
import com.example.ui.theme.ParchmentMuted
import com.example.ui.theme.ShopEmerald
import com.example.ui.theme.SoulBlue
import com.example.ui.theme.TearCyan

@Composable
fun HeartsBar(
    hp: Int,
    maxHp: Int,
    soulHp: Int,
    modifier: Modifier = Modifier,
) {
    val heartDesc = stringResource(R.string.cd_player_heart)
    val redContainers = (maxHp + 1) / 2
    val soulContainers = (soulHp + 1) / 2
    Row(
        modifier = modifier.semantics { contentDescription = "$heartDesc: ${hp / 2f}" },
        horizontalArrangement = Arrangement.spacedBy(3.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        for (i in 0 until redContainers) {
            val fillLevel = (hp - i * 2).coerceIn(0, 2)
            HeartGlyph(fillLevel = fillLevel, fillColor = BloodCrimson)
        }
        for (i in 0 until soulContainers) {
            val fillLevel = (soulHp - i * 2).coerceIn(0, 2)
            HeartGlyph(fillLevel = fillLevel, fillColor = SoulBlue)
        }
    }
}

@Composable
private fun HeartGlyph(fillLevel: Int, fillColor: Color) {
    Canvas(modifier = Modifier.size(18.dp)) {
        val w = size.width
        val h = size.height
        val cx = w / 2f
        val cy = h / 2f
        val r = minOf(w, h) * 0.44f
        val path = Path().apply {
            moveTo(cx, cy + r * 0.85f)
            cubicTo(cx - r * 1.35f, cy + r * 0.1f, cx - r * 1.08f, cy - r * 0.98f, cx, cy - r * 0.28f)
            cubicTo(cx + r * 1.08f, cy - r * 0.98f, cx + r * 1.35f, cy + r * 0.1f, cx, cy + r * 0.85f)
            close()
        }
        drawPath(path, color = Color(0xFF2B1A19))
        if (fillLevel == 2) {
            drawPath(path, color = fillColor)
            drawCircle(Color.White.copy(alpha = 0.45f), r * 0.18f, Offset(cx - r * 0.34f, cy - r * 0.22f))
        } else if (fillLevel == 1) {
            val halfPath = Path().apply {
                moveTo(cx, cy + r * 0.85f)
                cubicTo(cx - r * 1.35f, cy + r * 0.1f, cx - r * 1.08f, cy - r * 0.98f, cx, cy - r * 0.28f)
                close()
            }
            drawPath(halfPath, color = fillColor)
        }
        drawPath(path, color = Color(0xFF0E0908), style = Stroke(1.6f))
    }
}

@Composable
fun ResourceCounters(
    coins: Int,
    bombs: Int,
    keys: Int,
    score: Int,
    floor: Int,
    modifier: Modifier = Modifier,
) {
    Row(
        modifier = modifier,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        ResourceChip(icon = Icons.Filled.MonetizationOn, tint = CandleGold, value = coins.toString())
        ResourceChip(icon = Icons.Filled.LocalFireDepartment, tint = Color(0xFFFF9E64), value = bombs.toString())
        ResourceChip(icon = Icons.Filled.Key, tint = ParchmentBone, value = keys.toString())
        Text(
            text = "P$floor · $score",
            style = MaterialTheme.typography.labelSmall,
            color = ParchmentMuted,
            maxLines = 1,
        )
    }
}

@Composable
private fun ResourceChip(
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    tint: Color,
    value: String,
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Icon(
            imageVector = icon,
            contentDescription = null,
            tint = tint,
            modifier = Modifier.size(14.dp),
        )
        Text(
            text = value,
            style = MaterialTheme.typography.labelMedium,
            color = ParchmentBone,
            maxLines = 1,
        )
    }
}

@Composable
fun DungeonMinimap(
    rooms: List<MinimapRoomInfo>,
    modifier: Modifier = Modifier,
) {
    val desc = stringResource(R.string.cd_minimap)
    Box(
        modifier = modifier
            .size(width = 78.dp, height = 62.dp)
            .clip(RoundedCornerShape(10.dp))
            .background(CryptSurface.copy(alpha = 0.78f))
            .border(1.dp, CryptBorder.copy(alpha = 0.85f), RoundedCornerShape(10.dp))
            .padding(6.dp)
            .semantics { contentDescription = desc },
    ) {
        Canvas(modifier = Modifier.matchParentSize()) {
            if (rooms.isEmpty()) return@Canvas
            val minX = rooms.minOf { it.x }
            val maxX = rooms.maxOf { it.x }
            val minY = rooms.minOf { it.y }
            val maxY = rooms.maxOf { it.y }
            val cols = (maxX - minX + 1).coerceAtLeast(1)
            val rows = (maxY - minY + 1).coerceAtLeast(1)
            val step = minOf(size.width / cols, size.height / rows)
            val rw = step * 0.82f
            val rh = step * 0.68f
            val ox = (size.width - cols * step) / 2f
            val oy = (size.height - rows * step) / 2f

            for (r in rooms) {
                val left = ox + (r.x - minX) * step + (step - rw) / 2f
                val top = oy + (r.y - minY) * step + (step - rh) / 2f
                val fill = when {
                    r.current -> ParchmentBone
                    r.type == RoomType.BOSS -> BloodCrimson
                    r.type == RoomType.TREASURE -> CandleGold
                    r.type == RoomType.SHOP -> ShopEmerald
                    r.visited -> Color(0xFF7D6B60)
                    else -> Color(0xFF3E312B)
                }
                drawRoundRect(
                    color = fill,
                    topLeft = Offset(left, top),
                    size = Size(rw, rh),
                    cornerRadius = CornerRadius(2.5f, 2.5f),
                )
                if (r.current) {
                    drawRoundRect(
                        color = TearCyan,
                        topLeft = Offset(left - 1f, top - 1f),
                        size = Size(rw + 2f, rh + 2f),
                        cornerRadius = CornerRadius(3f, 3f),
                        style = Stroke(1.6f),
                    )
                }
            }
        }
    }
}

@Composable
fun PauseIconButton(onClick: () -> Unit, modifier: Modifier = Modifier) {
    IconButton(
        onClick = onClick,
        modifier = modifier
            .testTag("pause_button")
            .background(CryptSurface.copy(alpha = 0.72f), CircleShape)
            .border(1.dp, CryptBorder.copy(alpha = 0.8f), CircleShape),
    ) {
        Icon(
            imageVector = Icons.Filled.Pause,
            contentDescription = stringResource(R.string.hud_pause),
            tint = ParchmentBone,
            modifier = Modifier.size(22.dp),
        )
    }
}

@Composable
fun BombActionButton(
    bombCount: Int,
    onPlaceBomb: () -> Unit,
    modifier: Modifier = Modifier,
) {
    val enabled = bombCount > 0
    val label = stringResource(R.string.hud_bomb)
    Box(
        modifier = modifier
            .testTag("bomb_button")
            .minimumInteractiveComponentSize()
            .size(58.dp)
            .clip(CircleShape)
            .background(
                if (enabled) CryptSurface.copy(alpha = 0.86f) else CryptSurface.copy(alpha = 0.42f)
            )
            .border(
                width = 2.dp,
                color = if (enabled) CandleGold.copy(alpha = 0.85f) else CryptBorder.copy(alpha = 0.5f),
                shape = CircleShape,
            )
            .clickable(enabled = enabled, onClick = onPlaceBomb)
            .semantics { contentDescription = "$label: $bombCount" },
        contentAlignment = Alignment.Center,
    ) {
        Column(horizontalAlignment = Alignment.CenterHorizontally) {
            Icon(
                imageVector = Icons.Filled.LocalFireDepartment,
                contentDescription = null,
                tint = if (enabled) Color(0xFFFF9E64) else ParchmentMuted.copy(alpha = 0.4f),
                modifier = Modifier.size(22.dp),
            )
            Text(
                text = bombCount.toString(),
                style = MaterialTheme.typography.labelSmall,
                color = if (enabled) CandleGold else ParchmentMuted.copy(alpha = 0.4f),
                fontWeight = FontWeight.Bold,
            )
        }
    }
}

@Composable
fun BossHealthBar(
    bossName: String?,
    ratio: Float,
    modifier: Modifier = Modifier,
) {
    AnimatedVisibility(
        visible = bossName != null && ratio > 0f,
        enter = fadeIn(),
        exit = fadeOut(),
        modifier = modifier,
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth(0.72f)
                .background(CryptVoid.copy(alpha = 0.72f), RoundedCornerShape(10.dp))
                .border(1.dp, BloodCrimson.copy(alpha = 0.6f), RoundedCornerShape(10.dp))
                .padding(horizontal = 12.dp, vertical = 5.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Text(
                text = bossName.orEmpty().uppercase(),
                style = MaterialTheme.typography.labelSmall,
                color = ParchmentBone,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            Spacer(Modifier.height(3.dp))
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(8.dp)
                    .clip(RoundedCornerShape(4.dp))
                    .background(Color(0xFF2B1214)),
            ) {
                Box(
                    modifier = Modifier
                        .fillMaxWidth(ratio.coerceIn(0f, 1f))
                        .height(8.dp)
                        .clip(RoundedCornerShape(4.dp))
                        .background(BloodCrimson),
                )
            }
        }
    }
}

@Composable
fun RelicAcquiredBanner(relic: RelicId?, modifier: Modifier = Modifier) {
    AnimatedVisibility(
        visible = relic != null,
        enter = slideInVertically { -it } + fadeIn(),
        exit = slideOutVertically { -it } + fadeOut(),
        modifier = modifier,
    ) {
        if (relic != null) {
            Surface(
                color = CryptSurface.copy(alpha = 0.94f),
                shape = RoundedCornerShape(14.dp),
                border = androidx.compose.foundation.BorderStroke(1.5.dp, relic.accentColor),
                tonalElevation = 6.dp,
            ) {
                Row(
                    modifier = Modifier.padding(horizontal = 16.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    Box(
                        modifier = Modifier
                            .size(14.dp)
                            .clip(CircleShape)
                            .background(relic.accentColor),
                    )
                    Column {
                        Text(
                            text = relic.title,
                            style = MaterialTheme.typography.labelLarge.copy(fontSize = 14.sp),
                            color = relic.accentColor,
                        )
                        Text(
                            text = relic.description,
                            style = MaterialTheme.typography.bodyMedium,
                            color = ParchmentBone,
                        )
                    }
                }
            }
        }
    }
}

@Composable
fun FloorAnnouncementBanner(text: String?, modifier: Modifier = Modifier) {
    AnimatedVisibility(
        visible = text != null,
        enter = fadeIn(),
        exit = fadeOut(),
        modifier = modifier,
    ) {
        if (text != null) {
            Box(
                modifier = Modifier
                    .background(CryptVoid.copy(alpha = 0.78f), RoundedCornerShape(12.dp))
                    .border(1.dp, CandleGold.copy(alpha = 0.55f), RoundedCornerShape(12.dp))
                    .padding(horizontal = 20.dp, vertical = 8.dp),
            ) {
                Text(
                    text = text.uppercase(),
                    style = MaterialTheme.typography.headlineMedium.copy(fontSize = 17.sp),
                    color = CandleGold,
                )
            }
        }
    }
}
