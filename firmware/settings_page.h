/* Applies settings, and the Settings and About lists. */
#pragma once

/* --- Settings: one place applies every change, from the badge or Bluetooth --- */
static void ob_setting_apply(void)
{
    if (g_bright_idx != ob_set[OB_BRIGHT]) {
        g_bright_idx = ob_set[OB_BRIGHT];
        photo_resume();
        lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]);
    }
    g_ob_sleep_idx = ob_set[OB_SLEEP];
    g_ob_autolock_en = ob_set[OB_AUTOLOCK];
    if (!g_ob_autolock_en && g_ob_touch_locked && !g_ob_lock_manual) {
        ob_touch_unlock();
        ob_lock_card_hide(1);
    }
}

static void ob_setting_cycle(u8 key)
{
    photo_resume();
    ob_set[key] = ob_set[key] >= ob_set_max[key] ? 0 : ob_set[key] + 1;
    ob_setting_apply();
    ob_set_dirty = 1;
    ob_set_ms = timer_get_ms();
}

/* Before a restart, power off or update: write settings and empty the SDK's
 * RAM copy of its settings store. The radio must be off. */
static void ob_settings_flush(void)
{
    ob_settings_save();
    if (get_vm_ram_storage_enable() || get_vm_ram_storage_in_irq_enable()) { vm_flush2flash(0); }
}

enum { ROW_UPDATE = OB_SET_N, ROW_ABOUT, ROW_FW, ROW_BAT,
       ROW_SPACE, ROW_ITEMS, ROW_UP, ROW_ADDR, ROW_BACK, ROW_N };
static lv_obj_t *g_tset_val[ROW_N];

static void ob_set_text(u8 row, const char *fmt, ...)
{
    char b[24];
    va_list ap;
    if (!g_tset_val[row]) { return; }
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    if (strcmp(lv_label_get_text(g_tset_val[row]), b)) { lv_label_set_text(g_tset_val[row], b); }
}

static void ob_set_refresh(void)
{
    static const char *const slp[4] = { "Never", "20 s", "1 min", "5 min" };
    static const char *const ble[3] = { "Never", "10 min", "30 min" };
    if (!g_tscr_set) { return; }
    u32 up = timer_get_ms() / 60000UL;
    u16 mv = get_vbat_value();
    const u8 *a = g_rcsp_own_ble_addr;
    ob_set_text(OB_BRIGHT, "%u%%", (unsigned)g_bright_pct[ob_set[OB_BRIGHT]]);
    ob_set_text(OB_BLE_IDLE, "%s", ble[ob_set[OB_BLE_IDLE]]);
    ob_set_text(OB_SLEEP, "%s", slp[ob_set[OB_SLEEP]]);
    ob_set_text(OB_SLIDE, "%s", ob_slide_txt[ob_set[OB_SLIDE]]);
    ob_set_text(OB_SHUFFLE, "%s", ob_set[OB_SHUFFLE] ? "On" : "Off");
    ob_set_text(OB_AUTOLOCK, "%s", ob_set[OB_AUTOLOCK] ? "10 s" : "Off");
    ob_set_text(ROW_FW, "OpenBadge %s", OB_VERSION);
    ob_set_text(ROW_BAT, "%u%%  %u.%02u V", (unsigned)get_vbat_percent(), mv / 1000, mv % 1000 / 10);
    ob_set_text(ROW_SPACE, "%u KB free", (unsigned)(ob_media_free_bytes() / 1024UL));
    ob_set_text(ROW_ITEMS, "%u of %u", (unsigned)g_ob_dir.count, (unsigned)OB_MAX_ITEMS);
    if (up >= 1440) { ob_set_text(ROW_UP, "%ud %uh", (unsigned)(up / 1440), (unsigned)(up / 60 % 24)); }
    else { ob_set_text(ROW_UP, "%uh %um", (unsigned)(up / 60), (unsigned)(up % 60)); }
    ob_set_text(ROW_ADDR, "%02X%02X%02X%02X%02X%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
}

static void ob_open_update(lv_event_t *e);

static void ob_row_cb(lv_event_t *e)
{
    if (!ob_page_ready()) { return; }
    u8 row = (u8)(size_t)lv_event_get_user_data(e);
    if (row < OB_SET_N) { ob_setting_cycle(row); }
    else if (row == ROW_UPDATE) { ob_open_update(e); return; }
    else if (row == ROW_ABOUT) { ob_show_page(OB_PAGE_ABOUT); return; }
    else if (row == ROW_BACK) { ob_go_back(); return; }
    ob_set_refresh();
}

/* Built when opened and freed when left, so the list costs no LVGL heap while
 * pictures are being decoded from it. */
static void ob_list_open(u8 about)
{
    typedef struct { u8 row; const char *name; } row_t;
    static const row_t set_rows[] = {
        { 0xFF, LV_SYMBOL_SETTINGS "  Settings" },
        { OB_BRIGHT, "Brightness" }, { OB_SLIDE, "Slideshow" }, { OB_SHUFFLE, "Shuffle" }, { OB_SLEEP, "Screen off" },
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
    g_tscr_set = ob_mk_scr(0x070D1F, 0, ob_back_gesture_cb);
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
            lv_obj_add_event_cb(b, ob_row_cb, LV_EVENT_SHORT_CLICKED, (void *)(size_t)row);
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
    ob_set_refresh();
    lv_scr_load(g_tscr_set);
    if (old) { lv_obj_del_async(old); }  /* may be running inside one of its events */
}

static void ob_settings_close(void)
{
    if (!g_tscr_set || lv_scr_act() == g_tscr_set) { return; }
    memset(g_tset_val, 0, sizeof(g_tset_val));
    lv_obj_del_async(g_tscr_set); /* may be running inside one of its events */
    g_tscr_set = NULL;
}
