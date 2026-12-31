/* Page changes, taps and swipes, and the UI timer. */
#pragma once

static int ob_storage_bad(void) { return !media_ready || media_readonly; }

static void ob_show_page_raw(ob_page_t p, u8 push_hist)
{
    if (p == OB_PAGE_UNUSED_1 || p == OB_PAGE_UNUSED_4 || p == OB_PAGE_UNUSED_5 ||
        p == OB_PAGE_UNUSED_6 || p == OB_PAGE_UNUSED_7) { p = OB_PAGE_SHADE; }
    /* The delete question sits over the picture it is about. */
    if (p == OB_PAGE_DELETE && lv_scr_act() != g_tscr_gal) { ob_show_page_raw(OB_PAGE_GALLERY, 0); }
    photo_resume();
    if (p == OB_PAGE_GALLERY) { lv_disp_trig_activity(NULL); }
    if (push_hist && p != g_tpage && p != OB_PAGE_GALLERY) {
        if (g_thist_sp < 8) { g_thist[g_thist_sp++] = g_tpage; }
    }
    if (p == OB_PAGE_GALLERY) { g_thist_sp = 0; }
    g_tpage = p;
    g_ob_cur_page = (u8)p;
    g_tpage_enter_ms = timer_get_ms();
    {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) { lv_indev_wait_release(indev); }
    }
    ob_dbg_log("PAGE -> %u", (unsigned)p);
    if (p != OB_PAGE_DELETE) {
        ob_media_select(g_tgallery_idx);
        lv_obj_add_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);
    }
    g_tslide_ms = timer_get_ms();

    if (p == OB_PAGE_GALLERY) {
        ob_lock_card_hide(0);
        lv_label_set_text(g_empty_gallery, ob_storage_bad() ? "Storage needs formatting\n\nPress and hold" :
            "No pictures yet\n\nSend one from Badge Studio");
        if (g_ob_dir.count) { lv_obj_add_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
        else { lv_obj_clear_flag(g_empty_gallery, LV_OBJ_FLAG_HIDDEN); }
        lv_scr_load(g_tscr_gal);
        if (g_ob_rx_active) { g_tmedia_need_draw = 1; ob_settings_close(); return; }
        lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
        g_tmedia_need_draw = 0;
        /* The picture goes straight to the panel. Drop LVGL's pending redraw of the
         * black screen, or a notice shown next would paint that over the picture. */
        if (g_ob_dir.count) { lv_obj_update_layout(g_tscr_gal); _lv_inv_area(lv_disp_get_default(), NULL); }
        ob_draw_current_media();
    } else if (p == OB_PAGE_SHADE) {
        ob_refresh_shade();
        lv_scr_load(g_tscr_shade);
    } else if (p == OB_PAGE_DELETE) {
        g_tdel_seq = g_ob_dir.seq;
        u8 bad = ob_storage_bad();
        lv_label_set_text(g_tlbl_del_info, bad ? "Erase all pictures?" :
            g_ob_dir.items[g_tgallery_idx].kind == 2 ? "Delete this picture?" : "Delete this animation?");
        lv_label_set_text(lv_obj_get_child(g_delete_button, 0), bad ? "Erase" : "Delete");
        lv_obj_clear_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);
    } else if (p == OB_PAGE_SETTINGS) {
        ob_list_open(0);
    } else if (p == OB_PAGE_ABOUT) {
        ob_list_open(1);
    } else if (p == OB_PAGE_POWER) {
        lv_scr_load(g_tscr_pwr);
    }
    ob_settings_close();
}

static void ob_open_update(lv_event_t *e)
{
    /* Ignore gesture-bleed clicks right after switching screens (BLE remote passes e == NULL) */
    if (e && !ob_page_ready()) { return; }
    /* Switch cleanly from SuperBand BLE mode to DonutCatDev's verified RCSP OTA Update mode */
    if (badge_ble_battery_gate()) { return; }
    g_ob_superband_mode = 0;
    ble_off();
    ob_settings_flush();
    update_open_cb(e);
}

