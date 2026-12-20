# The split (emu_set_split, the old app's setSplit), in a battle's command menu: the top picture is the frame's rows
# above the split, the bottom canvas shows the band, both compared with the same emulated frame of a run without a
# split. A split the limits refuse stays off, a split that ends gives the whole frame back, and a split outside a
# battle is not widened even when the battle look was asked for.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(state wild_action_menu)
need_state(route party6_grass)

# The frame's rows 0..111 and 112..159 where a whole frame lies on the top canvas; of the band, the columns the bottom
# canvas shows.
math(EXPR band_y "${GAME_Y} + 112")
math(EXPR band_x "${GAME_X} + ${BAND_CUT}")
set(whole_above top ${GAME_X} ${GAME_Y} 240 112)
set(whole_band top ${band_x} ${band_y} ${BAND_W} 48)
# The split picture (240x112) centred on the top canvas, black above and below it; the band (48 rows) centred on the
# bottom canvas, black above and below it.
math(EXPR split_y "(${TOP_H} - 112) / 2")
math(EXPR split_below "${split_y} + 112")
math(EXPR split_rest "${TOP_H} - ${split_below}")
set(split_above top ${GAME_X} ${split_y} 240 112)
set(split_top_over top 0 0 ${TOP_W} ${split_y})
set(split_top_under top 0 ${split_below} ${TOP_W} ${split_rest})
math(EXPR bottom_y "(${BOTTOM_H} - 48) / 2")
math(EXPR bottom_below "${bottom_y} + 48")
math(EXPR bottom_rest "${BOTTOM_H} - ${bottom_below}")
set(split_band bottom ${BAND_X} ${bottom_y} ${BAND_W} 48)
set(split_bottom_over bottom 0 0 ${BOTTOM_W} ${bottom_y})
set(split_bottom_under bottom 0 ${bottom_below} ${BOTTOM_W} ${bottom_rest})
set(whole top ${GAME_X} ${GAME_Y} 240 160)
set(bottom bottom 0 0 ${BOTTOM_W} ${BOTTOM_H})

# RIGHT moves the menu's cursor, so the band of frame 60 is not the band the split started with.
set(keys "30:RIGHT")

# Without a split.
set(rects "")
want_rect(rects 60 ${whole_above})
want_rect(rects 60 ${whole_band})
want_rect(rects 90 ${whole})
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 90 --keys "${keys}" ${rects})
rect_crc(above 60 ${whole_above})
rect_crc(band 60 ${whole_band})
rect_crc(whole_90 90 ${whole})

# Split from frame 4, after two splits the limits refuse; ended before frame 80.
set(rects "")
want_rect(rects 60 ${split_above})
want_rect(rects 60 ${split_top_over})
want_rect(rects 60 ${split_top_under})
want_rect(rects 60 ${split_band})
want_rect(rects 60 ${split_bottom_over})
want_rect(rects 60 ${split_bottom_under})
want_rect(rects 90 ${whole})
want_rect(rects 90 ${bottom})
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 90 --keys "${keys}" ${rects}
    --ops "2:split=56,48 3:split=120,48 4:split=112,48 80:split=0" --crc 60
    --shot-top "60:${SCRATCH}/top.png" --shot-bottom "60:${SCRATCH}/bottom.png" --shot "60:${SCRATCH}/frame.png")
expect_op(2 "split=56,48" "split off, picture 240x160")  # the picture would keep fewer than 64 rows
expect_op(3 "split=120,48" "split off, picture 240x160") # the band would reach past the frame
expect_op(4 "split=112,48" "split on, picture 240x112")
expect_op(80 "split=0" "split off, picture 240x160")
expect_top_frame(60 240x112)
expect_top_frame(90 240x160)

rect_crc(crc 60 ${split_above})
expect_same("the split picture and the frame's rows above the split" ${crc} ${above})
expect_black("the top canvas above the split picture" 60 ${split_top_over})
expect_black("the top canvas below the split picture" 60 ${split_top_under})
rect_crc(crc 60 ${split_band})
expect_same("the bottom canvas's band and the frame's rows below the split" ${crc} ${band})
expect_black("the bottom canvas above the band" 60 ${split_bottom_over})
expect_black("the bottom canvas below the band" 60 ${split_bottom_under})
rect_crc(crc 90 ${whole})
expect_same("the picture after the split ended and the whole frame" ${crc} ${whole_90})
expect_black("the bottom canvas after the split ended" 90 ${bottom})

# Outside a battle the battle look widens nothing: the split picture is the frame's rows.
duo_run_screens(--rom "${ROM}" --state "${route}" --frames 10 --ops "2:battle=${LOOK} 2:split=112,48")
expect_op(2 "split=112,48" "split on, picture 240x112")
expect_top_frame(10 240x112)
