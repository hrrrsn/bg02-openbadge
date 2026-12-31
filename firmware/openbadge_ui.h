/*
 * OpenBadge UI: LVGL v8, 240x240 round.
 * Designed for BG02 (LJ733_MB_V1.5, ST7789P3, CST816D, PB7 ADKEY).
 * Preserves DonutCatDev's verified BG02 UPDATE (RCSP AE00) and soft power-off paths.
 */
#ifndef OPENBADGE_UI_H
#define OPENBADGE_UI_H

#include "openbadge_core.h"
/* Page numbers are part of the console protocol. */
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
static void badge_warn_show(const char *txt);

typedef enum {
    TONY_PAGE_GALLERY = 0,
    TONY_PAGE_UNUSED_1,
    TONY_PAGE_SHADE,
    TONY_PAGE_ABOUT,
    TONY_PAGE_UNUSED_4,
    TONY_PAGE_UNUSED_5,
    TONY_PAGE_UNUSED_6,
    TONY_PAGE_UNUSED_7,
    TONY_PAGE_DELETE,
    TONY_PAGE_SETTINGS,
    TONY_PAGE_POWER,
} tony_page_t;

static tony_page_t g_tpage = TONY_PAGE_GALLERY;
static tony_page_t g_thist[8];
static u8  g_thist_sp = 0;
static u8  g_tgallery_idx = 0;
static u32 g_tavi_cursor  = 12;
static u8  g_tclip_done, g_tclip_single;  /* slideshow: clip played once / has one frame */
static u32 g_tslide_ms    = 0;
static u32 g_tpage_enter_ms = 0;
static u32 g_tgal_swipe_ms  = 0;
static u32 g_tble_tog_ms    = 0;
static volatile u8 g_tony_ble_req = 0; /* 1=off, 2=on (handled outside LVGL callback) */
static u8  g_tmedia_need_draw = 1;

static int tony_page_ready(void)
{
    return (timer_get_ms() - g_tpage_enter_ms) >= 220UL;
}

static lv_obj_t *g_empty_gallery, *g_tscr_gal, *g_tscr_shade;
static lv_obj_t *g_tdel, *g_tscr_set, *g_tscr_pwr;
static lv_obj_t *g_tlbl_gal_rx, *g_tlbl_shade_clk;
static lv_obj_t *g_tlbl_shade_bat, *g_tlbl_shade_br, *g_tbar_shade_bat;
static lv_obj_t *g_tbtn_shade_ble, *g_tbtn_shade_sld;
static lv_obj_t *g_tlock_card, *g_tlock_shackle, *g_tlock_body;
static lv_obj_t *g_tlbl_lock_ttl, *g_tlbl_lock_sub, *g_tbar_lock;
static lv_obj_t *g_tbad;                 /* "Can't display" cover */
static u8  g_tavi_bad;                   /* failed frames in a row */
static u32 g_tshown_off, g_tdel_seq;
static u8 g_tony_sleep_idx = 0; /* 0=Always On, 1=20s, 2=60s, 3=5m */
static u8 g_tony_autolock_en = 0;    /* 1 = auto-lock touch on Home after 10s */
static u8 g_tony_touch_locked = 0;   /* 1 = touch locked; hold Home 1.5s to unlock */
static u8 g_tony_lock_manual = 0;    /* locked by the user: stays locked across sleep */
static u8 g_tlock_holding = 0;
static u32 g_tlock_hide_ms = 0;

extern volatile u16 g_badge_home_hold_ms, g_badge_power_hold_ms;

static u32 tony_sleep_timeout_ms(void)
{
    static const u32 ms[4] = { 0UL, 20000UL, 60000UL, 300000UL };
    if (ob_bt_running()) { return 0; }
    return ms[g_tony_sleep_idx & 3];
}
static lv_obj_t *g_tlbl_del_info;
static lv_obj_t *tony_mk_scr(u32 bg, int blur, lv_event_cb_t gest);
static void tony_back_gesture_cb(lv_event_t *e);

