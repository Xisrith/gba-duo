# No bottom screen (spec 6.2, 6.6), from a two-frame core: no frontend runs, the game is whole on the top and nothing
# is cut, held or mirrored, and no bottom frame is made. Two ways to have none: retro_duo_set_screens with a 0x0 bottom
# canvas, and a frontend that sets no bottom callback; both give the same top frames. Walked through a battle (which
# would be split and widened) and the Bag from the overworld (which would hold the top and mirror the Bag).
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_rom()
need_saves()

foreach(WALK battle bag)
    set(walk "W_${GAME}_${WALK}")
    need_state(state ${${walk}_STATE})
    set(arguments --rom "${ROM}" --state "${state}" --frames ${${walk}_FRAMES} --frames-log
        --crc-every 10 --keys "${${walk}_KEYS}")
    set(run 0)
    foreach(way "--screens;284x160,0x0" "--screens;284x160,213x160;--no-bottom-frames")
        duo_run(${arguments} ${way})
        frames_log()
        foreach(frame RANGE 1 ${${walk}_FRAMES})
            run_at(RUN_TOP ${frame} top)
            run_at(RUN_BOTTOM ${frame} bottom)
            if(NOT top STREQUAL "240x160" OR NOT bottom STREQUAL "none")
                message(FATAL_ERROR "${WALK} (${way}): frame ${frame} has a ${top} top frame and bottom ${bottom}")
            endif()
        endforeach()
        bottom_frames()
        if(NOT "${BOTTOM_NEW} ${BOTTOM_NULL}" STREQUAL "0 0")
            message(FATAL_ERROR "${WALK} (${way}): bottom frames without a bottom screen")
        endif()
        string(REGEX MATCHALL "\nframe [0-9]+ 240x160 crc=[0-9A-F]+" frames "${OUTPUT}")
        math(EXPR run "${run} + 1")
        set(frames_${run} "${frames}")
    endforeach()
    if(NOT frames_1 STREQUAL frames_2)
        message(FATAL_ERROR "${WALK}: a 0x0 bottom canvas and no bottom callback give other top frames")
    endif()
endforeach()

# Not held: the Bag's own frame is on the top (with a bottom screen the top would keep the start menu).
duo_run(--rom "${ROM}" --state "${state}" --frames 140 --keys "${W_${GAME}_bag_KEYS}" --screens "284x160,0x0"
    --crc 70 --crc 140)
frame_crc(70 start_menu)
frame_crc(140 bag)
expect_different("the top before the Bag and with it" ${start_menu} ${bag})
message("${GAME}: whole on the top without a bottom screen, the same both ways")
