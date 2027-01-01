/* Status line and text commands on characteristic 7E400005. */
#pragma once

/* --- Wireless BLE Debug Console (7E400005, < 600 bytes RAM) -------------- */
#define OB_DBG_RING_SZ 512
static char g_ob_dbg_ring[OB_DBG_RING_SZ];
static u16  g_ob_dbg_pos;
static u16  g_ob_dbg_ccc;

void ob_dbg_ccc_set(u16 ccc) { g_ob_dbg_ccc = ccc; }

static void ob_dbg_send_raw(const char *s, u16 len)
{
    if (!g_ob_dbg_ccc || !len) { return; }
    if (len > 120) { len = 120; }
    ble_op_att_send_data(OB_DBG_TX_HDL, (u8 *)s, len, ATT_OP_AUTO_READ_CCC);
}

static void ob_dbg_log(const char *fmt, ...)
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
        g_ob_dbg_ring[g_ob_dbg_pos] = line[i];
        g_ob_dbg_pos = (u16)((g_ob_dbg_pos + 1) % OB_DBG_RING_SZ);
    }
    ob_dbg_send_raw(line, (u16)n);
}

/* The status text is made by the UI task. The Bluetooth task has a small stack
 * and only copies it. Two buffers, so a read never sees a half-written one. */
static char ob_snap[2][200];
static volatile u8 ob_snap_cur;

static void ob_dbg_snap_tick(void)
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
        "OPENBADGE " OB_VERSION " BAT=%u%%(%umV) CHG=%u MEDIA=%u/%u FREE=%uK PAGE=%u PIC=%u BLE=%u RX=%u ZZ=%u AD=%u/%u LOW=%u LCD=%06X WAKE=%u/%u/%u UP=%u CPU=%u/%u",
        (unsigned)get_vbat_percent(), (unsigned)get_vbat_value(),
        (unsigned)get_charge_online_flag(),
        (unsigned)g_ob_dir.count, (unsigned)OB_MAX_ITEMS,
        (unsigned)(ob_media_free_bytes() / 1024UL),
        (unsigned)g_ob_cur_page, (unsigned)g_tgallery_idx, (unsigned)bt_rcsp_ble_conn_num(),
        (unsigned)g_ob_rx_active, (unsigned)g_ob_asleep, (unsigned)g_bg02_ad_raw,
        (unsigned)g_bg02_ad_scans, (unsigned)bg02_key_line_low(), (unsigned)g_bg02_lcd_id,
        (unsigned)g_wake_ms_took, (unsigned)g_wake_gap_ms, (unsigned)g_wake_presses,
        (unsigned)(now / 1000UL), (unsigned)g_ob_cpu_mhz, (unsigned)g_ob_frame_ms);
    ob_snap_cur = next;
}

u16 ob_dbg_read(u16 offset, u8 *buf, u16 max_len)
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

void ob_dbg_rx(const u8 *data, u16 len)
{
    g_ob_link_ms = timer_get_ms();
    if (!data || !len) { return; }
    char cmd[32];
    u16 n = len < sizeof(cmd) - 1 ? len : sizeof(cmd) - 1;
    memcpy(cmd, data, n);
    while (n > 0 && (cmd[n - 1] == '\r' || cmd[n - 1] == '\n' || cmd[n - 1] == ' ')) { n--; }
    cmd[n] = '\0';
    if (!strcmp(cmd, "stat")) {
        g_ob_dbg_cmd = 4;
    } else if (!strcmp(cmd, "log")) {
        /* Dump circular buffer in chunks */
        char chunk[96];
        u16 idx = g_ob_dbg_pos;
        u16 out = 0;
        for (u16 i = 0; i < OB_DBG_RING_SZ; i++) {
            char c = g_ob_dbg_ring[(idx + i) % OB_DBG_RING_SZ];
            if (!c) { continue; }
            chunk[out++] = c;
            if (out >= sizeof(chunk) || c == '\n') {
                ob_dbg_send_raw(chunk, out);
                out = 0;
            }
        }
        if (out) { ob_dbg_send_raw(chunk, out); }
    } else if (!strcmp(cmd, "ota")) {
        ob_dbg_log("CMD: entering BG02 UPDATE (AE00)");
        g_ob_dbg_cmd = 1;
    } else if (!strcmp(cmd, "reboot")) {
        ob_dbg_log("CMD: rebooting");
        g_ob_dbg_cmd = 2;
    } else if (!strcmp(cmd, "batt arm")) {
        ob_bt_req = 1;
    } else if (!strcmp(cmd, "batt arm hourly")) {
        ob_bt_req = 3;
    } else if (!strcmp(cmd, "batt stop")) {
        ob_bt_req = 2;
    } else if (!strcmp(cmd, "batt off")) {
        ob_bt_view = 0;
    } else if (!strncmp(cmd, "batt ", 5) && cmd[5] >= '0' && cmd[5] <= '7') {
        ob_bt_view = (u8)(cmd[5] - '0' + 1);
    } else if (!strncmp(cmd, "cpu ", 4)) {
        u32 mhz = 0;                            /* pictures only; 0 = automatic, forgotten at restart */
        for (const char *p = cmd + 4; *p >= '0' && *p <= '9' && mhz < 1000; p++) { mhz = mhz * 10 + (u32)(*p - '0'); }
        g_ob_cpu_force = !mhz ? 0 : mhz < OB_CPU_STILL ? OB_CPU_STILL : mhz > OB_CPU_MAX ? OB_CPU_MAX : (u16)mhz;
    } else if (!strcmp(cmd, "sleep")) {
        g_ob_dbg_cmd = 9;
    } else if (!strcmp(cmd, "clear")) {
        ob_dbg_log("CMD: clearing media");
        g_ob_dbg_cmd = 3;
    } else if (!strncmp(cmd, "page ", 5)) {
        int p = cmd[5] - '0';
        if (cmd[6] >= '0' && cmd[6] <= '9') { p = p * 10 + (cmd[6] - '0'); }
        if (p >= 0 && p <= 11) { g_ob_dbg_cmd = (u8)(10 + p); }
    } else {
        ob_dbg_log("ERR unknown cmd: %s (try: stat|log|ota|clear|page N|cpu N|reboot)", cmd);
    }
}
