# The hold and the kept picture (emu_hold_top and emu_keep_top, the old app's holdTop and keepTop), in a battle's
# command menu, whose scene never stands still:
#   - while held the top picture is not touched; a split's band still goes out; the split is refused meanwhile;
#   - turning the hold on puts back the kept picture when it has the picture's size, and not when it has another;
#   - nothing is kept while mirrored.
# A call scripted for frame N is made before that frame is run: "keep" at N copies the picture of frame N - 1, and a
# hold from N freezes the picture of frame N - 1. Compared with the same emulated frames of a run without any of it.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(state wild_action_menu)

math(EXPR split_y "(${TOP_H} - 112) / 2")
math(EXPR band_x "${GAME_X} + ${BAND_CUT}")
math(EXPR band_y "${GAME_Y} + 112")
math(EXPR bottom_y "(${BOTTOM_H} - 48) / 2")
set(whole top ${GAME_X} ${GAME_Y} 240 160)
set(whole_above top ${GAME_X} ${GAME_Y} 240 112)
set(whole_band top ${band_x} ${band_y} ${BAND_W} 48)
set(split_above top ${GAME_X} ${split_y} 240 112)
set(split_band bottom ${BAND_X} ${bottom_y} ${BAND_W} 48)
# RIGHT moves the menu's cursor, so the band changes under the hold.
set(keys "30:RIGHT")

# Runs the battle for 60 frames with these calls and prints these rectangles.
macro(run_with ops)
    duo_run_screens(--rom "${ROM}" --state "${state}" --frames 60 --keys "${keys}" --ops "${ops}" ${ARGN})
endmacro()

set(rects "")
foreach(frame 9 19 40 60)
    want_rect(rects ${frame} ${whole})
    want_rect(rects ${frame} ${whole_above})
endforeach()
want_rect(rects 19 ${whole_band})
want_rect(rects 40 ${whole_band})
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 60 --keys "${keys}" ${rects})
foreach(frame 9 19 40 60)
    rect_crc(whole_${frame} ${frame} ${whole})
    rect_crc(above_${frame} ${frame} ${whole_above})
endforeach()
rect_crc(band_19 19 ${whole_band})
rect_crc(band_40 40 ${whole_band})
expect_different("the frames 9 and 19" ${whole_9} ${whole_19})
expect_different("the frames 19 and 40" ${whole_19} ${whole_40})
expect_different("the scenes of frames 19 and 40" ${above_19} ${above_40})
expect_different("the bands of frames 19 and 40" ${band_19} ${band_40})

# Held from frame 20 to frame 49, nothing kept: the picture of frame 19 stays.
set(rects "")
want_rect(rects 40 ${whole})
want_rect(rects 60 ${whole})
run_with("20:hold=1 50:hold=0" ${rects} --crc 40)
expect_top_frame(40 240x160)
rect_crc(crc 40 ${whole})
expect_same("the held picture and the frame before the hold" ${crc} ${whole_19})
rect_crc(crc 60 ${whole})
expect_same("the picture after the hold and the frame" ${crc} ${whole_60})

# Held over a split: the split picture of frame 19 stays, the band is the frame's; the split does not end under it.
set(rects "")
want_rect(rects 40 ${split_above})
want_rect(rects 40 ${split_band})
want_rect(rects 60 ${split_above})
run_with("2:split=112,48 20:hold=1 22:split=0 50:hold=0" ${rects} --crc 40
    --shot-top "40:${SCRATCH}/top.png" --shot-bottom "40:${SCRATCH}/bottom.png")
expect_op(22 "split=0" "split on, picture 240x112") # refused while held
expect_top_frame(40 240x112)
rect_crc(crc 40 ${split_above})
expect_same("the held split picture and the scene before the hold" ${crc} ${above_19})
rect_crc(crc 40 ${split_band})
expect_same("the band under the hold and the frame's rows below the split" ${crc} ${band_40})
rect_crc(crc 60 ${split_above})
expect_same("the split picture after the hold and the frame's rows above the split" ${crc} ${above_60})

# A split is refused while held.
run_with("20:hold=1 22:split=112,48")
expect_op(22 "split=112,48" "split off, picture 240x160")

# Kept before frame 10 (the picture of frame 9), held from frame 20: the kept picture is put back.
set(rects "")
want_rect(rects 40 ${whole})
want_rect(rects 60 ${whole})
run_with("10:keep 20:hold=1 50:hold=0" ${rects})
rect_crc(crc 40 ${whole})
expect_same("the held picture and the kept one" ${crc} ${whole_9})
rect_crc(crc 60 ${whole})
expect_same("the picture after the hold and the frame" ${crc} ${whole_60})

# Kept at 240x160, then split to 240x112, then held: the kept picture has another size and is not put back.
set(rects "")
want_rect(rects 40 ${split_above})
run_with("10:keep 15:split=112,48 20:hold=1" ${rects})
rect_crc(crc 40 ${split_above})
expect_same("the held split picture and the scene before the hold" ${crc} ${above_19})

# Kept before frame 10, mirrored from 20 to 29 with a keep meanwhile (ignored: it would copy the picture of frame 19),
# held from 35: the picture of frame 9 is put back.
set(rects "")
want_rect(rects 40 ${whole})
run_with("10:keep 20:mirror=1 25:keep 30:mirror=0 35:hold=1" ${rects})
rect_crc(crc 40 ${whole})
expect_same("the held picture and the one kept before the mirror" ${crc} ${whole_9})
