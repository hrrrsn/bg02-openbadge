# OpenBadge

Open firmware for the BG02 round e-badge, a cheap 240×240 Bluetooth badge, and Badge Studio, a web page that manages it. No phone app or account needed.

- Shows JPEG pictures and MJPEG animations, up to 24 items in 756 KiB, with a slideshow
- Badge Studio sends pictures, GIFs and videos with crop and trim, sorts the gallery, changes settings and updates the firmware
- Works while charging, with a charge display
- Swipe down or tap for quick settings; hold Home to lock the touch screen; hold Power to turn off

> [!WARNING]
> This can brick your badge, and there is no way back to the factory firmware over Bluetooth. Uploads overwrite the factory graphics. Only use it on a **BG02, board LJ733_MB_V1.5, 2 MiB flash, chip key 0xB165**, with factory firmware V35922. The Bluetooth name alone does not prove you have one. At your own risk.

## Build

You need Linux on x86-64. JieLi's SDK is not included, so the build uses the workspace of [jieli-ble-badge-research](https://github.com/DonutCatDev/jieli-ble-badge-research). From this directory:

```sh
git clone --recursive https://github.com/DonutCatDev/jieli-ble-badge-research.git fw
cd fw
git checkout 81c59e3b6b4efc82c1a7fa5f18ea223cc6f7235a
git submodule update --init --recursive
./scripts/setup-badge-build.sh

SDK=tools/community-re/jieli-sdks/e_badge_707_sdk_200
cp ../firmware/openbadge_*.h $SDK/SDK/apps/common/ui/lvgl_v8/
git -C $SDK apply "$PWD/../firmware/sdk.patch"
git -C $SDK diff --binary HEAD > patches/badge/badge-menu.patch   # the build script checks this

./scripts/build-badge-fw.sh --board bg02 --chipkey b165 --ota --bg02-directory firmware/bg02-v35922-resfs.bin
```

## Install

Charge the badge above 50%, unplug it and disconnect it from other devices. Then use [qix](https://github.com/DonutCatDev/jieli-ble-badge-research/tree/main/tools/qix-ble):

```sh
pip install -e fw/tools/qix-ble
qix scan
qix rcsp-flash ADDRESS firmware.ufw
```

After the first install, Badge Studio can do the updates.

## Files

| Path | What |
| --- | --- |
| `firmware/` | Badge code, and the patch that adds it to the SDK |
| `studio/` | [Badge Studio](studio/README.md) |
| `docs/PROTOCOL.md` | [Bluetooth protocol](docs/PROTOCOL.md) and console |
| `tests/` | Media store test, and a UI test that runs the real screens on a PC |

## Credits

Based on [Tony E-Badge](https://github.com/Tony-Emad/Tony-E-Badge) by Tony Emad and the BG02 work of [DonutCatDev](https://github.com/DonutCatDev/jieli-ble-badge-research). [MIT licence](LICENSE). Not affiliated with JieLi, RAYLAMON or SuperBand.
