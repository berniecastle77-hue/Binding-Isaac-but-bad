package com.example.game

import androidx.compose.ui.graphics.Color

const val WORLD_W = 13f
const val WORLD_H = 7f
const val TILE_SIZE = 1f

enum class Direction(val dx: Int, val dy: Int) {
    NORTH(0, -1),
    SOUTH(0, 1),
    EAST(1, 0),
    WEST(-1, 0);

    fun opposite(): Direction = when (this) {
        NORTH -> SOUTH
        SOUTH -> NORTH
        EAST -> WEST
        WEST -> EAST
    }
}

enum class RoomType {
    START,
    NORMAL,
    TREASURE,
    SHOP,
    BOSS,
}

enum class FloorBiome(val label: String) {
    CELLAR("El Sótano"),
    CATACOMBS("Las Catacumbas"),
    DEPTHS("Las Profundidades"),
}

enum class EnemyKind {
    FLY,
    HOPPER,
    SPITTER,
    CHARGER,
    ORBITER,
    BOSS_GORGOROTH,
    BOSS_OSARIO,
    BOSS_ESPECTRO,
}

enum class ObstacleKind {
    ROCK,
    POT,
    SPIKE,
    FIRE,
}

enum class PickupKind {
    HEART,
    HALF_HEART,
    SOUL_HEART,
    COIN,
    KEY,
    BOMB,
}

enum class RelicId(
    val title: String,
    val description: String,
    val shortEffect: String,
    val accentColor: Color,
    val shopPrice: Int = 12,
) {
    TRIPLE_TEAR(
        title = "Trinidad de Lágrimas",
        description = "Disparas tres lágrimas en abanico con cada ataque.",
        shortEffect = "Disparo x3",
        accentColor = Color(0xFF5CE1E6),
        shopPrice = 15,
    ),
    AMBER_EYE(
        title = "Ojo de Ámbar",
        description = "Aumenta el daño y el tamaño de tus lágrimas.",
        shortEffect = "+1.5 Daño",
        accentColor = Color(0xFFF2B84B),
        shopPrice = 12,
    ),
    ASH_BOOTS(
        title = "Botas de Ceniza",
        description = "Corres más rápido y disparas con mayor cadencia.",
        shortEffect = "+Vel / +Cad.",
        accentColor = Color(0xFFFF9E64),
        shopPrice = 10,
    ),
    BLOOD_PACT(
        title = "Pacto Carmesí",
        description = "Ganas +1 corazón máximo y más poder de impacto.",
        shortEffect = "+1 ❤️ / +1 Daño",
        accentColor = Color(0xFFD93848),
        shopPrice = 14,
    ),
    SPECTRAL_CRYSTAL(
        title = "Cristal Espectral",
        description = "Tus lágrimas atraviesan enemigos y obstáculos.",
        shortEffect = "Perforación",
        accentColor = Color(0xFFB48EFF),
        shopPrice = 15,
    ),
    SEER_ORB(
        title = "Ojo del Vidente",
        description = "Las lágrimas se desvían suavemente hacia el enemigo cercano.",
        shortEffect = "Teledirigido",
        accentColor = Color(0xFF6CD16A),
        shopPrice = 15,
    ),
    IRON_HEART(
        title = "Corazón de Hierro",
        description = "Añade 2 corazones de alma protectores y restaura salud.",
        shortEffect = "+2 Alma",
        accentColor = Color(0xFF79A8F8),
        shopPrice = 10,
    ),
    BONE_CROWN(
        title = "Corona de Hueso",
        description = "Invoca un orbe protector que gira y bloquea disparos enemigos.",
        shortEffect = "Orbe Escudo",
        accentColor = Color(0xFFEDE2CF),
        shopPrice = 14,
    ),
}

data class GridPos(val x: Int, val y: Int)

data class Obstacle(
    val id: Int,
    val x: Float,
    val y: Float,
    val kind: ObstacleKind,
    var hp: Int = 1,
    val radius: Float = 0.44f,
)

data class Enemy(
    val id: Int,
    val kind: EnemyKind,
    var x: Float,
    var y: Float,
    var vx: Float = 0f,
    var vy: Float = 0f,
    var hp: Float,
    val maxHp: Float,
    val radius: Float,
    var cooldown: Float = 0.8f,
    var stateTimer: Float = 0f,
    var hitFlash: Float = 0f,
    var isTelegraphing: Boolean = false,
    var jumpZ: Float = 0f,
    var jumpVz: Float = 0f,
    var facingX: Float = 0f,
    var facingY: Float = 1f,
    var animPhase: Float = 0f,
    val isBoss: Boolean = false,
)

data class Projectile(
    val id: Int,
    var x: Float,
    var y: Float,
    var vx: Float,
    var vy: Float,
    val damage: Float,
    val radius: Float,
    val fromPlayer: Boolean,
    var life: Float,
    val maxLife: Float,
    val spectral: Boolean = false,
    val homing: Boolean = false,
    val color: Color,
    val hitEnemyIds: MutableSet<Int> = mutableSetOf(),
    var z: Float = 0.35f,
)

