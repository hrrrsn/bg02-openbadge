/*
 * OpenBadge core: Bluetooth receiver, media store in flash, JPEG/AVI renderer.
 *
 * Flash map on BG02 (LJ733_MB_V1.5, 2 MiB NOR):
 *   0x000000..0x0F9000  PRCT (app code)       — NEVER touched here
 *   0x0F9000..0x104000  VM                    — NEVER touched here
 *   0x104000..0x18D000  Media area 2          (548 KiB, was MODE: factory UI resources)
 *   0x18D000..0x1A4000  Stock RESFS header    — NEVER touched here
 *   0x1A4000..0x1A6000  Media index A/B       (8 KiB, 2 atomic rollback sectors)
 *   0x1A6000..0x1DA000  Media area 1          (208 KiB, 52 sectors)
 *   0x1DB000..0x1FB000  OTA Loader Staging    — STRICTLY PRESERVED (120+ KiB)
 *   0x1FD000..0x200000  EXIF / BTIF / key_mac — NEVER touched here
 */
#ifndef OPENBADGE_CORE_H
#define OPENBADGE_CORE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "src/extra/libs/sjpg/tjpgd.h"

#define OB_VERSION        "v1.0.21"
#define TONY_SECTOR       4096UL
#define TONY_DIR_ADDR_A   0x1A4000UL
#define TONY_DIR_ADDR_B   0x1A5000UL
#define TONY_DATA_BASE    0x1A6000UL
#define TONY_DATA_END     0x1DA000UL
/* Former MODE partition. The factory UI used it; this firmware does not. */
#define TONY_EXT_BASE     0x104000UL
#define TONY_EXT_END      0x18D000UL
#define TONY_MAX_ITEMS    24
#define TONY_DIR_MAGIC    0x4F424431UL  /* "OBD1" — A/B atomic dir with seq + CRC32 */
#define TONY_OLD_MAGIC    0x544F4E5AUL  /* "TONZ" — same layout with 6 item slots */
#define TONY_OLD_ITEMS    6
#define TONY_IOCTL_ERASE  200           /* IOCTL_ERASE_SECTOR */
#define TONY_UART_TX_HDL  0x0042        /* 7E400003 NOTIFY value handle */
#define TONY_DBG_TX_HDL   0x0048        /* 7E400005 BLE Debug Console handle */

extern int tzflash_write(const void *buf, u32 len, u32 offset);
extern int tzflash_read(void *buf, u32 len, u32 offset);
extern int tzflash_ioctl(u32 cmd, u32 arg);
extern void wdt_clear(void);
extern u8 get_charge_online_flag(void);
extern u8 get_vbat_percent(void);
extern u16 get_vbat_value(void);
extern u8 bt_rcsp_ble_conn_num(void);
extern void lcd_set_draw_area(u16 xs, u16 xe, u16 ys, u16 ye);
extern void lcd_draw_kistart(u8 *buf, u16 xs, u16 xe, u16 ys, u16 ye);
extern void lcd_wait_busy(void);
extern u8 g_rcsp_own_ble_addr[6];
extern int syscfg_read(u16 item_id, void *buf, u16 len);
extern int syscfg_write(u16 item_id, const void *buf, u16 len);

/* Shared state exported to BLE advertising & LVGL UI */
volatile u8  g_tony_superband_mode = 1;  /* 1 = SuperBand LJ733_V1_BadgeOK, 0 = RCSP Update */
volatile u8  g_tony_media_dirty    = 0;  /* 1 = new photo/video finished uploading */
volatile u8  g_tony_rx_active      = 0;  /* 1 = FitPro upload currently in progress */
volatile u32 g_tony_rx_used        = 0;
volatile u32 g_tony_rx_expected    = 0;
volatile u32 g_tony_rx_last_ms     = 0;
volatile u32 g_tony_clock_word     = 0;  /* FitPro packed clock word from 0x12/1 */
volatile u32 g_tony_clock_ms       = 0;  /* timer_get_ms() when that word arrived */
volatile u8  g_tony_dbg_cmd        = 0;  /* 1=ota, 2=reboot, 3=clear, 4=stat, 10..21=page */
volatile u8  g_tony_ble_ready      = 0;  /* BLE stack finished init; UI must re-request adv */
volatile u8  g_tony_cur_page       = 0;
volatile u8  g_tony_asleep         = 0;  /* display sleep, for the console */
extern volatile u16 g_bg02_ad_raw, g_bg02_ad_scans; /* button voltage and scan counter */
extern u8 bg02_key_line_low(void);
extern volatile u32 g_bg02_lcd_id;
static u16 g_wake_ms_took, g_wake_gap_ms;     /* press to picture; longest pass of the sleep loop */
static u8  g_wake_presses;                    /* presses made before the picture was back */
volatile u8  g_tony_dir_changed    = 0;  /* 1 = gallery edited over Bluetooth */

/* --- Settings ------------------------------------------------------------
 * One byte per setting, shared by the badge UI and Bluetooth. Bluetooth only
 * changes the byte and raises ob_set_apply; the UI task applies and saves it. */
enum { OB_BRIGHT, OB_BLE_IDLE, OB_SLEEP, OB_SLIDE, OB_AUTOLOCK, OB_SET_N };
#define OB_CFG_ID   48                    /* free id in the SDK's user range (1..49) */
#define OB_CFG_VER  4
static const u8  ob_set_max[OB_SET_N] = { 5, 2, 3, 6, 1 };
static const u16 ob_slide_s[7] = { 0, 3, 5, 10, 30, 60, 300 }; /* 0 = off */
static volatile u8 ob_set[OB_SET_N] = { 2, 0, 0, 0, 0 };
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

