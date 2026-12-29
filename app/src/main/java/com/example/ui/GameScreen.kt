package com.example.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.example.R
import com.example.game.GameEngine
import com.example.game.GamePhase
import com.example.game.WORLD_H
import com.example.game.WORLD_W
import com.example.game.renderDungeonFrame
import com.example.ui.theme.CandleGold
import com.example.ui.theme.CryptVoid
import com.example.ui.theme.ParchmentMuted
import com.example.ui.theme.TearCyan

@Composable
fun CriptaAppRoot(engine: GameEngine) {
    val snapshot by engine.snapshot.collectAsStateWithLifecycle()

    // Drive fixed-clamped 60 FPS game loop cleanly while playing
    LaunchedEffect(snapshot.phase) {
        if (snapshot.phase == GamePhase.PLAYING) {
            var lastNanos = 0L
            while (true) {
                withFrameNanos { now ->
                    if (lastNanos != 0L) {
                        val dt = (now - lastNanos) / 1_000_000_000f
                        engine.step(dt)
                    }
                    lastNanos = now
                }
            }
        }
    }

    // System back button handling
    BackHandler(enabled = snapshot.phase == GamePhase.PLAYING || snapshot.phase == GamePhase.PAUSED || snapshot.showHelp) {
        when {
            snapshot.showHelp -> engine.setShowHelp(false)
            snapshot.phase == GamePhase.PLAYING -> engine.togglePause()
            snapshot.phase == GamePhase.PAUSED -> engine.togglePause()
        }
    }

    if (snapshot.phase == GamePhase.MENU) {
        MenuScreen(
            snapshot = snapshot,
            onPlay = { engine.startNewRun() },
            onToggleSound = { engine.toggleSound() },
            onShowHelp = { engine.setShowHelp(it) },
        )
    } else {
        GamePlayLayout(engine = engine, snapshot = snapshot)
    }
}

