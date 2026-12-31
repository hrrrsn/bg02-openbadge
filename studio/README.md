# Badge Studio

`index.html` is the whole app: one page that manages an OpenBadge over Web Bluetooth, in Chrome or Edge. It sends pictures, GIFs and videos with crop and trim, sorts or deletes the gallery, changes settings, and updates the firmware.

Serve it from `localhost` or over HTTPS, because browsers only allow Web Bluetooth there:

```sh
python3 -m http.server -d studio
```

To offer a firmware update, put the `.ufw` file and a `firmware.json` beside the page:

```json
{"version": "v1.0.21", "file": "openbadge-v1.0.21.ufw", "sha256": "..."}
```

The commands it uses are in [PROTOCOL.md](../docs/PROTOCOL.md). The numbers in the update login are JieLi's, as published in [qix-ble](https://github.com/DonutCatDev/jieli-ble-badge-research/tree/main/tools/qix-ble).
