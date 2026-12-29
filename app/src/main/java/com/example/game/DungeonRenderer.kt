package com.example.game

import android.graphics.Paint
import android.graphics.Typeface
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.withTransform
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

private data class BiomePalette(
    val floorA: Color,
    val floorB: Color,
    val floorCrack: Color,
    val wallOuter: Color,
    val wallTop: Color,
    val wallFace: Color,
    val wallTrim: Color,
    val torchGlow: Color,
)

private fun paletteFor(biome: FloorBiome): BiomePalette = when (biome) {
    FloorBiome.CELLAR -> BiomePalette(
        floorA = Color(0xFF42332A),
        floorB = Color(0xFF392B23),
        floorCrack = Color(0xFF231914),
        wallOuter = Color(0xFF19120F),
        wallTop = Color(0xFF5A4538),
        wallFace = Color(0xFF30241D),
        wallTrim = Color(0xFF755B4A),
        torchGlow = Color(0xFFFFAE42),
    )
    FloorBiome.CATACOMBS -> BiomePalette(
        floorA = Color(0xFF353740),
        floorB = Color(0xFF2D2F37),
        floorCrack = Color(0xFF1B1C22),
        wallOuter = Color(0xFF13141A),
        wallTop = Color(0xFF4D515E),
        wallFace = Color(0xFF272930),
        wallTrim = Color(0xFF696F80),
        torchGlow = Color(0xFF7DCBFF),
    )
    FloorBiome.DEPTHS -> BiomePalette(
        floorA = Color(0xFF40282E),
        floorB = Color(0xFF352026),
        floorCrack = Color(0xFF1F1115),
        wallOuter = Color(0xFF150B0E),
        wallTop = Color(0xFF5E3942),
        wallFace = Color(0xFF2E1A20),
        wallTrim = Color(0xFF7D4C58),
        torchGlow = Color(0xFFFF6D5A),
    )
}

private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
    textAlign = Paint.Align.CENTER
    typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
}

fun DrawScope.renderDungeonFrame(engine: GameEngine) {
    val room = engine.currentRoom ?: return
    val pal = paletteFor(engine.biome)
    val t = engine.worldTime

    val tilePx = minOf(size.width / WORLD_W, size.height / WORLD_H)
    val roomW = tilePx * WORLD_W
    val roomH = tilePx * WORLD_H
    val shakeX = if (engine.shakeIntensity > 0f) {
        sin(t * 91f) * engine.shakeIntensity * (tilePx / 48f)
    } else 0f
    val shakeY = if (engine.shakeIntensity > 0f) {
        cos(t * 77f) * engine.shakeIntensity * (tilePx / 48f)
    } else 0f
    val ox = (size.width - roomW) / 2f + shakeX
    val oy = (size.height - roomH) / 2f + shakeY

    // Deep surround
    drawRect(color = pal.wallOuter)

    withTransform({
        translate(left = ox, top = oy)
    }) {
        drawWallsAndFloor(room, pal, tilePx, t)
        drawDoors(room, pal, tilePx, t)
        drawDecals(room, tilePx)
        if (room.type == RoomType.START) drawStartFloorRune(tilePx, t)
        if (room.hasTrapdoor) drawTrapdoor(tilePx, t)

        // Obstacles
        for (obs in room.obstacles) {
            drawObstacle(obs, tilePx, t)
        }

        // Pedestal relics
        for (ped in room.pedestals) {
            drawPedestal(ped, tilePx, t)
        }

        // Pickups
        for (pk in room.pickups) {
            drawPickup(pk, tilePx, t)
        }

        // Bombs
        for (b in engine.placedBombs) {
            drawBomb(b, tilePx, t)
        }

        // Enemies sorted subtly by Y for grounded depth
        val sortedEnemies = room.enemies.sortedBy { it.y }
        for (e in sortedEnemies) {
            drawEnemy(e, tilePx, t)
        }

        // Player
        drawPlayer(engine.player, tilePx, t, engine.shootInputX != 0f || engine.shootInputY != 0f)

        // Projectiles
        for (p in engine.projectiles) {
            drawProjectile(p, tilePx)
        }

        // Particles
        for (pt in engine.particles) {
            val alpha = (pt.life / pt.maxLife).coerceIn(0f, 1f)
            drawCircle(
                color = pt.color.copy(alpha = alpha),
                radius = pt.size * tilePx,
                center = Offset(pt.x * tilePx, (pt.y - pt.z * 0.5f) * tilePx),
            )
        }

        // Flickering torchlight & dark gothic vignette
        drawLightingOverlay(pal, tilePx, t, room.type)

        // Floating combat/loot text
        drawFloatingTexts(engine.floatingTexts, tilePx)

        // Damage flash vignette
        if (engine.damageVignette > 0.01f) {
            drawRect(
                brush = Brush.radialGradient(
                    colors = listOf(Color.Transparent, Color(0xFFD93848).copy(alpha = engine.damageVignette * 0.55f)),
                    center = Offset(roomW / 2f, roomH / 2f),
                    radius = roomW * 0.65f,
                ),
                size = Size(roomW, roomH),
            )
        }

        // Room transition fade
        if (engine.transitionAlpha > 0.01f) {
            drawRect(
                color = Color(0xFF0D0807).copy(alpha = engine.transitionAlpha),
                size = Size(roomW, roomH),
            )
        }
    }
}

