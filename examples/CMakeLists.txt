add_executable(music_player_demo music_player_demo.cpp)
target_link_libraries(music_player_demo
    PRIVATE
        windows-taskbar-integration
        user32
)

target_compile_definitions(music_player_demo PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

set_target_properties(music_player_demo PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
)

add_executable(taskbar_band_demo WIN32 taskbar_band_demo.cpp)
target_link_libraries(taskbar_band_demo
    PRIVATE
        windows-taskbar-integration
        user32
        comctl32
)
target_compile_definitions(taskbar_band_demo PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)
set_target_properties(taskbar_band_demo PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
)
