# Tony E-Badge — Custom Firmware for BG02

[BG02 storage study and reproducible build measurements](docs/BG02-STORAGE.md)

**Turn your RAYLAMON BG02 round E-Badge into a more capable, customizable Bluetooth gadget — while keeping SuperBand app compatibility.**

Tony E-Badge is an independent, MIT-licensed custom firmware project for the BG02 (`LJ733_MB_V1.5`, JieLi AC7076A6). It includes a 240×240 round touch interface with frosted-glass radial menu, Control Center status shade, card-based settings, 16 built-in touch games, A/B atomic crash-safe flash storage, wireless BLE OTA updates, a Python debug console, a portable FitPro protocol core and a standalone UI simulator.

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) [![Target: BG02](https://img.shields.io/badge/Target-BG02-6d5dfc)](#supported-hardware) [![SuperBand compatibility](https://img.shields.io/badge/SuperBand-iOS%20%26%20Android-16803c)](#superband-compatibility)

**[Interface preview](#interface-preview) · [Flashing & pre-flash checklist](docs/FLASHING.md) · [Firmware & build setup](firmware/bg02/README.md) · [BLE protocol docs](docs/PROTOCOL.md) · [Request a feature](https://github.com/Tony-Emad/Tony-E-Badge/issues/new?template=question.yml)**

## Interface Preview

| Gallery | Radial Menu | Control Center Shade | Card-Based Settings |
| :---: | :---: | :---: | :---: |
| ![Gallery](docs/images/ui-gallery.png) | ![Radial Menu](docs/images/ui-radial-menu.png) | ![Control Center Shade](docs/images/ui-status-shade.png) | ![Settings](docs/images/ui-settings.png) |

| 16 Touch Games | Ice Climber | Core Shield (360°) | Brick Breaker |
| :---: | :---: | :---: | :---: |
| ![16 Touch Games](docs/images/ui-games-menu.png) | ![Ice Climber](docs/images/ui-game-ice.png) | ![Core Shield](docs/images/ui-game-shield.png) | ![Brick Breaker](docs/images/ui-game-bricks.png) |

> [!WARNING]
> Custom firmware can cause data loss or brick your device. This build targets only the verified **BG02 / LJ733_MB_V1.5 / 2 MiB flash / chip key 0xB165** hardware, originally running V35922. A Bluetooth device name alone is not sufficient to identify compatible hardware. Wireless rollback to stock is not available without an internal wired backup. Read the [disclaimer](DISCLAIMER.md) and [flashing guide](firmware/bg02/README.md) before installing.

## What can you do with Tony E-Badge?

| Feature | What's included |
| --- | --- |
| Round touchscreen UI | Full-screen photo/video gallery with ping-pong DMA & zero-tear transitions, frosted-glass radial menu with custom Gamepad icon, Control Center pull-down shade, card-based settings and power controls |
| Control Center & Settings | Live battery bar, live BLE connection indicator (`Linked` / `On` / `Off`), one-tap BLE On/Off toggle to save battery, stepped `-`/`+` brightness and alert volume cards with per-press tone preview, and **Auto Lock** (locks Home touch after 10s with on-screen hint and live hold-to-unlock loader on the Home button, 1.5s) |
| SuperBand compatibility | Photo and video/GIF transfer, time synchronization, Find equipment and media storage telemetry on iOS and Android |
| Built-in games (16) | Balloon Pop, Tower Stack, Flappy Dot, Catch Stars, Color Ring, Brick Breaker, Whack-a-Mole, Space Dodge, Neon Pong, Target Rush, Core Shield, Jump Run, Ice Climber, Laser Tunnel, Meteor Blast and Gravity Flip — with smooth drag controls and touch exit |
| Crash-safe media storage | Up to 6 uploads in 208 KiB (`0x1A6000..0x1DA000`) backed by an 8 KiB A/B atomic rollback directory (`0x1A4000` / `0x1A5000`, `seq` + `CRC32`) with built-in Format / `clear` recovery |
| Power management | Configurable screen timeout (**Always On** default on Home, or `20s` / `60s` / `5m`), 50% default brightness, slower sleep polling (touch 150 ms) & 500 ms sleep BLE advertising, 20-min sleep auto power-off, instant full-frame wake and manual BLE On/Off toggle |
| Wireless updates | BLE OTA (`qix rcsp-flash`) for subsequent compatible Tony E-Badge firmware builds |
| Developer tools | BLE debug console (`7E400005`), Python CLI, live logs, battery/heap telemetry, C/WASM FitPro receiver, pre-flash verification guide and protocol docs |

## Try it without hardware

You can also explore the interface and FitPro media-transfer workflow offline by downloading [Tony-E-Badge.html](https://raw.githubusercontent.com/Tony-Emad/Tony-E-Badge/main/simulator/Tony-E-Badge.html) and opening it locally in any modern browser.

The simulator is a UI and protocol reference, not a guarantee of hardware compatibility.

## Supported hardware

| Component | Specification |
| --- | --- |
| Model / revision | RAYLAMON BG02 (`LJ733_MB_V1.5`, factory firmware `V35922`) |
| SoC | JieLi AC7076A6 (`AC707N` / `BR35`, `pi32v2`) |
| Flash | 2 MiB internal SPI NOR (`0x856015`, chip key `0xB165`) |
| Display | 240×240 round SPI LCD (`ST7789P3`) |
| Touch | CST816D over hardware I²C0 (`PA6` SCL / `PA5` SDA) |
| Audio | Built-in Class-D speaker (no microphone on `LJ733_MB_V1.5`) |
| Buttons | Two physical ADC buttons on `PB7` |

**Not supported:** 4 MiB E87 / DG01 builds and unverified BG02 hardware revisions. Do not cross-flash firmware.

## Download and install

- [BG02 v1.11.1 (.ufw)](firmware/bg02/tony-e-badge-bg02-v1.11.1.ufw)
- [Pre-flash verification & BLE OTA flashing guide](docs/FLASHING.md)
- [Firmware details, SHA-256 checksum and Docker build setup](firmware/bg02/README.md)
- [Safety and recovery limitations](DISCLAIMER.md)

Before flashing, confirm the exact board revision, flash geometry and chip key. Make a verified wired backup of the stock firmware and understand recovery options. Disconnect SuperBand, remove stored media as instructed in the flashing guide and ensure adequate battery charge.

For source builds, the project provides a JieLi SDK integration patch and Docker build configuration for Linux and macOS (including Apple Silicon). The proprietary vendor SDK itself is not bundled.

## SuperBand compatibility

The project documents end-to-end testing with SuperBand on iOS and Android for the target hardware:

- BLE discovery: `LJ733_V1_BadgeOK`, manufacturer company ID `0xAA01`, UART `7E400001/2/3/4`, DIS `180A` and Battery `180F`.
- Single image push: 240×240 JPEG 4:4:4.
- Video/GIF push: 240×240 MJPG AVI, with automatic chunk-retry recovery.
- Clock sync, Find equipment, active dial information and storage telemetry.

See the [FitPro BLE protocol notes](docs/PROTOCOL.md) for GATT services, frame formats and verified commands.

## Wireless BLE debugging and OTA

The firmware preserves the `AE00/AE01/AE02` RCSP OTA interface and 120 KiB loader staging window for subsequent compatible Tony E-Badge updates. The built-in debug characteristic `7E400005` supports logs, battery and heap telemetry, and commands such as `stat`, `log`, `ota` and `reboot`.

After installing compatible firmware, run the debug console from the repository root on macOS, Linux or Windows (Python 3.10+):

```bash
python3 -m pip install bleak
python3 tools/tony_ble_debug.py --cmd stat
```

See [the debug console source](tools/tony_ble_debug.py) and [firmware documentation](firmware/bg02/README.md) for usage and all commands.

## Repository layout

| Path | Contents |
| --- | --- |
| [docs/FLASHING.md](docs/FLASHING.md) | Pre-flash build verification checklist, BLE OTA flashing steps and post-flash test guide |
| [docs/BG02-STACK.md](docs/BG02-STACK.md) | LLVM linker stack-frame audit for BG02 |
| [docs/PROTOCOL.md](docs/PROTOCOL.md) | SuperBand FitPro BLE protocol specification |
| [firmware/bg02/](firmware/bg02/) | Prebuilt BLE OTA firmware, C source modules, SDK integration patch and Dockerfile |
| [firmware/fitpro/](firmware/fitpro/) | Portable C/WASM FitPro receiver core |
| [tools/](tools/) | Python BLE debug console |
| [simulator/](simulator/) | Standalone HTML simulator for the UI and FitPro protocol |
| [docs/](docs/) | BLE and FitPro protocol documentation |

## Feedback, feature requests and contributions

Have a BG02 badge, an idea for a new feature, or a specific use case? I'd love to hear from you.

- [Ask a question or request a feature](https://github.com/Tony-Emad/Tony-E-Badge/issues/new?template=question.yml).
- [Report a bug or share hardware compatibility results](https://github.com/Tony-Emad/Tony-E-Badge/issues/new/choose). Include the board revision, firmware version, phone OS and reproduction steps where relevant.
- Pull requests, testing feedback and ideas are welcome.

If this project helps you, consider starring the repository so other E-Badge owners can discover it.

## License

[MIT License](LICENSE) — Tony Emad. Proprietary vendor SDKs, factory firmware dumps and private signing keys are not included. Tony E-Badge is an independent community project, not an official RAYLAMON, JieLi or SuperBand product.
