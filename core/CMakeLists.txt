cmake_minimum_required(VERSION 3.22.1)
project(duoboy VERSION 0.1.0 LANGUAGES C)

# ---- the target (spec 6.2): targets/<name>.cmake sets what the compiler then fixes in the code ----

set(DUO_TARGET "" CACHE STRING "The target to build: a file name in targets/, without .cmake")
if(DUO_TARGET STREQUAL "" OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/targets/${DUO_TARGET}.cmake")
    message(FATAL_ERROR "Set DUO_TARGET to a target in core/targets (desktop, desktop-two, android): -DDUO_TARGET=desktop")
endif()
include("targets/${DUO_TARGET}.cmake")

set(DUO_DEFINITIONS
    DUO_OUTPUT=DUO_OUTPUT_${DUO_OUTPUT}
    DUO_SCREENS=DUO_SCREENS_${DUO_SCREENS}
    DUO_BATTLE_WIDE=${DUO_BATTLE_WIDE}
    DUO_VERSION="${PROJECT_VERSION}")
if(DUO_SCREENS STREQUAL "FIXED")
    list(APPEND DUO_DEFINITIONS
        DUO_TOP_W=${DUO_TOP_W} DUO_TOP_H=${DUO_TOP_H}
        DUO_BOTTOM_W=${DUO_BOTTOM_W} DUO_BOTTOM_H=${DUO_BOTTOM_H})
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---- mGBA 0.10.5, static, GBA core only, no frontends and no optional dependencies ----
# The old app's option set, with the Game Boy core off.

get_filename_component(MGBA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../engine/mgba" ABSOLUTE)
if(NOT EXISTS "${MGBA_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "mGBA source missing at ${MGBA_DIR} (git submodule update --init engine/mgba)")
endif()

set(BUILD_STATIC        ON  CACHE BOOL "" FORCE)
set(BUILD_SHARED        OFF CACHE BOOL "" FORCE)
set(DISABLE_FRONTENDS   ON  CACHE BOOL "" FORCE)
set(DISABLE_DEPS        ON  CACHE BOOL "" FORCE)
set(SKIP_LIBRARY        OFF CACHE BOOL "" FORCE)
set(BUILD_GL            OFF CACHE BOOL "" FORCE)
set(BUILD_GLES2         OFF CACHE BOOL "" FORCE)
set(BUILD_GLES3         OFF CACHE BOOL "" FORCE)
set(BUILD_PERF          OFF CACHE BOOL "" FORCE)
set(BUILD_TEST          OFF CACHE BOOL "" FORCE)
set(BUILD_SUITE         OFF CACHE BOOL "" FORCE)
set(BUILD_LIBRETRO      OFF CACHE BOOL "" FORCE)
set(BUILD_PYTHON        OFF CACHE BOOL "" FORCE)
set(USE_DEBUGGERS       OFF CACHE BOOL "" FORCE)
set(USE_GDB_STUB        OFF CACHE BOOL "" FORCE)
set(USE_EDITLINE        OFF CACHE BOOL "" FORCE)
set(USE_FFMPEG          OFF CACHE BOOL "" FORCE)
set(USE_DISCORD_RPC     OFF CACHE BOOL "" FORCE)
set(USE_LZMA            OFF CACHE BOOL "" FORCE)
set(USE_LUA             OFF CACHE BOOL "" FORCE)
set(USE_ELF             OFF CACHE BOOL "" FORCE)
set(USE_SQLITE3         OFF CACHE BOOL "" FORCE)
set(USE_LIBZIP          OFF CACHE BOOL "" FORCE)
set(USE_MINIZIP         OFF CACHE BOOL "" FORCE)
set(USE_PNG             OFF CACHE BOOL "" FORCE)
set(USE_ZLIB            OFF CACHE BOOL "" FORCE)
set(M_CORE_GBA          ON  CACHE BOOL "" FORCE)
set(M_CORE_GB           OFF CACHE BOOL "" FORCE)
set(BUILD_LTO           OFF CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL    ON  CACHE BOOL "" FORCE)

# mGBA asks for CMake 3.1, which CMake 4 refuses without this.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# mGBA installs with paths that newer CMake warns about; nothing here installs.
set(CMAKE_POLICY_DEFAULT_CMP0177 NEW)

# ELF targets: every function in its own section, so the linker drops what the core never calls, and no symbol
# visible outside the core but the retro_* entry points. Not on Windows: a DLL exports only what is marked for
# export already, the linker drops next to nothing there, and -fdata-sections turns zeroed buffers into file bytes.
if(WIN32)
    set(DUO_SECTION_FLAGS "")
    set(DUO_SECTION_LINK_FLAGS "")
else()
    set(DUO_SECTION_FLAGS -ffunction-sections -fdata-sections -fvisibility=hidden)
    set(DUO_SECTION_LINK_FLAGS -Wl,--gc-sections)
endif()

# engine/ is not ours to patch: its warnings are switched off here, for its folder only.
set(DUO_OWN_C_FLAGS "${CMAKE_C_FLAGS}")
string(REPLACE ";" " " DUO_MGBA_C_FLAGS "${DUO_SECTION_FLAGS};-w")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${DUO_MGBA_C_FLAGS}")
add_subdirectory("${MGBA_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/mgba" EXCLUDE_FROM_ALL)
set(CMAKE_C_FLAGS "${DUO_OWN_C_FLAGS}")

# mGBA's headers lay out their structs by the definitions mGBA itself was compiled with.
get_directory_property(MGBA_DIRECTORY_DEFINITIONS DIRECTORY "${MGBA_DIR}" COMPILE_DEFINITIONS)
get_target_property(MGBA_TARGET_DEFINITIONS mgba COMPILE_DEFINITIONS)

# ---- the core ----

add_library(duoboy_libretro SHARED
    emu/emu.c
    emu/picture.c
    libretro/frontend_run.c
    libretro/libretro.c)
if(DUO_BATTLE_WIDE)
    # Kept from the old app as it was (its cpp/battle_top.c): its own style, its own comments.
    target_sources(duoboy_libretro PRIVATE emu/battle_top.c emu/overworld_top.c)
endif()
set_target_properties(duoboy_libretro PROPERTIES
    PREFIX ""
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
target_compile_options(duoboy_libretro PRIVATE -Wall -Wextra ${DUO_SECTION_FLAGS})
target_link_options(duoboy_libretro PRIVATE ${DUO_SECTION_LINK_FLAGS})
target_compile_definitions(duoboy_libretro PRIVATE
    ${DUO_DEFINITIONS}
    ${MGBA_DIRECTORY_DEFINITIONS}
    ${MGBA_TARGET_DEFINITIONS})
target_include_directories(duoboy_libretro PRIVATE include targets emu)
# libretro.h is mGBA's copy. SYSTEM: no warnings from engine/ headers.
target_include_directories(duoboy_libretro SYSTEM PRIVATE
    "${MGBA_DIR}/include"
    "${MGBA_DIR}/src/platform/libretro"
    "${CMAKE_CURRENT_BINARY_DIR}/mgba/include")
# The Gen III frontend (below), and its include path (gen3, gfx, emu).
target_link_libraries(duoboy_libretro PRIVATE duo_gen3 mgba)
if(NOT WIN32)
    target_link_libraries(duoboy_libretro PRIVATE m)
endif()
if(MINGW)
    # No MinGW runtime DLLs: the core loads from any frontend without PATH set up.
    target_link_options(duoboy_libretro PRIVATE -static)
endif()

# ---- the Gen III frontend (spec 7): core/gen3 and core/gfx, the old app's Kotlin translated file by file ----
# A library of its own, so that the tests (tests/gen3) link the very objects the core does, without the emulator.
# A translated file is added to this list (core/gen3/README.md). It also takes the files of core/emu that the
# frontend uses and that include no mGBA (SplitGate.c): emu/ is on its include path for their headers. It is linked into
# duoboy_libretro for every target (milestone 3, step F); libretro/frontend_run.c is the seam between the two.

set(DUO_GEN3_SOURCES
    # step A
    gen3/Gen3Game.c
    gen3/Gen3Assets.c
    gen3/Lz77.c
    gen3/Gen3Text.c
    gen3/Gen3Menus.c
    emu/SplitGate.c
    gfx/ScreenProfile.c
    gfx/BottomFit.c
    gfx/ScreenFit.c
    gen3/TopScreenController.c
    # step B
    gen3/Gen3BattleLayout.c
    gen3/Gen3Battle.c
    gen3/BattleBand.c
    gen3/BattleButtons.c
    gen3/BattleScreen.c
    # step C
    gen3/popup/GameWindows.c
    gen3/popup/PopupLayout.c
    gen3/popup/PopupParents.c
    gen3/popup/Popups.c
    gen3/popup/Reflow.c
    # step D
    gen3/bag/BagRelease.c
    gen3/bag/BagReader.c
    gen3/bag/BagShowing.c
    gen3/bag/BagArt.c
    gen3/bag/BagScreen.c
    gen3/bag/BagPanel.c
    gfx/Canvas.c
    gen3/MenuFade.c
    # step E
    gen3/party/PartyRelease.c
    gen3/party/PartyArt.c
    gen3/party/PartyState.c
    gen3/party/PartyScreenBuilder.c
    gen3/party/PartyScreen.c
    # rebuilt full-screen menus (213x160 bottom screens)
    gen3/menu/MenuLayers.c
    gen3/menu/HelpScreen.c
    gen3/menu/CaseScreen.c
    gen3/menu/SummaryScreen.c
    # step F (Gen3Frontend.c and Snapshot.c started in steps A and B)
    gen3/Snapshot.c
    gen3/Gen3Native.c
    gen3/BattleTransition.c
    gen3/Gen3Bottom.c
    gen3/Gen3Frontend.c
    gen3/Frontends.c
    gen3/plain/PlainFrontend.c
    )
add_library(duo_gen3 STATIC ${DUO_GEN3_SOURCES})
set_target_properties(duo_gen3 PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(duo_gen3 PRIVATE -Wall -Wextra ${DUO_SECTION_FLAGS})
target_compile_definitions(duo_gen3 PRIVATE ${DUO_DEFINITIONS})
target_include_directories(duo_gen3 PUBLIC gen3 gfx emu)
if(NOT WIN32)
    target_link_libraries(duo_gen3 PUBLIC m)
endif()

# TEST BUILDS ONLY, never set by a preset: count the core's own malloc, calloc, realloc and free calls (not mGBA's)
# for duo-run (tools/alloc-count/alloc_count.h; core/README.md says how to build and read it).
option(DUO_COUNT_ALLOCATIONS "Count the core's own allocations (a test build)" OFF)
if(DUO_COUNT_ALLOCATIONS)
    set(alloc_count "${CMAKE_CURRENT_SOURCE_DIR}/tools/alloc-count")
    foreach(target duoboy_libretro duo_gen3)
        target_compile_options(${target} PRIVATE -include "${alloc_count}/alloc_count.h")
    endforeach()
    target_sources(duoboy_libretro PRIVATE "${alloc_count}/alloc_count.c")
endif()

# ---- duo-run and the tests: on the build machine only ----

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(duo-run tools/duo-run/duo_run.c tools/common/png.c)
    set_target_properties(duo-run PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_compile_options(duo-run PRIVATE -Wall -Wextra)
    target_include_directories(duo-run PRIVATE include tools/common)
    target_include_directories(duo-run SYSTEM PRIVATE "${MGBA_DIR}/src/platform/libretro")
    target_link_libraries(duo-run PRIVATE ${CMAKE_DL_LIBS})
    if(MINGW)
        target_link_options(duo-run PRIVATE -static)
    endif()
    add_dependencies(duo-run duoboy_libretro)

    enable_testing()
    add_subdirectory(tests)
endif()
