#include <taskbar_integration/taskbar_band_host.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <commctrl.h>

namespace {

constexpr wchar_t kMainWindowClass[] = L"TaskbarBandDemoWindow";
constexpr wchar_t kFlyoutWindowClass[] = L"TaskbarBandDemoFlyout";
constexpr UINT_PTR kHoverOpenTimer = 1;
constexpr UINT_PTR kFlyoutDismissTimer = 2;
constexpr UINT_PTR kWidgetRenderTimer = 3;
constexpr UINT kHoverOpenDelayMs = 320;
constexpr UINT kFlyoutDismissIntervalMs = 280;
constexpr int kFlyoutWidth = 520;
constexpr int kFlyoutHeight = 360;

enum ControlId : int {
    ThemeButton = 101,
    PositionButton = 102,
    SizeButton = 103,
    ClosePanelButton = 104,
    OpacityTrackbar = 105,
    RoundnessTrackbar = 106,
    OpacityLabel = 107,
    RoundnessLabel = 108,
    ExitDemoButton = 109,
};

struct DemoColor {
    const wchar_t* name;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
};

constexpr std::array<DemoColor, 3> kThemes{{
    {L"Amber", 226, 134, 38},
    {L"Arctic", 47, 177, 220},
    {L"Violet", 188, 94, 204},
}};

constexpr std::array<int, 3> kWidths{{220, 320, 460}};

struct DemoApp {
    HWND window = nullptr;
    HWND flyout = nullptr;
    HWND opacityTrackbar = nullptr;
    HWND roundnessTrackbar = nullptr;
    HWND opacityLabel = nullptr;
    HWND roundnessLabel = nullptr;
    HWND flyoutTitle = nullptr;
    HWND flyoutHint = nullptr;
    HFONT flyoutBodyFont = nullptr;
    HFONT flyoutTitleFont = nullptr;
    std::unique_ptr<windows_platform::TaskbarBandHost> host;
    std::wstring hostStatus = L"Waiting for taskbar placement.";
    double flyoutDpiScale = 1.0;
    int themeIndex = 0;
    int opacity = 220;
    int roundnessDp = 14;
    int positionIndex = 0;
    int sizeIndex = 1;
    bool widgetHovered = false;
    bool flyoutDismissEnabled = false;
};

int scaleDip(int value, double dpiScale) {
    return MulDiv(value, static_cast<int>(std::lround(dpiScale * 96.0)), 96);
}

HFONT createUiFont(int pointSize, double dpiScale, bool bold = false) {
    const int height = -MulDiv(
        pointSize,
        static_cast<int>(std::lround(dpiScale * 96.0)),
        72
    );
    return CreateFontW(
        height,
        0,
        0,
        0,
        bold ? FW_SEMIBOLD : FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Segoe UI"
    );
}

void setControlFont(HWND control, HFONT font) {
    if (control && font) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

bool updateFlyoutFonts(DemoApp& app, double dpiScale);
void layoutFlyoutControls(DemoApp& app);

void reportError(const windows_platform::ErrorInfo& error) {
    if (error) {
        return;
    }
    const std::string message =
        error.message + " (code " + std::to_string(error.errorCode) + ")\n";
    OutputDebugStringA(message.c_str());
}

void updateFlyoutLabels(DemoApp& app) {
    if (!app.flyout) {
        return;
    }
    const std::wstring themeText = L"Color: " + std::wstring(kThemes[app.themeIndex].name);
    const std::wstring positionText =
        app.positionIndex == 0 ? L"Position: Left" : L"Position: Right";
    const std::wstring sizeText =
        L"Size: " + std::to_wstring(kWidths[app.sizeIndex]) + L" DIPs";
    SetWindowTextW(GetDlgItem(app.flyout, ThemeButton), themeText.c_str());
    SetWindowTextW(GetDlgItem(app.flyout, PositionButton), positionText.c_str());
    SetWindowTextW(GetDlgItem(app.flyout, SizeButton), sizeText.c_str());
    if (app.flyoutTitle) {
        setControlFont(app.flyoutTitle, app.flyoutTitleFont);
    }
    if (app.opacityLabel) {
        const std::wstring opacityText =
            L"Opacity: " + std::to_wstring((app.opacity * 100 + 127) / 255) + L"%";
        SetWindowTextW(app.opacityLabel, opacityText.c_str());
    }
    if (app.roundnessLabel) {
        const std::wstring roundnessText =
            L"Round corners: " + std::to_wstring(app.roundnessDp) + L" DIPs";
        SetWindowTextW(app.roundnessLabel, roundnessText.c_str());
    }
    if (app.flyoutHint) {
        SetWindowTextW(app.flyoutHint, app.hostStatus.c_str());
    }
}

void renderWidget(DemoApp& app) {
    if (!app.host) {
        app.hostStatus = L"Taskbar host was not initialized.";
        updateFlyoutLabels(app);
        return;
    }
    if (!app.host->isVisible()) {
        app.hostStatus = L"Host hidden; waiting for a usable taskbar placement.";
        updateFlyoutLabels(app);
        return;
    }
    const auto placement = app.host->placement();
    const int width = placement.screenRect.width;
    const int height = placement.screenRect.height;
    if (width <= 0 || height <= 0) {
        app.hostStatus = L"Host reports visible, but its frame dimensions are invalid.";
        updateFlyoutLabels(app);
        reportError(windows_platform::ErrorInfo::error(
            ERROR_INVALID_DATA,
            "Taskbar widget has invalid frame dimensions"
        ));
        return;
    }

    const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (pixelCount > std::numeric_limits<size_t>::max() / 4u) {
        app.hostStatus = L"Frame dimensions exceed the demo's addressable buffer size.";
        updateFlyoutLabels(app);
        reportError(windows_platform::ErrorInfo::error(
            ERROR_ARITHMETIC_OVERFLOW,
            "Taskbar frame exceeds the demo's addressable buffer size"
        ));
        return;
    }
    std::vector<uint8_t> frame(pixelCount * 4u, 0);
    const double radius = std::min(
        static_cast<double>(app.roundnessDp) * placement.dpiScale,
        static_cast<double>(std::min(width, height)) / 2.0
    );
    const DemoColor& color = kThemes[app.themeIndex];

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double qx = std::abs((static_cast<double>(x) + 0.5) - width / 2.0)
                - (width / 2.0 - radius);
            const double qy = std::abs((static_cast<double>(y) + 0.5) - height / 2.0)
                - (height / 2.0 - radius);
            const double outside = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0));
            const double distance = outside + std::min(std::max(qx, qy), 0.0) - radius;
            const double edgeCoverage = std::clamp(0.5 - distance, 0.0, 1.0);
            const uint8_t alpha = static_cast<uint8_t>(
                std::lround(static_cast<double>(app.opacity) * edgeCoverage)
            );
            const size_t offset =
                (static_cast<size_t>(y) * static_cast<size_t>(width) +
                 static_cast<size_t>(x)) * 4u;
            frame[offset + 0] = static_cast<uint8_t>(
                std::lround(static_cast<double>(color.blue) * alpha / 255.0)
            );
            frame[offset + 1] = static_cast<uint8_t>(
                std::lround(static_cast<double>(color.green) * alpha / 255.0)
            );
            frame[offset + 2] = static_cast<uint8_t>(
                std::lround(static_cast<double>(color.red) * alpha / 255.0)
            );
            frame[offset + 3] = alpha;
        }
    }

    const auto blendWhite = [&](int x, int y, uint8_t coverage) {
        if (x < 0 || y < 0 || x >= width || y >= height) {
            return;
        }
        const size_t offset =
            (static_cast<size_t>(y) * static_cast<size_t>(width) +
             static_cast<size_t>(x)) * 4u;
        const uint8_t sourceAlpha = static_cast<uint8_t>(
            (static_cast<unsigned int>(app.opacity) * coverage + 127u) / 255u
        );
        const unsigned int inverse = 255u - sourceAlpha;
        for (size_t channel = 0; channel < 3; ++channel) {
            frame[offset + channel] = static_cast<uint8_t>(
                sourceAlpha +
                (static_cast<unsigned int>(frame[offset + channel]) * inverse + 127u) / 255u
            );
        }
        frame[offset + 3] = static_cast<uint8_t>(
            sourceAlpha +
            (static_cast<unsigned int>(frame[offset + 3]) * inverse + 127u) / 255u
        );
    };
    const int iconLeft = scaleDip(18, placement.dpiScale);
    const int trackWidth = scaleDip(28, placement.dpiScale);
    const int trackThickness = std::max(1, scaleDip(2, placement.dpiScale));
    const int knobRadius = std::max(2, scaleDip(2, placement.dpiScale));
    const int rowGap = scaleDip(7, placement.dpiScale);
    const int centerY = height / 2;
    const std::array<int, 3> knobPositions{{
        iconLeft + scaleDip(7, placement.dpiScale),
        iconLeft + scaleDip(21, placement.dpiScale),
        iconLeft + scaleDip(14, placement.dpiScale),
    }};
    for (size_t row = 0; row < knobPositions.size(); ++row) {
        const int y = centerY + (static_cast<int>(row) - 1) * rowGap;
        for (int trackY = y - trackThickness / 2;
             trackY <= y + trackThickness / 2;
             ++trackY) {
            for (int x = iconLeft; x <= iconLeft + trackWidth; ++x) {
                blendWhite(x, trackY, 150);
            }
        }
        for (int dy = -knobRadius; dy <= knobRadius; ++dy) {
            for (int dx = -knobRadius; dx <= knobRadius; ++dx) {
                if (dx * dx + dy * dy <= knobRadius * knobRadius) {
                    blendWhite(knobPositions[row] + dx, y + dy, 255);
                }
            }
        }
    }

    const auto result = app.host->presentFrame(frame.data(), width, height);
    reportError(result);
    if (result) {
        app.hostStatus = std::wstring(L"Host visible; ") +
            (app.host->isUsingFloatingFallback() ? L"floating fallback" : L"embedded") +
            L"; frame accepted (" + std::to_wstring(width) + L"x" +
            std::to_wstring(height) + L" px).";
    } else {
        app.hostStatus =
            L"Frame presentation failed (Win32 error " +
            std::to_wstring(result.errorCode) + L").";
    }
    updateFlyoutLabels(app);
}

