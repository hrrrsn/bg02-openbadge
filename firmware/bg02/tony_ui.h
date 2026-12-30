/*
 * Tony E-Badge — LVGL v8 Round 240x240 UI, Pull-Down Status Shade & 8 Touch Games
 * Designed for BG02 (LJ733_MB_V1.5, ST7789P3, CST816D, PB7 ADKEY).
 * Preserves DonutCatDev's verified BG02 UPDATE (RCSP AE00) and soft power-off paths.
 */
#ifndef TONY_UI_H
#define TONY_UI_H

#include "audio_config.h"
#include "volume_node.h"
#include "tony_fitpro.h"
#ifdef OPENBADGE_NO_GAMES
#define TONY_MENU_FIRST 1
#define TONY_GAME_IDLE 1
#else
#define TONY_MENU_FIRST 0
#define TONY_GAME_IDLE (g_tpage != TONY_PAGE_PLAY || TG.over)
#endif

#ifdef OPENBADGE_PLAIN_BACKGROUND
/* One generated fallback keeps the empty gallery and its modulo arithmetic valid. */
#define TONY_BUILTIN_WP_COUNT 1
#else
#include "tony_wallpapers.h"
#endif

extern void cpu_reset(void);
extern u8   get_vbat_percent(void);
extern u8   bt_rcsp_ble_conn_num(void);
extern int  lcd_drv_backlight_ctrl(u8 percent);

/* Forward hooks from lvgl_main.c */
static void update_open_cb(lv_event_t *e);
static void brightness_cb(lv_event_t *e);
static void ble_on(void);
static void ble_off(void);
static void bg02_request_power_off(void);

typedef enum {
    TONY_PAGE_GALLERY = 0,
    TONY_PAGE_MENU,
    TONY_PAGE_SHADE,
    TONY_PAGE_GAMES,
    TONY_PAGE_PLAY,
    TONY_PAGE_SLIDESHOW,
    TONY_PAGE_FLASHLIGHT,
    TONY_PAGE_LIGHT,
    TONY_PAGE_DELETE,
    TONY_PAGE_SETTINGS,
    TONY_PAGE_POWER,
    TONY_PAGE_FIND,
} tony_page_t;

static tony_page_t g_tpage = TONY_PAGE_GALLERY;
static tony_page_t g_thist[8];
static u8  g_thist_sp = 0;
static u8  g_tgallery_idx = 0;
static u8  g_tlamp_idx    = 0;
static u8  g_tgames_page  = 0;
static u8  g_tgame_id     = 0;
static u32 g_tavi_cursor  = 12;
static u32 g_tslide_ms    = 0;
static u32 g_tpage_enter_ms = 0;
static u32 g_tgal_swipe_ms  = 0;
static u32 g_tfind_start_ms = 0;
static u32 g_tfind_beep_ms  = 0;
static u32 g_tble_tog_ms    = 0;
static volatile u8 g_tony_ble_req = 0; /* 1=off, 2=on (handled outside LVGL callback) */
static u8  g_tmedia_need_draw = 1;

static int tony_page_ready(void)
{
    return (timer_get_ms() - g_tpage_enter_ms) >= 220UL;
}

static lv_obj_t *g_tscr_gal, *g_tscr_menu, *g_tscr_shade, *g_tscr_games, *g_tscr_play;
static lv_obj_t *g_tscr_light, *g_tscr_del, *g_tscr_set, *g_tscr_pwr, *g_tscr_find;
static lv_obj_t *g_tlbl_gal_rx, *g_tlbl_menu_clk, *g_tlbl_shade_clk, *g_tlbl_shade_info;
static lv_obj_t *g_tlbl_shade_bat, *g_tlbl_shade_ble, *g_tlbl_shade_br, *g_tbar_shade_bat;
static lv_obj_t *g_tbtn_shade_ble, *g_tlbl_shade_ble_btn;
static lv_obj_t *g_tbtn_set_ble, *g_tlbl_set_ble_btn;
static lv_obj_t *g_tbtn_set_slp, *g_tlbl_set_slp;
static lv_obj_t *g_tbtn_set_lck, *g_tlbl_set_lck, *g_tlbl_set_hdr;
static lv_obj_t *g_tlock_card, *g_tlock_ring, *g_tlock_shackle, *g_tlock_body;
static lv_obj_t *g_tlbl_lock_ttl, *g_tlbl_lock_sub, *g_tbar_lock;
static lv_obj_t *g_tlbl_set_br, *g_tbar_set_br, *g_tbar_set_vol;
static u8 g_tony_sleep_idx = 0; /* 0=Always On, 1=20s, 2=60s, 3=5m */
static u8 g_tony_autolock_en = 0;    /* 1 = auto-lock touch on Home after 10s */
static u8 g_tony_touch_locked = 0;   /* 1 = touch locked; hold Home 1.5s to unlock */
static u8 g_tlock_holding = 0;
static u32 g_tlock_hide_ms = 0;

extern volatile u16 g_badge_home_hold_ms;

static u32 tony_sleep_timeout_ms(void)
{
    static const u32 ms[4] = { 0UL, 20000UL, 60000UL, 300000UL };
    return ms[g_tony_sleep_idx & 3];
}
static lv_obj_t *g_tlbl_del_info, *g_tlbl_games_hdr, *g_tlbl_games_more;
static lv_obj_t *g_tbtn_games[4], *g_tlbl_games[4];
static lv_obj_t *g_tplay_score, *g_tplay_aux, *g_tplay_over;
static lv_obj_t *g_tspr[16]; /* recycled sprite pool for all 12 games (zero per-frame alloc) */

static void tony_fmt_clock(char *buf, int sz)
{
    u32 v = g_tony_clock_word;
    if (v) {
        u32 hh = (v >> 12) & 31;
        u32 mm = (v >> 6) & 63;
        snprintf(buf, sz, "%02u:%02u", hh, mm);
    } else {
        u32 mins = (timer_get_ms() / 60000UL) % 1440UL;
        snprintf(buf, sz, "%02u:%02u", (unsigned)(mins / 60), (unsigned)(mins % 60));
    }
}

static void tony_show_page_raw(tony_page_t p, u8 push_hist);
static void tony_draw_current_media(void);
static void tony_show_page(tony_page_t p) { tony_show_page_raw(p, 1); }
static void tony_go_back(void)
{
    if (g_thist_sp > 0) {
        tony_show_page_raw(g_thist[--g_thist_sp], 0);
    } else {
        tony_show_page_raw(TONY_PAGE_GALLERY, 0);
    }
}
static void tony_show_gallery(void)
{
    g_thist_sp = 0;
    tony_show_page_raw(TONY_PAGE_GALLERY, 0);
}
static void tony_show_settings(void) { tony_show_page_raw(TONY_PAGE_SETTINGS, 0); }

#ifndef OPENBADGE_NO_GAMES
/* --- Lightweight 12-Game Engine (shared struct < 512 bytes RAM) ---------- */
static u32 g_trng = 0x12345678UL;
static u32 tony_rand(void) { g_trng = g_trng * 1664525UL + 1013904223UL; return g_trng >> 16; }

/* 32-step integer cosine table (scaled x100) for Orbit Dash */
static const int8_t g_tcos32[32] = {
    100,  98,  92,  83,  71,  56,  38,  20,
      0, -20, -38, -56, -71, -83, -92, -98,
   -100, -98, -92, -83, -71, -56, -38, -20,
      0,  20,  38,  56,  71,  83,  92,  98
};

typedef struct {
    int score, aux, over, started;
    int px, py, tx, ty, vx, vy;
    int bx, by, bvx, bvy;
    int x[12], y[12], v[8], f[8];
    u8  seq[16];
    int seq_len, step, show_idx, showing;
    u32 t0, t_last, t_next;
} tony_game_t;
static tony_game_t TG;

