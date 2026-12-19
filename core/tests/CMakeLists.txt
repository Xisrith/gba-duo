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
else()
    set(set_screens no)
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
duo_test(firered_boot boot.cmake -DGAME=firered)
duo_test(emerald_boot boot.cmake -DGAME=emerald)
duo_test(firered_state_roundtrip state.cmake -DGAME=firered)
duo_test(emerald_state_roundtrip state.cmake -DGAME=emerald)
duo_test(firered_save_roundtrip save.cmake)
duo_test(firered_old_states old_states.cmake -DGAME=firered)
duo_test(emerald_old_states old_states.cmake -DGAME=emerald)
