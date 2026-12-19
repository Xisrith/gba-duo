# Shared by the test scripts. Each is run with cmake -P and given DUO_RUN (duo-run), DUO_CORE (the core),
# SCRATCH (a folder of its own, emptied here) and FRAME_SIZE (the standard frame's "WxH" for this target).

file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

set(firered_rom_name "Pokemon - FireRed Version (USA, Europe) (Rev 1)")
set(emerald_rom_name "Pokemon - Emerald Version (USA, Europe)")

# Sets ROM_NAME and ROM for GAME (firered or emerald), or skips the test.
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
