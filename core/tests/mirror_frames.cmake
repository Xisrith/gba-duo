# A full-screen menu the frontend mirrors (the summary screen, opened from the party menu), from a two-frame core
# (the coordinator's decision on mirrored menus):
#   - on the Retroid's 213x160 bottom canvas the bottom frame is the game's whole frame, 240x160, for the frontend to
#     scale: pixel for pixel the game's frame of that emulated frame, which a run without a bottom screen gives as its
#     top frame (the frontend only reads the game, so both runs emulate the same frames);
#   - every frame of another size than the one before is a picture, never NULL, both ways (213x160 to 240x160 and
#     back), and the party menu after the summary is 213x160 again;
#   - on the RG DS Plus's 256x192 canvas every bottom frame is the canvas, the mirrored frame whole and centred in it.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_rom()
need_saves()
need_state(state party6_grass)
set(walk W_${GAME}_summary)
set(arguments --rom "${ROM}" --state "${state}" --frames ${${walk}_FRAMES} --keys "${${walk}_KEYS}" --frames-log)
set(frames 300 320 340) # on the summary screen (FireRed's from 298, Emerald's from 281, to 343)

# The game's frame, from a run without a bottom screen: no frontend runs, the top frame is the whole frame.
set(crcs "")
foreach(frame IN LISTS frames)
    list(APPEND crcs --crc ${frame})
endforeach()
duo_run(${arguments} --screens "284x160,0x0" ${crcs})
foreach(frame IN LISTS frames)
    frame_crc(${frame} game_${frame})
endforeach()

# 213x160: the mirrored frame goes out whole.
duo_run(${arguments} --screens "284x160,213x160" ${crcs} --shot-bottom "320:${SCRATCH}/summary-bottom.png"
    --shot-top "320:${SCRATCH}/summary-top.png")
frames_log()
foreach(frame IN LISTS frames)
    run_at(RUN_BOTTOM_SIZE ${frame} size)
    if(NOT size STREQUAL "240x160")
        message(FATAL_ERROR "frame ${frame} on the summary screen: a ${size} bottom frame, wanted 240x160")
    endif()
    picture_crc(bottom ${frame} crc)
    expect_same("the 240x160 bottom frame after frame ${frame} and the game's frame" ${crc} ${game_${frame}})
endforeach()
run_at(RUN_BOTTOM_SIZE 360 size)
if(NOT size STREQUAL "213x160")
    message(FATAL_ERROR "frame 360, the party menu again: a ${size} bottom frame, wanted 213x160")
endif()
set(previous "")
set(switches 0)
list(LENGTH RUN_BOTTOM_SIZE count)
foreach(frame RANGE 1 ${count})
    run_at(RUN_BOTTOM_SIZE ${frame} size)
    run_at(RUN_BOTTOM ${frame} kind)
    if(previous AND NOT size STREQUAL previous)
        math(EXPR switches "${switches} + 1")
        if(NOT kind STREQUAL "new")
            message(FATAL_ERROR "frame ${frame}: the bottom frame switched from ${previous} to ${size} as ${kind}")
        endif()
    endif()
    set(previous "${size}")
endforeach()
if(switches LESS 2)
    message(FATAL_ERROR "${switches} switches of the bottom frame's size: the summary did not come and go")
endif()

# 256x192: canvas-sized frames, the mirrored frame whole in their middle.
set(rects "")
foreach(frame IN LISTS frames)
    want_rect(rects ${frame} bottom 8 16 240 160)
endforeach()
duo_run(${arguments} --screens "256x192,256x192" ${rects} --shot-bottom "320:${SCRATCH}/summary-bottom-256x192.png")
frames_log()
list(REMOVE_DUPLICATES RUN_BOTTOM_SIZE)
if(NOT RUN_BOTTOM_SIZE STREQUAL "256x192")
    message(FATAL_ERROR "bottom frames of ${RUN_BOTTOM_SIZE} on a 256x192 canvas")
endif()
foreach(frame IN LISTS frames)
    rect_crc(crc ${frame} bottom 8 16 240 160)
    expect_same("the middle 240x160 of the 256x192 bottom frame after frame ${frame} and the game's frame" ${crc}
        ${game_${frame}})
endforeach()
message("${GAME}: the mirrored frame whole (240x160 on 213x160, centred on 256x192), ${switches} switches, none NULL")