private fun DrawScope.drawWallsAndFloor(room: Room, pal: BiomePalette, s: Float, t: Float) {
    val rw = WORLD_W * s
    val rh = WORLD_H * s
    val wt = 0.56f * s

    // Outer thick wall stone block
    drawRoundRect(
        color = pal.wallOuter,
        topLeft = Offset.Zero,
        size = Size(rw, rh),
        cornerRadius = CornerRadius(s * 0.18f),
    )

    // Beveled stone top frame
    drawRect(
        color = pal.wallTop,
        topLeft = Offset(s * 0.06f, s * 0.06f),
        size = Size(rw - s * 0.12f, rh - s * 0.12f),
    )

    // Recessed inner vertical wall face
    drawRect(
        color = pal.wallFace,
        topLeft = Offset(s * 0.28f, s * 0.28f),
        size = Size(rw - s * 0.56f, rh - s * 0.56f),
    )

    // Flagstone grid inside playable floor
    val cols = 12
    val rows = 6
    val fx = wt
    val fy = wt
    val fw = rw - wt * 2f
    val fh = rh - wt * 2f
    val cw = fw / cols
    val ch = fh / rows

    drawRect(color = pal.floorCrack, topLeft = Offset(fx, fy), size = Size(fw, fh))

    for (r in 0 until rows) {
        for (c in 0 until cols) {
            val hash = (room.layoutSeed + r * 31 + c * 17) and 0xFF
            val base = if ((r + c) % 2 == 0) pal.floorA else pal.floorB
            val tileColor = when {
                hash % 9 == 0 -> base.copy(
                    red = (base.red * 1.07f).coerceAtMost(1f),
                    green = (base.green * 1.05f).coerceAtMost(1f),
                    blue = (base.blue * 1.05f).coerceAtMost(1f),
                )
                hash % 11 == 0 -> base.copy(
                    red = base.red * 0.92f,
                    green = base.green * 0.92f,
                    blue = base.blue * 0.92f,
                )
                else -> base
            }
            val gap = s * 0.025f
            drawRoundRect(
                color = tileColor,
                topLeft = Offset(fx + c * cw + gap, fy + r * ch + gap),
                size = Size(cw - gap * 2f, ch - gap * 2f),
                cornerRadius = CornerRadius(s * 0.06f),
            )
            // Subtle stone crack line on selected tiles
            if (hash % 7 == 0) {
                val cx = fx + c * cw + cw * 0.25f
                val cy = fy + r * ch + ch * 0.35f
                drawLine(
                    color = pal.floorCrack.copy(alpha = 0.65f),
                    start = Offset(cx, cy),
                    end = Offset(cx + cw * 0.28f, cy + ch * 0.22f),
                    strokeWidth = s * 0.02f,
                )
            }
        }
    }

    // Subtle stone trim border around playable floor
    drawRect(
        color = pal.wallTrim.copy(alpha = 0.55f),
        topLeft = Offset(fx, fy),
        size = Size(fw, fh),
        style = Stroke(width = s * 0.035f),
    )

    // Wall sconces / flickering corner torches
    val flicker = 0.85f + sin(t * 14f) * 0.1f + cos(t * 23f) * 0.05f
    val torches = listOf(
        Offset(s * 0.42f, s * 0.42f),
        Offset(rw - s * 0.42f, s * 0.42f),
        Offset(s * 0.42f, rh - s * 0.42f),
        Offset(rw - s * 0.42f, rh - s * 0.42f),
    )
    for (pt in torches) {
        drawCircle(
            brush = Brush.radialGradient(
                colors = listOf(pal.torchGlow.copy(alpha = 0.38f * flicker), Color.Transparent),
                center = pt,
                radius = s * 2.1f * flicker,
            ),
            radius = s * 2.1f * flicker,
            center = pt,
        )
        drawCircle(color = Color(0xFF1F1613), radius = s * 0.12f, center = pt)
        drawCircle(color = pal.torchGlow, radius = s * 0.07f * flicker, center = pt)
    }
}

private fun DrawScope.drawDoors(room: Room, pal: BiomePalette, s: Float, t: Float) {
    val rw = WORLD_W * s
    val rh = WORLD_H * s
    val doorLen = s * 1.15f
    val doorDepth = s * 0.58f

    for (dir in room.doors) {
        val accent = when (room.type) {
            RoomType.TREASURE -> Color(0xFFE5AB35)
            RoomType.BOSS -> Color(0xFFC42D3E)
            RoomType.SHOP -> Color(0xFF42B56E)
            else -> Color(0xFF8C6244)
        }
        val (rectPos, rectSize) = when (dir) {
            Direction.NORTH -> Offset(rw / 2f - doorLen / 2f, 0f) to Size(doorLen, doorDepth)
            Direction.SOUTH -> Offset(rw / 2f - doorLen / 2f, rh - doorDepth) to Size(doorLen, doorDepth)
            Direction.WEST -> Offset(0f, rh / 2f - doorLen / 2f) to Size(doorDepth, doorLen)
            Direction.EAST -> Offset(rw - doorDepth, rh / 2f - doorLen / 2f) to Size(doorDepth, doorLen)
        }

        // Outer arch frame
        drawRoundRect(
            color = accent,
            topLeft = Offset(rectPos.x - s * 0.07f, rectPos.y - s * 0.07f),
            size = Size(rectSize.width + s * 0.14f, rectSize.height + s * 0.14f),
            cornerRadius = CornerRadius(s * 0.14f),
        )

        if (room.cleared) {
            // Open dark passage with subtle beckoning glow
            drawRoundRect(
                color = Color(0xFF0A0605),
                topLeft = rectPos,
                size = rectSize,
                cornerRadius = CornerRadius(s * 0.08f),
            )
            val pulse = 0.25f + 0.14f * sin(t * 4.5f)
            drawRoundRect(
                color = accent.copy(alpha = pulse),
                topLeft = rectPos,
                size = rectSize,
                cornerRadius = CornerRadius(s * 0.08f),
                style = Stroke(width = s * 0.04f),
            )
        } else {
            // Sealed wood & iron bars during combat
            drawRoundRect(
                color = Color(0xFF3A2418),
                topLeft = rectPos,
                size = rectSize,
                cornerRadius = CornerRadius(s * 0.08f),
            )
            val barColor = Color(0xFF7D7268)
            val horizontal = (dir == Direction.NORTH || dir == Direction.SOUTH)
            for (i in 1..3) {
                if (horizontal) {
                    val bx = rectPos.x + rectSize.width * (i / 4f)
                    drawLine(barColor, Offset(bx, rectPos.y), Offset(bx, rectPos.y + rectSize.height), strokeWidth = s * 0.06f)
                } else {
                    val by = rectPos.y + rectSize.height * (i / 4f)
                    drawLine(barColor, Offset(rectPos.x, by), Offset(rectPos.x + rectSize.width, by), strokeWidth = s * 0.06f)
                }
            }
        }
    }
}

