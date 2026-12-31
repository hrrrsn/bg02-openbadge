/* Shared widgets, full-screen notices, and the code that builds all screens. */
#pragma once

static lv_obj_t *ob_mk_blur_bg(lv_obj_t *parent)
{
    lv_obj_t *img = lv_img_create(parent);
    lv_img_set_src(img, &g_ob_blur_dsc);
    lv_img_set_zoom(img, 1536); /* 40x40 * 6 = 240x240 pre-blurred frosted glass */
    lv_img_set_antialias(img, false); /* 4x faster render on CPU (source is already 2-pass blurred) */
    lv_obj_center(img);
    lv_obj_add_flag(img, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return img;
}

#define ob_mk_pill(parent, y, w, h, bg, txt, cb, ud) \
    ob_mk_tile((parent), 0, (y), (w), (h), (bg), (bg), (txt), (cb), (ud))

static lv_obj_t *ob_mk_tile(lv_obj_t *parent, int x_off, int y, int w, int h, u32 bg, u32 border, const char *txt, lv_event_cb_t cb, void *ud)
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
static void ob_mk_padlock(lv_obj_t *parent, int x, int y, int s, u32 col, lv_obj_t **shackle, lv_obj_t **body)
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

static lv_obj_t *ob_mk_bar(lv_obj_t *parent, int y, int w, int h, u32 fill_col)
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

static lv_obj_t *ob_mk_scr(u32 bg, int blur, lv_event_cb_t gest)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s, lv_color_hex(bg), 0);
    if (gest) { lv_obj_add_event_cb(s, gest, LV_EVENT_GESTURE, NULL); }
    if (blur) { ob_mk_blur_bg(s); }
    return s;
}

static void ob_notice_btn_cb(lv_event_t *e)
{
    extern volatile u8 g_badge_btn_ev;
    (void)e;
    if (ob_page_ready()) { g_badge_btn_ev = 2; }   /* same as a press of Home, handled by the main loop */
}

/* One look for every full-screen message: ringed icon, title, details and an
 * optional button. Built on first use, then only updated. */
static void ob_notice(lv_obj_t *scr, u32 col, const char *sym, const char *ttl, const char *sub, const char *btn)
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
        ob_mk_pill(box, 184, 104, 32, 0x334155, "", ob_notice_btn_cb, NULL);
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

static void ob_update_notice(lv_obj_t *scr, u8 running)
{
    if (running) { ob_notice(scr, 0x4ADE80, LV_SYMBOL_DOWNLOAD, "Updating", "Keep the badge close.\nIt restarts when done,\nin about 4 minutes.", NULL); }
    else { ob_notice(scr, 0x38BDF8, LV_SYMBOL_DOWNLOAD, "Ready to update", "Send the new firmware\nfrom OpenBadge Studio", "Cancel"); }
}

