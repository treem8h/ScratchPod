add_executable(echo_device
    board/audio.c
    board/bluetooth.c
    board/clock.c
    board/clock_switch.c
    board/core1.c
    board/cru.c
    board/dac.c
    board/dmac.c
    board/display.c
    board/emmc.c
    board/gpio.c
    board/jack.c
    board/high_ram.c
    board/input.c
    board/libc.c
    board/loop_bench.c
    board/main.c
    board/mmc.c
    board/overlay.c
    board/panic.c
    board/power.c
    board/sd.c
    board/scratch_host.c
    board/start_info.c
    board/watchdog.c
    board/startup.c
    board/storage.c
    board/system.c
    board/update.c
    board/usb.c
    board/usb_dac_session.c
    board/usb_report.c
    board/usb_session.c
)
set(ECHO_CORE1_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/core1/core1.ld)
add_executable(echo_core1
    core1/main.c
    core1/startup.c
    board/libc.c
    board/loop_bench.c
)
set_target_properties(echo_core1 PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS ${ECHO_CORE1_LINKER_SCRIPT}
)
target_include_directories(echo_core1 PRIVATE board)
target_link_libraries(echo_core1 PRIVATE echo_codec echo_device_logic echo_options)
target_link_options(echo_core1 PRIVATE
    -T${ECHO_CORE1_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_core1.map
)
add_executable(echo_core1_mp3
    core1/mp3_main.c
    core1/startup.c
    core1/no_heap.c
    board/libc.c
)
set(ECHO_CORE1_MP3_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/core1/core1_mp3.ld)
set_target_properties(echo_core1_mp3 PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS ${ECHO_CORE1_MP3_LINKER_SCRIPT}
)
target_include_directories(echo_core1_mp3 PRIVATE board)
target_link_libraries(echo_core1_mp3 PRIVATE echo_device_logic echo_libmad echo_options gcc)
target_link_options(echo_core1_mp3 PRIVATE
    -T${ECHO_CORE1_MP3_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_core1_mp3.map
)
set(ECHO_CORE1_MP3_BINARY ${CMAKE_CURRENT_BINARY_DIR}/core1_mp3.bin)
add_custom_command(
    OUTPUT ${ECHO_CORE1_MP3_BINARY}
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:echo_core1_mp3> core1_mp3.bin
    DEPENDS echo_core1_mp3
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM
)

add_executable(echo_core1_aac
    core1/aac_main.c
    core1/startup.c
    core1/no_heap.c
    board/libc.c
)
set(ECHO_CORE1_AAC_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/core1/core1_aac.ld)
set_target_properties(echo_core1_aac PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS ${ECHO_CORE1_AAC_LINKER_SCRIPT}
)
target_include_directories(echo_core1_aac PRIVATE board)
target_link_libraries(echo_core1_aac PRIVATE echo_device_logic echo_helix_aac echo_options gcc)
target_link_options(echo_core1_aac PRIVATE
    -T${ECHO_CORE1_AAC_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_core1_aac.map
)
set(ECHO_CORE1_AAC_BINARY ${CMAKE_CURRENT_BINARY_DIR}/core1_aac.bin)
add_custom_command(
    OUTPUT ${ECHO_CORE1_AAC_BINARY}
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:echo_core1_aac> core1_aac.bin
    DEPENDS echo_core1_aac
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM
)

add_executable(echo_core1_opus
    core1/opus_main.c
    core1/startup.c
    core1/no_heap.c
    board/libc.c
)
set(ECHO_CORE1_OPUS_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/core1/core1_opus.ld)
set_target_properties(echo_core1_opus PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS ${ECHO_CORE1_OPUS_LINKER_SCRIPT}
)
target_include_directories(echo_core1_opus PRIVATE board)
target_link_libraries(echo_core1_opus PRIVATE echo_device_logic echo_libopus echo_options gcc)
target_link_options(echo_core1_opus PRIVATE
    -T${ECHO_CORE1_OPUS_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_core1_opus.map
)
set(ECHO_CORE1_OPUS_BINARY ${CMAKE_CURRENT_BINARY_DIR}/core1_opus.bin)
add_custom_command(
    OUTPUT ${ECHO_CORE1_OPUS_BINARY}
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:echo_core1_opus> core1_opus.bin
    DEPENDS echo_core1_opus
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM
)

option(NEOPOD_CORE1_IDLE_WFI "Core 1 sleeps (WFI, woken by its own 0.5 ms SysTick) while both output slots are full; on in every release since 1.9.3" ON)
if(NEOPOD_CORE1_IDLE_WFI)
    foreach(core1_target echo_core1 echo_core1_mp3 echo_core1_aac echo_core1_opus)
        target_compile_definitions(${core1_target} PRIVATE NEOPOD_CORE1_IDLE_WFI=1)
    endforeach()
endif()

set(ECHO_CORE1_BINARY ${CMAKE_CURRENT_BINARY_DIR}/core1.bin)
add_custom_command(
    OUTPUT ${ECHO_CORE1_BINARY}
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:echo_core1> core1.bin
    DEPENDS echo_core1
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM
)

set(ECHO_DEVICE_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/board/echo_device.ld)
set_target_properties(echo_device PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS ${ECHO_DEVICE_LINKER_SCRIPT}
)
set_source_files_properties(board/libc.c board/startup.c PROPERTIES
    COMPILE_OPTIONS "-fno-builtin;-fno-tree-loop-distribute-patterns"
)
if(CMAKE_CROSSCOMPILING)
    set_source_files_properties(
        board/high_ram.c
        board/overlay.c
        board/panic.c
        board/scratch_host.c
        board/start_info.c
        board/system.c
        board/update.c
        board/usb_dac_session.c
        board/usb_report.c
        board/usb_session.c
        PROPERTIES COMPILE_OPTIONS -Os
    )
    set_source_files_properties(board/audio.c board/bluetooth.c PROPERTIES COMPILE_OPTIONS -fno-data-sections)
endif()
target_link_libraries(echo_device PRIVATE echo_app echo_device_logic echo_options)
target_link_options(echo_device PRIVATE
    -T${ECHO_DEVICE_LINKER_SCRIPT}
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_device.map
    -Wl,--require-defined=board_display_lit
)

set(ECHO_OVERLAY_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/overlay/rescan_overlay.ld)
add_executable(echo_rescan_overlay overlay/rescan_overlay.c)
set_target_properties(echo_rescan_overlay PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS "${ECHO_OVERLAY_LINKER_SCRIPT};$<TARGET_FILE:echo_device>"
)
add_dependencies(echo_rescan_overlay echo_device)
target_link_libraries(echo_rescan_overlay PRIVATE echo_library_scan echo_options gcc)
target_link_options(echo_rescan_overlay PRIVATE
    -T${ECHO_OVERLAY_LINKER_SCRIPT}
    -Wl,--just-symbols=$<TARGET_FILE:echo_device>
    -Wl,--allow-multiple-definition
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_rescan_overlay.map
)

set(ECHO_SCRATCH_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/scratch/scratch_module.ld)
add_executable(echo_scratch_module
    scratch/scratch_module.c
    ${PROJECT_SOURCE_DIR}/src/app/screens/scratch_screen.c
    logic/scratch_mixer.c
    logic/scratch_wav.c
)
set_target_properties(echo_scratch_module PROPERTIES
    SUFFIX .elf
    LINK_DEPENDS "${ECHO_SCRATCH_LINKER_SCRIPT};$<TARGET_FILE:echo_device>"
)
add_dependencies(echo_scratch_module echo_device)
target_include_directories(echo_scratch_module PRIVATE board ${PROJECT_SOURCE_DIR}/src/app)
target_link_libraries(echo_scratch_module PRIVATE echo_app echo_device_logic echo_options gcc)
target_compile_options(echo_scratch_module PRIVATE -O2)
target_link_options(echo_scratch_module PRIVATE
    -T${ECHO_SCRATCH_LINKER_SCRIPT}
    -Wl,--just-symbols=$<TARGET_FILE:echo_device>
    -Wl,--allow-multiple-definition
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/echo_scratch_module.map
)

set(ECHO_GAME_LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/games/runtime/game_module.ld)
file(GLOB ECHO_GAME_MODULES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/games/*_module.c)
set(ECHO_GAME_TEMPLATES hello CACHE STRING "game ids kept as SDK templates, not built for the device")
option(ECHO_BUILD_TEMPLATE_GAMES "also build the template games (Hello Game) for the device" OFF)
set(ECHO_GAME_TARGETS)
foreach(module ${ECHO_GAME_MODULES})
    get_filename_component(game_id ${module} NAME_WE)
    string(REGEX REPLACE "_module$" "" game_id ${game_id})
    if(NOT ECHO_BUILD_TEMPLATE_GAMES AND game_id IN_LIST ECHO_GAME_TEMPLATES)
        continue()
    endif()
    file(GLOB game_sources CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/games/${game_id}/*.c)
    set(target echo_game_${game_id})
    add_executable(${target} ${module} games/runtime/gs_core.c games/runtime/gs_device.c ${game_sources})
    set_target_properties(${target} PROPERTIES
        SUFFIX .elf
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/games
        LINK_DEPENDS "${ECHO_GAME_LINKER_SCRIPT};$<TARGET_FILE:echo_device>"
    )
    add_dependencies(${target} echo_device)
    target_include_directories(${target} PRIVATE board games/runtime games/runtime/include
        ${PROJECT_SOURCE_DIR}/src/app ${PROJECT_SOURCE_DIR}/src/games/${game_id})
    if(game_id STREQUAL "groove")
        target_link_libraries(${target} PRIVATE echo_game)
    endif()
    target_link_libraries(${target} PRIVATE echo_app echo_device_logic echo_options gcc)
    target_compile_options(${target} PRIVATE -Os -fno-tree-loop-distribute-patterns)
    target_link_options(${target} PRIVATE
        -T${ECHO_GAME_LINKER_SCRIPT}
        -Wl,--just-symbols=$<TARGET_FILE:echo_device>
        -Wl,--allow-multiple-definition
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/games/${target}.map
    )
    list(APPEND ECHO_GAME_TARGETS ${target})
endforeach()
add_custom_target(echo_games DEPENDS ${ECHO_GAME_TARGETS})

set(ECHO_FIRMWARE_VERSION "0.3.0" CACHE STRING "major.minor.patch written to the image header")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ECHO_DEVICE_IMAGE ${CMAKE_BINARY_DIR}/HIFIEC90.IMG)

if(NOT ECHO_BOARD STREQUAL "neo")
add_custom_target(echo_device_image ALL
    COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/make_image.py
        --version ${ECHO_FIRMWARE_VERSION}
        --elf $<TARGET_FILE:echo_device>
        --overlay $<TARGET_FILE:echo_rescan_overlay>
        --core1-mp3 ${ECHO_CORE1_MP3_BINARY}
        --core1-flac ${ECHO_CORE1_BINARY}
        --output ${ECHO_DEVICE_IMAGE}
    BYPRODUCTS ${ECHO_DEVICE_IMAGE}
    DEPENDS echo_device echo_rescan_overlay ${ECHO_CORE1_MP3_BINARY} ${ECHO_CORE1_BINARY}
        ${PROJECT_SOURCE_DIR}/tools/make_image.py
    VERBATIM
)

endif()

if(CMAKE_CROSSCOMPILING)
    target_compile_options(echo_device PRIVATE -Os)
endif()
