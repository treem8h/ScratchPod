add_library(echo_game STATIC
    gc_assets.c
    gc_chain.c
    gc_draw.c
    gc_game.c
    gc_levels.c
    gc_path.c
    gc_sound.c
)
target_include_directories(echo_game PUBLIC include)
target_link_libraries(echo_game
    PUBLIC echo_core echo_gfx
    PRIVATE echo_options echo_compact
)
