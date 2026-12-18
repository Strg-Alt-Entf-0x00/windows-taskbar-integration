#include <taskbar_integration/taskbar_band_host.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <exception>
#include <limits>
#include <new>
#include <string>
#include <utility>

#ifdef _WIN32
#include <windowsx.h>
#include <shellapi.h>
#endif

namespace windows_platform {
namespace {

int clampToInt(int64_t value) noexcept {
    return static_cast<int>(std::clamp<int64_t>(
        value,
        std::numeric_limits<int>::min(),
        std::numeric_limits<int>::max()
    ));
}

int scaledPx(int dp, double dpiScale) noexcept {
    const double scaled = static_cast<double>(dp) * dpiScale;
    return clampToInt(static_cast<int64_t>(std::llround(scaled)));
}

double normalizedDpi(double dpiScale) noexcept {
    if (!std::isfinite(dpiScale) || dpiScale <= 0.1) {
        return 1.0;
    }
    return std::clamp(dpiScale, 0.75, 4.0);
}

} // namespace

int TaskbarRectPx::right() const noexcept {
    return clampToInt(static_cast<int64_t>(x) + width);
}

int TaskbarRectPx::bottom() const noexcept {
    return clampToInt(static_cast<int64_t>(y) + height);
}

bool TaskbarRectPx::valid() const noexcept {
    return width > 0 && height > 0;
}

TaskbarBandPlacement computeTaskbarBandGeometry(const TaskbarLayoutInput& input) noexcept {
    TaskbarBandPlacement result{};
    const double dpi = normalizedDpi(input.dpiScale);
    result.dpiScale = dpi;
    result.floatingFallback = input.floatingFallback;

    const TaskbarRectPx& monitor = input.monitorRect;
    const TaskbarRectPx& taskbar = input.taskbarRect;
    if (!taskbar.valid()) {
        result.taskbarHidden = true;
        return result;
    }

    if (monitor.valid()) {
        const int64_t visibleWidth = std::max<int64_t>(
            0,
            std::min<int64_t>(monitor.right(), taskbar.right()) -
                std::max<int64_t>(monitor.x, taskbar.x)
        );
        const int64_t visibleHeight = std::max<int64_t>(
            0,
            std::min<int64_t>(monitor.bottom(), taskbar.bottom()) -
                std::max<int64_t>(monitor.y, taskbar.y)
        );
        if (visibleWidth < scaledPx(24, dpi) || visibleHeight < scaledPx(12, dpi)) {
            result.taskbarHidden = true;
            return result;
        }
    }

    constexpr int kMaxDesiredDp = 8192;
    const int marginX = scaledPx(8, dpi);
    const int minWidth = scaledPx(132, dpi);
    const int requestedWidth = std::max(
        minWidth,
        scaledPx(std::clamp(input.desiredWidthDp, 1, kMaxDesiredDp), dpi)
    );
    const int requestedHeight = scaledPx(std::clamp(input.desiredHeightDp, 1, kMaxDesiredDp), dpi);

    const bool horizontal = taskbar.width >= taskbar.height;
    const bool taskbarAtTop =
        monitor.valid() && horizontal &&
        static_cast<int64_t>(taskbar.y) - monitor.y <
            static_cast<int64_t>(monitor.bottom()) - taskbar.bottom();

    int bandHeight = requestedHeight;
    if (horizontal && !input.floatingFallback) {
        const int maxEmbeddedHeight =
            std::max(scaledPx(26, dpi), taskbar.height - scaledPx(6, dpi));
        bandHeight = std::min(requestedHeight, maxEmbeddedHeight);
    }

    int64_t leftBound = static_cast<int64_t>(taskbar.x) + marginX;
    int64_t rightBound = static_cast<int64_t>(taskbar.right()) - marginX;
    if (input.leftOccupiedPx > 0) {
        leftBound = std::max(
            leftBound,
            static_cast<int64_t>(taskbar.x) + input.leftOccupiedPx + marginX
        );
    }
    if (input.trayRect.valid() &&
        input.trayRect.x > taskbar.x &&
        input.trayRect.x < taskbar.right()) {
        rightBound = std::min(rightBound, static_cast<int64_t>(input.trayRect.x) - marginX);
    }

    int64_t availableWidth = std::max<int64_t>(0, rightBound - leftBound);
    int64_t usableLeft = leftBound;
    int64_t usableRight = rightBound;
    int64_t bandWidth = 0;
    if (availableWidth >= minWidth) {
        bandWidth = std::min<int64_t>(requestedWidth, availableWidth);
    } else if (taskbar.width > marginX * 2) {
        const int64_t taskbarWidth = static_cast<int64_t>(taskbar.width) - marginX * 2;
        bandWidth = std::min<int64_t>(requestedWidth, std::max<int64_t>(minWidth, taskbarWidth));
        usableLeft = static_cast<int64_t>(taskbar.x) + marginX;
        usableRight = static_cast<int64_t>(taskbar.right()) - marginX;
        availableWidth = std::max<int64_t>(0, usableRight - usableLeft);
    }
    if (bandWidth <= 0 || availableWidth <= 0) {
        return result;
    }

    int64_t screenX = usableLeft;
    if (input.position == TaskbarBandPosition::Right) {
        screenX = std::max(usableLeft, usableRight - bandWidth);
    } else {
        screenX = std::min(
            usableLeft,
            std::max(static_cast<int64_t>(taskbar.x) + marginX, usableRight - bandWidth)
        );
    }

    int64_t screenY = static_cast<int64_t>(taskbar.y) +
        std::max(0, (taskbar.height - bandHeight) / 2);
    if (input.floatingFallback) {
        const int gap = scaledPx(4, dpi);
        screenY = taskbarAtTop
            ? static_cast<int64_t>(taskbar.bottom()) + gap
            : static_cast<int64_t>(taskbar.y) - bandHeight - gap;
    }

    if (monitor.valid()) {
        const int safetyMarginX = scaledPx(4, dpi);
        const int safetyMarginY = scaledPx(2, dpi);
        const int64_t maxX = std::max<int64_t>(
            static_cast<int64_t>(monitor.x) + safetyMarginX,
            static_cast<int64_t>(monitor.right()) - bandWidth - safetyMarginX
        );
        const int64_t maxY = std::max<int64_t>(
            static_cast<int64_t>(monitor.y) + safetyMarginY,
            static_cast<int64_t>(monitor.bottom()) - bandHeight - safetyMarginY
        );
        screenX = std::clamp(
            screenX,
            static_cast<int64_t>(monitor.x) + safetyMarginX,
            maxX
        );
        screenY = std::clamp(
            screenY,
            static_cast<int64_t>(monitor.y) + safetyMarginY,
            maxY
        );
    }

    result.screenRect = TaskbarRectPx{
        clampToInt(screenX),
        clampToInt(screenY),
        clampToInt(bandWidth),
        bandHeight
    };
    result.localX = clampToInt(screenX - taskbar.x);
    result.localY = clampToInt(screenY - taskbar.y);
    result.taskbarHidden = false;
    return result;
}

#ifdef _WIN32
namespace {

constexpr wchar_t kWindowClassName[] = L"WindowsPlatform_TaskbarBandHost_v1";
constexpr UINT_PTR kRetryTimerId = 1;
constexpr UINT kRetryIntervalMs = 1000;

ErrorInfo win32Error(const char* operation, DWORD code = GetLastError()) {
    if (code == ERROR_SUCCESS) {
        code = ERROR_GEN_FAILURE;
    }
    return ErrorInfo::error(
        code,
        std::string(operation) + " failed with Win32 error " + std::to_string(code)
    );
}

void logError(const ErrorInfo& error) noexcept {
    if (!error.success) {
        OutputDebugStringA(("windows-taskbar-integration: " + error.message + "\n").c_str());
    }
}

template <typename Callback, typename... Args>
void invokeCallback(const Callback& callback, Args&&... args) noexcept {
    if (!callback) {
        return;
    }
    try {
        callback(std::forward<Args>(args)...);
    } catch (const std::exception& exception) {
        OutputDebugStringA(
            ("windows-taskbar-integration callback threw: " +
             std::string(exception.what()) + "\n").c_str()
        );
    } catch (...) {
        OutputDebugStringA("windows-taskbar-integration callback threw an unknown exception\n");
    }
}

double queryWindowDpiScale(HWND hwnd) noexcept {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")
    );
    if (getDpiForWindow && hwnd) {
        const UINT dpi = getDpiForWindow(hwnd);
        if (dpi >= 72 && dpi <= 480) {
            return normalizedDpi(static_cast<double>(dpi) / 96.0);
        }
    }

