# The in-game save, FireRed, through the save directory alone (spec 6.3):
#   1. a run that does not save leaves the save file byte for byte as it was;
#   2. the game reads it: the title menu is not the one a game without a save shows;
#   3. saving in the game (START, SAVE, YES, YES) changes the file;
#   4. the next run reads what that wrote: its title menu shows the new play time, so it is neither of the two
#      menus above, and that run again leaves the file as it was.
# The fixture is a game standing on Route 1 with 0:05 played; the save is made after a minute more.
set(GAME firered)
include("${CMAKE_CURRENT_LIST_DIR}/common.cmake")
need_rom()
need_saves()
set(fixture "${SAVES}/route1_grass.sav")
if(NOT EXISTS "${fixture}")
    message("SKIP: no ${fixture}")
    return()
endif()

# A skips the intro, A leaves the title screen; the menu (CONTINUE with the play time, or NEW GAME alone) is still
# by frame 1150.
set(to_menu "500:A 900:A")
# A continues, B skips the recap; a minute later START, down to SAVE, A, YES, YES (overwrite), A.
set(to_saved "${to_menu} 1200:A 1400-1600/50:B 5200:START 5250:DOWN 5290:DOWN 5330:DOWN 5380:A 5560:A 5950:A 6500:A")

set(save "${SCRATCH}/saves/${ROM_NAME}.sav")
file(COPY "${fixture}" DESTINATION "${SCRATCH}/saves")
file(RENAME "${SCRATCH}/saves/route1_grass.sav" "${save}")
file(SHA256 "${fixture}" fixture_hash)

# 1 and 2
duo_run(--rom "${ROM}" --save-dir "${SCRATCH}/saves" --frames 1300 --keys "${to_menu}" --crc 1150
    --shot "1150:${SCRATCH}/menu-fixture.png")
frame_crc(1150 menu_fixture)
file(SHA256 "${save}" hash)
if(NOT hash STREQUAL fixture_hash)
    message(FATAL_ERROR "a run that did not save changed the save file")
endif()

file(MAKE_DIRECTORY "${SCRATCH}/empty")
duo_run(--rom "${ROM}" --save-dir "${SCRATCH}/empty" --frames 1300 --keys "${to_menu}" --crc 1150
    --shot "1150:${SCRATCH}/menu-no-save.png")
frame_crc(1150 menu_no_save)
if(menu_fixture STREQUAL menu_no_save)
    message(FATAL_ERROR "the title menu is the same with and without the save: the save was not read")
endif()
if(NOT EXISTS "${SCRATCH}/empty/${ROM_NAME}.sav")
    message(FATAL_ERROR "no save file was made in an empty save directory")
endif()

# 3
duo_run(--rom "${ROM}" --save-dir "${SCRATCH}/saves" --frames 6700 --keys "${to_saved}"
    --shot "5540:${SCRATCH}/save-asked.png" --shot "6200:${SCRATCH}/save-saving.png"
    --shot "6480:${SCRATCH}/save-saved.png")
file(SHA256 "${save}" saved_hash)
if(saved_hash STREQUAL fixture_hash)
    message(FATAL_ERROR "saving in the game did not change the save file")
endif()

# 4
duo_run(--rom "${ROM}" --save-dir "${SCRATCH}/saves" --frames 1300 --keys "${to_menu}" --crc 1150
    --shot "1150:${SCRATCH}/menu-saved.png")
frame_crc(1150 menu_saved)
if(menu_saved STREQUAL menu_fixture OR menu_saved STREQUAL menu_no_save)
    message(FATAL_ERROR "the title menu after saving is one of the menus from before: the new save was not read")
endif()
file(SHA256 "${save}" hash)
if(NOT hash STREQUAL saved_hash)
    message(FATAL_ERROR "a run that did not save changed the save file")
endif()
