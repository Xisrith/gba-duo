# The state round-trip of state.cmake with the frontend running and a split on: retro_serialize in a battle's command
# menu (split, the battle picture widened), 120 more frames with the cursor moved about and back where it was,
# retro_unserialize, the same 120 frames again. Both runs must draw the same pictures, top and bottom: a state holds
# nothing of the frontend's (spec 6.3), the frontend reads the game again, and the widened picture takes its terrain
# again after a load. (The cursor ends where it started: the frontend keeps what it showed across a load, as the old
# app's did, and a screen other than the state's would take its two snapshots to change, a frame's difference.)
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_screens()
need_state(state wild_action_menu)

duo_run_screens(--rom "${ROM}" --state "${state}" --roundtrip 30:120 --keys "50:RIGHT 80:DOWN 110:LEFT 130:UP")
if(NOT OUTPUT MATCHES "roundtrip: [^\n]*: same\n")
    message(FATAL_ERROR "the state did not round-trip with the frontend running and a split on")
endif()