static void ob_gal_gesture_cb(lv_event_t *e)
{
    if (g_tpage != OB_PAGE_GALLERY) { return; }   /* the delete question is open */
    if (g_ob_touch_locked) { ob_lock_show_hint(); return; }
    ob_lock_card_hide(0);
    lv_indev_t *in = lv_indev_get_act();
    lv_dir_t d = lv_indev_get_gesture_dir(in);
    u8 total = (u8)(g_ob_dir.count);
    if (d == LV_DIR_BOTTOM) {
        g_tgal_swipe_ms = timer_get_ms();
        ob_show_page(OB_PAGE_SHADE);
        return;
    }
    if ((d == LV_DIR_LEFT || d == LV_DIR_RIGHT) && total > 1) {
        g_tgal_swipe_ms = g_tslide_ms = timer_get_ms();
        if (in) { lv_indev_wait_release(in); }
        photo_resume();
        ob_media_select((u8)((g_tgallery_idx + (d == LV_DIR_LEFT ? 1 : total - 1)) % total));
        g_tmedia_need_draw = 0;
        /* Brief backlight blank during 4-wire SPI GRAM write prevents half-old/half-new tear */
        lcd_drv_backlight_ctrl(0);
        ob_draw_current_media();
        lcd_wait_busy();
        os_time_dly(2);
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
        return;
    }
    (void)e;
}
static void ob_gal_tap_cb(lv_event_t *e)
{
    (void)e;
    if (g_ob_touch_locked) { ob_lock_show_hint(); return; }
    ob_lock_card_hide(0);
    if (g_tpage == OB_PAGE_DELETE) { if (ob_page_ready()) { ob_show_gallery(); } return; }
    /* Ignore tap immediately after swiping photos or entering Gallery */
    if (!ob_page_ready() || (timer_get_ms() - g_tgal_swipe_ms) < 260UL) { return; }
    ob_show_page(OB_PAGE_SHADE);
}
/* Press and hold a picture: delete it. */
static void ob_gal_hold_cb(lv_event_t *e)
{
    (void)e;
    if (g_ob_touch_locked) { ob_lock_show_hint(); return; }
    if (!ob_page_ready() || g_tpage != OB_PAGE_GALLERY || g_ob_rx_active ||
        (!g_ob_dir.count && !ob_storage_bad())) { return; }
    ob_show_page(OB_PAGE_DELETE);
}
static void ob_shade_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    if (e && lv_event_get_code(e) == LV_EVENT_GESTURE) {
        lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
        if (d != LV_DIR_TOP && d != LV_DIR_RIGHT) { return; }
    }
    ob_show_page(OB_PAGE_GALLERY);
}
static void ob_back_gesture_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_get_act());
    if (d != LV_DIR_RIGHT) { return; }
    ob_go_back();
}
static void ob_open_page_cb(lv_event_t *e)
{
    if (ob_page_ready()) { ob_show_page((ob_page_t)(size_t)lv_event_get_user_data(e)); }
}
static void ob_del_ok_cb(lv_event_t *e)
{
    (void)e;
    if (!ob_page_ready()) { return; }
    if (ob_storage_bad()) {
        if (ob_media_reset() < 0) {
            lv_label_set_text(g_tlbl_del_info, "Couldn't erase. Try again.");
            return;
        }
        g_tgallery_idx = 0;
        ob_show_page(OB_PAGE_GALLERY);
        return;
    }
    /* The gallery changed over Bluetooth since the question was asked. */
    if (g_tdel_seq != g_ob_dir.seq) { ob_show_page(OB_PAGE_GALLERY); return; }
    if (g_tgallery_idx < g_ob_dir.count) {
        u32 up_idx = (u32)(g_tgallery_idx);
        if (ob_media_delete(up_idx, 0) < 0) {
            lv_label_set_text(g_tlbl_del_info, "Not deleted. Try again.");
            return;
        }
        u8 total = (u8)(g_ob_dir.count);
        if (g_tgallery_idx >= total) { g_tgallery_idx = 0; }
    }
    ob_show_page(OB_PAGE_GALLERY);
}
/* On and off; the time itself is in Settings. */
static void ob_slide_toggle_cb(lv_event_t *e)
{
    static u8 last = 3;                  /* 10 s */
    if (e && !ob_page_ready()) { return; }
    if (ob_set[OB_SLIDE]) { last = ob_set[OB_SLIDE]; ob_set[OB_SLIDE] = 0; }
    else { ob_set[OB_SLIDE] = last; }
    ob_set_dirty = 1;
    ob_set_ms = timer_get_ms();
    ob_refresh_shade();
}
static void ob_set_br_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    ob_setting_cycle(OB_BRIGHT);
    ob_refresh_shade();
}
static void ob_pwr_sleep_cb(lv_event_t *e)   { if (e && !ob_page_ready()) { return; } g_ob_dbg_cmd = 9; } /* the main loop does it */
static void ob_pwr_restart_cb(lv_event_t *e) { if (e && !ob_page_ready()) { return; } ble_off(); ob_settings_flush(); cpu_reset(); }
static void ob_pwr_off_cb(lv_event_t *e)
{
    if (e && !ob_page_ready()) { return; }
    if (get_charge_online_flag()) { badge_warn_show("On the charger\nUnplug it first,\nthen power off."); return; }
    ob_settings_save();
    bg02_request_power_off();
}
static void ob_go_back_cb(lv_event_t *e)   { if (e && !ob_page_ready()) { return; } ob_go_back(); }

