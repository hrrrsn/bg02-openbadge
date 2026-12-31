/* Uploads and commands over Bluetooth. See docs/PROTOCOL.md. */
#pragma once

/* --- FitPro BLE UART Protocol (7E400002 RX / 7E400003 TX) ---------------- */
/* SuperBand Android/iOS packs up to 4-5 KiB into a single logical 0x1F/1 frame
 * split across multiple BLE writes; 5120 B prevents silently dropping chunks. */
static u8  tf_frame[5120];
static u32 tf_buffered;
static u8  tf_reply[520];
_Static_assert(sizeof(tf_reply) >= 8 + 6 + OB_MAX_ITEMS * 11, "the gallery list must fit");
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
        ble_op_att_send_data(OB_UART_TX_HDL, (u8 *)(data + off), n, ATT_OP_NOTIFY);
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
        g_ob_rx_active = 0;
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
        if (tf_be(p, 4) != g_ob_dir.seq) { out[0] = OB_STALE; goto done; }
        if (edits && (media_editing || g_ob_rx_active || g_ob_media_dirty)) { out[0] = OB_BUSY; goto done; }
        p += 4; n -= 4;
    }
    if (cmd == OB_INFO && !n) {
        *q++ = 4; /* command set version; 2 = slideshow value 0 is off, 3 = disconnect command,
                   * 4 = setting 1 is Bluetooth auto-off, uploads work on the charger */
        *q++ = get_charge_online_flag() ? 1 : 0;
        *q++ = get_vbat_percent();
        *q++ = (media_ready && !media_readonly) ? 1 : 0;
        *q++ = (u8)g_ob_dir.count;
        *q++ = OB_MAX_ITEMS;
        q = ob_put(q, get_vbat_value(), 2);
        q = ob_put(q, timer_get_ms() / 1000UL, 4);
        q = ob_put(q, (OB_DATA_END - OB_DATA_BASE) + (OB_EXT_END - OB_EXT_BASE), 4);
        q = ob_put(q, ob_media_free_bytes(), 4);
        q = ob_put(q, ob_media_max_file(), 4);
        q = ob_put(q, g_ob_dir.seq, 4);
        memcpy(q, g_rcsp_own_ble_addr, 6); q += 6;
        memcpy(q, OB_VERSION, sizeof(OB_VERSION) - 1); q += sizeof(OB_VERSION) - 1;
        out[0] = OB_OK;
    } else if (cmd == OB_LIST && !n) {
        *q++ = (u8)g_ob_dir.count;
        q = ob_put(q, g_ob_dir.seq, 4);
        for (u32 i = 0; i < g_ob_dir.count; i++) {
            const ob_media_item_t *it = &g_ob_dir.items[i];
            u8 tail[64];
            u32 t = it->len < sizeof(tail) ? it->len : sizeof(tail);
            /* The CRC of the last bytes plus the length identifies a file, so
             * the client can keep pictures it has already seen. */
            u32 id = tzflash_read(tail, t, it->off + it->len - t) == (int)t ? ob_crc32(tail, t) : 0;
            q = ob_put(q, it->len, 4);
            q = ob_put(q, it->alloc / OB_SECTOR, 2);
            *q++ = (u8)it->kind;
            q = ob_put(q, id, 4);
        }
        out[0] = OB_OK;
    } else if (cmd == OB_DELETE && n == 1 && p[0] < g_ob_dir.count) {
        out[0] = ob_media_delete(p[0], 0) < 0 ? OB_FAIL : OB_OK;
    } else if (cmd == OB_ORDER && n == g_ob_dir.count && n) {
        out[0] = ob_media_order(p, n) < 0 ? OB_FAIL : OB_OK;
    } else if (cmd == OB_READ && n == 8 && p[0] < g_ob_dir.count) {
        const ob_media_item_t *it = &g_ob_dir.items[p[0]];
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
        if (g_ob_rx_active || media_editing) { out[0] = OB_BUSY; }
        else { g_ob_dbg_cmd = 1; out[0] = OB_OK; }
    }
    else if (cmd == OB_BYE && n == 1 && p[0] == 0x55) {
        g_ob_bye = 1;
        out[0] = OB_OK;
    }
    if (edits && out[0] == OB_OK) {
        g_ob_dir_changed = 1;
        q = ob_put(q, g_ob_dir.seq, 4);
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
        if (mod == 0x12 && cmd == 1 && n == 4) { g_ob_clock_ms = timer_get_ms(); g_ob_clock_word = tf_be(p, 4); }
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
            u32 sz = g_ob_dir.count ? g_ob_dir.items[g_ob_dir.count - 1].len : 24576;
            u8 data[10] = {1, 8, 0, 0, 0x15, 0xA2, 15, (u8)(sz >> 16), (u8)(sz >> 8), (u8)sz};
            return tf_notif(0x20, 3, data, 10);
        }
        if (cmd == 2 || cmd == 4 || cmd == 1) {
            return tf_resp(cmd, cmd == 4 ? ob_media_max_file() : tf_status);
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
        if (exp - 4 > OB_EXT_END - OB_EXT_BASE) { return tf_ack(5); }
        g_ob_rx_active = 1;
        if (media_editing) { return tf_ack(1); }
        u32 need_alloc = (exp - 4 + OB_SECTOR - 1UL) & ~(OB_SECTOR - 1UL);
        u32 base = ob_media_gap(need_alloc);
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
        g_ob_rx_active   = 1;
        g_ob_rx_used     = 0;
        g_ob_rx_expected = exp;
        g_ob_rx_last_ms  = timer_get_ms();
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
                if (ob_flash_erase_range(tf_write_base + tf_erased, OB_SECTOR) < 0) { return tf_ack(1); }
                tf_erased += OB_SECTOR;
            }
            if (ob_flash_write_safe(dp + skip, dlen - skip, tf_write_base + media_off) < 0) {
                return tf_ack(1);
            }
        }
        tf_used += dlen;
        tf_seq++;
        g_ob_rx_used = tf_used;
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
        if (g_ob_dir.count >= OB_MAX_ITEMS) { return tf_ack(5); }
        {
            media_next = g_ob_dir;
            ob_media_item_t *it = &media_next.items[media_next.count++];
            it->off   = tf_write_base;
            it->len   = mlen;
            it->kind  = tf_kind;
            it->alloc = tf_write_alloc;
            if (ob_dir_commit() < 0) { return tf_ack(1); }
        }
        g_ob_media_dirty = 1;
        return tf_ack(2);
    }
    return tf_ack(1);
}

static void ob_fitpro_rx_abort(void)
{
    tf_buffered = tf_pending = tf_retries = 0;
    g_ob_rx_active = 0;
}

void ob_fitpro_ccc_set(u16 ccc)
{
    tf_ccc = ccc;
    if (!ccc) { ob_fitpro_rx_abort(); }
}

void ob_fitpro_rx(const u8 *data, u16 len)
{
    g_ob_link_ms = timer_get_ms();
    if (!data || !len) { return; }
    g_ob_rx_last_ms = timer_get_ms();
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
