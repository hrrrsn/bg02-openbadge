/* Bands over the picture: lock, power off, battery and charge. */
#pragma once

/* The SDK refreshes again at the end of lv_timer_handler. The gallery
 * screen handles touch only, except while showing upload or lock overlays. */
int ob_gallery_owns_panel(void)
{
    return g_ob_dir.count && g_tscr_gal && lv_scr_act() == g_tscr_gal &&
           lv_obj_has_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN) &&
           lv_obj_has_flag(g_tdel, LV_OBJ_FLAG_HIDDEN) &&
           (!g_tbad || lv_obj_has_flag(g_tbad, LV_OBJ_FLAG_HIDDEN)) &&
           (!g_tlock_card || lv_obj_has_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN));
}

static void ob_lock_card_set(u32 col, const char *ttl, const char *sub, int bw, u32 hide_delay_ms)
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
static void ob_band_set(u32 col, const char *ttl, const char *sub, int bw, u32 hide_delay_ms)
{
    ob_lock_card_set(col, ttl, sub, bw, hide_delay_ms);
    lv_obj_add_flag(g_tlock_shackle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(g_tlock_body, LV_OBJ_FLAG_HIDDEN);
}

/* Hold Power: 3, 2, 1, off. Letting go cancels. Returns 1 while it owns the screen. */
#define OB_POWER_HOLD_MS 3400UL
static void ob_pwr_off_cb(lv_event_t *e);
static void ob_lock_card_hide(u8 redraw);
static void ob_lock_show_hint(void);
static int ob_power_hold(void)
{
    static u8 st, shown;                 /* 1 = counting, 2 = done or refused, until let go */
    u16 held = g_badge_power_hold_ms;
    if (!held) {
        if (st == 1) { ob_lock_card_hide(1); }
        st = 0;
        return 0;
    }
    if (held < 400 || st == 2) { return st == 2; }
    if (!st) {
        if (g_ob_rx_active) { return 0; }
        if (g_tpage != OB_PAGE_GALLERY) { ob_show_gallery(); }
        shown = 0;
        if (g_ob_touch_locked) { st = 2; ob_lock_show_hint(); return 0; }
        if (get_charge_online_flag()) {
            st = 2;
            ob_band_set(0x38BDF8, LV_SYMBOL_CHARGE "  Charging", "Unplug to power off", 0, 2500UL);
            return 0;
        }
        st = 1;
    }
    if (held >= OB_POWER_HOLD_MS) {
        st = 2;
        ob_band_set(0xF87171, LV_SYMBOL_POWER "  Powering off", "Let go", 136, 0);
        ob_pwr_off_cb(NULL);           /* the main loop waits for the key to come up */
        return 1;
    }
    u8 left = (u8)((OB_POWER_HOLD_MS - held + 999UL) / 1000UL);
    if (left > 3) { left = 3; }
    if (left != shown) {
        char t[28];
        shown = left;
        snprintf(t, sizeof(t), LV_SYMBOL_POWER "  Power off in %u", (unsigned)left);
        ob_band_set(0xF87171, t, "Let go to cancel", 0, 0);
    }
    lv_obj_set_width(g_tbar_lock, (int)((held - 400UL) * 136UL / (OB_POWER_HOLD_MS - 400UL)));
    return 1;
}

/* Charge level on the picture while the badge is plugged in. */
static void ob_charge_pill(void)
{
    extern u8 get_charge_full_flag(void);
    char t[sizeof(g_ob_pill)] = "";
    u8 full = get_charge_full_flag(), pct = get_vbat_percent();
    if (get_charge_online_flag()) {
        if (full) { snprintf(t, sizeof(t), LV_SYMBOL_CHARGE " Full"); }
        else { snprintf(t, sizeof(t), LV_SYMBOL_CHARGE " %u%%", pct > 100 ? 100U : (unsigned)pct); }
    } else if (ob_bt_running()) { snprintf(t, sizeof(t), "%u%%", (unsigned)pct); }   /* for a camera to follow */
    if (!strcmp(t, g_ob_pill)) { return; }
    strcpy(g_ob_pill, t);
    g_ob_pill_col = full ? 0x38BDF8 : 0x4ADE80;
    photo_resume();
    g_tmedia_need_draw = 1;
}

/* Once at 15% and once at 5%, over the picture, for four seconds. */
static void ob_battery_notice(void)
{
    static u8 told;                      /* 1 = at 15%, 2 = at 5% */
    u8 pct = get_vbat_percent();
    if (get_charge_online_flag() || pct > 20) { told = 0; return; }
    u8 lvl = pct <= 5 ? 2 : pct <= 15 ? 1 : 0;
    if (lvl <= told || !ob_gallery_owns_panel()) { return; }
    told = lvl;
    char sub[24];
    snprintf(sub, sizeof(sub), lvl == 2 ? "%u%%, charge now" : "%u%% left", (unsigned)pct);
    ob_band_set(lvl == 2 ? 0xF87171 : 0xFACC15, LV_SYMBOL_BATTERY_1 "  Low battery", sub, 0, 4000UL);
}

static void ob_lock_card_hide(u8 redraw)
{
    g_tlock_hide_ms = 0;
    g_tlock_holding = 0;
    if (g_tlock_card && !lv_obj_has_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(g_tlock_card, LV_OBJ_FLAG_HIDDEN);
        if (redraw) { g_tmedia_need_draw = 1; }
    }
}

static void ob_lock_show_hint(void)
{
    ob_lock_card_set(0xFACC15, "Locked", "Hold Home to unlock", 0, 1500UL);
}

/* Home and "both buttons" read as the same voltage on BG02 (Home shorts the
 * shared pin to ground), so holding either Home or both toggles the lock. */
static void ob_touch_lock(void)
{
    if (g_ob_rx_active) { return; }
    ob_show_gallery();
    g_ob_touch_locked = 1;
    g_ob_lock_manual = 1;
    ob_lock_show_hint();
}

static void ob_lock_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    ob_touch_lock();
}
