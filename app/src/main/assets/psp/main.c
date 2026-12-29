/*
 * Cripta de Lagrimas - Deluxe PSP / PPSSPP Homebrew Edition v5.0 (480x272)
 * Includes:
 *   - MiSide-style animated main menu with copyright-free lantern keeper
 *   - Painted 432x222 dungeon stone texture tinted per biome/special room
 *   - Dynamic 4-mode chiptune BGM + 16 synthesized SFX with split BGM/SFX volume
 *   - 3 playable characters with Active Items (L) and portrait dialogues
 *   - Farolito familiar companion (follows & fires spirit bolts)
 *   - Laser synergies (pot break, Bounce L-reflection, Split shards, Triple braid)
 *   - Room slide transitions, bomb/boss screen flashes, trapdoor drop & Victory/Endless
 *   - Normal / Dificil mode, repeatable Seed presets, and 30/60 FPS option
 *   - Bestiary + 8 Achievements persisted in save.dat
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspge.h>
#include <pspiofilemgr.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

#include "font5x7.h"
#include "psp_audio.h"
#include "menu_art.h"
#include "dungeon_art.h"

PSP_MODULE_INFO("CriptaDeLagrimas", 0, 5, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCREEN_W 480
#define SCREEN_H 272
#define BUF_STRIDE 512
#define FRAME_SIZE (BUF_STRIDE * SCREEN_H * 4)

#define ROOM_X 24
#define ROOM_Y 38
#define ROOM_W 432
#define ROOM_H 222
#define WALL_T 16
#define PI_F 3.14159265f

#define MAX_ROOMS 20
#define MAX_OBS 14
#define MAX_ENEMIES 14
#define MAX_TEARS 64
#define MAX_PICKUPS 16
#define MAX_BOMBS 6
#define MAX_HAZARDS 10
#define MAX_PARTICLES 80
#define MAX_DECALS 32
#define MAX_FTEXTS 16

#define COL(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

#define C_VOID   COL(17, 12, 11)
#define C_PANEL  COL(29, 21, 19)
#define C_PANEL2 COL(43, 32, 28)
#define C_BORDER COL(78, 59, 49)
#define C_CYAN   COL(92, 225, 230)
#define C_GOLD   COL(242, 184, 75)
#define C_RED    COL(217, 56, 72)
#define C_SOUL   COL(121, 168, 248)
#define C_BONE   COL(237, 226, 207)
#define C_MUTED  COL(181, 164, 144)
#define C_GREEN  COL(108, 209, 106)
#define C_PURPLE COL(180, 142, 255)
#define C_ORANGE COL(255, 158, 100)
#define C_PINK   COL(255, 120, 195)

enum GameState {
    STATE_MENU = 0, STATE_BESTIARY = 1, STATE_PLAY = 2,
    STATE_PAUSE = 3, STATE_GAMEOVER = 4, STATE_SETTINGS = 5, STATE_VICTORY = 6
};
enum RoomType {
    ROOM_START = 0, ROOM_NORMAL = 1, ROOM_TREASURE = 2, ROOM_SHOP = 3,
    ROOM_BOSS = 4, ROOM_SECRET = 5, ROOM_CURSE = 6, ROOM_CHALLENGE = 7,
    ROOM_DEVIL = 8, ROOM_ANGEL = 9
};
enum ObsKind { OBS_ROCK = 0, OBS_POT = 1 };
enum PickKind { PK_COIN = 0, PK_HEART = 1, PK_SOUL = 2, PK_BOMB = 3, PK_KEY = 4, PK_CARD = 5, PK_PILL = 6 };
enum CardId { CARD_NONE = 0, CARD_SOL = 1, CARD_VIDA = 2, CARD_TESORO = 3, PILL_VELOZ = 4, PILL_PODER = 5 };
enum ActiveId { ACT_DICE = 0, ACT_SHIELD = 1, ACT_BOOK = 2 };
enum EnemyKind {
    E_FLY = 0, E_HOPPER = 1, E_SPITTER = 2, E_CHARGER = 3, E_ORBITER = 4,
    E_BOSS_GORGOROTH = 5, E_BOSS_OSARIO = 6, E_BOSS_ESPECTRO = 7
};
enum RelicId {
    REL_TRIPLE = 0, REL_AMBER = 1, REL_BOOTS = 2, REL_BOUNCE = 3,
    REL_SPLIT = 4, REL_LASER = 5, REL_ORBITAL = 6, REL_IRON = 7, REL_COUNT = 8
};
enum AchId {
    ACH_FIRST_KILL = 0, ACH_FIRST_RELIC = 1, ACH_SECRET = 2, ACH_SHOPPER = 3,
    ACH_BOSS_KILL = 4, ACH_FLOOR3 = 5, ACH_PACT = 6, ACH_GAMBLER = 7, ACH_COUNT = 8
};

typedef struct {
    const char *name;
    const char *tag;
    const char *activeName;
    int activeId, activeMax;
    int maxHp, soulHp, bombs, keys;
    float dmg, speed, fireCd;
    uint32_t bodyCol, eyeCol;
} CharDef;

static const CharDef CHARS[3] = {
    {"LAZARO",  "EQUILIBRADO", "DADO R6",     ACT_DICE,   3, 6, 0, 3, 1, 3.5f, 2.5f, 0.25f, COL(235, 222, 200), C_CYAN},
    {"VESPERA", "VELOZ+ALMA",  "ESCUDO AURA", ACT_SHIELD, 2, 4, 2, 2, 2, 3.0f, 3.2f, 0.19f, COL(196, 232, 240), C_SOUL},
    {"BRUTO",   "TANQUE+BOMB", "LIBRO FURIA", ACT_BOOK,   2, 8, 0, 6, 1, 5.0f, 2.1f, 0.31f, COL(230, 194, 180), C_GOLD},
};

static const char *RELIC_NAMES[REL_COUNT] = {
    "TRINIDAD", "OJO AMBAR", "BOTAS CENIZA", "REBOTADOR",
    "DIVISORA", "RAYO CARMESI", "ORBE ESCUDO", "CORAZON HIERRO"
};
static const char *RELIC_DESCS[REL_COUNT] = {
    "DISPARO X3", "+1.5 DANO", "+VEL / +CAD", "LAGRIMAS REBOTAN",
    "SE DIVIDEN AL DAR", "LASER CONTINUO", "ESCUDO ORBITAL", "+2 ALMA Y CURA"
};
static const uint32_t RELIC_COLS[REL_COUNT] = {
    C_CYAN, C_GOLD, C_ORANGE, C_GREEN,
    COL(255, 192, 92), C_RED, C_BONE, C_SOUL
};

static const char *CARD_NAMES[6] = { "", "SOL", "VIDA", "TESORO", "VELOZ", "PODER" };
static const char *ENEMY_NAMES[8] = {
    "MOSCA", "SALTADOR", "ESCUPIDOR", "EMBESTIDOR", "ORBITA",
    "GORGOROTH", "OSARIO", "ESPECTRO"
};
static const char *ACH_NAMES[ACH_COUNT] = {
    "PRIMERA SANGRE", "BUSCA TESOROS", "SALA SECRETA", "COMPRADOR",
    "MATA JEFES", "ABISMO PISO 3", "PACTO OSCURO", "APOSTADOR"
};
static const char *ACH_DESCS[ACH_COUNT] = {
    "1 ENEMIGO", "1 RELIQUIA", "ABRE MURO", "COMPRA EN TIENDA",
    "VENCE 1 JEFE", "LLEGA PISO 3", "DIABLO O ANGEL", "GANA EN MAQUINA"
};

typedef struct {
    uint32_t magic;
    int32_t bestFloor;
    int32_t bestScore;
    int32_t kills[8];
    uint32_t achMask;
} SaveData;

typedef struct { float x, y; int active, kind; } Obstacle;
typedef struct { float x, y; int active, kind, price, subId; float bob; } Pickup;
typedef struct { float x, y, vx, vy; int active, fromPlayer, r, bounces, split; float dmg, life; uint32_t col; } Tear;
typedef struct { float x, y, fuse; int active; } Bomb;
typedef struct { float x, y, r, timer, maxTimer; int active; uint32_t col; } Hazard;
typedef struct { float x, y, vx, vy, life, maxLife; uint32_t col; int active; } Particle;
typedef struct { int x, y, r; uint32_t col; int active; } Decal;
typedef struct { float x, y, life, maxLife; char text[16]; uint32_t col; int active; } FloatText;
typedef struct { int active, relic, price, costHeart; float x, y; } Pedestal;

typedef struct {
    float x, y, hp, maxHp, cooldown, flash;
    int active, kind, r, isBoss, phase2;
} Enemy;

typedef struct {
    int gx, gy, type, cleared, visited;
    int doors[4];
    int doorLocked[4];
    int secretCrack[4];
    int hasTrapdoor;
    int pactPortal;      /* 0:none, 1:DEVIL, 2:ANGEL */
    int hasSlotMachine;  /* Shop arcade slot machine */
    float slotCd;
    int challengeState;  /* 0:idle, 1:wave1, 2:wave2, 3:done */
    Pedestal peds[2];
    Obstacle obs[MAX_OBS]; int obsCount;
    Enemy enemies[MAX_ENEMIES]; int enemyCount;
    Pickup pickups[MAX_PICKUPS]; int pickupCount;
    Decal decals[MAX_DECALS]; int decalCount;
} Room;

static volatile int g_running = 1;
static uint32_t *g_fb0 = NULL, *g_fb1 = NULL;
static int g_curBuf = 0;

static const uint32_t SEED_PRESETS[6] = { 0u, 1337u, 2026u, 6660u, 7777u, 9001u };
static const char *CHAR_QUOTES[3] = {
    "\"SEGURO HAY SALIDA.\"",
    "\"EL FAROL NOS GUIA.\"",
    "\"ROMPAMOS TODO!\""
};

static SaveData g_save;
static int g_state = STATE_MENU;
static int g_menuCursor = 0;
static int g_settingsCursor = 0;
static int g_charIdx = 0;
static int g_difficulty = 0;   /* 0: Normal, 1: Dificil */
static int g_fps30 = 0;        /* 0: 60 FPS, 1: 30 FPS (ahorro PSP) */
static int g_seedPreset = 0;   /* 0: Aleatoria, 1..5: fija */
static uint32_t g_activeSeed = 0;
static int g_endless = 0;
static uint32_t g_frameCount = 1u;

static uint32_t g_dungPalCur[256];
static int g_cachedPalKey = -1;
static int g_floor = 1, g_score = 0, g_runKills = 0, g_newRecord = 0;
static int g_tookRedDmgOnFloor = 0;
static float g_time = 0.0f;
static float g_hitstop = 0.0f;

static Room g_rooms[MAX_ROOMS];
static int g_roomCount = 0, g_curRoom = 0, g_returnBossIdx = 0;
static int g_treasureIdx = -1;
static Tear g_tears[MAX_TEARS];
static Bomb g_bombsList[MAX_BOMBS];
static Hazard g_hazards[MAX_HAZARDS];
static Particle g_parts[MAX_PARTICLES];
static FloatText g_ftexts[MAX_FTEXTS];

/* Player state */
static float g_px = 240.0f, g_py = 148.0f, g_pvx = 0.0f, g_pvy = 0.0f;
static int g_hp = 6, g_maxHp = 6, g_soulHp = 0, g_coins = 0, g_bombs = 3, g_keys = 1;
static float g_dmg = 3.5f, g_speed = 2.5f, g_fireCdBase = 0.25f;
static float g_shootCd = 0.0f, g_invuln = 0.0f, g_swapCd = 0.0f, g_orbAngle = 0.0f;
static int g_lookX = 0, g_lookY = 1;
static int g_hasRelic[REL_COUNT];
static int g_laserActive = 0, g_laserDirX = 0, g_laserDirY = 1;
static float g_laserTick = 0.0f, g_laserSplitCd = 0.0f;
static int g_laserHasBounce = 0, g_laserBounceX = 0, g_laserBounceY = 0;
static int g_laserBounceDirX = 0, g_laserBounceDirY = 0;

/* Familiar companion (Farolito) */
static int g_hasFamiliar = 0;
static float g_famX = 240.0f, g_famY = 148.0f, g_famCd = 0.9f;

/* Active item, Card/Pill, temporary buffs */
static int g_activeCharge = 0, g_activeMax = 3;
static int g_bookActiveRoom = 0;
static float g_shieldTimer = 0.0f, g_pillSpeedTimer = 0.0f, g_pillPowerTimer = 0.0f;
static int g_heldCard = CARD_NONE;

/* Transitions, flashes, portrait dialogues & banners */
static float g_transTimer = 0.0f;
static int g_transDirX = 0, g_transDirY = 0;
static float g_flashAlpha = 0.0f;
static uint32_t g_flashCol = COL(255, 255, 255);
static float g_dropTimer = 0.0f;

static float g_dlgTimer = 0.0f;
static int g_dlgWho = 0; /* 0:player 1:boss 2:devil 3:angel */
static int g_dlgSub = 0;
static char g_dlgSpeaker[24], g_dlgLine[48];
static uint32_t g_dlgCol = C_CYAN;

static char g_bannerText[64], g_bannerSub[64];
static uint32_t g_bannerCol = C_CYAN;
static float g_bannerTimer = 0.0f, g_shake = 0.0f;
static uint32_t g_prevBtn = 0;
static uint32_t g_rng = 0x51A7C0DEu;

static float frand(void) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (float)(g_rng & 0xFFFFu) / 65535.0f;
}

static void show_banner(const char *t, const char *s, uint32_t col, float dur) {
    strncpy(g_bannerText, t, sizeof(g_bannerText) - 1); g_bannerText[sizeof(g_bannerText) - 1] = '\0';
    strncpy(g_bannerSub, s ? s : "", sizeof(g_bannerSub) - 1); g_bannerSub[sizeof(g_bannerSub) - 1] = '\0';
    g_bannerCol = col; g_bannerTimer = dur;
}

static void show_dialog(int who, int sub, const char *speaker, const char *line, uint32_t col, float dur) {
    g_dlgWho = who; g_dlgSub = sub; g_dlgCol = col; g_dlgTimer = dur;
    strncpy(g_dlgSpeaker, speaker, sizeof(g_dlgSpeaker) - 1); g_dlgSpeaker[sizeof(g_dlgSpeaker) - 1] = '\0';
    strncpy(g_dlgLine, line, sizeof(g_dlgLine) - 1); g_dlgLine[sizeof(g_dlgLine) - 1] = '\0';
}

static void add_ftext(float x, float y, const char *txt, uint32_t col) {
    for (int i = 0; i < MAX_FTEXTS; i++) {
        if (!g_ftexts[i].active) {
            g_ftexts[i].active = 1; g_ftexts[i].x = x; g_ftexts[i].y = y;
            g_ftexts[i].life = 0.72f; g_ftexts[i].maxLife = 0.72f; g_ftexts[i].col = col;
            strncpy(g_ftexts[i].text, txt, sizeof(g_ftexts[i].text) - 1);
            g_ftexts[i].text[sizeof(g_ftexts[i].text) - 1] = '\0';
            return;
        }
    }
}

static void add_decal(Room *rm, int x, int y, int r, uint32_t col) {
    int idx = (rm->decalCount < MAX_DECALS) ? rm->decalCount++ : (int)(frand() * MAX_DECALS);
    rm->decals[idx].active = 1; rm->decals[idx].x = x; rm->decals[idx].y = y;
    rm->decals[idx].r = r; rm->decals[idx].col = col;
}

static void save_data(void) {
    g_save.magic = 0x434C4732u;
    SceUID fd = sceIoOpen("ms0:/PSP/GAME/CriptaDeLagrimas/save.dat", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) fd = sceIoOpen("save.dat", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, &g_save, sizeof(g_save)); sceIoClose(fd); }
}

static void load_data(void) {
    memset(&g_save, 0, sizeof(g_save));
    g_save.bestFloor = 1;
    SceUID fd = sceIoOpen("ms0:/PSP/GAME/CriptaDeLagrimas/save.dat", PSP_O_RDONLY, 0777);
    if (fd < 0) fd = sceIoOpen("save.dat", PSP_O_RDONLY, 0777);
    if (fd >= 0) {
        SaveData tmp;
        int n = sceIoRead(fd, &tmp, sizeof(tmp));
        sceIoClose(fd);
        if (n == (int)sizeof(tmp) && (tmp.magic == 0x434C4732u || tmp.magic == 0x434C4731u)) g_save = tmp;
    }
}

static void unlock_ach(int id) {
    if (id < 0 || id >= ACH_COUNT || (g_save.achMask & (1u << id))) return;
    g_save.achMask |= (1u << id);
    save_data();
    show_banner("LOGRO!", ACH_NAMES[id], C_GOLD, 2.7f);
    sfx_trigger(SFX_RELIC);
}

static int exit_callback(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; g_running = 0; return 0; }
static int cb_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", cb_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

/* VRAM drawing helpers */
static inline uint32_t *back_buf(void) { return g_curBuf ? g_fb1 : g_fb0; }
static void present_frame(void) {
    sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf(back_buf(), BUF_STRIDE, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);
    g_curBuf ^= 1;
}
static void clear_screen(uint32_t color) {
    uint32_t *fb = back_buf();
    for (int y = 0; y < SCREEN_H; y++) {
        uint32_t *row = fb + y * BUF_STRIDE;
        for (int x = 0; x < SCREEN_W; x++) row[x] = color;
    }
}
static void fill_rect(int x, int y, int w, int h, uint32_t color) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    uint32_t *fb = back_buf();
    for (int j = y; j < y + h; j++) {
        uint32_t *row = fb + j * BUF_STRIDE;
        for (int i = x; i < x + w; i++) row[i] = color;
    }
}
static void stroke_rect(int x, int y, int w, int h, uint32_t col) {
    fill_rect(x, y, w, 1, col); fill_rect(x, y + h - 1, w, 1, col);
    fill_rect(x, y, 1, h, col); fill_rect(x + w - 1, y, 1, h, col);
}
static void fill_circle(int cx, int cy, int r, uint32_t color) {
    int r2 = r * r;
    int x0 = cx - r; if (x0 < 0) x0 = 0;
    int x1 = cx + r; if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    int y1 = cy + r; if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    uint32_t *fb = back_buf();
    for (int y = y0; y <= y1; y++) {
        int dy = y - cy; uint32_t *row = fb + y * BUF_STRIDE;
        for (int x = x0; x <= x1; x++) {
            int dx = x - cx;
            if (dx * dx + dy * dy <= r2) row[x] = color;
        }
    }
}
static void blend_circle(int cx, int cy, int r, int cr, int cg, int cb, int alpha256) {
    int r2 = r * r, inv = 256 - alpha256;
    int x0 = cx - r; if (x0 < 0) x0 = 0;
    int x1 = cx + r; if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    int y1 = cy + r; if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    uint32_t *fb = back_buf();
    for (int y = y0; y <= y1; y++) {
        int dy = y - cy; uint32_t *row = fb + y * BUF_STRIDE;
        for (int x = x0; x <= x1; x++) {
            int dx = x - cx;
            if (dx * dx + dy * dy <= r2) {
                uint32_t dst = row[x];
                int dr = (dst & 0xFF), dg = ((dst >> 8) & 0xFF), db = ((dst >> 16) & 0xFF);
                int nr = (dr * inv + cr * alpha256) >> 8;
                int ng = (dg * inv + cg * alpha256) >> 8;
                int nb = (db * inv + cb * alpha256) >> 8;
                row[x] = COL(nr, ng, nb);
            }
        }
    }
}
static void ring_circle(int cx, int cy, int r, uint32_t color) {
    int rOut2 = r * r, rIn2 = (r > 2) ? (r - 2) * (r - 2) : 0;
    int x0 = cx - r; if (x0 < 0) x0 = 0;
    int x1 = cx + r; if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    int y1 = cy + r; if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    uint32_t *fb = back_buf();
    for (int y = y0; y <= y1; y++) {
        int dy = y - cy; uint32_t *row = fb + y * BUF_STRIDE;
        for (int x = x0; x <= x1; x++) {
            int dx = x - cx, d2 = dx * dx + dy * dy;
            if (d2 <= rOut2 && d2 >= rIn2) row[x] = color;
        }
    }
}
static void draw_text_raw(int x, int y, const char *txt, int scale, uint32_t col) {
    int cx = x;
    while (*txt) {
        unsigned char c = (unsigned char)toupper((unsigned char)*txt++);
        if (c < 32 || c > 95) c = '?';
        const uint8_t *g = FONT5X7[c - 32];
        for (int row = 0; row < 7; row++) {
            uint8_t bits = g[row];
            for (int cb = 0; cb < 5; cb++) {
                if (bits & (0x10 >> cb)) fill_rect(cx + cb * scale, y + row * scale, scale, scale, col);
            }
        }
        cx += 6 * scale;
    }
}
static void draw_text(int x, int y, const char *txt, int scale, uint32_t col) {
    draw_text_raw(x + 1, y + 1, txt, scale, COL(8, 5, 4));
    draw_text_raw(x, y, txt, scale, col);
}
static void draw_text_center(int y, const char *txt, int scale, uint32_t col) {
    int w = (int)strlen(txt) * 6 * scale - scale;
    draw_text((SCREEN_W - w) / 2, y, txt, scale, col);
}

