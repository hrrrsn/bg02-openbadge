# OpenBadge Studio

A web page that manages an OpenBadge over Web Bluetooth, in Chrome or Edge. It sends pictures, GIFs and videos with crop and trim, sorts or deletes the gallery, changes settings, and updates the firmware. There is nothing to build.

| File | What |
| --- | --- |
| `index.html`, `style.css` | The page and its looks |
| `link.js` | Bluetooth link and commands |
| `media.js` | Converts pictures, GIFs and videos for the badge |
| `gallery.js` | The gallery, storage and settings |
| `update.js` | Firmware update |
| `app.js` | Connecting, sending and the rest of the page |

Raise the `?v=` numbers in `index.html` when you change a file, so browsers do not keep the old one.

Serve it from `localhost` or over HTTPS, because browsers only allow Web Bluetooth there:

```sh
python3 -m http.server -d studio
```

Studio shows a banner when the badge has an older version than the one beside the page. To offer an update, put the `.ufw` file and a `firmware.json` beside the page:

```json
{"version": "v1.0.23", "file": "openbadge-v1.0.23.ufw", "sha256": "...", "notes": "shuffle, and room for 32 pictures"}
```

The commands it uses are in [PROTOCOL.md](../docs/PROTOCOL.md). The numbers in the update login are JieLi's, as published in [qix-ble](https://github.com/DonutCatDev/jieli-ble-badge-research/tree/main/tools/qix-ble).
