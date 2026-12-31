/* Picture and clip store in flash: two copies of an index, and files in two areas. */
#pragma once

typedef struct {
    u32 off;    /* absolute flash address in [OB_DATA_BASE, OB_DATA_END) */
    u32 len;    /* raw media bytes (JPEG or AVI, excluding 4-byte FitPro wrapper) */
    u32 kind;   /* 1 = MJPG AVI, 2 = JPEG 4:4:4 */
    u32 alloc;  /* allocated bytes (4 KiB multiple) */
} ob_media_item_t;

typedef struct {
    u32 magic;
    u32 seq;
    u32 count;
    ob_media_item_t items[OB_MAX_ITEMS];
    u32 crc;
} ob_media_dir_t;

static ob_media_dir_t g_ob_dir;

/* Media lives in two separate areas. One file never spans both. */
static const struct { u32 base, end; } g_ob_area[2] = {
    { OB_DATA_BASE, OB_DATA_END }, { OB_EXT_BASE, OB_EXT_END }
};

static int ob_in_media(u32 addr, u32 len)
{
    for (int i = 0; i < 2; i++) {
        if (addr >= g_ob_area[i].base && addr < g_ob_area[i].end &&
            len <= g_ob_area[i].end - addr) { return 1; }
    }
    return 0;
}

static int ob_can_write(u32 addr, u32 len)
{
    return ob_in_media(addr, len) ||
           (addr >= OB_DIR_ADDR_A && addr < OB_DATA_BASE && len <= OB_DATA_BASE - addr);
}

/* --- Safe flash helpers -------------------------------------------------- */
static int ob_flash_erase_range(u32 addr, u32 len)
{
    if (!ob_can_write(addr, len)) {
        return -1;
    }
    u32 a = addr & ~(OB_SECTOR - 1UL);
    u32 end = (addr + len + OB_SECTOR - 1UL) & ~(OB_SECTOR - 1UL);
    for (; a < end; a += OB_SECTOR) {
        wdt_clear();
        if (tzflash_ioctl(OB_IOCTL_ERASE, a) != 0) {
            return -1;
        }
    }
    return 0;
}

