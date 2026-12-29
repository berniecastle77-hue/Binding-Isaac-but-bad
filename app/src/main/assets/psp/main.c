/*
 * Cripta de Lagrimas - Native PSP Homebrew Edition (480x272)
 * Roguelike twin-button dungeon crawler for PPSSPP & PSP hardware.
 * Build with PSPSDK: `make` -> produces EBOOT.PBP
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspge.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>

PSP_MODULE_INFO("CriptaDeLagrimas", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SCREEN_W 480
#define SCREEN_H 272
#define BUF_STRIDE 512
#define FRAME_SIZE (BUF_STRIDE * SCREEN_H * 4)

#define ROOM_X 24
#define ROOM_Y 32
#define ROOM_W 432
#define ROOM_H 224
#define WALL_T 16

#define MAX_TEARS 48
#define MAX_ENEMIES 12
#define MAX_BOMBS 6
#define MAX_ROOMS 16

/* ABGR 32-bit PSP color helper */
#define COL(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(r))

static volatile int g_running = 1;
static uint32_t *g_fb0 = NULL;
static uint32_t *g_fb1 = NULL;
static int g_curBuf = 0;

static uint32_t g_rng = 0x1337BEEFu;
static float frand(void) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (g_rng & 0xFFFFu) / 65535.0f;
}

static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

static inline uint32_t *back_buf(void) {
    return g_curBuf ? g_fb1 : g_fb0;
}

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

static void fill_circle(int cx, int cy, int r, uint32_t color) {
    int r2 = r * r;
    int x0 = cx - r; if (x0 < 0) x0 = 0;
    int x1 = cx + r; if (x1 >= SCREEN_W) x1 = SCREEN_W - 1;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    int y1 = cy + r; if (y1 >= SCREEN_H) y1 = SCREEN_H - 1;
    uint32_t *fb = back_buf();
    for (int y = y0; y <= y1; y++) {
        int dy = y - cy;
        uint32_t *row = fb + y * BUF_STRIDE;
        for (int x = x0; x <= x1; x++) {
            int dx = x - cx;
            if (dx * dx + dy * dy <= r2) row[x] = color;
        }
    }
}

typedef struct {
    float x, y, vx, vy;
    int active, from_player;
    float life;
    uint32_t color;
    int r;
} Tear;

typedef struct {
    float x, y, vx, vy, hp, max_hp, cooldown, flash;
    int active, kind, r, is_boss;
} Enemy;

typedef struct {
    float x, y, fuse;
    int active;
} Bomb;

typedef struct {
    int gx, gy, type, cleared, visited;
    int doors[4]; /* 0:N 1:S 2:W 3:E */
    int has_item;
    int has_trapdoor;
    Enemy enemies[MAX_ENEMIES];
    int enemy_count;
} Room;

enum { ROOM_START = 0, ROOM_NORMAL = 1, ROOM_TREASURE = 2, ROOM_BOSS = 3 };
enum { E_FLY = 0, E_HOPPER = 1, E_SPITTER = 2, E_BOSS = 3 };

static Room g_rooms[MAX_ROOMS];
static int g_roomCount = 0;
static int g_curRoom = 0;
static int g_floor = 1;
static int g_score = 0;
static int g_gameOver = 0;
static int g_inMenu = 1;

static float g_px = 240.0f, g_py = 144.0f;
static float g_pvx = 0.0f, g_pvy = 0.0f;
static int g_hp = 6, g_maxHp = 6, g_bombs = 3, g_triple = 0;
static float g_damage = 3.5f, g_speed = 2.5f;
static float g_shootCd = 0.0f, g_invuln = 0.0f, g_swapCd = 0.0f;
static int g_lookX = 0, g_lookY = 1;

static Tear g_tears[MAX_TEARS];
static Bomb g_bombsList[MAX_BOMBS];
static uint32_t g_prevButtons = 0;

static int find_room(int gx, int gy) {
    for (int i = 0; i < g_roomCount; i++) {
        if (g_rooms[i].gx == gx && g_rooms[i].gy == gy) return i;
    }
    return -1;
}

