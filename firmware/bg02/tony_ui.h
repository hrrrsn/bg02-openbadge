/*
 * Tony E-Badge — LVGL v8 Round 240x240 UI, Pull-Down Status Shade
 * Designed for BG02 (LJ733_MB_V1.5, ST7789P3, CST816D, PB7 ADKEY).
 * Preserves DonutCatDev's verified BG02 UPDATE (RCSP AE00) and soft power-off paths.
 */
#ifndef TONY_UI_H
#define TONY_UI_H

#include "audio_config.h"
#include "volume_node.h"
#include "tony_fitpro.h"
/* Keep page numbering compatible with Tony's BLE console. */
#define TONY_GAME_IDLE 1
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
    TONY_PAGE_UNUSED_3,
    TONY_PAGE_UNUSED_4,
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

static lv_obj_t *g_empty_gallery, *g_tscr_gal, *g_tscr_menu, *g_tscr_shade;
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
static lv_obj_t *g_tlbl_del_info;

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
    return g_tony_dir.count && g_tscr_gal && lv_scr_act() == g_tscr_gal &&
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
                          g_tgallery_idx < g_tony_dir.count &&
                          g_tony_dir.items[g_tgallery_idx].kind == 2);
    /* Keep interactive UI screens (Menu, Shade, Settings) at full CPU speed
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
    if (!g_tony_dir.count) { return; }
    if (g_tgallery_idx >= g_tony_dir.count) { g_tgallery_idx = 0; }
    const tony_media_item_t *it = &g_tony_dir.items[g_tgallery_idx];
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
    if (p == TONY_PAGE_UNUSED_3 || p == TONY_PAGE_UNUSED_4) { p = TONY_PAGE_MENU; }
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
        if (g_tony_dir.count) { lv_obj_add_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
        else { lv_obj_clear_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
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
    } else if (p == TONY_PAGE_FLASHLIGHT) {
        lv_obj_set_style_bg_color(g_tscr_light, lv_color_white(), 0);
        lcd_drv_backlight_ctrl(100);
        lv_scr_load(g_tscr_light);
    } else if (p == TONY_PAGE_LIGHT) {
        static const u32 lcols[6] = {0xFFFFFF, 0xFF5E7E, 0x38BDF8, 0x4ADE80, 0xFACC15, 0xA855F7};
        lv_obj_set_style_bg_color(g_tscr_light, lv_color_hex(lcols[g_tlamp_idx % 6]), 0);
        lv_scr_load(g_tscr_light);
    } else if (p == TONY_PAGE_DELETE) {
        u32 idx = (u32)g_tgallery_idx;
        lv_obj_add_flag(g_delete_button, LV_OBJ_FLAG_HIDDEN);
        if (!media_ready || media_readonly) {
            lv_label_set_text(g_tlbl_del_info, "Storage needs format\nReset media index?");
            lv_label_set_text(lv_obj_get_child(g_delete_button, 0), "Format");
            lv_obj_clear_flag(g_delete_button, LV_OBJ_FLAG_HIDDEN);
        } else if (idx >= g_tony_dir.count) {
            lv_label_set_text(g_tlbl_del_info, "Gallery empty");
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
    u8 total = (u8)(g_tony_dir.count);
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
    if (g_tgallery_idx < g_tony_dir.count) {
        u32 up_idx = (u32)(g_tgallery_idx);
        if (tony_media_delete(up_idx, 0) < 0) {
            lv_label_set_text(g_tlbl_del_info, "Not deleted\nStorage busy or error");
            return;
        }
        u8 total = (u8)(g_tony_dir.count);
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
        u8 total = (u8)(g_tony_dir.count);
        if (g_tpage == TONY_PAGE_SLIDESHOW && total > 1 &&
            timer_get_ms() - g_tslide_ms >= 3000UL) {
            g_tslide_ms = timer_get_ms();
            g_tgallery_idx = (u8)((g_tgallery_idx + 1) % total);
            g_tmedia_need_draw = 1;
            g_tavi_cursor = 12;
        }
        if (!total || !tony_gallery_owns_panel()) { return; }
        u8 idx = (u8)(g_tgallery_idx % total);
        if (g_tmedia_need_draw || g_tony_dir.items[idx].kind == 1) {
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
    g_empty_gallery = lv_label_create(g_tscr_gal);
    lv_label_set_text(g_empty_gallery, "Gallery empty\nSend a photo or GIF\nTap for menu");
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

    static const int rx[8] = {  0,   0,  64,  80,  36, -36, -80, -64 };
    static const int ry[8] = {0, -82, -51,  18,  74,  74,  18, -51 };
    static const u32 rcol[8] = {0xEC4899, 0xFA9448, 0x16B6BC, 0xE9AD35, 0xEF5664, 0x7365ED, 0x38AE82, 0x64748B};
    static const char *const rsym[8] = {
        NULL, LV_SYMBOL_IMAGE, LV_SYMBOL_CHARGE, LV_SYMBOL_EYE_OPEN,
        LV_SYMBOL_TRASH, LV_SYMBOL_SETTINGS, LV_SYMBOL_DOWNLOAD, LV_SYMBOL_POWER
    };
    for (int i = 1; i < 8; i++) {
        lv_obj_t *b = lv_btn_create(g_tscr_menu);
        lv_obj_set_size(b, 46, 46);
        lv_obj_align(b, LV_ALIGN_CENTER, rx[i], ry[i]);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(rcol[i]), 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_add_flag(b, LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_event_cb(b, tony_menu_btn_cb, LV_EVENT_SHORT_CLICKED, (void *)(size_t)i);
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

    lv_obj_add_event_cb(g_tscr_light, tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_del,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_set,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_pwr,   tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(g_tscr_find,  tony_back_gesture_cb, LV_EVENT_GESTURE, NULL);

    lv_timer_create(tony_ui_timer_cb, 16, NULL);
    tony_show_page(TONY_PAGE_GALLERY);
}

#endif /* TONY_UI_H */
