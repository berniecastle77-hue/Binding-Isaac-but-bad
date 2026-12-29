package com.example.game

import kotlin.math.abs
import kotlin.random.Random

class FloorGenerator {

    private var nextId = 100

    private fun newId(): Int = nextId++

    fun biomeForFloor(floor: Int): FloorBiome = when ((floor - 1) % 3) {
        0 -> FloorBiome.CELLAR
        1 -> FloorBiome.CATACOMBS
        else -> FloorBiome.DEPTHS
    }

    fun generateFloor(floor: Int, ownedRelics: Set<RelicId>): Map<GridPos, Room> {
        val rng = Random(System.nanoTime() xor (floor * 7919L))
        val targetRooms = (7 + (floor - 1) * 2).coerceIn(7, 11)
        val positions = linkedSetOf(GridPos(0, 0))
        val frontier = mutableListOf(GridPos(0, 0))

        var safety = 0
        while (positions.size < targetRooms && safety < 200) {
            safety++
            val base = frontier[rng.nextInt(frontier.size)]
            val dirs = Direction.entries.shuffled(rng)
            var added = false
            for (d in dirs) {
                val cand = GridPos(base.x + d.dx, base.y + d.dy)
                if (abs(cand.x) > 3 || abs(cand.y) > 3 || cand in positions) continue
                // Keep graph organic rather than a dense square block
                val neighborCount = Direction.entries.count { GridPos(cand.x + it.dx, cand.y + it.dy) in positions }
                if (neighborCount <= 1 || rng.nextFloat() < 0.25f) {
                    positions.add(cand)
                    frontier.add(cand)
                    added = true
                    break
                }
            }
            if (!added && frontier.size > 1) {
                frontier.remove(base)
            }
        }

        // Assign room types
        val start = GridPos(0, 0)
        val others = positions.filter { it != start }
        val sortedByDist = others.sortedByDescending { abs(it.x) + abs(it.y) }

        val leaves = others.filter { p ->
            Direction.entries.count { GridPos(p.x + it.dx, p.y + it.dy) in positions } == 1
        }.sortedByDescending { abs(it.x) + abs(it.y) }

        val bossPos = leaves.firstOrNull() ?: sortedByDist.first()
        val treasurePos = (leaves.filter { it != bossPos }.firstOrNull()
            ?: sortedByDist.firstOrNull { it != bossPos })
        val shopPos = leaves.firstOrNull { it != bossPos && it != treasurePos }
            ?: sortedByDist.firstOrNull { it != bossPos && it != treasurePos }

        val rooms = linkedMapOf<GridPos, Room>()
        val availableRelics = RelicId.entries.filter { it !in ownedRelics }.shuffled(rng).toMutableList()

        for (p in positions) {
            val type = when (p) {
                start -> RoomType.START
                bossPos -> RoomType.BOSS
                treasurePos -> RoomType.TREASURE
                shopPos -> RoomType.SHOP
                else -> RoomType.NORMAL
            }
            val room = Room(
                pos = p,
                type = type,
                visited = (type == RoomType.START),
                cleared = (type == RoomType.START || type == RoomType.TREASURE || type == RoomType.SHOP),
                layoutSeed = rng.nextInt(10000),
            )
            for (d in Direction.entries) {
                if (GridPos(p.x + d.dx, p.y + d.dy) in positions) {
                    room.doors.add(d)
                }
            }
            populateRoom(room, floor, rng, availableRelics)
            rooms[p] = room
        }
        return rooms
    }