private fun DrawScope.drawStartFloorRune(s: Float, t: Float) {
    val cx = (WORLD_W / 2f) * s
    val cy = (WORLD_H / 2f) * s
    val alpha = 0.18f + 0.05f * sin(t * 2f)
    drawCircle(
        color = Color(0xFFEDE2CF).copy(alpha = alpha),
        radius = s * 1.15f,
        center = Offset(cx, cy),
        style = Stroke(width = s * 0.035f),
    )
    drawCircle(
        color = Color(0xFF5CE1E6).copy(alpha = alpha * 0.9f),
        radius = s * 0.85f,
        center = Offset(cx, cy),
        style = Stroke(width = s * 0.025f),
    )
}

private fun DrawScope.drawTrapdoor(s: Float, t: Float) {
    val cx = (WORLD_W / 2f) * s
    val cy = (WORLD_H / 2f - 0.55f) * s
    val r = s * 0.55f
    val pulse = 0.5f + 0.5f * sin(t * 5f)

    // Glowing aura guiding the player downward
    drawCircle(
        brush = Brush.radialGradient(
            colors = listOf(Color(0xFF5CE1E6).copy(alpha = 0.35f + 0.25f * pulse), Color.Transparent),
            center = Offset(cx, cy),
            radius = r * 2.1f,
        ),
        radius = r * 2.1f,
        center = Offset(cx, cy),
    )
    // Stone frame
    drawRoundRect(
        color = Color(0xFF5C4738),
        topLeft = Offset(cx - r * 1.05f, cy - r * 1.05f),
        size = Size(r * 2.1f, r * 2.1f),
        cornerRadius = CornerRadius(s * 0.1f),
    )
    // Abyss hole
    drawRoundRect(
        color = Color(0xFF070404),
        topLeft = Offset(cx - r * 0.82f, cy - r * 0.82f),
        size = Size(r * 1.64f, r * 1.64f),
        cornerRadius = CornerRadius(s * 0.06f),
    )
    // Wooden ladder rungs descending
    val wood = Color(0xFF8C623D)
    drawLine(wood, Offset(cx - r * 0.38f, cy - r * 0.6f), Offset(cx - r * 0.38f, cy + r * 0.6f), strokeWidth = s * 0.07f)
    drawLine(wood, Offset(cx + r * 0.38f, cy - r * 0.6f), Offset(cx + r * 0.38f, cy + r * 0.6f), strokeWidth = s * 0.07f)
    for (k in -1..1) {
        val ry = cy + k * r * 0.35f
        drawLine(wood, Offset(cx - r * 0.4f, ry), Offset(cx + r * 0.4f, ry), strokeWidth = s * 0.06f)
    }
}

private fun DrawScope.drawDecals(room: Room, s: Float) {
    for (d in room.decals) {
        val col = if (d.isBlood) Color(0xFF59141C).copy(alpha = 0.55f) else Color(0xFF140F0D).copy(alpha = 0.68f)
        drawOval(
            color = col,
            topLeft = Offset((d.x - d.size * 0.55f) * s, (d.y - d.size * 0.4f) * s),
            size = Size(d.size * 1.1f * s, d.size * 0.8f * s),
        )
    }
}

