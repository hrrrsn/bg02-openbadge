/* Pages, UI state, Bluetooth switch and the quick panel text. */
#pragma once

extern void cpu_reset(void);
extern u8   get_vbat_percent(void);
extern u8   bt_rcsp_ble_conn_num(void);
extern int  lcd_drv_backlight_ctrl(u8 percent);

/* In battery_test.h and console.h, which come later */
static int ob_bt_running(void);
static int ob_bt_hourly(void);
static void ob_dbg_log(const char *fmt, ...);

/* Forward hooks from lvgl_main.c */
static void update_open_cb(lv_event_t *e);
static void brightness_cb(lv_event_t *e);
static void ble_on(void);
static void ble_off(void);
static void bg02_request_power_off(void);
static void badge_warn_show(const char *txt);

/* Page numbers are part of the console protocol. */
typedef enum {
    OB_PAGE_GALLERY = 0,
    OB_PAGE_UNUSED_1,
    OB_PAGE_SHADE,
    OB_PAGE_ABOUT,
    OB_PAGE_UNUSED_4,
    OB_PAGE_UNUSED_5,
    OB_PAGE_UNUSED_6,
    OB_PAGE_UNUSED_7,
    OB_PAGE_DELETE,
    OB_PAGE_SETTINGS,
    OB_PAGE_POWER,
} ob_page_t;

static ob_page_t g_tpage = OB_PAGE_GALLERY;
static ob_page_t g_thist[8];
static u8  g_thist_sp = 0;
static u8  g_tgallery_idx = 0;
static u32 g_tavi_cursor  = 12;
static u8  g_tclip_done, g_tclip_single;  /* slideshow: clip played once / has one frame */
static u32 g_tslide_ms    = 0;
static u32 g_tpage_enter_ms = 0;
static u32 g_tgal_swipe_ms  = 0;
static u32 g_tble_tog_ms    = 0;
static volatile u8 g_ob_ble_req = 0; /* 1=off, 2=on (handled outside LVGL callback) */
static u8  g_tmedia_need_draw = 1;

static int ob_page_ready(void)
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
static u8 g_ob_sleep_idx = 0; /* 0=Always On, 1=20s, 2=60s, 3=5m */
static u8 g_ob_autolock_en = 0;    /* 1 = auto-lock touch on Home after 10s */
static u8 g_ob_touch_locked = 0;   /* 1 = touch locked; hold Home 1.5s to unlock */
static u8 g_ob_lock_manual = 0;    /* locked by the user: stays locked across sleep */
static u8 g_tlock_holding = 0;
static u32 g_tlock_hide_ms = 0;

extern volatile u16 g_badge_home_hold_ms, g_badge_power_hold_ms;

static u32 ob_sleep_timeout_ms(void)
{
    static const u32 ms[4] = { 0UL, 20000UL, 60000UL, 300000UL };
    if (ob_bt_hourly()) { return 0; }
    return ms[g_ob_sleep_idx & 3];
}
static lv_obj_t *g_tlbl_del_info;
static lv_obj_t *ob_mk_scr(u32 bg, int blur, lv_event_cb_t gest);
static void ob_back_gesture_cb(lv_event_t *e);

static void ob_fmt_clock(char *buf, int sz)
{
    u32 v = g_ob_clock_word;
    if (!v) { snprintf(buf, sz, "--:--"); return; }
    /* Packed time: hour << 12 | minute << 6 | second. Advance it by uptime. */
    u32 secs = ((v >> 12) & 31) * 3600UL + ((v >> 6) & 63) * 60UL + (v & 63) +
               (timer_get_ms() - g_ob_clock_ms) / 1000UL;
    snprintf(buf, sz, "%02u:%02u", (unsigned)(secs / 3600UL % 24), (unsigned)(secs / 60UL % 60));
}

static void ob_show_page_raw(ob_page_t p, u8 push_hist);
static void ob_draw_current_media(void);
static void ob_show_page(ob_page_t p) { ob_show_page_raw(p, 1); }
static void ob_go_back(void)
{
    if (g_thist_sp > 0) {
        ob_show_page_raw(g_thist[--g_thist_sp], 0);
    } else {
        ob_show_page_raw(OB_PAGE_GALLERY, 0);
    }
}
static void ob_show_gallery(void)
{
    g_thist_sp = 0;
    ob_show_page_raw(OB_PAGE_GALLERY, 0);
}
static void ob_show_settings(void) { ob_show_page_raw(OB_PAGE_SETTINGS, 0); }
static void ob_set_refresh(void);


