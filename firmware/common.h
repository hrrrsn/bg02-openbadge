/*
 * OpenBadge: version, flash map, SDK functions and state shared by all parts.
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
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define OB_VERSION        "v1.0.24"
#define OB_SECTOR       4096UL
#define OB_DIR_ADDR_A   0x1A4000UL
#define OB_DIR_ADDR_B   0x1A5000UL
#define OB_DATA_BASE    0x1A6000UL
#define OB_DATA_END     0x1DA000UL
/* Former MODE partition. The factory UI used it; this firmware does not. */
#define OB_EXT_BASE     0x104000UL
#define OB_EXT_END      0x18D000UL
#define OB_MAX_ITEMS    32
#define OB_DIR_MAGIC    0x4F424432UL  /* "OBD2" — A/B atomic dir with seq + CRC32 */
#define OB_IOCTL_ERASE  200           /* IOCTL_ERASE_SECTOR */
#define OB_UART_TX_HDL  0x0042        /* 7E400003 NOTIFY value handle */
#define OB_DBG_TX_HDL   0x0048        /* 7E400005 BLE Debug Console handle */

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
volatile u8  g_ob_superband_mode = 1;  /* 1 = SuperBand LJ733_V1_BadgeOK, 0 = RCSP Update */
volatile u8  g_ob_media_dirty    = 0;  /* 1 = new photo/video finished uploading */
volatile u8  g_ob_rx_active      = 0;  /* 1 = FitPro upload currently in progress */
volatile u32 g_ob_rx_used        = 0;
volatile u32 g_ob_rx_expected    = 0;
volatile u32 g_ob_rx_last_ms     = 0;
volatile u32 g_ob_clock_word     = 0;  /* FitPro packed clock word from 0x12/1 */
volatile u32 g_ob_clock_ms       = 0;  /* timer_get_ms() when that word arrived */
volatile u8  g_ob_dbg_cmd        = 0;  /* 1=ota, 2=reboot, 3=clear, 4=stat, 10..21=page */
volatile u8  g_ob_ble_ready      = 0;  /* BLE stack finished init; UI must re-request adv */
volatile u8  g_ob_cur_page       = 0;
volatile u8  g_ob_asleep         = 0;  /* display sleep, for the console */
extern volatile u16 g_bg02_ad_raw, g_bg02_ad_scans; /* button voltage and scan counter */
extern u8 bg02_key_line_low(void);
extern volatile u32 g_bg02_lcd_id;
static u16 g_wake_ms_took, g_wake_gap_ms;     /* press to picture; longest pass of the sleep loop */
static u8  g_wake_presses;                    /* presses made before the picture was back */
/* CPU speed. Pictures rest at OB_CPU_STILL; clips run at the slowest step that keeps up. */
#define OB_CPU_STILL 48
static volatile u16 g_ob_cpu_force;           /* console: fixed speed for pictures; 0 = automatic */
static u16 g_ob_frame_ms;                     /* time the last clip frame took */
volatile u8  g_ob_dir_changed    = 0;  /* 1 = gallery edited over Bluetooth */
