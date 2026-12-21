# The core loads, names itself, accepts in-memory ROMs (need_fullpath 0) and GBA files, and exports the duo functions
# its target says it does. duo-run fails by itself if the core asks about core options.
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")

duo_run(--info)
if(NOT OUTPUT MATCHES "core: duoboy [0-9.]+, api 1, extensions gba, need_fullpath 0")
    message(FATAL_ERROR "unexpected system info")
endif()
if(NOT OUTPUT MATCHES "duo: retro_duo_set_bottom_refresh ${BOTTOM_REFRESH}, retro_duo_set_screens ${SET_SCREENS}\n")
    message(FATAL_ERROR "want retro_duo_set_bottom_refresh ${BOTTOM_REFRESH}, retro_duo_set_screens ${SET_SCREENS}")
endif()