private fun DrawScope.drawObstacle(obs: Obstacle, s: Float, t: Float) {
    val cx = obs.x * s
    val cy = obs.y * s
    val r = obs.radius * s

    when (obs.kind) {
        ObstacleKind.ROCK -> {
            // Ground shadow
            drawOval(
                color = Color.Black.copy(alpha = 0.38f),
                topLeft = Offset(cx - r * 1.0f, cy - r * 0.65f),
                size = Size(r * 2.0f, r * 1.6f),
            )
            // Main boulder body
            drawRoundRect(
                color = Color(0xFF5E524B),
                topLeft = Offset(cx - r * 0.92f, cy - r * 0.9f),
                size = Size(r * 1.84f, r * 1.65f),
                cornerRadius = CornerRadius(r * 0.55f),
            )
            // Top highlight bevel
            drawRoundRect(
                color = Color(0xFF817369),
                topLeft = Offset(cx - r * 0.72f, cy - r * 0.8f),
                size = Size(r * 1.25f, r * 0.85f),
                cornerRadius = CornerRadius(r * 0.4f),
            )
            // Outline
            drawRoundRect(
                color = Color(0xFF1E1714),
                topLeft = Offset(cx - r * 0.92f, cy - r * 0.9f),
                size = Size(r * 1.84f, r * 1.65f),
                cornerRadius = CornerRadius(r * 0.55f),
                style = Stroke(width = s * 0.045f),
            )
        }

        ObstacleKind.POT -> {
            drawOval(
                color = Color.Black.copy(alpha = 0.35f),
                topLeft = Offset(cx - r * 0.8f, cy - r * 0.35f),
                size = Size(r * 1.6f, r * 1.15f),
            )
            drawCircle(color = Color(0xFF9E6D49), radius = r * 0.78f, center = Offset(cx, cy - r * 0.08f))
            drawCircle(color = Color(0xFF1F1612), radius = r * 0.78f, center = Offset(cx, cy - r * 0.08f), style = Stroke(s * 0.045f))
            drawOval(
                color = Color(0xFF3E2617),
                topLeft = Offset(cx - r * 0.42f, cy - r * 0.72f),
                size = Size(r * 0.84f, r * 0.34f),
            )
            drawOval(
                color = Color(0xFFC08A60),
                topLeft = Offset(cx - r * 0.48f, cy - r * 0.78f),
                size = Size(r * 0.96f, r * 0.38f),
                style = Stroke(s * 0.05f),
            )
        }

        ObstacleKind.SPIKE -> {
            drawRoundRect(
                color = Color(0xFF2B2523),
                topLeft = Offset(cx - r * 0.82f, cy - r * 0.82f),
                size = Size(r * 1.64f, r * 1.64f),
                cornerRadius = CornerRadius(s * 0.08f),
            )
            val pts = listOf(-0.42f to -0.35f, 0.42f to -0.35f, -0.42f to 0.35f, 0.42f to 0.35f)
            for ((dx, dy) in pts) {
                val tipX = cx + dx * r
                val tipY = cy + dy * r
                val tri = Path().apply {
                    moveTo(tipX, tipY - r * 0.34f)
                    lineTo(tipX - r * 0.22f, tipY + r * 0.16f)
                    lineTo(tipX + r * 0.22f, tipY + r * 0.16f)
                    close()
                }
                drawPath(tri, color = Color(0xFFAFA7A0))
                drawPath(tri, color = Color(0xFF1F1A18), style = Stroke(s * 0.03f))
            }
        }

        ObstacleKind.FIRE -> {
            val flicker = 0.88f + sin(t * 17f + obs.id) * 0.14f
            drawCircle(
                brush = Brush.radialGradient(
                    colors = listOf(Color(0xFFFF8F36).copy(alpha = 0.42f * flicker), Color.Transparent),
                    center = Offset(cx, cy),
                    radius = r * 2.5f * flicker,
                ),
                radius = r * 2.5f * flicker,
                center = Offset(cx, cy),
            )
            // Stone brazier
            drawCircle(color = Color(0xFF2E2623), radius = r * 0.72f, center = Offset(cx, cy))
            // Outer flame
            drawCircle(color = Color(0xFFFF6D28), radius = r * 0.56f * flicker, center = Offset(cx, cy - r * 0.16f))
            // Hot core
            drawCircle(color = Color(0xFFFFE066), radius = r * 0.3f * flicker, center = Offset(cx, cy - r * 0.1f))
        }
    }
}

private fun DrawScope.drawPedestal(ped: PedestalItem, s: Float, t: Float) {
    val cx = ped.x * s
    val cy = ped.y * s
    // Stone altar base
    drawOval(
        color = Color.Black.copy(alpha = 0.38f),
        topLeft = Offset(cx - s * 0.44f, cy - s * 0.15f),
        size = Size(s * 0.88f, s * 0.55f),
    )
    drawRoundRect(
        color = Color(0xFF6B5B51),
        topLeft = Offset(cx - s * 0.34f, cy - s * 0.12f),
        size = Size(s * 0.68f, s * 0.44f),
        cornerRadius = CornerRadius(s * 0.08f),
    )
    drawOval(
        color = Color(0xFF8E7B6E),
        topLeft = Offset(cx - s * 0.36f, cy - s * 0.24f),
        size = Size(s * 0.72f, s * 0.26f),
    )
    if (ped.collected) return

    val bob = sin(t * 4f) * s * 0.09f
    val iy = cy - s * 0.52f + bob
    drawCircle(
        brush = Brush.radialGradient(
            colors = listOf(ped.relic.accentColor.copy(alpha = 0.52f), Color.Transparent),
            center = Offset(cx, iy),
            radius = s * 0.78f,
        ),
        radius = s * 0.78f,
        center = Offset(cx, iy),
    )
    // Radiant crystal diamond relic emblem
    val diamond = Path().apply {
        moveTo(cx, iy - s * 0.28f)
        lineTo(cx + s * 0.22f, iy)
        lineTo(cx, iy + s * 0.28f)
        lineTo(cx - s * 0.22f, iy)
        close()
    }
    drawPath(diamond, color = ped.relic.accentColor)
    drawPath(diamond, color = Color.White.copy(alpha = 0.8f), style = Stroke(s * 0.035f))

    if (ped.priceCoins > 0) {
        textPaint.textSize = s * 0.3f
        textPaint.color = Color(0xFFF2B84B).toArgb()
        drawContext.canvas.nativeCanvas.drawText("${ped.priceCoins}¢", cx, cy + s * 0.62f, textPaint)
    }
}

