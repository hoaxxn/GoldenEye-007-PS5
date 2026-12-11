#!/usr/bin/env bash
# GoldenEye 007 PS5 - the whole build on a Linux x86-64 machine (Ubuntu 24.04,
# clang 20), from your own XBLA package to the app folder.
#
#   ps5/tools/build_ps5.sh <your package (30BA9271...)>
#
# Work folder: $GE_PS5_WORK (default ~/ge-ps5). Kept between builds:
#   tri/         Nazky's ps5-plume-triangle (the PS5 toolchain), built once
#   rexglue-ps5/ elripalda's runtime at 083cf08 + patches/rexglue-ps5.patch
#   ws/          a copy of this repository (codegen writes generated/ there)
#   game/        the files extracted from your package
# Output: ws/ps5/out/dist/<title id>/ (eboot.bin, sce_sys, sce_module, assets)
# and, with GE_FFPKG=1, the same as one file, ws/ps5/out/dist/<title id>.ffpkg.
set -euo pipefail

pkg=$(realpath "${1:?your GoldenEye 007 XBLA package (30BA9271...)}")
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
W=${GE_PS5_WORK:-$HOME/ge-ps5}
TITLE_ID=${TITLE_ID:-PPSA58410}
JOBS=${JOBS:-6}
SDK_COMMIT=083cf08
TRI_COMMIT=d54d9ad  # ps5-plume-triangle, the toolchain this port is tested with
tri=${PS5_TRIANGLE:-$W/tri}
sdk=${GE_SDK_DIR:-$W/rexglue-ps5}  # the builder image has it ready in /opt/ge-ps5
ws=$W/ws
game=$W/game
CC=${CC_HOST:-clang-20}
CXX=${CXX_HOST:-clang++-20}
step() { echo "=== $(date +%T) $*"; }
mkdir -p "$W"

# ---- the PS5 toolchain (once) ----
if [[ ! -f $tri/build/host/ps5-native-tool || ! -f $tri/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a ]]; then
  step "PS5 toolchain (ps5-plume-triangle, once)"
  if [[ ! -d $tri ]]; then
    git clone -q https://github.com/Nazky/ps5-plume-triangle "$tri"
    git -C "$tri" checkout -q "$TRI_COMMIT"
    git -C "$tri" submodule update -q --init --recursive
  fi
  (cd "$tri" && bash tools/build.sh)
fi
PS5_SDK=$tri/.deps/native/ps5-payload-sdk

# ---- the merged SDK (once, and again when the patch changes) ----
patch_sum=$(sha256sum "$repo/patches/rexglue-ps5.patch" | cut -c1-16)
if [[ ! -f $sdk/.ge-patch-$patch_sum ]]; then
  step "ReXGlue PS5 SDK: elripalda/svr2011-ps5 $SDK_COMMIT + patches/rexglue-ps5.patch"
  rm -rf "$sdk"
  git clone -q -b rexglue-ps5 https://github.com/elripalda/svr2011-ps5.git "$sdk"
  git -C "$sdk" checkout -q "$SDK_COMMIT"
  git -C "$sdk" submodule update --init --depth 1 --jobs 4
  git -C "$sdk" apply "$repo/patches/rexglue-ps5.patch"
  touch "$sdk/.ge-patch-$patch_sum"
fi

# ---- the host rexglue CLI (codegen) ----
rexglue=$sdk/out/linux-amd64/Release/rexglue
if [[ ! -x $rexglue ]]; then
  step "rexglue CLI (host)"
  (cd "$sdk" && cmake --preset linux-amd64 -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" \
     -DREXGLUE_BUILD_TESTS=OFF > "$W/host-configure.log" &&
   cmake --build out/build/linux-amd64 --config Release --target rexglue -j "$JOBS" > "$W/host-build.log")
fi

# ---- your game files ----
if [[ ! -f $game/default.xex ]]; then
  step "extracting $pkg"
  rm -rf "$game"
  python3 -I "$repo/tools/extract_stfs.py" "$pkg" "$game"
fi

# ---- workspace: the repository's files, generated/ kept ----
step "workspace"
mkdir -p "$ws"
rsync -a --delete --exclude .git --exclude /game --exclude /generated --exclude /out \
  --exclude /ps5/out --exclude /rexglue-sdk --exclude /thirdparty "$repo/" "$ws/"