static void tony_spr_hide_all(void)
{
    for (int i = 0; i < 16; i++) {
        lv_obj_add_flag(g_tspr[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void tony_spr_box(int i, int x, int y, int w, int h, u32 hex, int rad)
{
    if (i < 0 || i >= 16) { return; }
    static u32 colors[16];
    static int radii[16];
    if (lv_obj_has_flag(g_tspr[i], LV_OBJ_FLAG_HIDDEN) ||
        colors[i] != hex || radii[i] != rad) {
        lv_obj_set_style_bg_color(g_tspr[i], lv_color_hex(hex), 0);
        lv_obj_set_style_radius(g_tspr[i], rad, 0);
        colors[i] = hex;
        radii[i] = rad;
        lv_obj_clear_flag(g_tspr[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_pos(g_tspr[i], x, y);
    lv_obj_set_size(g_tspr[i], w, h);

}

static int shown_score, shown_aux;

/* Fast integer square root for 360-degree round-screen games */
static int tony_isqrt(int v)
{
    if (v <= 0) { return 0; }
    int r = 0, bit = 1 << 14;
    while (bit > v) { bit >>= 2; }
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else { r >>= 1; }
        bit >>= 2;
    }
    return r;
}

static void tony_rand_ring_pt(int r_min, int r_span, int *ox, int *oy)
{
    int a = (int)(tony_rand() & 31);
    int r = r_min + (r_span > 1 ? (int)(tony_rand() % (u32)r_span) : 0);
    *ox = 120 + (g_tcos32[a] * r) / 100;
    *oy = 120 + (g_tcos32[(a + 24) & 31] * r) / 100;
}

static void tony_spawn_meteor(int i, int r_base, int r_span)
{
    int a = (int)(tony_rand() & 31);
    int r = r_base + (r_span > 1 ? (int)(tony_rand() % (u32)r_span) : 0);
    TG.x[i] = (120 + (g_tcos32[a] * r) / 100) * 16;
    TG.y[i] = (120 + (g_tcos32[(a + 24) & 31] * r) / 100) * 16;
    TG.v[i] = -g_tcos32[a];
    TG.f[i] = -g_tcos32[(a + 24) & 31];
}

static void tony_aim_shield(int x, int y)
{
    int dx = x - 120, dy = y - 120;
    int d = tony_isqrt(dx * dx + dy * dy);
    if (d >= 4) {
        TG.px = 120 + (dx * 36) / d;
        TG.py = 120 + (dy * 36) / d;
    }
}

static u32 g_tgame_tick_ms = 0;

static void tony_game_start(u8 id)
{
    shown_score = shown_aux = -1;
    g_tgame_id = id;
    memset(&TG, 0, sizeof(TG));
    TG.t0 = TG.t_last = g_tgame_tick_ms = timer_get_ms();
    tony_spr_hide_all();
    lv_obj_add_flag(g_tplay_over, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);

    static const u32 bg_cols[16] = {
        0x071447, 0x173085, 0x0C1B33, 0x130F2E,
        0x0B1120, 0x090D1F, 0x102418, 0x060918,
        0x081026, 0x160B24, 0x061326, 0x0B1520,
        0x07182B, 0x140821, 0x080D22, 0x0C1224
    };
    lv_obj_set_style_bg_color(g_tscr_play, lv_color_hex(bg_cols[id < 16 ? id : 0]), 0);

    if (id == 0) { /* Balloon Pop */
        TG.aux = 60;
        for (int i = 0; i < 6; i++) {
            TG.x[i] = 44 + (int)(tony_rand() % 130);
            TG.y[i] = 220 + i * 32;
            TG.v[i] = 2 + (int)(tony_rand() % 3);
            TG.f[i] = (int)(tony_rand() % 6);
        }
    } else if (id == 1) { /* Tower Stack */
        TG.px = 120; TG.vx = 4; TG.py = 56; TG.tx = 120; TG.ty = 196;
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 2) { /* Flappy Dot */
        TG.py = 120; TG.vy = 0;
        TG.x[0] = 240; TG.y[0] = 110;
        TG.x[1] = 365; TG.y[1] = 130;
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 3) { /* Catch Stars */
        TG.px = TG.tx = 120; TG.aux = 3;
        for (int i = 0; i < 5; i++) {
            TG.x[i] = 46 + (int)(tony_rand() % 148);
            TG.y[i] = -i * 44;
            TG.v[i] = 3 + (i & 1);
            TG.f[i] = (tony_rand() % 4 == 0) ? 1 : 0; /* 1=bomb */
        }
    } else if (id == 4) { /* Color Ring (Simon) */
        TG.seq[0] = (u8)(tony_rand() & 3);
        TG.seq_len = 1; TG.showing = 1; TG.show_idx = -1; TG.t_next = TG.t0 + 400;
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 5) { /* Brick Breaker */
        TG.px = TG.tx = 120; TG.bx = 120; TG.by = 160; TG.bvx = 3; TG.bvy = -3;
        for (int i = 0; i < 8; i++) { TG.f[i] = 1; }
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 6) { /* Whack-a-Mole */
        TG.aux = 30; TG.bx = -1; TG.t_next = TG.t0 + 350;
    } else if (id == 7) { /* Space Dodge */
        TG.px = TG.tx = 120; TG.py = TG.ty = 150;
        for (int i = 0; i < 6; i++) {
            TG.x[i] = 40 + (int)(tony_rand() % 160);
            TG.y[i] = -i * 40;
            TG.v[i] = 3 + (i % 3);
        }
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 8) { /* Neon Pong */
        TG.px = TG.tx = 120; TG.py = 120; /* py = AI x */
        TG.bx = 120; TG.by = 120; TG.bvx = 2; TG.bvy = 3;
        TG.aux = 3; /* lives */
    } else if (id == 9) { /* Target Rush */
        tony_rand_ring_pt(16, 44, &TG.bx, &TG.by);
        TG.px = 34; /* current target radius */
        TG.aux = 3; /* lives */
    } else if (id == 10) { /* Core Shield (360-degree round defense) */
        TG.px = 120; TG.py = 84; /* shield orb at top (r=36) */
        TG.aux = 3; /* lives */
        for (int i = 0; i < 3; i++) { tony_spawn_meteor(i, 104 + i * 28, 1); }
    } else if (id == 11) { /* 11: Jump Run (Endless Runner with Double-Jump) */
        TG.py = 148; TG.vy = 0; TG.step = 0; /* step = jumps used (0..2) */
        TG.x[0] = 228; TG.f[0] = 0; /* 0=ground cactus, 1=flying drone */
        TG.x[1] = 350; TG.f[1] = 0;
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 12) { /* 12: Ice Climber (Icy Tower style) */
        TG.px = TG.tx = 120; TG.py = 172; TG.vy = -10;
        TG.x[0] = 120; TG.y[0] = 192; TG.v[0] = 0;
        for (int i = 1; i < 5; i++) {
            TG.x[i] = 68 + (int)(tony_rand() % 104);
            TG.y[i] = 192 - i * 38;
            TG.v[i] = (i & 1) ? 1 : -1;
        }
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 13) { /* 13: Laser Tunnel */
        TG.px = TG.tx = 120;
        for (int i = 0; i < 3; i++) {
            TG.x[i] = 76 + (int)(tony_rand() % 88); /* gap center x */
            TG.y[i] = 32 - i * 78;
        }
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    } else if (id == 14) { /* 14: Meteor Blast (Space Shooter) */
        TG.px = TG.tx = 120; TG.bx = 120; TG.by = -20; TG.aux = 3;
        for (int i = 0; i < 4; i++) {
            TG.x[i] = 56 + (int)(tony_rand() % 128);
            TG.y[i] = 20 - i * 48;
            TG.v[i] = 2 + (i & 1);
        }
    } else { /* 15: Gravity Flip */
        TG.py = 154; TG.started = 0; /* 0=bottom rail, 1=top rail */
        for (int i = 0; i < 3; i++) {
            TG.x[i] = 224 + i * 86;
            TG.f[i] = i & 1; /* 0=bottom spike, 1=top spike */
        }
        lv_obj_add_flag(g_tplay_aux, LV_OBJ_FLAG_HIDDEN);
    }
    tony_show_page(TONY_PAGE_PLAY);
}

static void tony_game_tick(void)
{
    if (g_tpage != TONY_PAGE_PLAY) { return; }
    u32 now = timer_get_ms();
    if (TG.over) {
        if (!lv_obj_has_flag(g_tplay_over, LV_OBJ_FLAG_HIDDEN)) { return; }
        lv_label_set_text_fmt(g_tplay_over, "Score: %d\nTap to replay", TG.score);
        lv_obj_clear_flag(g_tplay_over, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    /* Lock all games to a consistent ~33 FPS physics step regardless of 60 Hz UI timer */
    if (now - g_tgame_tick_ms < 30UL) { return; }
    g_tgame_tick_ms = now;
    static const u32 bcols[6] = {0xFF4D6D, 0x38BDF8, 0xFACC15, 0x4ADE80, 0xE879F9, 0xFB923C};

    if (g_tgame_id == 0) { /* Balloon Pop */
        int rem = 60 - (int)((now - TG.t0) / 1000UL);
        if (rem <= 0) { TG.over = 1; return; }
        TG.aux = rem;
        for (int i = 0; i < 6; i++) {
            TG.y[i] -= TG.v[i];
            if (TG.y[i] < -26) {
                TG.y[i] = 245;
                TG.x[i] = 44 + (int)(tony_rand() % 130);
                TG.f[i] = (int)(tony_rand() % 6);
            }
            tony_spr_box(i, TG.x[i] - 15, TG.y[i] - 18, 30, 36, bcols[TG.f[i] % 6], LV_RADIUS_CIRCLE);
        }
    } else if (g_tgame_id == 1) { /* Tower Stack */
        if (!TG.started) {
            TG.px += TG.vx;
            if (TG.px > 186 || TG.px < 54) { TG.vx = -TG.vx; }
        } else {
            TG.py += 9;
            if (TG.py >= TG.ty - 24) {
                int dx = TG.px - TG.tx;
                if (dx < 0) { dx = -dx; }
                if (dx > 30) { TG.over = 1; return; }
                TG.score++;
                TG.tx = TG.px;
                TG.py = 56;
                TG.started = 0;
                if (TG.vx > 0 && TG.vx < 8) { TG.vx++; }
                else if (TG.vx < 0 && TG.vx > -8) { TG.vx--; }
            }
        }
        tony_spr_box(0, TG.tx - 22, TG.ty, 44, 24, 0xD97706, 4);
        tony_spr_box(1, TG.px - 22, TG.py, 44, 24, 0xF59E0B, 4);
    } else if (g_tgame_id == 2) { /* Flappy Dot */
        if (TG.started) {
            TG.vy += 1; if (TG.vy > 7) { TG.vy = 7; }
            TG.py += TG.vy;
            if (TG.py < 14 || TG.py > 224) { TG.over = 1; return; }
            for (int i = 0; i < 2; i++) {
                TG.x[i] -= 3;
                if (TG.x[i] < -26) {
                    TG.x[i] = 246;
                    TG.y[i] = 74 + (int)(tony_rand() % 92);
                    TG.score++;
                }
                if (TG.x[i] < 92 && TG.x[i] + 24 > 72 &&
                    (TG.py < TG.y[i] - 32 || TG.py > TG.y[i] + 32)) {
                    TG.over = 1; return;
                }
            }
        }
        tony_spr_box(0, 72, TG.py - 10, 20, 20, 0xFACC15, LV_RADIUS_CIRCLE);
        for (int i = 0; i < 2; i++) {
            tony_spr_box(1 + i * 2, TG.x[i], 0, 24, TG.y[i] - 32, 0x22C55E, 2);
            tony_spr_box(2 + i * 2, TG.x[i], TG.y[i] + 32, 24, 240 - (TG.y[i] + 32), 0x22C55E, 2);
        }
    } else if (g_tgame_id == 3) { /* Catch Stars */
        TG.px += (TG.tx - TG.px) / 3;
        tony_spr_box(0, TG.px - 22, 184, 44, 12, 0x38BDF8, 6);
        for (int i = 0; i < 5; i++) {
            TG.y[i] += TG.v[i];
            if (TG.y[i] > 176 && TG.y[i] < 198 && TG.x[i] > TG.px - 26 && TG.x[i] < TG.px + 26) {
                if (TG.f[i]) { if (--TG.aux <= 0) { TG.over = 1; return; } }
                else { TG.score++; }
                TG.y[i] = -16; TG.x[i] = 46 + (int)(tony_rand() % 148); TG.f[i] = (tony_rand() % 4 == 0);
            } else if (TG.y[i] > 240) {
                TG.y[i] = -16; TG.x[i] = 46 + (int)(tony_rand() % 148); TG.f[i] = (tony_rand() % 4 == 0);
            }
            tony_spr_box(1 + i, TG.x[i] - 8, TG.y[i] - 8, 16, 16, TG.f[i] ? 0xEF4444 : 0xFACC15, LV_RADIUS_CIRCLE);
        }
    } else if (g_tgame_id == 4) { /* Color Ring */
        static const u32 qcol[4] = {0xEF4444, 0x3B82F6, 0x22C55E, 0xEAB308};
        static const u32 qdim[4] = {0x5C1919, 0x16305C, 0x104A24, 0x5C4805};
        if (TG.showing && now >= TG.t_next) {
            TG.show_idx++;
            if (TG.show_idx >= TG.seq_len) { TG.showing = 0; TG.bx = -1; TG.step = 0; }
            else { TG.bx = TG.seq[TG.show_idx]; TG.t_last = now + 380; TG.t_next = now + 560; }
        }
        int lit = (now <= TG.t_last) ? TG.bx : -1;
        tony_spr_box(0, 24,  24,  92, 92, lit == 0 ? qcol[0] : qdim[0], 14);
        tony_spr_box(1, 124, 24,  92, 92, lit == 1 ? qcol[1] : qdim[1], 14);
        tony_spr_box(2, 24,  124, 92, 92, lit == 2 ? qcol[2] : qdim[2], 14);
        tony_spr_box(3, 124, 124, 92, 92, lit == 3 ? qcol[3] : qdim[3], 14);
    } else if (g_tgame_id == 5) { /* Brick Breaker */
        TG.px += (TG.tx - TG.px) / 2;
        TG.bx += TG.bvx; TG.by += TG.bvy;
        if (TG.bx < 24) { TG.bx = 24; TG.bvx = TG.bvx < 0 ? -TG.bvx : TG.bvx; }
        if (TG.bx > 216) { TG.bx = 216; TG.bvx = TG.bvx > 0 ? -TG.bvx : TG.bvx; }
        if (TG.by < 34) { TG.by = 34; TG.bvy = TG.bvy < 0 ? -TG.bvy : TG.bvy; }
        if (TG.by > 180 && TG.by < 196 && TG.bx > TG.px - 30 && TG.bx < TG.px + 30 && TG.bvy > 0) {
            TG.bvy = -TG.bvy;
            int nbvx = (TG.bx - TG.px) / 6;
            if (nbvx == 0) { nbvx = (TG.bvx >= 0) ? 2 : -2; }
            if (nbvx > 5) { nbvx = 5; }
            if (nbvx < -5) { nbvx = -5; }
            TG.bvx = nbvx;
        }
        if (TG.by > 234) { TG.over = 1; return; }
        int left = 0;
        for (int i = 0; i < 8; i++) {
            int r = i / 4, c = i % 4, rx = 44 + c * 39, ry = 52 + r * 20;
            if (TG.f[i]) {
                if (TG.bx > rx - 5 && TG.bx < rx + 39 && TG.by > ry - 5 && TG.by < ry + 19) {
                    TG.f[i] = 0; TG.bvy = -TG.bvy; TG.score += 10;
                } else {
                    left++;
                    tony_spr_box(2 + i, rx, ry, 34, 14, r ? 0x22C55E : 0xF97316, 4);
                }
            } else {
                lv_obj_add_flag(g_tspr[2 + i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (!left) {
            /* Cleared wave! Bonus +50 and respawn fresh bricks */
            TG.score += 50;
            for (int i = 0; i < 8; i++) { TG.f[i] = 1; }
            TG.by = 156; TG.bvy = -3;
        }
        tony_spr_box(0, TG.px - 26, 186, 52, 10, 0x38BDF8, 5);
        tony_spr_box(1, TG.bx - 5, TG.by - 5, 10, 10, 0xFFFFFF, LV_RADIUS_CIRCLE);
    } else if (g_tgame_id == 6) { /* Whack-a-Mole */
        static const int mx[6] = {120, 170, 170, 120, 70, 70};
        static const int my[6] = {68,  97,  155, 184, 155, 97};
        int rem = 30 - (int)((now - TG.t0) / 1000UL);
        if (rem <= 0) { TG.over = 1; return; }
        TG.aux = rem;
        if (TG.bx >= 0 && now > TG.t_last) { TG.bx = -1; }
        if (TG.bx < 0 && now >= TG.t_next) {
            TG.bx = (int)(tony_rand() % 6);
            TG.t_last = now + 760;
            TG.t_next = TG.t_last + 220;
        }
        for (int i = 0; i < 6; i++) {
            tony_spr_box(i, mx[i] - 18, my[i] - 18, 36, 36, (TG.bx == i) ? 0xFACC15 : 0x06120B, LV_RADIUS_CIRCLE);
        }
    } else if (g_tgame_id == 7) { /* Space Dodge */
        TG.px += (TG.tx - TG.px) / 2;
        TG.py += (TG.ty - TG.py) / 2;
        TG.score = (int)((now - TG.t0) / 250UL);
        tony_spr_box(0, TG.px - 8, TG.py - 8, 16, 16, 0x38BDF8, LV_RADIUS_CIRCLE);
        for (int i = 0; i < 6; i++) {
            TG.y[i] += TG.v[i];
            if (TG.y[i] > 246) { TG.y[i] = -12; TG.x[i] = 40 + (int)(tony_rand() % 160); }
            int dx = TG.x[i] - TG.px, dy = TG.y[i] - TG.py;
            if (dx * dx + dy * dy < 225) { TG.over = 1; return; }
            tony_spr_box(1 + i, TG.x[i] - 7, TG.y[i] - 7, 14, 14, 0xF97316, LV_RADIUS_CIRCLE);
        }
    } else if (g_tgame_id == 8) { /* Neon Pong (tuned for round screen) */
        TG.px += (TG.tx - TG.px) / 2;
        if (TG.px < 66) { TG.px = 66; }
        if (TG.px > 174) { TG.px = 174; }
        /* Fair AI speed so rallies are fun and winnable */
        if (TG.py < TG.bx - 6) { TG.py += 2; }
        else if (TG.py > TG.bx + 6) { TG.py -= 2; }
        if (TG.py < 66) { TG.py = 66; }
        if (TG.py > 174) { TG.py = 174; }
        TG.bx += TG.bvx; TG.by += TG.bvy;
        if (TG.bx < 44) { TG.bx = 44; TG.bvx = TG.bvx < 0 ? -TG.bvx : TG.bvx; }
        if (TG.bx > 196) { TG.bx = 196; TG.bvx = TG.bvx > 0 ? -TG.bvx : TG.bvx; }
        /* Bottom player paddle */
        if (TG.by >= 174 && TG.by <= 190 && TG.bx >= TG.px - 30 && TG.bx <= TG.px + 30 && TG.bvy > 0) {
            TG.bvy = -(TG.score > 10 ? 4 : 3);
            TG.bvx = (TG.bx - TG.px) / 7;
            if (TG.bvx == 0) { TG.bvx = (tony_rand() & 1) ? 2 : -2; }
            TG.score++;
        }
        /* Top AI paddle */
        if (TG.by <= 66 && TG.by >= 50 && TG.bx >= TG.py - 26 && TG.bx <= TG.py + 26 && TG.bvy < 0) {
            TG.bvy = (TG.score > 10 ? 4 : 3);
        }
        if (TG.by < 38) {
            TG.score += 5;
            TG.bx = 120; TG.by = 120; TG.bvx = (tony_rand() & 1) ? 2 : -2; TG.bvy = 3;
        } else if (TG.by > 206) {
            if (--TG.aux <= 0) { TG.over = 1; return; }
            TG.bx = 120; TG.by = 120; TG.bvx = (tony_rand() & 1) ? 2 : -2; TG.bvy = -3;
        }
        /* Center dashed court line + paddles + glowing ball */
        tony_spr_box(3, 74,  119, 14, 2, 0x334155, 1);
        tony_spr_box(4, 113, 119, 14, 2, 0x334155, 1);
        tony_spr_box(5, 152, 119, 14, 2, 0x334155, 1);
        tony_spr_box(0, TG.px - 26, 180, 52, 10, 0x38BDF8, 5);
        tony_spr_box(1, TG.py - 22, 52,  44, 10, 0xF43F5E, 5);
        tony_spr_box(2, TG.bx - 6,  TG.by - 6, 12, 12, 0xFACC15, LV_RADIUS_CIRCLE);
    } else if (g_tgame_id == 9) { /* Target Rush (shrinking neon bullseye) */
        TG.step++;
        int rate = (TG.score >= 25) ? 1 : 2; /* shrink every 2 ticks, then every 1 tick */
        if ((TG.step % rate) == 0) { TG.px--; }
        if (TG.px <= 6) {
            if (--TG.aux <= 0) { TG.over = 1; return; }
            tony_rand_ring_pt(16, 44, &TG.bx, &TG.by);
            TG.px = 34;
        }
        int r0 = TG.px;
        int r1 = (r0 * 55) / 100;
        int r2 = (r0 * 25) / 100;
        if (r1 < 4) { r1 = 4; }
        if (r2 < 2) { r2 = 2; }
        tony_spr_box(0, TG.bx - r0, TG.by - r0, r0 * 2, r0 * 2, 0xF43F5E, LV_RADIUS_CIRCLE);
        tony_spr_box(1, TG.bx - r1, TG.by - r1, r1 * 2, r1 * 2, 0xFACC15, LV_RADIUS_CIRCLE);
        tony_spr_box(2, TG.bx - r2, TG.by - r2, r2 * 2, r2 * 2, 0xFFFFFF, LV_RADIUS_CIRCLE);
    } else if (g_tgame_id == 10) { /* Core Shield (360-degree round meteor defense) */
        int spd = 30 + (TG.score > 20 ? 12 : (TG.score / 2)); /* fixed-point inward step */
        for (int i = 0; i < 3; i++) {
            TG.x[i] += (TG.v[i] * spd) / 100;
            TG.y[i] += (TG.f[i] * spd) / 100;
            int mx = TG.x[i] >> 4, my = TG.y[i] >> 4;
            int sdx = mx - TG.px, sdy = my - TG.py;
            int cdx = mx - 120,   cdy = my - 120;
            int respawn = 0;
            if (sdx * sdx + sdy * sdy <= 484) { /* blocked by shield! */
                TG.score++;
                respawn = 1;
            } else if (cdx * cdx + cdy * cdy <= 324) { /* hit center core! */
                if (--TG.aux <= 0) { TG.over = 1; return; }
                respawn = 1;
            }
            if (respawn) {
                tony_spawn_meteor(i, 104, 18);
                mx = TG.x[i] >> 4; my = TG.y[i] >> 4;
            }
            tony_spr_box(2 + i, mx - 7, my - 7, 14, 14, 0xEF4444, LV_RADIUS_CIRCLE);
        }
        tony_spr_box(0, 108, 108, 24, 24, 0x38BDF8, LV_RADIUS_CIRCLE);
        tony_spr_box(1, TG.px - 11, TG.py - 11, 22, 22, 0x4ADE80, LV_RADIUS_CIRCLE);
    } else if (g_tgame_id == 11) { /* 11: Jump Run (Dino-style endless runner with double-jump) */
        TG.vy += 1;
        TG.py += TG.vy;
        if (TG.py >= 148) {
            TG.py = 148;
            TG.vy = 0;
            TG.step = 0; /* landed: reset double-jump */
        }
        int spd = (TG.score >= 15) ? 6 : ((TG.score >= 6) ? 5 : 4);
        for (int i = 0; i < 2; i++) {
            TG.x[i] -= spd;
            if (TG.x[i] < 12) {
                int other = TG.x[i ^ 1];
                int nx = 228 + (int)(tony_rand() % 64);
                if (nx < other + 108) { nx = other + 108; }
                TG.x[i] = nx;
                TG.f[i] = (TG.score >= 4 && (tony_rand() % 3 == 0)) ? 1 : 0;
                TG.score++;
            }
            int oy = TG.f[i] ? 114 : 144;
            int oh = TG.f[i] ? 14  : 22;
            if (TG.x[i] < 80 && TG.x[i] + 14 > 64 &&
                TG.py + 18 > oy && TG.py < oy + oh) {
                TG.over = 1; return;
            }
            if (TG.x[i] >= 18 && TG.x[i] <= 216) {
                tony_spr_box(2 + i, TG.x[i], oy, 14, oh, TG.f[i] ? 0xFACC15 : 0xEF4444, 4);
            } else {
                lv_obj_add_flag(g_tspr[2 + i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        /* Ground line + runner */
        tony_spr_box(0, 26, 166, 188, 4, 0x475569, 2);
        tony_spr_box(1, 64, TG.py, 18, 18, 0x4ADE80, 5);
    } else if (g_tgame_id == 12) { /* 12: Ice Climber (Icy Tower style!) */
        TG.px += (TG.tx - TG.px) / 2;
        if (TG.px < 48) { TG.px = 48; }
        if (TG.px > 192) { TG.px = 192; }
        int prev_y = TG.py;
        TG.vy += 1;
        if (TG.vy > 8) { TG.vy = 8; }
        TG.py += TG.vy;
        /* Bounce off ice platforms when falling */
        if (TG.vy > 0) {
            for (int i = 0; i < 5; i++) {
                if (prev_y + 16 <= TG.y[i] + 6 && TG.py + 16 >= TG.y[i] &&
                    TG.px + 8 >= TG.x[i] - 25 && TG.px - 8 <= TG.x[i] + 25) {
                    TG.py = TG.y[i] - 16;
                    TG.vy = -10;
                    break;
                }
            }
        }
        /* Scroll camera up as climber rises above y=104 */
        if (TG.py < 104) {
            int dy = 104 - TG.py;
            TG.py = 104;
            int min_y = 240;
            for (int i = 0; i < 5; i++) {
                TG.y[i] += dy;
                if (TG.y[i] < min_y) { min_y = TG.y[i]; }
            }
            for (int i = 0; i < 5; i++) {
                if (TG.y[i] > 218) {
                    TG.y[i] = min_y - 38;
                    min_y = TG.y[i];
                    TG.x[i] = 68 + (int)(tony_rand() % 104);
                    TG.v[i] = (tony_rand() & 1) ? 1 : -1;
                    TG.score++;
                }
            }
        }
        if (TG.py > 224) { TG.over = 1; return; }
        /* Moving ice platforms after score 10 */
        for (int i = 0; i < 5; i++) {
            if (TG.score >= 10 && TG.v[i]) {
                TG.x[i] += TG.v[i];
                if (TG.x[i] < 64 || TG.x[i] > 176) { TG.v[i] = -TG.v[i]; }
            }
            if (TG.y[i] >= 26 && TG.y[i] <= 212) {
                tony_spr_box(1 + i, TG.x[i] - 23, TG.y[i], 46, 8, (TG.score >= 10) ? 0x38BDF8 : 0x7DD3FC, 4);
            } else {
                lv_obj_add_flag(g_tspr[1 + i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        tony_spr_box(0, TG.px - 8, TG.py, 16, 16, 0xF8FAFC, 5);
    } else if (g_tgame_id == 13) { /* 13: Laser Tunnel */
        TG.px += (TG.tx - TG.px) / 2;
        if (TG.px < 46) { TG.px = 46; }
        if (TG.px > 194) { TG.px = 194; }
        int spd = (TG.score >= 15) ? 5 : ((TG.score >= 6) ? 4 : 3);
        int half_gap = (TG.score >= 18) ? 22 : ((TG.score >= 8) ? 25 : 28);
        for (int i = 0; i < 3; i++) {
            TG.y[i] += spd;
            if (TG.y[i] > 218) {
                TG.y[i] = 24;
                TG.x[i] = 74 + (int)(tony_rand() % 92);
                TG.score++;
            }
            if (TG.y[i] >= 164 && TG.y[i] <= 184) {
                if (TG.px - 7 < TG.x[i] - half_gap || TG.px + 7 > TG.x[i] + half_gap) {
                    TG.over = 1; return;
                }
            }
            int gy = TG.y[i];
            int lw = (TG.x[i] - half_gap) - 16;
            int rx = TG.x[i] + half_gap;
            int rw = 224 - rx;
            if (gy >= 28 && gy <= 208) {
                if (lw > 4) { tony_spr_box(1 + i * 2, 16, gy, lw, 10, 0xEF4444, 4); }
                else { lv_obj_add_flag(g_tspr[1 + i * 2], LV_OBJ_FLAG_HIDDEN); }
                if (rw > 4) { tony_spr_box(2 + i * 2, rx, gy, rw, 10, 0xEF4444, 4); }
                else { lv_obj_add_flag(g_tspr[2 + i * 2], LV_OBJ_FLAG_HIDDEN); }
            } else {
                lv_obj_add_flag(g_tspr[1 + i * 2], LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(g_tspr[2 + i * 2], LV_OBJ_FLAG_HIDDEN);
            }
        }
        tony_spr_box(0, TG.px - 7, 170, 14, 14, 0x38BDF8, LV_RADIUS_CIRCLE);
    } else if (g_tgame_id == 14) { /* 14: Meteor Blast */
        TG.px += (TG.tx - TG.px) / 2;
        if (TG.px < 54) { TG.px = 54; }
        if (TG.px > 186) { TG.px = 186; }
        /* Auto-fire laser bolt upward */
        if (TG.by < 26) {
            TG.bx = TG.px;
            TG.by = 172;
        } else {
            TG.by -= 11;
        }
        for (int i = 0; i < 4; i++) {
            TG.y[i] += TG.v[i];
            /* Laser hit check */
            if (TG.by > 26 && TG.bx >= TG.x[i] - 12 && TG.bx <= TG.x[i] + 12 &&
                TG.by <= TG.y[i] + 14 && TG.by + 12 >= TG.y[i] - 8) {
                TG.score += 2;
                TG.by = -20;
                TG.y[i] = 20;
                TG.x[i] = 56 + (int)(tony_rand() % 128);
            } else if (TG.y[i] > 196 || (TG.y[i] >= 170 && TG.x[i] >= TG.px - 18 && TG.x[i] <= TG.px + 18)) {
                if (--TG.aux <= 0) { TG.over = 1; return; }
                TG.y[i] = 20;
                TG.x[i] = 56 + (int)(tony_rand() % 128);
            }
            if (TG.y[i] >= 24 && TG.y[i] <= 204) {
                tony_spr_box(2 + i, TG.x[i] - 8, TG.y[i] - 8, 16, 16, (i & 1) ? 0xA855F7 : 0xF43F5E, LV_RADIUS_CIRCLE);
            } else {
                lv_obj_add_flag(g_tspr[2 + i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        tony_spr_box(0, TG.px - 13, 180, 26, 10, 0x38BDF8, 5);
        if (TG.by >= 26) { tony_spr_box(1, TG.bx - 2, TG.by, 4, 12, 0xFACC15, 2); }
        else { lv_obj_add_flag(g_tspr[1], LV_OBJ_FLAG_HIDDEN); }
    } else { /* 15: Gravity Flip */
        int target_y = TG.started ? 70 : 154;
        if (TG.py < target_y) { TG.py += 12; if (TG.py > target_y) { TG.py = target_y; } }
        else if (TG.py > target_y) { TG.py -= 12; if (TG.py < target_y) { TG.py = target_y; } }
        int spd = (TG.score >= 16) ? 6 : ((TG.score >= 7) ? 5 : 4);
        for (int i = 0; i < 3; i++) {
            TG.x[i] -= spd;
            if (TG.x[i] < 18) {
                int max_x = 180;
                for (int j = 0; j < 3; j++) { if (TG.x[j] > max_x) { max_x = TG.x[j]; } }
                TG.x[i] = max_x + 76 + (int)(tony_rand() % 36);
                TG.f[i] = (int)(tony_rand() & 1);
                TG.score++;
            }
            int sy = TG.f[i] ? 70 : 152;
            if (TG.x[i] < 78 && TG.x[i] + 14 > 64 &&
                TG.py + 16 > sy && TG.py < sy + 18) {
                TG.over = 1; return;
            }
            if (TG.x[i] >= 24 && TG.x[i] <= 208) {
                tony_spr_box(3 + i, TG.x[i], sy, 14, 18, TG.f[i] ? 0xFACC15 : 0xF43F5E, 4);
            } else {
                lv_obj_add_flag(g_tspr[3 + i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        tony_spr_box(0, 36, 66,  168, 4, 0x475569, 2); /* top rail */
        tony_spr_box(1, 36, 170, 168, 4, 0x475569, 2); /* bottom rail */
        tony_spr_box(2, 64, TG.py, 16, 16, 0x38BDF8, 5);
    }

    if (shown_score != TG.score) {
        shown_score = TG.score;
        lv_label_set_text_fmt(g_tplay_score, "%d", TG.score);
    }
    if (shown_aux == TG.aux) { return; }
    shown_aux = TG.aux;
    if (g_tgame_id == 0 || g_tgame_id == 6) {
        lv_label_set_text_fmt(g_tplay_aux, "%ds", TG.aux);
    } else if (g_tgame_id == 3 || g_tgame_id == 8 || g_tgame_id == 9 || g_tgame_id == 10 || g_tgame_id == 14) {
        lv_label_set_text_fmt(g_tplay_aux, "HP %d", TG.aux);
    }
}

static void tony_play_touch_cb(lv_event_t *e)
{
    lv_indev_t *in = lv_indev_get_act();
    if (!in) { return; }
    lv_point_t pt;
    lv_indev_get_point(in, &pt);
    lv_event_code_t code = lv_event_get_code(e);

    /* Continuous drag support for paddle, ship, climber, and 360-degree shield games */
    if (code == LV_EVENT_PRESSING) {
        if (TG.over) { return; }
        if (g_tgame_id == 3 || g_tgame_id == 5 || g_tgame_id == 8 ||
            g_tgame_id == 12 || g_tgame_id == 13 || g_tgame_id == 14) {
            TG.tx = pt.x < 46 ? 46 : (pt.x > 194 ? 194 : pt.x);
        } else if (g_tgame_id == 7) {
            TG.tx = pt.x < 44 ? 44 : (pt.x > 196 ? 196 : pt.x);
            TG.ty = pt.y < 44 ? 44 : (pt.y > 196 ? 196 : pt.y);
        } else if (g_tgame_id == 10) {
            tony_aim_shield(pt.x, pt.y);
        }
        return;
    }

    if (TG.over) { tony_game_start(g_tgame_id); return; }

    if (g_tgame_id == 0) {
        for (int i = 0; i < 6; i++) {
            int dx = pt.x - TG.x[i], dy = pt.y - TG.y[i];
            if (dx * dx + dy * dy <= 784) {
                TG.score++;
                TG.y[i] = 248;
                TG.x[i] = 44 + (int)(tony_rand() % 130);
                break;
            }
        }
    } else if (g_tgame_id == 1) {
        TG.started = 1;
    } else if (g_tgame_id == 2) {
        TG.started = 1; TG.vy = -5;
    } else if (g_tgame_id == 3 || g_tgame_id == 5 || g_tgame_id == 8 ||
               g_tgame_id == 12 || g_tgame_id == 13 || g_tgame_id == 14) {
        TG.tx = pt.x < 46 ? 46 : (pt.x > 194 ? 194 : pt.x);
    } else if (g_tgame_id == 4 && !TG.showing) {
        int q = (pt.x >= 120 ? 1 : 0) + (pt.y >= 120 ? 2 : 0);
        TG.bx = q; TG.t_last = timer_get_ms() + 200;
        if (q == TG.seq[TG.step]) {
            TG.step++;
            if (TG.step >= TG.seq_len) {
                TG.score++;
                if (TG.seq_len < 16) { TG.seq[TG.seq_len++] = (u8)(tony_rand() & 3); }
                TG.showing = 1; TG.show_idx = -1; TG.t_next = timer_get_ms() + 500;
            }
        } else { TG.over = 1; }
    } else if (g_tgame_id == 6 && TG.bx >= 0) {
        static const int mx[6] = {120, 170, 170, 120, 70, 70};
        static const int my[6] = {68,  97,  155, 184, 155, 97};
        int dx = pt.x - mx[TG.bx], dy = pt.y - my[TG.bx];
        if (dx * dx + dy * dy <= 900) {
            TG.score++; TG.bx = -1; TG.t_next = timer_get_ms() + 180;
        }
    } else if (g_tgame_id == 7) {
        TG.tx = pt.x < 44 ? 44 : (pt.x > 196 ? 196 : pt.x);
        TG.ty = pt.y < 44 ? 44 : (pt.y > 196 ? 196 : pt.y);
    } else if (g_tgame_id == 9) { /* Target Rush tap */
        int dx = pt.x - TG.bx, dy = pt.y - TG.by;
        int hit_r = TG.px + 14;
        if (dx * dx + dy * dy <= hit_r * hit_r) {
            TG.score += (TG.px >= 24) ? 3 : ((TG.px >= 15) ? 2 : 1);
            tony_rand_ring_pt(16, 44, &TG.bx, &TG.by);
            TG.px = 34;
        }
    } else if (g_tgame_id == 10) { /* Core Shield tap/aim */
        tony_aim_shield(pt.x, pt.y);
    } else if (g_tgame_id == 11) { /* Jump Run: jump + double-jump */
        if (TG.step < 2) {
            TG.vy = -9;
            TG.step++;
        }
    } else if (g_tgame_id == 15) { /* Gravity Flip */
        TG.started ^= 1;
    }
}

/* --- Gallery / Menu / Shade / Settings / Power Callbacks ----------------- */
static void tony_refresh_games_list(void)
{
    static const char *const gnames[16] = {
        "Balloon Pop", "Tower Stack", "Flappy Dot", "Catch Stars",
        "Color Ring",  "Brick Breaker", "Whack-a-Mole", "Space Dodge",
        "Neon Pong",   "Target Rush", "Core Shield", "Jump Run",
        "Ice Climber", "Laser Tunnel", "Meteor Blast", "Gravity Flip"
    };
    static const u32 gcols[16] = {
        0x38BDF8, 0xF59E0B, 0x22C55E, 0xA855F7,
        0xEC4899, 0xF97316, 0x84CC16, 0x06B6D4,
        0xF43F5E, 0xFACC15, 0x38BDF8, 0x4ADE80,
        0x7DD3FC, 0xEF4444, 0xA855F7, 0x38BDF8
    };
    lv_label_set_text_fmt(g_tlbl_games_hdr, "Games  %d/4", g_tgames_page + 1);
    for (int i = 0; i < 4; i++) {
        int idx = g_tgames_page * 4 + i;
        lv_label_set_text(g_tlbl_games[i], gnames[idx]);
        lv_obj_set_style_border_color(g_tbtn_games[i], lv_color_hex(gcols[idx]), 0);
    }
    lv_label_set_text(g_tlbl_games_more, g_tgames_page < 3 ? "Next >" : "Page 1");
}
#endif

static void tony_ble_refresh(void)
{
    u8 on = g_ble_want_on ? 1 : 0;
    u8 conn = bt_rcsp_ble_conn_num() ? 1 : 0;
    const char *card_txt = !on ? (LV_SYMBOL_BLUETOOTH " Off") :
                           (conn ? (LV_SYMBOL_BLUETOOTH " Linked") : (LV_SYMBOL_BLUETOOTH " On"));
    u32 card_col = !on ? 0x64748B : (conn ? 0x4ADE80 : 0x38BDF8);
    if (g_tlbl_shade_ble) {
        lv_label_set_text(g_tlbl_shade_ble, card_txt);
        lv_obj_set_style_text_color(g_tlbl_shade_ble, lv_color_hex(card_col), 0);
    }
    const char *btn_txt = !on ? (LV_SYMBOL_BLUETOOTH " Off") :
                          (conn ? (LV_SYMBOL_BLUETOOTH " Link") : (LV_SYMBOL_BLUETOOTH " On"));
    u32 bg = !on ? 0x1E293B : (conn ? 0x0B2F26 : 0x172554);
    u32 bd = !on ? 0x475569 : (conn ? 0x4ADE80 : 0x38BDF8);
    if (g_tbtn_shade_ble && g_tlbl_shade_ble_btn) {
        lv_obj_set_style_bg_color(g_tbtn_shade_ble, lv_color_hex(bg), 0);
        lv_obj_set_style_border_color(g_tbtn_shade_ble, lv_color_hex(bd), 0);
        lv_label_set_text(g_tlbl_shade_ble_btn, btn_txt);
    }
    if (g_tbtn_set_ble && g_tlbl_set_ble_btn) {
        lv_obj_set_style_bg_color(g_tbtn_set_ble, lv_color_hex(bg), 0);
        lv_obj_set_style_border_color(g_tbtn_set_ble, lv_color_hex(bd), 0);
        lv_label_set_text(g_tlbl_set_ble_btn, btn_txt);
    }
}

static void tony_ble_toggle_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    u32 now = timer_get_ms();
    if ((u32)(now - g_tble_tog_ms) < 600UL) { return; }
    g_tble_tog_ms = now;
    if (g_ble_want_on) {
        g_ble_want_on = 0;
        g_tony_ble_req = 1;
    } else {
        g_tony_superband_mode = 1;
        g_ble_want_on = 1;
        g_tony_ble_req = 2;
    }
    tony_ble_refresh();
}

static void tony_refresh_shade(void)
{
    char clk[16];
    tony_fmt_clock(clk, sizeof(clk));
    lv_label_set_text(g_tlbl_shade_clk, clk);

    u8 pct = get_vbat_percent();
    if (pct > 100) { pct = 100; }
    u8 chg = get_charge_online_flag();
    u32 bcol = chg ? 0x38BDF8 : (pct >= 50 ? 0x4ADE80 : (pct >= 20 ? 0xFACC15 : 0xF87171));
    lv_label_set_text_fmt(g_tlbl_shade_bat, "%s %u%%",
        chg ? LV_SYMBOL_CHARGE : LV_SYMBOL_BATTERY_3, (unsigned)pct);
    lv_obj_set_style_text_color(g_tlbl_shade_bat, lv_color_hex(bcol), 0);
    if (g_tbar_shade_bat) {
        int bw = (pct * 150 + 50) / 100;
        if (bw < 6 && pct > 0) { bw = 6; }
        lv_obj_set_width(g_tbar_shade_bat, bw);
        lv_obj_set_style_bg_color(g_tbar_shade_bat, lv_color_hex(bcol), 0);
    }

    tony_ble_refresh();

    lv_label_set_text_fmt(g_tlbl_shade_info, "Free %uK  |  %u/6 media",
        (unsigned)(tony_media_free_bytes() / 1024UL), (unsigned)g_tony_dir.count);
    if (g_tlbl_shade_br) {
        lv_label_set_text_fmt(g_tlbl_shade_br, LV_SYMBOL_EYE_OPEN " %u%%",
            (unsigned)g_bright_pct[g_bright_idx]);
    }
}

/* The SDK refreshes again at the end of lv_timer_handler. The gallery
 * screen handles touch only, except while showing upload or lock overlays. */
int tony_gallery_owns_panel(void)
{
    return g_tscr_gal && lv_scr_act() == g_tscr_gal &&
           lv_obj_has_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN) &&
           (!g_tlock_card || lv_obj_has_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN));
}

static void tony_lock_card_set(u32 col, const char *ttl, const char *sub, int bw, u32 hide_delay_ms)
{
    if (!g_tlock_card) { return; }
    photo_resume();
    lv_color_t c = lv_color_hex(col);
    lv_obj_set_style_border_color(g_tlock_ring, c, 0);
    lv_obj_set_style_border_color(g_tlock_shackle, c, 0);
    lv_obj_set_style_bg_color(g_tlock_body, c, 0);
    lv_obj_set_style_text_color(g_tlbl_lock_ttl, c, 0);
    lv_label_set_text(g_tlbl_lock_ttl, ttl);
    lv_label_set_text(g_tlbl_lock_sub, sub);
    if (bw < 0) { bw = 0; }
    if (bw > 136) { bw = 136; }
    lv_obj_set_width(g_tbar_lock, bw);
    lv_obj_clear_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN);
    g_tlock_hide_ms = hide_delay_ms ? (timer_get_ms() + hide_delay_ms) : 0;
}

static void tony_lock_card_hide(u8 redraw)
{
    g_tlock_hide_ms = 0;
    g_tlock_holding = 0;
    if (g_tlock_card && !lv_obj_has_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN);
        if (redraw) { g_tmedia_need_draw = 1; }
    }
}

static void tony_lock_show_hint(void)
{
    tony_lock_card_set(0xFACC15, "Screen Locked", "Hold Home 1.5s", 0, 2400UL);
}

static void tony_photo_pressed(lv_event_t *e)
{
    (void)e;
    photo_resume();
}

static void tony_photo_power_tick(void)
{
    u32 idle = lv_disp_get_inactive_time(NULL);
    /* Auto Lock: lock touch after 10s idle on Home screen (photo or video). */
    if (g_tony_autolock_en && !g_tony_touch_locked &&
        g_tpage == TONY_PAGE_GALLERY &&
        !g_tony_rx_active && !g_tony_find_active && !g_on_update_scr && !g_badge_update_active &&
        idle >= 10000UL) {
        g_tony_touch_locked = 1;
        tony_lock_show_hint();
        return;
    }
    int is_still_photo = (g_tpage == TONY_PAGE_GALLERY && tony_gallery_owns_panel() &&
                          (g_tgallery_idx < TONY_BUILTIN_WP_COUNT ||
                           (g_tgallery_idx < TONY_BUILTIN_WP_COUNT + g_tony_dir.count &&
                            g_tony_dir.items[g_tgallery_idx - TONY_BUILTIN_WP_COUNT].kind == 2)));
    /* Keep interactive UI screens (Menu, Shade, Settings, Games) at full CPU speed
     * so every tap feels instant; release max CPU clock only on idle Home still photos. */
    if (!is_still_photo ||
        g_tmedia_need_draw || g_tony_rx_active || g_tony_media_dirty ||
        g_tony_find_active || g_tony_dbg_cmd || g_on_update_scr || g_badge_update_active ||
        idle < 3000) {
        photo_resume();
        return;
    }
    if (!photo_clock_released && clock_unlock("ui_show") == 0) {
        photo_clock_released = 1;
    }
    g_badge_idle_slow = 1;
    /* In Always On mode, never dim the backlight; CPU still runs low-power. */
    if (g_tony_sleep_idx == 0) { return; }
    /* Never brighten a deliberately dim setting. Only write on changes. */
    u8 cap = idle >= 10000 ? 10 : (idle >= 4000 ? 30 : 100);
    u8 level = g_bright_pct[g_bright_idx];
    if (level > cap && photo_dimmed != cap) {
        lcd_drv_backlight_ctrl(cap);
        photo_dimmed = cap;
    }
}

static u32 g_tavi_due;
static u32 g_tavi_period;

static u32 tony_avi_period_ms(const tony_media_item_t *it)
{
    /* Standard RIFF AVI starts with LIST hdrl, then avih.dwMicroSecPerFrame. */
    u8 h[12];
    if (it->len >= 36) {
        if (tzflash_read(h, sizeof(h), it->off + 24) < 0) { return 33; }
        if (memcmp(h, "avih", 4) == 0) {
            u32 us = h[8] | ((u32)h[9] << 8) | ((u32)h[10] << 16) | ((u32)h[11] << 24);
            if (us >= 33333 && us <= 1000000) { return (us + 500) / 1000; }
        }
    }
    return 33;
}

static void tony_draw_current_media(void)
{
    u8 total = (u8)(TONY_BUILTIN_WP_COUNT + g_tony_dir.count);
    u8 idx = (u8)(g_tgallery_idx % total);
    if (idx < TONY_BUILTIN_WP_COUNT) {
#ifdef OPENBADGE_PLAIN_BACKGROUND
        static u16 row[240] __attribute__((aligned(4)));
        for (int x = 0; x < 240; ++x) { row[x] = 0x1842; }
        for (int y = 0; y < 240; ++y) {
            lcd_wait_busy();
            lcd_set_draw_area(0, 239, y, y);
            lcd_draw_kistart((u8 *)row, 0, 239, y, y);
        }
        lcd_wait_busy();
#else
        tony_draw_mem_jpeg(g_tony_wp_data[idx], g_tony_wp_len[idx]);
#endif
    } else {
        const tony_media_item_t *it = &g_tony_dir.items[idx - TONY_BUILTIN_WP_COUNT];
        if (it->kind == 2) {
            tony_draw_flash_jpeg(it->off, it->len);
        } else if (it->kind == 1) {
            u32 now = timer_get_ms();
            if (g_tavi_cursor == 12) {
                g_tavi_period = tony_avi_period_ms(it);
                g_tavi_due = now;
            } else if ((int)(now - g_tavi_due) < 0) { return; }
            g_tavi_due += g_tavi_period;
            if ((int)(now - g_tavi_due) >= 0) { g_tavi_due = now + g_tavi_period; }
            u32 faddr = 0, flen = 0;
            if (tony_avi_next_frame(it, &g_tavi_cursor, &faddr, &flen) == 0) {
                tony_draw_flash_avi_frame(faddr, flen);
            }
        }
    }
}

extern int badge_volume_preview(void);
static lv_obj_t *g_volume_label, *g_delete_button;

static void tony_touch_unlock(void)
{
    g_tony_touch_locked = 0;
    g_tlock_holding = 0;
    photo_resume();
    lv_disp_trig_activity(NULL);
    tony_lock_card_set(0x4ADE80, "Unlocked", "Touch Ready", 136, 650UL);
    if (app_audio_get_volume(APP_AUDIO_STATE_WTONE) > 0 &&
        !app_audio_get_mute_state(APP_AUDIO_STATE_WTONE)) {
        badge_volume_preview();
    }
}

static void tony_autolock_refresh(void)
{
    if (g_tlbl_set_lck) {
        lv_label_set_text(g_tlbl_set_lck, g_tony_autolock_en ? "Lock On" : "Lock");
    }
    if (g_tbtn_set_lck) {
        lv_obj_set_style_bg_color(g_tbtn_set_lck, lv_color_hex(g_tony_autolock_en ? 0x0B2F26 : 0x1E293B), 0);
        lv_obj_set_style_border_color(g_tbtn_set_lck, lv_color_hex(g_tony_autolock_en ? 0x4ADE80 : 0x475569), 0);
    }
}

static void tony_autolock_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    photo_resume();
    g_tony_autolock_en ^= 1;
    if (!g_tony_autolock_en && g_tony_touch_locked) { tony_touch_unlock(); tony_lock_card_hide(0); }
    tony_autolock_refresh();
    if (g_tlbl_set_hdr) {
        lv_label_set_text(g_tlbl_set_hdr, g_tony_autolock_en ? "Lock: 10s / Hold Home" : LV_SYMBOL_SETTINGS " Settings");
    }
}

static void tony_sleep_refresh(void)
{
    static const char *const lbl[4] = { "Always", "20s", "60s", "5m" };
    if (g_tlbl_set_slp) { lv_label_set_text(g_tlbl_set_slp, lbl[g_tony_sleep_idx & 3]); }
    if (g_tbtn_set_slp) {
        u8 a = (g_tony_sleep_idx == 0);
        lv_obj_set_style_bg_color(g_tbtn_set_slp, lv_color_hex(a ? 0x2E230B : 0x172554), 0);
        lv_obj_set_style_border_color(g_tbtn_set_slp, lv_color_hex(a ? 0xFACC15 : 0x38BDF8), 0);
    }
}

static void tony_sleep_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    photo_resume();
    g_tony_sleep_idx = (u8)((g_tony_sleep_idx + 1) & 3);
    tony_sleep_refresh();
}

static void tony_brightness_refresh(void)
{
    u8 pct = g_bright_pct[g_bright_idx];
    if (g_tlbl_set_br) {
        lv_label_set_text_fmt(g_tlbl_set_br, "Bright %u%%", (unsigned)pct);
    }
    if (g_tbar_set_br) {
        int w = (pct * 82 + 50) / 100;
        if (w < 6) { w = 6; }
        lv_obj_set_width(g_tbar_set_br, w);
    }
    if (g_tlbl_shade_br) {
        lv_label_set_text_fmt(g_tlbl_shade_br, LV_SYMBOL_EYE_OPEN " %u%%", (unsigned)pct);
    }
}

static void tony_volume_update(int direction)
{
    int max = volume_ioc_get_max_level("Vol_SysTone");
    if (max <= 0) {
        lv_label_set_text(g_volume_label, "Sound N/A");
        if (g_tbar_set_vol) { lv_obj_set_width(g_tbar_set_vol, 0); }
        return;
    }
    int value = app_audio_get_volume(APP_AUDIO_STATE_WTONE);
    if (direction) { value += direction * ((max + 9) / 10); }
    if (value < 0) { value = 0; }
    if (value > max) { value = max; }
    if (direction) {
        app_audio_set_volume(APP_AUDIO_STATE_WTONE, value, 1);
        app_audio_set_mute_state(APP_AUDIO_STATE_WTONE, !value);
        if (value && badge_volume_preview() < 0) { tony_dbg_log("Tone unavailable"); }
    }
    int pct = (value * 100 + max / 2) / max;
    if (pct == 0) { lv_label_set_text(g_volume_label, "Muted"); }
    else { lv_label_set_text_fmt(g_volume_label, "Vol %d%%", pct); }
    if (g_tbar_set_vol) {
        int w = (pct * 82 + 50) / 100;
        if (w < 6 && pct > 0) { w = 6; }
        lv_obj_set_width(g_tbar_set_vol, w);
    }
}

static void tony_volume_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    photo_resume();
    tony_volume_update(lv_event_get_user_data(e) ? 1 : -1);
}

static void tony_show_page_raw(tony_page_t p, u8 push_hist)
{
#ifdef OPENBADGE_NO_GAMES
    if (p == TONY_PAGE_GAMES || p == TONY_PAGE_PLAY) { p = TONY_PAGE_MENU; }
#endif
    photo_resume();
    if (g_tpage == TONY_PAGE_FLASHLIGHT && p != TONY_PAGE_FLASHLIGHT) {
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
    }
    if (p == TONY_PAGE_GALLERY) { lv_disp_trig_activity(NULL); }
    if (push_hist && p != g_tpage && p != TONY_PAGE_GALLERY) {
        if (g_thist_sp < 8) { g_thist[g_thist_sp++] = g_tpage; }
    }
    if (p == TONY_PAGE_GALLERY) { g_thist_sp = 0; }
    g_tpage = p;
    g_tony_cur_page = (u8)p;
    g_tpage_enter_ms = timer_get_ms();
    {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) { lv_indev_wait_release(indev); }
    }
    tony_dbg_log("PAGE -> %u", (unsigned)p);
    g_tavi_cursor = 12;
    g_tslide_ms = timer_get_ms();

    if (p == TONY_PAGE_GALLERY || p == TONY_PAGE_SLIDESHOW) {
        tony_lock_card_hide(0);
        lv_scr_load(g_tscr_gal);
        if (g_tony_rx_active) { g_tmedia_need_draw = 1; return; }
        lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
        g_tmedia_need_draw = 0;
        tony_draw_current_media();
    } else if (p == TONY_PAGE_MENU) {
        char clk[16]; tony_fmt_clock(clk, sizeof(clk));
        lv_label_set_text_fmt(g_tlbl_menu_clk, "Tony\nE-Badge\n%s", clk);
        lv_scr_load(g_tscr_menu);
    } else if (p == TONY_PAGE_SHADE) {
        tony_refresh_shade();
        lv_scr_load(g_tscr_shade);
#ifndef OPENBADGE_NO_GAMES
    } else if (p == TONY_PAGE_GAMES) {
        tony_refresh_games_list();
        lv_scr_load(g_tscr_games);
    } else if (p == TONY_PAGE_PLAY) {
        lv_scr_load(g_tscr_play);
#endif
    } else if (p == TONY_PAGE_FLASHLIGHT) {
        lv_obj_set_style_bg_color(g_tscr_light, lv_color_white(), 0);
        lcd_drv_backlight_ctrl(100);
        lv_scr_load(g_tscr_light);
    } else if (p == TONY_PAGE_LIGHT) {
        static const u32 lcols[6] = {0xFFFFFF, 0xFF5E7E, 0x38BDF8, 0x4ADE80, 0xFACC15, 0xA855F7};
        lv_obj_set_style_bg_color(g_tscr_light, lv_color_hex(lcols[g_tlamp_idx % 6]), 0);
        lv_scr_load(g_tscr_light);
    } else if (p == TONY_PAGE_DELETE) {
        u32 idx = (u32)g_tgallery_idx - TONY_BUILTIN_WP_COUNT;
        lv_obj_add_flag(g_delete_button, LV_OBJ_FLAG_HIDDEN);
        if (!media_ready || media_readonly) {
            lv_label_set_text(g_tlbl_del_info, "Storage needs format\nReset media index?");
            lv_label_set_text(lv_obj_get_child(g_delete_button, 0), "Format");
            lv_obj_clear_flag(g_delete_button, LV_OBJ_FLAG_HIDDEN);
        } else if (idx >= g_tony_dir.count) {
            lv_label_set_text_fmt(g_tlbl_del_info, "Built-in image\nSwipe to your photo\n%u/6 stored", (unsigned)g_tony_dir.count);
        } else {
            const tony_media_item_t *it = &g_tony_dir.items[idx];
            lv_label_set_text_fmt(g_tlbl_del_info, "Delete %s %u?\n%u KiB | %u/6 stored",
                it->kind == 2 ? "photo" : "video", (unsigned)(idx + 1),
                (unsigned)(it->alloc / 1024), (unsigned)g_tony_dir.count);
            lv_label_set_text(lv_obj_get_child(g_delete_button, 0), "Delete");
            lv_obj_clear_flag(g_delete_button, LV_OBJ_FLAG_HIDDEN);
        }
        lv_scr_load(g_tscr_del);
    } else if (p == TONY_PAGE_SETTINGS) {
        if (g_tlbl_set_hdr) { lv_label_set_text(g_tlbl_set_hdr, LV_SYMBOL_SETTINGS " Settings"); }
        tony_brightness_refresh();
        tony_volume_update(0);
        tony_ble_refresh();
        tony_sleep_refresh();
        tony_autolock_refresh();
        lv_scr_load(g_tscr_set);
    } else if (p == TONY_PAGE_POWER) {
        lv_scr_load(g_tscr_pwr);
    } else if (p == TONY_PAGE_FIND) {
        lv_scr_load(g_tscr_find);
        g_tfind_start_ms = timer_get_ms();
        g_tfind_beep_ms = 0;
        /* Ensure Find alert is always audible even if volume defaulted to 0 */
        int max = volume_ioc_get_max_level("Vol_SysTone");
        if (max > 0 && app_audio_get_volume(APP_AUDIO_STATE_WTONE) <= 0) {
            app_audio_set_volume(APP_AUDIO_STATE_WTONE, (max * 6 + 5) / 10, 1);
            app_audio_set_mute_state(APP_AUDIO_STATE_WTONE, 0);
        }
        badge_volume_preview();
        g_tfind_beep_ms = timer_get_ms();
    }
}

static void tony_open_update(lv_event_t *e)
{
    /* Ignore gesture-bleed clicks right after switching screens (BLE remote passes e == NULL) */
    if (e && !tony_page_ready()) { return; }
    /* Switch cleanly from SuperBand BLE mode to DonutCatDev's verified RCSP OTA Update mode */
    if (badge_ble_battery_gate()) { return; }
    g_tony_superband_mode = 0;
    ble_off();
    update_open_cb(e);
}

static void tony_gal_gesture_cb(lv_event_t *e)
{
    if (g_tony_touch_locked) { tony_lock_show_hint(); return; }
    tony_lock_card_hide(0);
    lv_indev_t *in = lv_indev_get_act();
    lv_dir_t d = lv_indev_get_gesture_dir(in);
    u8 total = (u8)(TONY_BUILTIN_WP_COUNT + g_tony_dir.count);
    if (d == LV_DIR_BOTTOM) {
        g_tgal_swipe_ms = timer_get_ms();
        tony_show_page(TONY_PAGE_SHADE);
        return;
    }
    if ((d == LV_DIR_LEFT || d == LV_DIR_RIGHT) && total > 1) {
        g_tgal_swipe_ms = timer_get_ms();
        if (in) { lv_indev_wait_release(in); }
        photo_resume();
        if (d == LV_DIR_LEFT) { g_tgallery_idx = (u8)((g_tgallery_idx + 1) % total); }
        else { g_tgallery_idx = (u8)((g_tgallery_idx + total - 1) % total); }
        g_tavi_cursor = 12;
        g_tmedia_need_draw = 0;
        /* Brief backlight blank during 4-wire SPI GRAM write prevents half-old/half-new tear */
        lcd_drv_backlight_ctrl(0);
        tony_draw_current_media();
        lcd_wait_busy();
        os_time_dly(2);
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
        return;
    }
    (void)e;
}
static void tony_gal_tap_cb(lv_event_t *e)
{
    (void)e;
    if (g_tony_touch_locked) { tony_lock_show_hint(); return; }
    tony_lock_card_hide(0);
    /* Ignore tap immediately after swiping photos or entering Gallery */
    if (!tony_page_ready() || (timer_get_ms() - g_tgal_swipe_ms) < 260UL) { return; }
    tony_show_page(TONY_PAGE_MENU);
}
static void tony_shade_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    if (e && lv_event_get_code(e) == LV_EVENT_GESTURE) {
        lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
        if (d != LV_DIR_TOP && d != LV_DIR_RIGHT) { return; }
    }
    tony_show_page(TONY_PAGE_GALLERY);
}
static void tony_back_gesture_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
    if (d != LV_DIR_RIGHT) { return; }
    tony_go_back();
}
static void tony_menu_btn_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    int idx = (int)(size_t)lv_event_get_user_data(e);
    switch (idx) {
#ifndef OPENBADGE_NO_GAMES
    case 0: tony_show_page(TONY_PAGE_GAMES); break;
#endif
    case 1: tony_show_page(TONY_PAGE_SLIDESHOW); break;
    case 2: tony_show_page(TONY_PAGE_FLASHLIGHT); break;
    case 3: tony_show_page(TONY_PAGE_LIGHT); break;
    case 4: tony_show_page(TONY_PAGE_DELETE); break;
    case 5: tony_show_page(TONY_PAGE_SETTINGS); break;
    case 6: tony_open_update(e); break;
    case 7: tony_show_page(TONY_PAGE_POWER); break;
    default: tony_show_page(TONY_PAGE_GALLERY); break;
    }
}
static void tony_light_tap_cb(lv_event_t *e)
{
    (void)e;
    if (g_tpage == TONY_PAGE_LIGHT) {
        lv_point_t pt; lv_indev_get_point(lv_indev_get_act(), &pt);
        if (pt.x > 120) { g_tlamp_idx = (u8)((g_tlamp_idx + 1) % 6); tony_show_page(TONY_PAGE_LIGHT); return; }
    }
    tony_show_page(TONY_PAGE_MENU);
}
#ifndef OPENBADGE_NO_GAMES
static void tony_game_pick_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    int slot = (int)(size_t)lv_event_get_user_data(e);
    tony_game_start((u8)(g_tgames_page * 4 + slot));
}
static void tony_game_more_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    g_tgames_page = (u8)((g_tgames_page + 1) % 4);
    tony_refresh_games_list();
}
static void tony_game_exit_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    tony_show_page_raw(TONY_PAGE_GAMES, 0);
}
#endif
static void tony_del_ok_cb(lv_event_t *e)
{
    (void)e;
    if (!media_ready || media_readonly) {
        if (tony_media_reset() < 0) {
            lv_label_set_text(g_tlbl_del_info, "Format failed\nStorage busy or error");
            return;
        }
        g_tgallery_idx = 0;
        tony_show_page(TONY_PAGE_GALLERY);
        return;
    }
    if (g_tony_dir.count && g_tgallery_idx >= TONY_BUILTIN_WP_COUNT) {
        u32 up_idx = (u32)(g_tgallery_idx - TONY_BUILTIN_WP_COUNT);
        if (tony_media_delete(up_idx, 0) < 0) {
            lv_label_set_text(g_tlbl_del_info, "Not deleted\nStorage busy or error");
            return;
        }
        u8 total = (u8)(TONY_BUILTIN_WP_COUNT + g_tony_dir.count);
        if (g_tgallery_idx >= total) { g_tgallery_idx = 0; }
    }
    tony_show_page(TONY_PAGE_GALLERY);
}
static void tony_set_br_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    brightness_cb(e);
    tony_brightness_refresh();
}
static void tony_set_br_step_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    int dir = lv_event_get_user_data(e) ? 1 : -1;
    int next = (int)g_bright_idx + dir;
    if (next < 0) { next = 0; }
    if (next >= BADGE_BRIGHT_STEPS) { next = BADGE_BRIGHT_STEPS - 1; }
    if (next != (int)g_bright_idx) {
        g_bright_idx = (u8)next;
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
    }
    tony_brightness_refresh();
}
static void tony_find_stop_cb(lv_event_t *e)
{
    (void)e;
    g_tony_find_active = 0;
    tony_show_page(TONY_PAGE_GALLERY);
}
static void tony_pwr_restart_cb(lv_event_t *e) { if (e && !tony_page_ready()) { return; } ble_off(); cpu_reset(); }
static void tony_pwr_off_cb(lv_event_t *e)     { if (e && !tony_page_ready()) { return; } bg02_request_power_off(); }
static void tony_back_menu_cb(lv_event_t *e)   { if (e && !tony_page_ready()) { return; } tony_go_back(); }

static void tony_ui_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (g_on_update_scr || g_charge_active || g_warn_active || g_badge_locked) { return; }

    /* Handle remote BLE Debug Console commands safely inside LVGL task */
    if (g_tony_dbg_cmd) {
        u8 cmd = g_tony_dbg_cmd;
        g_tony_dbg_cmd = 0;
        if (cmd == 1) {
            tony_open_update(NULL);
            return;
        } else if (cmd == 2) {
            ble_off();
            cpu_reset();
            return;
        } else if (cmd == 3) {
            if (tony_media_reset() < 0) {
                tony_dbg_log("ERR: clear failed (busy or flash error)");
                return;
            }
            tony_dbg_log("OK: media cleared");
            g_tgallery_idx = 0;
            tony_show_page(TONY_PAGE_GALLERY);
            return;
        } else if (cmd == 4) {
            lv_mem_monitor_t m;
            lv_mem_monitor(&m);
            tony_dbg_log("STAT BAT=%u%%(%umV) LV=%uB/%u%% MEDIA=%u/%u FREE=%uK",
                (unsigned)get_vbat_percent(), (unsigned)get_vbat_value(),
                (unsigned)m.free_size, (unsigned)m.used_pct,
                (unsigned)g_tony_dir.count, (unsigned)TONY_MAX_ITEMS,
                (unsigned)(tony_media_free_bytes() / 1024UL));
        } else if (cmd >= 10 && cmd <= 21) {
            tony_show_page((tony_page_t)(cmd - 10));
            return;
        }
    }

    /* Handle SuperBand Find equipment (5s auto-dismiss + repeating beep) */
    if (g_tony_find_active && g_tpage != TONY_PAGE_FIND) {
        tony_show_page(TONY_PAGE_FIND);
        return;
    }
    if (g_tpage == TONY_PAGE_FIND) {
        u32 now = timer_get_ms();
        if (!g_tony_find_active || (u32)(now - g_tfind_start_ms) >= 5000UL) {
            g_tony_find_active = 0;
            tony_show_page(TONY_PAGE_GALLERY);
            return;
        }
        if ((u32)(now - g_tfind_beep_ms) >= 650UL) {
            g_tfind_beep_ms = now;
            badge_volume_preview();
        }
        return;
    }

    /* Handle completed SuperBand photo/video upload */
    if (g_tony_media_dirty) {
        g_tony_media_dirty = 0;
        if (g_tony_dir.count) { g_tgallery_idx = (u8)(TONY_BUILTIN_WP_COUNT + g_tony_dir.count - 1); }
        tony_show_page(TONY_PAGE_GALLERY);
    }

    /* Show upload progress overlay if SuperBand is pushing a file */
    {
        static int s_last_rx_pct = -1;
        if (g_tony_rx_active && g_tony_rx_expected) {
            if ((u32)(timer_get_ms() - g_tony_rx_last_ms) >= 6000UL) {
                tony_fitpro_rx_abort();
                s_last_rx_pct = -1;
                lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
                g_tmedia_need_draw = 1;
            } else {
                int pct = (int)((g_tony_rx_used * 100UL) / g_tony_rx_expected);
                if (pct != s_last_rx_pct) {
                    s_last_rx_pct = pct;
                    lv_label_set_text_fmt(g_tlbl_gal_rx, "SuperBand %d%%", pct);
                    lv_obj_clear_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
                }
                return;
            }
        } else if (!lv_obj_has_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN)) {
            s_last_rx_pct = -1;
            lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
            g_tmedia_need_draw = 1;
        }
    }

#ifndef OPENBADGE_NO_GAMES
    if (g_tpage == TONY_PAGE_PLAY) {
        tony_game_tick();
        return;
    }
#endif

    /* Keep live BLE connection & battery indicators fresh while Shade/Settings is open */
    if (g_tpage == TONY_PAGE_SHADE || g_tpage == TONY_PAGE_SETTINGS) {
        static u32 last_stat_ms;
        u32 now = timer_get_ms();
        if (now - last_stat_ms >= 500UL) {
            last_stat_ms = now;
            if (g_tpage == TONY_PAGE_SHADE) { tony_refresh_shade(); }
            else { tony_ble_refresh(); }
        }
        return;
    }

    if (g_tpage == TONY_PAGE_SHADE) {
        static u32 s_shade_ms = 0;
        u32 now = timer_get_ms();
        if (now - s_shade_ms >= 1000UL) {
            s_shade_ms = now;
            tony_refresh_shade();
        }
        return;
    }

    if (g_tpage == TONY_PAGE_GALLERY || g_tpage == TONY_PAGE_SLIDESHOW) {
        /* Live unlock progress loader while holding Home button (1.5s) */
        if (g_tony_touch_locked) {
            u16 hold = g_badge_home_hold_ms;
            if (hold > 0) {
                int bw = (int)(((u32)hold * 136UL) / 1500UL);
                if (bw < 6) { bw = 6; }
                if (!g_tlock_holding) {
                    tony_lock_card_set(0x4ADE80, "Unlocking...", "Keep Holding Home", bw, 0);
                    g_tlock_holding = 1;
                } else {
                    photo_resume();
                    lv_obj_set_width(g_tbar_lock, bw);
                }
                return;
            } else if (g_tlock_holding) {
                g_tlock_holding = 0;
                tony_lock_show_hint();
            }
        }
        if (g_tlock_hide_ms && (int)(timer_get_ms() - g_tlock_hide_ms) >= 0) {
            tony_lock_card_hide(1);
        }
        u8 total = (u8)(TONY_BUILTIN_WP_COUNT + g_tony_dir.count);
        if (g_tpage == TONY_PAGE_SLIDESHOW && total > 1 &&
            timer_get_ms() - g_tslide_ms >= 3000UL) {
            g_tslide_ms = timer_get_ms();
            g_tgallery_idx = (u8)((g_tgallery_idx + 1) % total);
            g_tmedia_need_draw = 1;
            g_tavi_cursor = 12;
        }
        if (!tony_gallery_owns_panel()) { return; }
        u8 idx = (u8)(g_tgallery_idx % total);
        if (g_tmedia_need_draw || (idx >= TONY_BUILTIN_WP_COUNT &&
            g_tony_dir.items[idx - TONY_BUILTIN_WP_COUNT].kind == 1)) {
            g_tmedia_need_draw = 0;
            tony_draw_current_media();
        }
    }
}

static lv_obj_t *tony_mk_blur_bg(lv_obj_t *parent)
{
    lv_obj_t *img = lv_img_create(parent);
    lv_img_set_src(img, &g_tony_blur_dsc);
    lv_img_set_zoom(img, 1536); /* 40x40 * 6 = 240x240 pre-blurred frosted glass */
    lv_img_set_antialias(img, false); /* 4x faster render on CPU (source is already 2-pass blurred) */
    lv_obj_center(img);
    lv_obj_add_flag(img, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return img;
}

#define tony_mk_pill(parent, y, w, h, bg, txt, cb, ud) \
    tony_mk_tile((parent), 0, (y), (w), (h), (bg), (bg), (txt), (cb), (ud))

static lv_obj_t *tony_mk_tile(lv_obj_t *parent, int x_off, int y, int w, int h, u32 bg, u32 border, const char *txt, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_align(b, LV_ALIGN_TOP_MID, x_off, y);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_90, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
    lv_obj_set_style_radius(b, h / 2, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_outline_width(b, 0, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_GESTURE_BUBBLE);
    if (cb) { lv_obj_add_event_cb(b, cb, LV_EVENT_SHORT_CLICKED, ud); }
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *tony_mk_card(lv_obj_t *parent, int y, int w, int h)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_size(c, w, h);
    lv_obj_align(c, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(c, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_80, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(0x334155), 0);
    lv_obj_set_style_radius(c, 16, 0);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_add_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return c;
}

static lv_obj_t *tony_mk_bar(lv_obj_t *parent, int y, int w, int h, u32 fill_col)
{
    lv_obj_t *trk = lv_obj_create(parent);
    lv_obj_set_size(trk, w, h);
    lv_obj_align(trk, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_clear_flag(trk, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(trk, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(trk, 0, 0);
    lv_obj_set_style_radius(trk, h / 2, 0);
    lv_obj_set_style_pad_all(trk, 0, 0);
    lv_obj_t *fill = lv_obj_create(trk);
    lv_obj_set_size(fill, w / 2, h);
    lv_obj_align(fill, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_clear_flag(fill, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(fill, lv_color_hex(fill_col), 0);
    lv_obj_set_style_border_width(fill, 0, 0);
    lv_obj_set_style_radius(fill, h / 2, 0);
    return fill;
}

static lv_obj_t *tony_mk_step_btn(lv_obj_t *parent, lv_align_t align, int x_off, u32 border, const char *sym, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, 30, 30);
    lv_obj_align(b, align, x_off, 0);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(border), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_outline_width(b, 0, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_GESTURE_BUBBLE);
    if (cb) { lv_obj_add_event_cb(b, cb, LV_EVENT_SHORT_CLICKED, ud); }
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, sym);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *tony_mk_scr(u32 bg, int blur, lv_event_cb_t gest)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s, lv_color_hex(bg), 0);
    if (gest) { lv_obj_add_event_cb(s, gest, LV_EVENT_GESTURE, NULL); }
    if (blur) { tony_mk_blur_bg(s); }
    return s;
}

static void tony_ui_build(void)
{
    tony_media_init();

    /* 1. Gallery / Home screen (solid opaque black so LVGL never flushes uninitialized snow) */
    g_tscr_gal = tony_mk_scr(0x000000, 0, tony_gal_gesture_cb);
    lv_obj_set_style_bg_opa(g_tscr_gal, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(g_tscr_gal, tony_photo_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_tscr_gal, tony_gal_tap_cb, LV_EVENT_SHORT_CLICKED, NULL);
    g_tlbl_gal_rx = lv_label_create(g_tscr_gal);
    lv_obj_set_style_text_color(g_tlbl_gal_rx, lv_color_white(), 0);
    lv_obj_set_style_bg_color(g_tlbl_gal_rx, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_tlbl_gal_rx, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(g_tlbl_gal_rx, 6, 0);
    lv_obj_set_style_radius(g_tlbl_gal_rx, 10, 0);
    lv_obj_align(g_tlbl_gal_rx, LV_ALIGN_BOTTOM_MID, 0, -24);
    lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);

    /* Full-screen frosted-glass Auto Lock overlay with padlock badge & progress loader */
    g_tlock_card = lv_obj_create(g_tscr_gal);
    lv_obj_set_size(g_tlock_card, 240, 240);
    lv_obj_center(g_tlock_card);
    lv_obj_clear_flag(g_tlock_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(g_tlock_card, lv_color_hex(0x070D1F), 0);
    lv_obj_set_style_border_width(g_tlock_card, 0, 0);
    lv_obj_set_style_radius(g_tlock_card, 0, 0);
    lv_obj_set_style_pad_all(g_tlock_card, 0, 0);
    tony_mk_blur_bg(g_tlock_card);

    g_tlock_ring = lv_obj_create(g_tlock_card);
    lv_obj_set_size(g_tlock_ring, 56, 56);
    lv_obj_align(g_tlock_ring, LV_ALIGN_TOP_MID, 0, 38);
    lv_obj_clear_flag(g_tlock_ring, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(g_tlock_ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(g_tlock_ring, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_bg_opa(g_tlock_ring, LV_OPA_80, 0);
    lv_obj_set_style_border_width(g_tlock_ring, 2, 0);
    lv_obj_set_style_border_color(g_tlock_ring, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_pad_all(g_tlock_ring, 0, 0);

    g_tlock_shackle = lv_obj_create(g_tlock_ring);
    lv_obj_set_size(g_tlock_shackle, 14, 14);
    lv_obj_align(g_tlock_shackle, LV_ALIGN_CENTER, 0, -6);
    lv_obj_clear_flag(g_tlock_shackle, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(g_tlock_shackle, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(g_tlock_shackle, 3, 0);
    lv_obj_set_style_border_color(g_tlock_shackle, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_radius(g_tlock_shackle, 7, 0);

    g_tlock_body = lv_obj_create(g_tlock_ring);
    lv_obj_set_size(g_tlock_body, 22, 16);
    lv_obj_align(g_tlock_body, LV_ALIGN_CENTER, 0, 6);
    lv_obj_clear_flag(g_tlock_body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(g_tlock_body, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_border_width(g_tlock_body, 0, 0);
    lv_obj_set_style_radius(g_tlock_body, 4, 0);
    lv_obj_set_style_pad_all(g_tlock_body, 0, 0);
    {
        lv_obj_t *kh = lv_obj_create(g_tlock_body);
        lv_obj_set_size(kh, 4, 6);
        lv_obj_center(kh);
        lv_obj_clear_flag(kh, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(kh, lv_color_hex(0x0F172A), 0);
        lv_obj_set_style_border_width(kh, 0, 0);
        lv_obj_set_style_radius(kh, 2, 0);
    }

    g_tlbl_lock_ttl = lv_label_create(g_tlock_card);
    lv_obj_align(g_tlbl_lock_ttl, LV_ALIGN_TOP_MID, 0, 108);
    g_tlbl_lock_sub = lv_label_create(g_tlock_card);
    lv_obj_set_style_text_color(g_tlbl_lock_sub, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(g_tlbl_lock_sub, LV_ALIGN_TOP_MID, 0, 130);
    g_tbar_lock = tony_mk_bar(g_tlock_card, 160, 136, 8, 0x4ADE80);
    lv_obj_set_width(g_tbar_lock, 0);
    lv_obj_add_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN);

    /* 2. Radial Menu screen (frosted blurred wallpaper backdrop + 8 circular icons, swipe right = Back) */
    g_tscr_menu = tony_mk_scr(0x0A1024, 1, tony_back_gesture_cb);
    lv_obj_t *ctr = lv_btn_create(g_tscr_menu);
    lv_obj_set_size(ctr, 84, 84);
    lv_obj_center(ctr);
    lv_obj_set_style_radius(ctr, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ctr, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_shadow_width(ctr, 0, 0);
    lv_obj_set_style_border_width(ctr, 1, 0);
    lv_obj_set_style_border_color(ctr, lv_color_hex(0x38BDF8), 0);
    lv_obj_add_flag(ctr, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(ctr, tony_menu_btn_cb, LV_EVENT_SHORT_CLICKED, (void *)99);
    g_tlbl_menu_clk = lv_label_create(ctr);
    lv_obj_set_style_text_align(g_tlbl_menu_clk, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(g_tlbl_menu_clk, lv_color_white(), 0);
    lv_obj_center(g_tlbl_menu_clk);

    static const int rx[8] = {  0,  58,  82,  58,   0, -58, -82, -58 };
    static const int ry[8] = {-82, -58,   0,  58,  82,  58,   0, -58 };
    static const u32 rcol[8] = {0xEC4899, 0xFA9448, 0x16B6BC, 0xE9AD35, 0xEF5664, 0x7365ED, 0x38AE82, 0x64748B};
    static const char *const rsym[8] = {
        "GAME", LV_SYMBOL_IMAGE, LV_SYMBOL_CHARGE, LV_SYMBOL_EYE_OPEN,
        LV_SYMBOL_TRASH, LV_SYMBOL_SETTINGS, LV_SYMBOL_DOWNLOAD, LV_SYMBOL_POWER
    };
    for (int i = TONY_MENU_FIRST; i < 8; i++) {
        lv_obj_t *b = lv_btn_create(g_tscr_menu);
        lv_obj_set_size(b, 46, 46);
        lv_obj_align(b, LV_ALIGN_CENTER, rx[i], ry[i]);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(rcol[i]), 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_add_flag(b, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(b, tony_menu_btn_cb, LV_EVENT_SHORT_CLICKED, (void *)(size_t)i);
#ifndef OPENBADGE_NO_GAMES
        if (i == 0) {
            /* Crisp miniature gamepad icon (compact loop saves ~300 B flash) */
            static const int8_t gp_cfg[5][5] = {
                {24, 14, 0,  0, 7}, /* white body */
                { 6,  2, -5, 0, 0}, /* D-pad H */
                { 2,  6, -5, 0, 0}, /* D-pad V */
                { 3,  3,  5,-2, 2}, /* button A */
                { 3,  3,  8, 2, 2}, /* button B */
            };
            lv_obj_t *gp = b;
            for (int k = 0; k < 5; k++) {
                lv_obj_t *p = lv_obj_create(gp);
                lv_obj_set_size(p, gp_cfg[k][0], gp_cfg[k][1]);
                lv_obj_align(p, LV_ALIGN_CENTER, gp_cfg[k][2], gp_cfg[k][3]);
                lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_bg_color(p, k == 0 ? lv_color_white() : lv_color_hex(rcol[0]), 0);
                lv_obj_set_style_border_width(p, 0, 0);
                lv_obj_set_style_radius(p, gp_cfg[k][4], 0);
                lv_obj_set_style_pad_all(p, 0, 0);
                if (k == 0) { gp = p; }
            }
        } else
#endif
        {
            lv_obj_t *l = lv_label_create(b);
            lv_label_set_text(l, rsym[i]);
            lv_obj_center(l);
        }
    }

    /* 3. Pull-Down Status / Control Shade (Control Center layout) */
    g_tscr_shade = tony_mk_scr(0x070D1F, 1, tony_shade_cb);
    {
        lv_obj_t *bar = lv_obj_create(g_tscr_shade);
        lv_obj_set_size(bar, 34, 4);
        lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 10);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(bar, lv_color_hex(0x94A3B8), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_60, 0);
        lv_obj_set_style_border_width(bar, 0, 0);
        lv_obj_set_style_radius(bar, 2, 0);
    }
    g_tlbl_shade_clk = lv_label_create(g_tscr_shade);
    lv_obj_set_style_text_color(g_tlbl_shade_clk, lv_color_hex(0xE0F2FE), 0);
    lv_obj_align(g_tlbl_shade_clk, LV_ALIGN_TOP_MID, 0, 19);

    lv_obj_t *scard = tony_mk_card(g_tscr_shade, 41, 174, 64);
    g_tlbl_shade_bat = lv_label_create(scard);
    lv_obj_align(g_tlbl_shade_bat, LV_ALIGN_TOP_LEFT, 12, 8);
    g_tlbl_shade_ble = lv_label_create(scard);
    lv_obj_align(g_tlbl_shade_ble, LV_ALIGN_TOP_RIGHT, -12, 8);
    g_tbar_shade_bat = tony_mk_bar(scard, 31, 150, 5, 0x4ADE80);
    g_tlbl_shade_info = lv_label_create(scard);
    lv_obj_set_style_text_color(g_tlbl_shade_info, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(g_tlbl_shade_info, LV_ALIGN_BOTTOM_MID, 0, -7);

    g_tbtn_shade_ble = tony_mk_tile(g_tscr_shade, -46, 114, 84, 34, 0x172554, 0x38BDF8, LV_SYMBOL_BLUETOOTH " On", tony_ble_toggle_cb, NULL);
    g_tlbl_shade_ble_btn = lv_obj_get_child(g_tbtn_shade_ble, 0);
    lv_obj_t *sbr = tony_mk_tile(g_tscr_shade,  46, 114, 84, 34, 0x2E230B, 0xFACC15, LV_SYMBOL_EYE_OPEN " 70%", tony_set_br_cb, NULL);
    g_tlbl_shade_br = lv_obj_get_child(sbr, 0);
    tony_mk_tile(g_tscr_shade, -46, 154, 84, 34, 0x1E1B4B, 0x818CF8, LV_SYMBOL_SETTINGS " Setup", tony_menu_btn_cb, (void *)5);
    tony_mk_tile(g_tscr_shade,  46, 154, 84, 34, 0x0B2F26, 0x38AE82, LV_SYMBOL_DOWNLOAD " OTA",   tony_open_update, NULL);
    tony_mk_tile(g_tscr_shade,   0, 196, 92, 26, 0x1E293B, 0x475569, LV_SYMBOL_UP " Close",       tony_shade_cb, NULL);

#ifndef OPENBADGE_NO_GAMES
    /* 4. Games Menu (4 pages x 4 games, swipe right = Back) */
    g_tscr_games = tony_mk_scr(0x0A1024, 1, tony_back_gesture_cb);
    g_tlbl_games_hdr = lv_label_create(g_tscr_games);
    lv_obj_set_style_text_color(g_tlbl_games_hdr, lv_color_hex(0xF472B6), 0);
    lv_obj_align(g_tlbl_games_hdr, LV_ALIGN_TOP_MID, 0, 16);
    for (int i = 0; i < 4; i++) {
        g_tbtn_games[i] = lv_btn_create(g_tscr_games);
        lv_obj_set_size(g_tbtn_games[i], 158, 28);
        lv_obj_align(g_tbtn_games[i], LV_ALIGN_TOP_MID, 0, 42 + i * 34);
        lv_obj_set_style_bg_color(g_tbtn_games[i], lv_color_hex(0x16213E), 0);
        lv_obj_set_style_border_width(g_tbtn_games[i], 2, 0);
        lv_obj_set_style_radius(g_tbtn_games[i], 14, 0);
        lv_obj_add_flag(g_tbtn_games[i], LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(g_tbtn_games[i], tony_game_pick_cb, LV_EVENT_SHORT_CLICKED, (void *)(size_t)i);
        g_tlbl_games[i] = lv_label_create(g_tbtn_games[i]);
        lv_obj_center(g_tlbl_games[i]);
    }
    tony_mk_tile(g_tscr_games, -40, 182, 72, 28, 0x1E293B, 0x475569, "< Back", tony_back_menu_cb, NULL);
    lv_obj_t *mb = tony_mk_tile(g_tscr_games, 40, 182, 72, 28, 0x1E293B, 0xF472B6, "Next >", tony_game_more_cb, NULL);
    g_tlbl_games_more = lv_obj_get_child(mb, 0);

    /* 5. Game Play screen (16 recycled sprites + score/aux/exit/gameover) */
    g_tscr_play = lv_obj_create(NULL);
    lv_obj_clear_flag(g_tscr_play, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_tscr_play, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_tscr_play, tony_play_touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_tscr_play, tony_play_touch_cb, LV_EVENT_PRESSING, NULL);
    for (int i = 0; i < 16; i++) {
        g_tspr[i] = lv_obj_create(g_tscr_play);
        lv_obj_clear_flag(g_tspr[i], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(g_tspr[i], 0, 0);
        lv_obj_add_flag(g_tspr[i], LV_OBJ_FLAG_HIDDEN);
    }
    g_tplay_score = lv_label_create(g_tscr_play);
    lv_obj_set_style_text_color(g_tplay_score, lv_color_white(), 0);
    lv_obj_align(g_tplay_score, LV_ALIGN_TOP_MID, -46, 14);
    g_tplay_aux = lv_label_create(g_tscr_play);
    lv_obj_set_style_text_color(g_tplay_aux, lv_color_hex(0x7DD3FC), 0);
    lv_obj_align(g_tplay_aux, LV_ALIGN_TOP_MID, 46, 14);
    {
        lv_obj_t *xb = lv_btn_create(g_tscr_play);
        lv_obj_set_size(xb, 26, 26);
        lv_obj_align(xb, LV_ALIGN_TOP_MID, 0, 8);
        lv_obj_set_style_radius(xb, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(xb, lv_color_hex(0x1E293B), 0);
        lv_obj_set_style_bg_opa(xb, LV_OPA_80, 0);
        lv_obj_set_style_border_width(xb, 1, 0);
        lv_obj_set_style_border_color(xb, lv_color_hex(0x475569), 0);
        lv_obj_set_style_shadow_width(xb, 0, 0);
        lv_obj_add_event_cb(xb, tony_game_exit_cb, LV_EVENT_SHORT_CLICKED, NULL);
        lv_obj_t *xl = lv_label_create(xb);
        lv_label_set_text(xl, LV_SYMBOL_CLOSE);
        lv_obj_center(xl);
    }
    g_tplay_over = lv_label_create(g_tscr_play);
    lv_obj_set_style_text_color(g_tplay_over, lv_color_hex(0xFCA5A5), 0);
    lv_obj_set_style_bg_color(g_tplay_over, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_tplay_over, LV_OPA_80, 0);
    lv_obj_set_style_pad_all(g_tplay_over, 10, 0);
    lv_obj_set_style_radius(g_tplay_over, 12, 0);
    lv_obj_set_style_text_align(g_tplay_over, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(g_tplay_over);
    lv_obj_add_flag(g_tplay_over, LV_OBJ_FLAG_HIDDEN);
#endif

    /* 6. Flashlight / Light screen */
    g_tscr_light = lv_obj_create(NULL);
    lv_obj_clear_flag(g_tscr_light, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_tscr_light, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_tscr_light, tony_light_tap_cb, LV_EVENT_SHORT_CLICKED, NULL);

    /* 7. Delete screen */
    g_tscr_del = tony_mk_scr(0x0A1024, 1, NULL);
    g_tlbl_del_info = lv_label_create(g_tscr_del);
    lv_obj_set_style_text_color(g_tlbl_del_info, lv_color_white(), 0);
    lv_obj_set_style_text_align(g_tlbl_del_info, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_tlbl_del_info, LV_ALIGN_TOP_MID, 0, 52);
    g_delete_button = tony_mk_pill(g_tscr_del, 108, 136, 34, 0xEF4444, "Delete", tony_del_ok_cb, NULL);
    tony_mk_pill(g_tscr_del, 154, 136, 34, 0x334155, "Cancel", tony_back_menu_cb, NULL);

    /* 8. Settings screen (Round Card Layout, swipe right = Back) */
    g_tscr_set = tony_mk_scr(0x070D1F, 1, tony_back_gesture_cb);
    g_tlbl_set_hdr = lv_label_create(g_tscr_set);
    lv_obj_set_style_text_color(g_tlbl_set_hdr, lv_color_hex(0x7DD3FC), 0);
    lv_label_set_text(g_tlbl_set_hdr, LV_SYMBOL_SETTINGS " Settings");
    lv_obj_align(g_tlbl_set_hdr, LV_ALIGN_TOP_MID, 0, 14);

    /* Brightness card (- / level + bar / +) */
    lv_obj_t *bcard = tony_mk_card(g_tscr_set, 38, 172, 44);
    tony_mk_step_btn(bcard, LV_ALIGN_LEFT_MID,   8, 0x38BDF8, "-", tony_set_br_step_cb, NULL);
    tony_mk_step_btn(bcard, LV_ALIGN_RIGHT_MID, -8, 0x38BDF8, "+", tony_set_br_step_cb, (void *)1);
    g_tlbl_set_br = lv_label_create(bcard);
    lv_obj_set_style_text_color(g_tlbl_set_br, lv_color_white(), 0);
    lv_obj_align(g_tlbl_set_br, LV_ALIGN_TOP_MID, 0, 7);
    g_tbar_set_br = tony_mk_bar(bcard, 30, 82, 5, 0x38BDF8);

    /* Alert Volume card (- / level + bar / +) */
    lv_obj_t *vcard = tony_mk_card(g_tscr_set, 90, 184, 44);
    tony_mk_step_btn(vcard, LV_ALIGN_LEFT_MID,   8, 0xA78BFA, "-", tony_volume_cb, NULL);
    tony_mk_step_btn(vcard, LV_ALIGN_RIGHT_MID, -8, 0xA78BFA, "+", tony_volume_cb, (void *)1);
    g_volume_label = lv_label_create(vcard);
    lv_obj_set_style_text_color(g_volume_label, lv_color_white(), 0);
    lv_obj_align(g_volume_label, LV_ALIGN_TOP_MID, 0, 7);
    g_tbar_set_vol = tony_mk_bar(vcard, 30, 82, 5, 0xA78BFA);

    /* BLE, Sleep Timeout & OTA row + Auto Lock / Power / Back row */
    g_tbtn_set_ble = tony_mk_tile(g_tscr_set, -64, 144, 58, 32, 0x172554, 0x38BDF8, LV_SYMBOL_BLUETOOTH " On", tony_ble_toggle_cb, NULL);
    g_tlbl_set_ble_btn = lv_obj_get_child(g_tbtn_set_ble, 0);
    g_tbtn_set_slp = tony_mk_tile(g_tscr_set,   0, 144, 62, 32, 0x2E230B, 0xFACC15, "Always", tony_sleep_cb, NULL);
    g_tlbl_set_slp = lv_obj_get_child(g_tbtn_set_slp, 0);
    tony_mk_tile(g_tscr_set,  64, 144, 58, 32, 0x0B2F26, 0x38AE82, LV_SYMBOL_DOWNLOAD " OTA", tony_open_update, NULL);
    g_tbtn_set_lck = tony_mk_tile(g_tscr_set, -53, 182, 50, 28, 0x1E293B, 0x475569, "Lock",   tony_autolock_cb, NULL);
    g_tlbl_set_lck = lv_obj_get_child(g_tbtn_set_lck, 0);
    tony_mk_tile(g_tscr_set,   0, 182, 48, 28, 0x3B1219, 0xEF4444, "Pwr",   tony_menu_btn_cb, (void *)7);
    tony_mk_tile(g_tscr_set,  53, 182, 50, 28, 0x1E293B, 0x475569, "Back",  tony_back_menu_cb, NULL);

    /* 9. Power screen (Restart + Power Off + Cancel) */
    g_tscr_pwr = tony_mk_scr(0x0A1024, 1, NULL);
    lv_obj_t *ph = lv_label_create(g_tscr_pwr);
    lv_obj_set_style_text_color(ph, lv_color_white(), 0);
    lv_label_set_text(ph, "Power");
    lv_obj_align(ph, LV_ALIGN_TOP_MID, 0, 32);
    tony_mk_pill(g_tscr_pwr, 72,  144, 36, 0xF59E0B, "Restart",   tony_pwr_restart_cb, NULL);
    tony_mk_pill(g_tscr_pwr, 120, 144, 36, 0xEF4444, "Power Off", tony_pwr_off_cb, NULL);
    tony_mk_pill(g_tscr_pwr, 172, 116, 30, 0x334155, "Cancel",    tony_back_menu_cb, NULL);

    /* 10. Find equipment screen (5s repeating beep; tap or Home to dismiss) */
    g_tscr_find = lv_obj_create(NULL);
    lv_obj_clear_flag(g_tscr_find, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_tscr_find, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_tscr_find, tony_find_stop_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_set_style_bg_color(g_tscr_find, lv_color_hex(0x0C2D48), 0);
    lv_obj_t *fl = lv_label_create(g_tscr_find);
    lv_obj_set_style_text_color(fl, lv_color_white(), 0);
    lv_obj_set_style_text_align(fl, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(fl, "Finding Badge...\n\nTony E-Badge\nTap or Home");
    lv_obj_center(fl);

#ifndef OPENBADGE_NO_GAMES
    lv_obj_add_event_cb(g_tscr_games, tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_play,  tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
#endif
    lv_obj_add_event_cb(g_tscr_light, tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_del,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_set,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_pwr,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_find,  tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
#ifndef OPENBADGE_NO_GAMES
    for (int i = 0; i < 4; i++) {
        lv_obj_set_style_shadow_width(g_tbtn_games[i], 0, 0);
        lv_obj_add_flag(g_tbtn_games[i], LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
#endif

    lv_timer_create(tony_ui_timer_cb, 16, NULL);
    tony_show_page(TONY_PAGE_GALLERY);
}

#endif /* TONY_UI_H */
