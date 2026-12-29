package com.example.game

import androidx.compose.ui.graphics.Color
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.atan2
import kotlin.math.cos
import kotlin.math.hypot
import kotlin.math.sin
import kotlin.random.Random

class GameEngine(
    private val sound: SoundManager,
    private val prefs: ScorePrefs,
) {
    private val generator = FloorGenerator()

    var phase: GamePhase = GamePhase.MENU
        private set
    var floorNumber: Int = 1
        private set
    var biome: FloorBiome = FloorBiome.CELLAR
        private set
    var rooms: Map<GridPos, Room> = emptyMap()
        private set
    var currentPos: GridPos = GridPos(0, 0)
        private set
    val currentRoom: Room?
        get() = rooms[currentPos]

    val player = PlayerState()
    val projectiles = mutableListOf<Projectile>()
    val placedBombs = mutableListOf<PlacedBomb>()
    val particles = mutableListOf<Particle>()
    val floatingTexts = mutableListOf<FloatingText>()

    // Live twin-stick input vectors in [-1, 1]
    @Volatile var moveInputX: Float = 0f
    @Volatile var moveInputY: Float = 0f
    @Volatile var shootInputX: Float = 0f
    @Volatile var shootInputY: Float = 0f

    // Visual juice timers
    var shakeIntensity: Float = 0f
        private set
    var worldTime: Float = 0f
        private set
    var transitionAlpha: Float = 0f
        private set
    var hitstopTimer: Float = 0f
        private set
    var damageVignette: Float = 0f
        private set
    var score: Int = 0
        private set
    var enemiesKilled: Int = 0
        private set
    private var newRecordThisRun = false
    private var roomSwapCooldown = 0f
    private var relicBannerTimer = 0f
    private var activeRelicBanner: RelicId? = null
    private var floorBannerTimer = 0f
    private var floorBannerText: String? = null
    private var nextEntityId = 10_000
    private var snapshotAccum = 0f
    private var showHelp = false

    private val _snapshot = MutableStateFlow(GameUiSnapshot(
        bestFloor = prefs.bestFloor,
        bestScore = prefs.bestScore,
        soundEnabled = prefs.soundEnabled,
    ))
    val snapshot: StateFlow<GameUiSnapshot> = _snapshot.asStateFlow()

    // Incremented every simulation tick so Compose Canvas redraws at 60 FPS with minimal churn
    private val _frameTick = MutableStateFlow(0L)
    val frameTick: StateFlow<Long> = _frameTick.asStateFlow()

    private fun newId(): Int = nextEntityId++

    fun startNewRun() {
        sound.uiTap()
        floorNumber = 1
        score = 0
        enemiesKilled = 0
        newRecordThisRun = false
        showHelp = false

        player.x = WORLD_W / 2f
        player.y = WORLD_H / 2f
        player.vx = 0f
        player.vy = 0f
        player.hp = 6
        player.maxHp = 6
        player.soulHp = 0
        player.coins = 3
        player.keys = 1
        player.bombs = 3
        player.damage = 3.5f
        player.fireRate = 2.9f
        player.speed = 4.7f
        player.tearSpeed = 8.6f
        player.rangeSec = 0.88f
        player.tripleShot = false
        player.spectral = false
        player.homing = false
        player.hasOrbital = false
        player.shootCooldown = 0f
        player.invulnTimer = 0.6f
        player.lookX = 0f
        player.lookY = 1f
        player.relics.clear()

        loadFloor(1)
        phase = GamePhase.PLAYING
        pushSnapshot()
    }

    private fun loadFloor(floor: Int) {
        floorNumber = floor
        biome = generator.biomeForFloor(floor)
        rooms = generator.generateFloor(floor, player.relics.toSet())
        currentPos = GridPos(0, 0)
        player.x = WORLD_W / 2f
        player.y = WORLD_H / 2f
        player.vx = 0f
        player.vy = 0f
        projectiles.clear()
        placedBombs.clear()
        particles.clear()
        floatingTexts.clear()
        transitionAlpha = 0.9f
        floorBannerText = "PISO $floor · ${biome.label}"
        floorBannerTimer = 2.4f
        if (floor > prefs.bestFloor) {
            prefs.bestFloor = floor
        }
    }

    fun togglePause() {
        when (phase) {
            GamePhase.PLAYING -> {
                sound.uiTap()
                phase = GamePhase.PAUSED
                pushSnapshot()
            }
            GamePhase.PAUSED -> {
                sound.uiTap()
                phase = GamePhase.PLAYING
                pushSnapshot()
            }
            else -> Unit
        }
    }

    fun pauseIfPlaying() {
        if (phase == GamePhase.PLAYING) {
            phase = GamePhase.PAUSED
            pushSnapshot()
        }
    }

    fun returnToMenu() {
        sound.uiTap()
        phase = GamePhase.MENU
        showHelp = false
        moveInputX = 0f
        moveInputY = 0f
        shootInputX = 0f
        shootInputY = 0f
        pushSnapshot()
    }

    fun toggleSound() {
        val next = !sound.enabled
        sound.enabled = next
        prefs.soundEnabled = next
        if (next) sound.uiTap()
        pushSnapshot()
    }

    fun setShowHelp(visible: Boolean) {
        sound.uiTap()
        showHelp = visible
        pushSnapshot()
    }

    fun descendFromVictory() {
        sound.descend()
        loadFloor(floorNumber + 1)
        phase = GamePhase.PLAYING
        pushSnapshot()
    }

    fun placeBomb() {
        if (phase != GamePhase.PLAYING) return
        if (player.bombs <= 0) return
        player.bombs--
        placedBombs.add(PlacedBomb(id = newId(), x = player.x, y = player.y))
        sound.bombPlace()
        pushSnapshot()
    }

    fun step(rawDt: Float) {
        val dt = rawDt.coerceIn(0f, 0.05f)
        worldTime += dt

        if (phase != GamePhase.PLAYING) {
            return
        }

        // Decay screen-space effects
        if (transitionAlpha > 0f) transitionAlpha = (transitionAlpha - dt * 2.8f).coerceAtLeast(0f)
        if (shakeIntensity > 0f) shakeIntensity = (shakeIntensity - dt * 24f).coerceAtLeast(0f)
        if (damageVignette > 0f) damageVignette = (damageVignette - dt * 2.4f).coerceAtLeast(0f)
        if (roomSwapCooldown > 0f) roomSwapCooldown = (roomSwapCooldown - dt).coerceAtLeast(0f)
        if (relicBannerTimer > 0f) {
            relicBannerTimer -= dt
            if (relicBannerTimer <= 0f) activeRelicBanner = null
        }
        if (floorBannerTimer > 0f) {
            floorBannerTimer -= dt
            if (floorBannerTimer <= 0f) floorBannerText = null
        }

        if (hitstopTimer > 0f) {
            hitstopTimer = (hitstopTimer - dt).coerceAtLeast(0f)
            _frameTick.value += 1L
            return
        }

        val room = currentRoom ?: return

        updatePlayer(dt, room)
        updateProjectiles(dt, room)
        updateEnemies(dt, room)
        updateBombs(dt, room)
        updatePickups(dt, room)
        updatePedestals(room)
        updateParticles(dt)
        updateFloatingTexts(dt)

        // Check room clear transition
        if (!room.cleared && room.enemies.isEmpty()) {
            onRoomCleared(room)
        }

        // Check trapdoor descent
        if (room.hasTrapdoor && roomSwapCooldown <= 0f) {
            val trapX = WORLD_W / 2f
            val trapY = WORLD_H / 2f - 0.55f
            if (hypot(player.x - trapX, player.y - trapY) < 0.65f) {
                sound.descend()
                score += 250 * floorNumber
                checkRecords()
                if (floorNumber % 3 == 0) {
                    phase = GamePhase.FLOOR_CLEAR
                    pushSnapshot()
                } else {
                    loadFloor(floorNumber + 1)
                    pushSnapshot()
                }
                return
            }
        }

        snapshotAccum += dt
        if (snapshotAccum >= 0.08f) {
            snapshotAccum = 0f
            pushSnapshot()
        }
        _frameTick.value += 1L
    }

    private fun updatePlayer(dt: Float, room: Room) {
        if (player.invulnTimer > 0f) player.invulnTimer = (player.invulnTimer - dt).coerceAtLeast(0f)
        if (player.shootCooldown > 0f) player.shootCooldown = (player.shootCooldown - dt).coerceAtLeast(0f)

        player.blinkTimer -= dt
        if (player.blinkTimer < -0.14f) player.blinkTimer = 2.4f + Random.nextFloat() * 2.2f

        val ix = moveInputX
        val iy = moveInputY
        val mag = hypot(ix, iy)
        val clampedMag = mag.coerceAtMost(1f)
        val nx = if (mag > 0.01f) ix / mag else 0f
        val ny = if (mag > 0.01f) iy / mag else 0f

        val targetVx = nx * player.speed * clampedMag
        val targetVy = ny * player.speed * clampedMag
        val accel = 16f
        player.vx += (targetVx - player.vx) * (accel * dt).coerceAtMost(1f)
        player.vy += (targetVy - player.vy) * (accel * dt).coerceAtMost(1f)

        player.x += player.vx * dt
        player.y += player.vy * dt

        if (clampedMag > 0.12f) {
            player.walkPhase += dt * (9f + clampedMag * 4f)
            if (hypot(shootInputX, shootInputY) < 0.2f) {
                player.lookX = nx
                player.lookY = ny
            }
        }

        // Orbital bone shield rotation
        if (player.hasOrbital) {
            player.orbitalAngle = (player.orbitalAngle + dt * 3.1f) % (2f * PI.toFloat())
            val ox = player.x + cos(player.orbitalAngle) * 0.92f
            val oy = player.y + sin(player.orbitalAngle) * 0.92f
            // Damage enemies touching the orbital
            for (e in room.enemies) {
                if (hypot(e.x - ox, e.y - oy) < e.radius + 0.28f && e.hitFlash <= 0f) {
                    damageEnemy(room, e, 2.2f, ox, oy)
                }
            }
            // Deflect enemy projectiles
            projectiles.removeAll { p ->
                !p.fromPlayer && hypot(p.x - ox, p.y - oy) < p.radius + 0.26f
            }
        }

        // Check door transition before clamping to walls
        if (room.cleared && roomSwapCooldown <= 0f) {
            if (Direction.NORTH in room.doors && abs(player.x - WORLD_W / 2f) < 0.65f && player.y < 0.58f) {
                enterRoom(Direction.NORTH)
                return
            }
            if (Direction.SOUTH in room.doors && abs(player.x - WORLD_W / 2f) < 0.65f && player.y > WORLD_H - 0.58f) {
                enterRoom(Direction.SOUTH)
                return
            }
            if (Direction.WEST in room.doors && abs(player.y - WORLD_H / 2f) < 0.65f && player.x < 0.58f) {
                enterRoom(Direction.WEST)
                return
            }
            if (Direction.EAST in room.doors && abs(player.y - WORLD_H / 2f) < 0.65f && player.x > WORLD_W - 0.58f) {
                enterRoom(Direction.EAST)
                return
            }
        }

        // Clamp inside playable floor walls
        val minX = 0.55f + player.radius
        val maxX = WORLD_W - 0.55f - player.radius
        val minY = 0.55f + player.radius
        val maxY = WORLD_H - 0.55f - player.radius
        player.x = player.x.coerceIn(minX, maxX)
        player.y = player.y.coerceIn(minY, maxY)

        // Obstacle collisions & hazards
        for (obs in room.obstacles) {
            val dx = player.x - obs.x
            val dy = player.y - obs.y
            val dist = hypot(dx, dy)
            when (obs.kind) {
                ObstacleKind.SPIKE -> {
                    if (dist < player.radius + 0.30f) hurtPlayer(1)
                }
                ObstacleKind.FIRE -> {
                    if (dist < player.radius + 0.32f) hurtPlayer(1)
                    val minDist = player.radius + obs.radius * 0.72f
                    if (dist < minDist && dist > 0.001f) {
                        val push = minDist - dist
                        player.x += (dx / dist) * push
                        player.y += (dy / dist) * push
                    }
                }
                ObstacleKind.ROCK, ObstacleKind.POT -> {
                    val minDist = player.radius + obs.radius
                    if (dist < minDist && dist > 0.001f) {
                        val push = minDist - dist
                        player.x += (dx / dist) * push
                        player.y += (dy / dist) * push
                    }
                }
            }
        }

        // Twin-stick shooting
        val sx = shootInputX
        val sy = shootInputY
        val smag = hypot(sx, sy)
        if (smag > 0.25f) {
            val sdx = sx / smag
            val sdy = sy / smag
            player.lookX = sdx
            player.lookY = sdy
            if (player.shootCooldown <= 0f) {
                firePlayerTears(sdx, sdy)
                player.shootCooldown = 1f / player.fireRate
            }
        }
    }

    private fun firePlayerTears(dx: Float, dy: Float) {
        val baseAngle = atan2(dy, dx)
        val angles = if (player.tripleShot) {
            listOf(baseAngle - 0.19f, baseAngle, baseAngle + 0.19f)
        } else {
            listOf(baseAngle)
        }
        val tearColor = when {
            player.spectral -> Color(0xFFB48EFF)
            player.homing -> Color(0xFF6CD16A)
            player.damage >= 5f -> Color(0xFFFFD87D)
            else -> Color(0xFF5CE1E6)
        }
        val tearRadius = (0.17f + (player.damage - 3.5f) * 0.022f).coerceIn(0.16f, 0.28f)
        for (a in angles) {
            val vx = cos(a) * player.tearSpeed + player.vx * 0.24f
            val vy = sin(a) * player.tearSpeed + player.vy * 0.24f
            projectiles.add(
                Projectile(
                    id = newId(),
                    x = player.x + cos(a) * 0.25f,
                    y = player.y + sin(a) * 0.25f,
                    vx = vx,
                    vy = vy,
                    damage = if (player.tripleShot) player.damage * 0.85f else player.damage,
                    radius = tearRadius,
                    fromPlayer = true,
                    life = player.rangeSec,
                    maxLife = player.rangeSec,
                    spectral = player.spectral,
                    homing = player.homing,
                    color = tearColor,
                )
            )
        }
        sound.tearShot()
    }

    private fun enterRoom(dir: Direction) {
        val nextPos = GridPos(currentPos.x + dir.dx, currentPos.y + dir.dy)
        val nextRoom = rooms[nextPos] ?: return
        currentPos = nextPos
        nextRoom.visited = true
        projectiles.clear()
        placedBombs.clear()
        particles.clear()
        floatingTexts.clear()
        transitionAlpha = 0.72f
        roomSwapCooldown = 0.28f

        when (dir) {
            Direction.NORTH -> {
                player.x = WORLD_W / 2f
                player.y = WORLD_H - 1.15f
            }
            Direction.SOUTH -> {
                player.x = WORLD_W / 2f
                player.y = 1.15f
            }
            Direction.WEST -> {
                player.x = WORLD_W - 1.15f
                player.y = WORLD_H / 2f
            }
            Direction.EAST -> {
                player.x = 1.15f
                player.y = WORLD_H / 2f
            }
        }
        player.vx = 0f
        player.vy = 0f

        if (nextRoom.type == RoomType.BOSS && !nextRoom.cleared) {
            sound.bossRoar()
            shakeIntensity = 6f
        } else {
            sound.doorOpen()
        }
        pushSnapshot()
    }

    private fun updateProjectiles(dt: Float, room: Room) {
        val iter = projectiles.iterator()
        while (iter.hasNext()) {
            val p = iter.next()
            p.life -= dt
            if (p.life <= 0f) {
                spawnSplash(p.x, p.y, p.color, 5)
                iter.remove()
                continue
            }

            // Gentle homing curve for Seer Orb relic
            if (p.fromPlayer && p.homing && room.enemies.isNotEmpty()) {
                val nearest = room.enemies.minByOrNull { hypot(it.x - p.x, it.y - p.y) }
                if (nearest != null) {
                    val dist = hypot(nearest.x - p.x, nearest.y - p.y)
                    if (dist < 4.5f && dist > 0.1f) {
                        val speed = hypot(p.vx, p.vy)
                        val curA = atan2(p.vy, p.vx)
                        val tgtA = atan2(nearest.y - p.y, nearest.x - p.x)
                        var diff = tgtA - curA
                        while (diff > PI) diff -= (2 * PI).toFloat()
                        while (diff < -PI) diff += (2 * PI).toFloat()
                        val newA = curA + diff.coerceIn(-4.2f * dt, 4.2f * dt)
                        p.vx = cos(newA) * speed
                        p.vy = sin(newA) * speed
                    }
                }
            }

            p.x += p.vx * dt
            p.y += p.vy * dt

            // Subtle tear drop arc at end of range
            val ratio = p.life / p.maxLife
            p.z = if (ratio < 0.28f) (ratio / 0.28f) * 0.35f else 0.35f

            // Wall collision
            if (p.x < 0.55f || p.x > WORLD_W - 0.55f || p.y < 0.55f || p.y > WORLD_H - 0.55f) {
                spawnSplash(p.x.coerceIn(0.55f, WORLD_W - 0.55f), p.y.coerceIn(0.55f, WORLD_H - 0.55f), p.color, 5)
                sound.tearSplat()
                iter.remove()
                continue
            }

            // Obstacle collision (spectral ignores rocks)
            var hitObstacle = false
            if (!p.spectral) {
                val obsIter = room.obstacles.iterator()
                while (obsIter.hasNext()) {
                    val obs = obsIter.next()
                    if (obs.kind == ObstacleKind.SPIKE) continue
                    if (hypot(p.x - obs.x, p.y - obs.y) < p.radius + obs.radius * 0.85f) {
                        if (obs.kind == ObstacleKind.POT && p.fromPlayer) {
                            breakPot(room, obs)
                            obsIter.remove()
                        }
                        hitObstacle = true
                        break
                    }
                }
            }
            if (hitObstacle) {
                spawnSplash(p.x, p.y, p.color, 5)
                sound.tearSplat()
                iter.remove()
                continue
            }

            if (p.fromPlayer) {
                var removed = false
                val eIter = room.enemies.iterator()
                while (eIter.hasNext()) {
                    val e = eIter.next()
                    if (e.id in p.hitEnemyIds) continue
                    if (e.jumpZ > 0.6f) continue // enemy leaping in air
                    if (hypot(p.x - e.x, p.y - e.y) < p.radius + e.radius) {
                        p.hitEnemyIds.add(e.id)
                        damageEnemy(room, e, p.damage, p.x, p.y)
                        spawnSplash(p.x, p.y, p.color, 6)
                        if (!p.spectral) {
                            removed = true
                            break
                        }
                    }
                }
                if (removed) {
                    iter.remove()
                    continue
                }
            } else {
                if (hypot(p.x - player.x, p.y - player.y) < p.radius + player.radius * 0.82f) {
                    hurtPlayer(1)
                    spawnSplash(p.x, p.y, p.color, 6)
                    iter.remove()
                    continue
                }
            }
        }
    }

    private fun updateEnemies(dt: Float, room: Room) {
        val list = room.enemies.toList()
        for (e in list) {
            if (e !in room.enemies) continue
            if (e.hitFlash > 0f) e.hitFlash = (e.hitFlash - dt).coerceAtLeast(0f)
            e.animPhase += dt * 6f
            e.cooldown -= dt

            val dx = player.x - e.x
            val dy = player.y - e.y
            val dist = hypot(dx, dy).coerceAtLeast(0.01f)
            val toPx = dx / dist
            val toPy = dy / dist
            e.facingX = toPx
            e.facingY = toPy

            when (e.kind) {
                EnemyKind.FLY -> {
                    val wobble = sin(e.animPhase * 1.6f) * 1.1f
                    val speed = 1.95f
                    e.vx += ((toPx * speed - toPy * wobble * 0.3f) - e.vx) * (4f * dt).coerceAtMost(1f)
                    e.vy += ((toPy * speed + toPx * wobble * 0.3f) - e.vy) * (4f * dt).coerceAtMost(1f)
                    e.x += e.vx * dt
                    e.y += e.vy * dt
                }

                EnemyKind.HOPPER -> {
                    if (e.jumpZ > 0f || e.jumpVz > 0f) {
                        e.jumpZ += e.jumpVz * dt
                        e.jumpVz -= 14f * dt
                        e.x += e.vx * dt
                        e.y += e.vy * dt
                        if (e.jumpZ <= 0f) {
                            e.jumpZ = 0f
                            e.jumpVz = 0f
                            e.vx = 0f
                            e.vy = 0f
                            e.isTelegraphing = false
                            e.cooldown = 0.85f + Random.nextFloat() * 0.55f
                            spawnSplash(e.x, e.y, Color(0xFF9C7A63), 4)
                        }
                    } else if (e.cooldown <= 0.28f && e.cooldown > 0f) {
                        e.isTelegraphing = true
                    } else if (e.cooldown <= 0f) {
                        e.isTelegraphing = false
                        val hopSpeed = 3.6f
                        e.vx = toPx * hopSpeed
                        e.vy = toPy * hopSpeed
                        e.jumpVz = 5.4f
                    }
                }

                EnemyKind.SPITTER -> {
                    // Keep medium distance and fire blood glob
                    val desired = if (dist < 3.0f) -1f else if (dist > 5.0f) 0.8f else 0f
                    e.vx += ((toPx * desired * 1.7f) - e.vx) * (4f * dt).coerceAtMost(1f)
                    e.vy += ((toPy * desired * 1.7f) - e.vy) * (4f * dt).coerceAtMost(1f)
                    e.x += e.vx * dt
                    e.y += e.vy * dt
                    e.isTelegraphing = e.cooldown in 0f..0.38f
                    if (e.cooldown <= 0f) {
                        fireEnemyProjectile(e.x, e.y, toPx, toPy, 4.9f)
                        e.cooldown = 1.9f + Random.nextFloat() * 0.6f
                    }
                }

                EnemyKind.CHARGER -> {
                    if (e.stateTimer > 0f) {
                        e.stateTimer -= dt
                        e.x += e.vx * dt
                        e.y += e.vy * dt
                        if (e.stateTimer <= 0f) {
                            e.vx *= 0.2f
                            e.vy *= 0.2f
                            e.cooldown = 1.3f
                        }
                    } else {
                        e.vx *= (1f - 5f * dt).coerceAtLeast(0f)
                        e.vy *= (1f - 5f * dt).coerceAtLeast(0f)
                        e.x += e.vx * dt
                        e.y += e.vy * dt
                        e.isTelegraphing = e.cooldown in 0f..0.45f
                        if (e.cooldown <= 0f) {
                            e.isTelegraphing = false
                            e.vx = toPx * 6.4f
                            e.vy = toPy * 6.4f
                            e.stateTimer = 0.62f
                        }
                    }
                }

                EnemyKind.ORBITER -> {
                    // Strafe around player & shoot twin orbs
                    val perpX = -toPy
                    val perpY = toPx
                    val spd = 2.0f
                    e.vx += ((perpX * spd + toPx * 0.45f) - e.vx) * (3.5f * dt).coerceAtMost(1f)
                    e.vy += ((perpY * spd + toPy * 0.45f) - e.vy) * (3.5f * dt).coerceAtMost(1f)
                    e.x += e.vx * dt
                    e.y += e.vy * dt
                    e.isTelegraphing = e.cooldown in 0f..0.3f
                    if (e.cooldown <= 0f) {
                        val a = atan2(toPy, toPx)
                        fireEnemyProjectile(e.x, e.y, cos(a - 0.16f), sin(a - 0.16f), 4.6f)
                        fireEnemyProjectile(e.x, e.y, cos(a + 0.16f), sin(a + 0.16f), 4.6f)
                        e.cooldown = 2.2f
                    }
                }

                EnemyKind.BOSS_GORGOROTH -> updateBossGorgoroth(e, dt, toPx, toPy)
                EnemyKind.BOSS_OSARIO -> updateBossOsario(room, e, dt, toPx, toPy)
                EnemyKind.BOSS_ESPECTRO -> updateBossEspectro(e, dt, toPx, toPy)
            }

            // Soft separation between enemies
            for (other in room.enemies) {
                if (other === e || other.isBoss) continue
                val ox = e.x - other.x
                val oy = e.y - other.y
                val od = hypot(ox, oy)
                val minD = e.radius + other.radius
                if (od < minD && od > 0.001f) {
                    val push = (minD - od) * 0.5f * (if (e.isBoss) 0.1f else 1f)
                    e.x += (ox / od) * push
                    e.y += (oy / od) * push
                }
            }

            // Keep inside room bounds
            e.x = e.x.coerceIn(0.6f + e.radius, WORLD_W - 0.6f - e.radius)
            e.y = e.y.coerceIn(0.6f + e.radius, WORLD_H - 0.6f - e.radius)

            // Non-flying enemy obstacle collision
            if (e.kind != EnemyKind.FLY && e.kind != EnemyKind.BOSS_ESPECTRO && e.jumpZ < 0.4f) {
                for (obs in room.obstacles) {
                    if (obs.kind == ObstacleKind.SPIKE) continue
                    val odx = e.x - obs.x
                    val ody = e.y - obs.y
                    val od = hypot(odx, ody)
                    val minD = e.radius + obs.radius
                    if (od < minD && od > 0.001f) {
                        e.x += (odx / od) * (minD - od)
                        e.y += (ody / od) * (minD - od)
                    }
                }
            }

            // Contact damage to player
            if (e.jumpZ < 0.45f && hypot(player.x - e.x, player.y - e.y) < player.radius + e.radius * 0.85f) {
                hurtPlayer(1)
            }
        }
    }

    private fun updateBossGorgoroth(e: Enemy, dt: Float, toPx: Float, toPy: Float) {
        if (e.jumpZ > 0f || e.jumpVz > 0f) {
            e.jumpZ += e.jumpVz * dt
            e.jumpVz -= 13.5f * dt
            e.x += e.vx * dt
            e.y += e.vy * dt
            if (e.jumpZ <= 0f) {
                e.jumpZ = 0f
                e.jumpVz = 0f
                e.vx = 0f
                e.vy = 0f
                shakeIntensity = 7f
                sound.bombExplode()
                spawnSplash(e.x, e.y, Color(0xFFD93848), 14)
                // Ring burst of 8 blood shots
                val shots = 8
                for (i in 0 until shots) {
                    val a = (2 * PI.toFloat() * i) / shots + e.animPhase * 0.1f
                    fireEnemyProjectile(e.x, e.y, cos(a), sin(a), 4.8f)
                }
                e.cooldown = 1.45f
            }
        } else {
            e.isTelegraphing = e.cooldown in 0f..0.45f
            if (e.cooldown <= 0f) {
                e.isTelegraphing = false
                if (Random.nextFloat() < 0.55f) {
                    // Big leap toward player
                    e.vx = toPx * 4.3f
                    e.vy = toPy * 4.3f
                    e.jumpVz = 7.2f
                } else {
                    // Fan volley of 5 shots
                    val baseA = atan2(toPy, toPx)
                    for (k in -2..2) {
                        val a = baseA + k * 0.22f
                        fireEnemyProjectile(e.x, e.y, cos(a), sin(a), 5.2f)
                    }
                    e.cooldown = 1.35f
                }
            }
        }
    }

    private fun updateBossOsario(room: Room, e: Enemy, dt: Float, toPx: Float, toPy: Float) {
        val drift = sin(e.animPhase * 0.45f) * 1.3f
        e.x += (toPx * 0.7f + drift) * dt
        e.y += toPy * 0.55f * dt
        e.isTelegraphing = e.cooldown in 0f..0.4f
        if (e.cooldown <= 0f) {
            e.isTelegraphing = false
            val fliesAlive = room.enemies.count { it.kind == EnemyKind.FLY }
            if (fliesAlive < 3 && Random.nextFloat() < 0.5f) {
                for (side in listOf(-0.9f, 0.9f)) {
                    room.enemies.add(
                        Enemy(
                            id = newId(),
                            kind = EnemyKind.FLY,
                            x = (e.x + side).coerceIn(1.2f, WORLD_W - 1.2f),
                            y = e.y,
                            hp = 8f + floorNumber * 2f,
                            maxHp = 8f + floorNumber * 2f,
                            radius = 0.28f,
                        )
                    )
                }
                spawnSplash(e.x, e.y, Color(0xFFB5A490), 10)
            } else {
                val baseA = atan2(toPy, toPx)
                for (k in -1..1) {
                    fireEnemyProjectile(e.x, e.y, cos(baseA + k * 0.26f), sin(baseA + k * 0.26f), 5.0f)
                }
            }
            e.cooldown = 1.65f
        }
    }

    private fun updateBossEspectro(e: Enemy, dt: Float, toPx: Float, toPy: Float) {
        val orbitX = WORLD_W / 2f + cos(e.animPhase * 0.3f) * 3.2f
        val orbitY = WORLD_H / 2f + sin(e.animPhase * 0.6f) * 1.6f
        e.x += (orbitX - e.x) * 1.9f * dt
        e.y += (orbitY - e.y) * 1.9f * dt
        e.isTelegraphing = e.cooldown in 0f..0.38f
        if (e.cooldown <= 0f) {
            e.isTelegraphing = false
            val phase2 = e.hp / e.maxHp < 0.5f
            val count = if (phase2) 10 else 6
            val offset = e.animPhase * 0.5f
            for (i in 0 until count) {
                val a = offset + (2f * PI.toFloat() * i) / count
                fireEnemyProjectile(e.x, e.y, cos(a), sin(a), 4.6f, color = Color(0xFFB48EFF))
            }
            val baseA = atan2(toPy, toPx)
            fireEnemyProjectile(e.x, e.y, cos(baseA), sin(baseA), 6.0f, color = Color(0xFFFF6D8A))
            e.cooldown = if (phase2) 1.1f else 1.5f
        }
    }

    private fun fireEnemyProjectile(
        x: Float,
        y: Float,
        dx: Float,
        dy: Float,
        speed: Float,
        color: Color = Color(0xFFEA4C5A),
    ) {
        projectiles.add(
            Projectile(
                id = newId(),
                x = x,
                y = y,
                vx = dx * speed,
                vy = dy * speed,
                damage = 1f,
                radius = 0.18f,
                fromPlayer = false,
                life = 2.6f,
                maxLife = 2.6f,
                color = color,
            )
        )
    }

    private fun damageEnemy(room: Room, e: Enemy, dmg: Float, srcX: Float, srcY: Float) {
        e.hp -= dmg
        e.hitFlash = 0.12f
        val kdx = e.x - srcX
        val kdy = e.y - srcY
        val kd = hypot(kdx, kdy).coerceAtLeast(0.01f)
        val kb = if (e.isBoss) 0.5f else 2.2f
        e.vx += (kdx / kd) * kb
        e.vy += (kdy / kd) * kb

        if (e.hp <= 0f) {
            room.enemies.remove(e)
            enemiesKilled++
            val pts = if (e.isBoss) 600 * floorNumber else 50 * floorNumber
            score += pts
            checkRecords()
            room.decals.add(
                FloorDecal(
                    x = e.x,
                    y = e.y,
                    size = if (e.isBoss) 1.2f else 0.5f,
                    isBlood = true,
                    seed = Random.nextInt(999),
                )
            )
            spawnSplash(e.x, e.y, Color(0xFFD93848), if (e.isBoss) 28 else 11)
            floatingTexts.add(FloatingText(e.x, e.y - 0.3f, "+$pts", Color(0xFFFFD87D)))
            if (e.isBoss) {
                hitstopTimer = 0.09f
                shakeIntensity = 12f
                sound.bombExplode()
            } else {
                hitstopTimer = 0.025f
                shakeIntensity = 2.5f
                sound.enemyDie()
            }
        } else {
            sound.enemyHurt()
        }
    }

    private fun hurtPlayer(halfHearts: Int) {
        if (player.invulnTimer > 0f || phase != GamePhase.PLAYING) return
        player.invulnTimer = 1.05f
        damageVignette = 0.85f
        shakeIntensity = 7f
        sound.playerHurt()

        if (player.soulHp > 0) {
            val absorb = halfHearts.coerceAtMost(player.soulHp)
            player.soulHp -= absorb
            val rem = halfHearts - absorb
            if (rem > 0) player.hp = (player.hp - rem).coerceAtLeast(0)
        } else {
            player.hp = (player.hp - halfHearts).coerceAtLeast(0)
        }
        spawnSplash(player.x, player.y, Color(0xFFD93848), 9)

        if (player.hp <= 0) {
            phase = GamePhase.GAME_OVER
            checkRecords()
        }
        pushSnapshot()
    }

    private fun updateBombs(dt: Float, room: Room) {
        val iter = placedBombs.iterator()
        while (iter.hasNext()) {
            val b = iter.next()
            b.fuse -= dt
            if (b.fuse <= 0f) {
                explodeBomb(room, b)
                iter.remove()
            }
        }
    }

    private fun explodeBomb(room: Room, b: PlacedBomb) {
        val blastR = 2.15f
        sound.bombExplode()
        shakeIntensity = 11f
        hitstopTimer = 0.05f
        spawnSplash(b.x, b.y, Color(0xFFFF9E44), 26)
        spawnSplash(b.x, b.y, Color(0xFF3A2D26), 14)

        room.decals.add(FloorDecal(b.x, b.y, 1.05f, isBlood = false, seed = Random.nextInt(999)))

        // Break nearby rocks & pots
        val obsIter = room.obstacles.iterator()
        while (obsIter.hasNext()) {
            val obs = obsIter.next()
            if (obs.kind == ObstacleKind.ROCK || obs.kind == ObstacleKind.POT) {
                if (hypot(obs.x - b.x, obs.y - b.y) < blastR) {
                    if (obs.kind == ObstacleKind.POT) breakPot(room, obs)
                    else {
                        spawnSplash(obs.x, obs.y, Color(0xFF806E62), 10)
                        if (Random.nextFloat() < 0.25f) spawnRandomPickup(room, obs.x, obs.y)
                    }
                    obsIter.remove()
                }
            }
        }

        // Heavy damage to enemies
        for (e in room.enemies.toList()) {
            if (hypot(e.x - b.x, e.y - b.y) < blastR + e.radius * 0.6f) {
                damageEnemy(room, e, 24f, b.x, b.y)
            }
        }

        // Hurt player if caught in blast
        if (hypot(player.x - b.x, player.y - b.y) < blastR * 0.72f) {
            hurtPlayer(2)
        }
    }

    private fun breakPot(room: Room, obs: Obstacle) {
        spawnSplash(obs.x, obs.y, Color(0xFFAA7C5B), 8)
        if (Random.nextFloat() < 0.36f) {
            spawnRandomPickup(room, obs.x, obs.y)
        }
    }

    private fun onRoomCleared(room: Room) {
        room.cleared = true
        sound.doorOpen()
        if (room.type == RoomType.BOSS) {
            room.hasTrapdoor = true
            // Spawn bonus relic pedestal in cleared boss arena
            val owned = player.relics.toSet()
            val pool = RelicId.entries.filter { it !in owned }
            val reward = if (pool.isNotEmpty()) pool.random() else RelicId.AMBER_EYE
            room.pedestals.add(
                PedestalItem(
                    id = newId(),
                    relic = reward,
                    x = WORLD_W / 2f,
                    y = WORLD_H / 2f + 1.15f,
                )
            )
            // Guarantee a heart recovery drop too
            room.pickups.add(
                Pickup(id = newId(), kind = PickupKind.HEART, x = WORLD_W / 2f - 1.5f, y = WORLD_H / 2f + 1.15f)
            )
            floatingTexts.add(FloatingText(WORLD_W / 2f, WORLD_H / 2f - 1.2f, "¡JEFE DERROTADO!", Color(0xFFF2B84B)))
        } else if (room.type == RoomType.NORMAL) {
            spawnRandomPickup(room, WORLD_W / 2f, WORLD_H / 2f)
        }
        pushSnapshot()
    }

    private fun spawnRandomPickup(room: Room, x: Float, y: Float) {
        val roll = Random.nextFloat()
        val kind = when {
            roll < 0.34f -> PickupKind.COIN
            roll < 0.56f -> PickupKind.HEART
            roll < 0.72f -> PickupKind.BOMB
            roll < 0.85f -> PickupKind.KEY
            else -> PickupKind.SOUL_HEART
        }
        val a = Random.nextFloat() * 6.28f
        room.pickups.add(
            Pickup(
                id = newId(),
                kind = kind,
                x = x,
                y = y,
                vx = cos(a) * 1.4f,
                vy = sin(a) * 1.4f,
            )
        )
    }

    private fun updatePickups(dt: Float, room: Room) {
        val iter = room.pickups.iterator()
        while (iter.hasNext()) {
            val pk = iter.next()
            pk.bobPhase += dt * 4.5f
            pk.x = (pk.x + pk.vx * dt).coerceIn(0.95f, WORLD_W - 0.95f)
            pk.y = (pk.y + pk.vy * dt).coerceIn(0.95f, WORLD_H - 0.95f)
            pk.vx *= (1f - 5f * dt).coerceAtLeast(0f)
            pk.vy *= (1f - 5f * dt).coerceAtLeast(0f)

            if (hypot(player.x - pk.x, player.y - pk.y) < player.radius + 0.42f) {
                if (pk.priceCoins > 0) {
                    if (player.coins < pk.priceCoins) continue
                    player.coins -= pk.priceCoins
                }
                val collected = applyPickup(pk)
                if (collected) {
                    iter.remove()
                    pushSnapshot()
                }
            }
        }
    }

    private fun applyPickup(pk: Pickup): Boolean {
        return when (pk.kind) {
            PickupKind.COIN -> {
                player.coins++
                score += 25
                sound.pickupCoin()
                floatingTexts.add(FloatingText(pk.x, pk.y - 0.2f, "+1 Oro", Color(0xFFF2B84B)))
                true
            }
            PickupKind.KEY -> {
                player.keys++
                sound.pickupItem()
                floatingTexts.add(FloatingText(pk.x, pk.y - 0.2f, "+1 Llave", Color(0xFFEDE2CF)))
                true
            }
            PickupKind.BOMB -> {
                player.bombs++
                sound.pickupItem()
                floatingTexts.add(FloatingText(pk.x, pk.y - 0.2f, "+1 Bomba", Color(0xFFFF9E64)))
                true
            }
            PickupKind.HEART -> {
                if (player.hp >= player.maxHp && pk.priceCoins == 0) return false
                player.hp = (player.hp + 2).coerceAtMost(player.maxHp)
                sound.pickupHeart()
                floatingTexts.add(FloatingText(pk.x, pk.y - 0.2f, "+1 ❤️", Color(0xFFD93848)))
                true
            }
            PickupKind.HALF_HEART -> {
                if (player.hp >= player.maxHp && pk.priceCoins == 0) return false
                player.hp = (player.hp + 1).coerceAtMost(player.maxHp)
                sound.pickupHeart()
                true
            }
            PickupKind.SOUL_HEART -> {
                player.soulHp = (player.soulHp + 2).coerceAtMost(8)
                sound.pickupHeart()
                floatingTexts.add(FloatingText(pk.x, pk.y - 0.2f, "+Alma", Color(0xFF79A8F8)))
                true
            }
        }
    }

    private fun updatePedestals(room: Room) {
        for (ped in room.pedestals) {
            if (ped.collected) continue
            if (hypot(player.x - ped.x, player.y - ped.y) < player.radius + 0.56f) {
                if (ped.priceCoins > 0 && player.coins < ped.priceCoins) continue
                if (ped.priceCoins > 0) player.coins -= ped.priceCoins
                ped.collected = true
                grantRelic(ped.relic)
            }
        }
    }

    private fun grantRelic(relic: RelicId) {
        player.relics.add(relic)
        when (relic) {
            RelicId.TRIPLE_TEAR -> player.tripleShot = true
            RelicId.AMBER_EYE -> {
                player.damage += 1.5f
                player.rangeSec += 0.14f
            }
            RelicId.ASH_BOOTS -> {
                player.speed = (player.speed + 0.85f).coerceAtMost(6.8f)
                player.fireRate = (player.fireRate + 0.7f).coerceAtMost(6.0f)
            }
            RelicId.BLOOD_PACT -> {
                player.maxHp = (player.maxHp + 2).coerceAtMost(14)
                player.hp = (player.hp + 2).coerceAtMost(player.maxHp)
                player.damage += 1.0f
            }
            RelicId.SPECTRAL_CRYSTAL -> player.spectral = true
            RelicId.SEER_ORB -> player.homing = true
            RelicId.IRON_HEART -> {
                player.soulHp = (player.soulHp + 4).coerceAtMost(10)
                player.hp = player.maxHp
            }
            RelicId.BONE_CROWN -> player.hasOrbital = true
        }
        score += 150
        checkRecords()
        activeRelicBanner = relic
        relicBannerTimer = 3.2f
        sound.relicFanfare()
        spawnSplash(player.x, player.y, relic.accentColor, 20)
        pushSnapshot()
    }

    private fun spawnSplash(x: Float, y: Float, color: Color, count: Int) {
        for (i in 0 until count) {
            if (particles.size > 160) particles.removeAt(0)
            val a = Random.nextFloat() * 2f * PI.toFloat()
            val spd = 0.8f + Random.nextFloat() * 3.4f
            val life = 0.25f + Random.nextFloat() * 0.35f
            particles.add(
                Particle(
                    x = x,
                    y = y,
                    vx = cos(a) * spd,
                    vy = sin(a) * spd,
                    size = 0.05f + Random.nextFloat() * 0.09f,
                    color = color,
                    life = life,
                    maxLife = life,
                    gravity = 6f,
                    z = 0.25f,
                    vz = 1.5f + Random.nextFloat() * 2.2f,
                )
            )
        }
    }

    private fun updateParticles(dt: Float) {
        val iter = particles.iterator()
        while (iter.hasNext()) {
            val pt = iter.next()
            pt.life -= dt
            if (pt.life <= 0f) {
                iter.remove()
                continue
            }
            pt.x += pt.vx * dt
            pt.y += pt.vy * dt
            pt.vx *= (1f - 3.5f * dt).coerceAtLeast(0f)
            pt.vy *= (1f - 3.5f * dt).coerceAtLeast(0f)
            pt.vz -= pt.gravity * dt
            pt.z = (pt.z + pt.vz * dt).coerceAtLeast(0f)
        }
    }

    private fun updateFloatingTexts(dt: Float) {
        val iter = floatingTexts.iterator()
        while (iter.hasNext()) {
            val ft = iter.next()
            ft.life -= dt
            ft.y -= dt * 0.9f
            if (ft.life <= 0f) iter.remove()
        }
    }

    private fun checkRecords() {
        if (score > prefs.bestScore) {
            prefs.bestScore = score
            newRecordThisRun = true
        }
        if (floorNumber > prefs.bestFloor) {
            prefs.bestFloor = floorNumber
        }
    }

    private fun buildMinimap(): List<MinimapRoomInfo> {
        val visitedSet = rooms.values.filter { it.visited }.map { it.pos }.toSet()
        return rooms.values.mapNotNull { r ->
            val adjacentToVisited = Direction.entries.any { GridPos(r.pos.x + it.dx, r.pos.y + it.dy) in visitedSet }
            if (!r.visited && !adjacentToVisited) return@mapNotNull null
            MinimapRoomInfo(
                x = r.pos.x,
                y = r.pos.y,
                type = r.type,
                visited = r.visited,
                cleared = r.cleared,
                current = (r.pos == currentPos),
                revealed = r.visited || r.type == RoomType.BOSS || r.type == RoomType.TREASURE || r.type == RoomType.SHOP,
            )
        }
    }

    fun pushSnapshot() {
        val room = currentRoom
        val boss = room?.enemies?.firstOrNull { it.isBoss }
        val bossName = boss?.kind?.let {
            when (it) {
                EnemyKind.BOSS_GORGOROTH -> "Gorgoroth el Saltador"
                EnemyKind.BOSS_OSARIO -> "Osario del Enjambre"
                EnemyKind.BOSS_ESPECTRO -> "Espectro de Ceniza"
                else -> null
            }
        }
        _snapshot.value = GameUiSnapshot(
            phase = phase,
            floor = floorNumber,
            biome = biome,
            hp = player.hp,
            maxHp = player.maxHp,
            soulHp = player.soulHp,
            coins = player.coins,
            keys = player.keys,
            bombs = player.bombs,
            score = score,
            enemiesKilled = enemiesKilled,
            bestFloor = prefs.bestFloor,
            bestScore = prefs.bestScore,
            newRecord = newRecordThisRun,
            soundEnabled = sound.enabled,
            roomType = room?.type ?: RoomType.START,
            roomCleared = room?.cleared ?: true,
            hasTrapdoor = room?.hasTrapdoor ?: false,
            bossName = bossName,
            bossHpRatio = if (boss != null && boss.maxHp > 0f) (boss.hp / boss.maxHp).coerceIn(0f, 1f) else 0f,
            relics = player.relics.toList(),
            activeRelicBanner = activeRelicBanner,
            floorBannerText = floorBannerText,
            minimapRooms = buildMinimap(),
            playerDamage = player.damage,
            playerFireRate = player.fireRate,
            playerSpeed = player.speed,
            playerRange = player.rangeSec,
            showHelp = showHelp,
        )
    }
}