/* Returns 1 when saved values were loaded. */
static int ob_settings_load(void)
{
    u8 b[OB_SET_N + 2];
    /* Versions 1 and 2 are one byte shorter. */
    int n = syscfg_read(OB_CFG_ID, b, OB_SET_N + 2);
    if (n != OB_SET_N + 2 || b[0] < 3 || b[0] > OB_CFG_VER) {
        b[OB_SET_N + 1] = 0;
        n = syscfg_read(OB_CFG_ID, b, OB_SET_N + 1);
        if (n != OB_SET_N + 1 || !b[0] || b[0] >= 3) { return 0; }
    }
    ob_ble_off = b[OB_SET_N + 1] == 1;
    if (b[0] < 4) { b[1 + OB_BLE_IDLE] = 0; }  /* was the volume */
    if (b[0] == 1) { b[1 + OB_SLIDE] = 0; }   /* L5 had no "off" value */
    for (int i = 0; i < OB_SET_N; i++) { ob_set_put(i, b[i + 1]); }
    return 1;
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

/* --- Battery test ---------------------------------------------------------
 * Armed from the console. Starts when the badge is next taken off the charger,
 * then repeats an hour each of a still, a clip and sleep until the cell is flat.
 * The averaged voltage goes to flash every 5 minutes, so nothing needs to be
 * connected and the log outlives the battery. Plugging in ends the test. */
#define OB_BT_ID   49
#define OB_BT_MAX  240                    /* 20 hours */
#define OB_BT_HOUR 12                     /* records per phase */
enum { BT_OFF, BT_ARMED, BT_CHARGED, BT_RUN, BT_DONE };
enum { BT_STILL, BT_CLIP, BT_SLEEP, BT_GAP };
static struct { u8 ver, state; u16 n; u16 rec[OB_BT_MAX]; } ob_bt; /* rec = phase << 13 | mV */
static volatile u8 ob_bt_req;             /* console: 1 = arm, 2 = stop */
static volatile u8 ob_bt_view;            /* console: 0 = status line, else 1 + log page */

static void ob_bt_save(void) { ob_bt.ver = 1; syscfg_write(OB_BT_ID, &ob_bt, sizeof(ob_bt)); }
static void ob_bt_add(u32 phase, u32 mv)
{
    if (ob_bt.n < OB_BT_MAX) { ob_bt.rec[ob_bt.n++] = (u16)(phase << 13 | (mv & 0x1FFF)); }
    if (ob_bt.n >= OB_BT_MAX) { ob_bt.state = BT_DONE; }
    ob_bt_save();
}
static int ob_bt_running(void) { return ob_bt.state == BT_RUN; }

typedef struct {
    u32 off;    /* absolute flash address in [TONY_DATA_BASE, TONY_DATA_END) */
    u32 len;    /* raw media bytes (JPEG or AVI, excluding 4-byte FitPro wrapper) */
    u32 kind;   /* 1 = MJPG AVI, 2 = JPEG 4:4:4 */
    u32 alloc;  /* allocated bytes (4 KiB multiple) */
} tony_media_item_t;

typedef struct {
    u32 magic;
    u32 seq;
    u32 count;
    tony_media_item_t items[TONY_MAX_ITEMS];
    u32 crc;
} tony_media_dir_t;

static tony_media_dir_t g_tony_dir;

/* Media lives in two separate areas. One file never spans both. */
static const struct { u32 base, end; } g_tony_area[2] = {
    { TONY_DATA_BASE, TONY_DATA_END }, { TONY_EXT_BASE, TONY_EXT_END }
};

static int tony_in_media(u32 addr, u32 len)
{
    for (int i = 0; i < 2; i++) {
        if (addr >= g_tony_area[i].base && addr < g_tony_area[i].end &&
            len <= g_tony_area[i].end - addr) { return 1; }
    }
    return 0;
}

static int tony_can_write(u32 addr, u32 len)
{
    return tony_in_media(addr, len) ||
           (addr >= TONY_DIR_ADDR_A && addr < TONY_DATA_BASE && len <= TONY_DATA_BASE - addr);
}

/* --- Safe flash helpers -------------------------------------------------- */
static int tony_flash_erase_range(u32 addr, u32 len)
{
    if (!tony_can_write(addr, len)) {
        return -1;
    }
    u32 a = addr & ~(TONY_SECTOR - 1UL);
    u32 end = (addr + len + TONY_SECTOR - 1UL) & ~(TONY_SECTOR - 1UL);
    for (; a < end; a += TONY_SECTOR) {
        wdt_clear();
        if (tzflash_ioctl(TONY_IOCTL_ERASE, a) != 0) {
            return -1;
        }
    }
    return 0;
}

static int tony_flash_write_safe(const void *buf, u32 len, u32 addr)
{
    if (!tony_can_write(addr, len)) {
        return -1;
    }
    wdt_clear();
    return tzflash_write(buf, len, addr);
}

/* The UI and BLE worker share one writer. Never mask interrupts for flash I/O.
 * Two alternating 4 KiB directory slots (A/B) with seq + CRC32 guarantee that a
 * power loss or write error during commit leaves the previous slot intact. */
static volatile u8 media_editing, media_readonly, media_ready;
static u8 media_slot = 1; /* active slot (0=A, 1=B); starts 1 so first commit targets A */
static tony_media_dir_t media_next, media_check;

static u32 tony_crc32(const u8 *p, u32 n)
{
    u32 c = 0xFFFFFFFFUL;
    for (u32 i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) {
            c = (c >> 1) ^ (0xEDB88320UL & -(c & 1UL));
        }
    }
    return ~c;
}

static u32 tony_dir_crc(const tony_media_dir_t *d)
{
    return tony_crc32((const u8 *)d, (u32)offsetof(tony_media_dir_t, crc));
}

/* Accept the old 6-slot index of Tony E-Badge in RAM. The next commit writes the new format to
 * the other slot, so the old index stays intact until then. */
static void tony_dir_upgrade(tony_media_dir_t *d)
{
    u32 n = (u32)offsetof(tony_media_dir_t, items) + TONY_OLD_ITEMS * sizeof(tony_media_item_t);
    u32 crc;
    memcpy(&crc, (const u8 *)d + n, sizeof(crc));
    if (d->magic != TONY_OLD_MAGIC || d->count > TONY_OLD_ITEMS ||
        tony_crc32((const u8 *)d, n) != crc) { return; }
    memset((u8 *)d + n, 0, sizeof(*d) - n);
    d->magic = TONY_DIR_MAGIC;
    d->crc = tony_dir_crc(d);
}

static int tony_dir_valid(const tony_media_dir_t *d)
{
    if (d->magic != TONY_DIR_MAGIC || d->count > TONY_MAX_ITEMS) { return 0; }
    if (tony_dir_crc(d) != d->crc) { return 0; }
    for (u32 i = 0; i < d->count; i++) {
        const tony_media_item_t *it = &d->items[i];
        if (!tony_in_media(it->off, it->alloc) || (it->off | it->alloc) % TONY_SECTOR ||
            it->len < 16 || it->len > it->alloc || (it->kind != 1 && it->kind != 2)) { return 0; }
        for (u32 j = 0; j < i; j++) {
            const tony_media_item_t *other = &d->items[j];
            if (it->off < other->off + other->alloc && other->off < it->off + it->alloc) { return 0; }
        }
    }
    return 1;
}

static int tony_dir_is_erased(const tony_media_dir_t *d)
{
    const u8 *p = (const u8 *)d;
    for (unsigned i = 0; i < sizeof(*d); i++) {
        if (p[i] != 0xFF) { return 0; }
    }
    return 1;
}

static int tony_dir_commit(void)
{
    u8 target_slot = media_slot ^ 1;
    u32 target_addr = target_slot ? TONY_DIR_ADDR_B : TONY_DIR_ADDR_A;
    media_next.magic = TONY_DIR_MAGIC;
    media_next.seq = g_tony_dir.seq + 1UL;
    media_next.crc = tony_dir_crc(&media_next);
    if (tony_flash_erase_range(target_addr, TONY_SECTOR) < 0 ||
        tony_flash_write_safe(&media_next, sizeof(media_next), target_addr) < 0 ||
        tzflash_read(&media_check, sizeof(media_check), target_addr) < 0 ||
        memcmp(&media_check, &media_next, sizeof(media_next))) {
        /* Active slot was never touched; keep previous g_tony_dir intact. */
        return -1;
    }
    g_tony_dir = media_next;
    media_slot = target_slot;
    return 0;
}

