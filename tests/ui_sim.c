/* Runs the real openbadge.h against the real LVGL on a PC. See ui_sim.py. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
#define ATT_OP_NOTIFY 0
#define ATT_OP_AUTO_READ_CCC 1
#define APP_AUDIO_STATE_WTONE 1
#define BADGE_BRIGHT_STEPS 6
typedef int VM_ERR;
/* SDK extras LVGL links to; none is used by this UI. */
void lv_draw_init(void) {} void lv_draw_wait_for_finish(lv_draw_ctx_t *c) { if (c->wait_for_finish) c->wait_for_finish(c); }
void gui_scr_stack_init(void) {} void gui_scr_init(void) {} void gui_dyn_init() {}
lv_res_t lv_get_img_dsc_bin(const char *s, lv_img_dsc_t *d) { return LV_RES_INV; } lv_res_t lv_get_img_dsc_bin_info(const char *s, lv_img_dsc_t *d) { return LV_RES_INV; }
lv_img_src_t lv_get_img_src_type(const char *s) { return LV_IMG_SRC_UNKNOWN; }
uint8_t lv_get_compress_type(const void *s) { return 0; } uint8_t lv_get_res_block(const void *s) { return 0; } uint8_t lv_get_ui_pack_mode(void) { return 0; } bool lv_get_jl_src_variable(const void *s) { return false; }
static u32 now = 1000;
unsigned int timer_get_ms(void) { return now; }
int rand32(void) { return rand(); } int time_lapse(void *h, int t) { return 0; }
static u16 panel[240 * 240];
static u8 fl[0x200000], cfg[8], charging, conn, pct = 78;
static int ncfg, backlight, sent_status, reset, power_off, update_open;
static u8 last_sent[1024]; static int nsent;
static void ble_op_att_send_data(u16 h, u8 *d, u16 n, int op) { if (h == 0x42 && nsent + n < 1024) { memcpy(last_sent + nsent, d, n); nsent += n; } }
int tzflash_read(void *b, u32 n, u32 a) { memcpy(b, fl + a, n); return n; }
int tzflash_write(const void *b, u32 n, u32 a) { memcpy(fl + a, b, n); return n; }
int tzflash_ioctl(u32 c, u32 a) { memset(fl + a, 255, 4096); return 0; }
static u8 btl[600]; static int nbt;
int syscfg_read(u16 i, void *b, u16 n) { if (i == 49) { if (n > nbt) return 0; memcpy(b, btl, n); return n; } if (n > ncfg) return 0; memcpy(b, cfg, n); return n; }
int syscfg_write(u16 i, const void *b, u16 n) { if (i == 49) { memcpy(btl, b, n); return nbt = n; } memcpy(cfg, b, n); return ncfg = n; }
void wdt_clear(void) {} u8 get_charge_online_flag(void) { return charging; } u8 get_vbat_percent(void) { return pct; }
u16 get_vbat_value(void) { return 3987; } u8 bt_rcsp_ble_conn_num(void) { return conn; }
static u8 full; u8 get_charge_full_flag(void) { return full; }
static u16 ax, ay, ax2, ay2;
void lcd_set_draw_area(u16 a, u16 b, u16 c, u16 d) { ax = a; ax2 = b; ay = c; ay2 = d; }
#define OB_CPU_MAX 288
static u16 g_ob_cpu_mhz; static u32 strip_kcycles, load_us;   /* pretend decoding cost, so slow clocks take longer */
void lcd_draw_kistart(u8 *b, u16 x, u16 x2, u16 y, u16 y2) { load_us += strip_kcycles * 1000 / (g_ob_cpu_mhz ? g_ob_cpu_mhz : 288); now += load_us / 1000; load_us %= 1000; u16 *p = (u16 *)b; for (int j = y; j <= y2; j++) for (int i = x; i <= x2; i++) panel[j * 240 + i] = *p++; }
void lcd_wait_busy(void) {} void os_time_dly(int t) { now += t * 10; }
volatile u16 g_bg02_ad_raw,g_bg02_ad_scans; u8 bg02_key_line_low(void){return 0;} volatile u32 g_bg02_lcd_id; volatile u8 g_badge_btn_ev;
u8 g_rcsp_own_ble_addr[6] = { 0xF9, 1, 0xB9, 0x96, 0xF6, 0x5A };
int lcd_drv_backlight_ctrl(u8 p) { backlight = p; return 0; }
void cpu_reset(void) { reset++; }
static int get_vm_ram_storage_enable(void) { return 1; } static int get_vm_ram_storage_in_irq_enable(void) { return 0; }
static VM_ERR vm_flush2flash(u8 o) { return 0; }
static void ob_cpu(u16 mhz) { g_ob_cpu_mhz = mhz; }
static const u8 g_bright_pct[6] = { 10, 30, 50, 70, 85, 100 };
static u8 g_bright_idx = 2, photo_dimmed;
static volatile u8 g_on_update_scr, g_charge_active, g_warn_active, g_badge_locked, g_badge_update_active, g_badge_idle_slow;
volatile u8 g_ble_want_on = 1; volatile u16 g_badge_home_hold_ms, g_badge_power_hold_ms;
static void photo_resume(void) { g_badge_idle_slow = 0; ob_cpu(OB_CPU_MAX); if (photo_dimmed) { photo_dimmed = 0; lcd_drv_backlight_ctrl(g_bright_pct[g_bright_idx]); } }
static int warns; static void badge_warn_show(const char *t) { warns++; }
static int badge_ble_battery_gate(void) { return 0; }
static int ble_offs, ble_ons; static void ble_on(void) { ble_ons++; } static void ble_off(void) { ble_offs++; g_ble_want_on = 0; }
static void update_open_cb(lv_event_t *e) { update_open++; }
static void bg02_request_power_off(void) { power_off++; }
static void badge_lock_enter(void) { g_badge_locked = 1; } static void badge_lock_wake(void);
#include "openbadge.h"
static void badge_lock_wake(void) { g_badge_locked = 0; lv_disp_trig_activity(NULL); ob_show_gallery(); }

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static int tx, ty, touching;
static void touch_cb(lv_indev_drv_t *d, lv_indev_data_t *o) { o->point.x = tx; o->point.y = ty; o->state = touching ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL; }
static void flush_cb(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *c) { if (!ob_gallery_owns_panel()) lcd_draw_kistart((u8 *)c, a->x1, a->x2, a->y1, a->y2); lv_disp_flush_ready(d); }
static void run(int ms) { for (int i = 0; i < ms; i += 10) { now += 10; ob_photo_power_tick(); lv_timer_handler(); } }
static void tap(int x, int y) { run(300); tx = x; ty = y; touching = 1; run(80); touching = 0; run(120); }
static void hold(int x, int y, int ms) { run(300); tx = x; ty = y; touching = 1; run(ms); touching = 0; run(120); }
static void drag(int x, int y, int x2, int y2) { run(300); touching = 1; for (int i = 0; i <= 10; i++) { tx = x + (x2 - x) * i / 10; ty = y + (y2 - y) * i / 10; run(20); } touching = 0; run(900); }
static void shot(const char *name)
{
    char p[300]; snprintf(p, sizeof p, "%s/%s.ppm", getenv("OUT"), name); FILE *f = fopen(p, "wb"); CHECK(f);
    fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 57600; i++) { int x = i % 240 - 120, y = i / 240 - 120; u16 v = x * x + y * y < 14400 ? panel[i] : 0x4208;
        fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); }
    fclose(f);
}
static u32 heap(const char *w) { lv_mem_monitor_t m; lv_mem_monitor(&m); printf("heap %-10s used %u, biggest free %u\n", w, (unsigned)(m.total_size - m.free_size), (unsigned)m.free_biggest_size); return m.total_size - m.free_size; }
static void add(const char *path, int kind)
{
    static u32 at = 0x104000; FILE *f = fopen(path, "rb"); CHECK(f); u32 n = fread(fl + at, 1, 300000, f); fclose(f);
    media_next = g_ob_dir; ob_media_item_t *it = &media_next.items[media_next.count++];
    it->off = at; it->len = n; it->kind = kind; it->alloc = (n + 4095) & ~4095u; at += it->alloc; CHECK(!ob_dir_commit());
}
static int cmd(u8 c, const u8 *p, int n) { u8 f[64] = { 0xCD, 0, n + 5, 0x4F, 1, c, 0, n }; if (n) memcpy(f + 8, p, n); nsent = 0; tf_ccc = 1; ob_fitpro_rx(f, n + 8); return last_sent[8]; }
static u8 *seq(u8 *p) { ob_put(p, g_ob_dir.seq, 4); return p; }