static void spawn_particles(float x, float y, uint32_t col, int count) {
    for (int i = 0; i < count; i++) {
        for (int s = 0; s < MAX_PARTICLES; s++) {
            if (!g_parts[s].active) {
                float a = frand() * PI_F * 2.0f, spd = 0.8f + frand() * 2.8f;
                g_parts[s].active = 1; g_parts[s].x = x; g_parts[s].y = y;
                g_parts[s].vx = cosf(a) * spd; g_parts[s].vy = sinf(a) * spd;
                g_parts[s].life = 0.25f + frand() * 0.3f; g_parts[s].maxLife = g_parts[s].life;
                g_parts[s].col = col;
                break;
            }
        }
    }
}

static int find_room(int gx, int gy) {
    for (int i = 0; i < g_roomCount; i++) if (g_rooms[i].gx == gx && g_rooms[i].gy == gy) return i;
    return -1;
}
static void add_obs(Room *rm, float x, float y, int kind) {
    if (rm->obsCount >= MAX_OBS) return;
    rm->obs[rm->obsCount].active = 1; rm->obs[rm->obsCount].x = x; rm->obs[rm->obsCount].y = y; rm->obs[rm->obsCount].kind = kind;
    rm->obsCount++;
}
static void add_pickup(Room *rm, float x, float y, int kind, int price, int subId) {
    if (rm->pickupCount >= MAX_PICKUPS) return;
    Pickup *p = &rm->pickups[rm->pickupCount++];
    p->active = 1; p->x = x; p->y = y; p->kind = kind; p->price = price; p->subId = subId; p->bob = frand() * 6.0f;
}
static void spawn_random_loot(Room *rm, float x, float y) {
    float r = frand();
    if (r < 0.30f) add_pickup(rm, x, y, PK_COIN, 0, 0);
    else if (r < 0.50f) add_pickup(rm, x, y, PK_HEART, 0, 0);
    else if (r < 0.65f) add_pickup(rm, x, y, PK_BOMB, 0, 0);
    else if (r < 0.78f) add_pickup(rm, x, y, PK_KEY, 0, 0);
    else if (r < 0.88f) add_pickup(rm, x, y, PK_SOUL, 0, 0);
    else if (r < 0.94f) add_pickup(rm, x, y, PK_CARD, 0, 1 + (int)(frand() * 3.0f));
    else add_pickup(rm, x, y, PK_PILL, 0, 4 + (int)(frand() * 2.0f));
}
static int pick_unowned_relic(void) {
    int pool[REL_COUNT], pc = 0;
    for (int i = 0; i < REL_COUNT; i++) if (!g_hasRelic[i]) pool[pc++] = i;
    return (pc == 0) ? REL_AMBER : pool[(int)(frand() * pc)];
}

static void spawn_wave(Room *rm, int count) {
    for (int i = 0; i < count && rm->enemyCount < MAX_ENEMIES; i++) {
        Enemy *e = &rm->enemies[rm->enemyCount++];
        memset(e, 0, sizeof(*e));
        e->active = 1;
        e->kind = (int)(frand() * ((g_floor >= 2) ? 5.0f : 4.0f));
        e->x = ROOM_X + WALL_T + 50 + frand() * (ROOM_W - WALL_T * 2 - 100);
        e->y = ROOM_Y + WALL_T + 38 + frand() * (ROOM_H - WALL_T * 2 - 76);
        float hpMult = g_difficulty ? 1.35f : 1.0f;
        e->hp = ((e->kind == E_FLY ? 8.0f : 13.0f) + g_floor * 2.5f) * hpMult;
        e->maxHp = e->hp;
        e->r = (e->kind == E_FLY) ? 8 : (e->kind == E_CHARGER ? 12 : 10);
        e->cooldown = (0.8f + frand() * 1.1f) * (g_difficulty ? 0.80f : 1.0f);
    }
    rm->cleared = 0;
}

static void populate_room(Room *rm) {
    rm->obsCount = 0; rm->enemyCount = 0; rm->pickupCount = 0; rm->decalCount = 0;
    rm->hasTrapdoor = 0; rm->pactPortal = 0; rm->hasSlotMachine = 0; rm->challengeState = 0;
    rm->peds[0].active = 0; rm->peds[1].active = 0;
    float cx = ROOM_X + ROOM_W / 2.0f, cy = ROOM_Y + ROOM_H / 2.0f;

    switch (rm->type) {
        case ROOM_START:
            add_obs(rm, ROOM_X + 46, ROOM_Y + 42, OBS_POT);
            add_obs(rm, ROOM_X + ROOM_W - 46, ROOM_Y + 42, OBS_POT);
            add_obs(rm, ROOM_X + 46, ROOM_Y + ROOM_H - 42, OBS_POT);
            add_obs(rm, ROOM_X + ROOM_W - 46, ROOM_Y + ROOM_H - 42, OBS_POT);
            break;
        case ROOM_TREASURE:
            rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 0, 0, cx, cy};
            break;
        case ROOM_SHOP:
            rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 10, 0, cx - 96, cy};
            add_pickup(rm, cx - 22, cy, PK_HEART, 3, 0);
            add_pickup(rm, cx + 36, cy, (frand() < 0.5f) ? PK_BOMB : PK_KEY, 5, 0);
            rm->hasSlotMachine = 1;
            break;
        case ROOM_SECRET:
            rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 0, 0, cx, cy - 8};
            add_pickup(rm, cx - 76, cy - 20, PK_COIN, 0, 0);
            add_pickup(rm, cx + 76, cy - 20, PK_SOUL, 0, 0);
            add_pickup(rm, cx - 44, cy + 36, PK_KEY, 0, 0);
            add_pickup(rm, cx + 44, cy + 36, PK_CARD, 0, CARD_SOL);
            break;
        case ROOM_CURSE:
            rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 0, 0, cx, cy - 10};
            add_pickup(rm, cx - 64, cy + 28, PK_SOUL, 0, 0);
            add_pickup(rm, cx + 64, cy + 28, PK_PILL, 0, PILL_PODER);
            break;
        case ROOM_CHALLENGE:
            rm->challengeState = 0; /* Starts 2-wave ambush when player touches center! */
            break;
        case ROOM_DEVIL:
            rm->peds[0] = (Pedestal){1, REL_LASER, 0, 1, cx - 68, cy};
            rm->peds[1] = (Pedestal){1, (frand() < 0.5f) ? REL_TRIPLE : REL_AMBER, 0, 1, cx + 68, cy};
            break;
        case ROOM_ANGEL:
            rm->peds[0] = (Pedestal){1, (frand() < 0.5f) ? REL_ORBITAL : REL_BOUNCE, 0, 0, cx, cy - 10};
            add_pickup(rm, cx - 54, cy + 24, PK_SOUL, 0, 0);
            add_pickup(rm, cx + 54, cy + 24, PK_HEART, 0, 0);
            break;
        case ROOM_BOSS: {
            Enemy *b = &rm->enemies[rm->enemyCount++];
            memset(b, 0, sizeof(*b));
            b->active = 1; b->isBoss = 1;
            int bi = (g_floor - 1) % 3;
            b->kind = (bi == 0) ? E_BOSS_GORGOROTH : (bi == 1) ? E_BOSS_OSARIO : E_BOSS_ESPECTRO;
            b->x = cx; b->y = cy - 10;
            b->hp = (78.0f + g_floor * 34.0f) * (g_difficulty ? 1.35f : 1.0f);
            b->maxHp = b->hp; b->r = 21; b->cooldown = g_difficulty ? 1.05f : 1.3f;
            break;
        }
        default: {
            int pat = (int)(frand() * 4.0f);
            if (pat == 0) {
                add_obs(rm, cx - 90, cy - 42, OBS_ROCK); add_obs(rm, cx + 90, cy - 42, OBS_ROCK);
                add_obs(rm, cx - 90, cy + 42, OBS_ROCK); add_obs(rm, cx + 90, cy + 42, OBS_ROCK);
            } else if (pat == 1) {
                add_obs(rm, cx - 52, cy, OBS_ROCK); add_obs(rm, cx + 52, cy, OBS_ROCK);
                add_obs(rm, cx, cy - 36, OBS_POT); add_obs(rm, cx, cy + 36, OBS_POT);
            } else if (pat == 2) {
                add_obs(rm, ROOM_X + 54, ROOM_Y + 46, OBS_ROCK); add_obs(rm, ROOM_X + ROOM_W - 54, ROOM_Y + 46, OBS_POT);
                add_obs(rm, ROOM_X + 54, ROOM_Y + ROOM_H - 46, OBS_POT); add_obs(rm, ROOM_X + ROOM_W - 54, ROOM_Y + ROOM_H - 46, OBS_ROCK);
            }
            int n = 2 + (int)(frand() * 3.0f);
            if (g_floor >= 2 && n < 5) n++;
            spawn_wave(rm, n);
            break;
        }
    }
    rm->cleared = (rm->enemyCount == 0);
}

static void generate_floor(int floorNum) {
    memset(g_rooms, 0, sizeof(g_rooms));
    memset(g_tears, 0, sizeof(g_tears));
    memset(g_bombsList, 0, sizeof(g_bombsList));
    memset(g_hazards, 0, sizeof(g_hazards));
    memset(g_parts, 0, sizeof(g_parts));
    memset(g_ftexts, 0, sizeof(g_ftexts));

    g_floor = floorNum;
    g_tookRedDmgOnFloor = 0;
    if (g_floor > g_save.bestFloor) { g_save.bestFloor = g_floor; save_data(); }
    if (g_floor >= 3) unlock_ach(ACH_FLOOR3);

    g_roomCount = 1;
    g_rooms[0].gx = 0; g_rooms[0].gy = 0; g_rooms[0].type = ROOM_START; g_rooms[0].visited = 1;

    int dx[4] = {0, 0, -1, 1}, dy[4] = {-1, 1, 0, 0}, opp[4] = {1, 0, 3, 2};
    int target = 8 + (floorNum > 3 ? 3 : floorNum);
    int tries = 0;
    while (g_roomCount < target && tries < 260) {
        tries++;
        int base = (int)(frand() * g_roomCount);
        int d = (int)(frand() * 4.0f);
        int nx = g_rooms[base].gx + dx[d], ny = g_rooms[base].gy + dy[d];
        if (abs(nx) > 3 || abs(ny) > 3 || find_room(nx, ny) >= 0) continue;
        Room *nr = &g_rooms[g_roomCount++];
        nr->gx = nx; nr->gy = ny; nr->type = ROOM_NORMAL;
    }

    int bossIdx = 1, maxD = -1;
    for (int i = 1; i < g_roomCount; i++) {
        int d = abs(g_rooms[i].gx) + abs(g_rooms[i].gy);
        if (d > maxD) { maxD = d; bossIdx = i; }
    }
    g_rooms[bossIdx].type = ROOM_BOSS;
    g_returnBossIdx = bossIdx;

    g_treasureIdx = -1;
    int shopIdx = -1, curseIdx = -1, chalIdx = -1;
    for (int i = 1; i < g_roomCount; i++) {
        if (i == bossIdx) continue;
        if (g_treasureIdx < 0) g_treasureIdx = i;
        else if (shopIdx < 0) shopIdx = i;
        else if (curseIdx < 0) curseIdx = i;
        else if (chalIdx < 0) chalIdx = i;
    }
    if (g_treasureIdx >= 0) g_rooms[g_treasureIdx].type = ROOM_TREASURE;
    if (shopIdx >= 0) g_rooms[shopIdx].type = ROOM_SHOP;
    if (curseIdx >= 0) g_rooms[curseIdx].type = ROOM_CURSE;
    if (chalIdx >= 0) g_rooms[chalIdx].type = ROOM_CHALLENGE;

    for (int i = 0; i < g_roomCount; i++) {
        for (int d = 0; d < 4; d++) {
            int nb = find_room(g_rooms[i].gx + dx[d], g_rooms[i].gy + dy[d]);
            if (nb >= 0) {
                g_rooms[i].doors[d] = 1;
                if (g_floor >= 2 && (g_rooms[i].type == ROOM_TREASURE || g_rooms[nb].type == ROOM_TREASURE)) {
                    g_rooms[i].doorLocked[d] = 1;
                }
            }
        }
    }

    /* Hidden Secret room behind cracked wall */
    if (g_roomCount < MAX_ROOMS - 2) {
        int placed = 0;
        for (int i = 0; i < g_roomCount && !placed; i++) {
            if (g_rooms[i].type == ROOM_BOSS) continue;
            for (int d = 0; d < 4 && !placed; d++) {
                int sx = g_rooms[i].gx + dx[d], sy = g_rooms[i].gy + dy[d];
                if (abs(sx) > 3 || abs(sy) > 3 || find_room(sx, sy) >= 0) continue;
                Room *sr = &g_rooms[g_roomCount++];
                sr->gx = sx; sr->gy = sy; sr->type = ROOM_SECRET;
                sr->doors[opp[d]] = 1; g_rooms[i].secretCrack[d] = 1;
                placed = 1;
            }
        }
    }

    for (int i = 0; i < g_roomCount; i++) populate_room(&g_rooms[i]);

    /* Reserve off-grid Devil/Angel Pact room slot */
    if (g_roomCount < MAX_ROOMS) {
        Room *pr = &g_rooms[g_roomCount++];
        pr->gx = 99; pr->gy = 99; pr->type = ROOM_DEVIL; pr->doors[1] = 1;
        populate_room(pr);
    }

    g_curRoom = 0;
    g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + ROOM_H / 2.0f;
    g_bgmMode = BGM_DUNGEON;
    const char *bn = ((floorNum - 1) % 3 == 0) ? "EL SOTANO" : ((floorNum - 1) % 3 == 1) ? "LAS CATACUMBAS" : "PROFUNDIDADES";
    char ttl[32]; snprintf(ttl, sizeof(ttl), "PISO %d", floorNum);
    show_banner(ttl, bn, C_GOLD, 2.2f);
}

static void start_game(void) {
    const CharDef *cd = &CHARS[g_charIdx];
    g_activeSeed = (g_seedPreset > 0) ? SEED_PRESETS[g_seedPreset] : (0x51A7C0DEu ^ (g_frameCount * 2654435761u));
    g_rng = g_activeSeed ? g_activeSeed : 1337u;
    g_maxHp = cd->maxHp; g_hp = cd->maxHp; g_soulHp = cd->soulHp;
    g_dmg = cd->dmg; g_speed = cd->speed; g_fireCdBase = cd->fireCd;
    g_activeMax = cd->activeMax; g_activeCharge = cd->activeMax;
    g_bombs = cd->bombs; g_keys = cd->keys; g_coins = 6;
    g_heldCard = CARD_NONE; g_bookActiveRoom = 0; g_shieldTimer = 0; g_pillSpeedTimer = 0; g_pillPowerTimer = 0;
    g_hasFamiliar = 0; g_famX = ROOM_X + ROOM_W / 2.0f - 22.0f; g_famY = ROOM_Y + ROOM_H / 2.0f - 10.0f; g_famCd = 0.8f;
    g_transTimer = 0.0f; g_flashAlpha = 0.0f; g_dropTimer = 0.0f; g_dlgTimer = 0.0f; g_endless = 0;
    g_score = 0; g_runKills = 0; g_newRecord = 0; g_invuln = 0.5f; g_shootCd = 0.0f;
    memset(g_hasRelic, 0, sizeof(g_hasRelic));
    g_state = STATE_PLAY;
    sfx_trigger(SFX_UI);
    generate_floor(1);
    show_dialog(0, g_charIdx, CHARS[g_charIdx].name, CHAR_QUOTES[g_charIdx], C_CYAN, 2.6f);
}

static void update_bgm_for_room(void) {
    if (g_state == STATE_MENU || g_state == STATE_BESTIARY || g_state == STATE_SETTINGS || g_state == STATE_VICTORY) { g_bgmMode = BGM_MENU; return; }
    Room *rm = &g_rooms[g_curRoom];
    if (rm->type == ROOM_BOSS && !rm->cleared) g_bgmMode = BGM_BOSS;
    else if (rm->type == ROOM_SECRET || rm->type == ROOM_DEVIL || rm->type == ROOM_ANGEL || rm->type == ROOM_CURSE) g_bgmMode = BGM_SECRET;
    else g_bgmMode = BGM_DUNGEON;
}

static void spawn_tear(float x, float y, float vx, float vy, int fromP, float dmg, uint32_t col, int r, int bounces, int canSplit) {
    for (int i = 0; i < MAX_TEARS; i++) {
        if (!g_tears[i].active) {
            Tear *t = &g_tears[i];
            t->active = 1; t->x = x; t->y = y; t->vx = vx; t->vy = vy;
            t->fromPlayer = fromP; t->dmg = dmg; t->col = col; t->r = r;
            t->bounces = bounces; t->split = canSplit;
            t->life = fromP ? (bounces > 0 ? 1.5f : 0.95f) : 2.6f;
            return;
        }
    }
}

static void spawn_hazard(float x, float y, float r, float delay, uint32_t col) {
    for (int i = 0; i < MAX_HAZARDS; i++) {
        if (!g_hazards[i].active) {
            g_hazards[i].active = 1; g_hazards[i].x = x; g_hazards[i].y = y;
            g_hazards[i].r = r; g_hazards[i].timer = delay; g_hazards[i].maxTimer = delay; g_hazards[i].col = col;
            return;
        }
    }
}