private fun DrawScope.drawPickup(pk: Pickup, s: Float, t: Float) {
    val cx = pk.x * s
    val bob = sin(pk.bobPhase + t) * s * 0.05f
    val cy = pk.y * s + bob

    drawOval(
        color = Color.Black.copy(alpha = 0.3f),
        topLeft = Offset(cx - s * 0.22f, pk.y * s + s * 0.06f),
        size = Size(s * 0.44f, s * 0.22f),
    )

    when (pk.kind) {
        PickupKind.COIN -> {
            drawCircle(color = Color(0xFFF2B84B), radius = s * 0.19f, center = Offset(cx, cy))
            drawCircle(color = Color(0xFF7D5309), radius = s * 0.19f, center = Offset(cx, cy), style = Stroke(s * 0.035f))
            drawCircle(color = Color(0xFFFFEBA8), radius = s * 0.08f, center = Offset(cx - s * 0.04f, cy - s * 0.04f))
        }
        PickupKind.HEART, PickupKind.HALF_HEART -> {
            drawHeartShape(cx, cy, s * 0.24f, Color(0xFFD93848), Color(0xFF2B080D))
        }
        PickupKind.SOUL_HEART -> {
            drawHeartShape(cx, cy, s * 0.24f, Color(0xFF79A8F8), Color(0xFF102447))
        }
        PickupKind.KEY -> {
            drawCircle(color = Color(0xFFEDE2CF), radius = s * 0.11f, center = Offset(cx, cy - s * 0.12f), style = Stroke(s * 0.055f))
            drawLine(Color(0xFFEDE2CF), Offset(cx, cy - s * 0.02f), Offset(cx, cy + s * 0.2f), strokeWidth = s * 0.06f, cap = StrokeCap.Round)
            drawLine(Color(0xFFEDE2CF), Offset(cx, cy + s * 0.12f), Offset(cx + s * 0.11f, cy + s * 0.12f), strokeWidth = s * 0.05f)
        }
        PickupKind.BOMB -> {
            drawCircle(color = Color(0xFF2A2A32), radius = s * 0.2f, center = Offset(cx, cy + s * 0.03f))
            drawCircle(color = Color(0xFF555562), radius = s * 0.07f, center = Offset(cx - s * 0.06f, cy - s * 0.04f))
            drawLine(Color(0xFFD4A373), Offset(cx, cy - s * 0.15f), Offset(cx + s * 0.12f, cy - s * 0.26f), strokeWidth = s * 0.045f)
            drawCircle(color = Color(0xFFFFB703), radius = s * 0.06f, center = Offset(cx + s * 0.13f, cy - s * 0.27f))
        }
    }

    if (pk.priceCoins > 0) {
        textPaint.textSize = s * 0.28f
        textPaint.color = Color(0xFFF2B84B).toArgb()
        drawContext.canvas.nativeCanvas.drawText("${pk.priceCoins}¢", cx, pk.y * s + s * 0.5f, textPaint)
    }
}

private fun DrawScope.drawHeartShape(cx: Float, cy: Float, r: Float, fill: Color, stroke: Color) {
    val path = Path().apply {
        moveTo(cx, cy + r * 0.85f)
        cubicTo(cx - r * 1.4f, cy + r * 0.1f, cx - r * 1.1f, cy - r * 1.0f, cx, cy - r * 0.28f)
        cubicTo(cx + r * 1.1f, cy - r * 1.0f, cx + r * 1.4f, cy + r * 0.1f, cx, cy + r * 0.85f)
        close()
    }
    drawPath(path, color = fill)
    drawPath(path, color = stroke, style = Stroke(r * 0.18f))
    drawCircle(color = Color.White.copy(alpha = 0.55f), radius = r * 0.18f, center = Offset(cx - r * 0.35f, cy - r * 0.22f))
}

private fun DrawScope.drawBomb(b: PlacedBomb, s: Float, t: Float) {
    val cx = b.x * s
    val cy = b.y * s
    val urgency = 1f - (b.fuse / b.maxFuse).coerceIn(0f, 1f)
    val flash = sin(t * (10f + urgency * 32f)) > 0f
    val pulse = 1f + urgency * 0.22f * (if (flash) 1f else 0f)

    // Danger blast preview ring near detonation
    drawCircle(
        color = Color(0xFFFF6D28).copy(alpha = 0.14f + urgency * 0.25f),
        radius = s * 2.15f,
        center = Offset(cx, cy),
        style = Stroke(width = s * 0.04f),
    )

    drawCircle(
        color = if (flash && urgency > 0.3f) Color(0xFFFF595E) else Color(0xFF282830),
        radius = s * 0.27f * pulse,
        center = Offset(cx, cy),
    )
    drawCircle(color = Color.Black, radius = s * 0.27f * pulse, center = Offset(cx, cy), style = Stroke(s * 0.045f))
    // Burning fuse spark
    drawCircle(color = Color(0xFFFFD166), radius = s * 0.09f * (if (flash) 1.25f else 0.85f), center = Offset(cx + s * 0.16f, cy - s * 0.26f))
}