static void tony_fmt_clock(char *buf, int sz)
{
    u32 v = g_tony_clock_word;
    if (!v) { snprintf(buf, sz, "--:--"); return; }
    /* Packed time: hour << 12 | minute << 6 | second. Advance it by uptime. */
    u32 secs = ((v >> 12) & 31) * 3600UL + ((v >> 6) & 63) * 60UL + (v & 63) +
               (timer_get_ms() - g_tony_clock_ms) / 1000UL;
    snprintf(buf, sz, "%02u:%02u", (unsigned)(secs / 3600UL % 24), (unsigned)(secs / 60UL % 60));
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
static void tony_set_refresh(void);


static void tony_ble_refresh(void)
{
    u8 on = g_ble_want_on, conn = bt_rcsp_ble_conn_num() ? 1 : 0;
    if (!g_tbtn_shade_ble) { return; }
    lv_obj_set_style_bg_color(g_tbtn_shade_ble, lv_color_hex(!on ? 0x1E293B : conn ? 0x0B2F26 : 0x172554), 0);
    lv_obj_set_style_border_color(g_tbtn_shade_ble, lv_color_hex(!on ? 0x475569 : conn ? 0x4ADE80 : 0x38BDF8), 0);
    lv_label_set_text(lv_obj_get_child(g_tbtn_shade_ble, 0),
        !on ? LV_SYMBOL_BLUETOOTH " Off" : conn ? LV_SYMBOL_BLUETOOTH " Linked" : LV_SYMBOL_BLUETOOTH " On");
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
    ob_ble_off = !g_ble_want_on;
    ob_set_dirty = 1;
    ob_set_ms = now;
    tony_ble_refresh();
}

/* Bluetooth as the user left it: after a start, a charge or a cancelled update. */
static void tony_ble_restore(void)
{
    g_tony_superband_mode = 1;
    if (ob_ble_off) { ble_off(); g_ble_want_on = 0; }
    else { g_ble_want_on = 1; ble_on(); }
}

/* Main loop, awake or asleep. Some hosts keep the link open after their app has
 * let go of it, and a connected badge cannot be found by anyone else. So hang up
 * when asked, or after three minutes without traffic. */
#define TONY_LINK_IDLE_MS 180000UL
static int tony_link_should_drop(void)
{
    static u8 was;
    static u32 bye_ms;
    u32 now = timer_get_ms();
    if (!bt_rcsp_ble_conn_num() || g_on_update_scr || g_badge_update_active) { was = g_ob_bye = 0; return 0; }
    if (!was) { was = 1; g_ob_link_ms = now; }
    if (g_ob_bye == 1) { g_ob_bye = 2; bye_ms = now; }         /* let the reply out first */
    if (!(g_ob_bye == 2 && now - bye_ms >= 200UL) && (s32)(now - g_ob_link_ms) < (s32)TONY_LINK_IDLE_MS) { return 0; }
    was = g_ob_bye = 0;
    return 1;
}

static const char *const tony_slide_txt[7] = { "Off", "3 s", "5 s", "10 s", "30 s", "1 min", "5 min" };

/* Main loop, awake or asleep. 1 = nothing has connected for the chosen time. The
 * switch-off is saved like one made by hand, so Bluetooth stays off until asked for. */
static int tony_ble_idle_off(void)
{
    static const u32 ms[3] = { 0, 600000UL, 1800000UL };
    static u32 since;
    u32 now = timer_get_ms(), lim = ms[ob_set[OB_BLE_IDLE]];
    if (!lim || !g_ble_want_on || bt_rcsp_ble_conn_num() || g_on_update_scr || g_badge_update_active ||
        get_charge_online_flag()) { since = now; return 0; }
    if (now - since < lim) { return 0; }
    since = now;
    ob_ble_off = 1;
    ob_set_dirty = 1;
    ob_set_ms = now;
    return 1;
}

static void tony_refresh_shade(void)
{
    char clk[16];
    /* The clock is only known once Badge Studio has set it. */
    if (g_tony_clock_word) { tony_fmt_clock(clk, sizeof(clk)); }
    lv_label_set_text(g_tlbl_shade_clk, g_tony_clock_word ? clk : "OpenBadge");
    lv_obj_set_style_text_font(g_tlbl_shade_clk, g_tony_clock_word ? &lv_font_montserrat_36 : LV_FONT_DEFAULT, 0);
    lv_obj_align(g_tlbl_shade_clk, LV_ALIGN_TOP_MID, 0, g_tony_clock_word ? 20 : 32);

    u8 pct = get_vbat_percent();
    if (pct > 100) { pct = 100; }
    u8 chg = get_charge_online_flag();
    u32 bcol = chg ? 0x38BDF8 : (pct >= 50 ? 0x4ADE80 : (pct >= 20 ? 0xFACC15 : 0xF87171));
    lv_label_set_text_fmt(g_tlbl_shade_bat, "%s %u%%",
        chg ? LV_SYMBOL_CHARGE : LV_SYMBOL_BATTERY_3, (unsigned)pct);
    lv_obj_set_style_text_color(g_tlbl_shade_bat, lv_color_hex(bcol), 0);
    if (g_tbar_shade_bat) {
        int bw = (pct * 120 + 50) / 100;
        if (bw < 6 && pct > 0) { bw = 6; }
        lv_obj_set_width(g_tbar_shade_bat, bw);
        lv_obj_set_style_bg_color(g_tbar_shade_bat, lv_color_hex(bcol), 0);
    }

    tony_ble_refresh();
    if (g_tbtn_shade_sld) {
        u8 s = ob_set[OB_SLIDE];
        lv_obj_set_style_bg_color(g_tbtn_shade_sld, lv_color_hex(s ? 0x172554 : 0x1E293B), 0);
        lv_obj_set_style_border_color(g_tbtn_shade_sld, lv_color_hex(s ? 0x38BDF8 : 0x475569), 0);
        lv_label_set_text_fmt(lv_obj_get_child(g_tbtn_shade_sld, 0), LV_SYMBOL_IMAGE " %s", tony_slide_txt[s]);
    }
    if (g_tlbl_shade_br) {
        lv_label_set_text_fmt(g_tlbl_shade_br, LV_SYMBOL_EYE_OPEN " %u%%",
            (unsigned)g_bright_pct[g_bright_idx]);
    }
}

/* The SDK refreshes again at the end of lv_timer_handler. The gallery
 * screen handles touch only, except while showing upload or lock overlays. */
int tony_gallery_owns_panel(void)
{
    return g_tony_dir.count && g_tscr_gal && lv_scr_act() == g_tscr_gal &&
           lv_obj_has_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN) &&
           lv_obj_has_flag(g_tdel, LV_OBJ_FLAG_HIDDEN) &&
           (!g_tbad || lv_obj_has_flag(g_tbad, LV_OBJ_FLAG_HIDDEN)) &&
           (!g_tlock_card || lv_obj_has_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN));
}

static void tony_lock_card_set(u32 col, const char *ttl, const char *sub, int bw, u32 hide_delay_ms)
{
    if (!g_tlock_card) { return; }
    photo_resume();
    lv_color_t c = lv_color_hex(col);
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
    lv_obj_clear_flag(g_tlock_shackle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(g_tlock_body, LV_OBJ_FLAG_HIDDEN);
}

/* The same band without the padlock, for other messages. */
static void tony_band_set(u32 col, const char *ttl, const char *sub, int bw, u32 hide_delay_ms)
{
    tony_lock_card_set(col, ttl, sub, bw, hide_delay_ms);
    lv_obj_add_flag(g_tlock_shackle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_tlock_body, LV_OBJ_FLAG_HIDDEN);
}

/* Hold Power: 3, 2, 1, off. Letting go cancels. Returns 1 while it owns the screen. */
#define TONY_POWER_HOLD_MS 3400UL
static void tony_pwr_off_cb(lv_event_t *e);
static void tony_lock_card_hide(u8 redraw);
static void tony_lock_show_hint(void);
static int tony_power_hold(void)
{
    static u8 st, shown;                 /* 1 = counting, 2 = done or refused, until let go */
    u16 held = g_badge_power_hold_ms;
    if (!held) {
        if (st == 1) { tony_lock_card_hide(1); }
        st = 0;
        return 0;
    }
    if (held < 400 || st == 2) { return st == 2; }
    if (!st) {
        if (g_tony_rx_active) { return 0; }
        if (g_tpage != TONY_PAGE_GALLERY) { tony_show_gallery(); }
        shown = 0;
        if (g_tony_touch_locked) { st = 2; tony_lock_show_hint(); return 0; }
        if (get_charge_online_flag()) {
            st = 2;
            tony_band_set(0x38BDF8, LV_SYMBOL_CHARGE "  Charging", "Unplug to power off", 0, 2500UL);
            return 0;
        }
        st = 1;
    }
    if (held >= TONY_POWER_HOLD_MS) {
        st = 2;
        tony_band_set(0xF87171, LV_SYMBOL_POWER "  Powering off", "Let go", 136, 0);
        tony_pwr_off_cb(NULL);           /* the main loop waits for the key to come up */
        return 1;
    }
    u8 left = (u8)((TONY_POWER_HOLD_MS - held + 999UL) / 1000UL);
    if (left > 3) { left = 3; }
    if (left != shown) {
        char t[28];
        shown = left;
        snprintf(t, sizeof(t), LV_SYMBOL_POWER "  Power off in %u", (unsigned)left);
        tony_band_set(0xF87171, t, "Let go to cancel", 0, 0);
    }
    lv_obj_set_width(g_tbar_lock, (int)((held - 400UL) * 136UL / (TONY_POWER_HOLD_MS - 400UL)));
    return 1;
}

/* Charge level on the picture while the badge is plugged in. */
static void tony_charge_pill(void)
{
    extern u8 get_charge_full_flag(void);
    char t[sizeof(g_tony_pill)] = "";
    u8 full = get_charge_full_flag(), pct = get_vbat_percent();
    if (get_charge_online_flag()) {
        if (full) { snprintf(t, sizeof(t), LV_SYMBOL_CHARGE " Full"); }
        else { snprintf(t, sizeof(t), LV_SYMBOL_CHARGE " %u%%", pct > 100 ? 100U : (unsigned)pct); }
    }
    if (!strcmp(t, g_tony_pill)) { return; }
    strcpy(g_tony_pill, t);
    g_tony_pill_col = full ? 0x38BDF8 : 0x4ADE80;
    photo_resume();
    g_tmedia_need_draw = 1;
}

/* Once at 15% and once at 5%, over the picture, for four seconds. */
static void tony_battery_notice(void)
{
    static u8 told;                      /* 1 = at 15%, 2 = at 5% */
    u8 pct = get_vbat_percent();
    if (get_charge_online_flag() || pct > 20) { told = 0; return; }
    u8 lvl = pct <= 5 ? 2 : pct <= 15 ? 1 : 0;
    if (lvl <= told || !tony_gallery_owns_panel()) { return; }
    told = lvl;
    char sub[24];
    snprintf(sub, sizeof(sub), lvl == 2 ? "%u%%, charge now" : "%u%% left", (unsigned)pct);
    tony_band_set(lvl == 2 ? 0xF87171 : 0xFACC15, LV_SYMBOL_BATTERY_1 "  Low battery", sub, 0, 4000UL);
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
    tony_lock_card_set(0xFACC15, "Locked", "Hold Home to unlock", 0, 1500UL);
}

/* Home and "both buttons" read as the same voltage on BG02 (Home shorts the
 * shared pin to ground), so holding either Home or both toggles the lock. */
static void tony_touch_lock(void)
{
    if (g_tony_rx_active) { return; }
    tony_show_gallery();
    g_tony_touch_locked = 1;
    g_tony_lock_manual = 1;
    tony_lock_show_hint();
}

static void tony_lock_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    tony_touch_lock();
}

