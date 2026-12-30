if(TOOLCHAIN_BIN)
    set(ENV{PATH} "${TOOLCHAIN_BIN}:$ENV{PATH}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -S ${SOURCE_DIR} -B ${BINARY_DIR} -G ${GENERATOR}
        -DCMAKE_TOOLCHAIN_FILE=${SOURCE_DIR}/cmake/arm-none-eabi.cmake
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE=-O2 -DECHO_BOARD=neo
        -DECHO_BUILD_SIM=OFF -DECHO_BUILD_TESTS=OFF -DECHO_BUILD_DEVICE=ON -DECHO_RELEASE=ON
        -DECHO_JACK_DIAGNOSTICS=OFF
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "configuring the Neo release build failed")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} --build ${BINARY_DIR} --target echo_device
        echo_rescan_overlay echo_core1 echo_core1_mp3 echo_core1_aac echo_core1_opus
        echo_scratch_module echo_games
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "the Neo release build failed: a link assert or a compile error")
endif()
