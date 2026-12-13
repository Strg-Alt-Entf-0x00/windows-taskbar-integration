# Windows Taskbar Integration

[![Version](https://img.shields.io/badge/version-0.7.0-blue.svg)](https://github.com/Strg-Alt-Entf-0x00/windows-taskbar-integration)
[![License](https://img.shields.io/badge/license-PolyForm%20Noncommercial-blue.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C++-20-orange.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/platform-Windows-lightgrey.svg)](https://www.microsoft.com/windows)

C++20 library for Windows taskbar integration with playback controls, progress indicators, and thumbnail toolbars.

## Features

- **Taskbar Buttons** - Play, Pause, Next, Previous transport controls
- **Progress Bar** - Visual playback progress in taskbar icon
- **Thumbnail Toolbar** - Custom buttons in window thumbnail preview
- **Modern C++20** - RAII, smart pointers, and type-safe API
- **COM Integration** - ITaskbarList3 and ITaskbarList4 support
- **State Management** - Automatic button state updates

## Requirements

- **CMake**: 3.20 or higher
- **Compiler**: C++20 support required
  - MSVC 2019 16.11+ (Visual Studio 2019)
  - MSVC 2022 (recommended)
- **Platform**: Windows 7 or higher
- **Windows SDK**: 10.0 or higher

## Quick Start

### Building

```powershell
.\build.ps1
.\build.ps1 -Configuration Debug
```

### Basic Usage

```cpp
#include <taskbar_integration/taskbar_integration.h>
#include <iostream>

int main() {
    HWND hwnd = GetConsoleWindow();
    if (!hwnd) {
        return 1;
    }

    auto taskbar = windows_platform::TaskbarIntegration::create(hwnd);
    if (!taskbar) {
        std::cerr << "Failed to initialize taskbar integration.\n";
        return 1;
    }

    const auto result = taskbar->setProgress(50);
    if (!result) {
        std::cerr << result.message << '\n';
        return 1;
    }

    return 0;
}
```

The [music player demo](examples/music_player_demo.cpp) shows taskbar progress
updates on a native window.

## API Reference

Create an instance for a valid window handle:
```cpp
auto taskbar = windows_platform::TaskbarIntegration::create(hwnd);
```

The factory returns `nullptr` if initialization fails. Methods return
`windows_platform::ErrorInfo`; check the result instead of assuming success.

#### Progress
```cpp
taskbar->setProgress(50);
taskbar->setProgressState(windows_platform::ProgressState::Normal);
taskbar->clearProgress();
```

#### Overlay and thumbnail toolbar
```cpp
taskbar->setOverlay(icon, L"Playing");
taskbar->addThumbnailButton(icon, L"Play/Pause", callback);
taskbar->setThumbnailButtonEnabled(0, false);
taskbar->clearThumbnailButtons();
```

The application supplies and owns the `HICON` handles. The thumbnail toolbar
supports up to seven buttons.

## CMake Integration

```cmake
# In your CMakeLists.txt
add_subdirectory(third-party-cpp/windows-taskbar-integration-0.7.0)

add_executable(your_app main.cpp)
target_link_libraries(your_app PRIVATE windows-taskbar-integration)
```

## Configuration Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_EXAMPLES` | `OFF` | Build example programs |
| `BUILD_TESTING` | `OFF` | Build unit tests |

## Examples

See `examples/music_player_demo.cpp` for a buildable progress-bar example.

The build script compiles the example, runs the taskbar test, and installs the
library and project documentation.

## Project Structure

```
windows-taskbar-integration-0.7.0/
├── include/
│   └── taskbar_integration/
│       ├── taskbar_integration.h
│       └── types.h
├── src/
│   ├── taskbar_integration.cpp
│   └── taskbar_integration_impl.h
├── examples/
│   ├── CMakeLists.txt
│   └── music_player_demo.cpp
├── tests/
│   ├── CMakeLists.txt
│   └── test_taskbar.cpp
├── build.ps1
├── CMakeLists.txt
├── CHANGELOG.md
├── LICENSE
└── README.md
```

## Platform Requirements

### Windows 7+
- ITaskbarList3 for basic functionality
- Progress bars and thumbnail toolbars

### Windows 10+
- Enhanced taskbar features
- Better icon rendering
- Improved state management

## Troubleshooting

### Buttons Not Appearing
- Ensure window handle is valid
- Create the taskbar integration after the window has been created
- Check the returned `ErrorInfo` when a taskbar operation fails

### Progress Bar Not Showing
- Verify window has taskbar icon
- Check progress value is in range 0-100
- Ensure window is not minimized when setting progress

## License

This project is distributed under the
[PolyForm Noncommercial License 1.0.0](LICENSE). Commercial licensing
inquiries can be sent to the
[project owner](https://github.com/Strg-Alt-Entf-0x00).