void applyDemoSettings(DemoApp& app) {
    if (!app.host) {
        return;
    }
    reportError(app.host->setDesiredSizeDp(kWidths[app.sizeIndex], 40));
    reportError(app.host->setPosition(
        app.positionIndex == 0
            ? windows_platform::TaskbarBandPosition::Left
            : windows_platform::TaskbarBandPosition::Right
    ));
    updateFlyoutLabels(app);
    renderWidget(app);
}

void positionFlyout(DemoApp& app, bool show) {
    if (!app.flyout || !app.host || (!show && !IsWindowVisible(app.flyout))) {
        return;
    }
    const auto placement = app.host->placement();
    const bool anchorToWidget = placement.screenRect.valid();
    const double scale = anchorToWidget &&
            placement.dpiScale >= 0.75 && placement.dpiScale <= 5.0
        ? placement.dpiScale
        : 1.0;
    if (std::abs(scale - app.flyoutDpiScale) > 0.001) {
        if (updateFlyoutFonts(app, scale)) {
            layoutFlyoutControls(app);
        }
    }
    const int width = scaleDip(kFlyoutWidth, scale);
    const int height = scaleDip(kFlyoutHeight, scale);
    const int gap = scaleDip(8, scale);

    RECT anchorRect{};
    if (anchorToWidget) {
        anchorRect = RECT{
            placement.screenRect.x,
            placement.screenRect.y,
            placement.screenRect.right(),
            placement.screenRect.bottom()
        };
    } else {
        POINT cursor{};
        if (!GetCursorPos(&cursor)) {
            reportError(windows_platform::ErrorInfo::error(
                GetLastError(),
                "Unable to locate the taskbar flyout"
            ));
            return;
        }
        anchorRect = RECT{cursor.x, cursor.y, cursor.x + 1, cursor.y + 1};
    }
    const POINT anchor{
        anchorRect.left + (anchorRect.right - anchorRect.left) / 2,
        anchorRect.top + (anchorRect.bottom - anchorRect.top) / 2
    };
    const HMONITOR monitor = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (!monitor || !GetMonitorInfoW(monitor, &monitorInfo)) {
        reportError(windows_platform::ErrorInfo::error(
            GetLastError(),
            "Unable to determine the monitor for the taskbar flyout"
        ));
        return;
    }

    const RECT& screen = monitorInfo.rcMonitor;
    int x = anchorRect.left + ((anchorRect.right - anchorRect.left) - width) / 2;
    int y = anchorRect.top + ((anchorRect.bottom - anchorRect.top) - height) / 2;
    if (anchorToWidget) {
        x = placement.screenRect.x + (placement.screenRect.width - width) / 2;
        y = placement.screenRect.y - height - gap;
        if (anchor.y < screen.top + (screen.bottom - screen.top) / 2) {
            y = placement.screenRect.bottom() + gap;
        }
    } else {
        x = anchor.x - width / 2;
        y = anchor.y - height - gap;
        if (y < screen.top + gap) {
            y = anchor.y + gap;
        }
    }
    const int minX = static_cast<int>(screen.left) + gap;
    const int minY = static_cast<int>(screen.top) + gap;
    const int maxX = std::max(minX, static_cast<int>(screen.right) - width - gap);
    const int maxY = std::max(minY, static_cast<int>(screen.bottom) - height - gap);
    x = std::clamp(x, minX, maxX);
    y = std::clamp(y, minY, maxY);
    SetWindowPos(
        app.flyout,
        HWND_TOPMOST,
        x,
        y,
        width,
        height,
        SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_NOZORDER)
    );
}