private fun DrawScope.drawPlayer(p: PlayerState, s: Float, t: Float, shooting: Boolean) {
    val blinkSkip = p.invulnTimer > 0f && ((p.invulnTimer * 18f).toInt() % 2 == 0)
    val cx = p.x * s
    val cy = p.y * s
    val speedRatio = (abs(p.vx) + abs(p.vy)) / 6f
    val bob = sin(p.walkPhase) * s * 0.045f * speedRatio.coerceAtMost(1f)

    // Orbital bone shield
    if (p.hasOrbital) {
        val ox = cx + cos(p.orbitalAngle) * s * 0.92f
        val oy = cy + sin(p.orbitalAngle) * s * 0.92f
        drawCircle(color = Color(0xFFEDE2CF).copy(alpha = 0.3f), radius = s * 0.29f, center = Offset(ox, oy))
        drawCircle(color = Color(0xFFEDE2CF), radius = s * 0.18f, center = Offset(ox, oy))
        drawCircle(color = Color(0xFF1F1612), radius = s * 0.18f, center = Offset(ox, oy), style = Stroke(s * 0.04f))
    }

    if (blinkSkip) return

    // Soft contact shadow
    drawOval(
        color = Color.Black.copy(alpha = 0.42f),
        topLeft = Offset(cx - s * 0.36f, cy + s * 0.1f),
        size = Size(s * 0.72f, s * 0.34f),
    )

    // Small dark ink legs/body
    val bodyCol = Color(0xFFE7D8C4)
    val ink = Color(0xFF1A1210)
    val stepL = sin(p.walkPhase) * s * 0.06f * speedRatio.coerceAtMost(1f)
    drawCircle(color = bodyCol, radius = s * 0.12f, center = Offset(cx - s * 0.13f, cy + s * 0.2f + stepL))
    drawCircle(color = ink, radius = s * 0.12f, center = Offset(cx - s * 0.13f, cy + s * 0.2f + stepL), style = Stroke(s * 0.038f))
    drawCircle(color = bodyCol, radius = s * 0.12f, center = Offset(cx + s * 0.13f, cy + s * 0.2f - stepL))
    drawCircle(color = ink, radius = s * 0.12f, center = Offset(cx + s * 0.13f, cy + s * 0.2f - stepL), style = Stroke(s * 0.038f))

    // Torso
    drawOval(
        color = bodyCol,
        topLeft = Offset(cx - s * 0.22f, cy - s * 0.02f + bob * 0.5f),
        size = Size(s * 0.44f, s * 0.28f),
    )
    drawOval(
        color = ink,
        topLeft = Offset(cx - s * 0.22f, cy - s * 0.02f + bob * 0.5f),
        size = Size(s * 0.44f, s * 0.28f),
        style = Stroke(s * 0.042f),
    )

    // Iconic oversized round pale head
    val hx = cx + p.lookX * s * 0.04f
    val hy = cy - s * 0.28f + bob
    drawCircle(color = bodyCol, radius = s * 0.36f, center = Offset(hx, hy))
    drawCircle(color = ink, radius = s * 0.36f, center = Offset(hx, hy), style = Stroke(s * 0.052f))

    // Huge expressive dark hollow eyes + glowing tear streams
    val eyeOffsetX = p.lookX * s * 0.08f
    val eyeOffsetY = p.lookY * s * 0.05f
    val lEye = Offset(hx - s * 0.13f + eyeOffsetX, hy - s * 0.02f + eyeOffsetY)
    val rEye = Offset(hx + s * 0.13f + eyeOffsetX, hy - s * 0.02f + eyeOffsetY)

    if (p.blinkTimer < 0f && !shooting) {
        drawLine(ink, Offset(lEye.x - s * 0.07f, lEye.y), Offset(lEye.x + s * 0.07f, lEye.y), strokeWidth = s * 0.045f)
        drawLine(ink, Offset(rEye.x - s * 0.07f, rEye.y), Offset(rEye.x + s * 0.07f, rEye.y), strokeWidth = s * 0.045f)
    } else {
        drawCircle(color = ink, radius = s * 0.095f, center = lEye)
        drawCircle(color = ink, radius = s * 0.095f, center = rEye)
        // Bright tear glimmer inside eyes
        val tearTint = if (p.spectral) Color(0xFFB48EFF) else Color(0xFF5CE1E6)
        drawCircle(color = tearTint, radius = s * 0.036f, center = Offset(lEye.x - s * 0.025f, lEye.y + s * 0.02f))
        drawCircle(color = tearTint, radius = s * 0.036f, center = Offset(rEye.x - s * 0.025f, rEye.y + s * 0.02f))
        if (shooting) {
            val streamH = s * (0.14f + 0.04f * sin(t * 28f))
            drawLine(tearTint.copy(alpha = 0.85f), Offset(lEye.x, lEye.y + s * 0.08f), Offset(lEye.x, lEye.y + streamH), strokeWidth = s * 0.05f)
            drawLine(tearTint.copy(alpha = 0.85f), Offset(rEye.x, rEye.y + s * 0.08f), Offset(rEye.x, rEye.y + streamH), strokeWidth = s * 0.05f)
        }
    }

    // Little open "o" mouth
    drawOval(
        color = ink,
        topLeft = Offset(hx - s * 0.055f + eyeOffsetX * 0.7f, hy + s * 0.11f + eyeOffsetY * 0.5f),
        size = Size(s * 0.11f, s * (if (shooting) 0.085f else 0.05f)),
    )
}

