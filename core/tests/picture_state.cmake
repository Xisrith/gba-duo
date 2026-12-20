# The state round-trip of state.cmake with a split on and the battle picture widened: retro_serialize in a battle's
# command menu, 120 more frames with the cursor moved about, retro_unserialize, the same 120 frames again. Both runs
# must draw the same pictures, top and bottom (nothing of the split is in a state, and the widened picture takes its
# terrain again after a load).
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(state wild_action_menu)

duo_run_screens(--rom "${ROM}" --state "${state}" --roundtrip 30:120 --keys "50:RIGHT 80:DOWN 110:LEFT 130:UP"
    --ops "2:battle=${LOOK} 2:split=112,48")
expect_op(2 "split=112,48" "split on, picture 284x160")
if(NOT OUTPUT MATCHES "roundtrip: [^\n]*: same\n")
    message(FATAL_ERROR "the state did not round-trip with a split on")
endif()