void updateFlyoutPosition(DemoApp& app) {
    positionFlyout(app, false);
}

void showFlyout(DemoApp& app, bool dismissOnLeave = true) {
    const bool wasVisible = app.flyout && IsWindowVisible(app.flyout);
    if (!app.flyout) {
        const auto placement = app.host ? app.host->placement()
                                        : windows_platform::TaskbarBandPlacement{};
        app.flyoutDpiScale = placement.screenRect.valid() &&
                placement.dpiScale >= 0.75 && placement.dpiScale <= 5.0
            ? placement.dpiScale
            : 1.0;
        app.flyout = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
            kFlyoutWindowClass,
            L"Taskbar Widget Demo",
            WS_POPUP | WS_BORDER,
            0,
            0,
            scaleDip(kFlyoutWidth, app.flyoutDpiScale),
            scaleDip(kFlyoutHeight, app.flyoutDpiScale),
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            &app
        );
        if (!app.flyout) {
            MessageBoxW(
                nullptr,
                L"The taskbar demo could not create its settings panel.",
                L"Taskbar widget demo",
                MB_OK | MB_ICONERROR
            );
            return;
        }
    }
    updateFlyoutLabels(app);
    positionFlyout(app, true);
    ShowWindow(app.flyout, SW_SHOW);
    UpdateWindow(app.flyout);
    if (!IsWindowVisible(app.flyout)) {
        MessageBoxW(
            nullptr,
            L"The settings panel was created but Windows did not make it visible.",
            L"Taskbar widget demo",
            MB_OK | MB_ICONERROR
        );
        return;
    }
    if (!wasVisible) {
        app.flyoutDismissEnabled = dismissOnLeave;
    }
    if (app.flyoutDismissEnabled) {
        SetTimer(app.window, kFlyoutDismissTimer, kFlyoutDismissIntervalMs, nullptr);
    } else {
        KillTimer(app.window, kFlyoutDismissTimer);
    }
}

