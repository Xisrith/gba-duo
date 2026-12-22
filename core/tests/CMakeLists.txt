# The tests of the built core: each is a CMake script that drives duo-run. (The Gen III tests, which link core/gen3
# without the core, are at the end of this file.)
#
# They need files that are never in the repository, named by two environment variables read when a test runs:
#   GEN3_ROMS   the folder of the ROMs ("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba",
#               "Pokemon - Emerald Version (USA, Europe).gba")
#   GEN3_SAVES  the folder of the save fixtures (firered/route1_grass.sav, firered/*.ss, leafgreen/*.ss, emerald/*.ss)
# A test whose files are missing prints "SKIP: ..." and counts as skipped. Fixtures are copied before use; the tests
# write only under build/scratch/.

if(DUO_OUTPUT STREQUAL "STACKED")
    if(DUO_TOP_W GREATER DUO_BOTTOM_W)
        set(frame_w ${DUO_TOP_W})
    else()
        set(frame_w ${DUO_BOTTOM_W})
    endif()
    math(EXPR frame_h "${DUO_TOP_H} + ${DUO_BOTTOM_H}")
    set(bottom_refresh no)
else()
    set(frame_w 240)
    set(frame_h 160)
    set(bottom_refresh yes)
endif()
if(DUO_SCREENS STREQUAL "RUNTIME")
    set(set_screens yes)
    # What duo-run gives a core that takes its canvases at run time: the desktop target's, so that the two outputs
    # can be compared (picture_cross.cmake).
    set(screens "284x160,213x160")
else()
    set(set_screens no)
    set(screens "${DUO_TOP_W}x${DUO_TOP_H},${DUO_BOTTOM_W}x${DUO_BOTTOM_H}")
endif()
# The other desktop target's build, for picture_cross.cmake.
if(DUO_TARGET STREQUAL "desktop")
    set(other "${PROJECT_SOURCE_DIR}/build/desktop-two")
else()
    set(other "${PROJECT_SOURCE_DIR}/build/desktop")
endif()

