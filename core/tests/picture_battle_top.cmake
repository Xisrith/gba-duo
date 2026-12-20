# The widened battle picture (emu_set_battle_top, battle_top.c) with GAME's look, in a battle's command menu: the
# split picture is 284x160, or its middle columns on a narrower top canvas (spec 6.6). Compared with the same
# emulated frame of a run without a split:
#   - the scene is the frame's rows 0..111, but for the player's platform: battle_top.c draws it whole from the foe's
#     (swap_platform), inside the frame too, in the scene's rows from 88 and columns under 148. So rows 0..87 are
#     compared whole, and rows 88..111 from column 148 on;
#   - what lies around the scene is not black: the terrain is known by then;
#   - the bottom canvas shows the band.
# Then the battle's intro, where the background slides in and the grass wipes: pictures to look at.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(state wild_action_menu)
need_state(intro wild_battle_intro)

# The frame's rows where a whole frame lies on the top canvas.
math(EXPR low_x "${GAME_X} + 148")
math(EXPR low_y "${GAME_Y} + 88")
math(EXPR band_x "${GAME_X} + ${BAND_CUT}")
math(EXPR band_y "${GAME_Y} + 112")
set(whole_high top ${GAME_X} ${GAME_Y} 240 88)
set(whole_low top ${low_x} ${low_y} 92 24)
set(whole_player top ${GAME_X} ${low_y} 148 24)
set(whole_band top ${band_x} ${band_y} ${BAND_W} 48)
# The widened picture: WIDE_W x 160 from (WIDE_X, GAME_Y); the scene 12 rows down, where the game's frame has its
# columns; a margin of (WIDE_W - 240) / 2 columns each side, 12 rows of sky above and 36 of ground below.
math(EXPR scene_y "${GAME_Y} + 12")
math(EXPR scene_low_y "${scene_y} + 88")
math(EXPR ground_y "${scene_y} + 112")
math(EXPR margin "(${WIDE_W} - 240) / 2")
math(EXPR right_x "${GAME_X} + 240")
set(wide_high top ${GAME_X} ${scene_y} 240 88)
set(wide_low top ${low_x} ${scene_low_y} 92 24)
set(wide_player top ${GAME_X} ${scene_low_y} 148 24)
set(wide_sky top ${WIDE_X} ${GAME_Y} ${WIDE_W} 12)
set(wide_ground top ${WIDE_X} ${ground_y} ${WIDE_W} 36)
set(wide_left top ${WIDE_X} ${GAME_Y} ${margin} 160)
set(wide_right top ${right_x} ${GAME_Y} ${margin} 160)
math(EXPR bottom_y "(${BOTTOM_H} - 48) / 2")
set(wide_band bottom ${BAND_X} ${bottom_y} ${BAND_W} 48)

# Without a split.
set(rects "")
want_rect(rects 60 ${whole_high})
want_rect(rects 60 ${whole_low})
want_rect(rects 60 ${whole_player})
want_rect(rects 60 ${whole_band})
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 60 ${rects})
rect_crc(high 60 ${whole_high})
rect_crc(low 60 ${whole_low})
rect_crc(player 60 ${whole_player})
rect_crc(band 60 ${whole_band})

# Split and widened from frame 2.
set(rects "")
want_rect(rects 60 ${wide_high})
want_rect(rects 60 ${wide_low})
want_rect(rects 60 ${wide_player})
want_rect(rects 60 ${wide_sky})
want_rect(rects 60 ${wide_ground})
want_rect(rects 60 ${wide_band})
if(margin GREATER 0)
    want_rect(rects 60 ${wide_left})
    want_rect(rects 60 ${wide_right})
endif()
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 60 ${rects} --ops "2:battle=${LOOK} 2:split=112,48"
    --shot-top "60:${SCRATCH}/top.png" --shot-bottom "60:${SCRATCH}/bottom.png" --shot "60:${SCRATCH}/frame.png")
expect_op(2 "split=112,48" "split on, picture 284x160")
expect_top_frame(60 ${WIDE_W}x160)

rect_crc(crc 60 ${wide_high})
expect_same("the scene's rows 0..87 and the frame's" ${crc} ${high})
rect_crc(crc 60 ${wide_low})
expect_same("the scene's rows 88..111 from column 148 and the frame's" ${crc} ${low})
rect_crc(crc 60 ${wide_player})
expect_different("the player's platform, drawn whole, and the frame's half of it" ${crc} ${player})
expect_colors("the sky above the scene" 2 60 ${wide_sky})
expect_colors("the ground below the scene" 2 60 ${wide_ground})
if(margin GREATER 0)
    expect_colors("the background left of the scene" 2 60 ${wide_left})
    expect_colors("the background right of the scene" 2 60 ${wide_right})
endif()
rect_crc(crc 60 ${wide_band})
expect_same("the bottom canvas's band and the frame's rows below the split" ${crc} ${band})

# The intro.
set(shots "")
foreach(frame 3 20 45 70 130)
    list(APPEND shots --shot-top "${frame}:${SCRATCH}/intro-top-${frame}.png"
        --shot-bottom "${frame}:${SCRATCH}/intro-bottom-${frame}.png")
endforeach()
duo_run_screens(--rom "${ROM}" --state "${intro}" --frames 130 --ops "2:battle=${LOOK} 2:split=112,48" ${shots})
expect_op(2 "split=112,48" "split on, picture 284x160")
expect_top_frame(130 ${WIDE_W}x160)