static void populate_room(Room *rm) {
    rm->enemy_count = 0;
    rm->has_item = (rm->type == ROOM_TREASURE) ? 1 : 0;
    rm->has_trapdoor = 0;
    if (rm->type == ROOM_NORMAL) {
        int n = 2 + (int)(frand() * 3.0f);
        for (int i = 0; i < n && i < MAX_ENEMIES; i++) {
            Enemy *e = &rm->enemies[rm->enemy_count++];
            e->active = 1;
            e->kind = (int)(frand() * 3.0f);
            e->x = ROOM_X + WALL_T + 50 + frand() * (ROOM_W - WALL_T * 2 - 100);
            e->y = ROOM_Y + WALL_T + 35 + frand() * (ROOM_H - WALL_T * 2 - 70);
            e->vx = 0; e->vy = 0;
            e->hp = (e->kind == E_FLY ? 8.0f : 12.0f) + g_floor * 2.5f;
            e->max_hp = e->hp;
            e->r = (e->kind == E_FLY) ? 8 : 11;
            e->is_boss = 0;
            e->cooldown = 1.0f + frand() * 1.2f;
            e->flash = 0;
        }
    } else if (rm->type == ROOM_BOSS) {
        Enemy *b = &rm->enemies[rm->enemy_count++];
        b->active = 1;
        b->kind = E_BOSS;
        b->x = ROOM_X + ROOM_W / 2.0f;
        b->y = ROOM_Y + ROOM_H / 2.0f - 10;
        b->vx = 0; b->vy = 0;
        b->hp = 70.0f + g_floor * 28.0f;
        b->max_hp = b->hp;
        b->r = 22;
        b->is_boss = 1;
        b->cooldown = 1.4f;
        b->flash = 0;
    }
    rm->cleared = (rm->enemy_count == 0);
}

static void generate_floor(int floorNum) {
    memset(g_rooms, 0, sizeof(g_rooms));
    memset(g_tears, 0, sizeof(g_tears));
    memset(g_bombsList, 0, sizeof(g_bombsList));
    g_floor = floorNum;
    g_roomCount = 1;
    g_rooms[0].gx = 0; g_rooms[0].gy = 0;
    g_rooms[0].type = ROOM_START;
    g_rooms[0].visited = 1;

    int target = 6 + (floorNum > 3 ? 3 : floorNum);
    int dx[4] = {0, 0, -1, 1};
    int dy[4] = {-1, 1, 0, 0};

    int tries = 0;
    while (g_roomCount < target && tries < 200) {
        tries++;
        int base = (int)(frand() * g_roomCount);
        int dir = (int)(frand() * 4.0f);
        int nx = g_rooms[base].gx + dx[dir];
        int ny = g_rooms[base].gy + dy[dir];
        if (abs(nx) > 3 || abs(ny) > 3) continue;
        if (find_room(nx, ny) >= 0) continue;
        Room *nr = &g_rooms[g_roomCount++];
        nr->gx = nx; nr->gy = ny;
        nr->type = ROOM_NORMAL;
    }

    int bossIdx = 1, maxDist = -1;
    for (int i = 1; i < g_roomCount; i++) {
        int d = abs(g_rooms[i].gx) + abs(g_rooms[i].gy);
        if (d > maxDist) { maxDist = d; bossIdx = i; }
    }
    g_rooms[bossIdx].type = ROOM_BOSS;
    int trIdx = (bossIdx == 1) ? 2 : 1;
    if (trIdx < g_roomCount) g_rooms[trIdx].type = ROOM_TREASURE;

    for (int i = 0; i < g_roomCount; i++) {
        for (int d = 0; d < 4; d++) {
            g_rooms[i].doors[d] = (find_room(g_rooms[i].gx + dx[d], g_rooms[i].gy + dy[d]) >= 0) ? 1 : 0;
        }
        populate_room(&g_rooms[i]);
    }

    g_curRoom = 0;
    g_px = ROOM_X + ROOM_W / 2.0f;
    g_py = ROOM_Y + ROOM_H / 2.0f;
}

static void start_game(void) {
    g_hp = 6; g_maxHp = 6; g_bombs = 3; g_triple = 0;
    g_damage = 3.5f; g_speed = 2.5f; g_score = 0;
    g_gameOver = 0; g_inMenu = 0; g_invuln = 0.5f;
    generate_floor(1);
}

static void spawn_tear(float x, float y, float vx, float vy, int from_player, uint32_t color, int r) {
    for (int i = 0; i < MAX_TEARS; i++) {
        if (!g_tears[i].active) {
            g_tears[i].active = 1;
            g_tears[i].x = x; g_tears[i].y = y;
            g_tears[i].vx = vx; g_tears[i].vy = vy;
            g_tears[i].from_player = from_player;
            g_tears[i].life = from_player ? 0.95f : 2.5f;
            g_tears[i].color = color;
            g_tears[i].r = r;
            return;
        }
    }
}