data class Pickup(
    val id: Int,
    val kind: PickupKind,
    var x: Float,
    var y: Float,
    var vx: Float = 0f,
    var vy: Float = 0f,
    var bobPhase: Float = 0f,
    val priceCoins: Int = 0,
)

data class PedestalItem(
    val id: Int,
    val relic: RelicId,
    val x: Float,
    val y: Float,
    var collected: Boolean = false,
    val priceCoins: Int = 0,
)

data class PlacedBomb(
    val id: Int,
    val x: Float,
    val y: Float,
    var fuse: Float = 1.65f,
    val maxFuse: Float = 1.65f,
)

data class Particle(
    var x: Float,
    var y: Float,
    var vx: Float,
    var vy: Float,
    var size: Float,
    var color: Color,
    var life: Float,
    val maxLife: Float,
    var gravity: Float = 0f,
    var z: Float = 0.25f,
    var vz: Float = 0f,
)

data class FloatingText(
    var x: Float,
    var y: Float,
    val text: String,
    val color: Color,
    var life: Float = 0.9f,
    val maxLife: Float = 0.9f,
)

data class FloorDecal(
    val x: Float,
    val y: Float,
    val size: Float,
    val isBlood: Boolean,
    val seed: Int,
)

data class Room(
    val pos: GridPos,
    val type: RoomType,
    val doors: MutableSet<Direction> = mutableSetOf(),
    var visited: Boolean = false,
    var cleared: Boolean = false,
    val obstacles: MutableList<Obstacle> = mutableListOf(),
    val enemies: MutableList<Enemy> = mutableListOf(),
    val pickups: MutableList<Pickup> = mutableListOf(),
    val pedestals: MutableList<PedestalItem> = mutableListOf(),
    val decals: MutableList<FloorDecal> = mutableListOf(),
    var hasTrapdoor: Boolean = false,
    val layoutSeed: Int = 0,
)

data class PlayerState(
    var x: Float = WORLD_W / 2f,
    var y: Float = WORLD_H / 2f,
    var vx: Float = 0f,
    var vy: Float = 0f,
    val radius: Float = 0.36f,
    var hp: Int = 6, // in half-hearts (6 = 3 full red hearts)
    var maxHp: Int = 6,
    var soulHp: Int = 0, // in half-hearts (blue hearts)
    var coins: Int = 0,
    var keys: Int = 1,
    var bombs: Int = 2,
    var damage: Float = 3.5f,
    var fireRate: Float = 2.8f, // shots per second
    var speed: Float = 4.6f,
    var tearSpeed: Float = 8.4f,
    var rangeSec: Float = 0.85f,
    var tripleShot: Boolean = false,
    var spectral: Boolean = false,
    var homing: Boolean = false,
    var hasOrbital: Boolean = false,
    var orbitalAngle: Float = 0f,
    var shootCooldown: Float = 0f,
    var invulnTimer: Float = 0f,
    var lookX: Float = 0f,
    var lookY: Float = 1f,
    var walkPhase: Float = 0f,
    var blinkTimer: Float = 2.5f,
    val relics: MutableList<RelicId> = mutableListOf(),
)

enum class GamePhase {
    MENU,
    PLAYING,
    PAUSED,
    GAME_OVER,
    FLOOR_CLEAR,
}

data class MinimapRoomInfo(
    val x: Int,
    val y: Int,
    val type: RoomType,
    val visited: Boolean,
    val cleared: Boolean,
    val current: Boolean,
    val revealed: Boolean,
)

data class GameUiSnapshot(
    val phase: GamePhase = GamePhase.MENU,
    val floor: Int = 1,
    val biome: FloorBiome = FloorBiome.CELLAR,
    val hp: Int = 6,
    val maxHp: Int = 6,
    val soulHp: Int = 0,
    val coins: Int = 0,
    val keys: Int = 1,
    val bombs: Int = 2,
    val score: Int = 0,
    val enemiesKilled: Int = 0,
    val bestFloor: Int = 1,
    val bestScore: Int = 0,
    val newRecord: Boolean = false,
    val soundEnabled: Boolean = true,
    val roomType: RoomType = RoomType.START,
    val roomCleared: Boolean = true,
    val hasTrapdoor: Boolean = false,
    val bossName: String? = null,
    val bossHpRatio: Float = 0f,
    val relics: List<RelicId> = emptyList(),
    val activeRelicBanner: RelicId? = null,
    val floorBannerText: String? = null,
    val minimapRooms: List<MinimapRoomInfo> = emptyList(),
    val playerDamage: Float = 3.5f,
    val playerFireRate: Float = 2.8f,
    val playerSpeed: Float = 4.6f,
    val playerRange: Float = 0.85f,
    val showHelp: Boolean = false,
)