    HDC screenDc = GetDC(nullptr);
    if (!screenDc) {
        return 1.0;
    }
    const int dpiX = GetDeviceCaps(screenDc, LOGPIXELSX);
    ReleaseDC(nullptr, screenDc);
    return normalizedDpi(static_cast<double>(dpiX) / 96.0);
}

bool isFullscreenAppActive() noexcept {
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
        return state == QUNS_RUNNING_D3D_FULL_SCREEN ||
            state == QUNS_PRESENTATION_MODE;
    }
    return false;
}

DWORD queryExplorerAdvancedDword(const wchar_t* valueName, DWORD defaultValue) noexcept {
    DWORD value = defaultValue;
    DWORD valueSize = sizeof(value);
    const LONG status = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
        valueName,
        RRF_RT_REG_DWORD,
        nullptr,
        &value,
        &valueSize
    );
    return status == ERROR_SUCCESS ? value : defaultValue;
}

TaskbarRectPx fromWinRect(const RECT& rect) noexcept {
    return TaskbarRectPx{
        rect.left,
        rect.top,
        clampToInt(static_cast<int64_t>(rect.right) - rect.left),
        clampToInt(static_cast<int64_t>(rect.bottom) - rect.top)
    };
}

} // namespace

class TaskbarBandHostImpl final : public TaskbarBandHost {
public:
    explicit TaskbarBandHostImpl(TaskbarBandCallbacks callbacks)
        : callbacks_(std::move(callbacks)),
          ownerThreadId_(GetCurrentThreadId()) {}

