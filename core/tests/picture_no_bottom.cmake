# No bottom screen (spec 6.6): the game is whole on the top and nothing is cut, whatever the picture paths are asked
# for, and no bottom frame is made. Two ways to have none: retro_duo_set_screens with a 0x0 bottom canvas, and a
# frontend that sets no bottom callback. Compared with the same emulated frames of a run that asks for nothing.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_state(state wild_action_menu)

set(frames 10 30 50 60)
duo_run(--rom "${ROM}" --state "${state}" --frames 60 --crc 10 --crc 30 --crc 50)
foreach(frame IN LISTS frames)
    frame_crc(${frame} whole_${frame})
endforeach()

function(whole_on_top what)
    duo_run(--rom "${ROM}" --state "${state}" --frames 60 --crc 10 --crc 30 --crc 50
        --ops "2:battle=${LOOK} 2:split=112,48 20:mirror=1 40:hold=1" ${ARGN})
    foreach(frame IN LISTS frames)
        frame_crc(${frame} crc)
        expect_same("${what}: the frame ${frame} with a split, a mirror and a hold asked for, and the whole frame"
            ${crc} ${whole_${frame}})
        if(NOT OUTPUT MATCHES "bottom ${frame} none\n")
            message(FATAL_ERROR "${what}: a bottom canvas after frame ${frame}")
        endif()
    endforeach()
    bottom_frames()
    if(NOT "${BOTTOM_NEW} ${BOTTOM_NULL} ${BOTTOM_NONE}" STREQUAL "0 0 60")
        message(FATAL_ERROR "${what}: bottom frames without a bottom screen")
    endif()
endfunction()

whole_on_top("a 0x0 bottom canvas" --screens "284x160,0x0" --shot "60:${SCRATCH}/frame.png")
whole_on_top("no bottom callback" --screens "284x160,213x160" --no-bottom-frames)
