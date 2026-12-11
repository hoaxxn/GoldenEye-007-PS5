#!/usr/bin/env bash
# GoldenEye 007 PS5 - the whole build in Docker, on Linux, macOS or Windows (WSL).
#
#   ps5/tools/docker_build.sh /path/to/your/30BA9271...
#
# Builds the image (ps5/docker/Dockerfile) once, then runs ps5/tools/build_ps5.sh
# in it. The toolchain and build files stay in the Docker volume "ge-ps5-work"
# (later builds take minutes); the app folder ends up in ps5/out/PPSA58410
# (with GE_FFPKG=1 also as one file, ps5/out/PPSA58410.ffpkg).
# Your package is mounted read-only and never changed.
set -euo pipefail

pkg=$(cd -- "$(dirname -- "${1:?your GoldenEye 007 XBLA package (30BA9271...)}")" && pwd)/$(basename -- "$1")
[[ -f $pkg ]] || { echo "no such file: $pkg" >&2; exit 2; }
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
image=ge-ps5-builder
title=${TITLE_ID:-PPSA58410}

docker build --platform linux/amd64 -t "$image" "$repo/ps5/docker"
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
