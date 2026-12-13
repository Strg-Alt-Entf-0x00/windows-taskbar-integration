# Windows Taskbar Integration

[![Version](https://img.shields.io/badge/version-0.7.0-blue.svg)](https://github.com/Strg-Alt-Entf-0x00/windows-taskbar-integration)
[![License](https://img.shields.io/badge/license-Public%20Domain-green.svg)](LICENSE)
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

```bash
# Using the provided build script
build.bat

# Or manually
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

### Basic Usage

```cpp
#include <taskbar_integration/taskbar_integration.h>
#include <windows.h>

int main() {
    // Get window handle
    HWND hwnd = GetConsoleWindow();
    
    // Create taskbar integration
    taskbar::TaskbarIntegration taskbar(hwnd);
    
    // Set progress bar (0-100)
    taskbar.set_progress(50);
    
    // Add thumbnail toolbar buttons
    taskbar.add_button(taskbar::ButtonType::PlayPause, []() {
        // Play/Pause callback
    });
    
    taskbar.add_button(taskbar::ButtonType::Next, []() {
        // Next track callback
    });
    
    taskbar.add_button(taskbar::ButtonType::Previous, []() {
        // Previous track callback
    });
    
    // Update button states
    taskbar.set_button_state(taskbar::ButtonType::PlayPause, 
                             taskbar::ButtonState::Playing);
    
    return 0;
}
```

### Music Player Example

```cpp
#include <taskbar_integration/taskbar_integration.h>

class MusicPlayer {
public:
    MusicPlayer(HWND hwnd) : taskbar_(hwnd) {
        setup_taskbar_controls();
    }
    
private:
    taskbar::TaskbarIntegration taskbar_;
    
    void setup_taskbar_controls() {
        // Add playback controls
        taskbar_.add_button(taskbar::ButtonType::Previous, 
            [this]() { previous_track(); });
            
        taskbar_.add_button(taskbar::ButtonType::PlayPause, 
            [this]() { toggle_playback(); });
            
        taskbar_.add_button(taskbar::ButtonType::Next, 
            [this]() { next_track(); });
    }
    
    void update_progress(double position, double duration) {
        int percent = static_cast<int>((position / duration) * 100);
        taskbar_.set_progress(percent);
    }
    
    void toggle_playback() {
        if (is_playing_) {
            pause();
            taskbar_.set_button_state(taskbar::ButtonType::PlayPause, 
                                      taskbar::ButtonState::Paused);
        } else {
            play();
            taskbar_.set_button_state(taskbar::ButtonType::PlayPause, 
                                      taskbar::ButtonState::Playing);
        }
    }
};
```

## API Reference

### TaskbarIntegration Class

#### Constructor
```cpp
TaskbarIntegration(HWND window_handle);
```

#### Progress Control
```cpp
void set_progress(int percent);        // 0-100
void set_progress_state(ProgressState state);
void clear_progress();
```

Progress states:
- `ProgressState::Normal` - Green progress bar
- `ProgressState::Paused` - Yellow progress bar
- `ProgressState::Error` - Red progress bar
- `ProgressState::Indeterminate` - Animated, no percentage

#### Thumbnail Toolbar
```cpp
void add_button(ButtonType type, std::function<void()> callback);
void remove_button(ButtonType type);
void set_button_state(ButtonType type, ButtonState state);
void set_button_enabled(ButtonType type, bool enabled);
```

Button types:
- `ButtonType::Play`
- `ButtonType::Pause`
- `ButtonType::PlayPause` (automatic icon switching)
- `ButtonType::Stop`
- `ButtonType::Next`
- `ButtonType::Previous`

Button states:
- `ButtonState::Playing`
- `ButtonState::Paused`
- `ButtonState::Stopped`
- `ButtonState::Disabled`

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
- Call `add_button()` after window is created and visible
- Check that COM is initialized in your application

### Progress Bar Not Showing
- Verify window has taskbar icon
- Check progress value is in range 0-100
- Ensure window is not minimized when setting progress

## License

This is free and unencumbered software released into the **public domain**.

Anyone is free to copy, modify, publish, use, compile, sell, or distribute this software, either in source code form or as a compiled binary, for any purpose, commercial or non-commercial, and by any means.

See [LICENSE](LICENSE) or <http://unlicense.org/> for details.

