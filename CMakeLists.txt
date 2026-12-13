cmake_minimum_required(VERSION 3.20)
project(windows-taskbar-integration VERSION 0.8.0 LANGUAGES CXX)

# C++20 required
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Library source files
set(SOURCES
    src/taskbar_integration.cpp
    src/taskbar_band_host.cpp
)

set(HEADERS
    include/taskbar_integration/taskbar_integration.h
    include/taskbar_integration/taskbar_band_host.h
    include/taskbar_integration/types.h
    src/taskbar_integration_impl.h
)

# Create static library
add_library(windows-taskbar-integration STATIC ${SOURCES} ${HEADERS})

# Include directories
target_include_directories(windows-taskbar-integration
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Windows-specific settings
if(WIN32)
    target_compile_definitions(windows-taskbar-integration
        PRIVATE
            UNICODE
            _UNICODE
            WIN32_LEAN_AND_MEAN
            NOMINMAX
    )
endif()

if(WIN32)
    target_link_libraries(windows-taskbar-integration
        PRIVATE
            ole32
            uuid
            user32
            gdi32
            shell32
            advapi32
    )
endif()

# Warning level
if(MSVC)
    target_compile_options(windows-taskbar-integration PRIVATE /W4 /utf-8)
else()
    target_compile_options(windows-taskbar-integration PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional: Build examples
option(BUILD_EXAMPLES "Build example programs" OFF)
if(BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/CMakeLists.txt")
    add_subdirectory(examples)
endif()

# Optional: Build tests
option(BUILD_TESTING "Build unit tests" OFF)
if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
endif()

# Installation
install(TARGETS windows-taskbar-integration
    EXPORT windows-taskbar-integration-targets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(DIRECTORY include/
    DESTINATION include
)

install(EXPORT windows-taskbar-integration-targets
    FILE windows-taskbar-integration-targets.cmake
    NAMESPACE windows-taskbar-integration::
    DESTINATION lib/cmake/windows-taskbar-integration
)

install(FILES
    README.md
    LICENSE
    CHANGELOG.md
    DESTINATION share/doc/windows-taskbar-integration
)

# ============================================================================
# Configuration Summary
# ============================================================================
message(STATUS "")
message(STATUS "========================================")
message(STATUS "windows-taskbar-integration Configuration")
message(STATUS "========================================")
message(STATUS "Version:        ${PROJECT_VERSION}")
message(STATUS "Build Type:     ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard:   C++${CMAKE_CXX_STANDARD}")
if(MSVC)
    message(STATUS "Compiler:       MSVC ${MSVC_VERSION}")
else()
    message(STATUS "Compiler:       ${CMAKE_CXX_COMPILER_ID}")
endif()
message(STATUS "Build Examples: ${BUILD_EXAMPLES}")
message(STATUS "Build Tests:    ${BUILD_TESTING}")
message(STATUS "========================================")
message(STATUS "")
