# OpenBadge

Open firmware for the BG02 round e-badge, a cheap 240×240 Bluetooth badge, and OpenBadge Studio, a web page that manages it. No phone app or account needed.

![Quick settings, settings, charging and power off on the badge](docs/images/badge.png)

## Features

**More room for pictures**
- 756 KiB of storage for up to 32 pictures and animations. Tony E-Badge, which this is based on, has 208 KiB for up to 6. The extra space comes from replacing the factory graphics.
- The gallery index is kept in two copies, so an interrupted upload does not lose what is already there.

**Pictures, GIFs and video**
- Send pictures, GIFs or video clips from OpenBadge Studio, one at a time or many at once. Each file has its own crop, zoom, trim, quality and frame rate, and is converted in your browser.
- The slideshow changes every 3 seconds to 5 minutes, and lets each animation finish first. It can go in order or shuffled.

**OpenBadge Studio**
- Runs in Chrome or Edge over Bluetooth.
- See what is on the badge, drag to reorder, delete, and check free space.
- Change settings, and update the firmware wirelessly.

![OpenBadge Studio with three files ready to send](docs/images/studio.png)

![OpenBadge Studio before connecting](docs/images/studio-connect.png)

**On the badge**
- Quick settings for Bluetooth, brightness, slideshow, lock and power: swipe down or tap.
- Hold Home to lock the touch screen, or let it lock itself after 10 seconds. Hold Power to turn off.
- Keeps working while it charges, and shows the charge level.

**Battery**
- Screen off after 20 seconds, 1 minute or 5 minutes, and Bluetooth off after 10 or 30 minutes without a connection. Both are optional.
- About 3 hours of slideshow at 50 % brightness with a new picture every 3 seconds, measured on v1.0.23. Newer versions lower the CPU speed while pictures show.
- A built-in [battery test](docs/PROTOCOL.md#battery-test-v1020) records the voltage over a full discharge.

There are no games, flashlight or sounds. They were removed to keep the firmware small and simple.

## The badge

OpenBadge was made on [this badge from AliExpress](https://s.click.aliexpress.com/e/_c3wkUiTW) (affiliate link), about US$5. Sellers can change the hardware without saying so, so check yours against the warning below before you install.

> [!WARNING]
> This can brick your badge, and there is no way back to the factory firmware over Bluetooth. Uploads overwrite the factory graphics. Only use it on a **BG02, board LJ733_MB_V1.5, 2 MiB flash, chip key 0xB165**, with factory firmware V35922. The Bluetooth name alone does not prove you have one. At your own risk.

## Build

```sh
./build.sh
```

You need Linux on x86-64, 3 GB of disk space, and git, curl, tar, xz, make and Python 3. It does not need root. The first run downloads JieLi's compiler and SDK, which are not part of this repository, and the packaging tools of [jieli-ble-badge-research](https://github.com/DonutCatDev/jieli-ble-badge-research). Later runs only compile what changed. Everything lands in `build/`, including `openbadge-VERSION.ufw`.

## Install

Charge the badge above 50%, unplug it and disconnect it from other devices. Then use [qix](https://github.com/DonutCatDev/jieli-ble-badge-research/tree/main/tools/qix-ble):

```sh
pip install -e build/fw/tools/qix-ble
qix scan
qix rcsp-flash ADDRESS build/openbadge-VERSION.ufw
```

After the first install, OpenBadge Studio can do the updates.

## Files

| Path | What |
| --- | --- |
| `build.sh` | Builds the firmware |
| `firmware/` | Badge code (start at `openbadge.h`), and the patch that adds it to the SDK |
| `studio/` | [OpenBadge Studio](studio/README.md) |
| `docs/PROTOCOL.md` | [Bluetooth protocol](docs/PROTOCOL.md) and console |
| `tests/` | Tests for the media store, the real badge screens on a PC, and the Studio login |

## Credits

Based on [Tony E-Badge](https://github.com/Tony-Emad/Tony-E-Badge) by Tony Emad and the BG02 work of [DonutCatDev](https://github.com/DonutCatDev/jieli-ble-badge-research). [MIT licence](LICENSE). Not affiliated with JieLi, RAYLAMON or SuperBand.