int main(int argc, char **argv)
{
    static lv_disp_draw_buf_t db; static lv_color_t b1[240 * 40]; static lv_disp_drv_t dd; static lv_indev_drv_t id;
    u8 p[32];
    memset(fl, 255, sizeof fl);
    lv_init(); lv_disp_draw_buf_init(&db, b1, NULL, 240 * 40); lv_disp_drv_init(&dd); dd.hor_res = dd.ver_res = 240; dd.draw_buf = &db; dd.flush_cb = flush_cb; lv_disp_drv_register(&dd);
    lv_indev_drv_init(&id); id.type = LV_INDEV_TYPE_POINTER; id.read_cb = touch_cb; id.gesture_limit = 22; id.long_press_time = 400; lv_indev_drv_register(&id);
    /* argv: good jpg, good jpg, avi, unsupported jpg */
    media_ready = 1; add(argv[1], 2); add(argv[2], 2); add(argv[3], 1); add(argv[4], 2);
    ob_ui_build(); run(500); CHECK(ob_gallery_owns_panel()); shot("01-home"); u32 h0 = heap("home");

    drag(200, 120, 40, 120); CHECK(g_tgallery_idx == 1);
    drag(200, 120, 40, 120); CHECK(g_tgallery_idx == 2 && ob_gallery_owns_panel()); run(1000); CHECK(ob_gallery_owns_panel()); shot("02-video");
    drag(200, 120, 40, 120); CHECK(g_tgallery_idx == 3 && !ob_gallery_owns_panel()); shot("03-bad-file");
    drag(200, 120, 40, 120); CHECK(g_tgallery_idx == 0 && ob_gallery_owns_panel());

    /* The panel opens by tap or swipe and closes by swipe or a tap beside the buttons. */
    tap(120, 120); CHECK(g_tpage == OB_PAGE_SHADE); shot("04-panel"); tap(120, 45); CHECK(g_tpage == OB_PAGE_GALLERY && ob_gallery_owns_panel());
    drag(120, 40, 120, 200); CHECK(g_tpage == OB_PAGE_SHADE); tap(120, 45); CHECK(g_tpage == OB_PAGE_GALLERY);
    drag(120, 40, 120, 200); drag(120, 220, 120, 60); CHECK(g_tpage == OB_PAGE_GALLERY);
    g_ob_clock_word = 9 << 12 | 41 << 6; g_ob_clock_ms = now; tap(120, 120); shot("05-panel-clock");
    tap(169, 122); CHECK(g_bright_idx == 3 && g_tpage == OB_PAGE_SHADE); tap(169, 122); tap(169, 122); tap(169, 122); CHECK(g_bright_idx == 0 && backlight == 10); tap(169, 122); tap(169, 122); CHECK(g_bright_idx == 2);
    run(2500); CHECK(ncfg == OB_SET_N + 2 && cfg[1] == 2 && cfg[7] == 0);
    tap(88, 207); CHECK(g_tpage == OB_PAGE_SETTINGS); run(300); shot("06-settings"); heap("settings");
    tap(120, 65); CHECK(ob_set[OB_BRIGHT] == 3); for (int i = 0; i < 5; i++) tap(120, 65); CHECK(ob_set[OB_BRIGHT] == 2);
    drag(120, 200, 120, 40); drag(120, 200, 120, 20); drag(120, 200, 120, 20); shot("07-settings-end"); CHECK(g_tpage == OB_PAGE_SETTINGS);
    ob_show_page(OB_PAGE_ABOUT); run(400); CHECK(g_tpage == OB_PAGE_ABOUT); shot("08-about"); heap("about");
    drag(60, 120, 200, 120); CHECK(g_tpage == OB_PAGE_SETTINGS && g_tscr_set); drag(60, 120, 200, 120); CHECK(g_tpage == OB_PAGE_SHADE && !g_tscr_set); run(100); CHECK(heap("panel") <= h0 + 600);
    for (int i = 0; i < 40; i++) { ob_show_page(OB_PAGE_SETTINGS); run(50); ob_show_page(OB_PAGE_ABOUT); run(50); ob_show_gallery(); run(50); } CHECK(heap("40 opens") <= h0 + 600);

    /* The lock notice leaves the picture visible: compare a row above it. */
    static u16 row[240]; ob_media_select(0); ob_show_gallery(); run(300); memcpy(row, panel + 60 * 240, 480);
    tap(120, 120); tap(169, 166); CHECK(g_ob_touch_locked && g_tpage == OB_PAGE_GALLERY); run(100); shot("10-locked"); CHECK(!memcmp(row, panel + 60 * 240, 480));
    run(3000); CHECK(ob_gallery_owns_panel()); tap(120, 120); CHECK(g_tpage == OB_PAGE_GALLERY); hold(120, 120, 1000); CHECK(g_tpage == OB_PAGE_GALLERY);
    run(3000); g_badge_home_hold_ms = 900; run(50); shot("11-unlocking"); CHECK(!memcmp(row, panel + 60 * 240, 480)); g_badge_home_hold_ms = 0; ob_touch_unlock(); run(1500); CHECK(ob_gallery_owns_panel() && !g_ob_touch_locked);
    g_badge_home_hold_ms = 200; run(50); CHECK(ob_gallery_owns_panel()); g_badge_home_hold_ms = 900; run(50); CHECK(!ob_gallery_owns_panel()); shot("12-locking");
    g_badge_home_hold_ms = 0; run(50); CHECK(ob_gallery_owns_panel());

    /* Slideshow follows the setting and passes the unsupported file. */
    p[0] = OB_SLIDE; p[1] = 2; ob_show_gallery(); CHECK(!cmd(OB_SET, p, 2)); int at = g_tgallery_idx; g_tslide_ms = now; run(4500); CHECK(g_tgallery_idx == at); run(700); CHECK(g_tgallery_idx == at + 1);
    /* Pictures 1, 2 and the bad file stay 5 s each; the 1 s clip plays exactly once. */
    CHECK(at == 0); run(4900); CHECK(g_tgallery_idx == 2); run(600); CHECK(g_tgallery_idx == 2 && g_tavi_cursor > 12); run(600); CHECK(g_tgallery_idx == 3);
    run(5000); CHECK(g_tgallery_idx == 0 && ob_gallery_owns_panel());
    /* A clip longer than the slide time is not cut short: slow it down to 5 s, slides at 3 s. */
    p[0] = OB_SLIDE; p[1] = 1; CHECK(!cmd(OB_SET, p, 2)); run(100); ob_media_select(2); u8 *us = fl + g_ob_dir.items[2].off + 32; u8 keep[4]; memcpy(keep, us, 4); u32 slow = 1000000; memcpy(us, &slow, 4);
    g_tslide_ms = now; run(4500); CHECK(g_tgallery_idx == 2); run(900); CHECK(g_tgallery_idx == 3); memcpy(us, keep, 4);
    p[1] = 2; CHECK(!cmd(OB_SET, p, 2)); ob_media_select(0); ob_show_gallery(); at = 0;
    /* It carries on through a lock and after the menu, and waits in the menu. */
    ob_touch_lock(); at = g_tgallery_idx; run(5600); CHECK(g_ob_touch_locked && g_tgallery_idx != at && ob_gallery_owns_panel()); ob_touch_unlock(); run(1000);
    tap(120, 120); CHECK(g_tpage == OB_PAGE_SHADE); at = g_tgallery_idx; run(7000); CHECK(g_tgallery_idx == at); ob_show_gallery(); run(5600); CHECK(g_tgallery_idx != at);
    p[0] = OB_SLIDE; p[1] = 0; CHECK(!cmd(OB_SET, p, 2)); 
    /* Shuffle: each round shows every item once, never the same one twice running, and not always in order. */
    { u8 keep = g_tgallery_idx; int odd = 0; p[0] = OB_SHUFFLE; p[1] = 1; CHECK(!cmd(OB_SET, p, 2) && last_sent[9] == 6);
      CHECK(g_ob_dir.count > 2); for (int r = 0; r < 200; r++) { u32 s = 1u << g_tgallery_idx; for (u32 i = 1; i < g_ob_dir.count; i++) { u8 was = g_tgallery_idx; now += 37 * r + 11; g_tgallery_idx = ob_slide_next(); CHECK(g_tgallery_idx < g_ob_dir.count && g_tgallery_idx != was && !(s >> g_tgallery_idx & 1)); s |= 1u << g_tgallery_idx; odd += g_tgallery_idx != (was + 1) % g_ob_dir.count; } }
      CHECK(odd > 50); g_tgallery_idx = keep; p[1] = 0; CHECK(!cmd(OB_SET, p, 2)); p[0] = OB_SLIDE; CHECK(!cmd(OB_SET, p, 2)); }
    at = g_tgallery_idx; run(9000); CHECK(g_tgallery_idx == at && cfg[1 + OB_SLIDE] == 0); ob_media_select(0); ob_show_gallery();
    tap(120, 120); tap(152, 207); CHECK(g_tpage == OB_PAGE_POWER); shot("16-power"); tap(120, 67); CHECK(g_ob_dbg_cmd == 9); g_ob_dbg_cmd = 0; tap(120, 195); CHECK(g_tpage == OB_PAGE_SHADE); ob_show_gallery(); run(300);
    /* Hold Power: a countdown from any page, cancelled by letting go. */
#define HOLD(ms) for (int h = 0; h <= (ms); h += 20) { g_badge_power_hold_ms = h ? h : 1; run(20); }
    power_off = 0; HOLD(300); CHECK(ob_gallery_owns_panel()); g_badge_power_hold_ms = 0; run(100);
    ob_show_page(OB_PAGE_SETTINGS); run(300); HOLD(1000); CHECK(g_tpage == OB_PAGE_GALLERY && !ob_gallery_owns_panel()); shot("30-hold-power"); HOLD(3300); CHECK(!power_off); shot("31-hold-power-1"); g_badge_power_hold_ms = 0; run(100); CHECK(!power_off && ob_gallery_owns_panel());
    HOLD(5000); CHECK(power_off == 1); shot("32-powering-off"); g_badge_power_hold_ms = 0; run(100); ob_show_gallery();
    charging = 1; run(100); HOLD(5000); CHECK(power_off == 1); g_badge_power_hold_ms = 0; charging = 0; run(3000); CHECK(ob_gallery_owns_panel());
    ob_touch_lock(); run(2000); HOLD(5000); CHECK(power_off == 1 && g_ob_touch_locked); g_badge_power_hold_ms = 0; ob_touch_unlock(); run(1500); CHECK(ob_gallery_owns_panel()); power_off = 0;
    /* Bluetooth: the button changes it, the choice is saved, and it comes back the same. */
    tap(120, 120); tap(71, 122); CHECK(!g_ble_want_on && g_ob_ble_req == 1); run(600); shot("09-bluetooth-off"); run(2500); CHECK(cfg[7] == 1);
    ob_ble_off = 0; g_ble_want_on = 1; ble_ons = ble_offs = 0; CHECK(ob_settings_load() && ob_ble_off); ob_ble_restore(); CHECK(!g_ble_want_on && ble_offs == 1 && !ble_ons);
    tap(71, 122); CHECK(g_ble_want_on && g_ob_ble_req == 2); conn = 1; run(600); shot("09-bluetooth-linked"); conn = 0; run(2500); CHECK(cfg[7] == 0);
    CHECK(ob_settings_load() && !ob_ble_off); ob_ble_restore(); CHECK(g_ble_want_on && ble_ons == 1); ob_show_gallery(); run(300);
    /* The badge hangs up when asked, or after three silent minutes. */
    CHECK(!ob_link_should_drop()); conn = 1; CHECK(!ob_link_should_drop()); now += 170000; CHECK(!ob_link_should_drop()); cmd(OB_INFO, p, 0); CHECK(last_sent[9] == 4);
    now += 170000; CHECK(!ob_link_should_drop()); now += 11000; CHECK(ob_link_should_drop()); conn = 0; CHECK(!ob_link_should_drop());
    conn = 1; CHECK(!ob_link_should_drop()); p[0] = 0; CHECK(cmd(OB_BYE, p, 1) == OB_BAD); p[0] = 0x55; CHECK(!cmd(OB_BYE, p, 1)); CHECK(!ob_link_should_drop()); now += 250; CHECK(ob_link_should_drop()); conn = 0; ob_link_should_drop();
    /* Full-screen messages. */
/* Find badge is acknowledged and does nothing. */
    { u8 f[] = { 0xCD, 0, 6, 0x12, 1, 11, 0, 1, 1 }; nsent = 0; ob_fitpro_rx(f, 9); CHECK(last_sent[0] == 0xDC); run(300); CHECK(g_tpage == OB_PAGE_GALLERY); }
    /* Slideshow button: off, on again at the same speed. Between changes a still rests the clock but stays bright. */
    ob_set[OB_SLIDE] = 4; ob_set[OB_SLEEP] = 2; ob_setting_apply(); ob_media_select(0); ob_show_gallery(); tap(120, 120); shot("17-panel-slides"); tap(71, 166); CHECK(!ob_set[OB_SLIDE]); tap(71, 166); CHECK(ob_set[OB_SLIDE] == 4);
    tap(120, 45); CHECK(g_tpage == OB_PAGE_GALLERY); run(12000); CHECK(g_ob_cpu_mhz == OB_CPU_STILL && g_badge_idle_slow == 1 && !photo_dimmed && g_tgallery_idx == 0);
    ob_set[OB_SLIDE] = 0; run(500); CHECK(photo_dimmed); ob_set[OB_SLEEP] = 0; ob_setting_apply(); photo_resume();
    /* A clip settles on the slowest speed that keeps up; a touch or a connection gives full speed. */
    { int clip = -1; for (int i = 0; i < g_ob_dir.count; i++) if (g_ob_dir.items[i].kind == 1) { clip = i; break; }
      CHECK(clip >= 0); ob_media_select((u8)clip); ob_show_gallery(); u32 per = ob_avi_period_ms(&g_ob_dir.items[clip]);
      run(2000); CHECK(g_ob_cpu_mhz == OB_CPU_MAX);
      strip_kcycles = 10; run(per * 200); CHECK(g_ob_cpu_mhz == 96 && g_badge_idle_slow == 2);
      strip_kcycles = per * 3 / 4 * 180 / 15; run(per * 60); CHECK(g_ob_cpu_mhz == 200); run(per * 200); CHECK(g_ob_cpu_mhz == 200);
      strip_kcycles = per * 400 / 15; run(per * 60); CHECK(g_ob_cpu_mhz == OB_CPU_MAX);
      strip_kcycles = 0; run(per * 400); CHECK(g_ob_cpu_mhz == 96);
      conn = 1; run(100); CHECK(g_ob_cpu_mhz == OB_CPU_MAX); g_ob_cpu_force = 128; run(100); CHECK(g_ob_cpu_mhz == 128); g_ob_cpu_force = 0; conn = 0; ob_link_should_drop(); run(100); CHECK(g_ob_cpu_mhz == 96);
      lv_disp_trig_activity(NULL); run(50); CHECK(g_ob_cpu_mhz == OB_CPU_MAX); ob_media_select(0); ob_show_gallery(); run(100); }
    /* Low battery: told once at 15% and once at 5%, never on the charger. */
    pct = 16; run(500); CHECK(ob_gallery_owns_panel()); pct = 15; run(300); CHECK(!ob_gallery_owns_panel()); shot("24-low-battery"); CHECK(!memcmp(row, panel + 60 * 240, 480));
    run(4500); CHECK(ob_gallery_owns_panel()); pct = 12; run(500); CHECK(ob_gallery_owns_panel()); pct = 5; run(300); CHECK(!ob_gallery_owns_panel()); shot("25-battery-empty"); run(4500);
    charging = 1; run(500); CHECK(ob_gallery_owns_panel()); warns = power_off = 0; ob_pwr_off_cb(NULL); CHECK(warns == 1 && !power_off); charging = 0; pct = 78; ob_touch_lock(); run(100); shot("26-locked-after-battery"); ob_touch_unlock(); run(1500);
    /* The charge pill sits on stills and on clips, follows the level, and goes when unplugged. */
    { static u16 was[57600]; ob_media_select(0); ob_show_gallery(); run(300); memcpy(was, panel, sizeof was);
      charging = 1; pct = 57; run(300); CHECK(ob_gallery_owns_panel() && memcmp(was + 202 * 240, panel + 202 * 240, 22 * 480) && !memcmp(was, panel, 202 * 480) && !memcmp(was + 224 * 240, panel + 224 * 240, 16 * 480)); shot("27-charging");
      pct = 100; full = 1; run(300); shot("28-charged"); ob_media_select(2); ob_show_gallery(); run(700); CHECK(!strcmp(g_ob_pill, LV_SYMBOL_CHARGE " Full")); shot("29-charging-video");
      ob_media_select(0); ob_show_gallery(); charging = full = 0; pct = 78; run(300); CHECK(!memcmp(was, panel, sizeof was)); }
    /* Bluetooth auto-off: not while linked, saved once it happens. */
    g_ble_want_on = 1; ob_ble_off = 0; CHECK(!ob_ble_idle_off()); now += 4000000; CHECK(!ob_ble_idle_off()); ob_set[OB_BLE_IDLE] = 1; CHECK(!ob_ble_idle_off());
    conn = 1; now += 700000; CHECK(!ob_ble_idle_off()); conn = 0; CHECK(!ob_ble_idle_off()); now += 599000; CHECK(!ob_ble_idle_off()); now += 2000; CHECK(ob_ble_idle_off() && ob_ble_off); ob_ble_off = 0; run(2500); 
    /* An L12 record keeps everything except the old volume. */
    { u8 old[7] = { 3, 4, 5, 1, 2, 1, 1 }; memcpy(cfg, old, 7); ncfg = 7; CHECK(ob_settings_load() && ob_set[0] == 4 && !ob_set[1] && ob_set[2] == 1 && ob_set[3] == 2 && ob_set[4] == 1 && ob_ble_off); u8 def[5] = { 2, 0, 0, 0, 0 }; memcpy((void *)ob_set, def, 5); ob_ble_off = 0; g_ble_want_on = 1; ob_setting_apply(); run(1500); }
    lv_obj_t *upd = lv_obj_create(NULL); ob_update_notice(upd, 0); lv_scr_load(upd); g_on_update_scr = 1; run(300); shot("18-update-ready");
    g_badge_btn_ev = 0; tap(120, 200); CHECK(g_badge_btn_ev == 2); g_badge_btn_ev = 0;
    ob_update_notice(upd, 1); run(300); shot("19-updating"); tap(120, 200); CHECK(!g_badge_btn_ev);
    lv_obj_t *warn = lv_obj_create(NULL); ob_notice(warn, 0xFACC15, LV_SYMBOL_WARNING, "Battery too low", "Charge the badge first,\nthen try again.", NULL); lv_scr_load(warn); run(300); shot("20-battery");
    g_on_update_scr = 0; ob_show_gallery(); run(100); CHECK(ob_gallery_owns_panel()); lv_obj_del(upd); lv_obj_del(warn);
    /* Battery test: waits for a charge and an unplug, then turns by the hour. */
#define SECS(k) for (int q = 0; q < (k); q++) { run(1000); ob_batt_test_tick(); }
    { ob_set[OB_SLIDE] = 1; ob_set[OB_SLEEP] = 1; ob_setting_apply(); SECS(2); CHECK(!ob_bt.state); ob_dbg_rx((u8 *)"batt arm hourly", 15); SECS(30); CHECK(ob_bt.state == BT_ARMED);
      charging = 1; SECS(30); charging = 0; SECS(3); CHECK(ob_bt_running() && g_ob_dir.items[g_tgallery_idx].kind == 2 && !ob_slideshow_running() && !ob_sleep_timeout_ms());
      SECS(3500); CHECK(ob_bt.n == 11 && !g_badge_locked && g_ob_dir.items[g_tgallery_idx].kind == 2); SECS(200); CHECK(ob_bt.n == 12 && g_ob_dir.items[g_tgallery_idx].kind == 1);
      ob_show_page(OB_PAGE_SHADE); lv_disp_trig_activity(NULL); SECS(10); CHECK(g_tpage == OB_PAGE_SHADE && !strcmp(lv_label_get_text(g_tlbl_shade_clk), "Battery test")); shot("33-battery-test"); SECS(30); CHECK(g_tpage == OB_PAGE_GALLERY);
      SECS(3600); CHECK(ob_bt.n == 24 && g_badge_locked); badge_lock_wake(); SECS(10); CHECK(!g_badge_locked); SECS(30); CHECK(g_badge_locked); SECS(3600); CHECK(ob_bt.n == 36 && !g_badge_locked && g_ob_dir.items[g_tgallery_idx].kind == 2);
      for (int i = 0; i < 36; i++) CHECK(ob_bt.rec[i] == ((i / 12) << 13 | 3987)); CHECK(!memcmp(btl, &ob_bt, sizeof ob_bt));
      ob_dbg_rx((u8 *)"batt 1", 6); run(300); ob_dbg_snap_tick(); { char t[200] = {0}; ob_dbg_read(0, t, sizeof t); puts(t); CHECK(!strncmp(t, "BATT 3 36 32 4F934F93", 21)); }
      ob_dbg_rx((u8 *)"batt 0", 6); run(300); ob_dbg_snap_tick(); CHECK(ob_dbg_read(0, NULL, 0) < 175); ob_dbg_rx((u8 *)"batt off", 8);
      charging = 1; SECS(3); charging = 0; SECS(3); CHECK(ob_bt.state == BT_DONE && ob_bt.n == 36 && ob_slideshow_running() && ob_sleep_timeout_ms() == 20000);
      /* The normal test leaves the slideshow, screen off and the picture alone, and logs both states. */
      ob_dbg_rx((u8 *)"batt arm", 8); SECS(3); charging = 1; SECS(3); charging = 0; SECS(3); CHECK(ob_bt_running() && !ob_bt.n && ob_slideshow_running() && ob_sleep_timeout_ms() == 20000);
      { int moved = 0; ob_set[OB_SLEEP] = 0; ob_setting_apply(); for (int i = 0; i < 100; i++) { u8 was = g_tgallery_idx; SECS(3); moved += was != g_tgallery_idx; } CHECK(moved > 30 && !strcmp(g_ob_pill, "78%")); shot("34-battery-test-picture"); }
      SECS(300); CHECK(ob_bt.n == 2 && ob_bt.rec[0] == (4 << 13 | 3987) && ob_bt.rec[1] == ob_bt.rec[0] && !g_badge_locked);
      badge_lock_enter(); SECS(330); CHECK(g_badge_locked && ob_bt.n == 3 && ob_bt.rec[2] == (2 << 13 | 3987)); badge_lock_wake(); SECS(2);
      charging = 1; SECS(3); charging = 0; SECS(3); CHECK(ob_bt.state == BT_DONE && ob_bt.n == 3 && !g_ob_pill[0]); ob_set[OB_SLEEP] = 1; ob_setting_apply();
      ob_set[OB_SLIDE] = ob_set[OB_SLEEP] = 0; ob_setting_apply(); ob_media_select(0); ob_show_gallery(); run(300); }
    /* Status text. */
    ob_dbg_snap_tick(); u16 sn = ob_dbg_read(0, NULL, 0); char st[200] = {0}; CHECK(sn > 80 && sn < 175 && ob_dbg_read(0, st, sizeof st) == sn && !ob_dbg_read(sn, st, 9)); puts(st);

    /* Hold to delete, then a Bluetooth edit while the question is open. */
    hold(120, 120, 1000); CHECK(g_tpage == OB_PAGE_DELETE); shot("13-delete"); CHECK(!memcmp(row, panel + 60 * 240, 480));
    tap(161, 186); CHECK(g_ob_dir.count == 4 && g_tpage == OB_PAGE_GALLERY && ob_gallery_owns_panel());
    hold(120, 120, 1000); tap(120, 60); CHECK(g_ob_dir.count == 4 && g_tpage == OB_PAGE_GALLERY);
    /* Same question over a video and over a file that cannot be shown. */
    for (int i = 2; i < 4; i++) { ob_media_select(i); ob_show_gallery(); run(400); hold(120, 60, 1000); CHECK(g_tpage == OB_PAGE_DELETE); shot(i == 2 ? "21-delete-video" : "22-delete-bad"); tap(161, 186); CHECK(g_tpage == OB_PAGE_GALLERY && g_ob_dir.count == 4); }
    ob_show_page(OB_PAGE_SHADE); run(200); ob_show_page(OB_PAGE_DELETE); run(200); CHECK(lv_scr_act() == g_tscr_gal && g_tpage == OB_PAGE_DELETE);
    ob_show_gallery(); ob_media_select(1); ob_draw_current_media(); u32 off = g_ob_dir.items[1].off;
    seq(p); p[4] = 0; CHECK(!cmd(OB_DELETE, p, 5)); run(100); CHECK(g_tgallery_idx == 0 && g_ob_dir.items[0].off == off);
    seq(p); p[4] = 2; p[5] = 1; p[6] = 0; CHECK(!cmd(OB_ORDER, p, 7)); run(100); CHECK(g_tgallery_idx == 2 && g_ob_dir.items[2].off == off);
    hold(120, 120, 1000); CHECK(g_tpage == OB_PAGE_DELETE); seq(p); p[4] = 2; CHECK(!cmd(OB_DELETE, p, 5)); run(100); CHECK(g_tpage == OB_PAGE_GALLERY && g_ob_dir.count == 2);
    hold(120, 120, 1000); CHECK(g_tpage == OB_PAGE_DELETE); tap(79, 186); CHECK(g_ob_dir.count == 1);
    seq(p); p[4] = 0; CHECK(!cmd(OB_DELETE, p, 5)); run(200); CHECK(!g_ob_dir.count); shot("14-empty"); hold(120, 120, 1000); CHECK(g_tpage != OB_PAGE_DELETE); ob_show_gallery();
    media_readonly = 1; ob_show_gallery(); run(200); shot("15-storage"); hold(120, 120, 1000); CHECK(g_tpage == OB_PAGE_DELETE); shot("23-erase"); tap(79, 186); CHECK(!media_readonly && g_tpage == OB_PAGE_GALLERY);
    run(100); p[0] = 0x55; CHECK(!cmd(OB_UPDATE, p, 1)); run(100); CHECK(update_open == 1);
    heap("end"); puts("badge UI: all checks passed");
}
