#!/usr/bin/env bash
# Build OpenBadge. The first run downloads the compiler and SDK (about 1.2 GB) into build/.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
fw=$root/build/fw
sdk=$fw/tools/community-re/jieli-sdks/e_badge_707_sdk_200
rev=81c59e3b6b4efc82c1a7fa5f18ea223cc6f7235a
tools=$root/build/toolchain
cdn=https://jl-update.oss-cn-shenzhen.aliyuncs.com
tools_file=jieli-linux-toolchains-20250805.1.tar.xz
tools_sha=f686586bcfb45e0f0bb27fd2b39c7a7f313cb4f0e88a66a14da621ffa8225958
post_file=jieli-linux-post-build-tools-20260908.1.tar.xz
post_sha=db95ce04689f39ef2b74775fbb722330a2f7a8d4d99a57204184bb5791fec52c
key=b165

say()  { printf '\n== %s\n' "$*"; }
get()  { # FILE SHA256 DEST
    curl -fL --retry 3 --no-progress-meter -o "$3" "$cdn/$1"
    echo "$2  $3" | sha256sum -c --quiet || fail "$1 has the wrong checksum"
}
fail() { printf 'build.sh: %s\n' "$*" >&2; exit 1; }
[[ $(uname -sm) == "Linux x86_64" ]] || fail "needs Linux on x86-64"
for c in git curl tar xz make python3 sha256sum; do command -v $c >/dev/null || fail "please install $c"; done
mkdir -p build

if [[ ! -x $tools/pi32v2/bin/clang ]]; then
    say "Compiler"
    a=$root/build/toolchain.tar.xz
    get $tools_file $tools_sha "$a"
    rm -rf "$tools.new"; mkdir "$tools.new"
    tar -xJf "$a" -C "$tools.new" --strip-components=1
    rm -rf "$tools"; mv "$tools.new" "$tools"; rm "$a"
fi

if [[ $(git -C "$fw" rev-parse HEAD 2>/dev/null) != "$rev" ]]; then
    say "Build workspace"
    rm -rf "$fw"
    git init -q "$fw"
    git -C "$fw" remote add origin https://github.com/DonutCatDev/jieli-ble-badge-research.git
    git -C "$fw" fetch -q --depth 1 origin $rev
    git -C "$fw" checkout -q $rev
fi

# build/applied.patch is the version of sdk.patch now in the SDK.
applied=$root/build/applied.patch
if [[ ! -f $applied ]]; then
    say "SDK"
    cache=$fw/tools/jieli-toolchain/.cache     # the setup script uses this copy, not the latest version
    mkdir -p "$cache"
    [[ -f $cache/$post_file ]] || { get $post_file $post_sha "$cache/new"; mv "$cache/new" "$cache/$post_file"; }
    "$fw/scripts/setup-badge-build.sh" --skip-toolchain --chipkey none
    git -C "$sdk" apply --whitespace=nowarn "$root/firmware/sdk.patch"
    cp firmware/sdk.patch "$applied"
elif ! cmp -s firmware/sdk.patch "$applied"; then
    say "Updating the SDK patch"
    git -C "$sdk" apply -R --whitespace=nowarn "$applied"
    rm "$applied"
    git -C "$sdk" apply --whitespace=nowarn "$root/firmware/sdk.patch"
    cp firmware/sdk.patch "$applied"
fi
mkdir -p "$sdk/SDK/apps/common/ui/lvgl_v8/openbadge"
for h in firmware/*.h; do
    d=$sdk/SDK/apps/common/ui/lvgl_v8/openbadge/${h##*/}
    cmp -s "$h" "$d" || cp "$h" "$d"
done

version=$(sed -n 's/^#define OB_VERSION *"\(.*\)"/\1/p' firmware/common.h)
app=$sdk/SDK/cpu/br35/tools/app.bin
native=$sdk/SDK/output/update.ufw
out=$root/build/openbadge-$version.ufw
say "Compiling $version (log: build/build.log)"
ulimit -n 65536 2>/dev/null || true       # the linker opens over 1100 files at once
rm -f "$app" "$native" "$out"
export PATH=$tools/pi32v2/bin:$PATH BADGE_BOARD=bg02 BADGE_CHIPKEY=$key
if ! make -C "$sdk/SDK" -j"$(nproc)" BOARD=bg02 MENU=1 TOOL_DIR="$tools/pi32v2/bin" >build/build.log 2>&1; then
    grep -E 'error|No rule' build/build.log | head -20 >&2 || true
    fail "compiling failed, see build/build.log"
fi
[[ -s $app && -s $native ]] || fail "the SDK made no update file, see build/build.log"

say "Packaging"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
python3 "$fw/tools/ufw-repack/make_app_only_ufw.py" "$native" "$tmp/app.ufw"
python3 "$fw/scripts/inject_chipkey.py" --ufw "$tmp/app.ufw" --output "$tmp/out.ufw" --chipkey 0x$key
python3 "$fw/scripts/fix_area_table.py" "$tmp/out.ufw" --chipkey 0x$key --bg02-directory "$fw/firmware/bg02-v35922-resfs.bin"
python3 "$fw/scripts/check_dg01_geometry.py" "$tmp/out.ufw" $key --board bg02
python3 "$fw/scripts/inspect_bg02_ota.py" --package-only "$tmp/out.ufw" --app-bin "$app"
mv "$tmp/out.ufw" "$out"
say "Done"
(cd build && sha256sum "${out##*/}")
