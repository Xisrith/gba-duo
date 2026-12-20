# The bottom canvas of the running core against the verified painters (gen3/CrossCheckTest.c): for FireRed and Emerald,
# a battle's commands, the Bag's list, an item's menu and the toss quantity box, the party menu and a Pokémon's menu,
# and the idle party, each reached by a walk of walks.cmake. After the case's frame duo-run writes the game's memory
# (--snap) and the bottom canvas as the core gave it (a .pix), into SCRATCH/cross; then gen3-tests builds each screen
# from that memory with the painters' own calls and compares every pixel. Given SCREENS (the canvases: on 256x192 the
# 213x160 pictures are centred, so the placement is checked too) and GEN3_TESTS (gen3-tests).
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_screens()

set(cases 0)
foreach(GAME firered emerald)
    need_rom()
    need_saves()
    # walk case:frame...
    foreach(run "battle battle:10" "bag bag:140 bag_menu:240 bag_toss:300" "party party:150 party_menu:250"
                "idle idle:30")
        separate_arguments(run)
        list(POP_FRONT run WALK)
        set(walk "W_${GAME}_${WALK}")
        need_state(state ${${walk}_STATE})
        set(arguments --rom "${ROM}" --state "${state}" --frames ${${walk}_FRAMES})
        if(${walk}_KEYS)
            list(APPEND arguments --keys "${${walk}_KEYS}")
        endif()
        foreach(item IN LISTS run)
            string(REPLACE ":" ";" item "${item}")
            list(GET item 0 name)
            list(GET item 1 frame)
            list(APPEND arguments --snap "${frame}:${SCRATCH}/cross/${GAME}_${name}.snap"
                --shot-bottom "${frame}:${SCRATCH}/cross/${GAME}_${name}.pix"
                --shot-bottom "${frame}:${SCRATCH}/cross/${GAME}_${name}.png")
            math(EXPR cases "${cases} + 1")
        endforeach()
        file(MAKE_DIRECTORY "${SCRATCH}/cross")
        duo_run_screens(${arguments})
    endforeach()
endforeach()

execute_process(COMMAND "${CMAKE_COMMAND}" -E env "GEN3_CAPTURES=${SCRATCH}" "${GEN3_TESTS}" "CrossCheckTest.*"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
message("${output}${errors}")
if(NOT result EQUAL 0)
    message(FATAL_ERROR "gen3-tests CrossCheckTest.* failed (${result}): a bottom canvas is not the painters' picture")
endif()
string(REGEX MATCHALL "every pixel the painter's" checked "${output}")
list(LENGTH checked count)
if(NOT count EQUAL cases)
    message(FATAL_ERROR "${count} of ${cases} canvases compared")
endif()
message("${count} bottom canvases, every pixel the painters'")