    private fun populateRoom(
        room: Room,
        floor: Int,
        rng: Random,
        availableRelics: MutableList<RelicId>,
    ) {
        when (room.type) {
            RoomType.START -> {
                // Warm decorative pots tucked safely in the corners
                addObstacle(room, 1.0f, 1.0f, ObstacleKind.FIRE)
                addObstacle(room, WORLD_W - 1.0f, 1.0f, ObstacleKind.FIRE)
                addObstacle(room, 1.0f, WORLD_H - 1.0f, ObstacleKind.FIRE)
                addObstacle(room, WORLD_W - 1.0f, WORLD_H - 1.0f, ObstacleKind.FIRE)
            }

            RoomType.TREASURE -> {
                addObstacle(room, 1.6f, 1.6f, ObstacleKind.FIRE)
                addObstacle(room, WORLD_W - 1.6f, 1.6f, ObstacleKind.FIRE)
                addObstacle(room, 1.6f, WORLD_H - 1.6f, ObstacleKind.FIRE)
                addObstacle(room, WORLD_W - 1.6f, WORLD_H - 1.6f, ObstacleKind.FIRE)
                val relic = if (availableRelics.isNotEmpty()) {
                    availableRelics.removeAt(0)
                } else {
                    RelicId.entries[rng.nextInt(RelicId.entries.size)]
                }
                room.pedestals.add(
                    PedestalItem(
                        id = newId(),
                        relic = relic,
                        x = WORLD_W / 2f,
                        y = WORLD_H / 2f,
                    )
                )
            }

            RoomType.SHOP -> {
                addObstacle(room, 1.5f, 1.3f, ObstacleKind.FIRE)
                addObstacle(room, WORLD_W - 1.5f, 1.3f, ObstacleKind.FIRE)
                val relic = if (availableRelics.isNotEmpty()) {
                    availableRelics.removeAt(0)
                } else {
                    RelicId.IRON_HEART
                }
                room.pedestals.add(
                    PedestalItem(
                        id = newId(),
                        relic = relic,
                        x = 4.0f,
                        y = WORLD_H / 2f,
                        priceCoins = relic.shopPrice,
                    )
                )
                room.pickups.add(
                    Pickup(
                        id = newId(),
                        kind = PickupKind.HEART,
                        x = WORLD_W / 2f,
                        y = WORLD_H / 2f,
                        priceCoins = 3,
                    )
                )
                room.pickups.add(
                    Pickup(
                        id = newId(),
                        kind = if (rng.nextBoolean()) PickupKind.BOMB else PickupKind.KEY,
                        x = WORLD_W - 4.0f,
                        y = WORLD_H / 2f,
                        priceCoins = 5,
                    )
                )
            }

            RoomType.BOSS -> {
                // Clean open arena with slight corner pots
                addObstacle(room, 1.2f, 1.2f, ObstacleKind.POT)
                addObstacle(room, WORLD_W - 1.2f, 1.2f, ObstacleKind.POT)
                addObstacle(room, 1.2f, WORLD_H - 1.2f, ObstacleKind.POT)
                addObstacle(room, WORLD_W - 1.2f, WORLD_H - 1.2f, ObstacleKind.POT)
                val bossKind = when ((floor - 1) % 3) {
                    0 -> EnemyKind.BOSS_GORGOROTH
                    1 -> EnemyKind.BOSS_OSARIO
                    else -> EnemyKind.BOSS_ESPECTRO
                }
                val hpScale = 1f + (floor - 1) * 0.45f
                val maxHp = when (bossKind) {
                    EnemyKind.BOSS_GORGOROTH -> 85f * hpScale
                    EnemyKind.BOSS_OSARIO -> 105f * hpScale
                    else -> 120f * hpScale
                }
                room.enemies.add(
                    Enemy(
                        id = newId(),
                        kind = bossKind,
                        x = WORLD_W / 2f,
                        y = WORLD_H / 2f - 0.5f,
                        hp = maxHp,
                        maxHp = maxHp,
                        radius = 0.88f,
                        cooldown = 1.25f,
                        isBoss = true,
                    )
                )
            }

            RoomType.NORMAL -> {
                populateNormalObstacles(room, rng)
                populateNormalEnemies(room, floor, rng)
            }
        }
    }

