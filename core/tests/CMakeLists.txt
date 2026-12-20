# The tests of the built core: each is a CMake script that drives duo-run.
#
# They need files that are never in the repository, named by two environment variables read when a test runs:
#   GEN3_ROMS   the folder of the ROMs ("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba",
#               "Pokemon - Emerald Version (USA, Europe).gba")
#   GEN3_SAVES  the folder of the save fixtures (firered/route1_grass.sav, firered/*.ss, emerald/*.ss)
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
if(DUO_TEST_DRIVER)
    set(test_entry yes)
else()
    set(test_entry no)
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

duo_test(core_info info.cmake -DBOTTOM_REFRESH=${bottom_refresh} -DSET_SCREENS=${set_screens} -DTEST_ENTRY=${test_entry})
duo_test(firered_boot boot.cmake -DGAME=firered)
duo_test(emerald_boot boot.cmake -DGAME=emerald)
duo_test(firered_state_roundtrip state.cmake -DGAME=firered)
duo_test(emerald_state_roundtrip state.cmake -DGAME=emerald)
duo_test(firered_save_roundtrip save.cmake)
duo_test(firered_old_states old_states.cmake -DGAME=firered)
duo_test(emerald_old_states old_states.cmake -DGAME=emerald)

# ---- milestone 1: the picture paths and the two outputs. They need the test entry (tests/duo_test.h). ----

duo_test(battle_top_source battle_top_source.cmake
    "-DAPP=${PROJECT_SOURCE_DIR}/../app/src/main/cpp" "-DEMU=${PROJECT_SOURCE_DIR}/emu")

if(DUO_TEST_DRIVER)
    # picture_test(<name> <script> <game> [<canvases>]): on the canvases given, else on this target's.
    function(picture_test name script game)
        if(ARGN)
            set(canvases "${ARGN}")
        else()
            set(canvases "${screens}")
        endif()
        duo_test(${name} ${script} -DGAME=${game} "-DSCREENS=${canvases}" -DTWO_FRAME=${bottom_refresh})
    endfunction()

    foreach(game firered emerald)
        picture_test(${game}_plain picture_plain.cmake ${game})
        picture_test(${game}_split picture_split.cmake ${game})
        picture_test(${game}_battle_top picture_battle_top.cmake ${game})
        picture_test(${game}_mirror picture_mirror.cmake ${game})
        picture_test(${game}_hold picture_hold.cmake ${game})
        picture_test(${game}_bottom_frames bottom_frames.cmake ${game})
        picture_test(${game}_split_state_roundtrip picture_state.cmake ${game})
        duo_test(${game}_two_outputs picture_cross.cmake -DGAME=${game} "-DSCREENS=${screens}"
            "-DOTHER_RUN=${other}/duo-run${CMAKE_EXECUTABLE_SUFFIX}"
            "-DOTHER_CORE=${other}/duoboy_libretro${CMAKE_SHARED_LIBRARY_SUFFIX}")
        if(DUO_SCREENS STREQUAL "RUNTIME")
            # Canvases the desktop target does not have: the RG DS Plus's, narrower than the widened battle picture
            # and taller than the game's frame; and no bottom screen.
            picture_test(${game}_plain_256x192 picture_plain.cmake ${game} "256x192,256x192")
            picture_test(${game}_split_256x192 picture_split.cmake ${game} "256x192,256x192")
            picture_test(${game}_battle_top_256x192 picture_battle_top.cmake ${game} "256x192,256x192")
            picture_test(${game}_mirror_256x192 picture_mirror.cmake ${game} "256x192,256x192")
            duo_test(${game}_no_bottom picture_no_bottom.cmake -DGAME=${game})
        endif()
    endforeach()
endif()
