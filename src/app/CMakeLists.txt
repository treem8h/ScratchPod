add_library(echo_app STATIC
    app.c
    battery_log.c
    bluetooth_manager.c
    boot_image.c
    card_files.c
    app_screens.c
    games_menu.c
    browse_screen.c
    cover_cache.c
    default_theme.c
    diagnostics_values.c
    diagnostics_rows.c
    $<IF:$<BOOL:${ECHO_RELEASE}>,diagnostics_menu_release.c,diagnostics_menu.c>
    library_rescan.c
    music_check.c
    library_store.c
    lock_screen.c
    player.c
    ratings_store.c
    settings_screens.c
    settings_store.c
    spoken_store.c
    screens/bluetooth_screen.c
    screens/stats_screen.c
    screens/cover_flow_screen.c
    screens/custom_eq_screen.c
    screens/equalizer_screen.c
    screens/font_sample_screen.c
    screens/lyrics_screen.c
    screens/quiz_screen.c
    screens/now_playing_screen.c
    screens/search_screen.c
    screens/up_next_screen.c
    screens/stopwatch_screen.c
    screens/test_pattern_screen.c
)
target_include_directories(echo_app PUBLIC include PRIVATE .)

target_link_libraries(echo_app
    PUBLIC echo_core echo_gfx echo_ui echo_fonts echo_library echo_playback echo_settings echo_hal
    PRIVATE echo_options echo_compact
)

if(CMAKE_CROSSCOMPILING)
    set_source_files_properties(bluetooth_manager.c PROPERTIES COMPILE_OPTIONS -fno-data-sections)
endif()
