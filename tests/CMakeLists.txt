add_executable(taskbar_tests test_taskbar.cpp)
target_link_libraries(taskbar_tests PRIVATE windows-taskbar-integration)

add_test(NAME taskbar_tests COMMAND taskbar_tests)