static void tony_media_init(void)
{
    /* tzflash_read returns the byte count on success, not zero. */
    int ok_a = 0, ok_b = 0, ff_a = 0, ff_b = 0;
    if (tzflash_read(&media_check, sizeof(media_check), TONY_DIR_ADDR_A) == (int)sizeof(media_check)) {
        tony_dir_upgrade(&media_check);
        ok_a = tony_dir_valid(&media_check);
        if (!ok_a) { ff_a = tony_dir_is_erased(&media_check); }
    }
    if (tzflash_read(&media_next, sizeof(media_next), TONY_DIR_ADDR_B) == (int)sizeof(media_next)) {
        tony_dir_upgrade(&media_next);
        ok_b = tony_dir_valid(&media_next);
        if (!ok_b) { ff_b = tony_dir_is_erased(&media_next); }
    }
    if (ok_a && ok_b) {
        if ((int32_t)(media_check.seq - media_next.seq) >= 0) {
            g_tony_dir = media_check;
            media_slot = 0;
        } else {
            g_tony_dir = media_next;
            media_slot = 1;
        }
        media_ready = 1;
    } else if (ok_a) {
        /* Slot B torn/empty -> automatic rollback to valid Slot A. */
        g_tony_dir = media_check;
        media_slot = 0;
        media_ready = 1;
    } else if (ok_b) {
        /* Slot A torn/empty -> automatic rollback to valid Slot B. */
        g_tony_dir = media_next;
        media_slot = 1;
        media_ready = 1;
    } else if (ff_a && ff_b) {
        memset(&g_tony_dir, 0, sizeof(g_tony_dir));
        g_tony_dir.magic = TONY_DIR_MAGIC;
        media_slot = 1;
        media_ready = 1;
    }
}

/* Preserve gallery order. Pick the smallest fitting hole in either area, or
 * report the largest contiguous upload when need == 0. No live file is moved.
 * total, if given, receives the sum of all free space. */
static u32 tony_media_scan(u32 need, u32 *total)
{
    u32 best = 0, size = 0xFFFFFFFFUL, sum = 0;
    if (total) { *total = 0; }
    if (!media_ready || media_readonly || g_tony_dir.count >= TONY_MAX_ITEMS) { return 0; }
    for (int k = 0; k < 2; k++) {
        u32 start = g_tony_area[k].base, stop = g_tony_area[k].end;
        while (start < stop) {
            u32 end = stop, next = stop;
            for (u32 i = 0; i < g_tony_dir.count; i++) {
                const tony_media_item_t *it = &g_tony_dir.items[i];
                if (it->off >= start && it->off < end) {
                    end = it->off;
                    next = end + it->alloc;
                }
            }
            u32 gap = end - start;
            sum += gap;
            if (!need) { if (gap > best) { best = gap; } }
            else if (gap >= need && gap < size) { best = start; size = gap; }
            start = next;
        }
    }
    if (total) { *total = sum; }
    return best;
}

static u32 tony_media_gap(u32 need) { return tony_media_scan(need, NULL); }
/* Largest single file that fits. The upload protocol reports this one. */
static u32 tony_media_max_file(void) { return tony_media_scan(0, NULL); }
static u32 tony_media_free_bytes(void)
{
    u32 total;
    tony_media_scan(0, &total);
    return total;
}

static int tony_media_delete(u32 idx, int all)
{
    if (!media_ready || media_readonly || media_editing || g_tony_rx_active || g_tony_media_dirty ||
        idx >= g_tony_dir.count) { return -1; }
    media_editing = 1;
    if (g_tony_rx_active || g_tony_media_dirty) { media_editing = 0; return -1; }
    media_next = g_tony_dir;
    for (u32 i = idx; i + 1 < media_next.count; i++) {
        media_next.items[i] = media_next.items[i + 1];
    }
    media_next.count = all ? 0 : media_next.count - 1;
    int result = tony_dir_commit();
    media_editing = 0;
    return result;
}

/* perm[i] is the current index of the item that moves to place i. */
static int tony_media_order(const u8 *perm, u32 n)
{
    u32 seen = 0;
    if (!media_ready || media_readonly || media_editing || g_tony_rx_active || g_tony_media_dirty ||
        n != g_tony_dir.count) { return -1; }
    for (u32 i = 0; i < n; i++) {
        if (perm[i] >= n || (seen & (1UL << perm[i]))) { return -1; }
        seen |= 1UL << perm[i];
    }
    media_editing = 1;
    media_next = g_tony_dir;
    for (u32 i = 0; i < n; i++) { media_next.items[i] = g_tony_dir.items[perm[i]]; }
    int result = tony_dir_commit();
    media_editing = 0;
    return result;
}

/* Explicit format/recovery for A/B directory slots when factory data or flash
 * corruption left both slots invalid. Commits the new empty slot first, then
 * erases the stale slot so power loss at any point leaves a valid index. */
static int tony_media_reset(void)
{
    if (media_editing || g_tony_rx_active || g_tony_media_dirty) { return -1; }
    media_editing = 1;
    if (g_tony_rx_active || g_tony_media_dirty) { media_editing = 0; return -1; }
    memset(&media_next, 0, sizeof(media_next));
    int result = tony_dir_commit();
    if (result == 0) {
        u32 old_addr = (media_slot ^ 1) ? TONY_DIR_ADDR_B : TONY_DIR_ADDR_A;
        tony_flash_erase_range(old_addr, TONY_SECTOR);
        media_readonly = 0;
        media_ready = 1;
    }
    media_editing = 0;
    return result;
}

/* --- FitPro BLE UART Protocol (7E400002 RX / 7E400003 TX) ---------------- */
/* SuperBand Android/iOS packs up to 4-5 KiB into a single logical 0x1F/1 frame
 * split across multiple BLE writes; 5120 B prevents silently dropping chunks. */
static u8  tf_frame[5120];
static u32 tf_buffered;
static u8  tf_reply[520];
static u16 tf_ccc;
static u32 tf_expected, tf_used, tf_seq, tf_status, tf_kind, tf_pending, tf_retries;
static u32 tf_write_base, tf_write_alloc, tf_erased, tf_running_sum;
static u8  tf_hdr4[4];

static u32 tf_be(const u8 *p, int n)
{
    u32 v = 0;
    while (n--) { v = (v << 8) | *p++; }
    return v;
}

static u32 tf_sum(const u8 *p, u32 n)
{
    u32 v = 0;
    while (n--) { v += *p++; }
    return v;
}

static u8 tf_notify_size = 20;

static void tf_send(const u8 *data, u16 len)
{
    /* 20 bytes work at any ATT MTU (23..517). A client that knows its MTU can
     * ask for more, for one reply, when it reads files. */
    u16 step = tf_notify_size;
    tf_notify_size = 20;
    if (!tf_ccc || !len) { return; }
    for (u16 off = 0; off < len; off += step) {
        u16 n = (len - off > step) ? step : (len - off);
        ble_op_att_send_data(TONY_UART_TX_HDL, (u8 *)(data + off), n, ATT_OP_NOTIFY);
    }
}

static int tf_notif(u8 mod, u8 key, const u8 *data, int cnt)
{
    tf_reply[0] = 0xCD; tf_reply[1] = (u8)((5 + cnt) >> 8); tf_reply[2] = (u8)(5 + cnt);
    tf_reply[3] = mod;  tf_reply[4] = 1; tf_reply[5] = key;
    tf_reply[6] = (u8)(cnt >> 8); tf_reply[7] = (u8)cnt;
    if (data != tf_reply + 8) { memcpy(tf_reply + 8, data, (u32)cnt); }
    return 8 + cnt;
}

