/* Battery test that logs to flash. See docs/PROTOCOL.md. */
#pragma once

/* --- Battery test ---------------------------------------------------------
 * Armed from the console. Starts when the badge is next taken off the charger
 * and runs until the cell is flat. The badge either works as usual, slideshow
 * and all, or repeats an hour each of a still, a clip and sleep.
 * The averaged voltage goes to flash every 5 minutes, so nothing needs to be
 * connected and the log outlives the battery. Plugging in ends the test. */
#define OB_BT_ID   49
#define OB_BT_MAX  240                    /* 20 hours */
#define OB_BT_HOUR 12                     /* records per phase */
enum { BT_OFF, BT_ARMED, BT_CHARGED, BT_RUN, BT_DONE };
enum { BT_STILL, BT_CLIP, BT_SLEEP, BT_GAP, BT_USE };
enum { BT_LOG_HOURLY = 1, BT_LOG_NORMAL };        /* ver: which test the log is from */
static struct { u8 ver, state; u16 n; u16 rec[OB_BT_MAX]; } ob_bt; /* rec = phase << 13 | mV */
static volatile u8 ob_bt_req;             /* console: 1 = arm, 2 = stop, 3 = arm the hourly test */
static volatile u8 ob_bt_view;            /* console: 0 = status line, else 1 + log page */

static void ob_bt_save(void) { syscfg_write(OB_BT_ID, &ob_bt, sizeof(ob_bt)); }
static void ob_bt_add(u32 phase, u32 mv)
{
    if (ob_bt.n < OB_BT_MAX) { ob_bt.rec[ob_bt.n++] = (u16)(phase << 13 | (mv & 0x1FFF)); }
    if (ob_bt.n >= OB_BT_MAX) { ob_bt.state = BT_DONE; }
    ob_bt_save();
}
static int ob_bt_running(void) { return ob_bt.state == BT_RUN; }
/* The hourly test decides what the screen shows; the normal one stays out of the way. */
static int ob_bt_hourly(void) { return ob_bt.state == BT_RUN && ob_bt.ver == BT_LOG_HOURLY; }

/* Battery test, called from the main loop awake or asleep. See OB_BT_ID. */
static void badge_lock_enter(void);
static void badge_lock_wake(void);
static void ob_batt_test_tick(void)
{
    static u8 loaded, phase_set;
    static u32 last_s, rec_s, sum, cnt;
    u32 now = timer_get_ms(), s = now / 1000UL;
    if (s == last_s || s < 10) { return; }
    last_s = s;
    u8 chg = get_charge_online_flag();
    if (!loaded) {
        loaded = 1;
        if (syscfg_read(OB_BT_ID, &ob_bt, sizeof(ob_bt)) != sizeof(ob_bt) || (ob_bt.ver != BT_LOG_HOURLY && ob_bt.ver != BT_LOG_NORMAL) || ob_bt.n > OB_BT_MAX) {
            memset(&ob_bt, 0, sizeof(ob_bt));
        }
        if (ob_bt.state == BT_RUN && !chg) { ob_bt_add(BT_GAP, 0); }  /* restarted: note it, carry on */
        rec_s = s; phase_set = 0xFF;
    }
    u8 req = ob_bt_req;
    ob_bt_req = 0;
    if (req == 1 || req == 3) { ob_bt.ver = req == 1 ? BT_LOG_NORMAL : BT_LOG_HOURLY; ob_bt.n = 0; ob_bt.state = BT_ARMED; ob_bt_save(); }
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
        ob_bt_add(ob_bt_hourly() ? ph : g_badge_locked ? BT_SLEEP : BT_USE, sum / cnt);
        rec_s = s; sum = cnt = 0;
        if (ob_bt.state != BT_RUN) { return; }
        ph = (ob_bt.n / OB_BT_HOUR) % 3;
    }
    if (!ob_bt_hourly()) { return; }
    if (g_on_update_scr || g_badge_update_active || g_ob_rx_active || g_charge_active || g_warn_active) { return; }
    /* Put the badge in this hour's state, and back again 30 s after someone used it. */
    u8 idle = lv_disp_get_inactive_time(NULL) >= 30000UL;
    if (ph == BT_SLEEP) {
        if (!g_badge_locked && (phase_set != ph || idle)) { badge_lock_enter(); }
        phase_set = ph;
        return;
    }
    if (g_badge_locked) { badge_lock_wake(); phase_set = 0xFF; }
    u8 want = ph == BT_STILL ? 2 : 1, cur = g_tgallery_idx;
    if (phase_set == ph && (!idle || (g_tpage == OB_PAGE_GALLERY && cur < g_ob_dir.count &&
                                      g_ob_dir.items[cur].kind == want))) { return; }
    phase_set = ph;
    for (u8 i = 0; i < g_ob_dir.count; i++) {
        if (g_ob_dir.items[i].kind == want) { ob_media_select(i); break; }
    }
    if (g_ob_dir.count) { ob_show_page(OB_PAGE_GALLERY); }
}