static float effective_dmg(void) {
    float d = g_dmg;
    if (g_bookActiveRoom) d *= 2.0f;
    if (g_pillPowerTimer > 0.0f) d *= 1.6f;
    return d;
}

static void grant_relic(int id) {
    g_hasRelic[id] = 1;
    if (id == REL_AMBER) g_dmg += 1.5f;
    else if (id == REL_BOOTS) { g_speed += 0.65f; g_fireCdBase = (g_fireCdBase > 0.14f) ? g_fireCdBase - 0.05f : 0.12f; }
    else if (id == REL_IRON) { g_soulHp += 4; if (g_soulHp > 8) g_soulHp = 8; g_hp = g_maxHp; }
    else if (id == REL_ORBITAL && !g_hasFamiliar) {
        g_hasFamiliar = 1; g_famX = g_px - 18.0f; g_famY = g_py - 12.0f;
        show_dialog(0, g_charIdx, "FAROLITO", "ME UNO A TI!", C_CYAN, 2.5f);
    }
    g_score += g_difficulty ? 300 : 150;
    if (g_score > g_save.bestScore) { g_save.bestScore = g_score; g_newRecord = 1; save_data(); }
    spawn_particles(g_px, g_py, RELIC_COLS[id], 18);
    show_banner(RELIC_NAMES[id], RELIC_DESCS[id], RELIC_COLS[id], 2.7f);
    sfx_trigger(SFX_RELIC);
    unlock_ach(ACH_FIRST_RELIC);
}

static void hurt_player(int dmg, int isCurseDoor) {
    if ((g_invuln > 0.0f || g_shieldTimer > 0.0f) && !isCurseDoor) return;
    if (g_shieldTimer > 0.0f && isCurseDoor) return;
    if (g_state != STATE_PLAY) return;
    g_invuln = 1.0f; g_shake = 6.0f;
    sfx_trigger(SFX_HURT);
    spawn_particles(g_px, g_py, C_RED, 10);
    if (g_soulHp > 0) {
        int a = (dmg < g_soulHp) ? dmg : g_soulHp;
        g_soulHp -= a; dmg -= a;
    }
    if (dmg > 0) { g_hp -= dmg; g_tookRedDmgOnFloor = 1; }
    if (g_hp <= 0) {
        g_hp = 0; g_state = STATE_GAMEOVER;
        if (g_score > g_save.bestScore) { g_save.bestScore = g_score; g_newRecord = 1; }
        save_data();
    }
}

static void use_active_item(void) {
    if (g_activeCharge < g_activeMax) { show_banner("SIN CARGA", "LIMPIA SALAS PARA RECARGAR", C_MUTED, 1.1f); return; }
    Room *rm = &g_rooms[g_curRoom];
    int act = CHARS[g_charIdx].activeId;
    if (act == ACT_DICE) {
        int changed = 0;
        for (int i = 0; i < 2; i++) {
            if (rm->peds[i].active) { rm->peds[i].relic = pick_unowned_relic(); changed = 1; }
        }
        if (!changed) { show_banner("DADO R6", "NO HAY RELIQUIA EN LA SALA", C_MUTED, 1.2f); return; }
        show_banner("DADO R6!", "RELIQUIA CAMBIADA", C_CYAN, 2.0f);
    } else if (act == ACT_SHIELD) {
        g_shieldTimer = 3.5f;
        show_banner("ESCUDO AURA!", "INVULNERABLE 3.5S", C_SOUL, 2.0f);
    } else {
        g_bookActiveRoom = 1;
        show_banner("LIBRO FURIA!", "DANO X2 ESTA SALA", C_RED, 2.0f);
    }
    g_activeCharge = 0;
    spawn_particles(g_px, g_py, C_GOLD, 16);
    sfx_trigger(SFX_ACTIVE);
}

static void use_card_or_pill(void) {
    if (g_heldCard == CARD_NONE) return;
    int c = g_heldCard; g_heldCard = CARD_NONE;
    sfx_trigger(SFX_RELIC);
    if (c == CARD_SOL) {
        for (int i = 0; i < g_roomCount; i++) if (g_rooms[i].type != ROOM_DEVIL && g_rooms[i].type != ROOM_ANGEL) g_rooms[i].visited = 1;
        show_banner("CARTA: SOL", "TODO EL MAPA REVELADO", C_GOLD, 2.2f);
    } else if (c == CARD_VIDA) {
        g_hp = g_maxHp; g_soulHp += 2; if (g_soulHp > 8) g_soulHp = 8;
        show_banner("CARTA: VIDA", "SALUD RESTAURADA", C_RED, 2.0f);
    } else if (c == CARD_TESORO && g_treasureIdx >= 0) {
        g_curRoom = g_treasureIdx; g_rooms[g_curRoom].visited = 1;
        g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + ROOM_H - WALL_T - 26;
        memset(g_tears, 0, sizeof(g_tears)); memset(g_hazards, 0, sizeof(g_hazards));
        show_banner("CARTA: TESORO", "TELETRANSPORTE!", C_GOLD, 2.0f);
        update_bgm_for_room();
    } else if (c == PILL_VELOZ) {
        g_pillSpeedTimer = 10.0f;
        show_banner("PILDORA: VELOZ", "+VELOCIDAD Y CADENCIA", C_CYAN, 2.0f);
    } else if (c == PILL_PODER) {
        g_pillPowerTimer = 10.0f;
        show_banner("PILDORA: PODER", "DANO X1.6 POR 10S", C_ORANGE, 2.0f);
    }
}

static void kill_enemy(Room *rm, Enemy *en) {
    en->active = 0; g_runKills++;
    if (en->kind >= 0 && en->kind < 8) g_save.kills[en->kind]++;
    int pts = (en->isBoss ? 600 * g_floor : 50 * g_floor) * (g_difficulty ? 2 : 1);
    g_score += pts;
    if (g_score > g_save.bestScore) { g_save.bestScore = g_score; g_newRecord = 1; }
    save_data();
    add_decal(rm, (int)en->x, (int)en->y, en->isBoss ? 22 : 9, COL(78, 18, 26));
    spawn_particles(en->x, en->y, en->isBoss ? C_GOLD : C_RED, en->isBoss ? 28 : 10);
    g_hitstop = en->isBoss ? 0.14f : 0.025f;
    g_shake = en->isBoss ? 10.0f : 2.2f;
    if (en->isBoss) { g_flashAlpha = 0.72f; g_flashCol = COL(255, 246, 214); }
    sfx_trigger(en->isBoss ? SFX_BOMB : SFX_DIE);
    unlock_ach(ACH_FIRST_KILL);
    if (en->isBoss) {
        unlock_ach(ACH_BOSS_KILL);
        rm->hasTrapdoor = 1;
        rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 0, 0, ROOM_X + ROOM_W / 2.0f, ROOM_Y + ROOM_H / 2.0f + 36};
        if (!g_hasFamiliar) {
            g_hasFamiliar = 1; g_famX = g_px - 20.0f; g_famY = g_py - 12.0f;
            show_dialog(0, g_charIdx, "FAROLITO", "VOY CONTIGO!", C_CYAN, 2.8f);
        }
        if (!g_tookRedDmgOnFloor) {
            rm->pactPortal = (frand() < 0.5f && g_floor >= 2) ? 2 : 1; /* 1:DEVIL 2:ANGEL */
            show_banner(rm->pactPortal == 1 ? "PACTO DEL DIABLO!" : "SALA DEL ANGEL!", "ENTRA AL PORTAL SUPERIOR", rm->pactPortal == 1 ? C_RED : C_SOUL, 3.2f);
        } else {
            show_banner("JEFE DERROTADO!", (g_floor == 3 && !g_endless) ? "TRAMPILLA -> FINAL!" : "ENTRA EN LA TRAMPILLA", C_GOLD, 3.0f);
        }
        update_bgm_for_room();
    }
}

static void explode_bomb(Room *rm, float bx, float by) {
    sfx_trigger(SFX_BOMB); g_shake = 8.5f; g_hitstop = 0.05f;
    g_flashAlpha = 0.42f; g_flashCol = COL(255, 224, 178);
    add_decal(rm, (int)bx, (int)by, 20, COL(20, 15, 13));
    spawn_particles(bx, by, C_ORANGE, 22);
    float br = 68.0f;
    for (int i = 0; i < rm->obsCount; i++) {
        Obstacle *o = &rm->obs[i];
        if (!o->active) continue;
        float dx = o->x - bx, dy = o->y - by;
        if (dx * dx + dy * dy < br * br) {
            o->active = 0;
            spawn_particles(o->x, o->y, o->kind == OBS_POT ? COL(180, 120, 80) : COL(130, 118, 108), 8);
            if (o->kind == OBS_POT || frand() < 0.30f) spawn_random_loot(rm, o->x, o->y);
        }
    }
    float cx = ROOM_X + ROOM_W / 2.0f, cy = ROOM_Y + ROOM_H / 2.0f;
    float wx[4] = {cx, cx, ROOM_X + WALL_T, ROOM_X + ROOM_W - WALL_T};
    float wy[4] = {ROOM_Y + WALL_T, ROOM_Y + ROOM_H - WALL_T, cy, cy};
    for (int d = 0; d < 4; d++) {
        if (rm->secretCrack[d]) {
            float dx = bx - wx[d], dy = by - wy[d];
            if (dx * dx + dy * dy < 68 * 68) {
                rm->secretCrack[d] = 0; rm->doors[d] = 1;
                sfx_trigger(SFX_SECRET); spawn_particles(wx[d], wy[d], C_CYAN, 20);
                show_banner("SALA SECRETA!", "MURO ABIERTO CON BOMBA", C_CYAN, 3.0f);
                unlock_ach(ACH_SECRET);
            }
        }
    }
    for (int e = 0; e < rm->enemyCount; e++) {
        Enemy *en = &rm->enemies[e];
        if (!en->active) continue;
        float dx = en->x - bx, dy = en->y - by;
        if (dx * dx + dy * dy < (br + en->r) * (br + en->r)) {
            en->hp -= 28.0f; en->flash = 0.16f;
            add_ftext(en->x, en->y - 12, "-28 CRIT!", C_GOLD);
            if (en->hp <= 0.0f) kill_enemy(rm, en);
        }
    }
    float pdx = g_px - bx, pdy = g_py - by;
    if (pdx * pdx + pdy * pdy < 40 * 40) hurt_player(2, 0);
}

static void enter_room_dir(int dir) {
    int dx[4] = {0, 0, -1, 1}, dy[4] = {-1, 1, 0, 0}, opp[4] = {1, 0, 3, 2};
    Room *cur = &g_rooms[g_curRoom];

    /* Returning from Devil/Angel Pact room back to Boss arena */
    if ((cur->type == ROOM_DEVIL || cur->type == ROOM_ANGEL) && dir == 1) {
        g_curRoom = g_returnBossIdx;
        g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + WALL_T + 26;
        g_swapCd = 0.35f; g_bookActiveRoom = 0;
        update_bgm_for_room();
        return;
    }

    if (cur->doorLocked[dir]) {
        if (g_keys <= 0) { show_banner("CERRADO", "NECESITAS 1 LLAVE", C_GOLD, 1.2f); g_swapCd = 0.6f; return; }
        g_keys--; cur->doorLocked[dir] = 0; sfx_trigger(SFX_UNLOCK);
    }
    int nb = find_room(cur->gx + dx[dir], cur->gy + dy[dir]);
    if (nb < 0) return;
    if (g_rooms[nb].type == ROOM_CURSE || cur->type == ROOM_CURSE) hurt_player(1, 1);
    g_rooms[nb].doorLocked[opp[dir]] = 0;
    g_curRoom = nb; g_rooms[nb].visited = 1; g_bookActiveRoom = 0;
    memset(g_tears, 0, sizeof(g_tears)); memset(g_bombsList, 0, sizeof(g_bombsList)); memset(g_hazards, 0, sizeof(g_hazards));
    g_swapCd = 0.35f;
    g_transTimer = 0.22f; g_transDirX = dx[dir]; g_transDirY = dy[dir];
    if (dir == 0) { g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + ROOM_H - WALL_T - 20; }
    if (dir == 1) { g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + WALL_T + 20; }
    if (dir == 2) { g_px = ROOM_X + ROOM_W - WALL_T - 20; g_py = ROOM_Y + ROOM_H / 2.0f; }
    if (dir == 3) { g_px = ROOM_X + WALL_T + 20; g_py = ROOM_Y + ROOM_H / 2.0f; }
    g_famX = g_px - dx[dir] * 12.0f; g_famY = g_py - dy[dir] * 12.0f;
    if (g_rooms[nb].type == ROOM_BOSS && !g_rooms[nb].cleared) {
        sfx_trigger(SFX_BOSS_ROAR); g_shake = 6.0f;
        int bk = (g_floor - 1) % 3;
        const char *bl = (bk == 0) ? "TU FIN ESTA AQUI!" : (bk == 1) ? "HUESOS Y CENIZAS!" : "NO ESCAPARAS...";
        show_dialog(1, bk, ENEMY_NAMES[E_BOSS_GORGOROTH + bk], bl, C_RED, 2.8f);
    } else if (g_rooms[nb].type == ROOM_SECRET) {
        show_dialog(0, g_charIdx, CHARS[g_charIdx].name, "UN TESORO OCULTO!", C_CYAN, 2.3f);
        sfx_trigger(SFX_SECRET);
    } else sfx_trigger(SFX_UI);
    update_bgm_for_room();
}