static int tf_resp(u8 cmd, u32 val)
{
    int n = (cmd == 2) ? 32 : (cmd == 4) ? 8 : 4;
    tf_reply[0] = 0xCD; tf_reply[1] = 0; tf_reply[2] = (u8)(5 + n);
    tf_reply[3] = 0x20; tf_reply[4] = 1; tf_reply[5] = cmd;
    tf_reply[6] = 0;    tf_reply[7] = (u8)n;
    if (cmd == 2) {
        /* BG02 K66 / LJ733 / 240x240 / alg=4 (JPEG 4:4:4) / shortPkgLength=480 (0x01E0) */
        static const u8 info[32] = {
            1, 0, 0, 240, 0, 240, 3, 'K', '6', '6', 5, 'L', 'J', '7', '3', '3',
            7, 4, 255, 254, 1, 5, 'J', 'Q', '0', '0', '1', 0, 0, 9, 1, 224
        };
        memcpy(tf_reply + 8, info, 32);
    } else {
        for (int i = n - 1; i >= 0; i--) {
            tf_reply[8 + i] = (u8)(val & 0xFF);
            val >>= 8;
        }
    }
    return 8 + n;
}

static int tf_ack(u32 v)
{
    tf_status = v;
    if (v < 1000) {
        tf_pending = 0;
        g_tony_rx_active = 0;
    }
    return tf_resp(1, v);
}

/* --- OpenBadge commands (module 0x4F) --------------------------------------
 * Same frame as FitPro. Every reply starts with a status byte. Commands that
 * name a gallery item carry the index sequence number the client last saw, so
 * a stale list can never delete or move the wrong item. See docs/PROTOCOL.md. */
#define OB_MOD       0x4F
#define OB_READ_MAX  480
enum { OB_OK, OB_BAD, OB_BUSY, OB_STALE, OB_FAIL };
enum { OB_INFO = 1, OB_LIST, OB_DELETE, OB_ORDER, OB_READ, OB_GET, OB_SET, OB_UPDATE, OB_BYE };

static u8 *ob_put(u8 *q, u32 v, int n)
{
    while (n--) { *q++ = (u8)(v >> (n * 8)); }
    return q;
}

static int ob_handle(u8 cmd, const u8 *p, u32 n)
{
    u8 *out = tf_reply + 8, *q = out + 1;
    int edits = (cmd == OB_DELETE || cmd == OB_ORDER);
    out[0] = OB_BAD;
    if (edits || cmd == OB_READ) {
        if (n < 4) { goto done; }
        if (tf_be(p, 4) != g_tony_dir.seq) { out[0] = OB_STALE; goto done; }
        if (edits && (media_editing || g_tony_rx_active || g_tony_media_dirty)) { out[0] = OB_BUSY; goto done; }
        p += 4; n -= 4;
    }
    if (cmd == OB_INFO && !n) {
        *q++ = 4; /* command set version; 2 = slideshow value 0 is off, 3 = disconnect command,
                   * 4 = setting 1 is Bluetooth auto-off, uploads work on the charger */
        *q++ = get_charge_online_flag() ? 1 : 0;
        *q++ = get_vbat_percent();
        *q++ = (media_ready && !media_readonly) ? 1 : 0;
        *q++ = (u8)g_tony_dir.count;
        *q++ = TONY_MAX_ITEMS;
        q = ob_put(q, get_vbat_value(), 2);
        q = ob_put(q, timer_get_ms() / 1000UL, 4);
        q = ob_put(q, (TONY_DATA_END - TONY_DATA_BASE) + (TONY_EXT_END - TONY_EXT_BASE), 4);
        q = ob_put(q, tony_media_free_bytes(), 4);
        q = ob_put(q, tony_media_max_file(), 4);
        q = ob_put(q, g_tony_dir.seq, 4);
        memcpy(q, g_rcsp_own_ble_addr, 6); q += 6;
        memcpy(q, OB_VERSION, sizeof(OB_VERSION) - 1); q += sizeof(OB_VERSION) - 1;
        out[0] = OB_OK;
    } else if (cmd == OB_LIST && !n) {
        *q++ = (u8)g_tony_dir.count;
        q = ob_put(q, g_tony_dir.seq, 4);
        for (u32 i = 0; i < g_tony_dir.count; i++) {
            const tony_media_item_t *it = &g_tony_dir.items[i];
            u8 tail[64];
            u32 t = it->len < sizeof(tail) ? it->len : sizeof(tail);
            /* The CRC of the last bytes plus the length identifies a file, so
             * the client can keep pictures it has already seen. */
            u32 id = tzflash_read(tail, t, it->off + it->len - t) == (int)t ? tony_crc32(tail, t) : 0;
            q = ob_put(q, it->len, 4);
            q = ob_put(q, it->alloc / TONY_SECTOR, 2);
            *q++ = (u8)it->kind;
            q = ob_put(q, id, 4);
        }
        out[0] = OB_OK;
    } else if (cmd == OB_DELETE && n == 1 && p[0] < g_tony_dir.count) {
        out[0] = tony_media_delete(p[0], 0) < 0 ? OB_FAIL : OB_OK;
    } else if (cmd == OB_ORDER && n == g_tony_dir.count && n) {
        out[0] = tony_media_order(p, n) < 0 ? OB_FAIL : OB_OK;
    } else if (cmd == OB_READ && n == 8 && p[0] < g_tony_dir.count) {
        const tony_media_item_t *it = &g_tony_dir.items[p[0]];
        u32 off = tf_be(p + 1, 4), len = tf_be(p + 5, 2);
        if (off < it->len && len && len <= OB_READ_MAX) {
            if (len > it->len - off) { len = it->len - off; }
            *q++ = p[0];
            q = ob_put(q, off, 4);
            out[0] = tzflash_read(q, len, it->off + off) == (int)len ? OB_OK : OB_FAIL;
            q += len;
            if (p[7] >= 20 && p[7] <= 240) { tf_notify_size = p[7]; }
        }
    } else if ((cmd == OB_GET && !n) || (cmd == OB_SET && n == 2)) {
        if (cmd == OB_GET || ob_set_put(p[0], p[1]) == 0) {
            if (cmd == OB_SET) { ob_set_apply = 1; }
            *q++ = OB_SET_N;
            for (int i = 0; i < OB_SET_N; i++) { *q++ = ob_set[i]; }
            out[0] = OB_OK;
        }
    } else if (cmd == OB_UPDATE && n == 1 && p[0] == 0x55) {
        if (g_tony_rx_active || media_editing) { out[0] = OB_BUSY; }
        else { g_tony_dbg_cmd = 1; out[0] = OB_OK; }
    }
    else if (cmd == OB_BYE && n == 1 && p[0] == 0x55) {
        g_ob_bye = 1;
        out[0] = OB_OK;
    }
    if (edits && out[0] == OB_OK) {
        g_tony_dir_changed = 1;
        q = ob_put(q, g_tony_dir.seq, 4);
    }
done:
    return tf_notif(OB_MOD, cmd, out, (int)(out[0] == OB_OK ? q - out : 1));
}