static void ob_ble_refresh(void)
{
    u8 on = g_ble_want_on, conn = bt_rcsp_ble_conn_num() ? 1 : 0;
    if (!g_tbtn_shade_ble) { return; }
    lv_obj_set_style_bg_color(g_tbtn_shade_ble, lv_color_hex(!on ? 0x1E293B : conn ? 0x0B2F26 : 0x172554), 0);
    lv_obj_set_style_border_color(g_tbtn_shade_ble, lv_color_hex(!on ? 0x475569 : conn ? 0x4ADE80 : 0x38BDF8), 0);
    lv_label_set_text(lv_obj_get_child(g_tbtn_shade_ble, 0),
        !on ? LV_SYMBOL_BLUETOOTH " Off" : conn ? LV_SYMBOL_BLUETOOTH " Linked" : LV_SYMBOL_BLUETOOTH " On");
}

static void ob_ble_toggle_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    u32 now = timer_get_ms();
    if ((u32)(now - g_tble_tog_ms) < 600UL) { return; }
    g_tble_tog_ms = now;
    if (g_ble_want_on) {
        g_ble_want_on = 0;
        g_ob_ble_req = 1;
    } else {
        g_ob_superband_mode = 1;
        g_ble_want_on = 1;
        g_ob_ble_req = 2;
    }
    ob_ble_off = !g_ble_want_on;
    ob_set_dirty = 1;
    ob_set_ms = now;
    ob_ble_refresh();
}

/* Bluetooth as the user left it: after a start, a charge or a cancelled update. */
static void ob_ble_restore(void)
{
    g_ob_superband_mode = 1;
    if (ob_ble_off) { ble_off(); g_ble_want_on = 0; }
    else { g_ble_want_on = 1; ble_on(); }
}

/* Main loop, awake or asleep. Some hosts keep the link open after their app has
 * let go of it, and a connected badge cannot be found by anyone else. So hang up
 * when asked, or after three minutes without traffic. */
#define OB_LINK_IDLE_MS 180000UL
static int ob_link_should_drop(void)
{
    static u8 was;
    static u32 bye_ms;
    u32 now = timer_get_ms();
    if (!bt_rcsp_ble_conn_num() || g_on_update_scr || g_badge_update_active) { was = g_ob_bye = 0; return 0; }
    if (!was) { was = 1; g_ob_link_ms = now; }
    if (g_ob_bye == 1) { g_ob_bye = 2; bye_ms = now; }         /* let the reply out first */
    if (!(g_ob_bye == 2 && now - bye_ms >= 200UL) && (s32)(now - g_ob_link_ms) < (s32)OB_LINK_IDLE_MS) { return 0; }
    was = g_ob_bye = 0;
    return 1;
}

static const char *const ob_slide_txt[7] = { "Off", "3 s", "5 s", "10 s", "30 s", "1 min", "5 min" };

/* Main loop, awake or asleep. 1 = nothing has connected for the chosen time. The
 * switch-off is saved like one made by hand, so Bluetooth stays off until asked for. */
static int ob_ble_idle_off(void)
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

static void ob_refresh_shade(void)
{
    char clk[16];
    /* The clock is only known once OpenBadge Studio has set it. */
    u8 big = g_ob_clock_word && !ob_bt_running();
    if (big) { ob_fmt_clock(clk, sizeof(clk)); }
    lv_label_set_text(g_tlbl_shade_clk, big ? clk : ob_bt_running() ? "Battery test" : "OpenBadge");
    lv_obj_set_style_text_font(g_tlbl_shade_clk, big ? &lv_font_montserrat_36 : LV_FONT_DEFAULT, 0);
    lv_obj_align(g_tlbl_shade_clk, LV_ALIGN_TOP_MID, 0, big ? 20 : 32);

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

    ob_ble_refresh();
    if (g_tbtn_shade_sld) {
        u8 s = ob_set[OB_SLIDE];
        lv_obj_set_style_bg_color(g_tbtn_shade_sld, lv_color_hex(s ? 0x172554 : 0x1E293B), 0);
        lv_obj_set_style_border_color(g_tbtn_shade_sld, lv_color_hex(s ? 0x38BDF8 : 0x475569), 0);
        lv_label_set_text_fmt(lv_obj_get_child(g_tbtn_shade_sld, 0), LV_SYMBOL_IMAGE " %s", ob_slide_txt[s]);
    }
    if (g_tlbl_shade_br) {
        lv_label_set_text_fmt(g_tlbl_shade_br, LV_SYMBOL_EYE_OPEN " %u%%",
            (unsigned)g_bright_pct[g_bright_idx]);
    }
}