private fun DrawScope.drawEnemy(e: Enemy, s: Float, t: Float) {
    val cx = e.x * s
    val cy = e.y * s
    val r = e.radius * s
    val elev = e.jumpZ * s * 0.55f
    val flash = e.hitFlash > 0f
    val ink = Color(0xFF19110F)

    // Ground contact shadow (shrinks when jumping high)
    val shadowScale = (1f - e.jumpZ * 0.16f).coerceIn(0.4f, 1f)
    drawOval(
        color = Color.Black.copy(alpha = 0.4f * shadowScale),
        topLeft = Offset(cx - r * 0.9f * shadowScale, cy + r * 0.15f),
        size = Size(r * 1.8f * shadowScale, r * 0.7f * shadowScale),
    )

    // Telegraph ring before jump/charge/shot
    if (e.isTelegraphing) {
        drawCircle(
            color = Color(0xFFFFB703).copy(alpha = 0.55f + 0.3f * sin(t * 28f)),
            radius = r * 1.25f,
            center = Offset(cx, cy - elev),
            style = Stroke(s * 0.05f),
        )
    }

    val ey = cy - elev
    when (e.kind) {
        EnemyKind.FLY -> {
            val wing = sin(t * 36f + e.animPhase) * r * 0.55f
            drawOval(Color.White.copy(alpha = 0.42f), Offset(cx - r * 1.5f, ey - r * 0.4f + wing * 0.4f), Size(r * 1.1f, r * 0.55f))
            drawOval(Color.White.copy(alpha = 0.42f), Offset(cx + r * 0.4f, ey - r * 0.4f - wing * 0.4f), Size(r * 1.1f, r * 0.55f))
            drawCircle(if (flash) Color.White else Color(0xFF33262A), r * 0.85f, Offset(cx, ey))
            drawCircle(Color(0xFFE63946), r * 0.25f, Offset(cx - r * 0.28f, ey - r * 0.12f))
            drawCircle(Color(0xFFE63946), r * 0.25f, Offset(cx + r * 0.28f, ey - r * 0.12f))
        }

        EnemyKind.HOPPER -> {
            val squash = if (e.isTelegraphing) 1.22f else 1f
            drawOval(
                color = if (flash) Color.White else Color(0xFFB56E52),
                topLeft = Offset(cx - r * squash, ey - r / squash),
                size = Size(r * 2f * squash, r * 2f / squash),
            )
            drawOval(
                color = ink,
                topLeft = Offset(cx - r * squash, ey - r / squash),
                size = Size(r * 2f * squash, r * 2f / squash),
                style = Stroke(s * 0.048f),
            )
            drawCircle(ink, r * 0.18f, Offset(cx - r * 0.34f, ey - r * 0.15f))
            drawCircle(ink, r * 0.18f, Offset(cx + r * 0.34f, ey - r * 0.15f))
        }

        EnemyKind.SPITTER -> {
            drawCircle(if (flash) Color.White else Color(0xFFC9B4A2), r, Offset(cx, ey))
            drawCircle(ink, r, Offset(cx, ey), style = Stroke(s * 0.05f))
            drawCircle(Color(0xFFD93848), r * 0.3f, Offset(cx + e.facingX * r * 0.22f, ey + r * 0.2f))
            drawCircle(ink, r * 0.18f, Offset(cx - r * 0.32f, ey - r * 0.16f))
            drawCircle(ink, r * 0.18f, Offset(cx + r * 0.32f, ey - r * 0.16f))
        }

        EnemyKind.CHARGER -> {
            drawRoundRect(
                color = if (flash) Color.White else Color(0xFF9E2B37),
                topLeft = Offset(cx - r * 0.95f, ey - r * 0.9f),
                size = Size(r * 1.9f, r * 1.8f),
                cornerRadius = CornerRadius(r * 0.45f),
            )
            drawRoundRect(
                color = ink,
                topLeft = Offset(cx - r * 0.95f, ey - r * 0.9f),
                size = Size(r * 1.9f, r * 1.8f),
                cornerRadius = CornerRadius(r * 0.45f),
                style = Stroke(s * 0.052f),
            )
            // White bone horns
            drawCircle(Color(0xFFEDE2CF), r * 0.22f, Offset(cx - r * 0.55f, ey - r * 0.85f))
            drawCircle(Color(0xFFEDE2CF), r * 0.22f, Offset(cx + r * 0.55f, ey - r * 0.85f))
            // Angry glowing eyes
            drawCircle(Color(0xFFFFD166), r * 0.18f, Offset(cx - r * 0.32f, ey - r * 0.1f))
            drawCircle(Color(0xFFFFD166), r * 0.18f, Offset(cx + r * 0.32f, ey - r * 0.1f))
        }

        EnemyKind.ORBITER -> {
            drawCircle(
                color = Color(0xFF7B5EA7).copy(alpha = 0.28f),
                radius = r * 1.35f,
                center = Offset(cx, ey),
            )
            drawCircle(if (flash) Color.White else Color(0xFF4F386E), r, Offset(cx, ey))
            drawCircle(Color(0xFFB48EFF), r * 0.42f, Offset(cx + e.facingX * r * 0.18f, ey + e.facingY * r * 0.18f))
            drawCircle(ink, r, Offset(cx, ey), style = Stroke(s * 0.05f))
        }

        EnemyKind.BOSS_GORGOROTH -> {
            drawCircle(if (flash) Color.White else Color(0xFF8C2A32), r, Offset(cx, ey))
            drawCircle(ink, r, Offset(cx, ey), style = Stroke(s * 0.07f))
            // Menacing scarred mouth
            drawOval(Color(0xFF2B080D), Offset(cx - r * 0.55f, ey + r * 0.05f), Size(r * 1.1f, r * 0.48f))
            // Bone tusks
            drawCircle(Color(0xFFEDE2CF), r * 0.15f, Offset(cx - r * 0.35f, ey + r * 0.1f))
            drawCircle(Color(0xFFEDE2CF), r * 0.15f, Offset(cx + r * 0.35f, ey + r * 0.1f))
            // Hollow burning eyes
            drawCircle(Color(0xFFFFD166), r * 0.21f, Offset(cx - r * 0.38f, ey - r * 0.25f))
            drawCircle(Color(0xFFFFD166), r * 0.21f, Offset(cx + r * 0.38f, ey - r * 0.25f))
        }

        EnemyKind.BOSS_OSARIO -> {
            drawCircle(if (flash) Color.White else Color(0xFFD8CCB8), r, Offset(cx, ey))
            drawCircle(ink, r, Offset(cx, ey), style = Stroke(s * 0.07f))
            drawCircle(Color(0xFF1F1612), r * 0.26f, Offset(cx - r * 0.36f, ey - r * 0.18f))
            drawCircle(Color(0xFF1F1612), r * 0.26f, Offset(cx + r * 0.36f, ey - r * 0.18f))
            drawCircle(Color(0xFF6CD16A), r * 0.1f, Offset(cx - r * 0.36f, ey - r * 0.18f))
            drawCircle(Color(0xFF6CD16A), r * 0.1f, Offset(cx + r * 0.36f, ey - r * 0.18f))
            // Buzzing crown halo
            drawCircle(Color(0xFF42B56E).copy(alpha = 0.45f), r * 1.2f, Offset(cx, ey), style = Stroke(s * 0.05f))
        }

        EnemyKind.BOSS_ESPECTRO -> {
            val aura = r * (1.25f + 0.12f * sin(t * 7f))
            drawCircle(
                brush = Brush.radialGradient(
                    colors = listOf(Color(0xFFB48EFF).copy(alpha = 0.55f), Color.Transparent),
                    center = Offset(cx, ey),
                    radius = aura * 1.4f,
                ),
                radius = aura * 1.4f,
                center = Offset(cx, ey),
            )
            drawCircle(if (flash) Color.White else Color(0xFF2B1C3D), r, Offset(cx, ey))
            drawCircle(Color(0xFFB48EFF), r, Offset(cx, ey), style = Stroke(s * 0.065f))
            drawCircle(Color(0xFFFF6D8A), r * 0.25f, Offset(cx - r * 0.34f, ey - r * 0.16f))
            drawCircle(Color(0xFFFF6D8A), r * 0.25f, Offset(cx + r * 0.34f, ey - r * 0.16f))
        }
    }
}