static int tf_handle_frame(u32 size)
{
    if (size == 8 && tf_frame[0] == 0xDC) { return 0; }
    if (size == 5 && tf_frame[0] == 0xCD && tf_be(tf_frame + 1, 2) == 2 && tf_frame[4] == 1) { return 0; }
    if (size < 8 || size > sizeof(tf_frame) || tf_frame[0] != 0xCD ||
        tf_be(tf_frame + 1, 2) != size - 3 || tf_frame[4] != 1 || tf_be(tf_frame + 6, 2) != size - 8) {
        return tf_ack(1);
    }
    u8 *p = tf_frame + 8;
    u8 mod = tf_frame[3], cmd = tf_frame[5];
    u32 n = size - 8;

    if (mod == OB_MOD) { return ob_handle(cmd, p, n); }
    if (mod == 0x1A && !n) {
        static const u8 feat[6] = {1, 32, 0, 0, 0, 1};
        static const u8 nm[5]   = {4, 'B', 'G', '0', '2'};
        if (cmd == 28) { return tf_notif(0x1A, cmd, feat, 6); }
        if (cmd == 10) { return tf_notif(0x1A, cmd, g_rcsp_own_ble_addr, 6); }
        if (cmd == 12) { return tf_notif(0x1A, cmd, nm, 5); }
        return 0;
    }
    if (mod == 0x12 || mod == 0x15) {
        if (mod == 0x12 && cmd == 1 && n == 4) { g_tony_clock_ms = timer_get_ms(); g_tony_clock_word = tf_be(p, 4); }
        else if (mod == 0x12 && cmd == 11 && n == 1) { /* find badge: no sound to make */ }
        else if (mod == 0x12 && n == 1 && (cmd == 10 || cmd == 0xFF || cmd == 21)) { /* ok */ }
        else if (mod == 0x15 && cmd == 6 && n == 1) { /* ok */ }
        else { return 0; }
        tf_reply[0] = 0xDC; tf_reply[1] = 0; tf_reply[2] = 5;
        tf_reply[3] = mod;  tf_reply[4] = cmd; tf_reply[5] = 0;
        tf_reply[6] = (u8)(8 + n); tf_reply[7] = 1;
        return 8;
    }
    if (mod == 0x20 && !n) {
        if (cmd == 3) {
            u32 sz = g_tony_dir.count ? g_tony_dir.items[g_tony_dir.count - 1].len : 24576;
            u8 data[10] = {1, 8, 0, 0, 0x15, 0xA2, 15, (u8)(sz >> 16), (u8)(sz >> 8), (u8)sz};
            return tf_notif(0x20, 3, data, 10);
        }
        if (cmd == 2 || cmd == 4 || cmd == 1) {
            return tf_resp(cmd, cmd == 4 ? tony_media_max_file() : tf_status);
        }
        return 0;
    }
    if (mod != 0x1F) { return 0; }

    if (cmd == 2) { /* Dial Start */
        if (n != 17 || tf_be(p, 4) != 5538 || (p[4] != 1 && p[4] != 2) || p[5] != 8) {
            return tf_ack(1);
        }
        u32 exp = tf_be(p + 9, 4);
        if (exp < 20) { return tf_ack(1); }
        if (exp - 4 > TONY_EXT_END - TONY_EXT_BASE) { return tf_ack(5); }
        g_tony_rx_active = 1;
        if (media_editing) { return tf_ack(1); }
        u32 need_alloc = (exp - 4 + TONY_SECTOR - 1UL) & ~(TONY_SECTOR - 1UL);
        u32 base = tony_media_gap(need_alloc);
        if (!base) { return tf_ack(5); }
        /* Sectors are erased as data reaches them. Erasing 548 KiB here would
         * outlast both the upload stall timer and the sender's reply timeout. */
        tf_erased      = 0;
        tf_write_base  = base;
        tf_write_alloc = need_alloc;
        tf_expected    = exp;
        tf_kind        = p[4];
        tf_used        = 0;
        tf_seq         = 0;
        tf_retries     = 0;
        tf_running_sum = 0;
        tf_pending     = 1;
        g_tony_rx_active   = 1;
        g_tony_rx_used     = 0;
        g_tony_rx_expected = exp;
        g_tony_rx_last_ms  = timer_get_ms();
        return tf_ack(1000);
    }
    if (!tf_pending) { return tf_ack(1); }

    if (cmd == 1) { /* Dial Data chunk */
        if (n <= 6) { return tf_ack(1); }
        u32 s = tf_be(p, 2);
        u32 cs = tf_sum(p, n - 4);
        u32 want = tf_be(p + n - 4, 4);
        if (cs != want) {
            if (++tf_retries > 8) { return tf_ack(1); }
            return tf_ack(1000 + tf_seq);
        }
        if (s == tf_seq && tf_seq > 0) { return tf_ack(1000 + tf_seq); }
        if (s != tf_seq + 1) {
            if (++tf_retries > 8) { return tf_ack(1); }
            return tf_ack(1000 + tf_seq);
        }
        u32 dlen = n - 6;
        if (dlen > tf_expected - tf_used) { return tf_ack(1); }
        tf_retries = 0;
        const u8 *dp = p + 2;
        tf_running_sum += tf_sum(dp, dlen);
        /* Capture 4-byte length prefix, write raw media bytes starting at tf_write_base */
        for (u32 i = 0; i < dlen && tf_used + i < 4; i++) {
            tf_hdr4[tf_used + i] = dp[i];
        }
        u32 skip = (tf_used < 4) ? (4 - tf_used) : 0;
        if (dlen > skip) {
            u32 media_off = (tf_used + skip) - 4;
            if (media_off > tf_write_alloc || dlen - skip > tf_write_alloc - media_off) {
                return tf_ack(1);
            }
            while (tf_erased < media_off + dlen - skip) {
                if (tony_flash_erase_range(tf_write_base + tf_erased, TONY_SECTOR) < 0) { return tf_ack(1); }
                tf_erased += TONY_SECTOR;
            }
            if (tony_flash_write_safe(dp + skip, dlen - skip, tf_write_base + media_off) < 0) {
                return tf_ack(1);
            }
        }
        tf_used += dlen;
        tf_seq++;
        g_tony_rx_used = tf_used;
        return tf_ack(1000 + tf_seq);
    }

    if (cmd == 3) { /* Dial Finish */
        if (n != 4 || tf_used != tf_expected) { return tf_ack(1); }
        u32 mlen = tf_be(tf_hdr4, 4);
        if (mlen != tf_used - 4 || tf_running_sum != tf_be(p, 4)) { return tf_ack(1); }
        u8 head[16], tail[2];
        if (tzflash_read(head, 16, tf_write_base) < 0 ||
            tzflash_read(tail, 2, tf_write_base + mlen - 2) < 0) { return tf_ack(1); }
        if (tf_kind == 2) {
            if (head[0] != 0xFF || head[1] != 0xD8 || tail[0] != 0xFF || tail[1] != 0xD9) {
                return tf_ack(1);
            }
        } else {
            if (tf_be(head, 4) != 0x52494646UL || tf_be(head + 8, 4) != 0x41564920UL) {
                return tf_ack(1);
            }
        }
        if (g_tony_dir.count >= TONY_MAX_ITEMS) { return tf_ack(5); }
        {
            media_next = g_tony_dir;
            tony_media_item_t *it = &media_next.items[media_next.count++];
            it->off   = tf_write_base;
            it->len   = mlen;
            it->kind  = tf_kind;
            it->alloc = tf_write_alloc;
            if (tony_dir_commit() < 0) { return tf_ack(1); }
        }
        g_tony_media_dirty = 1;
        return tf_ack(2);
    }
    return tf_ack(1);
}