void hideFlyout(DemoApp& app) {
    KillTimer(app.window, kHoverOpenTimer);
    KillTimer(app.window, kFlyoutDismissTimer);
    app.flyoutDismissEnabled = false;
    if (app.flyout) {
        ShowWindow(app.flyout, SW_HIDE);
    }
}

void updateHoverTimers(DemoApp& app, bool hovered) {
    app.widgetHovered = hovered;
    if (hovered) {
        KillTimer(app.window, kFlyoutDismissTimer);
        SetTimer(app.window, kHoverOpenTimer, kHoverOpenDelayMs, nullptr);
    } else {
        KillTimer(app.window, kHoverOpenTimer);
        if (app.flyoutDismissEnabled && app.flyout && IsWindowVisible(app.flyout)) {
            SetTimer(app.window, kFlyoutDismissTimer, kFlyoutDismissIntervalMs, nullptr);
        }
    }
}

bool pointerInsideWidgetOrFlyout(const DemoApp& app) {
    POINT cursor{};
    if (!GetCursorPos(&cursor)) {
        return false;
    }
    if (app.host) {
        const auto placement = app.host->placement();
        const RECT widgetRect{
            placement.screenRect.x,
            placement.screenRect.y,
            placement.screenRect.right(),
            placement.screenRect.bottom()
        };
        if (placement.screenRect.valid() && PtInRect(&widgetRect, cursor)) {
            return true;
        }
    }
    if (app.flyout && IsWindowVisible(app.flyout)) {
        RECT flyoutRect{};
        if (GetWindowRect(app.flyout, &flyoutRect) && PtInRect(&flyoutRect, cursor)) {
            return true;
        }
    }
    return false;
}