static void tony_media_select(u8 idx)
{
    g_tgallery_idx = idx;
    g_tavi_cursor = 12;
    g_tclip_done = g_tclip_single = 0;
    g_tavi_bad = 0;
    if (g_tbad) { lv_obj_add_flag(g_tbad, LV_OBJ_FLAG_HIDDEN); }
}

/* The slideshow is a setting, not a page: it carries on after a lock, a sleep,
 * a visit to the menu or a restart, until it is turned off. */
static int tony_slideshow_running(void)
{
    return !ob_bt_running() && ob_set[OB_SLIDE] && g_tpage == TONY_PAGE_GALLERY && g_tony_dir.count > 1;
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
        !g_tony_rx_active && !g_on_update_scr && !g_badge_update_active &&
        idle >= 10000UL) {
        g_tony_touch_locked = 1;
        tony_lock_show_hint();
        return;
    }
    int is_still_photo = (g_tpage == TONY_PAGE_GALLERY && tony_gallery_owns_panel() &&
                          g_tgallery_idx < g_tony_dir.count &&
                          g_tony_dir.items[g_tgallery_idx].kind == 2);
    /* Keep interactive UI screens (Menu, Shade, Settings) at full CPU speed
     * so every tap feels instant; release max CPU clock only on idle Home still photos. */
    if (!is_still_photo ||
        g_tmedia_need_draw || g_tony_rx_active || g_tony_media_dirty ||
        g_tony_dbg_cmd || g_on_update_scr || g_badge_update_active ||
        idle < 3000) {
        photo_resume();
        return;
    }
    if (!photo_clock_released && clock_unlock("ui_show") == 0) {
        photo_clock_released = 1;
    }
    g_badge_idle_slow = 1;
    /* In Always On mode, never dim the backlight; CPU still runs low-power. */
    if (g_tony_sleep_idx == 0 || tony_slideshow_running()) { return; }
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
    if (!g_tony_dir.count) { return; }
    if (g_tgallery_idx >= g_tony_dir.count) { tony_media_select(0); }
    const tony_media_item_t item = g_tony_dir.items[g_tgallery_idx], *it = &item;
    int res = -2;
    g_tshown_off = it->off;
    if (it->kind == 2) {
        res = tony_draw_flash_jpeg(it->off, it->len);
    } else if (it->kind == 1) {
        u32 now = timer_get_ms();
        if (g_tavi_cursor == 12) {
            g_tavi_period = tony_avi_period_ms(it);
            g_tavi_due = now;
        } else if ((int)(now - g_tavi_due) < 0) { return; }
        g_tavi_due += g_tavi_period;
        if ((int)(now - g_tavi_due) >= 0) { g_tavi_due = now + g_tavi_period; }
        u32 faddr = 0, flen = 0, prev = g_tavi_cursor;
        res = tony_avi_next_frame(it, &g_tavi_cursor, &faddr, &flen);
        if (res == 0 && prev != 12 && g_tavi_cursor <= prev) {       /* back at the first frame */
            g_tclip_single = g_tavi_cursor == prev;
            if (!g_tclip_single && tony_slideshow_running()) { g_tclip_done = 1; g_tavi_cursor = 12; return; }
        }
        if (res == 0) { res = tony_draw_flash_avi_frame(faddr, flen); }
    }
    if (res == 0) { g_tavi_bad = 0; }
    /* One damaged video frame is skipped; a file that never decodes says so. */
    else if (res == -1 && ++g_tavi_bad >= (it->kind == 2 ? 1 : 3) && g_tbad) {
        tony_dbg_log("ERR: item %u cannot be decoded", (unsigned)(g_tgallery_idx + 1));
        lv_obj_clear_flag(g_tbad, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *g_delete_button;

static void tony_touch_unlock(void)
{
    g_tony_touch_locked = 0;
    g_tony_lock_manual = 0;
    g_tlock_holding = 0;
    photo_resume();
    lv_disp_trig_activity(NULL);
    tony_lock_card_set(0x4ADE80, "Unlocked", "Touch is back on", 136, 650UL);
}

/* --- Settings: one place applies every change, from the badge or Bluetooth --- */
static void tony_setting_apply(void)
{
    if (g_bright_idx != ob_set[OB_BRIGHT]) {
        g_bright_idx = ob_set[OB_BRIGHT];
        photo_resume();
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
    }
    g_tony_sleep_idx = ob_set[OB_SLEEP];
    g_tony_autolock_en = ob_set[OB_AUTOLOCK];
    if (!g_tony_autolock_en && g_tony_touch_locked && !g_tony_lock_manual) {
        tony_touch_unlock();
        tony_lock_card_hide(1);
    }
}

static void tony_setting_cycle(u8 key)
{
    photo_resume();
    ob_set[key] = ob_set[key] >= ob_set_max[key] ? 0 : ob_set[key] + 1;
    tony_setting_apply();
    ob_set_dirty = 1;
    ob_set_ms = timer_get_ms();
}

/* Before a restart, power off or update: write settings and empty the SDK's
 * RAM copy of its settings store. The radio must be off. */
static void tony_settings_flush(void)
{
    ob_settings_save();
    if (get_vm_ram_storage_enable() || get_vm_ram_storage_in_irq_enable()) { vm_flush2flash(0); }
}

enum { ROW_UPDATE = OB_SET_N, ROW_ABOUT, ROW_FW, ROW_BAT,
       ROW_SPACE, ROW_ITEMS, ROW_UP, ROW_ADDR, ROW_BACK, ROW_N };
static lv_obj_t *g_tset_val[ROW_N];

static void tony_set_text(u8 row, const char *fmt, ...)
{
    char b[24];
    va_list ap;
    if (!g_tset_val[row]) { return; }
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    if (strcmp(lv_label_get_text(g_tset_val[row]), b)) { lv_label_set_text(g_tset_val[row], b); }
}

static void tony_set_refresh(void)
{
    static const char *const slp[4] = { "Never", "20 s", "1 min", "5 min" };
    static const char *const ble[3] = { "Never", "10 min", "30 min" };
    if (!g_tscr_set) { return; }
    u32 up = timer_get_ms() / 60000UL;
    u16 mv = get_vbat_value();
    const u8 *a = g_rcsp_own_ble_addr;
    tony_set_text(OB_BRIGHT, "%u%%", (unsigned)g_bright_pct[ob_set[OB_BRIGHT]]);
    tony_set_text(OB_BLE_IDLE, "%s", ble[ob_set[OB_BLE_IDLE]]);
    tony_set_text(OB_SLEEP, "%s", slp[ob_set[OB_SLEEP]]);
    tony_set_text(OB_SLIDE, "%s", tony_slide_txt[ob_set[OB_SLIDE]]);
    tony_set_text(OB_AUTOLOCK, "%s", ob_set[OB_AUTOLOCK] ? "10 s" : "Off");
    tony_set_text(ROW_FW, "OpenBadge %s", OB_VERSION);
    tony_set_text(ROW_BAT, "%u%%  %u.%02u V", (unsigned)get_vbat_percent(), mv / 1000, mv % 1000 / 10);
    tony_set_text(ROW_SPACE, "%u KB free", (unsigned)(tony_media_free_bytes() / 1024UL));
    tony_set_text(ROW_ITEMS, "%u of %u", (unsigned)g_tony_dir.count, (unsigned)TONY_MAX_ITEMS);
    if (up >= 1440) { tony_set_text(ROW_UP, "%ud %uh", (unsigned)(up / 1440), (unsigned)(up / 60 % 24)); }
    else { tony_set_text(ROW_UP, "%uh %um", (unsigned)(up / 60), (unsigned)(up % 60)); }
    tony_set_text(ROW_ADDR, "%02X%02X%02X%02X%02X%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
}

static void tony_open_update(lv_event_t *e);

static void tony_row_cb(lv_event_t *e)
{
    if (!tony_page_ready()) { return; }
    u8 row = (u8)(size_t)lv_event_get_user_data(e);
    if (row < OB_SET_N) { tony_setting_cycle(row); }
    else if (row == ROW_UPDATE) { tony_open_update(e); return; }
    else if (row == ROW_ABOUT) { tony_show_page(TONY_PAGE_ABOUT); return; }
    else if (row == ROW_BACK) { tony_go_back(); return; }
    tony_set_refresh();
}

/* Built when opened and freed when left, so the list costs no LVGL heap while
 * pictures are being decoded from it. */
static void tony_list_open(u8 about)
{
    typedef struct { u8 row; const char *name; } row_t;
    static const row_t set_rows[] = {
        { 0xFF, LV_SYMBOL_SETTINGS "  Settings" },
        { OB_BRIGHT, "Brightness" }, { OB_SLIDE, "Slideshow" }, { OB_SLEEP, "Screen off" },
        { OB_BLE_IDLE, "Bluetooth off" }, { OB_AUTOLOCK, "Auto-lock" },
        { ROW_UPDATE, "Update firmware" }, { ROW_ABOUT, "About" },
        { ROW_BACK, "Back" },
    };
    static const row_t about_rows[] = {
        { 0xFF, "About" },
        { ROW_FW, "" }, { ROW_BAT, "Battery" }, { ROW_SPACE, "Storage" }, { ROW_ITEMS, "Gallery" },
        { ROW_UP, "Uptime" }, { ROW_ADDR, "ID" },
        { ROW_BACK, "Back" },
    };
    const row_t *rows = about ? about_rows : set_rows;
    unsigned count = about ? sizeof(about_rows) / sizeof(about_rows[0]) : sizeof(set_rows) / sizeof(set_rows[0]);
    static lv_style_t st_row, st_info;
    static u8 ready;
    if (!ready) {
        ready = 1;
        lv_style_init(&st_info);
        lv_style_set_width(&st_info, 188);
        lv_style_set_height(&st_info, 26);
        lv_style_set_pad_hor(&st_info, 12);
        lv_style_set_pad_ver(&st_info, 0);
        lv_style_set_bg_opa(&st_info, LV_OPA_TRANSP);
        lv_style_set_border_width(&st_info, 0);
        lv_style_set_text_color(&st_info, lv_color_hex(0xCBD5E1));
        lv_style_init(&st_row);
        lv_style_set_height(&st_row, 42);
        lv_style_set_radius(&st_row, 14);
        lv_style_set_bg_opa(&st_row, LV_OPA_COVER);
        lv_style_set_bg_color(&st_row, lv_color_hex(0x1E293B));
        lv_style_set_text_color(&st_row, lv_color_white());
    }
    lv_obj_t *old = g_tscr_set;          /* the other list, or an old copy of this one */
    memset(g_tset_val, 0, sizeof(g_tset_val));
    g_tscr_set = tony_mk_scr(0x070D1F, 0, tony_back_gesture_cb);
    lv_obj_t *list = lv_obj_create(g_tscr_set);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, 240, 240);
    lv_obj_add_flag(list, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_top(list, 22, 0);
    lv_obj_set_style_pad_bottom(list, 40, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    for (unsigned i = 0; i < count; i++) {
        u8 row = rows[i].row;
        if (row == 0xFF) {
            lv_obj_t *h = lv_label_create(list);
            lv_label_set_text_static(h, rows[i].name);
            lv_obj_set_style_text_color(h, lv_color_hex(0x7DD3FC), 0);
            continue;
        }
        u8 tap = row <= ROW_ABOUT || row == ROW_BACK;
        lv_obj_t *b = lv_obj_create(list);
        lv_obj_remove_style_all(b);
        lv_obj_add_style(b, &st_info, 0);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(b, LV_OBJ_FLAG_GESTURE_BUBBLE);
        if (tap) {
            lv_obj_add_style(b, &st_row, 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(0x3B5178), LV_STATE_PRESSED);
            lv_obj_add_event_cb(b, tony_row_cb, LV_EVENT_SHORT_CLICKED, (void *)(size_t)row);
        }
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text_static(l, rows[i].name);
        lv_obj_align(l, row == ROW_BACK ? LV_ALIGN_CENTER : LV_ALIGN_LEFT_MID, 0, 0);
        if (row == ROW_BACK) { continue; }
        lv_obj_t *v = lv_label_create(b);
        lv_label_set_text_static(v, LV_SYMBOL_RIGHT);
        lv_obj_align(v, row == ROW_FW ? LV_ALIGN_CENTER : LV_ALIGN_RIGHT_MID, 0, 0);
        if (tap) { lv_obj_set_style_text_color(v, lv_color_hex(0x7DD3FC), 0); }
        if (row != ROW_UPDATE && row != ROW_ABOUT) { g_tset_val[row] = v; }
    }
    tony_set_refresh();
    lv_scr_load(g_tscr_set);
    if (old) { lv_obj_del_async(old); }  /* may be running inside one of its events */
}

static void tony_settings_close(void)
{
    if (!g_tscr_set || lv_scr_act() == g_tscr_set) { return; }
    memset(g_tset_val, 0, sizeof(g_tset_val));
    lv_obj_del_async(g_tscr_set); /* may be running inside one of its events */
    g_tscr_set = NULL;
}

static int tony_storage_bad(void) { return !media_ready || media_readonly; }

static void tony_show_page_raw(tony_page_t p, u8 push_hist)
{
    if (p == TONY_PAGE_UNUSED_1 || p == TONY_PAGE_UNUSED_4 || p == TONY_PAGE_UNUSED_5 ||
        p == TONY_PAGE_UNUSED_6 || p == TONY_PAGE_UNUSED_7) { p = TONY_PAGE_SHADE; }
    /* The delete question sits over the picture it is about. */
    if (p == TONY_PAGE_DELETE && lv_scr_act() != g_tscr_gal) { tony_show_page_raw(TONY_PAGE_GALLERY, 0); }
    photo_resume();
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
    if (p != TONY_PAGE_DELETE) {
        tony_media_select(g_tgallery_idx);
        lv_obj_add_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);
    }
    g_tslide_ms = timer_get_ms();

    if (p == TONY_PAGE_GALLERY) {
        tony_lock_card_hide(0);
        lv_label_set_text(g_empty_gallery, tony_storage_bad() ? "Storage needs formatting\n\nPress and hold" :
            "No pictures yet\n\nSend one from Badge Studio");
        if (g_tony_dir.count) { lv_obj_add_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
        else { lv_obj_clear_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
        lv_scr_load(g_tscr_gal);
        if (g_tony_rx_active) { g_tmedia_need_draw = 1; tony_settings_close(); return; }
        lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
        g_tmedia_need_draw = 0;
        /* The picture goes straight to the panel. Drop LVGL's pending redraw of the
         * black screen, or a notice shown next would paint that over the picture. */
        if (g_tony_dir.count) { lv_obj_update_layout(g_tscr_gal); _lv_inv_area(lv_disp_get_default(), NULL); }
        tony_draw_current_media();
    } else if (p == TONY_PAGE_SHADE) {
        tony_refresh_shade();
        lv_scr_load(g_tscr_shade);
    } else if (p == TONY_PAGE_DELETE) {
        g_tdel_seq = g_tony_dir.seq;
        u8 bad = tony_storage_bad();
        lv_label_set_text(g_tlbl_del_info, bad ? "Erase all pictures?" :
            g_tony_dir.items[g_tgallery_idx].kind == 2 ? "Delete this picture?" : "Delete this animation?");
        lv_label_set_text(lv_obj_get_child(g_delete_button, 0), bad ? "Erase" : "Delete");
        lv_obj_clear_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);
    } else if (p == TONY_PAGE_SETTINGS) {
        tony_list_open(0);
    } else if (p == TONY_PAGE_ABOUT) {
        tony_list_open(1);
    } else if (p == TONY_PAGE_POWER) {
        lv_scr_load(g_tscr_pwr);
    }
    tony_settings_close();
}

static void tony_open_update(lv_event_t *e)
{
    /* Ignore gesture-bleed clicks right after switching screens (BLE remote passes e == NULL) */
    if (e && !tony_page_ready()) { return; }
    /* Switch cleanly from SuperBand BLE mode to DonutCatDev's verified RCSP OTA Update mode */
    if (badge_ble_battery_gate()) { return; }
    g_tony_superband_mode = 0;
    ble_off();
    tony_settings_flush();
    update_open_cb(e);
}

static void tony_gal_gesture_cb(lv_event_t *e)
{
    if (g_tpage != TONY_PAGE_GALLERY) { return; }   /* the delete question is open */
    if (g_tony_touch_locked) { tony_lock_show_hint(); return; }
    tony_lock_card_hide(0);
    lv_indev_t *in = lv_indev_get_act();
    lv_dir_t d = lv_indev_get_gesture_dir(in);
    u8 total = (u8)(g_tony_dir.count);
    if (d == LV_DIR_BOTTOM) {
        g_tgal_swipe_ms = timer_get_ms();
        tony_show_page(TONY_PAGE_SHADE);
        return;
    }
    if ((d == LV_DIR_LEFT || d == LV_DIR_RIGHT) && total > 1) {
        g_tgal_swipe_ms = g_tslide_ms = timer_get_ms();
        if (in) { lv_indev_wait_release(in); }
        photo_resume();
        tony_media_select((u8)((g_tgallery_idx + (d == LV_DIR_LEFT ? 1 : total - 1)) % total));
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
    if (g_tpage == TONY_PAGE_DELETE) { if (tony_page_ready()) { tony_show_gallery(); } return; }
    /* Ignore tap immediately after swiping photos or entering Gallery */
    if (!tony_page_ready() || (timer_get_ms() - g_tgal_swipe_ms) < 260UL) { return; }
    tony_show_page(TONY_PAGE_SHADE);
}
/* Press and hold a picture: delete it. */
static void tony_gal_hold_cb(lv_event_t *e)
{
    (void)e;
    if (g_tony_touch_locked) { tony_lock_show_hint(); return; }
    if (!tony_page_ready() || g_tpage != TONY_PAGE_GALLERY || g_tony_rx_active ||
        (!g_tony_dir.count && !tony_storage_bad())) { return; }
    tony_show_page(TONY_PAGE_DELETE);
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
static void tony_open_page_cb(lv_event_t *e)
{
    if (tony_page_ready()) { tony_show_page((tony_page_t)(size_t)lv_event_get_user_data(e)); }
}
static void tony_del_ok_cb(lv_event_t *e)
{
    (void)e;
    if (!tony_page_ready()) { return; }
    if (tony_storage_bad()) {
        if (tony_media_reset() < 0) {
            lv_label_set_text(g_tlbl_del_info, "Couldn't erase. Try again.");
            return;
        }
        g_tgallery_idx = 0;
        tony_show_page(TONY_PAGE_GALLERY);
        return;
    }
    /* The gallery changed over Bluetooth since the question was asked. */
    if (g_tdel_seq != g_tony_dir.seq) { tony_show_page(TONY_PAGE_GALLERY); return; }
    if (g_tgallery_idx < g_tony_dir.count) {
        u32 up_idx = (u32)(g_tgallery_idx);
        if (tony_media_delete(up_idx, 0) < 0) {
            lv_label_set_text(g_tlbl_del_info, "Not deleted. Try again.");
            return;
        }
        u8 total = (u8)(g_tony_dir.count);
        if (g_tgallery_idx >= total) { g_tgallery_idx = 0; }
    }
    tony_show_page(TONY_PAGE_GALLERY);
}
/* On and off; the time itself is in Settings. */
static void tony_slide_toggle_cb(lv_event_t *e)
{
    static u8 last = 3;                  /* 10 s */
    if (e && !tony_page_ready()) { return; }
    if (ob_set[OB_SLIDE]) { last = ob_set[OB_SLIDE]; ob_set[OB_SLIDE] = 0; }
    else { ob_set[OB_SLIDE] = last; }
    ob_set_dirty = 1;
    ob_set_ms = timer_get_ms();
    tony_refresh_shade();
}
static void tony_set_br_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    tony_setting_cycle(OB_BRIGHT);
    tony_refresh_shade();
}
static void tony_pwr_sleep_cb(lv_event_t *e)   { if (e && !tony_page_ready()) { return; } g_tony_dbg_cmd = 9; } /* the main loop does it */
static void tony_pwr_restart_cb(lv_event_t *e) { if (e && !tony_page_ready()) { return; } ble_off(); tony_settings_flush(); cpu_reset(); }
static void tony_pwr_off_cb(lv_event_t *e)
{
    if (e && !tony_page_ready()) { return; }
    if (get_charge_online_flag()) { badge_warn_show("On the charger\nUnplug it first,\nthen power off."); return; }
    ob_settings_save();
    bg02_request_power_off();
}
static void tony_go_back_cb(lv_event_t *e)   { if (e && !tony_page_ready()) { return; } tony_go_back(); }

static void tony_ui_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (g_on_update_scr || g_charge_active || g_warn_active || g_badge_locked) { return; }

    if (ob_set_apply) {
        ob_set_apply = 0;
        tony_setting_apply();
        tony_set_refresh();
        ob_set_dirty = 1;
        ob_set_ms = timer_get_ms();
    }
    /* Wait for a pause so stepping through values does not wear the flash. */
    if (ob_set_dirty && timer_get_ms() - ob_set_ms >= 2000UL) { ob_settings_save(); }

    /* Handle remote BLE Debug Console commands safely inside LVGL task */
    if (g_tony_dbg_cmd && g_tony_dbg_cmd != 9) { /* 9 = sleep: handled by the main loop */
        u8 cmd = g_tony_dbg_cmd;
        g_tony_dbg_cmd = 0;
        if (cmd == 1) {
            tony_open_update(NULL);
            return;
        } else if (cmd == 2) {
            ble_off();
            tony_settings_flush();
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
        } else if (cmd >= 10 && cmd <= 20) {
            tony_show_page((tony_page_t)(cmd - 10));
            return;
        }
    }

    /* Gallery edited over Bluetooth: keep showing the same picture if it is still there. */
    if (g_tony_dir_changed) {
        g_tony_dir_changed = 0;
        u8 idx = 0;
        while (idx < g_tony_dir.count && g_tony_dir.items[idx].off != g_tshown_off) { idx++; }
        u8 same = idx < g_tony_dir.count;
        if (!same) {
            idx = g_tgallery_idx;
            if (idx >= g_tony_dir.count) { idx = g_tony_dir.count ? (u8)(g_tony_dir.count - 1) : 0; }
        }
        if (same) { g_tgallery_idx = idx; }
        else { tony_media_select(idx); g_tmedia_need_draw = 1; }
        if (g_tpage == TONY_PAGE_DELETE || !g_tony_dir.count) { tony_show_page(TONY_PAGE_GALLERY); }
    }

    /* Handle completed SuperBand photo/video upload */
    if (g_tony_media_dirty) {
        g_tony_media_dirty = 0;
        if (g_tony_dir.count) { g_tgallery_idx = (u8)(g_tony_dir.count - 1); }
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
                    lv_label_set_text_fmt(g_tlbl_gal_rx, "Upload %d%%", pct);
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


    if (tony_power_hold()) { return; }

    /* Keep live BLE connection & battery indicators fresh while Shade/Settings is open */
    if (g_tpage == TONY_PAGE_SHADE || g_tpage == TONY_PAGE_SETTINGS || g_tpage == TONY_PAGE_ABOUT) {
        static u32 last_stat_ms;
        u32 now = timer_get_ms();
        if (now - last_stat_ms >= 500UL) {
            last_stat_ms = now;
            if (g_tpage == TONY_PAGE_SHADE) { tony_refresh_shade(); }
            else { tony_set_refresh(); }
        }
        return;
    }

    if (g_tpage == TONY_PAGE_GALLERY) {
        /* Progress while Home (or both buttons) is held for 1.5s to lock or unlock.
         * Locking waits 400ms so a normal Home press does not flash the overlay. */
        u16 hold = g_badge_home_hold_ms;
        if (hold > (g_tony_touch_locked ? 0 : 400)) {
            int bw = (int)(((u32)hold * 136UL) / 1500UL);
            if (bw < 6) { bw = 6; }
            if (!g_tlock_holding) {
                if (g_tony_touch_locked) { tony_lock_card_set(0x4ADE80, "Unlocking...", "Keep holding", bw, 0); }
                else { tony_lock_card_set(0xFACC15, "Locking...", "Keep holding", bw, 0); }
                g_tlock_holding = 1;
            } else {
                photo_resume();
                lv_obj_set_width(g_tbar_lock, bw);
            }
            return;
        } else if (g_tlock_holding) {
            g_tlock_holding = 0;
            if (g_tony_touch_locked) { tony_lock_show_hint(); }
            else { tony_lock_card_hide(1); }
        }
        tony_battery_notice();
        tony_charge_pill();
        if (g_tlock_hide_ms && (int)(timer_get_ms() - g_tlock_hide_ms) >= 0) {
            tony_lock_card_hide(1);
        }
        u8 total = (u8)(g_tony_dir.count);
        /* Pictures stay for the chosen time. Clips play once, however long they are. */
        u8 clip = total && g_tony_dir.items[g_tgallery_idx % total].kind == 1 && !g_tclip_single &&
                  lv_obj_has_flag(g_tbad, LV_OBJ_FLAG_HIDDEN);
        if (!tony_slideshow_running()) { g_tclip_done = 0; }
        else if (clip ? g_tclip_done : timer_get_ms() - g_tslide_ms >= ob_slide_s[ob_set[OB_SLIDE]] * 1000UL) {
            g_tslide_ms = timer_get_ms();
            photo_resume();             /* full speed to decode; the still then rests again */
            tony_media_select((u8)((g_tgallery_idx + 1) % total));
            g_tmedia_need_draw = 1;
        }
        if (!total || !tony_gallery_owns_panel()) { return; }
        u8 idx = (u8)(g_tgallery_idx % total);
        if (g_tmedia_need_draw || g_tony_dir.items[idx].kind == 1) {
            g_tmedia_need_draw = 0;
            tony_draw_current_media();
        }
    }
}

/* Battery test, called from the main loop awake or asleep. See OB_BT_ID. */
static void badge_lock_enter(void);
static void badge_lock_wake(void);
static void tony_batt_test_tick(void)
{
    static u8 loaded, phase_set;
    static u32 last_s, rec_s, sum, cnt;
    u32 now = timer_get_ms(), s = now / 1000UL;
    if (s == last_s || s < 10) { return; }
    last_s = s;
    u8 chg = get_charge_online_flag();
    if (!loaded) {
        loaded = 1;
        if (syscfg_read(OB_BT_ID, &ob_bt, sizeof(ob_bt)) != sizeof(ob_bt) || ob_bt.ver != 1 || ob_bt.n > OB_BT_MAX) {
            memset(&ob_bt, 0, sizeof(ob_bt));
        }
        if (ob_bt.state == BT_RUN && !chg) { ob_bt_add(BT_GAP, 0); }  /* restarted: note it, carry on */
        rec_s = s; phase_set = 0xFF;
    }
    u8 req = ob_bt_req;
    ob_bt_req = 0;
    if (req == 1) { ob_bt.n = 0; ob_bt.state = BT_ARMED; ob_bt_save(); }
    if (req == 2 && ob_bt.state) { ob_bt.state = BT_DONE; ob_bt_save(); }
    if (ob_bt.state == BT_ARMED && chg) { ob_bt.state = BT_CHARGED; ob_bt_save(); }
    else if (ob_bt.state == BT_CHARGED && !chg) {
        ob_bt.state = BT_RUN; ob_bt_save();
        rec_s = s; sum = cnt = 0; phase_set = 0xFF;
    } else if (ob_bt.state == BT_RUN && chg) { ob_bt.state = BT_DONE; ob_bt_save(); }
    if (ob_bt.state != BT_RUN) { return; }

    u8 ph = (ob_bt.n / OB_BT_HOUR) % 3;
    if (s - rec_s >= 240) { sum += get_vbat_value(); cnt++; }     /* average the last minute */
    if (s - rec_s >= 300) {
        ob_bt_add(ph, sum / cnt);
        rec_s = s; sum = cnt = 0;
        if (ob_bt.state != BT_RUN) { return; }
        ph = (ob_bt.n / OB_BT_HOUR) % 3;
    }
    if (g_on_update_scr || g_badge_update_active || g_tony_rx_active || g_charge_active || g_warn_active) { return; }
    /* Put the badge in this hour's state, and back again 30 s after someone used it. */
    u8 idle = lv_disp_get_inactive_time(NULL) >= 30000UL;
    if (ph == BT_SLEEP) {
        if (!g_badge_locked && (phase_set != ph || idle)) { badge_lock_enter(); }
        phase_set = ph;
        return;
    }
    if (g_badge_locked) { badge_lock_wake(); phase_set = 0xFF; }
    u8 want = ph == BT_STILL ? 2 : 1, cur = g_tgallery_idx;
    if (phase_set == ph && (!idle || (g_tpage == TONY_PAGE_GALLERY && cur < g_tony_dir.count &&
                                      g_tony_dir.items[cur].kind == want))) { return; }
    phase_set = ph;
    for (u8 i = 0; i < g_tony_dir.count; i++) {
        if (g_tony_dir.items[i].kind == want) { tony_media_select(i); break; }
    }
    if (g_tony_dir.count) { tony_show_page(TONY_PAGE_GALLERY); }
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

/* A padlock drawn from boxes; the built-in font has none. s: 1 = 11 px, 2 = 22 px wide. */
static void tony_mk_padlock(lv_obj_t *parent, int x, int y, int s, u32 col, lv_obj_t **shackle, lv_obj_t **body)
{
    for (int i = 0; i < 2; i++) {
        lv_obj_t *o = lv_obj_create(parent);
        lv_obj_remove_style_all(o);
        lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(o, i ? 11 * s : 7 * s, i ? 8 * s : 8 * s);
        lv_obj_align(o, LV_ALIGN_CENTER, x, y + (i ? 3 * s : -3 * s));
        lv_obj_set_style_radius(o, i ? 2 * s : 4 * s, 0);
        lv_obj_set_style_border_color(o, lv_color_hex(col), 0);
        lv_obj_set_style_bg_color(o, lv_color_hex(col), 0);
        if (i) { lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0); if (body) { *body = o; } }
        else { lv_obj_set_style_border_width(o, s == 1 ? 2 : 3, 0); if (shackle) { *shackle = o; } }
    }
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

static lv_obj_t *tony_mk_scr(u32 bg, int blur, lv_event_cb_t gest)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s, lv_color_hex(bg), 0);
    if (gest) { lv_obj_add_event_cb(s, gest, LV_EVENT_GESTURE, NULL); }
    if (blur) { tony_mk_blur_bg(s); }
    return s;
}

static void tony_notice_btn_cb(lv_event_t *e)
{
    extern volatile u8 g_badge_btn_ev;
    (void)e;
    if (tony_page_ready()) { g_badge_btn_ev = 2; }   /* same as a press of Home, handled by the main loop */
}

/* One look for every full-screen message: ringed icon, title, details and an
 * optional button. Built on first use, then only updated. */
static void tony_notice(lv_obj_t *scr, u32 col, const char *sym, const char *ttl, const char *sub, const char *btn)
{
    lv_obj_t *box = lv_obj_get_user_data(scr);
    if (!box) {
        lv_obj_set_style_bg_color(scr, lv_color_hex(0x070D1F), 0);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
        box = lv_obj_create(scr);
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, 240, 240);
        lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(scr, box);
        lv_obj_t *ring = lv_obj_create(box);
        lv_obj_remove_style_all(ring);
        lv_obj_set_size(ring, 56, 56);
        lv_obj_align(ring, LV_ALIGN_TOP_MID, 0, 34);
        lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(ring, 2, 0);
        lv_obj_center(lv_label_create(ring));
        for (int i = 0; i < 2; i++) {
            lv_obj_t *l = lv_label_create(box);
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_color(l, lv_color_hex(i ? 0xCBD5E1 : 0xFFFFFF), 0);
            lv_obj_align(l, LV_ALIGN_TOP_MID, 0, i ? 126 : 102);
        }
        tony_mk_pill(box, 184, 104, 32, 0x334155, "", tony_notice_btn_cb, NULL);
    }
    lv_obj_t *ring = lv_obj_get_child(box, 0), *b = lv_obj_get_child(box, 3);
    lv_obj_set_style_border_color(ring, lv_color_hex(col), 0);
    lv_obj_set_style_text_color(ring, lv_color_hex(col), 0);
    lv_label_set_text(lv_obj_get_child(ring, 0), sym);
    lv_label_set_text(lv_obj_get_child(box, 1), ttl);
    lv_label_set_text(lv_obj_get_child(box, 2), sub);
    if (btn) { lv_label_set_text(lv_obj_get_child(b, 0), btn); lv_obj_clear_flag(b, LV_OBJ_FLAG_HIDDEN); }
    else { lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN); }
    g_tpage_enter_ms = timer_get_ms();
}

static void tony_update_notice(lv_obj_t *scr, u8 running)
{
    if (running) { tony_notice(scr, 0x4ADE80, LV_SYMBOL_DOWNLOAD, "Updating", "Keep the badge close.\nIt restarts when done,\nin about 4 minutes.", NULL); }
    else { tony_notice(scr, 0x38BDF8, LV_SYMBOL_DOWNLOAD, "Ready to update", "Send the new firmware\nfrom Badge Studio", "Cancel"); }
}

static void tony_ui_build(void)
{
    tony_media_init();
    ob_settings_load();
    tony_setting_apply();
    /* Holding a picture deletes it; LVGL's 400ms default is easy to hit by accident. */
    for (lv_indev_t *in = lv_indev_get_next(NULL); in; in = lv_indev_get_next(in)) {
        in->driver->long_press_time = 700;
    }

    /* 1. Gallery / Home screen (solid opaque black so LVGL never flushes uninitialized snow) */
    g_tscr_gal = tony_mk_scr(0x000000, 0, tony_gal_gesture_cb);
    lv_obj_set_style_bg_opa(g_tscr_gal, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(g_tscr_gal, tony_photo_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_tscr_gal, tony_gal_tap_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(g_tscr_gal, tony_gal_hold_cb, LV_EVENT_LONG_PRESSED, NULL);
    g_empty_gallery = lv_label_create(g_tscr_gal);
    lv_label_set_text(g_empty_gallery, "");
    lv_obj_set_style_text_color(g_empty_gallery, lv_color_white(), 0);
    lv_obj_set_style_text_align(g_empty_gallery, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(g_empty_gallery);
    g_tlbl_gal_rx = lv_label_create(g_tscr_gal);
    lv_obj_set_style_text_color(g_tlbl_gal_rx, lv_color_white(), 0);
    lv_obj_set_style_bg_color(g_tlbl_gal_rx, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_tlbl_gal_rx, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(g_tlbl_gal_rx, 6, 0);
    lv_obj_set_style_radius(g_tlbl_gal_rx, 10, 0);
    lv_obj_align(g_tlbl_gal_rx, LV_ALIGN_BOTTOM_MID, 0, -24);
    lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);

    g_tbad = lv_obj_create(g_tscr_gal);
    lv_obj_remove_style_all(g_tbad);
    lv_obj_set_size(g_tbad, 240, 240);
    lv_obj_clear_flag(g_tbad, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(g_tbad, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_tbad, LV_OPA_COVER, 0);
    lv_obj_t *bad = lv_label_create(g_tbad);
    lv_label_set_text_static(bad, LV_SYMBOL_WARNING "\n\nCan't display this file\n\nPress and hold to delete");
    lv_obj_set_style_text_color(bad, lv_color_hex(0xFACC15), 0);
    lv_obj_set_style_text_align(bad, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(bad);
    lv_obj_add_flag(g_tbad, LV_OBJ_FLAG_HIDDEN);

    /* Lock notice: a band across the picture, which stays visible around it. */
    g_tlock_card = lv_obj_create(g_tscr_gal);
    lv_obj_remove_style_all(g_tlock_card);
    lv_obj_set_size(g_tlock_card, 240, 60);
    lv_obj_align(g_tlock_card, LV_ALIGN_TOP_MID, 0, 132);
    lv_obj_clear_flag(g_tlock_card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(g_tlock_card, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_tlock_card, LV_OPA_COVER, 0);
    tony_mk_padlock(g_tlock_card, -78, -3, 2, 0xFACC15, &g_tlock_shackle, &g_tlock_body);
    g_tlbl_lock_ttl = lv_label_create(g_tlock_card);
    lv_obj_align(g_tlbl_lock_ttl, LV_ALIGN_TOP_LEFT, 64, 9);
    g_tlbl_lock_sub = lv_label_create(g_tlock_card);
    lv_obj_set_style_text_color(g_tlbl_lock_sub, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(g_tlbl_lock_sub, LV_ALIGN_TOP_LEFT, 64, 28);
    g_tbar_lock = tony_mk_bar(g_tlock_card, 51, 136, 4, 0x4ADE80);
    lv_obj_set_width(g_tbar_lock, 0);
    lv_obj_add_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN);

    /* Delete question: a sheet over the lower half of the picture. */
    g_tdel = lv_obj_create(g_tscr_gal);
    lv_obj_remove_style_all(g_tdel);
    lv_obj_set_size(g_tdel, 240, 112);
    lv_obj_align(g_tdel, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(g_tdel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(g_tdel, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_tdel, LV_OPA_COVER, 0);
    g_tlbl_del_info = lv_label_create(g_tdel);
    lv_obj_set_style_text_color(g_tlbl_del_info, lv_color_white(), 0);
    lv_obj_align(g_tlbl_del_info, LV_ALIGN_TOP_MID, 0, 12);
    g_delete_button = tony_mk_tile(g_tdel, -41, 40, 76, 36, 0xDC2626, 0xDC2626, "Delete", tony_del_ok_cb, NULL);
    tony_mk_tile(g_tdel, 41, 40, 76, 36, 0x334155, 0x334155, "Cancel", tony_go_back_cb, NULL);
    lv_obj_add_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);

    /* The one menu: tap the picture or swipe down */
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
    lv_obj_add_event_cb(g_tscr_shade, tony_shade_cb, LV_EVENT_SHORT_CLICKED, NULL);  /* tap outside the buttons */
    g_tlbl_shade_clk = lv_label_create(g_tscr_shade);
    lv_obj_set_style_text_color(g_tlbl_shade_clk, lv_color_hex(0xE0F2FE), 0);
    g_tlbl_shade_bat = lv_label_create(g_tscr_shade);
    lv_obj_set_pos(g_tlbl_shade_bat, 60, 64);           /* the ends of the bar below */
    lv_obj_t *ver = lv_label_create(g_tscr_shade);
    lv_label_set_text_static(ver, OB_VERSION);
    lv_obj_set_style_text_color(ver, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(ver, LV_ALIGN_TOP_RIGHT, -60, 64);
    g_tbar_shade_bat = tony_mk_bar(g_tscr_shade, 86, 120, 5, 0x4ADE80);

    g_tbtn_shade_ble = tony_mk_tile(g_tscr_shade, -49, 104, 92, 38, 0x172554, 0x38BDF8, "", tony_ble_toggle_cb, NULL);
    lv_obj_t *sbr = tony_mk_tile(g_tscr_shade, 49, 104, 92, 38, 0x2E230B, 0xFACC15, LV_SYMBOL_EYE_OPEN " 70%", tony_set_br_cb, NULL);
    g_tlbl_shade_br = lv_obj_get_child(sbr, 0);
    g_tbtn_shade_sld = tony_mk_tile(g_tscr_shade, -49, 148, 92, 38, 0x1E293B, 0x475569, "", tony_slide_toggle_cb, NULL);
    lv_obj_t *lk = tony_mk_tile(g_tscr_shade, 49, 148, 92, 38, 0x0B2F26, 0x38AE82, "Lock", tony_lock_cb, NULL);
    lv_obj_align(lv_obj_get_child(lk, 0), LV_ALIGN_CENTER, 9, 0);
    tony_mk_padlock(lk, -21, 0, 1, 0xFFFFFF, NULL, NULL);
    tony_mk_tile(g_tscr_shade, -32, 192, 58, 30, 0x1E1B4B, 0x818CF8, LV_SYMBOL_SETTINGS, tony_open_page_cb, (void *)TONY_PAGE_SETTINGS);
    tony_mk_tile(g_tscr_shade,  32, 192, 58, 30, 0x3B1219, 0xEF5664, LV_SYMBOL_POWER, tony_open_page_cb, (void *)TONY_PAGE_POWER);

    /* 8. Settings is built when opened: see tony_list_open. */

    /* 9. Power screen (Restart + Power Off + Cancel) */
    g_tscr_pwr = tony_mk_scr(0x0A1024, 1, NULL);
    lv_obj_t *ph = lv_label_create(g_tscr_pwr);
    lv_obj_set_style_text_color(ph, lv_color_white(), 0);
    lv_label_set_text(ph, "Power");
    lv_obj_align(ph, LV_ALIGN_TOP_MID, 0, 24);
    tony_mk_pill(g_tscr_pwr, 50,  144, 34, 0x0EA5E9, "Sleep",     tony_pwr_sleep_cb, NULL);
    tony_mk_pill(g_tscr_pwr, 92,  144, 34, 0xF59E0B, "Restart",   tony_pwr_restart_cb, NULL);
    tony_mk_pill(g_tscr_pwr, 134, 144, 34, 0xEF4444, "Power Off", tony_pwr_off_cb, NULL);
    tony_mk_pill(g_tscr_pwr, 180, 104, 30, 0x334155, "Cancel",    tony_go_back_cb, NULL);

    lv_obj_add_event_cb(g_tscr_pwr,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);

    lv_timer_create(tony_ui_timer_cb, 16, NULL);
    tony_show_page(TONY_PAGE_GALLERY);
}

#endif /* OPENBADGE_UI_H */