static void tony_fitpro_rx_abort(void)
{
    tf_buffered = tf_pending = tf_retries = 0;
    g_tony_rx_active = 0;
}

void tony_fitpro_ccc_set(u16 ccc)
{
    tf_ccc = ccc;
    if (!ccc) { tony_fitpro_rx_abort(); }
}

void tony_fitpro_rx(const u8 *data, u16 len)
{
    g_ob_link_ms = timer_get_ms();
    if (!data || !len) { return; }
    g_tony_rx_last_ms = timer_get_ms();
    if (tf_buffered + len > sizeof(tf_frame)) {
        tf_buffered = 0;
        return;
    }
    memcpy(tf_frame + tf_buffered, data, len);
    tf_buffered += len;
    while (tf_buffered >= 3) {
        if (tf_frame[0] != 0xCD && tf_frame[0] != 0xDC) {
            tf_buffered = 0;
            return;
        }
        u32 want = tf_be(tf_frame + 1, 2) + 3;
        if (want < 5 || want > sizeof(tf_frame)) {
            tf_buffered = 0;
            return;
        }
        if (tf_buffered < want) { return; }
        int out = tf_handle_frame(want);
        u32 left = tf_buffered - want;
        if (left) { memmove(tf_frame, tf_frame + want, left); }
        tf_buffered = left;
        if (out > 0) { tf_send(tf_reply, (u16)out); }
    }
}

/* --- Direct-to-LCD JPEG / MJPG AVI Renderer + 48x48 Frosted Blur Backdrop --- */
#define TONY_BLUR_SZ 40
static u16 g_tony_blur_buf[TONY_BLUR_SZ * TONY_BLUR_SZ] __attribute__((aligned(4)));
static u8  g_tony_blur_valid = 0;

static const lv_img_dsc_t g_tony_blur_dsc = {
    .header.always_zero = 0,
    .header.w = TONY_BLUR_SZ,
    .header.h = TONY_BLUR_SZ,
    .header.cf = LV_IMG_CF_TRUE_COLOR,
    .data_size = sizeof(g_tony_blur_buf),
    .data = (const uint8_t *)g_tony_blur_buf,
};

typedef struct {
    const u8 *mem_ptr;
    u32 flash_addr;
    u32 len;
    u32 pos;
    u16 *strip;      /* Active 240x16 strip buffer (7680 B) for fast DMA bursts */
    u16 *strip_alt;  /* Ping-pong alternate 240x16 strip for CPU/SPI DMA overlap */
    int  strip_y;    /* top y of current buffered strip (-1 = empty) */
    int  strip_h;    /* height of current buffered strip (8 or 16) */
    u8   capture_blur;
} tony_jpg_src_t;

static size_t tony_jpg_in(JDEC *jd, uint8_t *buf, size_t nbyte)
{
    tony_jpg_src_t *s = (tony_jpg_src_t *)jd->device;
    if (s->pos >= s->len) { return 0; }
    u32 rem = s->len - s->pos;
    if (nbyte > rem) { nbyte = rem; }
    if (buf) {
        if (s->mem_ptr) { memcpy(buf, s->mem_ptr + s->pos, nbyte); }
        else if (tzflash_read(buf, (u32)nbyte, s->flash_addr + s->pos) < 0) { return 0; }
    }
    s->pos += (u32)nbyte;
    return nbyte;
}

/* A small pill near the bottom of the picture, for the charge level. It is drawn into
 * each strip before that goes to the panel, so it never flickers over an animation. */
#define TONY_PILL_Y 202
#define TONY_PILL_H 22
static char g_tony_pill[12];            /* empty = none */
static u32  g_tony_pill_col;

static void tony_pill_stamp(u16 *px, int top, int h)
{
    if (!g_tony_pill[0] || top + h <= TONY_PILL_Y || top >= TONY_PILL_Y + TONY_PILL_H) { return; }
    const lv_font_t *f = LV_FONT_DEFAULT;
    lv_color_t bg = lv_color_black(), fg = lv_color_hex(g_tony_pill_col);
    int w = lv_txt_get_width(g_tony_pill, strlen(g_tony_pill), f, 0, LV_TEXT_FLAG_NONE) + 22;
    int x0 = 120 - w / 2, r = TONY_PILL_H / 2;
    for (int y = 0; y < TONY_PILL_H; y++) {
        int row = TONY_PILL_Y + y - top, in = 0, dy = 2 * y - (TONY_PILL_H - 1);
        if (row < 0 || row >= h) { continue; }
        while (in < r && (2 * (r - in) - 1) * (2 * (r - in) - 1) + dy * dy > 4 * r * r) { in++; }
        for (int x = x0 + in; x < x0 + w - in; x++) { px[row * 240 + x] = bg.full; }
    }
    int x = x0 + 11, line = TONY_PILL_Y + (TONY_PILL_H - f->line_height) / 2;
    for (u32 i = 0, c; (c = _lv_txt_encoded_next(g_tony_pill, &i)) != 0;) {
        lv_font_glyph_dsc_t g;
        if (!lv_font_get_glyph_dsc(f, &g, c, 0)) { continue; }
        const u8 *bm = lv_font_get_glyph_bitmap(g.resolved_font ? g.resolved_font : f, c);
        int gy = line + f->line_height - f->base_line - g.box_h - g.ofs_y;
        u32 max = (1U << g.bpp) - 1;
        for (int y = 0; bm && y < g.box_h; y++) {
            int row = gy + y - top;
            if (row < 0 || row >= h) { continue; }
            for (int k = 0; k < g.box_w; k++) {
                u32 bit = (u32)(y * g.box_w + k) * g.bpp;
                u32 a = (bm[bit >> 3] >> (8 - g.bpp - (bit & 7))) & max;
                int xx = x + g.ofs_x + k;
                if (a && xx >= 0 && xx < 240) { px[row * 240 + xx] = lv_color_mix(fg, bg, (u8)(a * 255 / max)).full; }
            }
        }
        x += g.adv_w;
    }
}

static void tony_flush_strip(tony_jpg_src_t *s)
{
    if (!s->strip || s->strip_y < 0 || s->strip_h <= 0) { return; }
    tony_pill_stamp(s->strip, s->strip_y, s->strip_h);
    int y2 = s->strip_y + s->strip_h - 1;
    if (y2 >= 240) { y2 = 239; }
    lcd_wait_busy();
    lcd_set_draw_area(0, 239, (u16)s->strip_y, (u16)y2);
    lcd_draw_kistart((u8 *)s->strip, 0, 239, (u16)s->strip_y, (u16)y2);
    if (s->strip_alt) {
        /* Ping-pong swap: CPU decodes the next 16 rows while SPI DMA sends this strip */
        u16 *tmp = s->strip;
        s->strip = s->strip_alt;
        s->strip_alt = tmp;
    } else {
        lcd_wait_busy();
    }
    s->strip_y = -1;
}

