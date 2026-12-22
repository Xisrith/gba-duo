# Shared by the test scripts. Each is run with cmake -P and given DUO_RUN (duo-run), DUO_CORE (the core),
# SCRATCH (a folder of its own, emptied here) and FRAME_SIZE (the standard frame's "WxH" for this target).

file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(firered_rom_name "Pokemon - FireRed Version (USA, Europe) (Rev 1)")
set(leafgreen_rom_name "Pokemon - LeafGreen Version (USA, Europe) (Rev 1)")
set(emerald_rom_name "Pokemon - Emerald Version (USA, Europe)")
set(ruby_rom_name "Pokemon - Ruby Version (USA, Europe) (Rev 2)")
set(sapphire_rom_name "Pokemon - Sapphire Version (USA, Europe) (Rev 2)")
set(advancewars_rom_name "Advance Wars (USA) (Rev 1)") # a game with no frontend of its own

# Sets ROM_NAME and ROM for GAME (firered, leafgreen, emerald, ...), or skips the test.
macro(need_rom)
    if(NOT DEFINED ENV{GEN3_ROMS})
        message("SKIP: GEN3_ROMS is not set (the folder of the ROMs)")
        return()
    endif()
    file(TO_CMAKE_PATH "$ENV{GEN3_ROMS}" roms)
    set(ROM_NAME "${${GAME}_rom_name}")
    set(ROM "${roms}/${ROM_NAME}.gba")
    if(NOT EXISTS "${ROM}")
        message("SKIP: no ${ROM}")
        return()
    endif()
endmacro()

# Sets SAVES to GAME's folder of save fixtures, or skips the test.
macro(need_saves)
    if(NOT DEFINED ENV{GEN3_SAVES})
        message("SKIP: GEN3_SAVES is not set (the folder of the save fixtures)")
        return()
    endif()
    file(TO_CMAKE_PATH "$ENV{GEN3_SAVES}" saves)
    set(SAVES "${saves}/${GAME}")
    if(NOT IS_DIRECTORY "${SAVES}")
        message("SKIP: no ${SAVES}")
        return()
    endif()
endmacro()

# Runs duo-run on the core with these arguments and leaves what it printed in OUTPUT. The test fails if duo-run does.
function(duo_run)
    execute_process(COMMAND "${DUO_RUN}" --core "${DUO_CORE}" ${ARGN}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    message("${output}${errors}")
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "duo-run failed (${result})")
    endif()
    set(OUTPUT "${output}" PARENT_SCOPE)
endfunction()

