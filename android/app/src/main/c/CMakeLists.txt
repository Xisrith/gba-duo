# The native half of the duoboy APK: the core (core/, target android) as it is, and the libretro frontend around it.
cmake_minimum_required(VERSION 3.22.1)
project(duoboy_app LANGUAGES C)

get_filename_component(CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../core" ABSOLUTE)
set(DUO_TARGET android CACHE STRING "" FORCE)
add_subdirectory("${CORE_DIR}" core)
# Android installs and loads only files named lib*.so; the core's own name has no prefix.
set_target_properties(duoboy_libretro PROPERTIES PREFIX "lib")

option(DUOBOY_DEBUG_EXTRAS "The extras of scripted device tests (the debug build type)" OFF)

add_library(duoboy SHARED
    main.c
    video.c
    audio.c
    # The old app's rules for the two screens' scales and canvases, where a bottom picture goes, and when the top is
    # smoothed (spec 9).
    "${CORE_DIR}/gfx/ScreenProfile.c"
    "${CORE_DIR}/gfx/BottomFit.c"
    "${CORE_DIR}/gfx/ScreenFit.c")
set_target_properties(duoboy PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(duoboy PRIVATE -Wall -Wextra -fvisibility=hidden)
target_compile_definitions(duoboy PRIVATE _GNU_SOURCE DUOBOY_DEBUG_EXTRAS=$<BOOL:${DUOBOY_DEBUG_EXTRAS}>)
target_include_directories(duoboy PRIVATE "${CORE_DIR}/include" "${CORE_DIR}/gfx" "${CORE_DIR}/gen3")
# libretro.h is mGBA's copy, as in the core.
target_include_directories(duoboy SYSTEM PRIVATE "${CORE_DIR}/../engine/mgba/src/platform/libretro")
target_link_libraries(duoboy PRIVATE duoboy_libretro android log EGL GLESv2 aaudio m)
