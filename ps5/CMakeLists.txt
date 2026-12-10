# GoldenEye 007 - PS5 port (ReXGlue on elripalda's PS5 runtime).
#
#   cmake -S ps5 -B ps5/out/ps5 -G Ninja -DCMAKE_BUILD_TYPE=Release \
#     -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5-toolchain.cmake \
#     -DPS5_PAYLOAD_SDK=<ps5-payload-sdk> \
#     -DREXSDK_DIR=<rexglue-ps5: elripalda's runtime + patches/rexglue-ps5.patch> \
#     -DREXGLUE_USE_VULKAN=ON
#   cmake --build ps5/out/ps5
#   ps5/tools/ps5_package.sh
#
# ps5/tools/build_ps5.sh does all of it (codegen included). The game code is
# the same as the PC port's (src/, generated/); the PS5 parts are here.
#
# Renderer: the classic one (the Xenos plugin, Vulkan on RADV). The PC port's
# native renderer needs Microsoft's shader compiler at run time; its menus and
# display code come from ge_native_stubs.cpp, as on macOS.
cmake_minimum_required(VERSION 3.25)

project(ge VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(GE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# The PS5: no profiler, and none of SDL's desktop backends (the runtime's PS5
# platform layer has the display, audio and the DualSense).
if(REX_PS5)
    set(REXGLUE_ENABLE_TRACY OFF CACHE BOOL "" FORCE)
    set(REXGLUE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    foreach(opt SDL_DBUS SDL_HIDAPI SDL_IBUS SDL_JACK SDL_KMSDRM SDL_LIBUDEV SDL_OFFSCREEN SDL_OSS
                SDL_SNDIO SDL_X11 SDL_WAYLAND SDL_OPENGL SDL_OPENGLES SDL_ALSA SDL_PULSEAUDIO
                SDL_PIPEWIRE SDL_VULKAN)
        set(${opt} OFF CACHE BOOL "" FORCE)
    endforeach()
    set(SDL_DUMMYVIDEO ON CACHE BOOL "" FORCE)
    set(SDL_DUMMYAUDIO ON CACHE BOOL "" FORCE)
endif()

include(cmake/ge_rexglue_ps5.cmake)

# FFmpeg (the XMA audio decoder) picks its config.h by OS, and knows no PS5
# (the toolchain says FreeBSD). Its own config.h is shadowed by one that takes
# the Linux x86-64 settings, less what the PS5's FreeBSD libc doesn't have.
set(_ff_cfg "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-ps5")
file(WRITE "${_ff_cfg}/config.h" "#pragma once
#include \"${REXSDK_DIR}/thirdparty/FFmpeg/config_linux_x86_64.h\"
#undef CONFIG_ICONV
#define CONFIG_ICONV 0
#undef HAVE_MALLOC_H
#define HAVE_MALLOC_H 0
#undef HAVE_SCHED_GETAFFINITY
#define HAVE_SCHED_GETAFFINITY 0
")
foreach(_ff libavutil libavcodec)
  if(TARGET ${_ff})
    target_include_directories(${_ff} BEFORE PRIVATE "${_ff_cfg}")
  endif()
endforeach()

# The game: the PC port's sources (unchanged) and the PS5 app class.
set(GE_SOURCES
    src/main.cpp
    ${GE_ROOT}/src/ge_hooks.cpp
    ${GE_ROOT}/src/ge_menu.cpp
    ${GE_ROOT}/src/ge_postfx.cpp
    ${GE_ROOT}/src/ge_username.cpp
    ${GE_ROOT}/src/ge_ce_patches.cpp
    ${GE_ROOT}/src/ge_native_menu.cpp
    ${GE_ROOT}/src/ge_portraits.cpp
    ${GE_ROOT}/src/ge_hit_fixes.cpp
    ${GE_ROOT}/src/ge_bullet_holes.cpp
    ${GE_ROOT}/src/ge_setup.cpp
    ${GE_ROOT}/src/ge_native_stubs.cpp
    src/ge_ps5_menu.cpp     # the settings overlay (Options + touchpad)
    src/ge_ps5_net_off.cpp  # instead of src/ge_lan_adapters_posix.cpp: networking off
)
add_executable(ge ${GE_SOURCES})

# VERSION and the player names, as the PC build generates them.
file(READ "${GE_ROOT}/VERSION" GE_VERSION)
string(STRIP "${GE_VERSION}" GE_VERSION)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated_include/ge_version_rc.h"
    CONTENT "// Generated from VERSION by ps5/CMakeLists.txt.\n#define GE_VERSION_STR \"${GE_VERSION}\"\n#define GE_VERSION_COMMA 0,0,0,0\n"
    @ONLY)
file(STRINGS "${GE_ROOT}/packaging/player-names.txt" _ge_player_names)
set(_ge_names_c "")
foreach(_name IN LISTS _ge_player_names)
    string(STRIP "${_name}" _name)
    string(LENGTH "${_name}" _len)
    if(_len GREATER 0 AND _len LESS 16 AND NOT _name MATCHES "[\"\\\\]")
        string(APPEND _ge_names_c "    \"${_name}\",\n")
    endif()
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated_include/ge_player_names.h"
    CONTENT "// Generated from packaging/player-names.txt by ps5/CMakeLists.txt.\nstatic const char* const kGePlayerNames[] = {\n${_ge_names_c}};\n"
    @ONLY)
target_include_directories(ge PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated_include")

ge_ps5_setup_target(ge GPU_PLUGINS xenos)

if(TARGET imgui)
    # SDK source tree: ImGui (built into the runtime) is not on the public
    # include path the way the installed SDK bundles it.
    target_include_directories(ge PRIVATE $<TARGET_PROPERTY:imgui,INTERFACE_INCLUDE_DIRECTORIES>
                                          ${REXSDK_DIR}/thirdparty/stb)
endif()

# Float results identical to the guest (no fused multiply-add), as on PC.
target_compile_options(ge PRIVATE -ffp-contract=off)
target_compile_definitions(ge PRIVATE GE_PS5_VERSION="${PROJECT_VERSION}")
