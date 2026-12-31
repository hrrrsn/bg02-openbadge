# OpenBadge

Open firmware for the BG02 round e-badge, a cheap 240×240 Bluetooth badge, and Badge Studio, a web page that manages it. No phone app or account needed.

![Quick settings, settings, charging and power off on the badge](docs/images/badge.png)

- Shows JPEG pictures and MJPEG animations, up to 24 items in 756 KiB, with a slideshow
- Badge Studio sends pictures, GIFs and videos with crop and trim, sorts the gallery, changes settings and updates the firmware
- Works while charging, with a charge display
- Swipe down or tap for quick settings; hold Home to lock the touch screen; hold Power to turn off

![Badge Studio](docs/images/studio.png)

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

After the first install, Badge Studio can do the updates.

## Files

| Path | What |
| --- | --- |
| `build.sh` | Builds the firmware |
| `firmware/` | Badge code (start at `openbadge.h`), and the patch that adds it to the SDK |
| `studio/` | [Badge Studio](studio/README.md) |
| `docs/PROTOCOL.md` | [Bluetooth protocol](docs/PROTOCOL.md) and console |
| `tests/` | Tests for the media store, the real badge screens on a PC, and the Studio login |

## Credits

Based on [Tony E-Badge](https://github.com/Tony-Emad/Tony-E-Badge) by Tony Emad and the BG02 work of [DonutCatDev](https://github.com/DonutCatDev/jieli-ble-badge-research). [MIT licence](LICENSE). Not affiliated with JieLi, RAYLAMON or SuperBand.
