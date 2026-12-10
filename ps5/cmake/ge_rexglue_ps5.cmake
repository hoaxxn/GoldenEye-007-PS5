# GoldenEye 007 PS5 - generated/rexglue.cmake for a cross build.
#
# The same as the codegen's generated/rexglue.cmake, but codegen is not part
# of the build: its tool would be a PS5 program here. Run codegen on the build
# machine first (ps5/tools/build_ps5.sh does), with the rexglue CLI of the
# merged PS5 SDK, then ps5_patch_generated.py.
#
# Expects GE_ROOT (the repository) and REXSDK_DIR.

set(GE_GENERATED_DIR "${GE_ROOT}/generated")

if(NOT REXSDK_DIR)
    message(FATAL_ERROR "Set REXSDK_DIR to the merged ReXGlue PS5 SDK (see ps5/README.md)")
endif()
add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
message(STATUS "Using ReXGlue SDK from source tree: ${REXSDK_DIR}")

if(NOT EXISTS "${GE_GENERATED_DIR}/sources.cmake")
    message(FATAL_ERROR "${GE_GENERATED_DIR}/sources.cmake not found: run codegen first")
endif()

set(REXGLUE_HOST_TARGET ge)

# Guest code: line tables only (symbolized crash reports, smaller objects).
set(REXGLUE_RECOMP_OPTIONS $<$<CXX_COMPILER_ID:Clang,AppleClang>:-gline-tables-only>)

# (sources.cmake names its files from its own folder: CMAKE_CURRENT_LIST_DIR)
include("${GE_GENERATED_DIR}/sources.cmake")
set(GE_RECOMP_SOURCES ${GENERATED_SOURCES})
list(LENGTH GE_RECOMP_SOURCES _ge_n)
message(STATUS "GoldenEye: ${_ge_n} generated sources")
set_source_files_properties(${GE_RECOMP_SOURCES} PROPERTIES COMPILE_OPTIONS "${REXGLUE_RECOMP_OPTIONS}")

# The recompiled game, as an object library, and the SDK settings on the app.
macro(ge_ps5_setup_target target_name)
    add_library(${target_name}_recomp OBJECT ${GE_RECOMP_SOURCES})
    target_include_directories(${target_name}_recomp PRIVATE
        "${GE_ROOT}" "${GE_ROOT}/src" "${GE_GENERATED_DIR}")
    target_link_libraries(${target_name}_recomp PRIVATE rex::runtime)
    rexglue_apply_target_settings(${target_name}_recomp)
    target_precompile_headers(${target_name}_recomp PRIVATE "${GE_GENERATED_DIR}/ge_pch.h")
    target_compile_options(${target_name}_recomp PRIVATE ${REXGLUE_RECOMP_OPTIONS})
    target_link_libraries(${target_name} PRIVATE ${target_name}_recomp)

    target_include_directories(${target_name} PRIVATE
        "${GE_ROOT}/src" "${GE_GENERATED_DIR}")
    target_link_libraries(${target_name} PRIVATE rex::runtime)
    rexglue_configure_target(${target_name} ${ARGN})
endmacro()