    ~TaskbarBandHostImpl() override {
        if (ownerThreadId_ == GetCurrentThreadId()) {
            shutdown();
        } else if (hwnd_ || watcherWindow_) {
            OutputDebugStringW(
                L"windows-taskbar-integration: host destroyed from a non-owner thread\n"
            );
        }
    }

    ErrorInfo initialize() noexcept {
        if (!ensureClassRegistered()) {
            return win32Error("RegisterClassExW");
        }

        taskbarCreatedMessage_ = RegisterWindowMessageW(L"TaskbarCreated");
        if (taskbarCreatedMessage_ == 0) {
            return win32Error("RegisterWindowMessageW");
        }

        watcherWindow_ = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kWindowClassName,
            L"Windows Taskbar Widget Monitor",
            WS_POPUP,
            0,
            0,
            1,
            1,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            this
        );
        if (!watcherWindow_) {
            return win32Error("CreateWindowExW(taskbar watcher)");
        }
        return createHostWindow();
    }

    ErrorInfo setVisible(bool visible) noexcept override {
        if (const ErrorInfo threadError = checkOwnerThread(); !threadError) {
            return threadError;
        }
        if (!visible) {
            requestedVisible_ = false;
            if (hwnd_) {
                KillTimer(hwnd_, kRetryTimerId);
                ShowWindow(hwnd_, SW_HIDE);
                actualVisible_ = false;
                clearHover();
            }
            if (watcherWindow_) {
                KillTimer(watcherWindow_, kRetryTimerId);
            }
            return ErrorInfo::ok();
        }
        if (!hwnd_) {
            requestedVisible_ = true;
            const ErrorInfo createError = createHostWindow();
            if (!createError) {
                scheduleRetry();
                return createError;
            }
        }
        if (requestedVisible_ == visible && actualVisible_ == visible) {
            return ErrorInfo::ok();
        }

        requestedVisible_ = visible;
        return refreshPlacementImpl(false);
    }

    bool isVisible() const noexcept override {
        return actualVisible_;
    }

    ErrorInfo setDesiredSizeDp(int widthDp, int heightDp) noexcept override {
        if (const ErrorInfo threadError = checkOwnerThread(); !threadError) {
            return threadError;
        }
        if (widthDp < 1 || widthDp > 8192 || heightDp < 1 || heightDp > 8192) {
            return ErrorInfo::error(
                ERROR_INVALID_PARAMETER,
                "Taskbar host dimensions must be between 1 and 8192 DIPs"
            );
        }
        if (desiredWidthDp_ == widthDp && desiredHeightDp_ == heightDp) {
            return ErrorInfo::ok();
        }
        desiredWidthDp_ = widthDp;
        desiredHeightDp_ = heightDp;
        return refreshPlacementImpl(true);
    }

    ErrorInfo setPosition(TaskbarBandPosition position) noexcept override {
        if (const ErrorInfo threadError = checkOwnerThread(); !threadError) {
            return threadError;
        }
        if (position != TaskbarBandPosition::Left &&
            position != TaskbarBandPosition::Right) {
            return ErrorInfo::error(ERROR_INVALID_PARAMETER, "Invalid taskbar position");
        }
        if (position_ == position) {
            return ErrorInfo::ok();
        }
        position_ = position;
        return refreshPlacementImpl(true);
    }

    ErrorInfo refreshPlacement() noexcept override {
        if (const ErrorInfo threadError = checkOwnerThread(); !threadError) {
            return threadError;
        }
        return refreshPlacementImpl(false);
    }

    ErrorInfo presentFrame(
        const uint8_t* bgraPremultiplied,
        int widthPx,
        int heightPx
    ) noexcept override {
        if (const ErrorInfo threadError = checkOwnerThread(); !threadError) {
            return threadError;
        }
        if (!hwnd_ || !bgraPremultiplied || widthPx <= 0 || heightPx <= 0) {
            return ErrorInfo::error(ERROR_INVALID_PARAMETER, "Invalid frame or uninitialized host");
        }
        if (!requestedVisible_ || !actualVisible_) {
            return ErrorInfo::error(ERROR_NOT_READY, "Taskbar host is not currently visible");
        }
        if (widthPx != placement_.screenRect.width ||
            heightPx != placement_.screenRect.height) {
            return ErrorInfo::error(
                ERROR_INVALID_PARAMETER,
                "Frame dimensions must match the current physical-pixel placement"
            );
        }
        const size_t width = static_cast<size_t>(widthPx);
        const size_t height = static_cast<size_t>(heightPx);
        if (width > std::numeric_limits<size_t>::max() / 4u / height) {
            return ErrorInfo::error(ERROR_ARITHMETIC_OVERFLOW, "Frame size overflows size_t");
        }
        DWORD surfaceError = ERROR_SUCCESS;
        if (!ensureSurface(widthPx, heightPx, surfaceError)) {
            return win32Error("CreateDIBSection", surfaceError);
        }

        std::memcpy(surface_.pixels, bgraPremultiplied, width * height * 4u);
        DWORD blitError = ERROR_SUCCESS;
        if (tryBlit(blitError)) {
            return ErrorInfo::ok();
        }

        if (embedded_ && !floatingFallback_) {
            if (!switchToFloatingFallback()) {
                return win32Error("SwitchToFloatingFallback");
            }
            const ErrorInfo placementError = refreshPlacementImpl(true);
            if (!placementError) {
                return placementError;
            }
            if (tryBlit(blitError)) {
                return ErrorInfo::ok();
            }
        }
        return win32Error("UpdateLayeredWindow", blitError);
    }

    TaskbarBandPlacement placement() const noexcept override {
        return placement_;
    }

    bool isEmbeddedInTaskbar() const noexcept override {
        return embedded_;
    }

    bool isUsingFloatingFallback() const noexcept override {
        return floatingFallback_;
    }