static void tony_blur_finish(u16 *tmp)
{
    /* 2-pass 3x3 box blur + 50% dark frosted tint on 40x40 RGB565 (runs in <1ms, zero extra .bss) */
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < TONY_BLUR_SZ; y++) {
            int y0 = y > 0 ? y - 1 : 0;
            int y2 = y + 1 < TONY_BLUR_SZ ? y + 1 : TONY_BLUR_SZ - 1;
            for (int x = 0; x < TONY_BLUR_SZ; x++) {
                int x0 = x > 0 ? x - 1 : 0;
                int x2 = x + 1 < TONY_BLUR_SZ ? x + 1 : TONY_BLUR_SZ - 1;
                u32 sr = 0, sg = 0, sb = 0;
                int ys[3] = {y0, y, y2}, xs[3] = {x0, x, x2};
                for (int j = 0; j < 3; j++) {
                    for (int i = 0; i < 3; i++) {
                        u16 p = g_tony_blur_buf[ys[j] * TONY_BLUR_SZ + xs[i]];
                        sr += (p >> 11) & 31;
                        sg += (p >> 5) & 63;
                        sb += p & 31;
                    }
                }
                u32 r = sr / 9, g = sg / 9, b = sb / 9;
                if (pass == 1) { r = (r * 5) >> 3; g = (g * 5) >> 3; b = (b * 5) >> 3; }
                tmp[y * TONY_BLUR_SZ + x] = (u16)((r << 11) | (g << 5) | b);
            }
        }
        memcpy(g_tony_blur_buf, tmp, sizeof(g_tony_blur_buf));
    }
    g_tony_blur_valid = 1;
}

static int tony_jpg_out(JDEC *jd, void *bitmap, JRECT *rect)
{
    tony_jpg_src_t *s = (tony_jpg_src_t *)jd->device;
    if (rect->left >= 240 || rect->top >= 240) { return 1; }
    int w = rect->right - rect->left + 1;
    int h = rect->bottom - rect->top + 1;
    const u16 *src = (const u16 *)bitmap;

    /* Sample 40x40 thumbnail (every 6th pixel) for frosted-glass menu backdrop */
    if (s->capture_blur) {
        for (int r = 0; r < h; r++) {
            int yy = rect->top + r;
            if ((yy % 6) != 3) { continue; }
            int by = yy / 6;
            if (by >= TONY_BLUR_SZ) { continue; }
            for (int c = 0; c < w; c++) {
                int xx = rect->left + c;
                if ((xx % 6) != 3) { continue; }
                int bx = xx / 6;
                if (bx < TONY_BLUR_SZ) {
                    g_tony_blur_buf[by * TONY_BLUR_SZ + bx] = src[r * w + c];
                }
            }
        }
    }

    /* Fast full-width 240x16 strip accumulation (handles both 8x8 4:4:4 and 16x16 4:2:0 JPEGs) */
    if (s->strip && h <= 16) {
        if (s->strip_y != rect->top) {
            if (s->strip_y >= 0) { tony_flush_strip(s); }
            s->strip_y = rect->top;
            s->strip_h = h;
        }
        int cw = (rect->left + w > 240) ? (240 - rect->left) : w;
        for (int r = 0; r < h; r++) {
            memcpy(&s->strip[r * 240 + rect->left], &src[r * w], (size_t)cw * 2);
        }
        if (rect->right >= 239) {
            tony_flush_strip(s);
        }
        return 1;
    }

    if (rect->right < 240 && rect->bottom < 240) {
        lcd_wait_busy();
        lcd_set_draw_area(rect->left, rect->right, rect->top, rect->bottom);
        lcd_draw_kistart((u8 *)bitmap, rect->left, rect->right, rect->top, rect->bottom);
        lcd_wait_busy();
    }
    return 1;
}

static int tony_draw_jpeg_common(const u8 *mem_ptr, u32 flash_addr, u32 len, u8 capture_blur)
{
    /* Decoding and blurring never overlap. Give each call its own aligned
     * workspace without putting the JPEG tables on the UI task stack. */
    typedef struct {
        JDEC jd;
        union {
            u32 pool[800];
            u16 blur[TONY_BLUR_SZ * TONY_BLUR_SZ];
        } scratch;
    } jpeg_workspace_t;
    jpeg_workspace_t *work = lv_mem_alloc(sizeof(*work));
    if (!work) { return -2; } /* out of memory, not a bad file */
    u16 *strip0 = (u16 *)lv_mem_alloc(240 * 16 * 2);
    u16 *strip1 = strip0 ? (u16 *)lv_mem_alloc(240 * 16 * 2) : NULL;
    tony_jpg_src_t src = {
        .mem_ptr = mem_ptr, .flash_addr = flash_addr, .len = len, .pos = 0,
        .strip = strip0, .strip_alt = strip1, .strip_y = -1, .strip_h = 0,
        .capture_blur = capture_blur
    };
    JRESULT r = jd_prepare(&work->jd, tony_jpg_in, work->scratch.pool, sizeof(work->scratch.pool), &src);
    if (r == JDR_OK && (work->jd.width != 240 || work->jd.height != 240)) { r = JDR_FMT1; }
    if (r == JDR_OK) {
        wdt_clear();
        r = jd_decomp(&work->jd, tony_jpg_out, 0);
        if (r == JDR_OK) { tony_flush_strip(&src); }
    }
    /* Wait for final ping-pong SPI DMA transfer before freeing strip buffers */
    lcd_wait_busy();
    if (strip1) { lv_mem_free(strip1); }
    if (strip0) { lv_mem_free(strip0); }
    if (r == JDR_OK && capture_blur) { tony_blur_finish(work->scratch.blur); }
    lv_mem_free(work);
    return (r == JDR_OK) ? 0 : -1;
}

static int tony_draw_flash_jpeg(u32 flash_addr, u32 len)
{
    return tony_draw_jpeg_common(NULL, flash_addr, len, 1);
}

static int tony_draw_flash_avi_frame(u32 flash_addr, u32 len)
{
    return tony_draw_jpeg_common(NULL, flash_addr, len, 0);
}

static int tony_draw_mem_jpeg(const u8 *data, u32 len)
{
    return tony_draw_jpeg_common(data, 0, len, 1);
}

/* Find next '00dc'/'00db' JPEG frame inside an AVI stored in flash */
static int tony_avi_next_frame(const tony_media_item_t *it, u32 *cursor, u32 *out_addr, u32 *out_len)
{
    u32 pos = *cursor;
    if (pos < 12 || pos + 8 >= it->len) { pos = 12; }
    for (int tries = 0; tries < 2; tries++) {
        u8 buf[64];
        while (pos + 10 < it->len) {
            wdt_clear();
            u32 chunk = (it->len - pos > 64) ? 64 : (it->len - pos);
            if (tzflash_read(buf, chunk, it->off + pos) < 0) { return -1; }
            for (u32 i = 0; i + 10 <= chunk; i++) {
                if (buf[i] == '0' && buf[i + 1] == '0' && buf[i + 2] == 'd' &&
                    (buf[i + 3] == 'c' || buf[i + 3] == 'b')) {
                    u32 flen = (u32)buf[i + 4] | ((u32)buf[i + 5] << 8) |
                               ((u32)buf[i + 6] << 16) | ((u32)buf[i + 7] << 24);
                    if (flen >= 16 && flen <= it->len - pos - i - 8 &&
                        buf[i + 8] == 0xFF && buf[i + 9] == 0xD8) {
                        *out_addr = it->off + pos + i + 8;
                        *out_len  = flen;
                        *cursor   = pos + i + 8 + flen + (flen & 1);
                        return 0;
                    }
                }
            }
            pos += (chunk > 10) ? (chunk - 10) : chunk;
        }
        pos = 12; /* wrap around to loop AVI */
    }
    return -1;
}