static void fire_player(float dx, float dy) {
    float ang = atan2f(dy, dx);
    int shots = g_triple ? 3 : 1;
    for (int i = 0; i < shots; i++) {
        float off = g_triple ? (i - 1) * 0.22f : 0.0f;
        float vx = cosf(ang + off) * 5.2f + g_pvx * 0.2f;
        float vy = sinf(ang + off) * 5.2f + g_pvy * 0.2f;
        spawn_tear(g_px, g_py, vx, vy, 1, COL(92, 225, 230), 4);
    }
}

static void place_bomb(void) {
    if (g_bombs <= 0) return;
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!g_bombsList[i].active) {
            g_bombs--;
            g_bombsList[i].active = 1;
            g_bombsList[i].x = g_px;
            g_bombsList[i].y = g_py;
            g_bombsList[i].fuse = 1.6f;
            return;
        }
    }
}

static void hurt_player(int dmg) {
    if (g_invuln > 0.0f || g_gameOver) return;
    g_hp -= dmg;
    g_invuln = 1.0f;
    if (g_hp <= 0) { g_hp = 0; g_gameOver = 1; }
}

static void enter_room_dir(int dir) {
    int dx[4] = {0, 0, -1, 1};
    int dy[4] = {-1, 1, 0, 0};
    Room *cur = &g_rooms[g_curRoom];
    int nextIdx = find_room(cur->gx + dx[dir], cur->gy + dy[dir]);
    if (nextIdx < 0) return;
    g_curRoom = nextIdx;
    g_rooms[g_curRoom].visited = 1;
    memset(g_tears, 0, sizeof(g_tears));
    memset(g_bombsList, 0, sizeof(g_bombsList));
    g_swapCd = 0.35f;
    if (dir == 0) { g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + ROOM_H - WALL_T - 20; }
    if (dir == 1) { g_px = ROOM_X + ROOM_W / 2.0f; g_py = ROOM_Y + WALL_T + 20; }
    if (dir == 2) { g_px = ROOM_X + ROOM_W - WALL_T - 20; g_py = ROOM_Y + ROOM_H / 2.0f; }
    if (dir == 3) { g_px = ROOM_X + WALL_T + 20; g_py = ROOM_Y + ROOM_H / 2.0f; }
}

