# Badge Studio

One web page that manages an OpenBadge over Web Bluetooth (Chrome or Edge): send pictures, GIFs and videos with crop and trim, reorder or delete the gallery, change settings, and update the firmware.

- `studio.src.html` is the page. It has `@@…@@` placeholders where the tables of JieLi's update login go. They are vendor material and are not included.
- `build.py AUTH_JSON OUT_HTML` fills them in and checks the result.

Serve the finished page from `localhost` or over HTTPS, because browsers only allow Web Bluetooth there. The firmware button needs a `firmware.json` beside the page: `{"version":"v1.0.21","file":"openbadge-v1.0.21.ufw","sha256":"…"}`.

The commands it uses are in [PROTOCOL.md](../docs/PROTOCOL.md).
