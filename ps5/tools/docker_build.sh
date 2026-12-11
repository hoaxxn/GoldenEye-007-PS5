#!/usr/bin/env bash
# GoldenEye 007 PS5 - the whole build in Docker, on Linux, macOS or Windows (WSL).
#
#   ps5/tools/docker_build.sh /path/to/your/30BA9271...
#
# Uses the published builder image (the PS5 toolchain and the patched ReXGlue
# SDK, ready: no game files in it), made by .github/workflows/builder-image.yml
# from this repository. Its tag follows patches/rexglue-ps5.patch and
# ps5/docker/Dockerfile, so it always matches this checkout. If it can't be
# pulled, or with GE_LOCAL_IMAGE=1, the same image is built here instead
# (about an hour, once).
#
# Build files stay in the Docker volume "ge-ps5-work" (later builds take
# minutes); the app folder ends up in ps5/out/PPSA58410 (with GE_FFPKG=1 also
# as one file, ps5/out/PPSA58410.ffpkg). Your package is mounted read-only and
# never changed, and never goes into an image.
set -euo pipefail

pkg=$(cd -- "$(dirname -- "${1:?your GoldenEye 007 XBLA package (30BA9271...)}")" && pwd)/$(basename -- "$1")
[[ -f $pkg ]] || { echo "no such file: $pkg" >&2; exit 2; }
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
title=${TITLE_ID:-PPSA58410}

sha() { if command -v sha256sum >/dev/null; then sha256sum; else shasum -a 256; fi; }
key=$(cat "$repo/patches/rexglue-ps5.patch" "$repo/ps5/docker/Dockerfile" | sha | cut -c1-16)
remote=${GE_IMAGE_REPO:-ghcr.io/hoaxxn/goldeneye-007-ps5-builder}:sdk-$key
image=""
if [[ ${GE_LOCAL_IMAGE:-0} != 1 ]]; then
  echo "Builder image: $remote"
  if docker pull --platform linux/amd64 "$remote"; then
    image=$remote
  else
    echo "Could not pull it (not published for this version yet?): building it here instead." >&2
  fi
fi
if [[ -z $image ]]; then
  image=ge-ps5-builder:sdk-$key
  docker build --platform linux/amd64 --target release -t "$image" \
    -f "$repo/ps5/docker/Dockerfile" "$repo"
fi

mkdir -p "$repo/ps5/out"
docker run --rm --platform linux/amd64 \
  -v "$repo":/src:ro -v "$pkg":/package:ro -v ge-ps5-work:/home/builder/ge-ps5 \
  -v "$repo/ps5/out":/out \
  -e TITLE_ID="$title" -e GE_FFPKG="${GE_FFPKG:-0}" -e JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}" \
  "$image" bash -c '
    sudo chown builder: /home/builder/ge-ps5 /out
    bash /src/ps5/tools/build_ps5.sh /package
    d=$HOME/ge-ps5/ws/ps5/out/dist
    rm -rf "/out/$TITLE_ID" "/out/$TITLE_ID.ffpkg" && cp -a "$d/$TITLE_ID" /out/
    [[ ! -f $d/$TITLE_ID.ffpkg ]] || cp "$d/$TITLE_ID.ffpkg" /out/'
echo "==> $repo/ps5/out/$title: copy this folder to your PS5"