private:
    struct DibSurface {
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ previousBitmap = nullptr;
        uint8_t* pixels = nullptr;
        int width = 0;
        int height = 0;
    };

    ErrorInfo checkOwnerThread() const noexcept {
        if (ownerThreadId_ != GetCurrentThreadId()) {
            return ErrorInfo::error(
                ERROR_INVALID_THREAD_ID,
                "Taskbar host methods must be called from the creating thread"
            );
        }
        return ErrorInfo::ok();
    }

    bool ensureClassRegistered() const noexcept {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSEXW existing{};
        existing.cbSize = sizeof(existing);
        if (GetClassInfoExW(instance, kWindowClassName, &existing)) {
            return existing.lpfnWndProc == &TaskbarBandHostImpl::windowProc;
        }

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_DBLCLKS;
        windowClass.lpfnWndProc = &TaskbarBandHostImpl::windowProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.lpszClassName = kWindowClassName;
        if (RegisterClassExW(&windowClass) != 0) {
            return true;
        }
        return GetLastError() == ERROR_CLASS_ALREADY_EXISTS &&
            GetClassInfoExW(instance, kWindowClassName, &existing) &&
            existing.lpfnWndProc == &TaskbarBandHostImpl::windowProc;
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        auto* self = reinterpret_cast<TaskbarBandHostImpl*>(
            GetWindowLongPtrW(hwnd, GWLP_USERDATA)
        );
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            self = static_cast<TaskbarBandHostImpl*>(create->lpCreateParams);
            SetLastError(ERROR_SUCCESS);
            const LONG_PTR previous = SetWindowLongPtrW(
                hwnd,
                GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(self)
            );
            if (previous == 0 && GetLastError() != ERROR_SUCCESS) {
                return FALSE;
            }
            return TRUE;
        }
        if (!self) {
            return DefWindowProcW(hwnd, message, wParam, lParam);
        }
        if (self->taskbarCreatedMessage_ != 0 &&
            message == self->taskbarCreatedMessage_ &&
            hwnd == self->watcherWindow_) {
            self->handleTaskbarCreated();
            return 0;
        }

        switch (message) {
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            case WM_ERASEBKGND:
                return 1;
            case WM_NCHITTEST:
                return HTCLIENT;
            case WM_MOUSEMOVE: {
                if (!self->hoverTracked_) {
                    TRACKMOUSEEVENT tracking{};
                    tracking.cbSize = sizeof(tracking);
                    tracking.dwFlags = TME_LEAVE;
                    tracking.hwndTrack = hwnd;
                    self->hoverTracked_ = TrackMouseEvent(&tracking) != FALSE;
                    if (!self->hovered_) {
                        self->hovered_ = true;
                        invokeCallback(self->callbacks_.onHoverChanged, true);
                    }
                }
                invokeCallback(
                    self->callbacks_.onMouseMove,
                    GET_X_LPARAM(lParam),
                    GET_Y_LPARAM(lParam)
                );
                return 0;
            }
            case WM_MOUSELEAVE:
                self->clearHover();
                return 0;
            case WM_LBUTTONUP:
                invokeCallback(
                    self->callbacks_.onLeftClick,
                    GET_X_LPARAM(lParam),
                    GET_Y_LPARAM(lParam)
                );
                return 0;
            case WM_MBUTTONUP:
                invokeCallback(self->callbacks_.onMiddleClick);
                return 0;
            case WM_RBUTTONUP: {
                POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                if (ClientToScreen(hwnd, &point)) {
                    invokeCallback(self->callbacks_.onRightClick, point.x, point.y);
                } else {
                    self->logResult(win32Error("ClientToScreen"));
                }
                return 0;
            }
            case WM_MOUSEWHEEL:
                invokeCallback(
                    self->callbacks_.onMouseWheel,
                    GET_WHEEL_DELTA_WPARAM(wParam)
                );
                return 0;
            case WM_DISPLAYCHANGE:
            case WM_DPICHANGED:
            case WM_SETTINGCHANGE:
                self->logResult(self->refreshPlacementImpl(false));
                return 0;
            case WM_TIMER:
                if (wParam == kRetryTimerId) {
                    if (!self->hwnd_) {
                        const ErrorInfo createResult = self->createHostWindow();
                        if (!createResult) {
                            self->logResult(createResult);
                            self->scheduleRetry();
                            return 0;
                        }
                        if (self->watcherWindow_) {
                            KillTimer(self->watcherWindow_, kRetryTimerId);
                        }
                    }
                    const ErrorInfo result = self->refreshPlacementImpl(false);
                    if (result && self->actualVisible_) {
                        KillTimer(hwnd, kRetryTimerId);
                        if (self->hwnd_ && self->hwnd_ != hwnd) {
                            KillTimer(self->hwnd_, kRetryTimerId);
                        }
                        if (self->watcherWindow_ && self->watcherWindow_ != hwnd) {
                            KillTimer(self->watcherWindow_, kRetryTimerId);
                        }
                    } else if (result && !self->requestedVisible_) {
                        KillTimer(hwnd, kRetryTimerId);
                    } else {
                        self->logResult(result);
                    }
                }
                return 0;
            case WM_NCDESTROY:
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
                if (hwnd == self->hwnd_) {
                    self->hwnd_ = nullptr;
                    self->actualVisible_ = false;
                    self->embedded_ = false;
                    self->shellTrayWindow_ = nullptr;
                    self->releaseSurface();
                    self->clearHover();
                    if (!self->shuttingDown_) {
                        self->scheduleRetry();
                    }
                }
                if (hwnd == self->watcherWindow_) {
                    self->watcherWindow_ = nullptr;
                }
                break;
            default:
                break;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    void logResult(const ErrorInfo& result) const noexcept {
        if (!result) {
            logError(result);
        }
    }

    void clearHover() noexcept {
        hoverTracked_ = false;
        if (hovered_) {
            hovered_ = false;
            invokeCallback(callbacks_.onHoverChanged, false);
        }
    }

    void scheduleRetry() noexcept {
        HWND timerWindow = hwnd_ ? hwnd_ : watcherWindow_;
        if (requestedVisible_ && timerWindow &&
            SetTimer(timerWindow, kRetryTimerId, kRetryIntervalMs, nullptr) == 0) {
            logError(win32Error("SetTimer"));
        }
    }

    ErrorInfo createHostWindow() noexcept {
        if (hwnd_ && IsWindow(hwnd_)) {
            return ErrorInfo::ok();
        }
        hwnd_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kWindowClassName,
            L"Windows Taskbar Widget",
            WS_POPUP | WS_CLIPSIBLINGS,
            0,
            0,
            1,
            1,
            nullptr,
            nullptr,
            GetModuleHandleW(nullptr),
            this
        );
        if (!hwnd_) {
            return win32Error("CreateWindowExW(taskbar host)");
        }
        embedded_ = false;
        floatingFallback_ = false;
        return ErrorInfo::ok();
    }

    void handleTaskbarCreated() noexcept {
        shellTrayWindow_ = nullptr;
        embedded_ = false;
        floatingFallback_ = false;
        if (!hwnd_ || !IsWindow(hwnd_)) {
            hwnd_ = nullptr;
            logResult(createHostWindow());
        }
        if (hwnd_) {
            logResult(refreshPlacementImpl(true));
        } else {
            scheduleRetry();
        }
    }

    void hideWindow() noexcept {
        if (hwnd_ && actualVisible_) {
            ShowWindow(hwnd_, SW_HIDE);
            actualVisible_ = false;
            clearHover();
        }
    }

    ErrorInfo refreshPlacementImpl(bool forceNotify) noexcept {
        if (!hwnd_) {
            const ErrorInfo createError = createHostWindow();
            if (!createError) {
                scheduleRetry();
                return createError;
            }
        }

        HWND trayWindow = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (!trayWindow || !IsWindow(trayWindow)) {
            hideWindow();
            scheduleRetry();
            return win32Error("FindWindowW(Shell_TrayWnd)", ERROR_NOT_FOUND);
        }

        if (requestedVisible_ && isFullscreenAppActive()) {
            hideWindow();
            scheduleRetry();
            return ErrorInfo::ok();
        }

        if (!floatingFallback_ && !attachEmbedded(trayWindow) &&
            !switchToFloatingFallback()) {
            hideWindow();
            scheduleRetry();
            return win32Error("SwitchToFloatingFallback");
        }

        RECT taskbarRect{};
        if (!GetWindowRect(trayWindow, &taskbarRect)) {
            const DWORD errorCode = GetLastError();
            hideWindow();
            scheduleRetry();
            return win32Error("GetWindowRect(Shell_TrayWnd)", errorCode);
        }

        RECT trayRect{};
        HWND trayNotify = FindWindowExW(trayWindow, nullptr, L"TrayNotifyWnd", nullptr);
        if (trayNotify && IsWindow(trayNotify) && !GetWindowRect(trayNotify, &trayRect)) {
            logError(win32Error("GetWindowRect(TrayNotifyWnd)"));
            trayRect = {};
        }

        const double dpi = queryWindowDpiScale(trayWindow);
        int leftOccupiedPx = scaledPx(64, dpi);
        HWND startButton = FindWindowExW(trayWindow, nullptr, L"Start", nullptr);
        if (startButton && IsWindowVisible(startButton)) {
            RECT startRect{};
            if (GetWindowRect(startButton, &startRect) &&
                startRect.left <= taskbarRect.left + scaledPx(64, dpi)) {
                leftOccupiedPx = std::max(
                    leftOccupiedPx,
                    clampToInt(static_cast<int64_t>(startRect.right) - taskbarRect.left)
                );
            }
        }
        if (queryExplorerAdvancedDword(L"TaskbarAl", 1) == 1 &&
            queryExplorerAdvancedDword(L"TaskbarDa", 0) == 1) {
            leftOccupiedPx = std::max(leftOccupiedPx, scaledPx(168, dpi));
        }

        const HMONITOR monitor = MonitorFromWindow(trayWindow, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        TaskbarRectPx monitorRect{};
        if (monitor && GetMonitorInfoW(monitor, &monitorInfo)) {
            monitorRect = fromWinRect(monitorInfo.rcMonitor);
        }

        TaskbarLayoutInput input{};
        input.monitorRect = monitorRect;
        input.taskbarRect = fromWinRect(taskbarRect);
        input.trayRect = fromWinRect(trayRect);
        input.leftOccupiedPx = leftOccupiedPx;
        input.desiredWidthDp = desiredWidthDp_;
        input.desiredHeightDp = desiredHeightDp_;
        input.dpiScale = dpi;
        input.position = position_;
        input.floatingFallback = floatingFallback_;
        const TaskbarBandPlacement next = computeTaskbarBandGeometry(input);

        if (next.taskbarHidden || !next.screenRect.valid()) {
            placement_ = next;
            hideWindow();
            if (requestedVisible_) {
                scheduleRetry();
            }
            return ErrorInfo::ok();
        }

        const bool changed =
            forceNotify ||
            next.screenRect.x != placement_.screenRect.x ||
            next.screenRect.y != placement_.screenRect.y ||
            next.screenRect.width != placement_.screenRect.width ||
            next.screenRect.height != placement_.screenRect.height ||
            next.localX != placement_.localX ||
            next.localY != placement_.localY ||
            std::fabs(next.dpiScale - placement_.dpiScale) > 0.01 ||
            next.floatingFallback != placement_.floatingFallback;
        placement_ = next;

        const int x = embedded_ ? placement_.localX : placement_.screenRect.x;
        const int y = embedded_ ? placement_.localY : placement_.screenRect.y;
        UINT flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED;
        flags |= requestedVisible_ ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
        if (!SetWindowPos(
                hwnd_,
                embedded_ ? HWND_TOP : HWND_TOPMOST,
                x,
                y,
                placement_.screenRect.width,
                placement_.screenRect.height,
                flags)) {
            const DWORD errorCode = GetLastError();
            scheduleRetry();
            return win32Error("SetWindowPos", errorCode);
        }
        actualVisible_ = requestedVisible_;
        if (actualVisible_) {
            KillTimer(hwnd_, kRetryTimerId);
            if (watcherWindow_) {
                KillTimer(watcherWindow_, kRetryTimerId);
            }
        }
        if (changed) {
            invokeCallback(callbacks_.onGeometryChanged, placement_);
        }
        return ErrorInfo::ok();
    }

    bool attachEmbedded(HWND trayWindow) noexcept {
        if (!hwnd_ || !trayWindow || !IsWindow(trayWindow)) {
            return false;
        }
        if (embedded_ && GetParent(hwnd_) == trayWindow) {
            return true;
        }

        LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
        style &= ~static_cast<LONG_PTR>(WS_POPUP);
        style |= static_cast<LONG_PTR>(WS_CHILD | WS_CLIPSIBLINGS);
        SetLastError(ERROR_SUCCESS);
        SetWindowLongPtrW(hwnd_, GWL_STYLE, style);
        if (GetLastError() != ERROR_SUCCESS) {
            return false;
        }

        LONG_PTR extendedStyle = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        extendedStyle &= ~static_cast<LONG_PTR>(WS_EX_TOPMOST);
        extendedStyle |= static_cast<LONG_PTR>(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE
        );
        SetLastError(ERROR_SUCCESS);
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, extendedStyle);
        if (GetLastError() != ERROR_SUCCESS) {
            return false;
        }
        SetLastError(ERROR_SUCCESS);
        SetParent(hwnd_, trayWindow);
        if (GetLastError() != ERROR_SUCCESS || GetParent(hwnd_) != trayWindow) {
            return false;
        }

        shellTrayWindow_ = trayWindow;
        embedded_ = true;
        floatingFallback_ = false;
        return true;
    }

    bool switchToFloatingFallback() noexcept {
        if (!hwnd_) {
            SetLastError(ERROR_INVALID_STATE);
            return false;
        }
        if (GetParent(hwnd_)) {
            SetLastError(ERROR_SUCCESS);
            const HWND previousParent = SetParent(hwnd_, nullptr);
            if (!previousParent && GetLastError() != ERROR_SUCCESS) {
                return false;
            }
        }

        LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
        style &= ~static_cast<LONG_PTR>(WS_CHILD);
        style |= static_cast<LONG_PTR>(WS_POPUP | WS_CLIPSIBLINGS);
        SetLastError(ERROR_SUCCESS);
        SetWindowLongPtrW(hwnd_, GWL_STYLE, style);
        if (GetLastError() != ERROR_SUCCESS) {
            return false;
        }

        LONG_PTR extendedStyle = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        extendedStyle |= static_cast<LONG_PTR>(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST
        );
        SetLastError(ERROR_SUCCESS);
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, extendedStyle);
        if (GetLastError() != ERROR_SUCCESS) {
            return false;
        }
        embedded_ = false;
        floatingFallback_ = true;
        return true;
    }

    bool ensureSurface(int width, int height, DWORD& errorCode) noexcept {
        errorCode = ERROR_SUCCESS;
        if (width <= 0 || height <= 0) {
            errorCode = ERROR_INVALID_PARAMETER;
            return false;
        }
        if (surface_.dc && surface_.bitmap && surface_.pixels &&
            surface_.width == width && surface_.height == height) {
            return true;
        }
        releaseSurface();

        HDC screenDc = GetDC(nullptr);
        if (!screenDc) {
            errorCode = GetLastError();
            return false;
        }
        HDC memoryDc = CreateCompatibleDC(screenDc);
        if (!memoryDc) {
            errorCode = GetLastError();
            ReleaseDC(nullptr, screenDc);
            return false;
        }

        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = width;
        bitmapInfo.bmiHeader.biHeight = -height;
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;

        void* pixels = nullptr;
        HBITMAP bitmap = CreateDIBSection(
            screenDc,
            &bitmapInfo,
            DIB_RGB_COLORS,
            &pixels,
            nullptr,
            0
        );
        if (!bitmap || !pixels) {
            errorCode = GetLastError();
        }
        ReleaseDC(nullptr, screenDc);
        if (!bitmap || !pixels) {
            if (bitmap) {
                DeleteObject(bitmap);
            }
            DeleteDC(memoryDc);
            return false;
        }

        HGDIOBJ previousBitmap = SelectObject(memoryDc, bitmap);
        if (!previousBitmap || previousBitmap == HGDI_ERROR) {
            errorCode = GetLastError();
            DeleteObject(bitmap);
            DeleteDC(memoryDc);
            if (errorCode == ERROR_SUCCESS) {
                errorCode = ERROR_INVALID_HANDLE;
            }
            return false;
        }
        surface_ = DibSurface{memoryDc, bitmap, previousBitmap, static_cast<uint8_t*>(pixels), width, height};
        return true;
    }

    void releaseSurface() noexcept {
        if (surface_.dc) {
            if (surface_.previousBitmap) {
                SelectObject(surface_.dc, surface_.previousBitmap);
            }
            if (surface_.bitmap) {
                DeleteObject(surface_.bitmap);
            }
            DeleteDC(surface_.dc);
        }
        surface_ = {};
    }

    bool tryBlit(DWORD& errorCode) noexcept {
        HDC screenDc = GetDC(nullptr);
        if (!screenDc) {
            errorCode = GetLastError();
            return false;
        }
        POINT destination{
            embedded_ ? placement_.localX : placement_.screenRect.x,
            embedded_ ? placement_.localY : placement_.screenRect.y
        };
        SIZE size{surface_.width, surface_.height};
        POINT source{0, 0};
        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = AC_SRC_ALPHA;

        SetLastError(ERROR_SUCCESS);
        const BOOL succeeded = UpdateLayeredWindow(
            hwnd_,
            screenDc,
            &destination,
            &size,
            surface_.dc,
            &source,
            0,
            &blend,
            ULW_ALPHA
        );
        errorCode = succeeded ? ERROR_SUCCESS : GetLastError();
        ReleaseDC(nullptr, screenDc);
        return succeeded != FALSE;
    }

    void shutdown() noexcept {
        shuttingDown_ = true;
        if (hwnd_) {
            KillTimer(hwnd_, kRetryTimerId);
            if (GetParent(hwnd_)) {
                SetParent(hwnd_, nullptr);
            }
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
        if (watcherWindow_) {
            KillTimer(watcherWindow_, kRetryTimerId);
            DestroyWindow(watcherWindow_);
            watcherWindow_ = nullptr;
        }
        releaseSurface();
        shellTrayWindow_ = nullptr;
        requestedVisible_ = false;
        actualVisible_ = false;
        embedded_ = false;
        floatingFallback_ = false;
        clearHover();
    }

    TaskbarBandCallbacks callbacks_;
    const DWORD ownerThreadId_;
    HWND hwnd_ = nullptr;
    HWND watcherWindow_ = nullptr;
    HWND shellTrayWindow_ = nullptr;
    UINT taskbarCreatedMessage_ = 0;
    int desiredWidthDp_ = 316;
    int desiredHeightDp_ = 40;
    TaskbarBandPosition position_ = TaskbarBandPosition::Left;
    bool requestedVisible_ = false;
    bool actualVisible_ = false;
    bool embedded_ = false;
    bool floatingFallback_ = false;
    bool hoverTracked_ = false;
    bool hovered_ = false;
    bool shuttingDown_ = false;
    TaskbarBandPlacement placement_{};
    DibSurface surface_{};
};