static void ob_ui_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (g_on_update_scr || g_charge_active || g_warn_active || g_badge_locked) { return; }

    if (ob_set_apply) {
        ob_set_apply = 0;
        ob_setting_apply();
        ob_set_refresh();
        ob_set_dirty = 1;
        ob_set_ms = timer_get_ms();
    }
    /* Wait for a pause so stepping through values does not wear the flash. */
    if (ob_set_dirty && timer_get_ms() - ob_set_ms >= 2000UL) { ob_settings_save(); }

    /* Handle remote BLE Debug Console commands safely inside LVGL task */
    if (g_ob_dbg_cmd && g_ob_dbg_cmd != 9) { /* 9 = sleep: handled by the main loop */
        u8 cmd = g_ob_dbg_cmd;
        g_ob_dbg_cmd = 0;
        if (cmd == 1) {
            ob_open_update(NULL);
            return;
        } else if (cmd == 2) {
            ble_off();
            ob_settings_flush();
            cpu_reset();
            return;
        } else if (cmd == 3) {
            if (ob_media_reset() < 0) {
                ob_dbg_log("ERR: clear failed (busy or flash error)");
                return;
            }
            ob_dbg_log("OK: media cleared");
            g_tgallery_idx = 0;
            ob_show_page(OB_PAGE_GALLERY);
            return;
        } else if (cmd == 4) {
            lv_mem_monitor_t m;
            lv_mem_monitor(&m);
            ob_dbg_log("STAT BAT=%u%%(%umV) LV=%uB/%u%% MEDIA=%u/%u FREE=%uK",
                (unsigned)get_vbat_percent(), (unsigned)get_vbat_value(),
                (unsigned)m.free_size, (unsigned)m.used_pct,
                (unsigned)g_ob_dir.count, (unsigned)OB_MAX_ITEMS,
                (unsigned)(ob_media_free_bytes() / 1024UL));
        } else if (cmd >= 10 && cmd <= 20) {
            ob_show_page((ob_page_t)(cmd - 10));
            return;
        }
    }

    /* Gallery edited over Bluetooth: keep showing the same picture if it is still there. */
    if (g_ob_dir_changed) {
        g_ob_dir_changed = 0;
        u8 idx = 0;
        while (idx < g_ob_dir.count && g_ob_dir.items[idx].off != g_tshown_off) { idx++; }
        u8 same = idx < g_ob_dir.count;
        if (!same) {
            idx = g_tgallery_idx;
            if (idx >= g_ob_dir.count) { idx = g_ob_dir.count ? (u8)(g_ob_dir.count - 1) : 0; }
        }
        if (same) { g_tgallery_idx = idx; }
        else { ob_media_select(idx); g_tmedia_need_draw = 1; }
        if (g_tpage == OB_PAGE_DELETE || !g_ob_dir.count) { ob_show_page(OB_PAGE_GALLERY); }
    }

    /* Handle completed SuperBand photo/video upload */
    if (g_ob_media_dirty) {
        g_ob_media_dirty = 0;
        if (g_ob_dir.count) { g_tgallery_idx = (u8)(g_ob_dir.count - 1); }
        ob_show_page(OB_PAGE_GALLERY);
    }

    /* Show upload progress overlay if SuperBand is pushing a file */
    {
        static int s_last_rx_pct = -1;
        if (g_ob_rx_active && g_ob_rx_expected) {
            if ((u32)(timer_get_ms() - g_ob_rx_last_ms) >= 6000UL) {
                ob_fitpro_rx_abort();
                s_last_rx_pct = -1;
                lv_obj_add_flag(g_tlbl_gal_rx, LV_OBJ_FLAG_HIDDEN);
                g_tmedia_need_draw = 1;
            } else {
                int pct = (int)((g_ob_rx_used * 100UL) / g_ob_rx_expected);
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


    if (ob_power_hold()) { return; }

    /* Keep live BLE connection & battery indicators fresh while Shade/Settings is open */
    if (g_tpage == OB_PAGE_SHADE || g_tpage == OB_PAGE_SETTINGS || g_tpage == OB_PAGE_ABOUT) {
        static u32 last_stat_ms;
        u32 now = timer_get_ms();
        if (now - last_stat_ms >= 500UL) {
            last_stat_ms = now;
            if (g_tpage == OB_PAGE_SHADE) { ob_refresh_shade(); }
            else { ob_set_refresh(); }
        }
        return;
    }

    if (g_tpage == OB_PAGE_GALLERY) {
        /* Progress while Home (or both buttons) is held for 1.5s to lock or unlock.
         * Locking waits 400ms so a normal Home press does not flash the overlay. */
        u16 hold = g_badge_home_hold_ms;
        if (hold > (g_ob_touch_locked ? 0 : 400)) {
            int bw = (int)(((u32)hold * 136UL) / 1500UL);
            if (bw < 6) { bw = 6; }
            if (!g_tlock_holding) {
                if (g_ob_touch_locked) { ob_lock_card_set(0x4ADE80, "Unlocking...", "Keep holding", bw, 0); }
                else { ob_lock_card_set(0xFACC15, "Locking...", "Keep holding", bw, 0); }
                g_tlock_holding = 1;
            } else {
                photo_resume();
                lv_obj_set_width(g_tbar_lock, bw);
            }
            return;
        } else if (g_tlock_holding) {
            g_tlock_holding = 0;
            if (g_ob_touch_locked) { ob_lock_show_hint(); }
            else { ob_lock_card_hide(1); }
        }
        ob_battery_notice();
        ob_charge_pill();
        if (g_tlock_hide_ms && (int)(timer_get_ms() - g_tlock_hide_ms) >= 0) {
            ob_lock_card_hide(1);
        }
        u8 total = (u8)(g_ob_dir.count);
        /* Pictures stay for the chosen time. Clips play once, however long they are. */
        u8 clip = total && g_ob_dir.items[g_tgallery_idx % total].kind == 1 && !g_tclip_single &&
                  lv_obj_has_flag(g_tbad, LV_OBJ_FLAG_HIDDEN);
        if (!ob_slideshow_running()) { g_tclip_done = 0; }
        else if (clip ? g_tclip_done : timer_get_ms() - g_tslide_ms >= ob_slide_s[ob_set[OB_SLIDE]] * 1000UL) {
            g_tslide_ms = timer_get_ms();
            photo_resume();             /* full speed to decode; the still then rests again */
            ob_media_select((u8)((g_tgallery_idx + 1) % total));
            g_tmedia_need_draw = 1;
        }
        if (!total || !ob_gallery_owns_panel()) { return; }
        u8 idx = (u8)(g_tgallery_idx % total);
        if (g_tmedia_need_draw || g_ob_dir.items[idx].kind == 1) {
            g_tmedia_need_draw = 0;
            ob_draw_current_media();
        }
    }
}