/* --- Wireless BLE Debug Console (7E400005, < 600 bytes RAM) -------------- */
#define TONY_DBG_RING_SZ 512
static char g_tony_dbg_ring[TONY_DBG_RING_SZ];
static u16  g_tony_dbg_pos;
static u16  g_tony_dbg_ccc;

void tony_dbg_ccc_set(u16 ccc) { g_tony_dbg_ccc = ccc; }

static void tony_dbg_send_raw(const char *s, u16 len)
{
    if (!g_tony_dbg_ccc || !len) { return; }
    if (len > 120) { len = 120; }
    ble_op_att_send_data(TONY_DBG_TX_HDL, (u8 *)s, len, ATT_OP_AUTO_READ_CCC);
}

static void tony_dbg_log(const char *fmt, ...)
{
    char line[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line) - 2, fmt, ap);
    va_end(ap);
    if (n <= 0) { return; }
    if (n > (int)sizeof(line) - 2) { n = (int)sizeof(line) - 2; }
    line[n++] = '\n';
    line[n] = '\0';
    for (int i = 0; i < n; i++) {
        g_tony_dbg_ring[g_tony_dbg_pos] = line[i];
        g_tony_dbg_pos = (u16)((g_tony_dbg_pos + 1) % TONY_DBG_RING_SZ);
    }
    tony_dbg_send_raw(line, (u16)n);
}

/* The status text is made by the UI task. The Bluetooth task has a small stack
 * and only copies it. Two buffers, so a read never sees a half-written one. */
static char ob_snap[2][176];
static volatile u8 ob_snap_cur;

static void tony_dbg_snap_tick(void)
{
    static u32 last;
    u32 now = timer_get_ms();
    if (ob_snap[ob_snap_cur][0] && now - last < 250UL) { return; }
    last = now;
    u8 next = !ob_snap_cur;
    if (ob_bt_view) {
        u32 at = (ob_bt_view - 1) * 32U;
        int w = snprintf(ob_snap[next], sizeof(ob_snap[next]), "BATT %u %u %u ", (unsigned)ob_bt.state,
                         (unsigned)ob_bt.n, (unsigned)at);
        for (u32 i = at; i < ob_bt.n && i < at + 32; i++) {
            w += snprintf(ob_snap[next] + w, sizeof(ob_snap[next]) - w, "%04X", (unsigned)ob_bt.rec[i]);
        }
        ob_snap_cur = next;
        return;
    }
    snprintf(ob_snap[next], sizeof(ob_snap[next]),
        "OPENBADGE " OB_VERSION " BAT=%u%%(%umV) CHG=%u MEDIA=%u/%u FREE=%uK PAGE=%u BLE=%u RX=%u ZZ=%u AD=%u/%u LOW=%u LCD=%06X WAKE=%u/%u/%u UP=%u",
        (unsigned)get_vbat_percent(), (unsigned)get_vbat_value(),
        (unsigned)get_charge_online_flag(),
        (unsigned)g_tony_dir.count, (unsigned)TONY_MAX_ITEMS,
        (unsigned)(tony_media_free_bytes() / 1024UL),
        (unsigned)g_tony_cur_page, (unsigned)bt_rcsp_ble_conn_num(),
        (unsigned)g_tony_rx_active, (unsigned)g_tony_asleep, (unsigned)g_bg02_ad_raw,
        (unsigned)g_bg02_ad_scans, (unsigned)bg02_key_line_low(), (unsigned)g_bg02_lcd_id,
        (unsigned)g_wake_ms_took, (unsigned)g_wake_gap_ms, (unsigned)g_wake_presses,
        (unsigned)(now / 1000UL));
    ob_snap_cur = next;
}

u16 tony_dbg_read(u16 offset, u8 *buf, u16 max_len)
{
    g_ob_link_ms = timer_get_ms();
    const char *snap = ob_snap[ob_snap_cur];
    u32 n = strlen(snap);
    if (offset >= n) { return 0; }
    u16 rem = (u16)(n - offset);
    if (!buf) { return rem; }
    if (rem > max_len) { rem = max_len; }
    memcpy(buf, snap + offset, rem);
    return rem;
}

void tony_dbg_rx(const u8 *data, u16 len)
{
    g_ob_link_ms = timer_get_ms();
    if (!data || !len) { return; }
    char cmd[32];
    u16 n = len < sizeof(cmd) - 1 ? len : sizeof(cmd) - 1;
    memcpy(cmd, data, n);
    while (n > 0 && (cmd[n - 1] == '\r' || cmd[n - 1] == '\n' || cmd[n - 1] == ' ')) { n--; }
    cmd[n] = '\0';
    if (!strcmp(cmd, "stat")) {
        g_tony_dbg_cmd = 4;
    } else if (!strcmp(cmd, "log")) {
        /* Dump circular buffer in chunks */
        char chunk[96];
        u16 idx = g_tony_dbg_pos;
        u16 out = 0;
        for (u16 i = 0; i < TONY_DBG_RING_SZ; i++) {
            char c = g_tony_dbg_ring[(idx + i) % TONY_DBG_RING_SZ];
            if (!c) { continue; }
            chunk[out++] = c;
            if (out >= sizeof(chunk) || c == '\n') {
                tony_dbg_send_raw(chunk, out);
                out = 0;
            }
        }
        if (out) { tony_dbg_send_raw(chunk, out); }
    } else if (!strcmp(cmd, "ota")) {
        tony_dbg_log("CMD: entering BG02 UPDATE (AE00)");
        g_tony_dbg_cmd = 1;
    } else if (!strcmp(cmd, "reboot")) {
        tony_dbg_log("CMD: rebooting");
        g_tony_dbg_cmd = 2;
    } else if (!strcmp(cmd, "batt arm")) {
        ob_bt_req = 1;
    } else if (!strcmp(cmd, "batt stop")) {
        ob_bt_req = 2;
    } else if (!strcmp(cmd, "batt off")) {
        ob_bt_view = 0;
    } else if (!strncmp(cmd, "batt ", 5) && cmd[5] >= '0' && cmd[5] <= '7') {
        ob_bt_view = (u8)(cmd[5] - '0' + 1);
    } else if (!strcmp(cmd, "sleep")) {
        g_tony_dbg_cmd = 9;
    } else if (!strcmp(cmd, "clear")) {
        tony_dbg_log("CMD: clearing media");
        g_tony_dbg_cmd = 3;
    } else if (!strncmp(cmd, "page ", 5)) {
        int p = cmd[5] - '0';
        if (cmd[6] >= '0' && cmd[6] <= '9') { p = p * 10 + (cmd[6] - '0'); }
        if (p >= 0 && p <= 11) { g_tony_dbg_cmd = (u8)(10 + p); }
    } else {
        tony_dbg_log("ERR unknown cmd: %s (try: stat|log|ota|clear|page N|reboot)", cmd);
    }
}

#endif /* OPENBADGE_CORE_H */