# From OUTPUT's "frame <frame> <W>x<H> crc=<crc> colors=<colors>" line: <crc> into <variable>, <colors> into
# <variable>_COLORS. The test fails when the line is missing or the frame is not FRAME_SIZE.
function(frame_crc frame variable)
    if(NOT OUTPUT MATCHES "frame ${frame} ${FRAME_SIZE} crc=([0-9A-F]+) colors=([0-9]+)")
        message(FATAL_ERROR "no ${FRAME_SIZE} frame ${frame} in duo-run's output")
    endif()
    set(${variable} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(${variable}_COLORS "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()

# ---- the two canvases (the tests of the picture paths) ----

# From SCREENS ("<top W>x<top H>,<bottom W>x<bottom H>", the canvases this test runs with: the target's own, or what
# duo-run gives a core that takes them at run time): TOP_W, TOP_H, BOTTOM_W, BOTTOM_H, and where things fall on them:
#   GAME_X, GAME_Y   the game's 240x160 frame on the top canvas
#   WIDE_W, WIDE_X   the widened battle picture's width (284, or the top canvas's when that is less) and left edge
#   BAND_X, BAND_W   the band's columns on the bottom canvas
#   BAND_CUT         the band's columns left of the bottom canvas, when the canvas is narrower than the band
macro(need_screens)
    if(NOT SCREENS MATCHES "^([0-9]+)x([0-9]+),([0-9]+)x([0-9]+)$")
        message(FATAL_ERROR "SCREENS is \"${SCREENS}\"")
    endif()
    set(TOP_W ${CMAKE_MATCH_1})
    set(TOP_H ${CMAKE_MATCH_2})
    set(BOTTOM_W ${CMAKE_MATCH_3})
    set(BOTTOM_H ${CMAKE_MATCH_4})
    math(EXPR GAME_X "(${TOP_W} - 240) / 2")
    math(EXPR GAME_Y "(${TOP_H} - 160) / 2")
    if(TOP_W LESS 284)
        set(WIDE_W ${TOP_W})
    else()
        set(WIDE_W 284)
    endif()
    if(TOP_H LESS 192)
        set(WIDE_H ${TOP_H})
    else()
        set(WIDE_H 192)
    endif()
    math(EXPR WIDE_X "(${TOP_W} - ${WIDE_W}) / 2")
    if(BOTTOM_W LESS 240)
        set(BAND_X 0)
        set(BAND_W ${BOTTOM_W})
        math(EXPR BAND_CUT "(240 - ${BOTTOM_W}) / 2")
    else()
        math(EXPR BAND_X "(${BOTTOM_W} - 240) / 2")
        set(BAND_W 240)
        set(BAND_CUT 0)
    endif()
endmacro()

# duo_run with the canvases of SCREENS.
macro(duo_run_screens)
    duo_run(--screens "${SCREENS}" ${ARGN})
endmacro()

# A rectangle of a picture is written "<picture>;<x>;<y>;<w>;<h>" (picture: top, bottom, stacked or frame), so that
# it can be passed on as five arguments.

# Appends to the list <arguments> the duo-run option that prints the rectangle after <frame> frames.
macro(want_rect arguments frame picture x y w h)
    list(APPEND ${arguments} --rect "${frame}:${picture}:${x},${y},${w},${h}")
endmacro()

# From OUTPUT's "rect <frame> <picture> <x>,<y> <w>x<h> crc=<crc> colors=<colors> black=<0 or 1>" line: <crc> into
# <variable>, <colors> into <variable>_COLORS, whether every pixel is black into <variable>_BLACK.
function(rect_crc variable frame picture x y w h)
    if(NOT OUTPUT MATCHES "rect ${frame} ${picture} ${x},${y} ${w}x${h} crc=([0-9A-F]+) colors=([0-9]+) black=([01])")
        message(FATAL_ERROR "no rectangle ${picture} ${x},${y} ${w}x${h} after frame ${frame} in duo-run's output")
    endif()
    set(${variable} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(${variable}_COLORS "${CMAKE_MATCH_2}" PARENT_SCOPE)
    set(${variable}_BLACK "${CMAKE_MATCH_3}" PARENT_SCOPE)
endfunction()

# Fails unless the rectangle printed after <frame> frames is all black.
function(expect_black what frame picture x y w h)
    rect_crc(crc ${frame} ${picture} ${x} ${y} ${w} ${h})
    if(NOT crc_BLACK)
        message(FATAL_ERROR "${what}: ${picture} ${x},${y} ${w}x${h} after frame ${frame} is not black")
    endif()
endfunction()

# Fails unless the rectangle printed after <frame> frames has at least <colors> colours.
function(expect_colors what colors frame picture x y w h)
    rect_crc(crc ${frame} ${picture} ${x} ${y} ${w} ${h})
    if(crc_COLORS LESS ${colors})
        message(FATAL_ERROR "${what}: ${picture} ${x},${y} ${w}x${h} after frame ${frame} has ${crc_COLORS} colours")
    endif()
endfunction()

# Fails unless the two CRCs are the same.
function(expect_same what a b)
    if(NOT a STREQUAL b)
        message(FATAL_ERROR "${what}: ${a} is not ${b}")
    endif()
endfunction()

# Fails unless the two CRCs differ: a comparison that follows would prove nothing otherwise.
function(expect_different what a b)
    if(a STREQUAL b)
        message(FATAL_ERROR "${what}: both are ${a}, so this test cannot tell them apart")
    endif()
endfunction()

# From OUTPUT's "op <frame> <call>: split <on or off>, picture <W>x<H>" line: fails unless it says <state>
# ("split on, picture 284x160").
function(expect_op frame call state)
    if(NOT OUTPUT MATCHES "op ${frame} ${call}: ([^\n]*)\n")
        message(FATAL_ERROR "no call ${call} before frame ${frame} in duo-run's output")
    endif()
    if(NOT CMAKE_MATCH_1 STREQUAL state)
        message(FATAL_ERROR "after ${call} before frame ${frame}: ${CMAKE_MATCH_1}; expected ${state}")
    endif()
endfunction()

# A two-frame core (TWO_FRAME is yes): fails unless the standard frame after <frame> frames, the top picture as the
# core gave it, is <size> ("240x160"). The run must print that frame: its last one, or one asked for with --crc.
function(expect_top_frame frame size)
    if(TWO_FRAME AND NOT OUTPUT MATCHES "frame ${frame} ${size} crc=")
        message(FATAL_ERROR "the top frame after frame ${frame} is not ${size}")
    endif()
endfunction()

# A two-frame core: from OUTPUT's "bottom frames: <new> new (<same> the same as the one before), <null> NULL,
# <none> runs without one" line, BOTTOM_NEW, BOTTOM_SAME, BOTTOM_NULL and BOTTOM_NONE.
macro(bottom_frames)
    if(NOT OUTPUT MATCHES "bottom frames: ([0-9]+) new [(]([0-9]+) the same as the one before[)], ([0-9]+) NULL, ([0-9]+) runs without one")
        message(FATAL_ERROR "no count of bottom frames in duo-run's output")
    endif()
    set(BOTTOM_NEW ${CMAKE_MATCH_1})
    set(BOTTOM_SAME ${CMAKE_MATCH_2})
    set(BOTTOM_NULL ${CMAKE_MATCH_3})
    set(BOTTOM_NONE ${CMAKE_MATCH_4})
endmacro()

# The battle fixtures' widened look (the old app's BattleTop.FRLG and BattleTop.EMERALD): LOOK is
# "<period>,<dx>,<dy>" for GAME.
set(firered_look "4,108,-46")
set(leafgreen_look "4,108,-46")
set(emerald_look "8,112,-53")
set(LOOK "${${GAME}_look}")

# Sets <variable> to the path of a copy, in SCRATCH, of GAME's state fixture <name>.ss, or skips the test.
macro(need_state variable name)
    if(NOT EXISTS "${SAVES}/${name}.ss")
        message("SKIP: no ${SAVES}/${name}.ss")
        return()
    endif()
    # A copy named after the game too, made every time: file(COPY) leaves a file with the same time stamp alone, and
    # two games' fixtures of one name can have one.
    file(COPY_FILE "${SAVES}/${name}.ss" "${SCRATCH}/${GAME}_${name}.ss")
    set(${variable} "${SCRATCH}/${GAME}_${name}.ss")
endmacro()

# ---- the frontend's screens (walk.cmake) ----

# From OUTPUT's "run <frame> top <W>x<H> bottom <kind>" lines (duo-run --frames-log), RUN_TOP and RUN_BOTTOM: lists
# whose item <frame> - 1 is that frame's top frame size and bottom frame ("new", "null", "none"; "-" from a stacked
# core).
# RUN_BOTTOM_SIZE: the size the bottom frame came at ("-" when there was none).
function(frames_log)
    string(REGEX MATCHALL "run [0-9]+ top [0-9]+x[0-9]+ bottom [a-z-]+( [0-9]+x[0-9]+)?" lines "${OUTPUT}")
    set(tops "")
    set(bottoms "")
    set(sizes "")
    foreach(line IN LISTS lines)
        string(REGEX MATCH "top ([0-9]+x[0-9]+) bottom ([a-z-]+)( ([0-9]+x[0-9]+))?" _ "${line}")
        list(APPEND tops "${CMAKE_MATCH_1}")
        list(APPEND bottoms "${CMAKE_MATCH_2}")
        if(CMAKE_MATCH_4)
            list(APPEND sizes "${CMAKE_MATCH_4}")
        else()
            list(APPEND sizes "-")
        endif()
    endforeach()
    set(RUN_TOP "${tops}" PARENT_SCOPE)
    set(RUN_BOTTOM "${bottoms}" PARENT_SCOPE)
    set(RUN_BOTTOM_SIZE "${sizes}" PARENT_SCOPE)
endfunction()

# The value of RUN_TOP or RUN_BOTTOM (list) for frame into <variable>.
function(run_at list frame variable)
    math(EXPR index "${frame} - 1")
    list(GET ${list} ${index} value)
    set(${variable} "${value}" PARENT_SCOPE)
endfunction()

# From OUTPUT's "<picture> <frame> <W>x<H> crc=<crc>" line (duo-run --crc): <crc> into <variable>.
function(picture_crc picture frame variable)
    if(NOT OUTPUT MATCHES "\n${picture} ${frame} [0-9]+x[0-9]+ crc=([0-9A-F]+) colors=([0-9]+)")
        message(FATAL_ERROR "no ${picture} picture after frame ${frame} in duo-run's output")
    endif()
    set(${variable} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(${variable}_COLORS "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()