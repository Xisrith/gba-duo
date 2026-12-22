# The canvases changing while a game runs (retro_duo_set_screens between two retro_run calls: the APK's second display
# going away, coming back, another size), from a two-frame core, with the frontend running:
#   - the bottom screen gone: from that frame the game is whole on the top (no split, no hold, no mirror) and no bottom
#     frame is made;
#   - back: the first bottom frame is a picture, never NULL; the frontend's painter starts afresh (black, then the
#     screen once its state has held two snapshots) and the split comes back through its gate (two loops);
#   - another size: the next bottom frame is the new size (duo-run fails any other), the top capped to the new canvas.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/walks.cmake")
need_rom()
need_saves()

# expect(<frames> <top> <bottom>): every frame of A-B (or F) with this top frame size and bottom frame kind ("any" for
# either).
function(expect range top bottom)
    if(range MATCHES "^([0-9]+)-([0-9]+)$")
        set(first ${CMAKE_MATCH_1})
        set(last ${CMAKE_MATCH_2})
    else()
        set(first ${range})
        set(last ${range})
    endif()
    foreach(frame RANGE ${first} ${last})
        run_at(RUN_TOP ${frame} got_top)
        run_at(RUN_BOTTOM ${frame} got_bottom)
        if(NOT top STREQUAL "any" AND NOT got_top STREQUAL top)
            message(FATAL_ERROR "${what}: frame ${frame} has a ${got_top} top frame, wanted ${top}")
        endif()
        if(NOT bottom STREQUAL "any" AND NOT got_bottom STREQUAL bottom)
            message(FATAL_ERROR "${what}: frame ${frame} has bottom ${got_bottom}, wanted ${bottom}")
        endif()
    endforeach()
endfunction()

# A battle's commands: split and widened; gone at 40, back at 80, 256x192 at 120.
set(what "a battle")
need_state(state wild_action_menu)
duo_run(--rom "${ROM}" --state "${state}" --frames 200 --keys "100:RIGHT" --frames-log --screens "284x160,213x160"
    --screens-at "40:284x160,0x0" --screens-at "80:284x160,213x160" --screens-at "120:256x192,256x192" --crc 150
    --shot-bottom "150:${SCRATCH}/battle-256x192.png")
frames_log()
expect(3-39 284x160 any)
expect(40-79 240x160 none)
expect(80 240x160 new)
expect(81 240x160 null)
expect(82 284x160 new)
expect(83-119 284x160 any)
expect(120 256x192 new)
expect(121 256x192 new)
expect(122-200 256x192 any)
picture_crc(bottom 150 crc)
if(crc_COLORS LESS 8)
    message(FATAL_ERROR "${what}: the 256x192 bottom canvas has ${crc_COLORS} colours")
endif()

# The Bag from a battle (native Bag on top, dimmed battle commands on bottom): the bottom screen gone with the Bag
# open, back once the battle's commands are up again.
set(what "the Bag from a battle")
need_state(state ${W_${GAME}_battle_bag_STATE})
duo_run(--rom "${ROM}" --state "${state}" --frames 330 --keys "${W_${GAME}_battle_bag_KEYS}" --frames-log
    --screens "284x160,213x160" --screens-at "150:284x160,0x0" --screens-at "280:284x160,213x160")
frames_log()
expect(3-45 284x160 any)
expect(80-149 284x160 any)
expect(150-279 240x160 none)
expect(280-281 240x160 any)
expect(282-330 284x160 any)
message("${GAME}: the canvases changed three times, cleanly")
