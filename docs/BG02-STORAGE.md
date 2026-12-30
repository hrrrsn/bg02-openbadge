# BG02 storage measurements

> **Update, L4:** MODE is now used for uploads. L4 stores media in 0x1A6000-0x1DA000
> (208 KiB) and 0x104000-0x18D000 (548 KiB), with 24 slots and at most 548 KiB per file.
> On one BG02, a 507 KiB upload survived a restart (16-byte samples from each sector),
> and a small MODE upload survived an OTA update. Uploads overwrite the factory UI
> resources. The text below records the earlier investigation.

Based on Tony E-Badge v1.11.1 source at `63a5c55`. These are experimental compiler builds only. No device was flashed or repartitioned.

| Build | Raw app.bin bytes | Bytes saved |
| --- | ---: | ---: |
| Default | 989,728 | 0 |
| Without games | 980,608 | 9,120 |
| Plain background instead of three JPEGs | 967,520 | 22,208 |
| Both changes | 958,400 | 31,328 |

The local baseline is 64 bytes larger than the 989,664-byte app in the published v1.11.1 package. All deltas use the same local compiler and source. Each binary was checked for the three original JPEG payloads and the Balloon Pop string. The plain background keeps one fallback slot for an empty gallery and uses a 480-byte static row buffer.

## What the savings buy

The combined build frees 30.6 KiB within the application. That space could hold custom images embedded at build time. Bluetooth uploads still share 208 KiB in six slots. The uploader allocates in 4 KiB sectors and needs a contiguous gap.

The BG02 SDK fixes PRCT at 0x000000–0x0F9000 (end exclusive). Tony's media allocator only writes within 0x1A6000–0x1DA000. Shrinking code does not move either boundary. The 548 KiB MODE region is registered as res_nor_mode in the board configuration. Its unused capacity has not been established. The SDK's watch_data configuration also overlaps the beginning of Tony's existing media layout. Verify runtime access and inspect a device backup before changing flash ownership. Preserve the OTA staging window and factory partition table.

## Reproduce

Use a dedicated Linux checkout. Follow the [build instructions](../firmware/bg02/README.md) through step 3 using this branch's patch and headers. The build workspace is DonutCatDev/jieli-ble-badge-research at 81c59e3 with SDK d0167685. For measurement alone, setup-badge-build.sh accepts --skip-toolchain --skip-postbuild when supplying the compiler separately. The measured JieLi Linux toolchain was 20250805.1 (archive SHA-256 f686586bcfb45e0f0bb27fd2b39c7a7f313cb4f0e88a66a14da621ffa8225958).

From this repository run

```sh
TOOL_DIR=/opt/jieli/pi32v2/bin tools/measure-bg02.sh fw/tools/community-re/jieli-sdks/e_badge_707_sdk_200/SDK
```

The script builds four configurations by inserting OPENBADGE_NO_GAMES and/or OPENBADGE_PLAIN_BACKGROUND in the SDK copy of tony_ui.h. It restores that header on exit. Logs and raw binaries are placed in a temporary directory printed on startup. Use a clean rebuild before packaging any firmware. Never send raw app.bin files to the OTA updater. Bundled UFW files are upstream releases and do not include these experimental changes.

## MODE investigation

**No additional sectors verified for writing.** The V35922 region [0x104000, 0x18D000) contains 137 sectors of 4 KiB. Its nominal 548 KiB is a ceiling before metadata, reserved space and compatibility requirements. The 208 KiB gallery is disjoint. A future allocator must handle separate extents and never span the intervening RESFS header or media directory.

### Why MODE looks promising

* In the patched SDK, board_ac707n_demo.c registers res_nor_mode with a path of mnt/sdfile/app/MODE. The inside_norflash.c driver opens this partition entry and checks its dimensions. Registration alone does not mean the filesystem within it is mounted.
* apps/common/dev_manager/dev_manager.c attempts to add res_nor_mode. The corresponding dev_reg.c entry is gated by TCFG_VIRFAT_FLASH_ENABLE, disabled for BG02. The linked dev_reg contains only nor_ui and a terminator. The add routine requires a matching registry entry before mount. The stock font, sidebar and watch UI paths were absent from the local baseline image.
* With the original games and wallpapers enabled, a clean build with [the one-switch experiment](../experiments/disable-mode.patch) linked at 989,568 bytes, 160 bytes smaller than the local baseline. Both MODE path strings and the little-endian address/length pair disappeared. The generated PRCT, VM, MODE, EXIF and BTIF settings matched the original. MODE_OPT remained 1. This tests linkage only and does not establish boot, runtime or OTA compatibility.
* The custom update.c bounds loader staging to [0x1DD000, 0x1FB000). A [prior V35922 to V9 trial](https://github.com/DonutCatDev/jieli-ble-badge-research/blob/81c59e3b6b4efc82c1a7fa5f18ea223cc6f7235a/docs/bg02-hardware.md#windows-ota-trial) reported MODE unchanged on wired readback. That trial did not test arbitrary contents or Tony firmware.

### Separate FlashDB conflict

The board also registers watch_data at [0x1A4000, 0x1B4000). The linked phonebook_partition uses this device at offset zero for 64 KiB. The boot code calls data_small_file_init, which includes a FlashDB initialization path. That interval covers both Tony directory sectors and the first 56 KiB of media. This is a verified address overlap, not proof of corruption. Check initialization, garbage collection and actual write activity before relying on the entire existing gallery. Disabling MODE alone leaves this overlap intact.

### Reproduce and verify

Use a separate working SDK prepared as above. Apply the experiment at the SDK repository root after applying Tony's patch. Clean and build with BOARD=bg02 MENU=1. Compare the resulting app.bin, symbol_tbl.txt and isd_config.ini in SDK/cpu/br35/tools. No update package is needed.

No device dump was available for this analysis. Keep backups private and outside the repository. On two verified raw 2 MiB captures from the same V35922 unit, run

```sh
python3 tools/inspect_mode.py /private/before.bin /private/after.bin
```

The tool reports only sector ranges and whether their raw bytes changed. It assumes this exact layout and cannot authenticate a backup. All-FF sectors can still be reserved. A current backup preserves the current Tony installation, not the original factory state.

Before reusing MODE, establish wired recovery and obtain matching full backups. Test a registration-only build without writing MODE. Check boot, display, touch, BLE, settings, gallery, sleep, reboot and a subsequent OTA with wired readback. Review vendor code and runtime flash accesses, including any raw reads outside the device manager. Preserve original MODE contents for recovery. No MODE erase or media writes are implemented here.

### Live BLE inventory on one v1.11.1 badge

The existing Qix service supported read requests without installing a diagnostic build. With qix-ble installed and Bluetooth pairing available, run `python3 tools/mode_ble.py ADDRESS --full` on the host. The tested Fedora host needed a temporary device-specific pairing agent and a fresh bond. The tool itself does not manage bonds. Keep other BLE clients disconnected.

The sample and follow-up agreed. Each of the first 134 sectors in [0x104000, 0x18A000) contained at least one non-FF byte. Every byte in [0x18A000, 0x18D000) read FF (three sectors, 12 KiB). The full check stops on the first non-FF block in each populated sector. It is an occupancy check, not a backup or an estimate of live file sizes. No raw content is retained. Data may be obsolete, and erased sectors may be reserved. No additional gallery capacity is proven safe.