bool updateFlyoutFonts(DemoApp& app, double dpiScale) {
    HFONT bodyFont = createUiFont(12, dpiScale);
    HFONT titleFont = createUiFont(16, dpiScale, true);
    if (!bodyFont || !titleFont) {
        if (bodyFont) {
            DeleteObject(bodyFont);
        }
        if (titleFont) {
            DeleteObject(titleFont);
        }
        OutputDebugStringW(L"Failed to create fonts for the taskbar demo flyout.\n");
        return false;
    }

    const HFONT oldBodyFont = app.flyoutBodyFont;
    const HFONT oldTitleFont = app.flyoutTitleFont;
    app.flyoutBodyFont = bodyFont;
    app.flyoutTitleFont = titleFont;
    app.flyoutDpiScale = dpiScale;
    setControlFont(app.opacityLabel, app.flyoutBodyFont);
    setControlFont(app.roundnessLabel, app.flyoutBodyFont);
    setControlFont(app.opacityTrackbar, app.flyoutBodyFont);
    setControlFont(app.roundnessTrackbar, app.flyoutBodyFont);
    if (app.flyout) {
        for (const int id : {
                 ThemeButton,
                 PositionButton,
                 SizeButton,
                 ClosePanelButton,
                 ExitDemoButton,
             }) {
            setControlFont(GetDlgItem(app.flyout, id), app.flyoutBodyFont);
        }
    }
    setControlFont(app.flyoutHint, app.flyoutBodyFont);
    setControlFont(app.flyoutTitle, app.flyoutTitleFont);
    if (oldBodyFont) {
        DeleteObject(oldBodyFont);
    }
    if (oldTitleFont) {
        DeleteObject(oldTitleFont);
    }
    return true;
}

HWND createStatic(
    HWND parent,
    const wchar_t* text,
    int x,
    int y,
    int width,
    int height,
    double dpiScale,
    HFONT font
) {
    HWND control = CreateWindowExW(
        0,
        L"STATIC",
        text,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
        scaleDip(x, dpiScale),
        scaleDip(y, dpiScale),
        scaleDip(width, dpiScale),
        scaleDip(height, dpiScale),
        parent,
        nullptr,
        GetModuleHandleW(nullptr),
        nullptr
    );
    setControlFont(control, font);
    return control;
}

HWND createButton(
    HWND parent,
    const wchar_t* text,
    int id,
    int x,
    int y,
    int width,
    int height,
    double dpiScale,
    HFONT font
) {
    HWND control = CreateWindowExW(
        0,
        L"BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        scaleDip(x, dpiScale),
        scaleDip(y, dpiScale),
        scaleDip(width, dpiScale),
        scaleDip(height, dpiScale),
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr),
        nullptr
    );
    setControlFont(control, font);
    return control;
}

