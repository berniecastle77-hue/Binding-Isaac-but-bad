package com.example.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import kotlin.math.hypot

/**
 * Multi-touch friendly circular virtual joystick designed for twin-stick dungeon combat.
 * Supports independent simultaneous left (move) and right (shoot) thumb tracking.
 */
@Composable
fun VirtualJoystick(
    accentColor: Color,
    contentDesc: String,
    size: Dp = 132.dp,
    alphaFactor: Float = 1f,
    isShootStick: Boolean = false,
    onVectorChange: (Float, Float) -> Unit,
    modifier: Modifier = Modifier,
) {
    var knobOffset by remember { mutableStateOf(Offset.Zero) }
    var active by remember { mutableStateOf(false) }

    Canvas(
        modifier = modifier
            .size(size)
            .semantics { contentDescription = contentDesc }
            .pointerInput(Unit) {
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    val center = Offset(this.size.width / 2f, this.size.height / 2f)
                    val maxRadius = (this.size.width / 2f) * 0.72f
                    active = true

                    fun update(pos: Offset) {
                        val dx = pos.x - center.x
                        val dy = pos.y - center.y
                        val dist = hypot(dx, dy)
                        val clamped = if (dist > maxRadius && dist > 0f) {
                            Offset(dx / dist * maxRadius, dy / dist * maxRadius)
                        } else {
                            Offset(dx, dy)
                        }
                        knobOffset = clamped
                        onVectorChange(clamped.x / maxRadius, clamped.y / maxRadius)
                    }

                    update(down.position)
                    val pointerId = down.id
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == pointerId } ?: break
                        if (!change.pressed) {
                            change.consume()
                            break
                        }
                        change.consume()
                        update(change.position)
                    }
                    active = false
                    knobOffset = Offset.Zero
                    onVectorChange(0f, 0f)
                }
            },
    ) {
        val center = Offset(this.size.width / 2f, this.size.height / 2f)
        val outerR = this.size.minDimension / 2f - 4f
        val knobR = outerR * 0.42f

        // Outer translucent stone ring
        drawCircle(
            color = Color(0xFF1A1210).copy(alpha = (if (active) 0.62f else 0.42f) * alphaFactor),
            radius = outerR,
            center = center,
        )
        drawCircle(
            color = (if (active) accentColor else Color(0xFF6B5346)).copy(alpha = (if (active) 0.9f else 0.65f) * alphaFactor),
            radius = outerR,
            center = center,
            style = Stroke(width = if (active) 3.5f else 2.5f),
        )

        // Subtle directional notches (PSP twin-stick feel)
        val notchDist = outerR * 0.72f
        val notchR = 4.5f
        val notchCol = accentColor.copy(alpha = (if (active) 0.65f else 0.35f) * alphaFactor)
        drawCircle(notchCol, notchR, Offset(center.x, center.y - notchDist))
        drawCircle(notchCol, notchR, Offset(center.x, center.y + notchDist))
        drawCircle(notchCol, notchR, Offset(center.x - notchDist, center.y))
        drawCircle(notchCol, notchR, Offset(center.x + notchDist, center.y))

        // Inner thumb cap
        val kc = center + knobOffset
        drawCircle(
            color = (if (active) accentColor else Color(0xFF3E2F27)).copy(alpha = (if (active) 0.85f else 0.75f) * alphaFactor),
            radius = knobR,
            center = kc,
        )
        drawCircle(
            color = Color(0xFFEDE2CF).copy(alpha = (if (active) 0.95f else 0.65f) * alphaFactor),
            radius = knobR,
            center = kc,
            style = Stroke(width = 2.5f),
        )
        if (isShootStick) {
            // Subtle teardrop glyph dot in right thumbstick
            drawCircle(
                color = Color(0xFF110C0B).copy(alpha = 0.65f * alphaFactor),
                radius = knobR * 0.28f,
                center = kc,
            )
        } else {
            drawCircle(
                color = Color(0xFFEDE2CF).copy(alpha = 0.28f * alphaFactor),
                radius = knobR * 0.45f,
                center = kc,
                style = Stroke(width = 2f),
            )
        }
    }
}