static void ob_ui_build(void)
{
    ob_media_init();
    ob_settings_load();
    ob_setting_apply();
    /* Holding a picture deletes it; LVGL's 400ms default is easy to hit by accident. */
    for (lv_indev_t *in = lv_indev_get_next(NULL); in; in = lv_indev_get_next(in)) {
        in->driver->long_press_time = 700;
    }

    /* 1. Gallery / Home screen (solid opaque black so LVGL never flushes uninitialized snow) */
    g_tscr_gal = ob_mk_scr(0x000000, 0, ob_gal_gesture_cb);
    lv_obj_set_style_bg_opa(g_tscr_gal, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(g_tscr_gal, ob_photo_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_tscr_gal, ob_gal_tap_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(g_tscr_gal, ob_gal_hold_cb, LV_EVENT_LONG_PRESSED, NULL);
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
    ob_mk_padlock(g_tlock_card, -78, -3, 2, 0xFACC15, &g_tlock_shackle, &g_tlock_body);
    g_tlbl_lock_ttl = lv_label_create(g_tlock_card);
    lv_obj_align(g_tlbl_lock_ttl, LV_ALIGN_TOP_LEFT, 64, 9);
    g_tlbl_lock_sub = lv_label_create(g_tlock_card);
    lv_obj_set_style_text_color(g_tlbl_lock_sub, lv_color_hex(0xE2E8F0), 0);
    lv_obj_align(g_tlbl_lock_sub, LV_ALIGN_TOP_LEFT, 64, 28);
    g_tbar_lock = ob_mk_bar(g_tlock_card, 51, 136, 4, 0x4ADE80);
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
    g_delete_button = ob_mk_tile(g_tdel, -41, 40, 76, 36, 0xDC2626, 0xDC2626, "Delete", ob_del_ok_cb, NULL);
    ob_mk_tile(g_tdel, 41, 40, 76, 36, 0x334155, 0x334155, "Cancel", ob_go_back_cb, NULL);
    lv_obj_add_flag(g_tdel, LV_OBJ_FLAG_HIDDEN);

    /* The one menu: tap the picture or swipe down */
    g_tscr_shade = ob_mk_scr(0x070D1F, 1, ob_shade_cb);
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
    lv_obj_add_event_cb(g_tscr_shade, ob_shade_cb, LV_EVENT_SHORT_CLICKED, NULL);  /* tap outside the buttons */
    g_tlbl_shade_clk = lv_label_create(g_tscr_shade);
    lv_obj_set_style_text_color(g_tlbl_shade_clk, lv_color_hex(0xE0F2FE), 0);
    g_tlbl_shade_bat = lv_label_create(g_tscr_shade);
    lv_obj_set_pos(g_tlbl_shade_bat, 60, 64);           /* the ends of the bar below */
    lv_obj_t *ver = lv_label_create(g_tscr_shade);
    lv_label_set_text_static(ver, OB_VERSION);
    lv_obj_set_style_text_color(ver, lv_color_hex(0xCBD5E1), 0);
    lv_obj_align(ver, LV_ALIGN_TOP_RIGHT, -60, 64);
    g_tbar_shade_bat = ob_mk_bar(g_tscr_shade, 86, 120, 5, 0x4ADE80);

    g_tbtn_shade_ble = ob_mk_tile(g_tscr_shade, -49, 104, 92, 38, 0x172554, 0x38BDF8, "", ob_ble_toggle_cb, NULL);
    lv_obj_t *sbr = ob_mk_tile(g_tscr_shade, 49, 104, 92, 38, 0x2E230B, 0xFACC15, LV_SYMBOL_EYE_OPEN " 70%", ob_set_br_cb, NULL);
    g_tlbl_shade_br = lv_obj_get_child(sbr, 0);
    g_tbtn_shade_sld = ob_mk_tile(g_tscr_shade, -49, 148, 92, 38, 0x1E293B, 0x475569, "", ob_slide_toggle_cb, NULL);
    lv_obj_t *lk = ob_mk_tile(g_tscr_shade, 49, 148, 92, 38, 0x0B2F26, 0x38AE82, "Lock", ob_lock_cb, NULL);
    lv_obj_align(lv_obj_get_child(lk, 0), LV_ALIGN_CENTER, 9, 0);
    ob_mk_padlock(lk, -21, 0, 1, 0xFFFFFF, NULL, NULL);
    ob_mk_tile(g_tscr_shade, -32, 192, 58, 30, 0x1E1B4B, 0x818CF8, LV_SYMBOL_SETTINGS, ob_open_page_cb, (void *)OB_PAGE_SETTINGS);
    ob_mk_tile(g_tscr_shade,  32, 192, 58, 30, 0x3B1219, 0xEF5664, LV_SYMBOL_POWER, ob_open_page_cb, (void *)OB_PAGE_POWER);

    /* 8. Settings is built when opened: see ob_list_open. */

    /* 9. Power screen (Restart + Power Off + Cancel) */
    g_tscr_pwr = ob_mk_scr(0x0A1024, 1, NULL);
    lv_obj_t *ph = lv_label_create(g_tscr_pwr);
    lv_obj_set_style_text_color(ph, lv_color_white(), 0);
    lv_label_set_text(ph, "Power");
    lv_obj_align(ph, LV_ALIGN_TOP_MID, 0, 24);
    ob_mk_pill(g_tscr_pwr, 50,  144, 34, 0x0EA5E9, "Sleep",     ob_pwr_sleep_cb, NULL);
    ob_mk_pill(g_tscr_pwr, 92,  144, 34, 0xF59E0B, "Restart",   ob_pwr_restart_cb, NULL);
    ob_mk_pill(g_tscr_pwr, 134, 144, 34, 0xEF4444, "Power Off", ob_pwr_off_cb, NULL);
    ob_mk_pill(g_tscr_pwr, 180, 104, 30, 0x334155, "Cancel",    ob_go_back_cb, NULL);

    lv_obj_add_event_cb(g_tscr_pwr,   ob_back_gesture_cb, LV_EVENT_GESTURE, NULL);

    lv_timer_create(ob_ui_timer_cb, 16, NULL);
    ob_show_page(OB_PAGE_GALLERY);
}
