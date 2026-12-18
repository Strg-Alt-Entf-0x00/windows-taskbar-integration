# Windows Taskbar Integration

[![Version](https://img.shields.io/badge/version-0.8.0-blue.svg)](https://github.com/Strg-Alt-Entf-0x00/windows-taskbar-integration)
[![License](https://img.shields.io/badge/license-PolyForm%20Noncommercial-blue.svg)](LICENSE)
[![CI](https://github.com/Strg-Alt-Entf-0x00/windows-taskbar-integration/actions/workflows/ci.yml/badge.svg)](https://github.com/Strg-Alt-Entf-0x00/windows-taskbar-integration/actions/workflows/ci.yml)
[![C++](https://img.shields.io/badge/C++-20-orange.svg)](https://isocpp.org/)

C++20 library for Windows taskbar progress, thumbnail toolbars, overlays, and
an optional app-rendered taskbar widget host.

## Features

- Progress state and percentage on a taskbar button
- Overlay icons and thumbnail toolbar buttons with callbacks
- Thumbnail clipping
- Optional taskbar widget host for caller-rendered, premultiplied BGRA frames

## Requirements

- Windows 7 or later for the standard taskbar integration API
- Windows 10 or 11 for the best-effort taskbar widget host
- CMake 3.20 or later
- MSVC with C++20 support and a Windows SDK
- Target architectures: x86 (Win32), x64, and ARM64

## Quick Start

### Building

```powershell
.\build.ps1
.\build.ps1 -Configuration Debug -Architecture x64
.\build.ps1 -Architecture arm64
```

The default architecture is the host architecture. The build script configures,
builds, tests when the target can run on the host, installs, and creates a ZIP
package. It also builds and runs a separate consumer against the installed
CMake package when the target architecture is executable on the host.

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

### Taskbar widget host

`TaskbarBandHost` is a separate, optional API from `TaskbarIntegration`. It
hosts a caller-rendered surface and reports pointer and placement events; it
does not provide an application UI, artwork, playback controls, or a renderer.
If the space between taskbar controls is exhausted, placement falls back to the
taskbar's full horizontal span rather than silently hiding the widget.
The [taskbar band demo](examples/taskbar_band_demo.cpp) opens a live flyout when
you hover over or click its taskbar surface. Use it to change opacity, corner
rounding, color theme, widget size, and left/right placement. The mouse wheel
adjusts opacity and the middle button cycles themes. A single settings window
opens at launch, stays open until closed, and can later be reopened by
hovering over or clicking the widget. On hover, it remains open while the
pointer is over either the widget or panel and closes after it leaves both.
Closing the panel leaves the widget running, while **Exit demo** stops it.
The panel scales its controls for the active monitor's DPI and remains open
while the host retries an unavailable taskbar placement. Its status line
reports whether the host is embedded, using the floating fallback, hidden, or
rejecting the current frame.

```cpp
#include <taskbar_integration/taskbar_band_host.h>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

void showWidget() {
    windows_platform::ErrorInfo error;
    auto host = windows_platform::TaskbarBandHost::create({}, &error);
    if (!host) {
        std::cerr << error.message << '\n';
        return;
    }

    if (const auto result = host->setDesiredSizeDp(320, 40); !result) {
        std::cerr << result.message << '\n';
        return;
    }
    if (const auto result = host->setVisible(true); !result) {
        std::cerr << result.message << '\n';
        return;
    }

    // Send a top-down, premultiplied BGRA frame at the current physical size.
    const auto placement = host->placement();
    if (!placement.screenRect.valid()) {
        std::cerr << "No visible taskbar placement is available yet.\n";
        return;
    }
    const auto width = static_cast<std::size_t>(placement.screenRect.width);
    const auto height = static_cast<std::size_t>(placement.screenRect.height);
    std::vector<uint8_t> pixels(width * height * 4u, 0);
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) {
        pixels[i + 0] = 0x26; // Blue
        pixels[i + 1] = 0x86; // Green
        pixels[i + 2] = 0xE2; // Red
        pixels[i + 3] = 0xFF; // Alpha
    }
    if (const auto result = host->presentFrame(
            pixels.data(),
            placement.screenRect.width,
            placement.screenRect.height
        ); !result) {
        std::cerr << result.message << '\n';
    }
}
```

Create, use, and destroy the host on one UI thread. Callbacks run on that same thread; defer destroying the host until a
callback has returned. The caller owns callback state and frame memory; the
frame is copied before `presentFrame()` returns. Check every returned
`ErrorInfo`.

**Compatibility notice:** Windows does not provide a supported public API for
arbitrary third-party widgets embedded in the taskbar. This host uses Explorer's
internal taskbar window and attempts a floating-window fallback when embedding
is rejected. It is best-effort Windows 10/11 behavior, not a stable Windows
extension point; shell updates may change or break it. The standard
`TaskbarIntegration` COM API remains independent and unchanged. Windows 10 and
11 are the intended targets for the widget host.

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
add_subdirectory(path/to/windows-taskbar-integration)

add_executable(your_app main.cpp)
target_link_libraries(your_app PRIVATE windows-taskbar-integration)
```

For an installed package:

```cmake
find_package(windows-taskbar-integration CONFIG REQUIRED)
target_link_libraries(your_app PRIVATE
    windows-taskbar-integration::windows-taskbar-integration
)
```

## Configuration Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_EXAMPLES` | `ON` | Build example programs |
| `BUILD_TESTING` | `ON` | Build automated tests |

## Examples

See the [music player demo](examples/music_player_demo.cpp) for taskbar progress
and thumbnail toolbar usage, and the
[taskbar widget demo](examples/taskbar_band_demo.cpp) for the optional BGRA host.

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