static int ob_flash_write_safe(const void *buf, u32 len, u32 addr)
{
    if (!ob_can_write(addr, len)) {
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
static ob_media_dir_t media_next, media_check;

static u32 ob_crc32(const u8 *p, u32 n)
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

static u32 ob_dir_crc(const ob_media_dir_t *d)
{
    return ob_crc32((const u8 *)d, (u32)offsetof(ob_media_dir_t, crc));
}

/* Accept an older, shorter index in RAM. The next commit writes the new format
 * to the other slot, so the old index stays intact until then. */
static void ob_dir_upgrade(ob_media_dir_t *d)
{
    static const struct { u32 magic, slots; } old[2] = {
        { 0x544F4E5AUL, 6 },    /* "TONZ", Tony E-Badge */
        { 0x4F424431UL, 24 },   /* "OBD1", up to v1.0.21 */
    };
    for (int i = 0; i < 2; i++) {
        u32 n = (u32)offsetof(ob_media_dir_t, items) + old[i].slots * sizeof(ob_media_item_t);
        u32 crc;
        if (d->magic != old[i].magic || d->count > old[i].slots) { continue; }
        memcpy(&crc, (const u8 *)d + n, sizeof(crc));
        if (ob_crc32((const u8 *)d, n) != crc) { return; }
        memset((u8 *)d + n, 0, sizeof(*d) - n);
        d->magic = OB_DIR_MAGIC;
        d->crc = ob_dir_crc(d);
        return;
    }
}

static int ob_dir_valid(const ob_media_dir_t *d)
{
    if (d->magic != OB_DIR_MAGIC || d->count > OB_MAX_ITEMS) { return 0; }
    if (ob_dir_crc(d) != d->crc) { return 0; }
    for (u32 i = 0; i < d->count; i++) {
        const ob_media_item_t *it = &d->items[i];
        if (!ob_in_media(it->off, it->alloc) || (it->off | it->alloc) % OB_SECTOR ||
            it->len < 16 || it->len > it->alloc || (it->kind != 1 && it->kind != 2)) { return 0; }
        for (u32 j = 0; j < i; j++) {
            const ob_media_item_t *other = &d->items[j];
            if (it->off < other->off + other->alloc && other->off < it->off + it->alloc) { return 0; }
        }
    }
    return 1;
}

static int ob_dir_is_erased(const ob_media_dir_t *d)
{
    const u8 *p = (const u8 *)d;
    for (unsigned i = 0; i < sizeof(*d); i++) {
        if (p[i] != 0xFF) { return 0; }
    }
    return 1;
}

static int ob_dir_commit(void)
{
    u8 target_slot = media_slot ^ 1;
    u32 target_addr = target_slot ? OB_DIR_ADDR_B : OB_DIR_ADDR_A;
    media_next.magic = OB_DIR_MAGIC;
    media_next.seq = g_ob_dir.seq + 1UL;
    media_next.crc = ob_dir_crc(&media_next);
    if (ob_flash_erase_range(target_addr, OB_SECTOR) < 0 ||
        ob_flash_write_safe(&media_next, sizeof(media_next), target_addr) < 0 ||
        tzflash_read(&media_check, sizeof(media_check), target_addr) < 0 ||
        memcmp(&media_check, &media_next, sizeof(media_next))) {
        /* Active slot was never touched; keep previous g_ob_dir intact. */
        return -1;
    }
    g_ob_dir = media_next;
    media_slot = target_slot;
    return 0;
}

static void ob_media_init(void)
{
    /* tzflash_read returns the byte count on success, not zero. */
    int ok_a = 0, ok_b = 0, ff_a = 0, ff_b = 0;
    if (tzflash_read(&media_check, sizeof(media_check), OB_DIR_ADDR_A) == (int)sizeof(media_check)) {
        ob_dir_upgrade(&media_check);
        ok_a = ob_dir_valid(&media_check);
        if (!ok_a) { ff_a = ob_dir_is_erased(&media_check); }
    }
    if (tzflash_read(&media_next, sizeof(media_next), OB_DIR_ADDR_B) == (int)sizeof(media_next)) {
        ob_dir_upgrade(&media_next);
        ok_b = ob_dir_valid(&media_next);
        if (!ok_b) { ff_b = ob_dir_is_erased(&media_next); }
    }
    if (ok_a && ok_b) {
        if ((int32_t)(media_check.seq - media_next.seq) >= 0) {
            g_ob_dir = media_check;
            media_slot = 0;
        } else {
            g_ob_dir = media_next;
            media_slot = 1;
        }
        media_ready = 1;
    } else if (ok_a) {
        /* Slot B torn/empty -> automatic rollback to valid Slot A. */
        g_ob_dir = media_check;
        media_slot = 0;
        media_ready = 1;
    } else if (ok_b) {
        /* Slot A torn/empty -> automatic rollback to valid Slot B. */
        g_ob_dir = media_next;
        media_slot = 1;
        media_ready = 1;
    } else if (ff_a && ff_b) {
        memset(&g_ob_dir, 0, sizeof(g_ob_dir));
        g_ob_dir.magic = OB_DIR_MAGIC;
        media_slot = 1;
        media_ready = 1;
    }
}

/* Preserve gallery order. Pick the smallest fitting hole in either area, or
 * report the largest contiguous upload when need == 0. No live file is moved.
 * total, if given, receives the sum of all free space. */
static u32 ob_media_scan(u32 need, u32 *total)
{
    u32 best = 0, size = 0xFFFFFFFFUL, sum = 0;
    if (total) { *total = 0; }
    if (!media_ready || media_readonly || g_ob_dir.count >= OB_MAX_ITEMS) { return 0; }
    for (int k = 0; k < 2; k++) {
        u32 start = g_ob_area[k].base, stop = g_ob_area[k].end;
        while (start < stop) {
            u32 end = stop, next = stop;
            for (u32 i = 0; i < g_ob_dir.count; i++) {
                const ob_media_item_t *it = &g_ob_dir.items[i];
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

static u32 ob_media_gap(u32 need) { return ob_media_scan(need, NULL); }
/* Largest single file that fits. The upload protocol reports this one. */
static u32 ob_media_max_file(void) { return ob_media_scan(0, NULL); }
static u32 ob_media_free_bytes(void)
{
    u32 total;
    ob_media_scan(0, &total);
    return total;
}

static int ob_media_delete(u32 idx, int all)
{
    if (!media_ready || media_readonly || media_editing || g_ob_rx_active || g_ob_media_dirty ||
        idx >= g_ob_dir.count) { return -1; }
    media_editing = 1;
    if (g_ob_rx_active || g_ob_media_dirty) { media_editing = 0; return -1; }
    media_next = g_ob_dir;
    for (u32 i = idx; i + 1 < media_next.count; i++) {
        media_next.items[i] = media_next.items[i + 1];
    }
    media_next.count = all ? 0 : media_next.count - 1;
    int result = ob_dir_commit();
    media_editing = 0;
    return result;
}

/* perm[i] is the current index of the item that moves to place i. */
static int ob_media_order(const u8 *perm, u32 n)
{
    u8 seen[OB_MAX_ITEMS] = { 0 };
    if (!media_ready || media_readonly || media_editing || g_ob_rx_active || g_ob_media_dirty ||
        n != g_ob_dir.count) { return -1; }
    for (u32 i = 0; i < n; i++) {
        if (perm[i] >= n || seen[perm[i]]) { return -1; }
        seen[perm[i]] = 1;
    }
    media_editing = 1;
    media_next = g_ob_dir;
    for (u32 i = 0; i < n; i++) { media_next.items[i] = g_ob_dir.items[perm[i]]; }
    int result = ob_dir_commit();
    media_editing = 0;
    return result;
}

/* Explicit format/recovery for A/B directory slots when factory data or flash
 * corruption left both slots invalid. Commits the new empty slot first, then
 * erases the stale slot so power loss at any point leaves a valid index. */
static int ob_media_reset(void)
{
    if (media_editing || g_ob_rx_active || g_ob_media_dirty) { return -1; }
    media_editing = 1;
    if (g_ob_rx_active || g_ob_media_dirty) { media_editing = 0; return -1; }
    memset(&media_next, 0, sizeof(media_next));
    int result = ob_dir_commit();
    if (result == 0) {
        u32 old_addr = (media_slot ^ 1) ? OB_DIR_ADDR_B : OB_DIR_ADDR_A;
        ob_flash_erase_range(old_addr, OB_SECTOR);
        media_readonly = 0;
        media_ready = 1;
    }
    media_editing = 0;
    return result;
}
