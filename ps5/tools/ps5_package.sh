#!/usr/bin/env bash
# GoldenEye 007 PS5 - link the PS5 build and package it as a homebrew app
# folder (eboot.bin, sce_module/libc.prx, sce_sys/param.json).
#
#   ps5/tools/ps5_package.sh <cmake build dir> <ps5-plume-triangle checkout> [title id] [game dir]
#
# The link and packaging use the PS5 tooling of Nazky's ps5-plume-triangle
# (mihawk-99's RADV link recipe, the app CRT, the libc.prx and the FSELF
# signer), as the other ReXGlue PS5 ports do: build that project once first.
#
# With [game dir] (the files extracted from your own XBLA package) they are
# copied to <app>/assets: the app folder is then complete. Nothing from the
# game is ever written into this repository.
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
build=$(realpath "${1:?build dir}")
tri=$(realpath "${2:?ps5-plume-triangle checkout}")
title_id=${3:-PPSA58410}
game=${4:-}
port=$root/ps5
dist=${GE_PS5_DIST:-$port/out/dist}

sdk_root=${PS5_PAYLOAD_SDK:-$tri/.deps/native/ps5-payload-sdk}
radv_archive=${RADV_ARCHIVE:-$tri/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a}
tool=$tri/build/host/ps5-native-tool
for f in "$sdk_root/bin/prospero-lld" "$radv_archive" "$tool" "$tri/build/obj/app_crt.o" \
         "$tri/build/obj/app_cpp_runtime.o" "$tri/build/stubs/libSceAgc.so" "$tri/runtime/libc.prx"; do
    [[ -e $f ]] || { echo "missing $f (build ps5-plume-triangle first)" >&2; exit 2; }
done

# radv_link_recipe reads tooling/ and vendor/ and writes build/ under this folder.
stage=$build/ps5-link
mkdir -p "$stage/build"
ln -sfn "$tri/tooling" "$stage/tooling"
ln -sfn "$tri/vendor" "$stage/vendor"

# The objects and static libraries CMake links into the game, in its order.
link_cmd=$(ninja -C "$build" -t commands ge | tail -1)
inputs=()
for w in $link_cmd; do
    case $w in
        *.o|*.a)
            if [[ $w == /* ]]; then inputs+=("$w"); else inputs+=("$build/$w"); fi ;;
    esac
done
echo "==> [link] ${#inputs[@]} objects and libraries from CMake"

export PS5_CLANG=${PS5_CLANG:-$(command -v clang-20 || command -v clang)}
source "$tri/tools/radv-link.sh"
radv_link_recipe "$stage" "$sdk_root" "$radv_archive"

echo "==> [link] GoldenEye 007 + RADV into a PS5 PIE ELF"
"$sdk_root/bin/prospero-lld" -T "$port/tools/ps5-pie-ge.ld" --eh-frame-hdr "${radv_link_flags[@]}" \
    --version-script "$tri/tooling/native/app-symbols.map" --exclude-libs=ALL \
    -e _start -o "$stage/build/llvm-pie.elf" \
    "$tri/build/obj/app_crt.o" "$tri/build/obj/app_cpp_runtime.o" \
    --start-group "${inputs[@]}" --end-group \
    "$tri/build/stubs/libSceAgc.so" "$tri/build/stubs/libSceAgcDriver.so" \
    "${radv_link_inputs[@]}" \
    --as-needed "$sdk_root"/target/lib/*.so

echo "==> [package] eboot.bin for $title_id"
"$tool" link --in "$stage/build/llvm-pie.elf" --out "$stage/build/eboot.elf" \
    --stub-dir "$sdk_root/target/lib" --stub "$tri/build/stubs/libSceAgc.so" \
    --stub "$tri/build/stubs/libSceAgcDriver.so" --module-sdk 0x02000009 \
    --companion-sdk 0x08050001 --file-name eboot.elf
app=$dist/$title_id
rm -rf -- "$app"
mkdir -p "$app/sce_sys" "$app/sce_module"
"$tool" self --sign --in "$stage/build/eboot.elf" --out "$app/eboot.bin" --magic 0x1D3D154F
cp "$tri/runtime/libc.prx" "$app/sce_module/libc.prx"
# The settings overlay's and FPS counter's fonts (DejaVu: free licence).
mkdir -p "$app/fonts"
for f in DejaVuSans-Bold.ttf DejaVuSerif-Bold.ttf; do
    cp "/usr/share/fonts/truetype/dejavu/$f" "$app/fonts/$f"
done
cp /usr/share/doc/fonts-dejavu-core/copyright "$app/fonts/LICENSE-DejaVu.txt" 2>/dev/null || true
cat > "$app/sce_sys/param.json" <<EOF
{
  "ageLevel": { "default": 0 },
  "applicationCategoryType": 0,
  "applicationDrmType": "free",
  "attribute": 0,
  "attribute2": 0,
  "attribute3": 0,
  "conceptId": "${title_id:4}",
  "contentBadgeType": 1,
  "contentId": "UP9000-${title_id}_00-GOLDENEYE0070000",
  "contentVersion": "01.000.000",
  "downloadDataSize": 256,
  "gameIntent": { "permittedIntents": [ { "intentType": "launchActivity" } ] },
  "localizedParameters": {
    "defaultLanguage": "en-US",
    "en-US": { "titleName": "GoldenEye 007: XBLA Remaster" }
  },
  "masterVersion": "01.00",
  "pubtools": { "creationDate": "2026-12-10 00:00:00", "loudnessSnd0": "-28.00", "toolVersion": "2.00" },
  "requiredSystemSoftwareVersion": "0x0000000000000000",
  "sdkVersion": "0x0000000000000000",
  "titleId": "${title_id}",
  "versionFileUri": ""
}
EOF
# Home-screen art: bring your own cover (ps5/art/local/cover.png or .jpg, which
# git ignores), else the plain default. make_art.py fits it into each size.
cover=$port/art/default-cover.png
for c in "$port"/art/local/cover.{png,jpg,jpeg}; do [[ -f $c ]] && { cover=$c; break; }; done
python3 -I "$port/art/make_art.py" "$cover" "$app/sce_sys"
if [[ -n $game ]]; then
    [[ -f $game/default.xex ]] || { echo "$game has no default.xex" >&2; exit 2; }
    echo "==> [package] game files from $game -> assets/"
    cp -a "$game/." "$app/assets/"
fi
"$tool" self --inspect --file "$app/eboot.bin" | tail -3
echo "==> $app ($(stat -c %s "$app/eboot.bin") bytes eboot.bin)"
