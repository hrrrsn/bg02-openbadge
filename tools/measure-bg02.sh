#!/usr/bin/env bash
# Compare raw app.bin sizes in a dedicated, patched BG02 SDK checkout.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
sdk=$(realpath "${1:?Pass the path to the patched SDK directory containing Makefile}")
ui=$sdk/apps/common/ui/lvgl_v8
app=$sdk/cpu/br35/tools/app.bin
bin=${TOOL_DIR:-/opt/jieli/pi32v2/bin}
export PATH="$bin:$PATH"
test -x "$bin/clang"
grep -q TONY_GAME_IDLE "$ui/lvgl_main.c" || { echo "Apply the fork's SDK patch first." >&2; exit 1; }
for header in "$root"/firmware/bg02/tony_*.h; do
    cmp "$header" "$ui/${header##*/}"
done
out=$(mktemp -d)
echo "Build logs and application binaries: $out"
# Only the SDK copy gets the temporary feature switches.
trap 'cp "$root/firmware/bg02/tony_ui.h" "$ui/tony_ui.h"' EXIT
build() {
    local name=$1
    shift
    {
        for flag in "$@"; do echo "#define $flag 1"; done
        cat "$root/firmware/bg02/tony_ui.h"
    } > "$ui/tony_ui.h"
    touch "$ui/lvgl_main.c"
    rm -f "$app"
    if ! BADGE_CHIPKEY=b165 make -C "$sdk" -j"${JOBS:-6}" BOARD=bg02 MENU=1 TOOL_DIR="$bin" >"$out/$name.log" 2>&1; then
        tail -25 "$out/$name.log" >&2
        exit 1
    fi
    test -s "$app"
    cp "$app" "$out/$name.bin"
    local size=$(stat -c %s "$app")
    if [[ $name == baseline ]]; then baseline=$size; fi
    printf '%-16s %8d bytes   %6d saved\n' "$name" "$size" "$((baseline-size))"
}
build baseline
build no-games OPENBADGE_NO_GAMES
build plain OPENBADGE_PLAIN_BACKGROUND
build both OPENBADGE_NO_GAMES OPENBADGE_PLAIN_BACKGROUND