# duo_test(<name> <script> [-D<variable>=<value>...])
function(duo_test name script)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
        "-DDUO_RUN=$<TARGET_FILE:duo-run>"
        "-DDUO_CORE=$<TARGET_FILE:duoboy_libretro>"
        "-DSCRATCH=${PROJECT_SOURCE_DIR}/build/scratch/tests-${DUO_TARGET}/${name}"
        "-DFRAME_SIZE=${frame_w}x${frame_h}"
        ${ARGN}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/${script}")
    set_tests_properties(${name} PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP:")
endfunction()

duo_test(core_info info.cmake -DBOTTOM_REFRESH=${bottom_refresh} -DSET_SCREENS=${set_screens})
duo_test(libretro_api libretro_api.cmake "-DSCREENS=${screens}" -DTWO_FRAME=${bottom_refresh})
duo_test(firered_boot boot.cmake -DGAME=firered)
duo_test(leafgreen_boot boot.cmake -DGAME=leafgreen)
duo_test(emerald_boot boot.cmake -DGAME=emerald)
duo_test(firered_state_roundtrip state.cmake -DGAME=firered)
duo_test(leafgreen_state_roundtrip state.cmake -DGAME=leafgreen)
duo_test(emerald_state_roundtrip state.cmake -DGAME=emerald)
duo_test(firered_save_roundtrip save.cmake)
duo_test(firered_old_states old_states.cmake -DGAME=firered)
duo_test(emerald_old_states old_states.cmake -DGAME=emerald)

# ---- milestone 3: the Gen III frontend inside retro_run ----
# Each walk of walks.cmake through a game's screens (walk.cmake), on this target's canvases; on a target that takes
# its canvases at run time, some of them also on the RG DS Plus's 256x192 canvases (the widened picture capped to 256,
# the 213x160 layouts centred).

include(walks.cmake)
foreach(game firered leafgreen emerald ruby sapphire advancewars)
    foreach(walk IN LISTS W_${game}_WALKS)
        duo_test(${game}_${walk} walk.cmake -DGAME=${game} -DWALK=${walk} "-DSCREENS=${screens}"
            -DTWO_FRAME=${bottom_refresh})
    endforeach()
endforeach()
if(DUO_SCREENS STREQUAL "RUNTIME")
    foreach(game firered leafgreen emerald)
        foreach(walk battle battle_bag bag party title)
            duo_test(${game}_${walk}_256x192 walk.cmake -DGAME=${game} -DWALK=${walk} "-DSCREENS=256x192,256x192"
                -DTWO_FRAME=${bottom_refresh})
        endforeach()
        foreach(walk battle title overworld_wide idle)
            duo_test(${game}_${walk}_240x180 walk.cmake -DGAME=${game} -DWALK=${walk} "-DSCREENS=240x180,240x180"
                -DTWO_FRAME=${bottom_refresh})
        endforeach()
    endforeach()
endif()

foreach(game firered leafgreen emerald)
    # The same walks on both desktop targets give the same stacked frame after every frame.
    duo_test(${game}_two_outputs two_outputs.cmake -DGAME=${game} "-DSCREENS=${screens}"
        "-DOTHER_RUN=${other}/duo-run${CMAKE_EXECUTABLE_SUFFIX}"
        "-DOTHER_CORE=${other}/duoboy_libretro${CMAKE_SHARED_LIBRARY_SUFFIX}")
    # A state round-trips with the frontend running and a split on.
    duo_test(${game}_split_state_roundtrip split_state.cmake -DGAME=${game} "-DSCREENS=${screens}")
    if(DUO_SCREENS STREQUAL "RUNTIME")
        # No bottom screen; the canvases changing while the game runs.
        duo_test(${game}_no_bottom no_bottom.cmake -DGAME=${game})
        duo_test(${game}_screens_change screens_change.cmake -DGAME=${game})
        # Full-screen menus (summary, etc.) render natively at the bottom canvas size — never switching to 240x160.
        duo_test(${game}_mirror_frames mirror_frames.cmake -DGAME=${game})
    endif()
endforeach()

# The bottom canvas against the verified painters (gen3/CrossCheckTest.c), on this target's canvases, and on 240x180
# and 256x192 where the target takes its canvases at run time.
duo_test(cross_check cross_check.cmake "-DSCREENS=${screens}" "-DGEN3_TESTS=$<TARGET_FILE:gen3-tests>")
if(DUO_SCREENS STREQUAL "RUNTIME")
    duo_test(cross_check_240x180 cross_check.cmake "-DSCREENS=240x180,240x180" "-DGEN3_TESTS=$<TARGET_FILE:gen3-tests>")
    duo_test(cross_check_256x192 cross_check.cmake "-DSCREENS=256x192,256x192" "-DGEN3_TESTS=$<TARGET_FILE:gen3-tests>")
endif()

# ---- milestone 2: the Gen III tests (gen3/, README.md) ----
# The Kotlin tests of the old app translated, one gen3/<Kotlin test class>.c each, linked straight to core/gen3 and
# core/gfx (duo_gen3): no emulator and no core in between. They read GEN3_ROMS, GEN3_CAPTURES and GEN3_REFERENCE
# (the pictures the Kotlin tests wrote) when they run; a test whose files are missing counts as skipped.

file(GLOB gen3_tests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gen3/*Test.c")
set(gen3_scratch "${PROJECT_SOURCE_DIR}/build/scratch/tests-${DUO_TARGET}/gen3")

# gen3_program(<name> <source>...): a program beside duo-run, with the tests' header and the shared PNG writer.
function(gen3_program name)
    add_executable(${name} ${ARGN} "${PROJECT_SOURCE_DIR}/tools/common/png.c")
    set_target_properties(${name} PROPERTIES
        C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
    target_compile_options(${name} PRIVATE -Wall -Wextra)
    target_compile_definitions(${name} PRIVATE "T_SCRATCH=\"${gen3_scratch}\"")
    target_include_directories(${name} PRIVATE gen3 "${PROJECT_SOURCE_DIR}/tools/common")
    target_link_libraries(${name} PRIVATE duo_gen3)
    if(MINGW)
        target_link_options(${name} PRIVATE -static)
    endif()
endfunction()

gen3_program(gen3-tests gen3/runner.c ${gen3_tests})
gen3_program(gen3-selftest gen3/runner.c gen3/selftest/SelfTest.c)
gen3_program(gen3-selftest-fixture gen3/selftest/fixture.c)

# One CTest test a class: gen3_<class> runs "<class>.*". 77: every test of the class was skipped.
foreach(source ${gen3_tests})
    get_filename_component(class "${source}" NAME_WE)
    add_test(NAME gen3_${class} COMMAND gen3-tests "${class}.*")
    set_tests_properties(gen3_${class} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

# The reference folder is whole (every file of its manifest there, its size and CRC32 right), and every reference
# file under a prefix listed in gen3/coverage.txt was compared by a test.
add_test(NAME gen3_reference COMMAND gen3-tests --verify-reference)
add_test(NAME gen3_coverage COMMAND gen3-tests --quiet --coverage "${CMAKE_CURRENT_SOURCE_DIR}/gen3/coverage.txt")
# The runner itself: it passes what is right and fails what is wrong (on made-up files), and it reads this
# machine's ROMs and captures.
add_test(NAME gen3_selftest COMMAND ${CMAKE_COMMAND}
    "-DSELFTEST=$<TARGET_FILE:gen3-selftest>"
    "-DFIXTURE=$<TARGET_FILE:gen3-selftest-fixture>"
    "-DSCRATCH=${gen3_scratch}-selftest"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/gen3/selftest.cmake")
add_test(NAME gen3_selftest_real_files COMMAND gen3-selftest --scratch "${gen3_scratch}-selftest-real" "SelfTest.theReal*")
set_tests_properties(gen3_reference gen3_coverage gen3_selftest_real_files PROPERTIES SKIP_RETURN_CODE 77)
