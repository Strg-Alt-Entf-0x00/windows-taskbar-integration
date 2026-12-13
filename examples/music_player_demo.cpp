#include <taskbar_integration/taskbar_integration.h>

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>

namespace {

constexpr UINT_PTR progressTimerId = 1;
constexpr int trackDurationSeconds = 30;

std::unique_ptr<windows_platform::TaskbarIntegration> taskbar;
int trackPositionSeconds = 0;

bool reportError(const char* operation, const windows_platform::ErrorInfo& result) {
    if (result) {
        return false;
    }

    std::cerr << operation << " failed: " << result.message
              << " (0x" << std::hex << result.errorCode << ")\n";
    return true;
}

LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_TIMER:
            if (wParam == progressTimerId && taskbar) {
                trackPositionSeconds =
                    (trackPositionSeconds + 1) % (trackDurationSeconds + 1);
                const auto percent = static_cast<std::uint8_t>(
                    trackPositionSeconds * 100 / trackDurationSeconds
                );
                if (reportError("setProgress", taskbar->setProgress(percent))) {
                    PostQuitMessage(1);
                }
            }
            return 0;

        case WM_DESTROY:
            KillTimer(window, progressTimerId);
            if (taskbar) {
                reportError("clearProgress", taskbar->clearProgress());
            }
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

} // namespace

int main() {
    const auto instance = GetModuleHandleW(nullptr);
    constexpr wchar_t windowClassName[] = L"TaskbarIntegrationDemo";

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.lpfnWndProc = windowProcedure;
    windowClass.lpszClassName = windowClassName;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);

    if (!RegisterClassExW(&windowClass)) {
        std::cerr << "Failed to register the demo window class.\n";
        return 1;
    }

    const auto window = CreateWindowExW(
        0,
        windowClassName,
        L"Taskbar Integration Demo",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        640,
        360,
        nullptr,
        nullptr,
        instance,
        nullptr
    );
    if (!window) {
        std::cerr << "Failed to create the demo window.\n";
        return 1;
    }

    taskbar = windows_platform::TaskbarIntegration::create(window);
    if (!taskbar) {
        std::cerr << "Failed to initialize taskbar integration.\n";
        DestroyWindow(window);
        return 1;
    }

    if (reportError("setProgressState",
                    taskbar->setProgressState(windows_platform::ProgressState::Normal))) {
        DestroyWindow(window);
        return 1;
    }

    if (!SetTimer(window, progressTimerId, 1000, nullptr)) {
        std::cerr << "Failed to start the progress timer.\n";
        DestroyWindow(window);
        return 1;
    }

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    std::cout << "Progress updates every second. Close the window to exit.\n";

    MSG message{};
    int result = 0;
    while (true) {
        const auto status = GetMessageW(&message, nullptr, 0, 0);
        if (status == -1) {
            std::cerr << "The demo message loop failed.\n";
            result = 1;
            break;
        }
        if (status == 0) {
            break;
        }

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return result;
}
