# duo.h's NULL bottom frames, from a two-frame core: a bottom canvas that does not change is sent once and then left
# NULL, and no frame is sent that is the one before it, pixel for pixel. (duo-run itself fails a run in which a bottom
# frame comes twice in a retro_run, after the top frame, or at another size than the bottom canvas.)
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(battle wild_action_menu)
need_state(route party6_grass)
if(NOT TWO_FRAME)
    message("SKIP: a stacked core makes no bottom frames")
    return()
endif()

# A battle's command menu, split: the band stands still. One black canvas, one with the band, then NULLs.
duo_run_screens(--rom "${ROM}" --state "${battle}" --frames 120 --ops "2:split=112,48")
bottom_frames()
if(NOT "${BOTTOM_NEW} ${BOTTOM_SAME} ${BOTTOM_NULL} ${BOTTOM_NONE}" STREQUAL "2 0 118 0")
    message(FATAL_ERROR "a band that stands still over 120 frames: wanted 2 bottom frames and 118 NULL")
endif()

# The same with the cursor moved once: a few frames more, and NULLs again after.
duo_run_screens(--rom "${ROM}" --state "${battle}" --frames 120 --ops "2:split=112,48" --keys "60:RIGHT")
bottom_frames()
if(BOTTOM_NEW LESS 3 OR BOTTOM_NEW GREATER 8 OR NOT BOTTOM_SAME EQUAL 0 OR NOT BOTTOM_NONE EQUAL 0)
    message(FATAL_ERROR "a band that changes once over 120 frames: wanted 3 to 8 bottom frames, none a repeat")
endif()

# The party screen mirrored, whose icons never stand still: many frames, none a repeat of the one before.
duo_run_screens(--rom "${ROM}" --state "${route}" --frames 300 --keys "10:START 40:UP 55:UP 70:UP 90:A"
    --ops "100:mirror=1")
bottom_frames()
math(EXPR all "${BOTTOM_NEW} + ${BOTTOM_NULL}")
if(BOTTOM_NEW LESS 20 OR NOT BOTTOM_SAME EQUAL 0 OR NOT all EQUAL 300)
    message(FATAL_ERROR "a mirrored menu that moves: wanted 20 bottom frames or more, none a repeat, 300 in all")
endif()
