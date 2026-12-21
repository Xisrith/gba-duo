# Standard libretro API support:
#   1. RETRO_ENVIRONMENT_SET_MEMORY_MAPS + RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS + RETRO_MEMORY_SAVE_RAM (128 KB
#      for Pokemon FireRed);
#   2. In-memory ROM loading fallback (path=NULL, data/size passed, buffer freed immediately after retro_load_game),
#      producing the exact same frame CRC as loading by path;
#   3. RETRO_ENVIRONMENT_SET_GEOMETRY fires when the emitted frame size changes (240x160 -> 284x160 on a two-frame
#      target; 0 changes on a fixed stacked target).
set(GAME firered)
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
need_state(state wild_action_menu)

# 1 and 3: path-loaded run into a battle (transitions 240x160 -> 284x160 on two-frame).
duo_run_screens(--rom "${ROM}" --state "${state}" --frames 20 --libretro-info)
if(NOT OUTPUT MATCHES "memory_maps: 11 descriptors, valid=1, achievements=1, save_ram=131072")
    message(FATAL_ERROR "unexpected memory maps / save RAM info")
endif()
if(TWO_FRAME)
    if(NOT OUTPUT MATCHES "geometry [0-9]+: 284x160 aspect=1[.]7750")
        message(FATAL_ERROR "expected RETRO_ENVIRONMENT_SET_GEOMETRY for 284x160 widened battle frame")
    endif()
    if(NOT OUTPUT MATCHES "geometry_changes: 1 [(]last 284x160[)]")
        message(FATAL_ERROR "expected exactly 1 geometry change to 284x160")
    endif()
else()
    if(NOT OUTPUT MATCHES "geometry_changes: 0 ")
        message(FATAL_ERROR "stacked target should not emit geometry changes")
    endif()
endif()
picture_crc(stacked 20 path_crc)

# 2: in-memory ROM load (path=NULL, data/size, freed right after retro_load_game) gives the exact same picture.
duo_run_screens(--rom "${ROM}" --rom-memory --state "${state}" --frames 20 --libretro-info)
if(NOT OUTPUT MATCHES "memory_maps: 11 descriptors, valid=1, achievements=1, save_ram=131072")
    message(FATAL_ERROR "unexpected memory maps / save RAM info on in-memory ROM load")
endif()
picture_crc(stacked 20 mem_crc)
expect_same("in-memory ROM load vs path ROM load" "${mem_crc}" "${path_crc}")