void layoutFlyoutControls(DemoApp& app) {
    if (!app.flyout) {
        return;
    }
    const double scale = app.flyoutDpiScale;
    const auto setBounds = [scale](HWND control, int x, int y, int width, int height) {
        if (control) {
            SetWindowPos(
                control,
                nullptr,
                scaleDip(x, scale),
                scaleDip(y, scale),
                scaleDip(width, scale),
                scaleDip(height, scale),
                SWP_NOZORDER | SWP_NOACTIVATE
            );
        }
    };
    setBounds(app.flyoutTitle, 14, 12, 490, 30);
    setBounds(app.opacityLabel, 14, 62, 126, 28);
    setBounds(app.opacityTrackbar, 150, 52, 354, 46);
    setBounds(app.roundnessLabel, 14, 122, 126, 28);
    setBounds(app.roundnessTrackbar, 150, 112, 354, 46);
    setBounds(GetDlgItem(app.flyout, ThemeButton), 14, 174, 158, 38);
    setBounds(GetDlgItem(app.flyout, PositionButton), 181, 174, 158, 38);
    setBounds(GetDlgItem(app.flyout, SizeButton), 348, 174, 158, 38);
    setBounds(GetDlgItem(app.flyout, ClosePanelButton), 14, 226, 240, 38);
    setBounds(GetDlgItem(app.flyout, ExitDemoButton), 266, 226, 240, 38);
    setBounds(app.flyoutHint, 14, 276, 492, 26);
}

void createFlyoutControls(HWND hwnd, DemoApp& app) {
    updateFlyoutFonts(app, app.flyoutDpiScale);
    app.flyoutTitle = createStatic(
        hwnd,
        L"Taskbar widget settings",
        14,
        12,
        490,
        30,
        app.flyoutDpiScale,
        app.flyoutTitleFont
    );
    app.opacityLabel = createStatic(
        hwnd,
        L"Opacity",
        14,
        62,
        126,
        28,
        app.flyoutDpiScale,
        app.flyoutBodyFont
    );
    app.opacityTrackbar = CreateWindowExW(
        0,
        TRACKBAR_CLASSW,
        L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ,
        scaleDip(150, app.flyoutDpiScale),
        scaleDip(52, app.flyoutDpiScale),
        scaleDip(354, app.flyoutDpiScale),
        scaleDip(46, app.flyoutDpiScale),
        hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(OpacityTrackbar)),
        GetModuleHandleW(nullptr),
        nullptr
    );
    app.roundnessLabel = createStatic(
        hwnd,
        L"Round corners",
        14,
        122,
        126,
        28,
        app.flyoutDpiScale,
        app.flyoutBodyFont
    );
    app.roundnessTrackbar = CreateWindowExW(
        0,
        TRACKBAR_CLASSW,
        L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ,
        scaleDip(150, app.flyoutDpiScale),
        scaleDip(112, app.flyoutDpiScale),
        scaleDip(354, app.flyoutDpiScale),
        scaleDip(46, app.flyoutDpiScale),
        hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(RoundnessTrackbar)),
        GetModuleHandleW(nullptr),
        nullptr
    );
    if (app.opacityTrackbar) {
        SendMessageW(app.opacityTrackbar, TBM_SETRANGE, TRUE, MAKELONG(35, 255));
        SendMessageW(app.opacityTrackbar, TBM_SETPOS, TRUE, app.opacity);
        setControlFont(app.opacityTrackbar, app.flyoutBodyFont);
    }
    if (app.roundnessTrackbar) {
        SendMessageW(app.roundnessTrackbar, TBM_SETRANGE, TRUE, MAKELONG(0, 22));
        SendMessageW(app.roundnessTrackbar, TBM_SETPOS, TRUE, app.roundnessDp);
        setControlFont(app.roundnessTrackbar, app.flyoutBodyFont);
    }

    createButton(hwnd, L"", ThemeButton, 14, 174, 158, 38, app.flyoutDpiScale, app.flyoutBodyFont);
    createButton(hwnd, L"", PositionButton, 181, 174, 158, 38, app.flyoutDpiScale, app.flyoutBodyFont);
    createButton(hwnd, L"", SizeButton, 348, 174, 158, 38, app.flyoutDpiScale, app.flyoutBodyFont);
    createButton(
        hwnd,
        L"Close settings",
        ClosePanelButton,
        14,
        226,
        240,
        38,
        app.flyoutDpiScale,
        app.flyoutBodyFont
    );
    createButton(
        hwnd,
        L"Exit demo",
        ExitDemoButton,
        266,
        226,
        240,
        38,
        app.flyoutDpiScale,
        app.flyoutBodyFont
    );
    app.flyoutHint = createStatic(
        hwnd,
        L"Hover or click the widget to reopen this panel.",
        14,
        276,
        492,
        26,
        app.flyoutDpiScale,
        app.flyoutBodyFont
    );
    layoutFlyoutControls(app);
}

