#pragma once

#include "types.h"

#include <Windows.h>

#include <cstdint>
#include <functional>
#include <memory>

namespace windows_platform {

enum class TaskbarBandPosition : uint8_t {
    Left = 0,
    Right = 1,
};

struct TaskbarRectPx {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] int right() const noexcept;
    [[nodiscard]] int bottom() const noexcept;
    [[nodiscard]] bool valid() const noexcept;
};

struct TaskbarLayoutInput {
    TaskbarRectPx monitorRect;
    TaskbarRectPx taskbarRect;
    TaskbarRectPx trayRect;
    int leftOccupiedPx = 0; // Physical pixels reserved at the taskbar's left edge.
    int desiredWidthDp = 316;
    int desiredHeightDp = 40;
    double dpiScale = 1.0;
    TaskbarBandPosition position = TaskbarBandPosition::Left;
    bool floatingFallback = false;
};

struct TaskbarBandPlacement {
    TaskbarRectPx screenRect;
    int localX = 0;
    int localY = 0;
    double dpiScale = 1.0;
    bool taskbarHidden = false;
    bool floatingFallback = false;
};

struct TaskbarBandCallbacks {
    std::function<void(int localX, int localY)> onMouseMove;
    std::function<void(bool hovered)> onHoverChanged;
    std::function<void(int localX, int localY)> onLeftClick;
    std::function<void()> onMiddleClick;
    std::function<void(int screenX, int screenY)> onRightClick;
    std::function<void(int wheelDelta)> onMouseWheel;
    std::function<void(const TaskbarBandPlacement& placement)> onGeometryChanged;
};

[[nodiscard]] TaskbarBandPlacement computeTaskbarBandGeometry(
    const TaskbarLayoutInput& input) noexcept;

/**
 * Hosts an app-rendered BGRA surface beside the Windows taskbar controls.
 *
 * This is a best-effort Windows 10/11 integration. Embedding uses Explorer's
 * internal taskbar window and is not a supported Windows extension point.
 * Create, use, and destroy the host on the same thread. Callbacks also run on
 * that thread; callback exceptions are logged and contained at the Win32
 * window-procedure boundary. Defer destruction of the host until a callback
 * has returned.
 */
class TaskbarBandHost {
public:
    /**
     * Creates an initially hidden host. On failure, returns nullptr and writes
     * a diagnostic to error when supplied. The caller retains ownership of
     * callback state and pixel buffers. Widths below 132 DIPs are laid out at
     * the 132-DIP minimum when space allows. If taskbar controls leave no
     * usable gap, placement falls back to the taskbar's full horizontal span.
     */
    [[nodiscard]] static std::unique_ptr<TaskbarBandHost> create(
        TaskbarBandCallbacks callbacks,
        ErrorInfo* error = nullptr
    ) noexcept;

    virtual ~TaskbarBandHost() = default;

    TaskbarBandHost(const TaskbarBandHost&) = delete;
    TaskbarBandHost& operator=(const TaskbarBandHost&) = delete;

    [[nodiscard]] static bool isSupportedOnPlatform() noexcept;

    virtual ErrorInfo setVisible(bool visible) noexcept = 0;
    [[nodiscard]] virtual bool isVisible() const noexcept = 0;

    virtual ErrorInfo setDesiredSizeDp(int widthDp, int heightDp) noexcept = 0;
    virtual ErrorInfo setPosition(TaskbarBandPosition position) noexcept = 0;
    virtual ErrorInfo refreshPlacement() noexcept = 0;

    /**
     * Presents a top-down, premultiplied BGRA frame. Its dimensions must match
     * placement().screenRect in physical pixels. The caller owns the buffer;
     * it is copied before this method returns.
     */
    virtual ErrorInfo presentFrame(
        const uint8_t* bgraPremultiplied,
        int widthPx,
        int heightPx
    ) noexcept = 0;

    [[nodiscard]] virtual TaskbarBandPlacement placement() const noexcept = 0;
    [[nodiscard]] virtual bool isEmbeddedInTaskbar() const noexcept = 0;
    [[nodiscard]] virtual bool isUsingFloatingFallback() const noexcept = 0;

protected:
    TaskbarBandHost() = default;
};

} // namespace windows_platform
