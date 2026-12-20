# retro_serialize after 1,500 frames, 900 more frames, retro_unserialize, the same 900 frames with the same keys:
# both runs must draw the same pictures (duo-run --roundtrip compares one CRC over all 900).
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()

duo_run(--rom "${ROM}" --roundtrip 1500:900
    --keys "500-2400/60:A 1530-2400/90:RIGHT*20 1560-2400/90:DOWN*20")
if(NOT OUTPUT MATCHES "roundtrip: [^\n]*: same\n")
    message(FATAL_ERROR "the state did not round-trip")
endif()
