#!/usr/bin/env bash
# GoldenEye 007 for PS5 - build it from your own XBLA package, in one step.
#
#   ./build.sh                  uses the package you put in the xbla/ folder
#   ./build.sh /path/to/30BA9271...
#
# With Docker (any system) or, on Ubuntu 24.04 x86-64 with the tools of
# ps5/docker/Dockerfile installed, directly. The app folder ends up in
# ps5/out/PPSA58410; GE_FFPKG=1 also makes ps5/out/PPSA58410.ffpkg (one file
# that ShadowMountPlus mounts as it is).
set -euo pipefail
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)

pkg=${1:-}
if [[ -z $pkg ]]; then
  # The package in xbla/: the file starting with an Xbox 360 package header.
  for f in "$repo"/xbla/*; do
    [[ -f $f ]] || continue
    case $(head -c 4 "$f" 2>/dev/null) in LIVE|PIRS|"CON ") pkg=$f; break ;; esac
  done
  if [[ -z $pkg ]]; then
    cat >&2 <<'MSG'
No GoldenEye 007 XBLA package found.

Copy yours - the file 30BA9271... (about 740 MB) from your Xbox 360's
Content/0000000000000000/584108A9/000D0000/ folder - into the xbla/ folder
next to this script, or give its path:  ./build.sh /path/to/30BA9271...
MSG
    exit 2
  fi
fi
[[ -f $pkg ]] || { echo "no such file: $pkg" >&2; exit 2; }
echo "Package: $pkg"

if [[ $(uname -s) == Linux && $(uname -m) == x86_64 ]] && command -v clang-20 >/dev/null &&
   [[ ${GE_DOCKER:-0} != 1 ]]; then
  bash "$repo/ps5/tools/build_ps5.sh" "$pkg"
  d=${GE_PS5_WORK:-$HOME/ge-ps5}/ws/ps5/out/dist
  t=${TITLE_ID:-PPSA58410}
  mkdir -p "$repo/ps5/out" && rm -rf "$repo/ps5/out/$t" "$repo/ps5/out/$t.ffpkg"
  cp -a "$d/$t" "$repo/ps5/out/"
  [[ ! -f $d/$t.ffpkg ]] || cp "$d/$t.ffpkg" "$repo/ps5/out/"
  echo "==> $repo/ps5/out/$t: copy this folder to your PS5"
elif command -v docker >/dev/null; then
  bash "$repo/ps5/tools/docker_build.sh" "$pkg"
else
  echo "Needs Docker (or Ubuntu 24.04 x86-64 with clang-20, see ps5/docker/Dockerfile)." >&2
  exit 2
fi