static void update_play(const SceCtrlData *pad, uint32_t pressed) {
    float dt = 1.0f / 60.0f;
    g_time += dt;
    if (g_hitstop > 0.0f) { g_hitstop -= dt; return; }
    if (g_transTimer > 0.0f) { g_transTimer -= dt; if (g_transTimer < 0.0f) g_transTimer = 0.0f; }
    if (g_flashAlpha > 0.0f) { g_flashAlpha -= dt * 2.4f; if (g_flashAlpha < 0.0f) g_flashAlpha = 0.0f; }
    if (g_dlgTimer > 0.0f) { g_dlgTimer -= dt; if (g_dlgTimer < 0.0f) g_dlgTimer = 0.0f; }
    if (g_laserSplitCd > 0.0f) g_laserSplitCd -= dt;
    if (g_shootCd > 0) g_shootCd -= dt;
    if (g_invuln > 0) g_invuln -= dt;
    if (g_shieldTimer > 0) g_shieldTimer -= dt;
    if (g_pillSpeedTimer > 0) g_pillSpeedTimer -= dt;
    if (g_pillPowerTimer > 0) g_pillPowerTimer -= dt;
    if (g_swapCd > 0) g_swapCd -= dt;
    if (g_bannerTimer > 0) g_bannerTimer -= dt;
    if (g_shake > 0) g_shake -= dt * 20.0f;
    if (g_shake < 0) g_shake = 0;

    /* Trapdoor animated drop before next floor or Victory */
    if (g_dropTimer > 0.0f) {
        g_dropTimer -= dt;
        if (g_dropTimer <= 0.0f) {
            g_dropTimer = 0.0f;
            if (g_floor == 3 && !g_endless) {
                g_state = STATE_VICTORY;
                g_score += g_difficulty ? 1500 : 1000;
                if (g_score > g_save.bestScore) { g_save.bestScore = g_score; g_newRecord = 1; }
                save_data();
                sfx_trigger(SFX_RELIC);
                update_bgm_for_room();
            } else {
                generate_floor(g_floor + 1);
            }
        }
        return;
    }

    if (pressed & PSP_CTRL_START) { g_state = STATE_PAUSE; sfx_trigger(SFX_UI); return; }
    if (pressed & PSP_CTRL_LTRIGGER) use_active_item();
    if (pressed & PSP_CTRL_SELECT) use_card_or_pill();

    Room *rm = &g_rooms[g_curRoom];
    if (rm->slotCd > 0) rm->slotCd -= dt;

    float mx = (pad->Lx - 128) / 128.0f, my = (pad->Ly - 128) / 128.0f;
    if (fabsf(mx) < 0.22f) mx = 0.0f;
    if (fabsf(my) < 0.22f) my = 0.0f;
    if (pad->Buttons & PSP_CTRL_LEFT)  mx -= 1.0f;
    if (pad->Buttons & PSP_CTRL_RIGHT) mx += 1.0f;
    if (pad->Buttons & PSP_CTRL_UP)    my -= 1.0f;
    if (pad->Buttons & PSP_CTRL_DOWN)  my += 1.0f;
    float mmag = sqrtf(mx * mx + my * my);
    if (mmag > 1.0f) { mx /= mmag; my /= mmag; }
    float spd = g_speed * (g_pillSpeedTimer > 0.0f ? 1.35f : 1.0f);
    g_pvx = mx * spd; g_pvy = my * spd;
    g_px += g_pvx; g_py += g_pvy;

    float cx = ROOM_X + ROOM_W / 2.0f, cy = ROOM_Y + ROOM_H / 2.0f;

    /* Devil/Angel portal entry from cleared boss arena */
    if (rm->pactPortal > 0 && g_swapCd <= 0.0f && fabsf(g_px - cx) < 22 && g_py < ROOM_Y + WALL_T + 14) {
        int pactType = (rm->pactPortal == 1) ? ROOM_DEVIL : ROOM_ANGEL;
        rm->pactPortal = 0;
        Room *pr = &g_rooms[g_roomCount - 1];
        pr->type = pactType; pr->visited = 1;
        populate_room(pr);
        g_curRoom = g_roomCount - 1;
        g_px = cx; g_py = ROOM_Y + ROOM_H - WALL_T - 26;
        g_swapCd = 0.4f; g_transTimer = 0.22f; g_transDirX = 0; g_transDirY = -1;
        unlock_ach(ACH_PACT);
        sfx_trigger(SFX_SECRET);
        if (!g_hasFamiliar) { g_hasFamiliar = 1; g_famX = g_px - 20.0f; g_famY = g_py - 12.0f; }
        show_banner(pactType == ROOM_DEVIL ? "SALA DEL DIABLO" : "SALA DEL ANGEL",
                    pactType == ROOM_DEVIL ? "COSTE: 1 CORAZON MAX" : "BENDICION GRATUITA",
                    pactType == ROOM_DEVIL ? C_RED : C_SOUL, 2.5f);
        show_dialog(pactType == ROOM_DEVIL ? 2 : 3, 0,
                    pactType == ROOM_DEVIL ? "DIABLO" : "ANGEL",
                    pactType == ROOM_DEVIL ? "PODER A CAMBIO DE SANGRE" : "LA LUZ TE PROTEGE",
                    pactType == ROOM_DEVIL ? C_RED : C_SOUL, 3.0f);
        update_bgm_for_room();
        return;
    }

    if (rm->cleared && g_swapCd <= 0.0f) {
        if (rm->doors[0] && fabsf(g_px - cx) < 22 && g_py < ROOM_Y + WALL_T + 8) { enter_room_dir(0); return; }
        if (rm->doors[1] && fabsf(g_px - cx) < 22 && g_py > ROOM_Y + ROOM_H - WALL_T - 8) { enter_room_dir(1); return; }
        if (rm->doors[2] && fabsf(g_py - cy) < 22 && g_px < ROOM_X + WALL_T + 8) { enter_room_dir(2); return; }
        if (rm->doors[3] && fabsf(g_py - cy) < 22 && g_px > ROOM_X + ROOM_W - WALL_T - 8) { enter_room_dir(3); return; }
    }

    if (g_px < ROOM_X + WALL_T + 10) g_px = ROOM_X + WALL_T + 10;
    if (g_px > ROOM_X + ROOM_W - WALL_T - 10) g_px = ROOM_X + ROOM_W - WALL_T - 10;
    if (g_py < ROOM_Y + WALL_T + 10) g_py = ROOM_Y + WALL_T + 10;
    if (g_py > ROOM_Y + ROOM_H - WALL_T - 10) g_py = ROOM_Y + ROOM_H - WALL_T - 10;

    /* Obstacles */
    for (int i = 0; i < rm->obsCount; i++) {
        Obstacle *o = &rm->obs[i];
        if (!o->active) continue;
        float dx = g_px - o->x, dy = g_py - o->y, d = sqrtf(dx * dx + dy * dy);
        if (d < 22.0f && d > 0.01f) { g_px += (dx / d) * (22.0f - d); g_py += (dy / d) * (22.0f - d); }
    }

    /* Slot Machine in Shop */
    if (rm->hasSlotMachine && rm->slotCd <= 0.0f) {
        float sx = cx + 102.0f, sy = cy;
        float dx = g_px - sx, dy = g_py - sy;
        if (dx * dx + dy * dy < 24 * 24 && g_coins >= 1) {
            g_coins--; rm->slotCd = 0.7f;
            float roll = frand();
            if (roll < 0.30f) {
                g_coins += 3; sfx_trigger(SFX_SLOT_WIN);
                add_ftext(sx, sy - 16, "+3$!", C_GOLD); unlock_ach(ACH_GAMBLER);
            } else if (roll < 0.48f) {
                add_pickup(rm, sx - 24, sy + 20, frand() < 0.5f ? PK_HEART : PK_SOUL, 0, 0);
                sfx_trigger(SFX_SLOT_WIN); add_ftext(sx, sy - 16, "PREMIO!", C_RED); unlock_ach(ACH_GAMBLER);
            } else if (roll < 0.60f) {
                add_pickup(rm, sx - 24, sy + 20, frand() < 0.5f ? PK_BOMB : PK_KEY, 0, 0);
                sfx_trigger(SFX_COIN); add_ftext(sx, sy - 16, "BOTIN!", C_CYAN); unlock_ach(ACH_GAMBLER);
            } else if (roll < 0.68f) {
                add_pickup(rm, sx - 24, sy + 20, PK_CARD, 0, 1 + (int)(frand() * 3.0f));
                sfx_trigger(SFX_RELIC); add_ftext(sx, sy - 16, "CARTA!", C_PINK); unlock_ach(ACH_GAMBLER);
            } else {
                sfx_trigger(SFX_UI); add_ftext(sx, sy - 16, "SUERTE...", C_MUTED);
            }
        }
    }

    /* Challenge Room trigger */
    if (rm->type == ROOM_CHALLENGE && rm->challengeState == 0) {
        float dx = g_px - cx, dy = g_py - cy;
        if (dx * dx + dy * dy < 22 * 22) {
            rm->challengeState = 1;
            spawn_wave(rm, 3);
            show_banner("RETO: OLEADA 1/2", "SOBREVIVE POR RELIQUIA", C_ORANGE, 2.0f);
            sfx_trigger(SFX_BOSS_ROAR);
        }
    }

    /* Orbital shield */
    if (g_hasRelic[REL_ORBITAL]) {
        g_orbAngle += dt * 3.4f;
        float ox = g_px + cosf(g_orbAngle) * 28.0f, oy = g_py + sinf(g_orbAngle) * 28.0f;
        for (int i = 0; i < MAX_TEARS; i++) {
            if (g_tears[i].active && !g_tears[i].fromPlayer) {
                float dx = g_tears[i].x - ox, dy = g_tears[i].y - oy;
                if (dx * dx + dy * dy < 14 * 14) g_tears[i].active = 0;
            }
        }
        for (int e = 0; e < rm->enemyCount; e++) {
            Enemy *en = &rm->enemies[e];
            if (!en->active || en->flash > 0) continue;
            float dx = en->x - ox, dy = en->y - oy;
            if (dx * dx + dy * dy < (en->r + 8) * (en->r + 8)) {
                en->hp -= 2.2f; en->flash = 0.14f;
                if (en->hp <= 0) kill_enemy(rm, en);
            }
        }
    }

    /* Shooting (tears or crimson laser) */
    int sx = 0, sy = 0;
    if (pad->Buttons & PSP_CTRL_TRIANGLE) sy = -1;
    if (pad->Buttons & PSP_CTRL_CROSS)    sy = 1;
    if (pad->Buttons & PSP_CTRL_SQUARE)   sx = -1;
    if (pad->Buttons & PSP_CTRL_CIRCLE)   sx = 1;

    /* Farolito familiar follow & auto-fire */
    if (g_hasFamiliar) {
        float tx = g_px - g_lookX * 18.0f + sinf(g_time * 3.0f) * 6.0f;
        float ty = g_py - 14.0f + cosf(g_time * 3.8f) * 4.0f;
        g_famX += (tx - g_famX) * 0.12f;
        g_famY += (ty - g_famY) * 0.12f;
        g_famCd -= dt;
        if (!rm->cleared && g_famCd <= 0.0f) {
            int best = -1; float bestD2 = 220.0f * 220.0f;
            for (int e = 0; e < rm->enemyCount; e++) {
                Enemy *en = &rm->enemies[e]; if (!en->active) continue;
                float ex = en->x - g_famX, ey = en->y - g_famY, d2 = ex * ex + ey * ey;
                if (d2 < bestD2) { bestD2 = d2; best = e; }
            }
            if (best >= 0) {
                Enemy *en = &rm->enemies[best];
                float dx = en->x - g_famX, dy = en->y - g_famY, d = sqrtf(dx * dx + dy * dy);
                if (d > 1.0f) {
                    spawn_tear(g_famX, g_famY, (dx / d) * 4.6f, (dy / d) * 4.6f, 1, 2.0f + 0.5f * g_floor, C_CYAN, 3, 0, 0);
                    g_famCd = 0.95f;
                }
            }
        }
    }

    g_laserActive = 0; g_laserHasBounce = 0;
    float curDmg = effective_dmg();
    float curFireCd = g_fireCdBase * (g_pillSpeedTimer > 0.0f ? 0.72f : 1.0f);
    if (sx != 0 || sy != 0) {
        g_lookX = sx; g_lookY = sy;
        if (g_hasRelic[REL_LASER]) {
            g_laserActive = 1; g_laserDirX = sx; g_laserDirY = sy;
            if (g_shake < 1.3f) g_shake = 1.3f;
            float wx = (sx > 0) ? (ROOM_X + ROOM_W - WALL_T) : (sx < 0 ? (ROOM_X + WALL_T) : g_px);
            float wy = (sy > 0) ? (ROOM_Y + ROOM_H - WALL_T) : (sy < 0 ? (ROOM_Y + WALL_T) : g_py);
            if (g_hasRelic[REL_BOUNCE]) {
                g_laserHasBounce = 1;
                g_laserBounceX = (int)wx; g_laserBounceY = (int)wy;
                g_laserBounceDirX = (sy != 0) ? ((g_px < cx) ? 1 : -1) : 0;
                g_laserBounceDirY = (sx != 0) ? ((g_py < cy) ? 1 : -1) : 0;
            }
            g_laserTick -= dt;
            if (g_laserTick <= 0.0f) {
                g_laserTick = 0.09f; sfx_trigger(SFX_LASER);
                float thick = g_hasRelic[REL_TRIPLE] ? 20.0f : 12.0f;
                /* Destroy pots along primary & bounced beam paths */
                for (int o = 0; o < rm->obsCount; o++) {
                    Obstacle *ob = &rm->obs[o];
                    if (!ob->active || ob->kind != OBS_POT) continue;
                    int potHit = (sx != 0 && fabsf(ob->y - g_py) < 10.0f + thick && (ob->x - g_px) * sx >= -4.0f) ||
                                 (sy != 0 && fabsf(ob->x - g_px) < 10.0f + thick && (ob->y - g_py) * sy >= -4.0f);
                    if (!potHit && g_laserHasBounce) {
                        potHit = (g_laserBounceDirX != 0 && fabsf(ob->y - wy) < 10.0f + thick && (ob->x - wx) * g_laserBounceDirX >= -4.0f) ||
                                 (g_laserBounceDirY != 0 && fabsf(ob->x - wx) < 10.0f + thick && (ob->y - wy) * g_laserBounceDirY >= -4.0f);
                    }
                    if (potHit) {
                        ob->active = 0;
                        spawn_particles(ob->x, ob->y, COL(188, 124, 82), 9);
                        spawn_particles(ob->x, ob->y, C_ORANGE, 4);
                        add_decal(rm, (int)ob->x, (int)ob->y, 7, COL(92, 54, 34));
                        sfx_trigger(SFX_HIT);
                        if (frand() < 0.45f) spawn_random_loot(rm, ob->x, ob->y);
                    }
                }
                /* Burn enemies along primary & bounced beam paths (+ Split shards!) */
                for (int e = 0; e < rm->enemyCount; e++) {
                    Enemy *en = &rm->enemies[e];
                    if (!en->active) continue;
                    int hit = (sx != 0 && fabsf(en->y - g_py) < en->r + thick && (en->x - g_px) * sx >= 0) ||
                              (sy != 0 && fabsf(en->x - g_px) < en->r + thick && (en->y - g_py) * sy >= 0);
                    int bHit = 0;
                    if (!hit && g_laserHasBounce) {
                        bHit = (g_laserBounceDirX != 0 && fabsf(en->y - wy) < en->r + thick && (en->x - wx) * g_laserBounceDirX >= 0) ||
                               (g_laserBounceDirY != 0 && fabsf(en->x - wx) < en->r + thick && (en->y - wy) * g_laserBounceDirY >= 0);
                    }
                    if (hit || bHit) {
                        float ld = curDmg * (bHit ? 0.36f : 0.48f);
                        en->hp -= ld; en->flash = 0.08f;
                        spawn_particles(en->x, en->y, bHit ? C_GREEN : C_ORANGE, 2);
                        if (g_hasRelic[REL_SPLIT] && g_laserSplitCd <= 0.0f) {
                            g_laserSplitCd = 0.22f;
                            if (sx != 0) {
                                spawn_tear(en->x, en->y, 0.0f, -4.4f, 1, curDmg * 0.35f, C_ORANGE, 3, 0, 0);
                                spawn_tear(en->x, en->y, 0.0f,  4.4f, 1, curDmg * 0.35f, C_ORANGE, 3, 0, 0);
                            } else {
                                spawn_tear(en->x, en->y, -4.4f, 0.0f, 1, curDmg * 0.35f, C_ORANGE, 3, 0, 0);
                                spawn_tear(en->x, en->y,  4.4f, 0.0f, 1, curDmg * 0.35f, C_ORANGE, 3, 0, 0);
                            }
                        }
                        if (ld >= 3.0f) add_ftext(en->x, en->y - 10, "CRIT!", C_GOLD);
                        if (en->hp <= 0) kill_enemy(rm, en);
                    }
                }
                /* Impact ember sparks at room wall */
                spawn_particles(wx, wy, g_laserHasBounce ? C_GREEN : C_GOLD, 1);
            }
        } else if (g_shootCd <= 0.0f) {
            float ang = atan2f((float)sy, (float)sx);
            int triple = g_hasRelic[REL_TRIPLE], shots = triple ? 3 : 1;
            uint32_t col = g_hasRelic[REL_BOUNCE] ? C_GREEN : (g_hasRelic[REL_SPLIT] ? C_ORANGE : (g_hasRelic[REL_AMBER] ? C_GOLD : C_CYAN));
            for (int i = 0; i < shots; i++) {
                float off = triple ? (i - 1) * 0.21f : 0.0f;
                spawn_tear(g_px, g_py, cosf(ang + off) * 5.2f + g_pvx * 0.2f, sinf(ang + off) * 5.2f + g_pvy * 0.2f,
                           1, triple ? curDmg * 0.85f : curDmg, col, g_hasRelic[REL_AMBER] ? 5 : 4, g_hasRelic[REL_BOUNCE] ? 2 : 0, g_hasRelic[REL_SPLIT]);
            }
            sfx_trigger(SFX_SHOOT);
            g_shootCd = curFireCd;
        }
    }

    if (pressed & PSP_CTRL_RTRIGGER && g_bombs > 0) {
        for (int i = 0; i < MAX_BOMBS; i++) {
            if (!g_bombsList[i].active) {
                g_bombs--; g_bombsList[i].active = 1; g_bombsList[i].x = g_px; g_bombsList[i].y = g_py; g_bombsList[i].fuse = 1.55f;
                sfx_trigger(SFX_UI); break;
            }
        }
    }

    /* Pedestals (free, coins, or Devil heart-container pact!) */
    for (int i = 0; i < 2; i++) {
        Pedestal *pd = &rm->peds[i];
        if (!pd->active) continue;
        float dx = g_px - pd->x, dy = g_py - pd->y;
        if (dx * dx + dy * dy < 24 * 24) {
            if (pd->costHeart > 0) {
                if (g_maxHp < 4) continue;
                g_maxHp -= 2; if (g_hp > g_maxHp) g_hp = g_maxHp;
                pd->active = 0; grant_relic(pd->relic);
            } else if (pd->price > 0) {
                if (g_coins < pd->price) continue;
                g_coins -= pd->price; pd->active = 0; grant_relic(pd->relic); unlock_ach(ACH_SHOPPER);
            } else {
                pd->active = 0; grant_relic(pd->relic);
            }
        }
    }

    /* Pickups */
    for (int i = 0; i < rm->pickupCount; i++) {
        Pickup *pk = &rm->pickups[i];
        if (!pk->active) continue;
        pk->bob += dt * 4.5f;
        float dx = g_px - pk->x, dy = g_py - pk->y;
        if (dx * dx + dy * dy < 20 * 20) {
            if (pk->price > 0 && g_coins < pk->price) continue;
            if (pk->kind == PK_HEART && pk->price == 0 && g_hp >= g_maxHp) continue;
            if (pk->price > 0) { g_coins -= pk->price; unlock_ach(ACH_SHOPPER); }
            pk->active = 0;
            switch (pk->kind) {
                case PK_COIN: g_coins++; g_score += 25; sfx_trigger(SFX_COIN); add_ftext(pk->x, pk->y - 8, "+1$", C_GOLD); break;
                case PK_HEART: g_hp = (g_hp + 2 > g_maxHp) ? g_maxHp : g_hp + 2; sfx_trigger(SFX_HEART); add_ftext(pk->x, pk->y - 8, "+VIDA", C_RED); break;
                case PK_SOUL: g_soulHp = (g_soulHp + 2 > 8) ? 8 : g_soulHp + 2; sfx_trigger(SFX_HEART); add_ftext(pk->x, pk->y - 8, "+ALMA", C_SOUL); break;
                case PK_BOMB: g_bombs++; sfx_trigger(SFX_COIN); add_ftext(pk->x, pk->y - 8, "+1B", C_ORANGE); break;
                case PK_KEY: g_keys++; sfx_trigger(SFX_UNLOCK); add_ftext(pk->x, pk->y - 8, "+1K", C_BONE); break;
                case PK_CARD:
                case PK_PILL:
                    g_heldCard = pk->subId ? pk->subId : CARD_SOL;
                    sfx_trigger(SFX_RELIC);
                    show_banner(pk->kind == PK_CARD ? "CARTA!" : "PILDORA!", CARD_NAMES[g_heldCard], C_PINK, 1.8f);
                    break;
            }
        }
    }

    /* Trapdoor animated drop */
    if (rm->hasTrapdoor && g_swapCd <= 0.0f && g_dropTimer <= 0.0f) {
        float dx = g_px - cx, dy = g_py - (cy - 10.0f);
        if (dx * dx + dy * dy < 20 * 20) {
            g_score += 300 * g_floor * (g_difficulty ? 2 : 1);
            g_dropTimer = 0.55f;
            sfx_trigger(SFX_SECRET);
            return;
        }
    }

    /* Bombs */
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!g_bombsList[i].active) continue;
        g_bombsList[i].fuse -= dt;
        if (g_bombsList[i].fuse <= 0.0f) { g_bombsList[i].active = 0; explode_bomb(rm, g_bombsList[i].x, g_bombsList[i].y); }
    }

    /* Hazards */
    for (int i = 0; i < MAX_HAZARDS; i++) {
        Hazard *h = &g_hazards[i];
        if (!h->active) continue;
        h->timer -= dt;
        if (h->timer <= 0.0f) {
            h->active = 0; spawn_particles(h->x, h->y, h->col, 14); sfx_trigger(SFX_BOMB); g_shake = 4.5f;
            float dx = g_px - h->x, dy = g_py - h->y;
            if (dx * dx + dy * dy < h->r * h->r) hurt_player(1, 0);
        }
    }

    /* Tears */
    for (int i = 0; i < MAX_TEARS; i++) {
        Tear *tr = &g_tears[i];
        if (!tr->active) continue;
        tr->x += tr->vx; tr->y += tr->vy; tr->life -= dt;
        if (tr->life <= 0.0f) { tr->active = 0; continue; }

        int hx = (tr->x < ROOM_X + WALL_T + 3 || tr->x > ROOM_X + ROOM_W - WALL_T - 3);
        int hy = (tr->y < ROOM_Y + WALL_T + 3 || tr->y > ROOM_Y + ROOM_H - WALL_T - 3);
        if (hx || hy) {
            if (tr->bounces > 0) { tr->bounces--; if (hx) tr->vx = -tr->vx; if (hy) tr->vy = -tr->vy; sfx_trigger(SFX_BOUNCE); }
            else { spawn_particles(tr->x, tr->y, tr->col, 3); tr->active = 0; continue; }
        }
        int hitObs = 0;
        for (int o = 0; o < rm->obsCount; o++) {
            Obstacle *ob = &rm->obs[o]; if (!ob->active) continue;
            float dx = tr->x - ob->x, dy = tr->y - ob->y;
            if (dx * dx + dy * dy < 15 * 15) {
                if (ob->kind == OBS_POT && tr->fromPlayer) {
                    ob->active = 0; spawn_particles(ob->x, ob->y, COL(185, 125, 82), 8);
                    if (frand() < 0.45f) spawn_random_loot(rm, ob->x, ob->y);
                } else if (tr->bounces > 0) { tr->bounces--; tr->vx = -tr->vx; tr->vy = -tr->vy; sfx_trigger(SFX_BOUNCE); hitObs = 2; break; }
                hitObs = 1; break;
            }
        }
        if (hitObs == 1) { tr->active = 0; continue; }
        if (tr->fromPlayer) {
            for (int e = 0; e < rm->enemyCount; e++) {
                Enemy *en = &rm->enemies[e]; if (!en->active) continue;
                float dx = en->x - tr->x, dy = en->y - tr->y, rr = en->r + tr->r;
                if (dx * dx + dy * dy <= rr * rr) {
                    en->hp -= tr->dmg; en->flash = 0.11f; sfx_trigger(SFX_HIT);
                    char db[16];
                    if (tr->dmg >= 5.5f) { snprintf(db, sizeof(db), "-%.0f!", tr->dmg); add_ftext(en->x, en->y - 10, db, C_GOLD); }
                    else { snprintf(db, sizeof(db), "-%.0f", tr->dmg); add_ftext(en->x, en->y - 10, db, C_BONE); }
                    if (tr->split) {
                        float a = atan2f(tr->vy, tr->vx);
                        spawn_tear(tr->x, tr->y, cosf(a + 0.9f) * 4.2f, sinf(a + 0.9f) * 4.2f, 1, tr->dmg * 0.5f, tr->col, 3, tr->bounces, 0);
                        spawn_tear(tr->x, tr->y, cosf(a - 0.9f) * 4.2f, sinf(a - 0.9f) * 4.2f, 1, tr->dmg * 0.5f, tr->col, 3, tr->bounces, 0);
                    }
                    if (en->hp <= 0) kill_enemy(rm, en);
                    tr->active = 0; break;
                }
            }
        } else {
            float dx = g_px - tr->x, dy = g_py - tr->y;
            if (dx * dx + dy * dy <= (10 + tr->r) * (10 + tr->r)) { hurt_player(1, 0); tr->active = 0; }
        }
    }

    /* Enemies */
    int alive = 0;
    for (int e = 0; e < rm->enemyCount; e++) {
        Enemy *en = &rm->enemies[e]; if (!en->active) continue;
        alive++;
        if (en->flash > 0) en->flash -= dt;
        en->cooldown -= dt;
        float dx = g_px - en->x, dy = g_py - en->y, d = sqrtf(dx * dx + dy * dy);
        if (d < 0.01f) d = 0.01f;
        float nx = dx / d, ny = dy / d;
        if (en->isBoss) {
            if (!en->phase2 && en->hp <= en->maxHp * 0.5f) {
                en->phase2 = 1; sfx_trigger(SFX_BOSS_ROAR); g_shake = 7.0f;
                show_banner("FASE 2!", "EL JEFE SE ENFURECE", C_RED, 2.0f);
            }
            float es = en->phase2 ? 1.12f : 0.72f;
            en->x += nx * es; en->y += ny * es;
            if (en->cooldown <= 0.0f) {
                if (en->kind == E_BOSS_GORGOROTH) {
                    int ns = en->phase2 ? 12 : 8;
                    for (int k = 0; k < ns; k++) { float a = (PI_F * 2.0f * k) / ns + g_time; spawn_tear(en->x, en->y, cosf(a) * 2.6f, sinf(a) * 2.6f, 0, 1, C_RED, 5, 0, 0); }
                    spawn_hazard(g_px, g_py, en->phase2 ? 38.0f : 30.0f, en->phase2 ? 0.9f : 1.25f, C_RED);
                    en->cooldown = en->phase2 ? 1.2f : 1.75f;
                } else if (en->kind == E_BOSS_OSARIO) {
                    for (int k = -1; k <= 1; k++) { float a = atan2f(ny, nx) + k * 0.28f; spawn_tear(en->x, en->y, cosf(a) * 2.7f, sinf(a) * 2.7f, 0, 1, C_GREEN, 5, 0, 0); }
                    if (en->phase2) { spawn_hazard(g_px + 28, g_py, 26.0f, 1.0f, C_GREEN); spawn_hazard(g_px - 28, g_py, 26.0f, 1.0f, C_GREEN); }
                    en->cooldown = en->phase2 ? 1.15f : 1.65f;
                } else {
                    int ns = en->phase2 ? 10 : 6;
                    for (int k = 0; k < ns; k++) { float a = (PI_F * 2.0f * k) / ns + g_time * 1.8f; spawn_tear(en->x, en->y, cosf(a) * 2.4f, sinf(a) * 2.4f, 0, 1, C_PURPLE, 4, 0, 0); }
                    if (en->phase2) spawn_hazard(g_px, g_py, 32.0f, 0.95f, C_PURPLE);
                    en->cooldown = en->phase2 ? 1.05f : 1.45f;
                }
            }
        } else {
            float es = (en->kind == E_FLY ? 1.15f : (en->kind == E_CHARGER ? 1.35f : 0.78f)) * (g_difficulty ? 1.18f : 1.0f);
            if (en->kind == E_ORBITER) { en->x += -ny + nx * 0.35f; en->y += nx + ny * 0.35f; }
            else { en->x += nx * es; en->y += ny * es; }
            if ((en->kind == E_SPITTER || en->kind == E_ORBITER) && en->cooldown <= 0.0f) {
                float ts = g_difficulty ? 3.25f : 2.7f;
                spawn_tear(en->x, en->y, nx * ts, ny * ts, 0, 1, C_RED, 4, 0, 0);
                en->cooldown = g_difficulty ? 1.55f : 2.0f;
            }
        }
        if (en->x < ROOM_X + WALL_T + en->r) en->x = ROOM_X + WALL_T + en->r;
        if (en->x > ROOM_X + ROOM_W - WALL_T - en->r) en->x = ROOM_X + ROOM_W - WALL_T - en->r;
        if (en->y < ROOM_Y + WALL_T + en->r) en->y = ROOM_Y + WALL_T + en->r;
        if (en->y > ROOM_Y + ROOM_H - WALL_T - en->r) en->y = ROOM_Y + ROOM_H - WALL_T - en->r;
        if (d < en->r + 10) hurt_player(1, 0);
    }

    if (!rm->cleared && alive == 0) {
        if (rm->type == ROOM_CHALLENGE && rm->challengeState == 1) {
            rm->challengeState = 2; spawn_wave(rm, 4);
            show_banner("RETO: OLEADA 2/2", "ULTIMA OLEADA!", C_ORANGE, 2.0f);
        } else {
            rm->cleared = 1; sfx_trigger(SFX_UNLOCK);
            if (g_activeCharge < g_activeMax) g_activeCharge++;
            if (rm->type == ROOM_CHALLENGE && rm->challengeState == 2) {
                rm->challengeState = 3;
                rm->peds[0] = (Pedestal){1, pick_unowned_relic(), 0, 0, cx, cy};
                add_pickup(rm, cx - 50, cy, PK_CARD, 0, CARD_SOL);
                show_banner("RETO SUPERADO!", "RECOMPENSA DESBLOQUEADA", C_GOLD, 2.5f);
            } else if (rm->type == ROOM_NORMAL) {
                spawn_random_loot(rm, cx, cy);
            }
        }
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!g_parts[i].active) continue;
        g_parts[i].x += g_parts[i].vx; g_parts[i].y += g_parts[i].vy; g_parts[i].life -= dt;
        if (g_parts[i].life <= 0) g_parts[i].active = 0;
    }
    for (int i = 0; i < MAX_FTEXTS; i++) {
        if (!g_ftexts[i].active) continue;
        g_ftexts[i].y -= dt * 22.0f; g_ftexts[i].life -= dt;
        if (g_ftexts[i].life <= 0) g_ftexts[i].active = 0;
    }
}

