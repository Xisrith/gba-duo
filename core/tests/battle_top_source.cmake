# battle_top.c, battle_top.h and frame.h are kept from the old app as they are (spec section 4): while the old app
# is in the repository, core/emu's copies must be its files, byte for byte.
if(NOT EXISTS "${APP}/battle_top.c")
    message("SKIP: no ${APP}/battle_top.c (the old app is gone)")
    return()
endif()
foreach(file battle_top.c battle_top.h frame.h)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${APP}/${file}" "${EMU}/${file}" RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "core/emu/${file} differs from app/src/main/cpp/${file}")
    endif()
endforeach()
message("battle_top.c, battle_top.h and frame.h are the old app's")
