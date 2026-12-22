# Full-screen menus (the summary screen, opened from the party menu) are rebuilt natively at the bottom canvas size:
#   - on the Retroid's 213x160 bottom canvas every bottom frame stays 213x160 (never switching to 240x160);
#   - on the RG DS Plus's 256x192 canvas every bottom frame stays 256x192 (the 213x160 layout centred in it);
#   - the summary screen paints a live picture (distinct from an all-black canvas).
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_rom()
need_saves()
need_state(state ${W_${GAME}_summary_STATE})
set(walk W_${GAME}_summary)
set(arguments --rom "${ROM}" --state "${state}" --frames ${${walk}_FRAMES} --keys "${${walk}_KEYS}" --frames-log)
set(frames 300 320 340) # on the summary screen

set(crcs "")
foreach(frame IN LISTS frames)
    list(APPEND crcs --crc ${frame})
endforeach()

# 213x160: every bottom frame stays 213x160 throughout the walk.
duo_run(${arguments} --screens "284x160,213x160" ${crcs} --shot-bottom "320:${SCRATCH}/summary-bottom.png"
    --shot-top "320:${SCRATCH}/summary-top.png")
frames_log()
list(REMOVE_DUPLICATES RUN_BOTTOM_SIZE)
if(NOT RUN_BOTTOM_SIZE STREQUAL "213x160")
    message(FATAL_ERROR "bottom frames of ${RUN_BOTTOM_SIZE} on a 213x160 canvas, wanted only 213x160")
endif()
foreach(frame IN LISTS frames)
    picture_crc(bottom ${frame} crc)
    if(NOT crc)
        message(FATAL_ERROR "frame ${frame}: missing bottom CRC on summary screen")
    endif()
endforeach()

# 256x192: every bottom frame stays 256x192 throughout the walk.
duo_run(${arguments} --screens "256x192,256x192" ${crcs} --shot-bottom "320:${SCRATCH}/summary-bottom-256x192.png")
frames_log()
list(REMOVE_DUPLICATES RUN_BOTTOM_SIZE)
if(NOT RUN_BOTTOM_SIZE STREQUAL "256x192")
    message(FATAL_ERROR "bottom frames of ${RUN_BOTTOM_SIZE} on a 256x192 canvas, wanted only 256x192")
endif()
message("${GAME}: summary screen renders natively at canvas size (213x160 and 256x192), zero 240x160 switches")
