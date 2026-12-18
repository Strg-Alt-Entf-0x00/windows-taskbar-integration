cmake_minimum_required(VERSION 3.20)
project(windows-taskbar-integration VERSION 0.8.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "windows-taskbar-integration can only be built on Windows.")
endif()

set(WINDOWS_TASKBAR_INTEGRATION_ARCH
    "${CMAKE_VS_PLATFORM_NAME}"
    CACHE STRING "Target architecture"
)
if(NOT WINDOWS_TASKBAR_INTEGRATION_ARCH)
    set(WINDOWS_TASKBAR_INTEGRATION_ARCH "${CMAKE_SYSTEM_PROCESSOR}")
endif()
string(TOLOWER "${WINDOWS_TASKBAR_INTEGRATION_ARCH}" _taskbar_arch)
if(_taskbar_arch STREQUAL "win32" OR _taskbar_arch MATCHES "^(x86|i[3-6]86)$")
    set(WINDOWS_TASKBAR_INTEGRATION_ARCH "x86")
elseif(_taskbar_arch MATCHES "^(x64|amd64|x86_64)$")
    set(WINDOWS_TASKBAR_INTEGRATION_ARCH "x64")
elseif(_taskbar_arch MATCHES "^(arm64|aarch64)$")
    set(WINDOWS_TASKBAR_INTEGRATION_ARCH "arm64")
else()
    message(FATAL_ERROR "Unsupported target architecture: ${WINDOWS_TASKBAR_INTEGRATION_ARCH}")
endif()

# C++20 required
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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
target_compile_features(windows-taskbar-integration PUBLIC cxx_std_20)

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
    target_compile_options(windows-taskbar-integration PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(windows-taskbar-integration PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

# Optional: Build examples
option(BUILD_EXAMPLES "Build example programs" ON)
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# Optional: Build tests
include(CTest)
if(BUILD_TESTING)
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

include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/windows-taskbar-integrationConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/windows-taskbar-integrationConfig.cmake"
    INSTALL_DESTINATION lib/cmake/windows-taskbar-integration
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/windows-taskbar-integrationConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/windows-taskbar-integrationConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/windows-taskbar-integrationConfigVersion.cmake"
    DESTINATION lib/cmake/windows-taskbar-integration
)

install(FILES
    README.md
    LICENSE
    CHANGELOG.md
    DESTINATION share/doc/windows-taskbar-integration
)

set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_NAME "windows-taskbar-integration")
set(CPACK_PACKAGE_VENDOR "Strg-Alt-Entf-0x00")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME
    "windows-taskbar-integration-${PROJECT_VERSION}-${WINDOWS_TASKBAR_INTEGRATION_ARCH}"
)
include(CPack)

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
message(STATUS "Architecture:   ${WINDOWS_TASKBAR_INTEGRATION_ARCH}")
message(STATUS "Build Examples: ${BUILD_EXAMPLES}")
message(STATUS "Build Tests:    ${BUILD_TESTING}")
message(STATUS "========================================")
message(STATUS "")
