/* Pictures, clips, slideshow and touch lock. */
#pragma once

static void ob_media_select(u8 idx)
{
    g_tgallery_idx = idx;
    g_tavi_cursor = 12;
    g_tclip_done = g_tclip_single = 0;
    g_tavi_bad = 0;
    if (g_tbad) { lv_obj_add_flag(g_tbad, LV_OBJ_FLAG_HIDDEN); }
}

/* The slideshow is a setting, not a page: it carries on after a lock, a sleep,
 * a visit to the menu or a restart, until it is turned off. */
static int ob_slideshow_running(void)
{
    return !ob_bt_hourly() && ob_set[OB_SLIDE] && g_tpage == OB_PAGE_GALLERY && g_ob_dir.count > 1;
}

/* The item the slideshow shows next. Shuffled, every item comes up once before
 * any repeats; the round starts again when the gallery changes. */
static u8 ob_slide_next(void)
{
    static u32 seen, seq, rnd;
    _Static_assert(OB_MAX_ITEMS <= 32, "one bit per item");
    u32 n = g_ob_dir.count, all = n < 32 ? (1UL << n) - 1 : 0xFFFFFFFFUL;
    if (!ob_set[OB_SHUFFLE]) { return (u8)((g_tgallery_idx + 1) % n); }
    if (seq != g_ob_dir.seq) { seq = g_ob_dir.seq; seen = 0; }
    seen |= 1UL << g_tgallery_idx;
    if ((seen & all) == all) { seen = 1UL << g_tgallery_idx; }
    rnd = (rnd ^ timer_get_ms()) * 1664525UL + 1013904223UL;
    u32 left = 0;
    for (u32 i = 0; i < n; i++) { left += !(seen >> i & 1); }
    u32 k = (rnd >> 16) % left;
    for (u32 i = 0; i < n; i++) { if (!(seen >> i & 1) && !k--) { return (u8)i; } }
    return 0;
}

static void ob_photo_pressed(lv_event_t *e)
{
    (void)e;
    photo_resume();
}

/* Speeds a clip may run at. After each frame: too slow, go up at once; 30 frames that
 * would also fit the step below, go down. The step is kept for the next clip. */
static const u16 ob_clip_mhz[] = { 96, 128, 160, 200, 240, OB_CPU_MAX };
static u8 g_clip_step = 2;

static void ob_clip_pace(u32 took, u32 period)
{
    static u8 n;
    static u32 worst;
    g_ob_frame_ms = (u16)took;
    if (g_ob_cpu_mhz != ob_clip_mhz[g_clip_step]) { return; }     /* drawn at another speed */
    u32 budget = period * 3 / 4;                                  /* the main loop needs some too */
    if (budget > period - 12) { budget = period - 12; }
    if (took > budget) {
        if (g_clip_step + 1U < sizeof(ob_clip_mhz) / sizeof(ob_clip_mhz[0])) { g_clip_step++; }
        n = 0; worst = 0;
        return;
    }
    if (took > worst) { worst = took; }
    if (++n < 30) { return; }
    if (g_clip_step && worst * ob_clip_mhz[g_clip_step] / ob_clip_mhz[g_clip_step - 1] < budget * 4 / 5) { g_clip_step--; }
    n = 0; worst = 0;
}

static void ob_photo_power_tick(void)
{
    u32 idle = lv_disp_get_inactive_time(NULL);
    /* Auto Lock: lock touch after 10s idle on Home screen (photo or video). */
    if (g_ob_autolock_en && !g_ob_touch_locked &&
        g_tpage == OB_PAGE_GALLERY &&
        !g_ob_rx_active && !g_on_update_scr && !g_badge_update_active &&
        idle >= 10000UL) {
        g_ob_touch_locked = 1;
        ob_lock_show_hint();
        return;
    }
    int showing = (g_tpage == OB_PAGE_GALLERY && ob_gallery_owns_panel() &&
                   g_tgallery_idx < g_ob_dir.count);
    int still = showing && g_ob_dir.items[g_tgallery_idx].kind == 2;
    /* Menus, transfers and updates run at full CPU speed so every tap feels instant.
     * Slow down only when nobody is touching the badge or connected to it. */
    if (!showing || (still && g_tmedia_need_draw) || g_ob_rx_active || g_ob_media_dirty ||
        g_ob_dbg_cmd || g_on_update_scr || g_badge_update_active ||
        idle < 3000 || (bt_rcsp_ble_conn_num() && !g_ob_cpu_force)) {
        photo_resume();
        return;
    }
    ob_cpu(g_ob_cpu_force ? g_ob_cpu_force : still ? OB_CPU_STILL : ob_clip_mhz[g_clip_step]);
    g_badge_idle_slow = still ? 1 : 2;
    if (!still) { return; }
    /* In Always On mode, never dim the backlight; CPU still runs low-power. */
    if (g_ob_sleep_idx == 0 || ob_slideshow_running()) { return; }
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

static u32 ob_avi_period_ms(const ob_media_item_t *it)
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

static void ob_draw_current_media(void)
{
    if (!g_ob_dir.count) { return; }
    if (g_tgallery_idx >= g_ob_dir.count) { ob_media_select(0); }
    const ob_media_item_t item = g_ob_dir.items[g_tgallery_idx], *it = &item;
    int res = -2;
    g_tshown_off = it->off;
    if (it->kind == 2) {
        res = ob_draw_flash_jpeg(it->off, it->len);
    } else if (it->kind == 1) {
        u32 now = timer_get_ms();
        if (g_tavi_cursor == 12) {
            g_tavi_period = ob_avi_period_ms(it);
            g_tavi_due = now;
        } else if ((int)(now - g_tavi_due) < 0) { return; }
        g_tavi_due += g_tavi_period;
        if ((int)(now - g_tavi_due) >= 0) { g_tavi_due = now + g_tavi_period; }
        u32 faddr = 0, flen = 0, prev = g_tavi_cursor;
        res = ob_avi_next_frame(it, &g_tavi_cursor, &faddr, &flen);
        if (res == 0 && prev != 12 && g_tavi_cursor <= prev) {       /* back at the first frame */
            g_tclip_single = g_tavi_cursor == prev;
            if (!g_tclip_single && ob_slideshow_running()) { g_tclip_done = 1; g_tavi_cursor = 12; return; }
        }
        if (res == 0) {
            u32 t = timer_get_ms();
            res = ob_draw_flash_avi_frame(faddr, flen);
            ob_clip_pace(timer_get_ms() - t, g_tavi_period);
        }
    }
    if (res == 0) { g_tavi_bad = 0; }
    /* One damaged video frame is skipped; a file that never decodes says so. */
    else if (res == -1 && ++g_tavi_bad >= (it->kind == 2 ? 1 : 3) && g_tbad) {
        ob_dbg_log("ERR: item %u cannot be decoded", (unsigned)(g_tgallery_idx + 1));
        lv_obj_clear_flag(g_tbad, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *g_delete_button;

static void ob_touch_unlock(void)
{
    g_ob_touch_locked = 0;
    g_ob_lock_manual = 0;
    g_tlock_holding = 0;
    photo_resume();
    lv_disp_trig_activity(NULL);
    ob_lock_card_set(0x4ADE80, "Unlocked", "Touch is back on", 136, 650UL);
}
