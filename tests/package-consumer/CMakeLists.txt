cmake_minimum_required(VERSION 3.20)
project(windows_taskbar_integration_package_consumer LANGUAGES CXX)

include(CTest)
find_package(windows-taskbar-integration CONFIG REQUIRED)

add_executable(windows_taskbar_integration_package_consumer main.cpp)
target_link_libraries(windows_taskbar_integration_package_consumer
    PRIVATE windows-taskbar-integration::windows-taskbar-integration
)

if(BUILD_TESTING)
    add_test(
        NAME windows-taskbar-integration.installed-package
        COMMAND windows_taskbar_integration_package_consumer
    )
endif()
