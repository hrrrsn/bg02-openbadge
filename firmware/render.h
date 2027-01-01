/* Draws JPEG pictures and MJPEG clips straight to the panel. */
#pragma once

#include "src/extra/libs/sjpg/tjpgd.h"

/* --- Direct-to-LCD JPEG / MJPG AVI Renderer + 48x48 Frosted Blur Backdrop --- */
#define OB_BLUR_SZ 40
static u16 g_ob_blur_buf[OB_BLUR_SZ * OB_BLUR_SZ] __attribute__((aligned(4)));
static u8  g_ob_blur_valid = 0;

static const lv_img_dsc_t g_ob_blur_dsc = {
    .header.always_zero = 0,
    .header.w = OB_BLUR_SZ,
    .header.h = OB_BLUR_SZ,
    .header.cf = LV_IMG_CF_TRUE_COLOR,
    .data_size = sizeof(g_ob_blur_buf),
    .data = (const uint8_t *)g_ob_blur_buf,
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
} ob_jpg_src_t;

static size_t ob_jpg_in(JDEC *jd, uint8_t *buf, size_t nbyte)
{
    ob_jpg_src_t *s = (ob_jpg_src_t *)jd->device;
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
#define OB_PILL_Y 202
#define OB_PILL_H 22
static char g_ob_pill[12];            /* empty = none */
static u32  g_ob_pill_col;

static void ob_pill_stamp(u16 *px, int top, int h)
{
    if (!g_ob_pill[0] || top + h <= OB_PILL_Y || top >= OB_PILL_Y + OB_PILL_H) { return; }
    const lv_font_t *f = LV_FONT_DEFAULT;
    lv_color_t bg = lv_color_black(), fg = lv_color_hex(g_ob_pill_col);
    int w = lv_txt_get_width(g_ob_pill, strlen(g_ob_pill), f, 0, LV_TEXT_FLAG_NONE) + 22;
    int x0 = 120 - w / 2, r = OB_PILL_H / 2;
    for (int y = 0; y < OB_PILL_H; y++) {
        int row = OB_PILL_Y + y - top, in = 0, dy = 2 * y - (OB_PILL_H - 1);
        if (row < 0 || row >= h) { continue; }
        while (in < r && (2 * (r - in) - 1) * (2 * (r - in) - 1) + dy * dy > 4 * r * r) { in++; }
        for (int x = x0 + in; x < x0 + w - in; x++) { px[row * 240 + x] = bg.full; }
    }
    int x = x0 + 11, line = OB_PILL_Y + (OB_PILL_H - f->line_height) / 2;
    for (u32 i = 0, c; (c = _lv_txt_encoded_next(g_ob_pill, &i)) != 0;) {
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

static void ob_flush_strip(ob_jpg_src_t *s)
{
    if (!s->strip || s->strip_y < 0 || s->strip_h <= 0) { return; }
    ob_pill_stamp(s->strip, s->strip_y, s->strip_h);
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

static void ob_blur_finish(u16 *tmp)
{
    /* 2-pass 3x3 box blur + 50% dark frosted tint on 40x40 RGB565 (runs in <1ms, zero extra .bss) */
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < OB_BLUR_SZ; y++) {
            int y0 = y > 0 ? y - 1 : 0;
            int y2 = y + 1 < OB_BLUR_SZ ? y + 1 : OB_BLUR_SZ - 1;
            for (int x = 0; x < OB_BLUR_SZ; x++) {
                int x0 = x > 0 ? x - 1 : 0;
                int x2 = x + 1 < OB_BLUR_SZ ? x + 1 : OB_BLUR_SZ - 1;
                u32 sr = 0, sg = 0, sb = 0;
                int ys[3] = {y0, y, y2}, xs[3] = {x0, x, x2};
                for (int j = 0; j < 3; j++) {
                    for (int i = 0; i < 3; i++) {
                        u16 p = g_ob_blur_buf[ys[j] * OB_BLUR_SZ + xs[i]];
                        sr += (p >> 11) & 31;
                        sg += (p >> 5) & 63;
                        sb += p & 31;
                    }
                }
                u32 r = sr / 9, g = sg / 9, b = sb / 9;
                if (pass == 1) { r = (r * 5) >> 3; g = (g * 5) >> 3; b = (b * 5) >> 3; }
                tmp[y * OB_BLUR_SZ + x] = (u16)((r << 11) | (g << 5) | b);
            }
        }
        memcpy(g_ob_blur_buf, tmp, sizeof(g_ob_blur_buf));
    }
    g_ob_blur_valid = 1;
}

static int ob_jpg_out(JDEC *jd, void *bitmap, JRECT *rect)
{
    ob_jpg_src_t *s = (ob_jpg_src_t *)jd->device;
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
            if (by >= OB_BLUR_SZ) { continue; }
            for (int c = 0; c < w; c++) {
                int xx = rect->left + c;
                if ((xx % 6) != 3) { continue; }
                int bx = xx / 6;
                if (bx < OB_BLUR_SZ) {
                    g_ob_blur_buf[by * OB_BLUR_SZ + bx] = src[r * w + c];
                }
            }
        }
    }

    /* Fast full-width 240x16 strip accumulation (handles both 8x8 4:4:4 and 16x16 4:2:0 JPEGs) */
    if (s->strip && h <= 16) {
        if (s->strip_y != rect->top) {
            if (s->strip_y >= 0) { ob_flush_strip(s); }
            s->strip_y = rect->top;
            s->strip_h = h;
        }
        int cw = (rect->left + w > 240) ? (240 - rect->left) : w;
        for (int r = 0; r < h; r++) {
            memcpy(&s->strip[r * 240 + rect->left], &src[r * w], (size_t)cw * 2);
        }
        if (rect->right >= 239) {
            ob_flush_strip(s);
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

static int ob_draw_jpeg_common(const u8 *mem_ptr, u32 flash_addr, u32 len, u8 capture_blur)
{
    /* Decoding and blurring never overlap. Give each call its own aligned
     * workspace without putting the JPEG tables on the UI task stack. */
    typedef struct {
        JDEC jd;
        union {
            u32 pool[1320];    /* 5012 bytes with full Huffman tables, 256 more per extra quantizer */
            u16 blur[OB_BLUR_SZ * OB_BLUR_SZ];
        } scratch;
    } jpeg_workspace_t;
    jpeg_workspace_t *work = lv_mem_alloc(sizeof(*work));
    if (!work) { return -2; } /* out of memory, not a bad file */
    u16 *strip0 = (u16 *)lv_mem_alloc(240 * 16 * 2);
    u16 *strip1 = strip0 ? (u16 *)lv_mem_alloc(240 * 16 * 2) : NULL;
    ob_jpg_src_t src = {
        .mem_ptr = mem_ptr, .flash_addr = flash_addr, .len = len, .pos = 0,
        .strip = strip0, .strip_alt = strip1, .strip_y = -1, .strip_h = 0,
        .capture_blur = capture_blur
    };
    JRESULT r = jd_prepare(&work->jd, ob_jpg_in, work->scratch.pool, sizeof(work->scratch.pool), &src);
    if (r == JDR_OK && (work->jd.width != 240 || work->jd.height != 240)) { r = JDR_FMT1; }
    if (r == JDR_OK) {
        wdt_clear();
        r = jd_decomp(&work->jd, ob_jpg_out, 0);
        if (r == JDR_OK) { ob_flush_strip(&src); }
    }
    /* Wait for final ping-pong SPI DMA transfer before freeing strip buffers */
    lcd_wait_busy();
    if (strip1) { lv_mem_free(strip1); }
    if (strip0) { lv_mem_free(strip0); }
    if (r == JDR_OK && capture_blur) { ob_blur_finish(work->scratch.blur); }
    lv_mem_free(work);
    return (r == JDR_OK) ? 0 : -1;
}

static int ob_draw_flash_jpeg(u32 flash_addr, u32 len)
{
    return ob_draw_jpeg_common(NULL, flash_addr, len, 1);
}

static int ob_draw_flash_avi_frame(u32 flash_addr, u32 len)
{
    return ob_draw_jpeg_common(NULL, flash_addr, len, 0);
}

static int ob_draw_mem_jpeg(const u8 *data, u32 len)
{
    return ob_draw_jpeg_common(data, 0, len, 1);
}

/* Find next '00dc'/'00db' JPEG frame inside an AVI stored in flash */
static int ob_avi_next_frame(const ob_media_item_t *it, u32 *cursor, u32 *out_addr, u32 *out_len)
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