static void update_game(const SceCtrlData *pad) {
    uint32_t pressed = pad->Buttons & ~g_prevButtons;
    g_prevButtons = pad->Buttons;

    if (g_inMenu || g_gameOver) {
        if (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) start_game();
        return;
    }

    float dt = 1.0f / 60.0f;
    if (g_shootCd > 0) g_shootCd -= dt;
    if (g_invuln > 0) g_invuln -= dt;
    if (g_swapCd > 0) g_swapCd -= dt;

    /* Movement from analog stick + D-pad */
    float mx = (pad->Lx - 128) / 128.0f;
    float my = (pad->Ly - 128) / 128.0f;
    if (fabsf(mx) < 0.22f) mx = 0.0f;
    if (fabsf(my) < 0.22f) my = 0.0f;
    if (pad->Buttons & PSP_CTRL_LEFT)  mx -= 1.0f;
    if (pad->Buttons & PSP_CTRL_RIGHT) mx += 1.0f;
    if (pad->Buttons & PSP_CTRL_UP)    my -= 1.0f;
    if (pad->Buttons & PSP_CTRL_DOWN)  my += 1.0f;
    float mmag = sqrtf(mx * mx + my * my);
    if (mmag > 1.0f) { mx /= mmag; my /= mmag; }

    g_pvx = mx * g_speed;
    g_pvy = my * g_speed;
    g_px += g_pvx;
    g_py += g_pvy;

    Room *rm = &g_rooms[g_curRoom];

    /* Door transitions when cleared */
    if (rm->cleared && g_swapCd <= 0.0f) {
        float cx = ROOM_X + ROOM_W / 2.0f;
        float cy = ROOM_Y + ROOM_H / 2.0f;
        if (rm->doors[0] && fabsf(g_px - cx) < 22 && g_py < ROOM_Y + WALL_T + 6) { enter_room_dir(0); return; }
        if (rm->doors[1] && fabsf(g_px - cx) < 22 && g_py > ROOM_Y + ROOM_H - WALL_T - 6) { enter_room_dir(1); return; }
        if (rm->doors[2] && fabsf(g_py - cy) < 22 && g_px < ROOM_X + WALL_T + 6) { enter_room_dir(2); return; }
        if (rm->doors[3] && fabsf(g_py - cy) < 22 && g_px > ROOM_X + ROOM_W - WALL_T - 6) { enter_room_dir(3); return; }
    }

    if (g_px < ROOM_X + WALL_T + 10) g_px = ROOM_X + WALL_T + 10;
    if (g_px > ROOM_X + ROOM_W - WALL_T - 10) g_px = ROOM_X + ROOM_W - WALL_T - 10;
    if (g_py < ROOM_Y + WALL_T + 10) g_py = ROOM_Y + WALL_T + 10;
    if (g_py > ROOM_Y + ROOM_H - WALL_T - 10) g_py = ROOM_Y + ROOM_H - WALL_T - 10;

    /* Face-button 4-way shooting (classic Isaac style) */
    float sx = 0, sy = 0;
    if (pad->Buttons & PSP_CTRL_TRIANGLE) sy = -1;
    if (pad->Buttons & PSP_CTRL_CROSS)    sy = 1;
    if (pad->Buttons & PSP_CTRL_SQUARE)   sx = -1;
    if (pad->Buttons & PSP_CTRL_CIRCLE)   sx = 1;
    if ((sx != 0 || sy != 0) && g_shootCd <= 0.0f) {
        g_lookX = (int)sx; g_lookY = (int)sy;
        fire_player(sx, sy);
        g_shootCd = 0.28f;
    }

    if (pressed & PSP_CTRL_RTRIGGER) place_bomb();

    /* Collect treasure pedestal */
    if (rm->has_item) {
        float ix = ROOM_X + ROOM_W / 2.0f;
        float iy = ROOM_Y + ROOM_H / 2.0f;
        float dx = g_px - ix, dy = g_py - iy;
        if (dx * dx + dy * dy < 22 * 22) {
            rm->has_item = 0;
            if (!g_triple) g_triple = 1;
            else { g_damage += 1.5f; g_hp = g_maxHp; }
            g_score += 150;
        }
    }

    /* Descend trapdoor */
    if (rm->has_trapdoor && g_swapCd <= 0.0f) {
        float tx = ROOM_X + ROOM_W / 2.0f;
        float ty = ROOM_Y + ROOM_H / 2.0f;
        float dx = g_px - tx, dy = g_py - ty;
        if (dx * dx + dy * dy < 20 * 20) {
            g_score += 300 * g_floor;
            generate_floor(g_floor + 1);
            return;
        }
    }

    /* Bombs */
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!g_bombsList[i].active) continue;
        g_bombsList[i].fuse -= dt;
        if (g_bombsList[i].fuse <= 0.0f) {
            float bx = g_bombsList[i].x, by = g_bombsList[i].y;
            g_bombsList[i].active = 0;
            for (int e = 0; e < rm->enemy_count; e++) {
                Enemy *en = &rm->enemies[e];
                if (!en->active) continue;
                float dx = en->x - bx, dy = en->y - by;
                if (dx * dx + dy * dy < 72 * 72) { en->hp -= 24.0f; en->flash = 0.14f; }
            }
            float pdx = g_px - bx, pdy = g_py - by;
            if (pdx * pdx + pdy * pdy < 44 * 44) hurt_player(2);
        }
    }

    /* Tears */
    for (int i = 0; i < MAX_TEARS; i++) {
        Tear *tr = &g_tears[i];
        if (!tr->active) continue;
        tr->x += tr->vx;
        tr->y += tr->vy;
        tr->life -= dt;
        if (tr->life <= 0 ||
            tr->x < ROOM_X + WALL_T || tr->x > ROOM_X + ROOM_W - WALL_T ||
            tr->y < ROOM_Y + WALL_T || tr->y > ROOM_Y + ROOM_H - WALL_T) {
            tr->active = 0;
            continue;
        }
        if (tr->from_player) {
            for (int e = 0; e < rm->enemy_count; e++) {
                Enemy *en = &rm->enemies[e];
                if (!en->active) continue;
                float dx = en->x - tr->x, dy = en->y - tr->y;
                float rad = en->r + tr->r;
                if (dx * dx + dy * dy <= rad * rad) {
                    en->hp -= g_damage;
                    en->flash = 0.12f;
                    tr->active = 0;
                    break;
                }
            }
        } else {
            float dx = g_px - tr->x, dy = g_py - tr->y;
            if (dx * dx + dy * dy <= (10 + tr->r) * (10 + tr->r)) {
                hurt_player(1);
                tr->active = 0;
            }
        }
    }

    /* Enemies */
    int alive = 0;
    for (int e = 0; e < rm->enemy_count; e++) {
        Enemy *en = &rm->enemies[e];
        if (!en->active) continue;
        if (en->hp <= 0.0f) {
            en->active = 0;
            g_score += en->is_boss ? 500 * g_floor : 50 * g_floor;
            continue;
        }
        alive++;
        if (en->flash > 0) en->flash -= dt;
        en->cooldown -= dt;
        float dx = g_px - en->x, dy = g_py - en->y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < 0.01f) d = 0.01f;
        float spd = en->is_boss ? 0.75f : (en->kind == E_FLY ? 1.15f : 0.8f);
        en->x += (dx / d) * spd;
        en->y += (dy / d) * spd;

        if ((en->kind == E_SPITTER || en->is_boss) && en->cooldown <= 0.0f) {
            if (en->is_boss) {
                for (int k = 0; k < 8; k++) {
                    float a = k * 0.785398f;
                    spawn_tear(en->x, en->y, cosf(a) * 2.5f, sinf(a) * 2.5f, 0, COL(235, 70, 90), 5);
                }
                en->cooldown = 1.6f;
            } else {
                spawn_tear(en->x, en->y, (dx / d) * 2.7f, (dy / d) * 2.7f, 0, COL(225, 65, 80), 4);
                en->cooldown = 2.0f;
            }
        }

        if (d < en->r + 10) hurt_player(1);
    }

    if (!rm->cleared && alive == 0) {
        rm->cleared = 1;
        if (rm->type == ROOM_BOSS) rm->has_trapdoor = 1;
    }
}

