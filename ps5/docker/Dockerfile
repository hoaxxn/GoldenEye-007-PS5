# GoldenEye 007 PS5 - build machine: Ubuntu 24.04 x86-64 with everything
# ps5/tools/build_ps5.sh needs (the PS5 toolchain, ReXGlue, packaging).
# Used by ps5/tools/docker_build.sh; on Apple Silicon Docker runs it with Rosetta.
#
#   base:    the tools only; build_ps5.sh builds the toolchain and SDK itself.
#   release: also the PS5 toolchain, the patched ReXGlue SDK and its codegen
#            tool, ready in /opt/ge-ps5: what the published builder image is
#            (.github/workflows/builder-image.yml). No game files in either:
#            the build context is only patches/rexglue-ps5.patch (.dockerignore).
FROM ubuntu:24.04 AS base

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
        wget bzip2 zip p7zip-full lz4 jq bc time procps patchelf squashfs-tools gnupg git-lfs clang-format clang-tidy \
        autoconf automake libtool python3-dev python3-venv locales tzdata \
        libssl-dev zlib1g-dev libzstd-dev liblz4-dev libffi-dev libopus-dev libvulkan-dev \
    && rm -rf /var/lib/apt/lists/* \
    && pip3 install --no-cache-dir --break-system-packages 'meson>=1.4,<2'

# Vulkan headers 1.4 (Ubuntu's libvulkan-dev is too old for the PS5 RADV build).
RUN git clone -q --depth 1 --branch v1.4.328 https://github.com/KhronosGroup/Vulkan-Headers.git /tmp/vk \
    && cp -r /tmp/vk/include/vulkan /tmp/vk/include/vk_video /usr/local/include/ && rm -rf /tmp/vk

# A normal user (Ubuntu 24.04's "ubuntu", UID 1000, renamed).
RUN usermod -l builder -d /home/builder -m ubuntu && groupmod -n builder ubuntu \
    && echo 'builder ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/builder
USER builder
WORKDIR /home/builder

FROM base AS release
ARG TRI_COMMIT=d54d9ad
ARG SDK_COMMIT=083cf08
RUN sudo mkdir -p /opt/ge-ps5 && sudo chown builder: /opt/ge-ps5

# Nazky's ps5-plume-triangle (the PS5 toolchain), built, then without its
# sources and build leftovers: the GE build needs build/, tooling/, vendor/,
# runtime/, tools/ and .deps/native.
RUN git clone -q https://github.com/Nazky/ps5-plume-triangle /opt/ge-ps5/tri \
 && cd /opt/ge-ps5/tri && git checkout -q "$TRI_COMMIT" \
 && git submodule update -q --init --recursive \
 && bash tools/build.sh \
 && rm -rf .git .deps/src .deps/work .deps/pacbrew dist pkg

# elripalda's ReXGlue PS5 runtime with this port's patch, and the host codegen
# tool (rexglue) built from it.
COPY --chown=builder:builder patches/rexglue-ps5.patch /opt/ge-ps5/rexglue-ps5.patch
RUN git clone -q -b rexglue-ps5 https://github.com/elripalda/svr2011-ps5.git /opt/ge-ps5/rexglue-ps5 \
 && cd /opt/ge-ps5/rexglue-ps5 && git checkout -q "$SDK_COMMIT" \
 && git submodule update -q --init --depth 1 --jobs 4 \
 && git apply /opt/ge-ps5/rexglue-ps5.patch \
 && touch ".ge-patch-$(sha256sum /opt/ge-ps5/rexglue-ps5.patch | cut -c1-16)" \
 && cmake --preset linux-amd64 -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
      -DREXGLUE_BUILD_TESTS=OFF > /dev/null \
 && cmake --build out/build/linux-amd64 --config Release --target rexglue -j"$(nproc)" > /dev/null \
 && rm -rf out/build \
 && test -x out/linux-amd64/Release/rexglue

ENV PS5_TRIANGLE=/opt/ge-ps5/tri GE_SDK_DIR=/opt/ge-ps5/rexglue-ps5