    private fun populateNormalObstacles(room: Room, rng: Random) {
        val pattern = rng.nextInt(5)
        when (pattern) {
            0 -> {
                // Four symmetric pillars
                listOf(3.5f to 2.2f, 9.5f to 2.2f, 3.5f to 4.8f, 9.5f to 4.8f).forEach { (x, y) ->
                    addObstacle(room, x, y, if (rng.nextFloat() < 0.35f) ObstacleKind.POT else ObstacleKind.ROCK)
                }
            }
            1 -> {
                // Corner rocks leaving wide center arena
                addObstacle(room, 1.8f, 1.6f, ObstacleKind.ROCK)
                addObstacle(room, WORLD_W - 1.8f, 1.6f, ObstacleKind.ROCK)
                addObstacle(room, 1.8f, WORLD_H - 1.6f, ObstacleKind.ROCK)
                addObstacle(room, WORLD_W - 1.8f, WORLD_H - 1.6f, ObstacleKind.ROCK)
                addObstacle(room, 2.7f, 1.6f, ObstacleKind.POT)
                addObstacle(room, WORLD_W - 2.7f, WORLD_H - 1.6f, ObstacleKind.POT)
            }
            2 -> {
                // Center cluster with spikes
                addObstacle(room, 5.5f, 3.5f, ObstacleKind.ROCK)
                addObstacle(room, 7.5f, 3.5f, ObstacleKind.ROCK)
                addObstacle(room, 6.5f, 2.3f, ObstacleKind.SPIKE)
                addObstacle(room, 6.5f, 4.7f, ObstacleKind.SPIKE)
            }
            3 -> {
                // Twin fire alcoves and pots
                addObstacle(room, 4.2f, 3.5f, ObstacleKind.FIRE)
                addObstacle(room, 8.8f, 3.5f, ObstacleKind.FIRE)
                addObstacle(room, 1.5f, 1.5f, ObstacleKind.POT)
                addObstacle(room, WORLD_W - 1.5f, WORLD_H - 1.5f, ObstacleKind.POT)
            }
            else -> {
                // Sparse diagonal rocks
                addObstacle(room, 3.5f, 2.5f, ObstacleKind.ROCK)
                addObstacle(room, 9.5f, 4.5f, ObstacleKind.ROCK)
                addObstacle(room, 6.5f, 3.5f, ObstacleKind.POT)
            }
        }
    }

    private fun populateNormalEnemies(room: Room, floor: Int, rng: Random) {
        val count = (2 + rng.nextInt(3) + (floor - 1).coerceAtMost(2)).coerceIn(2, 6)
        val hpScale = 1f + (floor - 1) * 0.25f

        val pool = mutableListOf(EnemyKind.FLY, EnemyKind.HOPPER, EnemyKind.SPITTER)
        if (floor >= 1) pool.add(EnemyKind.CHARGER)
        if (floor >= 2) pool.add(EnemyKind.ORBITER)

        var placed = 0
        var attempts = 0
        while (placed < count && attempts < 80) {
            attempts++
            val ex = 2.0f + rng.nextFloat() * (WORLD_W - 4.0f)
            val ey = 1.6f + rng.nextFloat() * (WORLD_H - 3.2f)
            // Keep clear of exact door entry spots
            if (abs(ex - WORLD_W / 2f) < 1.3f && (ey < 2.1f || ey > WORLD_H - 2.1f)) continue
            if (abs(ey - WORLD_H / 2f) < 1.3f && (ex < 2.3f || ex > WORLD_W - 2.3f)) continue
            if (room.obstacles.any { o ->
                    val dx = o.x - ex
                    val dy = o.y - ey
                    dx * dx + dy * dy < 1.0f
                }
            ) continue
            if (room.enemies.any { e ->
                    val dx = e.x - ex
                    val dy = e.y - ey
                    dx * dx + dy * dy < 1.1f
                }
            ) continue

            val kind = pool[rng.nextInt(pool.size)]
            val baseHp = when (kind) {
                EnemyKind.FLY -> 9f
                EnemyKind.HOPPER -> 14f
                EnemyKind.SPITTER -> 13f
                EnemyKind.CHARGER -> 16f
                EnemyKind.ORBITER -> 15f
                else -> 12f
            }
            val radius = when (kind) {
                EnemyKind.FLY -> 0.28f
                EnemyKind.CHARGER -> 0.38f
                EnemyKind.SPITTER -> 0.36f
                else -> 0.35f
            }
            room.enemies.add(
                Enemy(
                    id = newId(),
                    kind = kind,
                    x = ex,
                    y = ey,
                    hp = baseHp * hpScale,
                    maxHp = baseHp * hpScale,
                    radius = radius,
                    cooldown = 0.6f + rng.nextFloat() * 0.9f,
                    animPhase = rng.nextFloat() * 6.28f,
                )
            )
            placed++
        }
    }

    private fun addObstacle(room: Room, x: Float, y: Float, kind: ObstacleKind) {
        room.obstacles.add(
            Obstacle(
                id = newId(),
                x = x,
                y = y,
                kind = kind,
                hp = if (kind == ObstacleKind.POT) 1 else 999,
            )
        )
    }
}
