# GoldenEye 007 PS5 - build machine: Ubuntu 24.04 x86-64 with everything
# ps5/tools/build_ps5.sh needs (the PS5 toolchain, ReXGlue, packaging).
# Used by ps5/tools/docker_build.sh; on Apple Silicon Docker runs it with Rosetta.
FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential clang-20 lld-20 llvm-20 clang lld llvm cmake ninja-build pkg-config \
        git ca-certificates curl rsync unzip xz-utils zstd file sudo \
        python3 python3-pip python3-pil python3-mako python3-ply python3-yaml python3-markupsafe \
        glslang-tools bison flex ccache fonts-dejavu-core \
        libx11-xcb-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev \
        libxfixes-dev libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libxtst-dev \
        libxinerama-dev libxt-dev libdrm-dev libgbm-dev libpipewire-0.3-dev libusb-1.0-0-dev \
        libasound2-dev libpulse-dev libdbus-1-dev libudev-dev libgl-dev libegl-dev \
    && rm -rf /var/lib/apt/lists/* \
    && pip3 install --no-cache-dir --break-system-packages 'meson>=1.4,<2'

# A normal user (Ubuntu 24.04's "ubuntu", UID 1000, renamed).
RUN usermod -l builder -d /home/builder -m ubuntu && groupmod -n builder ubuntu \
    && echo 'builder ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/builder
USER builder
WORKDIR /home/builder
