# The two outputs against each other: the same script on this core and on the other desktop target's core must give
# the same stacked frame after every frame. The stacked core's standard frame is that frame; duo-run lays the
# two-frame core's top and bottom frames out the same way (the top frame centred on the top canvas, above the bottom
# canvas, each centred in the wider of the two). A bottom frame wrongly left NULL would show here too: duo-run keeps
# the last bottom frame that was not NULL.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(battle wild_action_menu)
need_state(intro wild_battle_intro)
need_state(route party6_grass)
if(NOT EXISTS "${OTHER_RUN}" OR NOT EXISTS "${OTHER_CORE}")
    message("SKIP: the other desktop target is not built (${OTHER_CORE})")
    return()
endif()

# Every "stacked <frame> <W>x<H> crc=<crc>" of a run with these arguments, from the core named by DUO_RUN and DUO_CORE.
function(stacked_frames variable)
    duo_run_screens(--crc-every 1 ${ARGN})
    string(REGEX MATCHALL "stacked [0-9]+ [0-9]+x[0-9]+ crc=[0-9A-F]+" frames "${OUTPUT}")
    set(${variable} "${frames}" PARENT_SCOPE)
endfunction()

function(same_on_both what count)
    stacked_frames(here ${ARGN})
    set(DUO_RUN "${OTHER_RUN}")
    set(DUO_CORE "${OTHER_CORE}")
    stacked_frames(there ${ARGN})
    list(LENGTH here frames)
    if(frames LESS ${count})
        message(FATAL_ERROR "${what}: ${frames} stacked frames printed, wanted ${count}")
    endif()
    if(NOT here STREQUAL there)
        message(FATAL_ERROR "${what}: the two outputs differ")
    endif()
    message("${what}: ${frames} stacked frames, the same from both cores")
endfunction()

same_on_both("a battle's intro, split and widened" 130
    --rom "${ROM}" --state "${intro}" --frames 130 --keys "100:A" --ops "2:battle=${LOOK} 2:split=112,48")
same_on_both("a battle's menu: split, kept, held, mirrored, whole again" 100
    --rom "${ROM}" --state "${battle}" --frames 100 --keys "30:RIGHT 55:DOWN 75:LEFT"
    --ops "2:split=112,48 10:keep 20:hold=1 40:hold=0 50:mirror=1 70:mirror=0 85:split=0")
same_on_both("the party screen, mirrored" 300
    --rom "${ROM}" --state "${route}" --frames 300 --keys "10:START 40:UP 55:UP 70:UP 90:A 220:DOWN"
    --ops "100:hold=1 101:mirror=1 250:mirror=0 251:hold=0")