std::unique_ptr<TaskbarBandHost> TaskbarBandHost::create(
    TaskbarBandCallbacks callbacks,
    ErrorInfo* error
) noexcept {
    if (error) {
        *error = ErrorInfo::ok();
    }
    try {
        auto host = std::unique_ptr<TaskbarBandHost>(
            new (std::nothrow) TaskbarBandHostImpl(std::move(callbacks))
        );
        if (!host) {
            if (error) {
                *error = ErrorInfo::error(ERROR_NOT_ENOUGH_MEMORY, "Unable to allocate taskbar host");
            }
            return nullptr;
        }
        const ErrorInfo result = static_cast<TaskbarBandHostImpl*>(host.get())->initialize();
        if (!result) {
            if (error) {
                *error = result;
            }
            return nullptr;
        }
        return host;
    } catch (const std::bad_alloc&) {
        if (error) {
            *error = ErrorInfo::error(ERROR_NOT_ENOUGH_MEMORY, "Unable to allocate taskbar host state");
        }
        return nullptr;
    } catch (...) {
        if (error) {
            *error = ErrorInfo::error(ERROR_GEN_FAILURE, "Unexpected taskbar host initialization failure");
        }
        return nullptr;
    }
}

bool TaskbarBandHost::isSupportedOnPlatform() noexcept {
    return true;
}

#else

std::unique_ptr<TaskbarBandHost> TaskbarBandHost::create(
    TaskbarBandCallbacks,
    ErrorInfo* error
) noexcept {
    if (error) {
        *error = ErrorInfo::error(ENOTSUP, "TaskbarBandHost is only available on Windows");
    }
    return nullptr;
}

bool TaskbarBandHost::isSupportedOnPlatform() noexcept {
    return false;
}

#endif

} // namespace windows_platform
