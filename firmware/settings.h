/* Saved settings. */
#pragma once

/* --- Settings ------------------------------------------------------------
 * One byte per setting, shared by the badge UI and Bluetooth. Bluetooth only
 * changes the byte and raises ob_set_apply; the UI task applies and saves it. */
enum { OB_BRIGHT, OB_BLE_IDLE, OB_SLEEP, OB_SLIDE, OB_AUTOLOCK, OB_SHUFFLE, OB_SET_N };
#define OB_CFG_ID   48                    /* free id in the SDK's user range (1..49) */
#define OB_CFG_VER  5
static const u8  ob_set_max[OB_SET_N] = { 5, 2, 3, 6, 1, 1 };
static const u16 ob_slide_s[7] = { 0, 3, 5, 10, 30, 60, 300 }; /* 0 = off */
static volatile u8 ob_set[OB_SET_N] = { 2, 0, 0, 0, 0, 0 };
static volatile u8 ob_set_apply;
static volatile u8  g_ob_bye;             /* host asked the badge to hang up */
static volatile u32 g_ob_link_ms;         /* last traffic from the host */
static u8  ob_ble_off;                    /* the user turned Bluetooth off; saved, but not a remote setting */
static u8  ob_set_dirty;
static u32 ob_set_ms;

static int ob_set_put(u32 key, u32 val)
{
    if (key >= OB_SET_N || val > ob_set_max[key]) { return -1; }
    ob_set[key] = (u8)val;
    return 0;
}

/* Returns 1 when saved values were loaded. The record is a version, one byte per
 * setting, and since version 3 whether Bluetooth is off. */
static int ob_settings_load(void)
{
    static const struct { u8 from, to, count, extra; } fmt[3] = {
        { 5, OB_CFG_VER, OB_SET_N, 1 }, { 3, 4, 5, 1 }, { 1, 2, 5, 0 },
    };
    u8 b[OB_SET_N + 2];
    for (int k = 0; k < 3; k++) {
        int n = fmt[k].count, len = 1 + n + fmt[k].extra;
        if (syscfg_read(OB_CFG_ID, b, len) != len || b[0] < fmt[k].from || b[0] > fmt[k].to) { continue; }
        ob_ble_off = fmt[k].extra && b[1 + n] == 1;
        if (b[0] < 4) { b[1 + OB_BLE_IDLE] = 0; }  /* was the volume */
        if (b[0] == 1) { b[1 + OB_SLIDE] = 0; }   /* L5 had no "off" value */
        for (int i = 0; i < n; i++) { ob_set_put(i, b[i + 1]); }
        return 1;
    }
    return 0;
}

static void ob_settings_save(void)
{
    if (!ob_set_dirty) { return; }
    u8 b[OB_SET_N + 2];
    b[0] = OB_CFG_VER;
    b[OB_SET_N + 1] = ob_ble_off;
    for (int i = 0; i < OB_SET_N; i++) { b[i + 1] = ob_set[i]; }
    ob_set_dirty = 0;
    syscfg_write(OB_CFG_ID, b, sizeof(b));
}