@Composable
private fun GamePlayLayout(
    engine: GameEngine,
    snapshot: com.example.game.GameUiSnapshot,
) {
    val frameTick by engine.frameTick.collectAsStateWithLifecycle()

    BoxWithConstraints(
        modifier = Modifier
            .fillMaxSize()
            .background(CryptVoid),
    ) {
        val isLandscape = maxWidth > maxHeight

        if (isLandscape) {
            // PSP / Handheld landscape layout: full-screen dungeon + floating edge controls
            Box(modifier = Modifier.fillMaxSize()) {
                DungeonCanvas(
                    engine = engine,
                    frameTick = frameTick,
                    modifier = Modifier.fillMaxSize(),
                )

                // Top floating HUD corners
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .windowInsetsPadding(WindowInsets.safeDrawing)
                        .padding(horizontal = 14.dp, vertical = 8.dp)
                        .align(Alignment.TopCenter),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.Top,
                ) {
                    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        HeartsBar(hp = snapshot.hp, maxHp = snapshot.maxHp, soulHp = snapshot.soulHp)
                        ResourceCounters(
                            coins = snapshot.coins,
                            bombs = snapshot.bombs,
                            keys = snapshot.keys,
                            score = snapshot.score,
                            floor = snapshot.floor,
                        )
                    }
                    Row(
                        horizontalArrangement = Arrangement.spacedBy(10.dp),
                        verticalAlignment = Alignment.Top,
                    ) {
                        DungeonMinimap(rooms = snapshot.minimapRooms)
                        PauseIconButton(onClick = { engine.togglePause() })
                    }
                }

                // Boss bar / banners floating cleanly at top-center
                Column(
                    modifier = Modifier
                        .align(Alignment.TopCenter)
                        .windowInsetsPadding(WindowInsets.safeDrawing)
                        .padding(top = 56.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(6.dp),
                ) {
                    BossHealthBar(bossName = snapshot.bossName, ratio = snapshot.bossHpRatio)
                    FloorAnnouncementBanner(text = snapshot.floorBannerText)
                    RelicAcquiredBanner(relic = snapshot.activeRelicBanner)
                    if (snapshot.hasTrapdoor) {
                        Text(
                            text = stringResource(R.string.hud_trapdoor_hint),
                            style = MaterialTheme.typography.labelMedium,
                            color = TearCyan,
                        )
                    }
                }

                // Left thumb movement stick
                VirtualJoystick(
                    accentColor = CandleGold,
                    contentDesc = "Mover personaje",
                    size = 128.dp,
                    alphaFactor = 0.85f,
                    isShootStick = false,
                    onVectorChange = { x, y ->
                        engine.moveInputX = x
                        engine.moveInputY = y
                    },
                    modifier = Modifier
                        .align(Alignment.BottomStart)
                        .windowInsetsPadding(WindowInsets.safeDrawing)
                        .padding(start = 18.dp, bottom = 14.dp),
                )

                // Right thumb shoot stick + bomb button
                Row(
                    modifier = Modifier
                        .align(Alignment.BottomEnd)
                        .windowInsetsPadding(WindowInsets.safeDrawing)
                        .padding(end = 18.dp, bottom = 14.dp),
                    verticalAlignment = Alignment.Bottom,
                    horizontalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    BombActionButton(
                        bombCount = snapshot.bombs,
                        onPlaceBomb = { engine.placeBomb() },
                    )
                    VirtualJoystick(
                        accentColor = TearCyan,
                        contentDesc = "Disparar lágrimas",
                        size = 128.dp,
                        alphaFactor = 0.85f,
                        isShootStick = true,
                        onVectorChange = { x, y ->
                            engine.shootInputX = x
                            engine.shootInputY = y
                        },
                    )
                }
            }
        } else {
            // Upright portrait layout: clean HUD top, spacious 13:7 arena middle, thumb zone bottom
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .windowInsetsPadding(WindowInsets.safeDrawing)
                    .navigationBarsPadding(),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                // Top HUD strip
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 12.dp, vertical = 10.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.Top,
                ) {
                    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        HeartsBar(hp = snapshot.hp, maxHp = snapshot.maxHp, soulHp = snapshot.soulHp)
                        ResourceCounters(
                            coins = snapshot.coins,
                            bombs = snapshot.bombs,
                            keys = snapshot.keys,
                            score = snapshot.score,
                            floor = snapshot.floor,
                        )
                    }
                    Row(
                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        DungeonMinimap(rooms = snapshot.minimapRooms)
                        PauseIconButton(onClick = { engine.togglePause() })
                    }
                }

                // Boss / status strip
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(44.dp)
                        .padding(horizontal = 12.dp),
                    contentAlignment = Alignment.Center,
                ) {
                    when {
                        snapshot.bossName != null && snapshot.bossHpRatio > 0f ->
                            BossHealthBar(bossName = snapshot.bossName, ratio = snapshot.bossHpRatio)
                        snapshot.hasTrapdoor ->
                            Text(
                                text = stringResource(R.string.hud_trapdoor_hint),
                                style = MaterialTheme.typography.labelMedium,
                                color = TearCyan,
                                textAlign = TextAlign.Center,
                            )
                        snapshot.floorBannerText != null ->
                            FloorAnnouncementBanner(text = snapshot.floorBannerText)
                        else -> {
                            val roomLabel = when (snapshot.roomType) {
                                com.example.game.RoomType.START -> stringResource(R.string.hud_room_start)
                                com.example.game.RoomType.TREASURE -> stringResource(R.string.hud_room_treasure)
                                com.example.game.RoomType.BOSS -> stringResource(R.string.hud_room_boss)
                                com.example.game.RoomType.SHOP -> stringResource(R.string.hud_room_shop)
                                com.example.game.RoomType.NORMAL -> null
                            }
                            Text(
                                text = if (roomLabel != null) "${snapshot.biome.label} · $roomLabel" else snapshot.biome.label,
                                style = MaterialTheme.typography.labelSmall,
                                color = ParchmentMuted.copy(alpha = 0.78f),
                            )
                        }
                    }
                }

                // Center dungeon viewport (exact 13:7 classic ratio!)
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .weight(1f),
                    contentAlignment = Alignment.Center,
                ) {
                    DungeonCanvas(
                        engine = engine,
                        frameTick = frameTick,
                        modifier = Modifier
                            .fillMaxWidth()
                            .aspectRatio(WORLD_W / WORLD_H),
                    )
                    RelicAcquiredBanner(
                        relic = snapshot.activeRelicBanner,
                        modifier = Modifier
                            .align(Alignment.TopCenter)
                            .padding(top = 8.dp, start = 12.dp, end = 12.dp),
                    )
                }

                // Bottom ergonomic twin-stick controls panel
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 16.dp, vertical = 20.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    VirtualJoystick(
                        accentColor = CandleGold,
                        contentDesc = "Mover personaje",
                        size = 130.dp,
                        isShootStick = false,
                        onVectorChange = { x, y ->
                            engine.moveInputX = x
                            engine.moveInputY = y
                        },
                    )
                    Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        BombActionButton(
                            bombCount = snapshot.bombs,
                            onPlaceBomb = { engine.placeBomb() },
                        )
                        Spacer(Modifier.height(4.dp))
                        Text(
                            text = stringResource(R.string.hud_bomb).uppercase(),
                            style = MaterialTheme.typography.labelSmall,
                            color = ParchmentMuted,
                        )
                    }
                    VirtualJoystick(
                        accentColor = TearCyan,
                        contentDesc = "Disparar lágrimas",
                        size = 130.dp,
                        isShootStick = true,
                        onVectorChange = { x, y ->
                            engine.shootInputX = x
                            engine.shootInputY = y
                        },
                    )
                }
                Spacer(Modifier.width(1.dp))
            }
        }

        // State Overlays
        when (snapshot.phase) {
            GamePhase.PAUSED -> PauseOverlay(
                snapshot = snapshot,
                onResume = { engine.togglePause() },
                onRestart = { engine.startNewRun() },
                onMenu = { engine.returnToMenu() },
                onToggleSound = { engine.toggleSound() },
            )
            GamePhase.GAME_OVER -> GameOverOverlay(
                snapshot = snapshot,
                onRetry = { engine.startNewRun() },
                onMenu = { engine.returnToMenu() },
            )
            GamePhase.FLOOR_CLEAR -> FloorClearOverlay(
                snapshot = snapshot,
                onContinue = { engine.descendFromVictory() },
                onMenu = { engine.returnToMenu() },
            )
            else -> Unit
        }
    }
}

@Composable
private fun DungeonCanvas(
    engine: GameEngine,
    frameTick: Long,
    modifier: Modifier = Modifier,
) {
    Canvas(modifier = modifier) {
        // Read frameTick so Compose invalidates the draw phase every simulation tick
        @Suppress("UNUSED_EXPRESSION")
        frameTick
        renderDungeonFrame(engine)
    }
}