ln -sfn "$game" "$ws/game"
mkdir -p "$ws/generated"
cp "$repo/generated/rexglue.cmake" "$ws/generated/rexglue.cmake"

# ---- codegen (again when its inputs change) ----
gen_key=$(cat "$ws/ge_manifest.toml" "$ws/ge_config.toml" "$ws"/native/*.toml "$rexglue" \
  "$game/default.xex" | sha256sum | cut -c1-16)
if [[ ! -f $ws/generated/.key-$gen_key ]]; then
  step "codegen"
  find "$ws/generated" -mindepth 1 ! -name rexglue.cmake -delete
  (cd "$ws" && "$rexglue" codegen ge_manifest.toml > "$W/codegen.log" 2>&1) ||
    { tail -40 "$W/codegen.log"; exit 1; }
  touch "$ws/generated/.key-$gen_key"
fi
python3 -I "$ws/ps5/tools/ps5_patch_generated.py" "$ws/generated"

# ---- the PS5 program ----
out=$ws/ps5/out/ps5
if [[ ! -f $out/build.ninja ]]; then
  step "configure (PS5)"
  cmake -S "$ws/ps5" -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ws/ps5/cmake/ps5-toolchain.cmake" -DPS5_PAYLOAD_SDK="$PS5_SDK" \
    -DREXSDK_DIR="$sdk" -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_FIDELITYFX=OFF \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > "$W/ps5-configure.log" 2>&1 ||
    { grep -A8 "CMake Error" "$W/ps5-configure.log" | head -40; exit 1; }
fi
step "build (PS5)"
if ! ninja -C "$out" -k 0 -j "$JOBS" ge > "$W/ps5-build.log" 2>&1; then
  grep -E " error:|FAILED:" "$W/ps5-build.log" | sort | uniq | head -60
  exit 1
fi
tail -1 "$W/ps5-build.log"

step "package"
PS5_PAYLOAD_SDK=$PS5_SDK bash "$ws/ps5/tools/ps5_package.sh" "$out" "$tri" "$TITLE_ID" "$game" \
  > "$W/package.log" 2>&1 || { tail -40 "$W/package.log"; exit 1; }
tail -2 "$W/package.log"

# ---- one file: <title id>.ffpkg, a UFS2 image of the app folder (ShadowMountPlus) ----
# Optional (GE_FFPKG=1): made with SvenGDK's UFS2Tool (BSD-2-Clause), fetched once and checked.
if [[ ${GE_FFPKG:-0} == 1 ]]; then
  ufs_ver=v4.1
  ufs_sum=5a0cd3f89a9a1255640f19e81eb213bcffbd274e14d4c402189aa3d18bd068af
  ufs=$W/ufs2tool-$ufs_ver/linux-x64-selfcontained/UFS2Tool
  if [[ ! -x $ufs ]]; then
    step "UFS2Tool $ufs_ver (once)"
    rm -rf "$W/ufs2tool-$ufs_ver" && mkdir -p "$W/ufs2tool-$ufs_ver"
    curl -fsSL -o "$W/ufs2tool-$ufs_ver/u.zip" \
      "https://github.com/SvenGDK/UFS2Tool/releases/download/$ufs_ver/linux-x64-selfcontained.zip"
    echo "$ufs_sum  $W/ufs2tool-$ufs_ver/u.zip" | sha256sum -c --quiet
    unzip -q "$W/ufs2tool-$ufs_ver/u.zip" -d "$W/ufs2tool-$ufs_ver" && chmod +x "$ufs"
  fi
  step "ffpkg"
  img=$ws/ps5/out/dist/$TITLE_ID.ffpkg
  rm -f "$img"
  "$ufs" newfs -O 2 -b 65536 -f 65536 -m 0 -S 4096 -i 262144 -D "$ws/ps5/out/dist/$TITLE_ID" "$img" \
    > "$W/ffpkg.log" 2>&1 || { tail -20 "$W/ffpkg.log"; exit 1; }
  "$ufs" fsck_ufs -nf "$img" | tee -a "$W/ffpkg.log" | grep -q "is clean" ||
    { tail -20 "$W/ffpkg.log"; echo "the .ffpkg image did not check clean" >&2; exit 1; }
  echo "==> $img ($(du -h "$img" | cut -f1))"
fi
step "done: $ws/ps5/out/dist/$TITLE_ID"