static void render_game(void) {
    clear_screen(COL(17, 12, 11));
    Room *rm = &g_rooms[g_curRoom];

    /* Stone walls & flagstone floor */
    fill_rect(ROOM_X, ROOM_Y, ROOM_W, ROOM_H, COL(88, 68, 56));
    fill_rect(ROOM_X + WALL_T, ROOM_Y + WALL_T, ROOM_W - WALL_T * 2, ROOM_H - WALL_T * 2, COL(58, 45, 38));

    int tile = 28;
    for (int y = ROOM_Y + WALL_T; y < ROOM_Y + ROOM_H - WALL_T; y += tile) {
        for (int x = ROOM_X + WALL_T; x < ROOM_X + ROOM_W - WALL_T; x += tile) {
            if (((x / tile) + (y / tile)) % 2 == 0) {
                fill_rect(x + 1, y + 1, tile - 2, tile - 2, COL(66, 51, 42));
            }
        }
    }

    /* Doors */
    uint32_t dcol = rm->cleared ? COL(12, 8, 7) : COL(140, 42, 48);
    if (rm->type == ROOM_TREASURE) dcol = rm->cleared ? COL(12, 8, 7) : COL(229, 171, 53);
    int cx = ROOM_X + ROOM_W / 2, cy = ROOM_Y + ROOM_H / 2;
    if (rm->doors[0]) fill_rect(cx - 18, ROOM_Y, 36, WALL_T, dcol);
    if (rm->doors[1]) fill_rect(cx - 18, ROOM_Y + ROOM_H - WALL_T, 36, WALL_T, dcol);
    if (rm->doors[2]) fill_rect(ROOM_X, cy - 18, WALL_T, 36, dcol);
    if (rm->doors[3]) fill_rect(ROOM_X + ROOM_W - WALL_T, cy - 18, WALL_T, 36, dcol);

    /* Treasure & trapdoor */
    if (rm->has_item) {
        fill_rect(cx - 12, cy - 4, 24, 14, COL(125, 108, 96));
        fill_circle(cx, cy - 12, 8, COL(92, 225, 230));
    }
    if (rm->has_trapdoor) {
        fill_rect(cx - 16, cy - 16, 32, 32, COL(92, 225, 230));
        fill_rect(cx - 12, cy - 12, 24, 24, COL(10, 6, 6));
    }

    /* Bombs */
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!g_bombsList[i].active) continue;
        fill_circle((int)g_bombsList[i].x, (int)g_bombsList[i].y, 7, COL(40, 40, 50));
        fill_circle((int)g_bombsList[i].x + 5, (int)g_bombsList[i].y - 6, 3, COL(255, 185, 45));
    }

    /* Enemies */
    for (int e = 0; e < rm->enemy_count; e++) {
        Enemy *en = &rm->enemies[e];
        if (!en->active) continue;
        uint32_t col = en->flash > 0 ? COL(255, 255, 255)
            : (en->is_boss ? COL(150, 42, 54)
            : (en->kind == E_FLY ? COL(56, 44, 48)
            : (en->kind == E_HOPPER ? COL(185, 112, 82) : COL(200, 178, 160))));
        fill_circle((int)en->x, (int)en->y, en->r, col);
        fill_circle((int)en->x - en->r / 3, (int)en->y - 2, en->is_boss ? 4 : 2, COL(255, 210, 102));
        fill_circle((int)en->x + en->r / 3, (int)en->y - 2, en->is_boss ? 4 : 2, COL(255, 210, 102));
        if (en->is_boss) {
            int bw = 180;
            int bx = (SCREEN_W - bw) / 2;
            fill_rect(bx, 18, bw, 8, COL(45, 18, 22));
            int fillW = (int)(bw * (en->hp / en->max_hp));
            if (fillW < 0) fillW = 0;
            fill_rect(bx, 18, fillW, 8, COL(217, 56, 72));
        }
    }

    /* Player */
    int skipBlink = (g_invuln > 0.0f) && (((int)(g_invuln * 20.0f)) % 2 == 0);
    if (!skipBlink && !g_gameOver) {
        fill_circle((int)g_px, (int)g_py + 8, 9, COL(12, 8, 7));
        fill_circle((int)g_px, (int)g_py, 11, COL(235, 222, 200));
        fill_circle((int)g_px - 4 + g_lookX, (int)g_py - 2 + g_lookY, 3, COL(24, 16, 14));
        fill_circle((int)g_px + 4 + g_lookX, (int)g_py - 2 + g_lookY, 3, COL(24, 16, 14));
        fill_circle((int)g_px - 4 + g_lookX, (int)g_py - 1 + g_lookY, 1, COL(92, 225, 230));
        fill_circle((int)g_px + 4 + g_lookX, (int)g_py - 1 + g_lookY, 1, COL(92, 225, 230));
    }

    /* Tears */
    for (int i = 0; i < MAX_TEARS; i++) {
        if (!g_tears[i].active) continue;
        fill_circle((int)g_tears[i].x, (int)g_tears[i].y, g_tears[i].r, g_tears[i].color);
    }

    /* Top HUD: Hearts + Bombs + Minimap */
    for (int i = 0; i < g_maxHp / 2; i++) {
        uint32_t hc = (g_hp >= (i + 1) * 2) ? COL(217, 56, 72)
            : (g_hp == i * 2 + 1 ? COL(160, 42, 52) : COL(48, 32, 30));
        fill_circle(28 + i * 16, 14, 6, hc);
    }
    for (int i = 0; i < g_bombs; i++) {
        fill_circle(160 + i * 12, 14, 4, COL(242, 184, 75));
    }

    /* Compact Minimap top-right */
    for (int i = 0; i < g_roomCount; i++) {
        Room *mr = &g_rooms[i];
        int mx = 420 + mr->gx * 10;
        int my = 14 + mr->gy * 7;
        uint32_t mc = (i == g_curRoom) ? COL(92, 225, 230)
            : (mr->type == ROOM_BOSS ? COL(217, 56, 72)
            : (mr->type == ROOM_TREASURE ? COL(242, 184, 75)
            : (mr->visited ? COL(150, 130, 118) : COL(68, 55, 48))));
        fill_rect(mx, my, 8, 5, mc);
    }

    if (g_inMenu || g_gameOver) {
        fill_rect(120, 96, 240, 80, COL(25, 18, 16));
        fill_rect(122, 98, 236, 76, COL(92, 225, 230));
        fill_rect(125, 101, 230, 70, COL(25, 18, 16));
        fill_circle(240, 136, 14, g_gameOver ? COL(217, 56, 72) : COL(92, 225, 230));
    }
}

int main(void) {
    setup_callbacks();
    g_fb0 = (uint32_t *)0x44000000u;
    g_fb1 = (uint32_t *)(0x44000000u + FRAME_SIZE);

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    sceDisplaySetMode(0, SCREEN_W, SCREEN_H);
    sceDisplaySetFrameBuf(g_fb0, BUF_STRIDE, PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_NEXTFRAME);

    generate_floor(1);
    g_inMenu = 1;

    SceCtrlData pad;
    while (g_running) {
        sceCtrlReadBufferPositive(&pad, 1);
        update_game(&pad);
        render_game();
        present_frame();
    }

    sceKernelExitGame();
    return 0;
}
