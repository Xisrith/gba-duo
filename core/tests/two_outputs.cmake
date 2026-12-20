# The two outputs against each other with the frontend running: walks of walks.cmake on this core and on the other
# desktop target's core must give the same stacked frame after every frame. The stacked core's standard frame is that
# frame; duo-run lays the two-frame core's top and bottom frames out the same way (the top frame centred on the top
# canvas, above the bottom canvas, each centred in the wider of the two). A bottom frame wrongly left NULL, or a top
# frame of another size, would show here: duo-run keeps the last bottom frame that was not NULL.
# While a menu is mirrored on a canvas smaller than 240x160 the builds differ by design: the two-frame core sends the
# game's whole 240x160 frame, the stacked core can only cut it to its canvas. duo-run lays that frame out cut the same
# way, so what is compared there is the canvas's middle 213 columns; the 27 columns only the two-frame core sends are
# checked against the game's frame by mirror_frames.cmake.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_rom()
need_saves()
need_screens()
if(NOT EXISTS "${OTHER_RUN}" OR NOT EXISTS "${OTHER_CORE}")
    message("SKIP: the other desktop target is not built (${OTHER_CORE})")
    return()
endif()

# Every "stacked <frame> <W>x<H> crc=<crc>" of a run with these arguments, from the core named by DUO_RUN and DUO_CORE.
function(stacked_frames variable)
    duo_run_screens(--crc-every 1 ${ARGN})
    string(REGEX MATCHALL "stacked [0-9]+ [0-9]+x[0-9]+ crc=[0-9A-F]+" frames "${OUTPUT}")
    list(REMOVE_DUPLICATES frames) # the last frame is printed twice
    set(${variable} "${frames}" PARENT_SCOPE)
endfunction()

foreach(WALK battle intro battle_bag battle_party bag party summary)
    set(walk "W_${GAME}_${WALK}")
    need_state(state ${${walk}_STATE})
    set(arguments --rom "${ROM}" --state "${state}" --frames ${${walk}_FRAMES})
    if(${walk}_KEYS)
        list(APPEND arguments --keys "${${walk}_KEYS}")
    endif()
    stacked_frames(here ${arguments})
    set(DUO_RUN_HERE "${DUO_RUN}")
    set(DUO_CORE_HERE "${DUO_CORE}")
    set(DUO_RUN "${OTHER_RUN}")
    set(DUO_CORE "${OTHER_CORE}")
    stacked_frames(there ${arguments})
    set(DUO_RUN "${DUO_RUN_HERE}")
    set(DUO_CORE "${DUO_CORE_HERE}")
    list(LENGTH here frames)
    if(NOT frames EQUAL ${${walk}_FRAMES})
        message(FATAL_ERROR "${WALK}: ${frames} stacked frames printed, wanted ${${walk}_FRAMES}")
    endif()
    if(NOT here STREQUAL there)
        message(FATAL_ERROR "${WALK}: the two outputs differ")
    endif()
    message("${WALK}: ${frames} stacked frames, the same from both cores")
endforeach()
