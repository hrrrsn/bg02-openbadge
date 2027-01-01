# Bluetooth protocol

OpenBadge speaks the FitPro protocol of the SuperBand phone app, plus its own commands.

## BLE Advertising & GATT Services

- **Local Name:** `LJ733_V1_BadgeOK` (required by SuperBand's discovery filter)
- **Manufacturer Data:** Company ID `0xAA01`
- **UART Service (`7E400001-B5A3-F393-E0A9-E50E24DCCA9D`)**
  - `7E400002` — Write / Write Without Response (host → badge)
  - `7E400003` — Notify + CCCD `2902` (badge → host)
  - `7E400004` — Read / Notify + CCCD `2902`
- **Device Information Service (`180A`)**
  - `2A29`: `LJ733_V1_BadgeOK`, `2A24`: `BG02`, `2A26`: `V35922`, `2A27`: `LJ733_MB_V1.5`
- **Battery Service (`180F`)**
  - `2A19`: Battery percentage byte
- **RCSP OTA Service (`AE00`)**
  - `AE01` (Write), `AE02` (Notify) — used for wireless firmware updates

## FitPro Frame Format (`0xCD`)

```text
CD | u16BE(totalLen - 3) | module | 0x01 | cmd | u16BE(payloadLen) | payload
```

### Verified Commands

| Module | Cmd | Direction | Purpose |
|---:|---:|---|---|
| `0x12` | `1` | Host → Badge | Sync time (`u32BE` packed date/time) → `0xDC` ACK |
| `0x12` | `10`, `21`, `0xFF` | Host → Badge | Pair / language / phone type → `0xDC` ACK |
| `0x12` | `11` | Host → Badge | **Find equipment** (`1` = ON, `0` = OFF) → `0xDC` ACK |
| `0x13` | `1` | Host → Badge | Short 5-byte binding frame (`CD 00 02 13 01`) |
| `0x15` | `6` | Host → Badge | Realtime step toggle → `0xDC` ACK |
| `0x1A` | `10`, `12`, `28` | Host → Badge | Device MAC, name (`BG02`), capabilities |
| `0x20` | `1` | Badge → Host | Dial transfer status (`1000` start, `1000+seq` chunk ACK, `2` success, `1` fail, `4` charging, `5` no space) |
| `0x20` | `2` | Both | Dial info (`240×240`, `K66`, `LJ733`, `alg=4` JPEG 4:4:4, `shortPkgLength`) |
| `0x20` | `3` | Both | Active dial list (ID `5538`, size) |
| `0x20` | `4` | Both | Available media space (`u32BE` word 0 + `u32BE` free bytes) |
| `0x1F` | `2` | Host → Badge | Dial Start (`dialId=5538`, `dialType`: `1`=MJPG AVI / `2`=JPEG, `flags=0x08`, `fileSize`) |
| `0x1F` | `1` | Host → Badge | Dial Data chunk (`u16BE seq` + data + `u32BE byteSum(seq‖data)`) |
| `0x1F` | `3` | Host → Badge | Dial Finish (`u32BE byteSum(u32BE(len)‖mediaBytes)`) |

### Chunk Retransmission

If a `0x1F/1` chunk fails checksum or sequence verification over `Write Without Response`, discarding the corrupted chunk and re-sending `status = 1000 + lastGoodSeq` causes SuperBand to retransmit that chunk cleanly without aborting the transfer.

## OpenBadge Commands (module `0x4F`)

Same frame as above. Replies use the same module and command, are split into notifications, and start with a status byte: `0` ok, `1` refused, `2` busy, `3` stale sequence, `4` flash error. Numbers are big-endian. `seq` is the gallery index sequence number. Edits and reads must carry the current one, so an old list cannot change the wrong item.

| Cmd | Request | Reply after the status byte |
|---:|---|---|
| `1` info | none | API version, charging, battery %, storage ok, count, max, mV `u16`, uptime s `u32`, capacity `u32`, free `u32`, largest file `u32`, `seq u32`, address (6), version text |
| `2` list | none | count, `seq u32`, then per item: length `u32`, 4 KiB sectors `u16`, kind (1 AVI, 2 JPEG), CRC32 of the last 64 bytes |
| `3` delete | `seq u32`, index | new `seq u32` |
| `4` order | `seq u32`, one current index per place | new `seq u32` |
| `5` read | `seq u32`, index, offset `u32`, length `u16` (max 480), notification size (20 to 240) | index, offset `u32`, data |
| `6` get settings | none | count, then brightness, Bluetooth auto-off, screen off, slideshow, auto-lock, shuffle (from v1.0.22) |
| `7` set | setting number, value | as `6` |
| `9` disconnect | `0x55` | none; the badge hangs up after 0.2 s and becomes visible again |
| `8` update mode | `0x55` | none; the badge disconnects and shows the Update screen |

API version 2: slideshow value `0` is off, `1` to `6` are 3, 5, 10, 30, 60 and 300 seconds. API version 1 had no off value.

API version 3 adds command 9. The badge also hangs up after three minutes without traffic.

API version 4: setting 1 is Bluetooth auto-off (`0` never, `1` after 10 minutes, `2` after 30 minutes without a connection). It was the volume before. Uploads also work while charging, and find badge is acknowledged but does nothing.

## Status and console (`7E400005`)

A read returns one line of text, refreshed every 250 ms: version, battery, charging, items, free space, page, picture shown (`PIC`, from 0), connections, upload active, asleep (`ZZ`), button voltage and scan count (`AD`), button pin low (`LOW`), display ID (`LCD`), last wake as milliseconds, longest sleep-loop pass and presses (`WAKE`), uptime in seconds (`UP`), and CPU speed in MHz with the time the last clip frame took in ms (`CPU`). Writes accept `stat`, `log`, `ota`, `reboot`, `clear`, `sleep`, `page N`, `cpu N` (fixed CPU speed in MHz while pictures show, 48 to 288; `cpu 0` = automatic) and the battery test commands below. Except for `log` and `sleep`, a command also wakes a sleeping badge.

### Battery test (v1.0.20)

`batt arm` clears the log and arms the test. It starts when the badge is next charged and unplugged, and ends when the battery is flat, the badge is plugged in, or 20 hours have passed. Every 5 minutes the average voltage of the last minute goes to flash. The badge works as usual, so set the brightness, slideshow and screen off you want to measure first. The quick panel shows "Battery test" while it runs, and the charge stays on the picture. `batt stop` ends it.

`batt arm hourly` instead repeats an hour each of a still, a clip and display sleep. Slideshow, screen off and the 20-minute power off are suspended meanwhile. Up to v1.0.22 this was the only test, started by `batt arm`.

`batt 0` to `batt 7` make reads of `7E400005` return a page of the log instead of the status line: `BATT state count first`, then up to 32 records of four hex digits. Bits 13 to 15 are the phase (0 still, 1 clip, 2 sleep, 3 restarted, 4 normal use with the screen on), the rest is millivolts. `batt off` brings the status line back.

## Touch lock

Home shorts the shared button pin to ground, so Home and both buttons together read as the same voltage. Holding either for 1.5 s toggles the lock.
