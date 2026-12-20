# The mirror (emu_set_mirror, the old app's setMirror): while on, the whole frame goes to the bottom screen and the top
# picture is not touched, so it stays frozen at its size; the split keeps its state and is refused meanwhile. Compared
# with the same emulated frames of runs without it.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(route party6_grass)
need_state(battle wild_action_menu)

# The whole frame where it lies on the top canvas, and the columns of it the bottom canvas shows; the mirrored frame
# (160 rows) centred on the bottom canvas.
math(EXPR cut_x "${GAME_X} + ${BAND_CUT}")
math(EXPR mirror_y "(${BOTTOM_H} - 160) / 2")
set(top top 0 0 ${TOP_W} ${TOP_H})
set(bottom bottom 0 0 ${BOTTOM_W} ${BOTTOM_H})
set(whole_cut top ${cut_x} ${GAME_Y} ${BAND_W} 160)
set(mirrored bottom ${BAND_X} ${mirror_y} ${BAND_W} 160)

# ---- a full-screen menu: START, up to POKEMON, A opens the party screen, whose icons never stand still ----
set(keys "10:START 40:UP 55:UP 70:UP 90:A")

set(rects "")
want_rect(rects 99 ${top})
want_rect(rects 200 ${top})
want_rect(rects 200 ${whole_cut})
want_rect(rects 300 ${top})
duo_run_screens(--rom "${ROM}" --state "${route}" --frames 300 --keys "${keys}" ${rects})
rect_crc(top_99 99 ${top})
rect_crc(top_200 200 ${top})
rect_crc(whole_200 200 ${whole_cut})
rect_crc(top_300 300 ${top})
expect_different("the top before the menu and with it" ${top_99} ${top_200})

# Mirrored from frame 100 to frame 249.
set(rects "")
want_rect(rects 200 ${top})
want_rect(rects 200 ${mirrored})
want_rect(rects 300 ${top})
want_rect(rects 300 ${bottom})
duo_run_screens(--rom "${ROM}" --state "${route}" --frames 300 --keys "${keys}" ${rects}
    --ops "100:mirror=1 120:split=112,48 250:mirror=0" --crc 200
    --shot-top "200:${SCRATCH}/top.png" --shot-bottom "200:${SCRATCH}/bottom.png" --shot "200:${SCRATCH}/frame.png")
expect_op(120 "split=112,48" "split off, picture 240x160") # refused while mirrored
expect_top_frame(200 240x160)
rect_crc(crc 200 ${top})
expect_same("the top while mirrored and the top of the last frame before the mirror" ${crc} ${top_99})
rect_crc(crc 200 ${mirrored})
expect_same("the bottom canvas while mirrored and the whole frame" ${crc} ${whole_200})
rect_crc(crc 300 ${top})
expect_same("the top after the mirror and the whole frame" ${crc} ${top_300})
expect_black("the bottom canvas after the mirror" 300 ${bottom})

# ---- over a split: the split picture stays as it was, at its size, and the split is back after ----
math(EXPR split_y "(${TOP_H} - 112) / 2")
math(EXPR band_x "${GAME_X} + ${BAND_CUT}")
math(EXPR band_y "${GAME_Y} + 112")
math(EXPR bottom_y "(${BOTTOM_H} - 48) / 2")
set(whole_above top ${GAME_X} ${GAME_Y} 240 112)
set(whole_band top ${band_x} ${band_y} ${BAND_W} 48)
set(split_above top ${GAME_X} ${split_y} 240 112)
set(split_band bottom ${BAND_X} ${bottom_y} ${BAND_W} 48)
set(keys "30:RIGHT")

set(rects "")
want_rect(rects 19 ${whole_above})
want_rect(rects 35 ${whole_above})
want_rect(rects 35 ${whole_cut})
want_rect(rects 60 ${whole_above})
want_rect(rects 60 ${whole_band})
duo_run_screens(--rom "${ROM}" --state "${battle}" --frames 60 --keys "${keys}" ${rects})
rect_crc(above_19 19 ${whole_above})
rect_crc(above_35 35 ${whole_above})
rect_crc(whole_35 35 ${whole_cut})
rect_crc(above_60 60 ${whole_above})
rect_crc(band_60 60 ${whole_band})
expect_different("the scene of frame 19 and of frame 35" ${above_19} ${above_35})

set(rects "")
want_rect(rects 35 ${split_above})
want_rect(rects 35 ${mirrored})
want_rect(rects 60 ${split_above})
want_rect(rects 60 ${split_band})
duo_run_screens(--rom "${ROM}" --state "${battle}" --frames 60 --keys "${keys}" ${rects}
    --ops "2:split=112,48 20:mirror=1 40:mirror=0" --crc 35)
expect_op(20 "mirror=1" "split on, picture 240x112")
expect_top_frame(35 240x112)
rect_crc(crc 35 ${split_above})
expect_same("the split picture while mirrored and the one of the last frame before the mirror" ${crc} ${above_19})
rect_crc(crc 35 ${mirrored})
expect_same("the bottom canvas while mirrored over a split and the whole frame" ${crc} ${whole_35})
rect_crc(crc 60 ${split_above})
expect_same("the split picture after the mirror and the frame's rows above the split" ${crc} ${above_60})
rect_crc(crc 60 ${split_band})
expect_same("the band after the mirror and the frame's rows below the split" ${crc} ${band_60})
