# GoldenEye 007 PS5 - CMake toolchain for a native PS5 homebrew build.
#
#   cmake -S ps5 -B ps5/out/ps5 -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/ps5-toolchain.cmake \
#     -DPS5_PAYLOAD_SDK=<ps5-payload-sdk> -DREXSDK_DIR=<merged rexglue-ps5 checkout>
#
# The PS5 payload SDK (mihawk-99's fork, as Nazky's ps5-plume-triangle
# bootstraps it) provides clang, the headers, libc++ and the system library
# stubs. The flags are the ones the other ReXGlue PS5 ports use (elripalda's
# SvR ports, TNA iMPACT! Reloaded).

if(NOT PS5_PAYLOAD_SDK)
  set(PS5_PAYLOAD_SDK "$ENV{PS5_PAYLOAD_SDK}")
endif()
if(NOT PS5_PAYLOAD_SDK OR NOT EXISTS "${PS5_PAYLOAD_SDK}/toolchain/prospero.cmake")
  message(FATAL_ERROR "Set PS5_PAYLOAD_SDK to the PS5 payload SDK root")
endif()
# try_compile projects need it too.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PS5_PAYLOAD_SDK)

include("${PS5_PAYLOAD_SDK}/toolchain/prospero.cmake")
set(CMAKE_VERBOSE_MAKEFILE OFF CACHE BOOL "" FORCE)

# Zen 2 (the PS5's CPU); emulated TLS (the PS5 ABI); libc++ needs
# -fexperimental-library for std::jthread / stop_token.
set(PS5_COMMON_FLAGS
  "-march=znver2 -femulated-tls -fno-stack-protector -fno-plt -fdenormal-fp-math=ieee -fvisibility-nodllstorageclass=default")
set(CMAKE_C_FLAGS_INIT "${PS5_COMMON_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${PS5_COMMON_FLAGS} -fexperimental-library -frtti -fexceptions")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fexperimental-library")

# The SDK's PS5 platform layer (display, DualSense, audio) instead of SDL's
# desktop backends.
set(REX_PS5 ON CACHE BOOL "" FORCE)