private fun DrawScope.drawProjectile(p: Projectile, s: Float) {
    val cx = p.x * s
    val cy = (p.y - p.z * 0.45f) * s
    val r = p.radius * s

    drawOval(
        color = Color.Black.copy(alpha = 0.28f),
        topLeft = Offset(cx - r * 0.8f, p.y * s + r * 0.2f),
        size = Size(r * 1.6f, r * 0.7f),
    )
    drawCircle(
        color = p.color.copy(alpha = 0.35f),
        radius = r * 1.55f,
        center = Offset(cx, cy),
    )
    drawCircle(color = p.color, radius = r, center = Offset(cx, cy))
    drawCircle(color = Color.Black.copy(alpha = 0.65f), radius = r, center = Offset(cx, cy), style = Stroke(s * 0.025f))
    drawCircle(color = Color.White.copy(alpha = 0.78f), radius = r * 0.32f, center = Offset(cx - r * 0.28f, cy - r * 0.28f))
}

private fun DrawScope.drawLightingOverlay(pal: BiomePalette, s: Float, t: Float, type: RoomType) {
    val rw = WORLD_W * s
    val rh = WORLD_H * s
    val tint = when (type) {
        RoomType.TREASURE -> Color(0xFFFFD166).copy(alpha = 0.05f)
        RoomType.BOSS -> Color(0xFF9C1F2D).copy(alpha = 0.09f)
        RoomType.SHOP -> Color(0xFF6CD16A).copy(alpha = 0.05f)
        else -> Color.Transparent
    }
    if (tint != Color.Transparent) drawRect(tint, size = Size(rw, rh))

    // Moody candlelit vignette around edges
    drawRect(
        brush = Brush.radialGradient(
            colors = listOf(Color.Transparent, Color.Transparent, Color(0xFF0A0605).copy(alpha = 0.56f)),
            center = Offset(rw / 2f, rh / 2f),
            radius = rw * 0.68f,
        ),
        size = Size(rw, rh),
    )
    // Subtle drifting dust motes
    for (i in 0..7) {
        val mx = ((i * 2.13f + sin(t * 0.35f + i) * 0.8f) % (WORLD_W - 1.5f)) * s + s * 0.75f
        val my = ((i * 1.47f + cos(t * 0.28f + i * 2) * 0.6f) % (WORLD_H - 1.5f)) * s + s * 0.75f
        val alpha = 0.16f + 0.12f * sin(t * 2f + i)
        drawCircle(color = pal.torchGlow.copy(alpha = alpha), radius = s * 0.045f, center = Offset(mx, my))
    }
}

private fun DrawScope.drawFloatingTexts(texts: List<FloatingText>, s: Float) {
    for (ft in texts) {
        val alpha = (ft.life / ft.maxLife).coerceIn(0f, 1f)
        val cx = ft.x * s
        val cy = ft.y * s
        textPaint.textSize = s * 0.34f
        textPaint.color = Color.Black.copy(alpha = alpha * 0.85f).toArgb()
        drawContext.canvas.nativeCanvas.drawText(ft.text, cx + 2f, cy + 2f, textPaint)
        textPaint.color = ft.color.copy(alpha = alpha).toArgb()
        drawContext.canvas.nativeCanvas.drawText(ft.text, cx, cy, textPaint)
    }
}