static void blend_rect(int x, int y, int w, int h, int cr, int cg, int cb, int alpha256) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    int inv = 256 - alpha256;
    uint32_t *fb = back_buf();
    for (int j = y; j < y + h; j++) {
        uint32_t *row = fb + j * BUF_STRIDE;
        for (int i = x; i < x + w; i++) {
            uint32_t dst = row[i];
            int dr = (int)(dst & 0xFFu);
            int dg = (int)((dst >> 8) & 0xFFu);
            int db = (int)((dst >> 16) & 0xFFu);
            int nr = (dr * inv + cr * alpha256) >> 8;
            int ng = (dg * inv + cg * alpha256) >> 8;
            int nb = (db * inv + cb * alpha256) >> 8;
            row[i] = COL(nr, ng, nb);
        }
    }
}

static void draw_line_px(int x0, int y0, int x1, int y1, uint32_t col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    uint32_t *fb = back_buf();
    for (;;) {
        if (x0 >= 0 && x0 < SCREEN_W && y0 >= 0 && y0 < SCREEN_H) {
            fb[y0 * BUF_STRIDE + x0] = col;
        }
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void blit_menu_bg(void) {
    uint32_t *fb = back_buf();
    for (int y = 0; y < SCREEN_H && y < MENU_H; y++) {
        uint32_t *row = fb + y * BUF_STRIDE;
        const uint8_t *src = MENU_PIX + y * MENU_W;
        for (int x = 0; x < SCREEN_W && x < MENU_W; x++) {
            row[x] = MENU_PAL[src[x]];
        }
    }
}

static int clamp_byte(int v) {
    return (v < 0) ? 0 : (v > 255 ? 255 : v);
}

static void build_dung_pal(int key) {
    if (key == g_cachedPalKey) return;
    g_cachedPalKey = key;
    int mr = 256, mg = 256, mb = 256;
    int ar = 0, ag = 0, ab = 0;
    switch (key) {
        case 0: mr = 276; mg = 248; mb = 224; ar = 6; ag = 2; ab = 0; break;    /* Sótano cálido */
        case 1: mr = 226; mg = 244; mb = 290; ar = 0; ag = 4; ab = 14; break;   /* Catacumbas frías */
        case 2: mr = 296; mg = 200; mb = 206; ar = 12; ag = 0; ab = 2; break;   /* Abismo carmesí */
        case 3: mr = 295; mg = 140; mb = 152; ar = 16; ag = 0; ab = 0; break;   /* Pacto Diablo */
        case 4: mr = 262; mg = 282; mb = 330; ar = 18; ag = 24; ab = 34; break; /* Pacto Ángel */
        case 5: mr = 242; mg = 184; mb = 294; ar = 12; ag = 0; ab = 22; break;  /* Maldición */
        default: break;
    }
    for (int i = 0; i < 256; i++) {
        uint32_t c = DUNG_PAL[i];
        int r = (int)(c & 0xFFu);
        int g = (int)((c >> 8) & 0xFFu);
        int b = (int)((c >> 16) & 0xFFu);
        r = clamp_byte((r * mr >> 8) + ar);
        g = clamp_byte((g * mg >> 8) + ag);
        b = clamp_byte((b * mb >> 8) + ab);
        g_dungPalCur[i] = COL(r, g, b);
    }
}

static void blit_dungeon_bg(int ox, int oy, int palKey) {
    build_dung_pal(palKey);
    uint32_t *fb = back_buf();
    int y0 = (oy < 0) ? -oy : 0;
    int y1 = (oy + DUNG_H > SCREEN_H) ? (SCREEN_H - oy) : DUNG_H;
    int x0 = (ox < 0) ? -ox : 0;
    int x1 = (ox + DUNG_W > SCREEN_W) ? (SCREEN_W - ox) : DUNG_W;
    for (int y = y0; y < y1; y++) {
        uint32_t *row = fb + (oy + y) * BUF_STRIDE;
        const uint8_t *src = DUNG_PIX + y * DUNG_W;
        for (int x = x0; x < x1; x++) {
            row[ox + x] = g_dungPalCur[src[x]];
        }
    }
}

static void draw_heart_icon(int cx, int cy, int mode, uint32_t fullCol, uint32_t emptyCol) {
    /* mode: 2=full, 1=half, 0=empty (2-pass so fill never gets overwritten by outline) */
    static const uint8_t H[7] = { 0x36, 0x7F, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
    for (int r = 0; r < 7; r++) {
        for (int c = 0; c < 7; c++) {
            if (H[r] & (0x40 >> c)) {
                int px = cx - 3 + c, py = cy - 3 + r;
                fill_rect(px - 1, py, 3, 1, COL(12, 8, 8));
                fill_rect(px, py - 1, 1, 3, COL(12, 8, 8));
            }
        }
    }
    for (int r = 0; r < 7; r++) {
        for (int c = 0; c < 7; c++) {
            if (H[r] & (0x40 >> c)) {
                int px = cx - 3 + c, py = cy - 3 + r;
                uint32_t col = (mode == 2 || (mode == 1 && c < 4)) ? fullCol : emptyCol;
                fill_rect(px, py, 1, 1, col);
            }
        }
    }
    if (mode > 0) fill_rect(cx - 2, cy - 2, 1, 1, COL(255, 224, 228));
}

static void draw_player_sprite(int px0, int py0, int charIdx, int lx, int ly, int moving, int shooting, float invuln) {
    int skipBlink = (invuln > 0.0f) && (((int)(invuln * 20.0f)) % 2 == 0);
    if (skipBlink) return;

    uint32_t cloakDark = (charIdx == 0) ? COL(60, 56, 66) : (charIdx == 1) ? COL(44, 66, 84) : COL(92, 42, 40);
    uint32_t cloakMid  = (charIdx == 0) ? COL(92, 86, 98) : (charIdx == 1) ? COL(70, 102, 126) : COL(136, 62, 54);
    uint32_t claspCol  = (charIdx == 0) ? C_CYAN : (charIdx == 1) ? C_SOUL : C_GOLD;
    uint32_t skinCol   = CHARS[charIdx].bodyCol;
    uint32_t hairCol   = (charIdx == 0) ? COL(228, 226, 232) : (charIdx == 1) ? COL(166, 208, 230) : COL(110, 74, 58);

    int bob = moving ? (int)(sinf(g_time * 18.0f) * 1.5f) : (int)(sinf(g_time * 3.5f) * 0.8f);
    int foot = moving ? (int)(sinf(g_time * 18.0f) * 3.0f) : 0;

    /* Ground contact shadow */
    blend_circle(px0, py0 + 10, 10, 8, 6, 8, 120);

    /* Boots */
    fill_rect(px0 - 6, py0 + 6 + foot, 4, 4, COL(26, 20, 22));
    fill_rect(px0 + 2, py0 + 6 - foot, 4, 4, COL(26, 20, 22));

    /* Hooded cloak torso */
    fill_circle(px0, py0 + 3 + bob, 9, COL(14, 10, 12));
    fill_circle(px0, py0 + 3 + bob, 8, cloakDark);
    fill_rect(px0 - 6, py0 + 1 + bob, 12, 8, cloakMid);
    fill_rect(px0 - 5, py0 + 2 + bob, 4, 6, cloakDark);
    fill_circle(px0, py0 + 1 + bob, 2, claspCol);

    /* Hood + head outline */
    fill_circle(px0, py0 - 5 + bob, 11, COL(12, 10, 14));
    fill_circle(px0, py0 - 5 + bob, 10, cloakDark);
    fill_circle(px0, py0 - 4 + bob, 8, skinCol);

    /* Hair bangs & top highlight */
    fill_rect(px0 - 7, py0 - 11 + bob, 14, 4, hairCol);
    fill_rect(px0 - 6, py0 - 9 + bob, 3, 4, hairCol);
    fill_rect(px0 + 3, py0 - 9 + bob, 3, 4, hairCol);
    fill_rect(px0 - 3, py0 - 11 + bob, 6, 2, COL(248, 248, 252));

    /* Eyes tracking aim direction + blink */
    int blink = ((int)(g_time * 0.45f * 10.0f) % 28 == 0);
    int exL = px0 - 3 + lx;
    int exR = px0 + 3 + lx;
    int ey = py0 - 4 + ly + bob;
    if (blink) {
        fill_rect(exL - 1, ey, 3, 1, C_VOID);
        fill_rect(exR - 1, ey, 3, 1, C_VOID);
    } else {
        fill_rect(exL - 1, ey - 1, 3, 4, C_VOID);
        fill_rect(exR - 1, ey - 1, 3, 4, C_VOID);
        fill_rect(exL, ey, 2, 2, CHARS[charIdx].eyeCol);
        fill_rect(exR, ey, 2, 2, CHARS[charIdx].eyeCol);
        fill_rect(exL, ey - 1, 1, 1, COL(255, 255, 255));
        fill_rect(exR, ey - 1, 1, 1, COL(255, 255, 255));
    }

    /* Cyan tear shimmer when firing */
    if (shooting) {
        fill_rect(exL, ey + 3, 1, 3, C_CYAN);
        fill_rect(exR, ey + 3, 1, 3, C_CYAN);
    }
}

static void draw_enemy_sprite(const Enemy *en, int ex, int ey) {
    int flash = (en->flash > 0.0f);
    int r = en->r;
    blend_circle(ex, ey + r - 1, r + 1, 8, 6, 8, 105);

    if (flash) {
        fill_circle(ex, ey, r, COL(255, 255, 255));
        return;
    }

    switch (en->kind) {
        case E_FLY: {
            int wing = (int)(sinf(g_time * 36.0f + en->x) * 3.0f);
            fill_circle(ex - r + 1, ey - 3 + wing, 4, COL(200, 214, 224));
            fill_circle(ex + r - 1, ey - 3 - wing, 4, COL(200, 214, 224));
            fill_circle(ex, ey, r, COL(12, 10, 12));
            fill_circle(ex, ey, r - 1, COL(62, 48, 56));
            fill_rect(ex - 3, ey - 2, 2, 2, C_RED);
            fill_rect(ex + 1, ey - 2, 2, 2, C_RED);
            fill_rect(ex - 2, ey - 4, 3, 1, COL(132, 114, 126));
            break;
        }
        case E_HOPPER: {
            int sq = (int)(sinf(g_time * 10.0f + en->x * 0.2f) * 2.0f);
            fill_rect(ex - 6, ey + r - 4, 4, 4, COL(110, 56, 44));
            fill_rect(ex + 2, ey + r - 4, 4, 4, COL(110, 56, 44));
            fill_circle(ex, ey + sq, r + 1, COL(14, 8, 8));
            fill_circle(ex, ey + sq, r - 1, COL(188, 108, 80));
            fill_circle(ex - 2, ey - 3 + sq, r / 2, COL(220, 146, 114));
            fill_rect(ex - 4, ey - 2 + sq, 3, 2, C_VOID);
            fill_rect(ex + 2, ey - 2 + sq, 3, 2, C_VOID);
            fill_rect(ex - 3, ey - 2 + sq, 1, 1, C_GOLD);
            fill_rect(ex + 3, ey - 2 + sq, 1, 1, C_GOLD);
            break;
        }
        case E_SPITTER: {
            int bob = (int)(sinf(g_time * 6.0f + en->y) * 2.0f);
            fill_circle(ex, ey + bob, r + 1, COL(16, 14, 20));
            fill_circle(ex, ey + bob, r - 1, COL(206, 194, 178));
            fill_rect(ex - r + 2, ey + 2 + bob, (r - 2) * 2, 5, COL(170, 158, 144));
            fill_rect(ex - 4, ey - 3 + bob, 3, 3, C_VOID);
            fill_rect(ex + 1, ey - 3 + bob, 3, 3, C_VOID);
            fill_rect(ex - 2, ey + 2 + bob, 4, 3, COL(46, 20, 26));
            fill_rect(ex - 1, ey + 3 + bob, 2, 1, C_PURPLE);
            break;
        }
        case E_CHARGER: {
            fill_circle(ex, ey, r + 1, COL(16, 6, 8));
            fill_circle(ex, ey, r - 1, COL(168, 42, 52));
            draw_line_px(ex - r, ey - 4, ex - r - 4, ey - r + 1, C_BONE);
            draw_line_px(ex + r, ey - 4, ex + r + 4, ey - r + 1, C_BONE);
            fill_circle(ex - 3, ey - 3, r / 3, COL(218, 72, 82));
            fill_rect(ex - 5, ey - 2, 3, 3, C_GOLD);
            fill_rect(ex + 2, ey - 2, 3, 3, C_GOLD);
            fill_rect(ex - 4, ey + 4, 8, 2, C_VOID);
            break;
        }
        case E_ORBITER: {
            float a = g_time * 4.0f;
            blend_circle(ex, ey, r + 5, 160, 110, 255, 65);
            fill_circle(ex, ey, r + 1, COL(18, 10, 28));
            fill_circle(ex, ey, r - 1, COL(106, 70, 168));
            fill_circle(ex, ey, r / 2, C_BONE);
            fill_circle(ex, ey, r / 4 + 1, C_PURPLE);
            fill_circle(ex + (int)(cosf(a) * (r + 5)), ey + (int)(sinf(a) * (r + 5)), 2, C_CYAN);
            fill_circle(ex - (int)(cosf(a) * (r + 5)), ey - (int)(sinf(a) * (r + 5)), 2, C_CYAN);
            break;
        }
        case E_BOSS_GORGOROTH: {
            if (en->phase2) blend_circle(ex, ey, r + 10, 240, 50, 40, 75);
            fill_circle(ex, ey, r + 2, COL(14, 6, 8));
            fill_circle(ex, ey, r, en->phase2 ? COL(184, 52, 46) : COL(144, 38, 48));
            fill_circle(ex - 6, ey - 7, r / 2, COL(194, 72, 74));
            /* Curved horns */
            for (int i = 0; i < 10; i++) {
                fill_circle(ex - r + 4 - i / 2, ey - r + 8 - i, 4 - i / 4, C_BONE);
                fill_circle(ex + r - 4 + i / 2, ey - r + 8 - i, 4 - i / 4, C_BONE);
            }
            /* Fierce eyes + tusks */
            fill_rect(ex - 11, ey - 5, 7, 5, C_VOID);
            fill_rect(ex + 4, ey - 5, 7, 5, C_VOID);
            fill_rect(ex - 9, ey - 4, 4, 3, en->phase2 ? C_GOLD : C_RED);
            fill_rect(ex + 5, ey - 4, 4, 3, en->phase2 ? C_GOLD : C_RED);
            fill_rect(ex - 10, ey + 6, 20, 6, C_VOID);
            fill_rect(ex - 9, ey + 6, 3, 4, C_BONE);
            fill_rect(ex + 6, ey + 6, 3, 4, C_BONE);
            draw_line_px(ex - 3, ey - 14, ex + 5, ey - 6, COL(74, 18, 22));
            break;
        }
        case E_BOSS_OSARIO: {
            if (en->phase2) blend_circle(ex, ey, r + 10, 240, 180, 70, 70);
            fill_circle(ex, ey, r + 2, COL(16, 12, 12));
            fill_circle(ex, ey, r, C_BONE);
            fill_rect(ex - 11, ey + r - 6, 22, 8, COL(210, 198, 178));
            /* Golden Crown */
            fill_rect(ex - 13, ey - r - 2, 26, 6, C_GOLD);
            fill_rect(ex - 13, ey - r - 7, 5, 6, C_GOLD);
            fill_rect(ex - 2,  ey - r - 9, 5, 8, C_GOLD);
            fill_rect(ex + 8,  ey - r - 7, 5, 6, C_GOLD);
            fill_rect(ex - 1,  ey - r - 1, 3, 3, C_RED);
            /* Sockets */
            fill_circle(ex - 7, ey - 2, 5, C_VOID);
            fill_circle(ex + 7, ey - 2, 5, C_VOID);
            fill_circle(ex - 7, ey - 2, 2, en->phase2 ? C_RED : C_CYAN);
            fill_circle(ex + 7, ey - 2, 2, en->phase2 ? C_RED : C_CYAN);
            fill_rect(ex - 2, ey + 3, 4, 4, C_VOID);
            for (int t = -8; t <= 8; t += 4) fill_rect(ex + t, ey + 9, 2, 5, C_VOID);
            break;
        }
        default: { /* E_BOSS_ESPECTRO */
            int sway = (int)(sinf(g_time * 5.0f) * 3.0f);
            blend_circle(ex, ey, r + 12, en->phase2 ? 220 : 120, en->phase2 ? 90 : 70, 230, 70);
            fill_circle(ex, ey - 2, r + 2, COL(12, 8, 18));
            fill_circle(ex, ey - 2, r, COL(48, 32, 74));
            for (int t = -14; t <= 14; t += 7) {
                fill_circle(ex + t + sway / 2, ey + r - 3 + (t % 2) * 3, 6, COL(38, 24, 62));
            }
            fill_circle(ex, ey - 2, r - 6, COL(18, 12, 28));
            fill_rect(ex - 8, ey - 5, 5, 4, en->phase2 ? C_ORANGE : C_CYAN);
            fill_rect(ex + 3, ey - 5, 5, 4, en->phase2 ? C_ORANGE : C_CYAN);
            fill_rect(ex - 7, ey - 4, 2, 2, COL(255, 255, 255));
            fill_rect(ex + 4, ey - 4, 2, 2, COL(255, 255, 255));
            break;
        }
    }
}

static void draw_door_ornate(int d, int rx, int ry, int rw, int rh, int isLocked, int isCurse, int isCleared) {
    /* Stone frame */
    fill_rect(rx - 1, ry - 1, rw + 2, rh + 2, COL(14, 10, 10));
    fill_rect(rx, ry, rw, rh, COL(74, 64, 60));
    if (d < 2) {
        fill_rect(rx + 4, ry, rw - 8, rh, isCleared ? COL(12, 9, 10) : COL(42, 16, 20));
        if (!isCleared) {
            for (int x = rx + 8; x < rx + rw - 6; x += 6) fill_rect(x, ry, 2, rh, COL(160, 146, 138));
        }
    } else {
        fill_rect(rx, ry + 4, rw, rh - 8, isCleared ? COL(12, 9, 10) : COL(42, 16, 20));
        if (!isCleared) {
            for (int y = ry + 8; y < ry + rh - 6; y += 6) fill_rect(rx, y, rw, 2, COL(160, 146, 138));
        }
    }
    if (isCurse) stroke_rect(rx, ry, rw, rh, C_PURPLE);
    if (isLocked) {
        int lx = rx + rw / 2, ly = ry + rh / 2;
        fill_rect(lx - 5, ly - 3, 10, 8, C_GOLD);
        stroke_rect(lx - 5, ly - 3, 10, 8, COL(34, 20, 10));
        fill_rect(lx - 3, ly - 7, 6, 4, COL(210, 180, 96));
        fill_rect(lx - 1, ly, 2, 3, C_VOID);
    }
}

static void draw_obstacle_shaded(int ox, int oy, int kind) {
    blend_circle(ox, oy + 7, 11, 8, 6, 6, 105);
    if (kind == OBS_ROCK) {
        fill_rect(ox - 11, oy - 10, 22, 20, COL(14, 10, 10));
        fill_rect(ox - 10, oy - 9, 20, 18, COL(86, 78, 74));
        fill_rect(ox - 9, oy - 8, 16, 12, COL(116, 106, 98));
        fill_rect(ox - 8, oy - 8, 10, 5, COL(146, 136, 128));
        draw_line_px(ox - 4, oy - 2, ox + 2, oy + 3, COL(40, 34, 32));
        draw_line_px(ox + 2, oy + 3, ox + 6, oy + 1, COL(40, 34, 32));
        fill_rect(ox - 8, oy + 5, 4, 2, COL(62, 86, 56));
    } else {
        fill_circle(ox, oy, 10, COL(16, 10, 8));
        fill_circle(ox, oy, 9, COL(148, 92, 58));
        fill_circle(ox - 3, oy - 2, 5, COL(188, 124, 82));
        fill_rect(ox - 6, oy - 8, 12, 3, COL(168, 108, 68));
        fill_circle(ox, oy - 5, 4, COL(46, 26, 18));
    }
}

static void draw_pickup_icon(int px0, int py0, int kind) {
    blend_circle(px0, py0 + 6, 6, 8, 6, 6, 85);
    switch (kind) {
        case PK_COIN:
            fill_circle(px0, py0, 6, COL(20, 14, 6));
            fill_circle(px0, py0, 5, C_GOLD);
            fill_circle(px0 - 1, py0 - 1, 2, COL(255, 240, 168));
            fill_rect(px0, py0 - 2, 1, 5, COL(170, 112, 24));
            break;
        case PK_HEART:
            draw_heart_icon(px0, py0, 2, C_RED, COL(60, 20, 24));
            break;
        case PK_SOUL:
            draw_heart_icon(px0, py0, 2, C_SOUL, COL(24, 36, 60));
            break;
        case PK_BOMB:
            fill_circle(px0, py0 + 1, 6, COL(16, 14, 18));
            fill_circle(px0, py0 + 1, 5, COL(48, 52, 62));
            fill_rect(px0 - 3, py0 - 2, 2, 2, COL(142, 154, 172));
            draw_line_px(px0 + 2, py0 - 4, px0 + 5, py0 - 6, C_BONE);
            fill_circle(px0 + 5, py0 - 6, 2, ((int)(g_time * 16) % 2 == 0) ? C_GOLD : C_ORANGE);
            break;
        case PK_KEY:
            fill_circle(px0 - 3, py0, 4, COL(24, 18, 12));
            fill_circle(px0 - 3, py0, 3, C_GOLD);
            fill_circle(px0 - 3, py0, 1, C_VOID);
            fill_rect(px0, py0 - 1, 7, 3, C_GOLD);
            fill_rect(px0 + 4, py0 + 2, 2, 3, C_GOLD);
            break;
        case PK_CARD:
            fill_rect(px0 - 5, py0 - 7, 10, 14, C_VOID);
            fill_rect(px0 - 4, py0 - 6, 8, 12, C_BONE);
            fill_rect(px0 - 3, py0 - 5, 6, 10, COL(136, 64, 124));
            fill_rect(px0 - 1, py0 - 1, 2, 2, C_GOLD);
            break;
        default: /* PK_PILL */
            fill_rect(px0 - 5, py0 - 3, 10, 6, C_VOID);
            fill_rect(px0 - 4, py0 - 2, 4, 4, C_PINK);
            fill_rect(px0, py0 - 2, 4, 4, C_BONE);
            break;
    }
}

static void draw_slot_machine(int mx, int my) {
    blend_circle(mx, my + 16, 16, 8, 6, 6, 110);
    fill_rect(mx - 15, my - 19, 30, 36, C_VOID);
    fill_rect(mx - 14, my - 18, 28, 34, COL(142, 30, 38));
    stroke_rect(mx - 14, my - 18, 28, 34, C_GOLD);
    fill_rect(mx - 10, my - 13, 20, 11, COL(24, 18, 18));
    fill_rect(mx - 9, my - 12, 18, 9, C_BONE);
    draw_text_raw(mx - 8, my - 11, "777", 1, C_RED);
    fill_rect(mx + 14, my - 10, 4, 2, C_GOLD);
    fill_rect(mx + 17, my - 14, 2, 6, C_MUTED);
    fill_circle(mx + 18, my - 15, 2, C_RED);
    fill_rect(mx - 6, my + 6, 12, 4, COL(40, 26, 26));
    draw_text(mx - 6, my + 19, "1$", 1, C_GOLD);
}

static void draw_laser_segment(int ox, int oy, int dirX, int dirY, int sx, int sy, int triple, int isBounce) {
    int minX = ROOM_X + WALL_T + sx;
    int maxX = ROOM_X + ROOM_W - WALL_T + sx;
    int minY = ROOM_Y + WALL_T + sy;
    int maxY = ROOM_Y + ROOM_H - WALL_T + sy;
    int ex = (dirX > 0) ? maxX : (dirX < 0 ? minX : ox);
    int ey = (dirY > 0) ? maxY : (dirY < 0 ? minY : oy);

    int horiz = (dirX != 0);
    int len = horiz ? abs(ex - ox) : abs(ey - oy);
    if (len <= 0) return;

    int xStart = (ox < ex) ? ox : ex;
    int yStart = (oy < ey) ? oy : ey;

    float pulse = 0.5f + 0.5f * sinf(g_time * 44.0f);
    int baseR = (triple ? 10 : 6) - (isBounce ? 2 : 0);
    if (baseR < 4) baseR = 4;
    int glowR = baseR + 9 + (int)(pulse * 3.0f);
    int rubyR = baseR + 3 + (int)(pulse * 2.0f);
    int coreR = (triple ? 4 : 2) + (int)(pulse * 1.5f);
    if (isBounce && coreR > 2) coreR--;

    int gR = isBounce ? 90 : 220, gG = isBounce ? 230 : 28, gB = isBounce ? 110 : 48;
    int mR = isBounce ? 130 : 255, mG = isBounce ? 245 : 56, mB = isBounce ? 130 : 72;

    if (horiz) {
        blend_rect(xStart, oy - glowR, len, glowR * 2, gR, gG, gB, 52);
        blend_rect(xStart, oy - rubyR, len, rubyR * 2, mR, mG, mB, 108);
    } else {
        blend_rect(ox - glowR, yStart, glowR * 2, len, gR, gG, gB, 52);
        blend_rect(ox - rubyR, yStart, rubyR * 2, len, mR, mG, mB, 108);
    }

    int seg = 6;
    for (int d = 0; d < len; d += seg) {
        int sl = (d + seg > len) ? (len - d) : seg;
        float wave = sinf(g_time * 42.0f - (float)d * 0.16f);
        float wave2 = cosf(g_time * 31.0f + (float)d * 0.23f);
        int wob = (int)(wave * 2.0f);
        int wEdge = baseR + (int)(fabsf(wave2) * 3.0f);
        int wMid  = (baseR * 2) / 3 + (int)(pulse * 1.5f);
        int wCore = coreR + ((d / seg) % 2 == 0 ? 1 : 0);
        uint32_t outerCol = isBounce ? (wave > 0.0f ? COL(66, 200, 108) : COL(40, 160, 82))
                                     : (wave > 0.0f ? COL(206, 26, 48) : COL(168, 18, 40));
        uint32_t midCol   = isBounce ? (wave2 > 0.0f ? COL(170, 255, 165) : COL(110, 232, 130))
                                     : (wave2 > 0.0f ? COL(255, 118, 68) : COL(255, 76, 76));
        uint32_t coreCol  = isBounce ? COL(242, 255, 240) : COL(255, 242, 232);

        if (horiz) {
            int segX = ox + dirX * d - (dirX < 0 ? sl : 0);
            fill_rect(segX, oy - wEdge + wob, sl, wEdge * 2, outerCol);
            fill_rect(segX, oy - wMid + wob / 2, sl, wMid * 2, midCol);
            fill_rect(segX, oy - wCore, sl, wCore * 2, coreCol);
        } else {
            int segY = oy + dirY * d - (dirY < 0 ? sl : 0);
            fill_rect(ox - wEdge + wob, segY, wEdge * 2, sl, outerCol);
            fill_rect(ox - wMid + wob / 2, segY, wMid * 2, sl, midCol);
            fill_rect(ox - wCore, segY, wCore * 2, sl, coreCol);
        }
    }

    int arcAmp = baseR + (triple ? 5 : 2);
    for (int d = 4; d < len - 6; d += 8) {
        int offA = (int)(sinf((float)d * 0.14f - g_time * 36.0f) * arcAmp);
        int offB = (int)(sinf((float)d * 0.14f - g_time * 36.0f + PI_F) * arcAmp);
        int ax0 = horiz ? (ox + dirX * d) : (ox + offA);
        int ay0 = horiz ? (oy + offA) : (oy + dirY * d);
        int bx0 = horiz ? (ox + dirX * d) : (ox + offB);
        int by0 = horiz ? (oy + offB) : (oy + dirY * d);
        fill_rect(ax0 - 1, ay0 - 1, 2, 2, triple ? C_GOLD : (isBounce ? C_CYAN : COL(255, 196, 150)));
        fill_rect(bx0 - 1, by0 - 1, 2, 2, isBounce ? C_GREEN : COL(255, 96, 118));
    }

    int mzR = baseR + 5 + (int)(pulse * 3.0f);
    blend_circle(ox, oy, mzR + 6, mR, mG, mB, 95);
    ring_circle(ox, oy, mzR, isBounce ? C_CYAN : (triple ? C_GOLD : COL(255, 130, 96)));
    fill_circle(ox, oy, baseR + 1, isBounce ? C_GREEN : COL(255, 68, 72));
    fill_circle(ox, oy, coreR + 2, COL(255, 246, 238));

    int iR = baseR + 8 + (int)(sinf(g_time * 52.0f) * 3.0f);
    blend_circle(ex, ey, iR + 8, mR, mG, mB, 110);
    fill_circle(ex, ey, iR - 2, isBounce ? COL(66, 210, 112) : COL(235, 52, 58));
    fill_circle(ex, ey, baseR + 1, isBounce ? C_CYAN : COL(255, 168, 92));
    fill_circle(ex, ey, coreR + 2, COL(255, 250, 240));
    for (int k = 0; k < 4; k++) {
        float a = g_time * 18.0f + (float)k * (PI_F * 0.5f);
        int r1 = iR - 1, r2 = iR + 6 + (int)(pulse * 4.0f);
        draw_line_px(ex + (int)(cosf(a) * r1), ey + (int)(sinf(a) * r1),
                     ex + (int)(cosf(a) * r2), ey + (int)(sinf(a) * r2), isBounce ? C_GREEN : C_GOLD);
    }
}

static void draw_crimson_laser(int px0, int py0, int dirX, int dirY, int sx, int sy, int triple) {
    draw_laser_segment(px0 + dirX * 8, py0 + dirY * 6, dirX, dirY, sx, sy, triple, 0);
    if (g_laserHasBounce) {
        draw_laser_segment(g_laserBounceX + sx, g_laserBounceY + sy,
                           g_laserBounceDirX, g_laserBounceDirY, sx, sy, triple, 1);
    }
}

static void draw_familiar(int fx, int fy) {
    float bob = sinf(g_time * 6.5f) * 2.5f;
    int y = fy + (int)bob;
    blend_circle(fx, y, 11, 92, 225, 240, 72);
    fill_circle(fx, y, 6, C_VOID);
    fill_circle(fx, y, 5, COL(82, 198, 226));
    fill_rect(fx - 3, y - 5, 6, 2, C_GOLD);
    fill_circle(fx, y, 2, COL(245, 255, 255));
    fill_rect(fx - 1, y - 7, 2, 2, C_GOLD);
}

static void draw_ambient_motes(int roomType) {
    int cr = 220, cg = 235, cb = 255;
    if (roomType == ROOM_DEVIL)      { cr = 255; cg = 110; cb = 90; }
    else if (roomType == ROOM_ANGEL) { cr = 210; cg = 236; cb = 255; }
    else if (roomType == ROOM_CURSE) { cr = 210; cg = 140; cb = 255; }
    else                             { cr = 255; cg = 214; cb = 156; }
    for (int i = 0; i < 10; i++) {
        float ph = (float)i * 1.9f;
        int mx = ROOM_X + 24 + (int)(fmodf(ph * 73.0f + g_time * (5.0f + (i % 3) * 2.5f), (float)(ROOM_W - 48)));
        int my = ROOM_Y + 24 + (int)(fmodf(ph * 47.0f + sinf(g_time * 1.1f + ph) * 18.0f + 240.0f, (float)(ROOM_H - 48)));
        blend_circle(mx, my, (i % 3 == 0) ? 2 : 1, cr, cg, cb, 70);
    }
}

static void draw_mini_enemy(int x, int y, int kind) {
    uint32_t col = (kind == E_FLY) ? COL(62, 48, 56) : (kind == E_HOPPER) ? COL(188, 108, 80)
        : (kind == E_SPITTER) ? COL(206, 194, 178) : (kind == E_CHARGER) ? COL(168, 42, 52)
        : (kind == E_ORBITER) ? COL(106, 70, 168) : (kind == E_BOSS_GORGOROTH) ? COL(144, 38, 48)
        : (kind == E_BOSS_OSARIO) ? C_BONE : COL(48, 32, 74);
    if (kind == E_FLY) {
        fill_circle(x - 5, y - 2, 3, COL(200, 214, 224));
        fill_circle(x + 5, y - 2, 3, COL(200, 214, 224));
    }
    fill_circle(x, y, 6, COL(14, 10, 12));
    fill_circle(x, y, 5, col);
    if (kind == E_CHARGER || kind == E_BOSS_GORGOROTH) {
        draw_line_px(x - 5, y - 3, x - 7, y - 6, C_BONE);
        draw_line_px(x + 5, y - 3, x + 7, y - 6, C_BONE);
    } else if (kind == E_BOSS_OSARIO) {
        fill_rect(x - 5, y - 6, 10, 3, C_GOLD);
    }
    uint32_t eye = (kind == E_FLY) ? C_RED : (kind == E_BOSS_ESPECTRO) ? C_CYAN : C_GOLD;
    fill_rect(x - 3, y - 1, 2, 2, eye);
    fill_rect(x + 1, y - 1, 2, 2, eye);
}

static void draw_portrait(int x, int y, int who, int sub) {
    fill_rect(x, y, 30, 30, COL(20, 14, 18));
    stroke_rect(x, y, 30, 30, g_dlgCol);
    int cx = x + 15, cy = y + 16;
    if (who == 0) {
        draw_player_sprite(cx, cy + 2, sub % 3, 0, 0, 0, 0, 0.0f);
    } else if (who == 1) {
        draw_mini_enemy(cx, cy, E_BOSS_GORGOROTH + (sub % 3));
    } else if (who == 2) {
        fill_circle(cx, cy, 9, COL(152, 32, 42));
        draw_line_px(cx - 7, cy - 5, cx - 10, cy - 11, C_BONE);
        draw_line_px(cx + 7, cy - 5, cx + 10, cy - 11, C_BONE);
        fill_rect(cx - 4, cy - 2, 3, 2, C_GOLD);
        fill_rect(cx + 1, cy - 2, 3, 2, C_GOLD);
        fill_rect(cx - 3, cy + 3, 6, 2, C_VOID);
    } else {
        fill_rect(cx - 6, cy - 11, 12, 2, C_GOLD);
        fill_circle(cx, cy, 9, COL(188, 212, 240));
        fill_circle(cx, cy + 1, 6, C_BONE);
        fill_rect(cx - 4, cy - 1, 2, 2, C_SOUL);
        fill_rect(cx + 2, cy - 1, 2, 2, C_SOUL);
    }
}

static void render_menu(void) {
    /* 1. Full 480x272 copyright-free hooded lantern-keeper backdrop */
    blit_menu_bg();

    /* 2. Animated lantern glow, clasp shimmer, and distant candle halos */
    float pulse = 0.5f + 0.5f * sinf(g_time * 3.1f);
    blend_circle(401, 227, 46 + (int)(pulse * 10.0f), 88, 224, 240, 26 + (int)(pulse * 18.0f));
    blend_circle(401, 227, 22 + (int)(pulse * 4.0f), 150, 246, 255, 42 + (int)(pulse * 22.0f));
    blend_circle(412, 151, 8, 92, 225, 230, 38 + (int)(pulse * 24.0f));
    blend_circle(182, 139, 14 + (int)(sinf(g_time * 8.0f) * 2.0f), 255, 175, 80, 24);
    blend_circle(282, 136, 12 + (int)(cosf(g_time * 9.0f) * 2.0f), 255, 175, 80, 24);

    /* 3. Floating glowing dust motes */
    for (int i = 0; i < 14; i++) {
        float ph = (float)i * 1.37f;
        int dx = (i < 8)
            ? (308 + (int)(fmodf(ph * 53.0f + sinf(g_time * 0.9f + ph) * 18.0f + 160.0f, 156.0f)))
            : (140 + (int)(fmodf(ph * 67.0f + sinf(g_time * 0.7f + ph) * 22.0f + 220.0f, 220.0f)));
        int dy = 268 - (int)(fmodf(g_time * (10.0f + (i % 4) * 4.0f) + ph * 41.0f, 256.0f));
        if (i < 8) blend_circle(dx, dy, (i % 2 == 0) ? 2 : 1, 108, 235, 248, 120);
        else       blend_circle(dx, dy, 1, 255, 198, 122, 85);
    }

    /* 4. MiSide-inspired subtle left dark scrim so typography pops sharply */
    blend_rect(0, 0, 266, SCREEN_H, 10, 12, 18, 128);
    fill_rect(22, 22, 3, 52, C_CYAN);

    /* 5. Left-aligned crisp title block */
    draw_text(32, 18, "CRIPTA DE", 2, C_BONE);
    draw_text(31, 38, "LAGRIMAS", 3, C_CYAN);
    fill_rect(32, 64, 192, 1, COL(82, 118, 134));
    draw_text(32, 69, "EDICION PPSSPP v5.0", 1, C_MUTED);

    /* 6. Vertical selectable MiSide-style menu (5 items) */
    char charItem[40];
    snprintf(charItem, sizeof(charItem), "PERSONAJE: < %s >", CHARS[g_charIdx].name);
    const char *diffItem = g_difficulty ? "DIFICULTAD: < DIFICIL >" : "DIFICULTAD: < NORMAL >";
    const char *items[5] = { "JUGAR", charItem, diffItem, "BESTIARIO Y LOGROS", "AJUSTES" };

    for (int i = 0; i < 5; i++) {
        int y = 84 + i * 20;
        int sel = (i == g_menuCursor);
        if (sel) {
            blend_rect(24, y - 3, 226, 16, 42, 118, 138, 160);
            fill_rect(24, y - 3, 4, 16, C_CYAN);
            fill_rect(28, y + 12, 222, 1, C_CYAN);
            draw_text(34, y + 1, ">", 1, C_GOLD);
            draw_text(44, y + 1, items[i], 1, COL(250, 252, 255));
        } else {
            blend_rect(24, y - 3, 226, 16, 18, 22, 30, 88);
            draw_text(40, y + 1, items[i], 1, C_MUTED);
        }
    }

    /* 7. Compact selected-character preview card + quote */
    blend_rect(24, 190, 226, 52, 16, 20, 28, 182);
    stroke_rect(24, 190, 226, 52, COL(68, 92, 108));
    draw_player_sprite(48, 218, g_charIdx, 0, 0, 0, 0, 0.0f);
    draw_text(72, 196, CHARS[g_charIdx].tag, 1, C_GOLD);
    char stats[40];
    snprintf(stats, sizeof(stats), "HP:%d DANO:%.1f B:%d K:%d", CHARS[g_charIdx].maxHp / 2, CHARS[g_charIdx].dmg, CHARS[g_charIdx].bombs, CHARS[g_charIdx].keys);
    draw_text(72, 208, stats, 1, C_BONE);
    char act[40];
    snprintf(act, sizeof(act), "ACTIVO: %s", CHARS[g_charIdx].activeName);
    draw_text(72, 219, act, 1, C_ORANGE);
    draw_text(72, 230, CHAR_QUOTES[g_charIdx], 1, C_CYAN);

    /* 8. Footer record, seed/fps badge & controls */
    char rec[48];
    snprintf(rec, sizeof(rec), "REC:%d P:%d  %dFPS", g_save.bestScore, g_save.bestFloor, g_fps30 ? 30 : 60);
    draw_text(24, 248, rec, 1, C_BONE);
    char sd[40];
    if (g_seedPreset == 0) snprintf(sd, sizeof(sd), "SEED: ALEATORIA");
    else snprintf(sd, sizeof(sd), "SEED: #%u", (unsigned)SEED_PRESETS[g_seedPreset]);
    draw_text(24, 260, sd, 1, C_MUTED);
}

static void render_settings(void) {
    blit_menu_bg();
    float pulse = 0.5f + 0.5f * sinf(g_time * 3.1f);
    blend_circle(401, 227, 46 + (int)(pulse * 10.0f), 88, 224, 240, 26 + (int)(pulse * 18.0f));
    blend_rect(0, 0, 270, SCREEN_H, 10, 12, 18, 165);
    fill_rect(22, 22, 3, 28, C_GOLD);
    draw_text(32, 26, "AJUSTES", 2, C_GOLD);
    fill_rect(32, 50, 192, 1, COL(92, 118, 134));

    char sBgm[36], sSfx[36], sFps[36], sSeed[36];
    snprintf(sBgm, sizeof(sBgm), "MUSICA: < %d%% >", (int)g_bgmVol);
    snprintf(sSfx, sizeof(sSfx), "EFECTOS: < %d%% >", (int)g_sfxVol);
    snprintf(sFps, sizeof(sFps), "FPS MAX: < %d >", g_fps30 ? 30 : 60);
    if (g_seedPreset == 0) snprintf(sSeed, sizeof(sSeed), "SEED: < ALEATORIA >");
    else snprintf(sSeed, sizeof(sSeed), "SEED: < #%u >", (unsigned)SEED_PRESETS[g_seedPreset]);
    const char *items[5] = { sBgm, sSfx, sFps, sSeed, "VOLVER" };

    for (int i = 0; i < 5; i++) {
        int y = 74 + i * 26;
        int sel = (i == g_settingsCursor);
        blend_rect(24, y - 4, 226, 20, sel ? 42 : 18, sel ? 118 : 22, sel ? 138 : 30, sel ? 165 : 95);
        if (sel) { fill_rect(24, y - 4, 4, 20, C_GOLD); fill_rect(28, y + 15, 222, 1, C_GOLD); draw_text(34, y + 2, ">", 1, C_GOLD); }
        draw_text(sel ? 44 : 40, y + 2, items[i], 1, sel ? COL(250, 252, 255) : C_MUTED);
    }

    draw_text(24, 218, "IZQ/DER: CAMBIAR", 1, C_CYAN);
    draw_text(24, 232, "L: SILENCIAR TODO", 1, C_MUTED);
    draw_text(24, 246, "O / START: VOLVER", 1, C_BONE);
}

static void render_bestiary(void) {
    clear_screen(C_VOID);
    stroke_rect(10, 8, SCREEN_W - 20, SCREEN_H - 16, C_GOLD);
    draw_text_center(16, "BESTIARIO Y LOGROS", 2, C_GOLD);
    draw_text(22, 42, "ENEMIGOS:", 1, C_CYAN);
    for (int i = 0; i < 8; i++) {
        int y = 58 + i * 21, k = g_save.kills[i];
        draw_mini_enemy(30, y + 4, i);
        char l[48]; snprintf(l, sizeof(l), "%s: %d", k > 0 ? ENEMY_NAMES[i] : "???", k);
        draw_text(44, y, l, 1, k > 0 ? C_BONE : C_MUTED);
    }
    draw_text(230, 42, "LOGROS (8):", 1, C_GOLD);
    for (int i = 0; i < ACH_COUNT; i++) {
        int y = 58 + i * 22, done = (g_save.achMask & (1u << i)) != 0;
        draw_text(230, y, done ? "[OK]" : "[  ]", 1, done ? C_GREEN : C_MUTED);
        draw_text(260, y, ACH_NAMES[i], 1, done ? C_BONE : C_MUTED);
        draw_text(260, y + 9, ACH_DESCS[i], 1, C_MUTED);
    }
    draw_text_center(244, "O / SELECT / START: VOLVER", 1, C_CYAN);
}

static void render_play(void) {
    clear_screen(COL(10, 8, 9));
    Room *rm = &g_rooms[g_curRoom];
    int sx = (g_shake > 0) ? (int)(sinf(g_time * 90.0f) * g_shake) : 0;
    int sy = (g_shake > 0) ? (int)(cosf(g_time * 75.0f) * g_shake) : 0;
    if (g_transTimer > 0.0f) {
        float t = g_transTimer / 0.22f;
        sx += (int)(g_transDirX * t * 34.0f);
        sy += (int)(g_transDirY * t * 24.0f);
    }

    int bi = (g_floor - 1) % 3;
    int palKey = (rm->type == ROOM_DEVIL) ? 3
        : (rm->type == ROOM_ANGEL) ? 4
        : (rm->type == ROOM_CURSE) ? 5
        : bi;

    /* Painted 432x222 dungeon stone room tinted per biome/special room */
    blit_dungeon_bg(ROOM_X + sx, ROOM_Y + sy, palKey);
    stroke_rect(ROOM_X + sx - 1, ROOM_Y + sy - 1, ROOM_W + 2, ROOM_H + 2, COL(46, 36, 32));

    /* Subtle flickering warm corner torch glows + sconces */
    int flk = (int)(sinf(g_time * 14.0f) * 3.0f);
    int trR = 36 + flk;
    int txs[4] = {ROOM_X + 14 + sx, ROOM_X + ROOM_W - 14 + sx, ROOM_X + 14 + sx, ROOM_X + ROOM_W - 14 + sx};
    int tys[4] = {ROOM_Y + 14 + sy, ROOM_Y + 14 + sy, ROOM_Y + ROOM_H - 14 + sy, ROOM_Y + ROOM_H - 14 + sy};
    int tcR = (rm->type == ROOM_ANGEL) ? 140 : (rm->type == ROOM_CURSE) ? 190 : 255;
    int tcG = (rm->type == ROOM_ANGEL) ? 210 : (rm->type == ROOM_CURSE) ? 110 : 165;
    int tcB = (rm->type == ROOM_ANGEL) ? 255 : (rm->type == ROOM_CURSE) ? 255 : 65;
    for (int i = 0; i < 4; i++) {
        blend_circle(txs[i], tys[i], trR, tcR, tcG, tcB, 34);
        fill_circle(txs[i], tys[i], 4, COL(255, 198, 92));
        fill_circle(txs[i], tys[i] - 1, 2, COL(255, 248, 210));
    }

    /* Persistent ground decals */
    for (int i = 0; i < rm->decalCount; i++) {
        if (rm->decals[i].active) {
            uint32_t dc = rm->decals[i].col;
            blend_circle(rm->decals[i].x + sx, rm->decals[i].y + sy, rm->decals[i].r,
                (int)(dc & 0xFFu), (int)((dc >> 8) & 0xFFu), (int)((dc >> 16) & 0xFFu), 130);
        }
    }

    int cx = ROOM_X + ROOM_W / 2 + sx, cy = ROOM_Y + ROOM_H / 2 + sy;

    /* Ornate Doors + padlocks + curse spikes + secret cracks */
    for (int d = 0; d < 4; d++) {
        int rx = (d < 2) ? cx - 18 : (d == 2 ? ROOM_X + sx : ROOM_X + ROOM_W - WALL_T + sx);
        int ry = (d >= 2) ? cy - 18 : (d == 0 ? ROOM_Y + sy : ROOM_Y + ROOM_H - WALL_T + sy);
        int rw = (d < 2) ? 36 : WALL_T, rh = (d < 2) ? WALL_T : 36;
        if (rm->doors[d]) {
            draw_door_ornate(d, rx, ry, rw, rh, rm->doorLocked[d], rm->type == ROOM_CURSE, rm->cleared);
        } else if (rm->secretCrack[d]) {
            int scx = rx + rw / 2, scy = ry + rh / 2;
            blend_circle(scx, scy, 12, 92, 225, 230, 50);
            draw_line_px(scx - 5, scy - 5, scx, scy, C_CYAN);
            draw_line_px(scx, scy, scx + 4, scy + 5, C_CYAN);
            draw_line_px(scx, scy, scx - 4, scy + 4, C_CYAN);
        }
    }

    /* Devil / Angel Pact portal */
    if (rm->pactPortal > 0) {
        uint32_t pcol = (rm->pactPortal == 1) ? C_RED : C_SOUL;
        blend_circle(cx, ROOM_Y + WALL_T + 4, 30, rm->pactPortal == 1 ? 220 : 120, rm->pactPortal == 1 ? 40 : 180, rm->pactPortal == 1 ? 60 : 255, 88);
        fill_rect(cx - 17, ROOM_Y, 34, WALL_T + 5, pcol);
        fill_rect(cx - 12, ROOM_Y + 3, 24, WALL_T - 1, COL(12, 8, 12));
        fill_circle(cx, ROOM_Y + WALL_T / 2 + 1, 5 + (int)(sinf(g_time * 8.0f) * 2.0f), pcol);
    }

    /* Floor hazards */
    for (int i = 0; i < MAX_HAZARDS; i++) {
        Hazard *h = &g_hazards[i]; if (!h->active) continue;
        float prog = 1.0f - (h->timer / h->maxTimer);
        uint32_t hc = h->col;
        ring_circle((int)h->x + sx, (int)h->y + sy, (int)h->r, hc);
        blend_circle((int)h->x + sx, (int)h->y + sy, (int)(h->r * prog * 0.85f),
            (int)(hc & 0xFFu), (int)((hc >> 8) & 0xFFu), (int)((hc >> 16) & 0xFFu), 110);
    }

    /* Shaded obstacles */
    for (int i = 0; i < rm->obsCount; i++) {
        Obstacle *o = &rm->obs[i]; if (!o->active) continue;
        draw_obstacle_shaded((int)o->x + sx, (int)o->y + sy, o->kind);
    }

    /* Slot Machine in Shop */
    if (rm->hasSlotMachine) draw_slot_machine(cx + 102, cy);

    /* Challenge chest trigger */
    if (rm->type == ROOM_CHALLENGE && rm->challengeState == 0) {
        blend_circle(cx, cy, 20, 255, 160, 60, 60);
        fill_rect(cx - 14, cy - 10, 28, 20, COL(138, 72, 28));
        stroke_rect(cx - 14, cy - 10, 28, 20, C_GOLD);
        fill_rect(cx - 14, cy - 2, 28, 2, C_VOID);
        fill_rect(cx - 3, cy - 4, 6, 6, C_GOLD);
        draw_text_center(cy + 14, "RETO", 1, C_ORANGE);
    }

    /* Relic Pedestals */
    for (int i = 0; i < 2; i++) {
        Pedestal *pd = &rm->peds[i]; if (!pd->active) continue;
        int px0 = (int)pd->x + sx, py0 = (int)pd->y + sy;
        int floatY = (int)(sinf(g_time * 4.0f + i) * 2.5f);
        uint32_t rc = RELIC_COLS[pd->relic];
        blend_circle(px0, py0 - 11 + floatY, 15, (int)(rc & 0xFFu), (int)((rc >> 8) & 0xFFu), (int)((rc >> 16) & 0xFFu), 72);
        fill_rect(px0 - 13, py0 - 2, 26, 12, C_VOID);
        fill_rect(px0 - 12, py0 - 1, 24, 10, COL(116, 104, 96));
        fill_rect(px0 - 10, py0, 20, 3, COL(156, 142, 132));
        fill_circle(px0, py0 - 11 + floatY, 8, C_VOID);
        fill_circle(px0, py0 - 11 + floatY, 7, rc);
        fill_circle(px0 - 2, py0 - 13 + floatY, 2, COL(255, 255, 255));
        if (pd->costHeart > 0) draw_text(px0 - 9, py0 + 13, "1HP", 1, C_RED);
        else if (pd->price > 0) { char pr[10]; snprintf(pr, sizeof(pr), "%d$", pd->price); draw_text(px0 - 9, py0 + 13, pr, 1, C_GOLD); }
    }

    /* Icon Pickups */
    for (int i = 0; i < rm->pickupCount; i++) {
        Pickup *pk = &rm->pickups[i]; if (!pk->active) continue;
        int px0 = (int)pk->x + sx, py0 = (int)pk->y + sy + (int)(sinf(pk->bob) * 2.2f);
        draw_pickup_icon(px0, py0, pk->kind);
        if (pk->price > 0) { char pr[10]; snprintf(pr, sizeof(pr), "%d$", pk->price); draw_text(px0 - 6, py0 + 10, pr, 1, C_GOLD); }
    }

    /* Trapdoor */
    if (rm->hasTrapdoor) {
        blend_circle(cx, cy - 10, 24, 92, 225, 230, 56);
        fill_rect(cx - 17, cy - 27, 34, 34, C_VOID);
        fill_rect(cx - 16, cy - 26, 32, 32, C_CYAN);
        fill_rect(cx - 12, cy - 22, 24, 24, COL(8, 5, 6));
        fill_rect(cx - 9, cy - 17, 18, 3, COL(148, 104, 62));
        fill_rect(cx - 9, cy - 10, 18, 3, COL(120, 82, 48));
        fill_rect(cx - 9, cy - 3,  18, 3, COL(86, 56, 32));
    }

    /* Active bombs */
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!g_bombsList[i].active) continue;
        int bx = (int)g_bombsList[i].x + sx, by = (int)g_bombsList[i].y + sy;
        blend_circle(bx, by, 68, 255, 90, 36, 26);
        ring_circle(bx, by, 68, COL(255, 110, 44));
        int hot = (g_bombsList[i].fuse < 0.5f && ((int)(g_time * 20) % 2 == 0));
        fill_circle(bx, by, 9, C_VOID);
        fill_circle(bx, by, 8, hot ? C_RED : COL(48, 52, 62));
        fill_rect(bx - 4, by - 4, 3, 2, COL(170, 182, 200));
        fill_circle(bx + 5, by - 7, 3, C_GOLD);
    }

    /* Enemies & Bosses */
    for (int e = 0; e < rm->enemyCount; e++) {
        Enemy *en = &rm->enemies[e]; if (!en->active) continue;
        int ex = (int)en->x + sx, ey = (int)en->y + sy;
        draw_enemy_sprite(en, ex, ey);
        if (en->isBoss) {
            int bw = 176, bx = (SCREEN_W - bw) / 2;
            fill_rect(bx - 1, 17, bw + 2, 10, C_VOID);
            fill_rect(bx, 18, bw, 8, COL(45, 18, 22));
            int fw = (int)(bw * (en->hp / en->maxHp)); if (fw < 0) fw = 0;
            fill_rect(bx, 18, fw, 8, en->phase2 ? C_ORANGE : C_RED);
            fill_rect(bx, 18, fw, 2, COL(255, 198, 180));
            fill_rect(bx + bw / 2, 17, 2, 10, C_GOLD);
            char bt[48]; snprintf(bt, sizeof(bt), "%s%s", ENEMY_NAMES[en->kind], en->phase2 ? " [FASE 2]" : "");
            draw_text_center(7, bt, 1, en->phase2 ? C_ORANGE : C_BONE);
        }
    }

    /* Continuous Crimson Plasma Laser */
    if (g_laserActive) {
        draw_crimson_laser((int)g_px + sx, (int)g_py + sy, g_laserDirX, g_laserDirY, sx, sy, g_hasRelic[REL_TRIPLE]);
    }

    /* Player Auras + Orbitals */
    if (g_hasRelic[REL_ORBITAL]) {
        int ox0 = (int)(g_px + cosf(g_orbAngle) * 28.0f) + sx;
        int oy0 = (int)(g_py + sinf(g_orbAngle) * 28.0f) + sy;
        blend_circle(ox0, oy0, 9, 220, 240, 255, 70);
        fill_circle(ox0, oy0, 6, C_VOID);
        fill_circle(ox0, oy0, 5, C_BONE);
    }
    if (g_shieldTimer > 0.0f) {
        blend_circle((int)g_px + sx, (int)g_py + sy, 20, 121, 168, 248, 52);
        ring_circle((int)g_px + sx, (int)g_py + sy, 18, C_SOUL);
    }
    if (g_bookActiveRoom) {
        blend_circle((int)g_px + sx, (int)g_py + sy, 18, 217, 56, 72, 42);
        ring_circle((int)g_px + sx, (int)g_py + sy, 15, C_RED);
    }

    /* Shaded player sprite + Farolito familiar */
    if (g_hasFamiliar) draw_familiar((int)g_famX + sx, (int)g_famY + sy);
    int moving = (fabsf(g_pvx) > 0.1f || fabsf(g_pvy) > 0.1f);
    int shooting = (g_shootCd > 0.0f || g_laserActive);
    draw_player_sprite((int)g_px + sx, (int)g_py + sy, g_charIdx, g_lookX, g_lookY, moving, shooting, g_invuln);

    /* Shaded Tears with inner specular highlight */
    for (int i = 0; i < MAX_TEARS; i++) {
        if (!g_tears[i].active) continue;
        int tx = (int)g_tears[i].x + sx, ty = (int)g_tears[i].y + sy, tr = g_tears[i].r;
        fill_circle(tx, ty, tr + 1, COL(12, 10, 14));
        fill_circle(tx, ty, tr, g_tears[i].col);
        if (tr >= 3) fill_rect(tx - 1, ty - 2, 2, 1, COL(255, 255, 255));
    }

    for (int i = 0; i < MAX_PARTICLES; i++) if (g_parts[i].active) fill_rect((int)g_parts[i].x + sx - 1, (int)g_parts[i].y + sy - 1, 3, 3, g_parts[i].col);
    draw_ambient_motes(rm->type);
    for (int i = 0; i < MAX_FTEXTS; i++) if (g_ftexts[i].active) draw_text((int)g_ftexts[i].x + sx - 10, (int)g_ftexts[i].y + sy, g_ftexts[i].text, 1, g_ftexts[i].col);

    /* Top HUD strip */
    fill_rect(0, 0, SCREEN_W, 36, COL(14, 10, 11));
    fill_rect(0, 35, SCREEN_W, 1, COL(58, 46, 42));

    for (int i = 0; i < g_maxHp / 2; i++) {
        int mode = (g_hp >= (i + 1) * 2) ? 2 : (g_hp == i * 2 + 1 ? 1 : 0);
        draw_heart_icon(22 + i * 12, 12, mode, C_RED, COL(54, 34, 34));
    }
    for (int i = 0; i < g_soulHp / 2; i++) {
        draw_heart_icon(22 + (g_maxHp / 2 + i) * 12, 12, 2, C_SOUL, COL(24, 36, 58));
    }

    char hud[64];
    snprintf(hud, sizeof(hud), "$:%d B:%d K:%d P%d %d", g_coins, g_bombs, g_keys, g_floor, g_score);
    draw_text(16, 23, hud, 1, C_BONE);

    /* Active item charge bar */
    char actLbl[32];
    snprintf(actLbl, sizeof(actLbl), "L:%s", CHARS[g_charIdx].activeName);
    draw_text(162, 23, actLbl, 1, g_activeCharge >= g_activeMax ? C_GOLD : C_MUTED);
    for (int i = 0; i < g_activeMax; i++) {
        fill_rect(256 + i * 11, 23, 8, 7, (i < g_activeCharge) ? C_CYAN : COL(48, 38, 32));
        stroke_rect(256 + i * 11, 23, 8, 7, COL(18, 12, 12));
    }

    if (g_heldCard != CARD_NONE) {
        char cd[32]; snprintf(cd, sizeof(cd), "SEL:%s", CARD_NAMES[g_heldCard]);
        draw_text(18, 262, cd, 1, C_PINK);
    }

    /* Minimap top-right */
    blend_rect(404, 4, 70, 29, 20, 14, 16, 190);
    stroke_rect(404, 4, 70, 29, COL(74, 58, 52));
    for (int i = 0; i < g_roomCount; i++) {
        Room *mr = &g_rooms[i];
        if ((mr->type == ROOM_SECRET && !mr->visited) || mr->type == ROOM_DEVIL || mr->type == ROOM_ANGEL) continue;
        int mx = 420 + mr->gx * 10, my = 15 + mr->gy * 6;
        uint32_t mc = (i == g_curRoom) ? C_CYAN : (mr->type == ROOM_BOSS) ? C_RED : (mr->type == ROOM_TREASURE) ? C_GOLD
            : (mr->type == ROOM_SHOP) ? C_GREEN : (mr->type == ROOM_CURSE) ? C_PURPLE
            : (mr->type == ROOM_CHALLENGE) ? C_ORANGE : (mr->visited ? COL(156, 136, 124) : COL(70, 56, 48));
        fill_rect(mx, my, 8, 4, mc);
    }

    if (g_bannerTimer > 0.0f) {
        blend_rect(96, 46, 288, 34, 22, 16, 18, 228);
        stroke_rect(96, 46, 288, 34, g_bannerCol);
        draw_text_center(52, g_bannerText, 1, g_bannerCol);
        if (g_bannerSub[0]) draw_text_center(66, g_bannerSub, 1, C_BONE);
    }

    /* Character / Boss / Pact portrait dialogue card */
    if (g_dlgTimer > 0.0f && g_state == STATE_PLAY) {
        blend_rect(86, 222, 308, 38, 16, 12, 16, 224);
        stroke_rect(86, 222, 308, 38, g_dlgCol);
        draw_portrait(90, 226, g_dlgWho, g_dlgSub);
        draw_text(126, 229, g_dlgSpeaker, 1, g_dlgCol);
        draw_text(126, 242, g_dlgLine, 1, C_BONE);
    }

    /* Smooth room transition fade & bomb/boss screen flash */
    if (g_transTimer > 0.0f) {
        int a = (int)((g_transTimer / 0.22f) * 140.0f);
        blend_rect(ROOM_X, ROOM_Y, ROOM_W, ROOM_H, 8, 6, 10, a);
    }
    if (g_flashAlpha > 0.0f) {
        int fa = (int)(g_flashAlpha * 160.0f);
        if (fa > 180) fa = 180;
        blend_rect(0, 0, SCREEN_W, SCREEN_H,
            (int)(g_flashCol & 0xFFu), (int)((g_flashCol >> 8) & 0xFFu), (int)((g_flashCol >> 16) & 0xFFu), fa);
    }

    /* Trapdoor closing ring drop animation */
    if (g_dropTimer > 0.0f) {
        float p = 1.0f - (g_dropTimer / 0.55f);
        int hole = (int)((1.0f - p) * 140.0f);
        blend_rect(0, 0, SCREEN_W, SCREEN_H, 4, 4, 8, (int)(p * 235.0f));
        ring_circle(cx, cy - 10, hole > 8 ? hole : 8, C_CYAN);
        draw_text_center(SCREEN_H / 2 - 4, "BAJANDO...", 2, C_CYAN);
    }

    if (g_state == STATE_PAUSE) {
        blend_rect(0, 0, SCREEN_W, SCREEN_H, 8, 6, 10, 145);
        blend_rect(96, 56, 288, 162, 24, 18, 20, 236);
        stroke_rect(96, 56, 288, 162, C_GOLD);
        draw_text_center(68, "PAUSA", 2, C_GOLD);
        char st[64];
        snprintf(st, sizeof(st), "DANO:%.1f VEL:%.1f %s", effective_dmg(), g_speed, g_difficulty ? "DIFICIL" : "NORMAL");
        draw_text_center(96, st, 1, C_BONE);
        int rx = 112, ry = 114;
        for (int i = 0; i < REL_COUNT; i++) {
            if (g_hasRelic[i]) { draw_text(rx, ry, RELIC_NAMES[i], 1, RELIC_COLS[i]); ry += 11; if (ry > 162) { ry = 114; rx += 132; } }
        }
        draw_text_center(178, "L: AUDIO ON/OFF", 1, C_MUTED);
        draw_text_center(194, "START/X: SEGUIR  |  SELECT: MENU", 1, C_CYAN);
    } else if (g_state == STATE_GAMEOVER) {
        blend_rect(0, 0, SCREEN_W, SCREEN_H, 18, 6, 8, 155);
        blend_rect(96, 66, 288, 140, 24, 16, 18, 238);
        stroke_rect(96, 66, 288, 140, C_RED);
        draw_text_center(82, "HAS CAIDO", 2, C_RED);
        char st[64];
        snprintf(st, sizeof(st), "PISO: %d   ENEMIGOS: %d", g_floor, g_runKills);
        draw_text_center(116, st, 1, C_BONE);
        snprintf(st, sizeof(st), "PUNTOS: %d   RECORD: %d", g_score, g_save.bestScore);
        draw_text_center(132, st, 1, g_newRecord ? C_GOLD : C_MUTED);
        if (g_newRecord) draw_text_center(148, "!NUEVO RECORD!", 1, C_GOLD);
        draw_text_center(176, "START/X: REINTENTAR  |  SELECT: MENU", 1, C_CYAN);
    } else if (g_state == STATE_VICTORY) {
        blend_rect(0, 0, SCREEN_W, SCREEN_H, 12, 16, 26, 185);
        blend_rect(76, 46, 328, 180, 20, 20, 30, 242);
        stroke_rect(76, 46, 328, 180, C_GOLD);
        draw_text_center(62, "!VICTORIA!", 2, C_GOLD);
        draw_text_center(88, "CRIPTA DE LAGRIMAS SUPERADA", 1, C_CYAN);
        char st[64];
        snprintf(st, sizeof(st), "PUNTOS: %d   ENEMIGOS: %d", g_score, g_runKills);
        draw_text_center(112, st, 1, C_BONE);
        snprintf(st, sizeof(st), "MODO:%s  SEED:#%u", g_difficulty ? "DIFICIL" : "NORMAL", (unsigned)g_activeSeed);
        draw_text_center(128, st, 1, C_MUTED);
        draw_text_center(152, "GRACIAS POR JUGAR!", 1, C_GREEN);
        draw_text_center(182, "X / START: MODO INFINITO (PISO 4+)", 1, C_GOLD);
        draw_text_center(200, "SELECT: VOLVER AL MENU", 1, C_CYAN);
    }
}

int main(void) {
    setup_callbacks();
    psp_audio_init();
    load_data();

    g_fb0 = (uint32_t *)0x44000000u;
    g_fb1 = (uint32_t *)(0x44000000u + FRAME_SIZE);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    sceDisplaySetMode(0, SCREEN_W, SCREEN_H);
    sceDisplaySetFrameBuf(g_fb0, BUF_STRIDE, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);

    SceCtrlData pad;
    while (g_running) {
        sceCtrlReadBufferPositive(&pad, 1);
        uint32_t pressed = pad.Buttons & ~g_prevBtn;
        g_prevBtn = pad.Buttons;

        g_frameCount++;
        switch (g_state) {
            case STATE_MENU:
                g_bgmMode = BGM_MENU;
                g_time += g_fps30 ? (2.0f / 60.0f) : (1.0f / 60.0f);
                if (pressed & PSP_CTRL_UP)    { g_menuCursor = (g_menuCursor + 4) % 5; sfx_trigger(SFX_UI); }
                if (pressed & PSP_CTRL_DOWN)  { g_menuCursor = (g_menuCursor + 1) % 5; sfx_trigger(SFX_UI); }
                if (pressed & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                    int dir = (pressed & PSP_CTRL_RIGHT) ? 1 : -1;
                    if (g_menuCursor == 2) g_difficulty ^= 1;
                    else g_charIdx = (g_charIdx + dir + 3) % 3;
                    sfx_trigger(SFX_UI);
                }
                if (pressed & PSP_CTRL_LTRIGGER) { g_audioMuted = !g_audioMuted; sfx_trigger(SFX_UI); }
                if (pressed & PSP_CTRL_SELECT) { g_state = STATE_BESTIARY; sfx_trigger(SFX_UI); }
                if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) {
                    if (g_menuCursor == 0) start_game();
                    else if (g_menuCursor == 1) { g_charIdx = (g_charIdx + 1) % 3; sfx_trigger(SFX_UI); }
                    else if (g_menuCursor == 2) { g_difficulty ^= 1; sfx_trigger(SFX_UI); }
                    else if (g_menuCursor == 3) { g_state = STATE_BESTIARY; sfx_trigger(SFX_UI); }
                    else { g_state = STATE_SETTINGS; g_settingsCursor = 0; sfx_trigger(SFX_UI); }
                }
                render_menu();
                break;
            case STATE_SETTINGS:
                g_bgmMode = BGM_MENU;
                g_time += g_fps30 ? (2.0f / 60.0f) : (1.0f / 60.0f);
                if (pressed & PSP_CTRL_UP)    { g_settingsCursor = (g_settingsCursor + 4) % 5; sfx_trigger(SFX_UI); }
                if (pressed & PSP_CTRL_DOWN)  { g_settingsCursor = (g_settingsCursor + 1) % 5; sfx_trigger(SFX_UI); }
                if (pressed & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                    int d = (pressed & PSP_CTRL_RIGHT) ? 1 : -1;
                    if (g_settingsCursor == 0) { int v = (int)g_bgmVol + d * 25; g_bgmVol = v < 0 ? 0 : (v > 100 ? 100 : v); }
                    else if (g_settingsCursor == 1) { int v = (int)g_sfxVol + d * 25; g_sfxVol = v < 0 ? 0 : (v > 100 ? 100 : v); }
                    else if (g_settingsCursor == 2) g_fps30 ^= 1;
                    else if (g_settingsCursor == 3) g_seedPreset = (g_seedPreset + d + 6) % 6;
                    sfx_trigger(SFX_UI);
                }
                if (pressed & PSP_CTRL_LTRIGGER) { g_audioMuted = !g_audioMuted; sfx_trigger(SFX_UI); }
                if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                if ((pressed & PSP_CTRL_CROSS) && g_settingsCursor == 4) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                render_settings();
                break;
            case STATE_BESTIARY:
                g_bgmMode = BGM_MENU;
                g_time += g_fps30 ? (2.0f / 60.0f) : (1.0f / 60.0f);
                if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_SELECT | PSP_CTRL_START)) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                render_bestiary();
                break;
            case STATE_PLAY:
                update_play(&pad, pressed);
                if (g_fps30 && g_state == STATE_PLAY) update_play(&pad, 0);
                render_play();
                break;
            case STATE_PAUSE:
                if (pressed & PSP_CTRL_LTRIGGER) g_audioMuted = !g_audioMuted;
                if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) { g_state = STATE_PLAY; sfx_trigger(SFX_UI); }
                if (pressed & PSP_CTRL_SELECT) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                render_play();
                break;
            case STATE_GAMEOVER:
                if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) start_game();
                if (pressed & PSP_CTRL_SELECT) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                render_play();
                break;
            case STATE_VICTORY:
                if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) {
                    g_endless = 1; g_state = STATE_PLAY;
                    generate_floor(g_floor + 1);
                    sfx_trigger(SFX_SECRET);
                }
                if (pressed & PSP_CTRL_SELECT) { g_state = STATE_MENU; sfx_trigger(SFX_UI); }
                render_play();
                break;
        }
        if (g_fps30) sceDisplayWaitVblankStart();
        present_frame();
    }

    psp_audio_shutdown();
    sceKernelExitGame();
    return 0;
}