LRESULT CALLBACK flyoutProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* app = reinterpret_cast<DemoApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        app = static_cast<DemoApp*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->flyout = hwnd;
        createFlyoutControls(hwnd, *app);
        return TRUE;
    }
    if (!app) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_DPICHANGED: {
            const double scale = static_cast<double>(HIWORD(wParam)) / 96.0;
            if (scale >= 0.75 && scale <= 5.0 && updateFlyoutFonts(*app, scale)) {
                layoutFlyoutControls(*app);
                updateFlyoutPosition(*app);
            }
            return 0;
        }
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ThemeButton:
                    app->themeIndex = (app->themeIndex + 1) % static_cast<int>(kThemes.size());
                    applyDemoSettings(*app);
                    return 0;
                case PositionButton:
                    app->positionIndex = 1 - app->positionIndex;
                    applyDemoSettings(*app);
                    return 0;
                case SizeButton:
                    app->sizeIndex = (app->sizeIndex + 1) % static_cast<int>(kWidths.size());
                    applyDemoSettings(*app);
                    return 0;
                case ClosePanelButton:
                    hideFlyout(*app);
                    return 0;
                case ExitDemoButton:
                    if (app->window) {
                        DestroyWindow(app->window);
                    }
                    return 0;
                default:
                    break;
            }
            break;
        case WM_HSCROLL:
            if (reinterpret_cast<HWND>(lParam) == app->opacityTrackbar) {
                app->opacity = static_cast<int>(SendMessageW(app->opacityTrackbar, TBM_GETPOS, 0, 0));
                applyDemoSettings(*app);
                return 0;
            }
            if (reinterpret_cast<HWND>(lParam) == app->roundnessTrackbar) {
                app->roundnessDp = static_cast<int>(
                    SendMessageW(app->roundnessTrackbar, TBM_GETPOS, 0, 0)
                );
                applyDemoSettings(*app);
                return 0;
            }
            break;
        case WM_CLOSE:
            hideFlyout(*app);
            return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            app->flyout = nullptr;
            app->opacityTrackbar = nullptr;
            app->roundnessTrackbar = nullptr;
            app->opacityLabel = nullptr;
            app->roundnessLabel = nullptr;
            app->flyoutTitle = nullptr;
            app->flyoutHint = nullptr;
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT CALLBACK mainWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* app = reinterpret_cast<DemoApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        app = static_cast<DemoApp*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->window = hwnd;
        return TRUE;
    }
    if (!app) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    switch (message) {
        case WM_CREATE:
            return 0;
        case WM_TIMER:
            if (wParam == kWidgetRenderTimer) {
                renderWidget(*app);
                return 0;
            }
            if (wParam == kHoverOpenTimer) {
                KillTimer(hwnd, kHoverOpenTimer);
                if (app->widgetHovered && app->host && app->host->isVisible()) {
                    if (app->flyout && IsWindowVisible(app->flyout)) {
                        positionFlyout(*app, true);
                    } else {
                        showFlyout(*app);
                    }
                }
                return 0;
            }
            if (wParam == kFlyoutDismissTimer) {
                if (app->flyoutDismissEnabled && app->host && app->host->isVisible() &&
                    !pointerInsideWidgetOrFlyout(*app)) {
                    hideFlyout(*app);
                }
                return 0;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, kWidgetRenderTimer);
            hideFlyout(*app);
            if (app->flyout) {
                DestroyWindow(app->flyout);
            }
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            app->window = nullptr;
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool registerWindowClass(
    const wchar_t* className,
    WNDPROC procedure,
    HINSTANCE instance
) {
    WNDCLASSEXW existing{};
    existing.cbSize = sizeof(existing);
    if (GetClassInfoExW(instance, className, &existing)) {
        return existing.lpfnWndProc == procedure;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = procedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = className;
    if (RegisterClassExW(&windowClass)) {
        return true;
    }
    if (GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        existing = {};
        existing.cbSize = sizeof(existing);
        return GetClassInfoExW(instance, className, &existing) &&
            existing.lpfnWndProc == procedure;
    }
    return false;
}

void configureDpiAwareness() {
    if (SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        return;
    }

    const DWORD error = GetLastError();
    if (error == ERROR_ACCESS_DENIED) {
        return;
    }
    if (!SetProcessDPIAware() && GetLastError() != ERROR_ACCESS_DENIED) {
        OutputDebugStringW(L"Failed to enable DPI awareness for the demo window.\n");
    }
}

void releaseDemoFonts(DemoApp& app) {
    for (HFONT font : {
             app.flyoutBodyFont,
             app.flyoutTitleFont,
         }) {
        if (font) {
            DeleteObject(font);
        }
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    configureDpiAwareness();
    INITCOMMONCONTROLSEX commonControls{};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC = ICC_BAR_CLASSES;
    if (!InitCommonControlsEx(&commonControls)) {
        OutputDebugStringW(L"Failed to initialize the common controls library.\n");
        return 1;
    }

    if (!registerWindowClass(kMainWindowClass, &mainWindowProc, instance) ||
        !registerWindowClass(kFlyoutWindowClass, &flyoutProc, instance)) {
        OutputDebugStringW(L"Failed to register the demo window classes.\n");
        return 1;
    }

    DemoApp app;
    windows_platform::TaskbarBandCallbacks callbacks;
    callbacks.onGeometryChanged = [&app](const auto&) {
        renderWidget(app);
        updateFlyoutPosition(app);
    };
    callbacks.onHoverChanged = [&app](bool hovered) {
        if (app.window) {
            updateHoverTimers(app, hovered);
        }
    };
    callbacks.onLeftClick = [&app](int, int) {
        showFlyout(app, false);
    };
    callbacks.onMiddleClick = [&app] {
        app.themeIndex = (app.themeIndex + 1) % static_cast<int>(kThemes.size());
        applyDemoSettings(app);
    };
    callbacks.onRightClick = [&app](int, int) {
        showFlyout(app, false);
    };
    callbacks.onMouseWheel = [&app](int delta) {
        app.opacity = std::clamp(app.opacity + (delta > 0 ? 16 : -16), 35, 255);
        if (app.opacityTrackbar) {
            SendMessageW(app.opacityTrackbar, TBM_SETPOS, TRUE, app.opacity);
        }
        applyDemoSettings(app);
    };

    windows_platform::ErrorInfo hostError;
    app.host = windows_platform::TaskbarBandHost::create(
        std::move(callbacks),
        &hostError
    );
    if (!app.host) {
        reportError(hostError);
        return 1;
    }

    HWND window = CreateWindowExW(
        WS_EX_TOOLWINDOW,
        kMainWindowClass,
        L"",
        WS_POPUP,
        -32000,
        -32000,
        1,
        1,
        nullptr,
        nullptr,
        instance,
        &app
    );
    if (!window) {
        OutputDebugStringW(L"Failed to create the taskbar demo controller window.\n");
        return 1;
    }
    if (!SetTimer(window, kWidgetRenderTimer, 500, nullptr)) {
        reportError(windows_platform::ErrorInfo::error(
            GetLastError(),
            "Unable to start the taskbar widget render timer"
        ));
        DestroyWindow(window);
        releaseDemoFonts(app);
        return 1;
    }

    reportError(app.host->setDesiredSizeDp(kWidths[app.sizeIndex], 40));
    reportError(app.host->setPosition(windows_platform::TaskbarBandPosition::Left));
    reportError(app.host->setVisible(true));
    renderWidget(app);
    showFlyout(app, false);

    MSG message{};
    BOOL messageResult = 0;
    while ((messageResult = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (messageResult == -1) {
        OutputDebugStringW(L"The taskbar demo message loop failed.\n");
        releaseDemoFonts(app);
        return 1;
    }
    releaseDemoFonts(app);
    return static_cast<int>(message.wParam);
}
