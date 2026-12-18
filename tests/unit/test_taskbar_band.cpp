#include <taskbar_integration/taskbar_band_host.h>

#include <cmath>
#include <iostream>
#include <limits>

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        ++failures;
    }
}

windows_platform::TaskbarLayoutInput standardInput() {
    windows_platform::TaskbarLayoutInput input{};
    input.monitorRect = {0, 0, 1920, 1080};
    input.taskbarRect = {0, 1032, 1920, 48};
    input.trayRect = {1680, 1032, 240, 48};
    input.leftOccupiedPx = 64;
    return input;
}

void testStandardGeometry() {
    using namespace windows_platform;
    auto input = standardInput();

    input.position = TaskbarBandPosition::Left;
    const auto left = computeTaskbarBandGeometry(input);
    check(left.screenRect.valid(), "standard left placement is valid");
    check(left.screenRect.x >= 72, "standard left placement leaves room for the Start button");
    check(left.screenRect.right() <= input.trayRect.x - 8, "standard left placement avoids tray");

    input.position = TaskbarBandPosition::Right;
    const auto right = computeTaskbarBandGeometry(input);
    check(right.screenRect.valid(), "standard right placement is valid");
    check(right.screenRect.x >= left.screenRect.x, "right placement is not left of left placement");
    check(right.screenRect.right() <= input.trayRect.x - 8, "right placement avoids tray");
}

void testHighDpiGeometry() {
    using namespace windows_platform;
    auto input = standardInput();
    input.monitorRect = {0, 0, 3840, 2160};
    input.taskbarRect = {0, 2112, 3840, 48};
    input.trayRect = {3400, 2112, 440, 48};
    input.leftOccupiedPx = 96;
    input.dpiScale = 1.5;

    const auto atOneAndHalf = computeTaskbarBandGeometry(input);
    check(atOneAndHalf.screenRect.width == 474, "150% DPI scales the requested width");
    check(atOneAndHalf.screenRect.height <= input.taskbarRect.height, "150% placement fits taskbar height");

    input.dpiScale = 2.0;
    input.taskbarRect = {0, 2096, 3840, 64};
    input.trayRect = {3360, 2096, 480, 64};
    input.leftOccupiedPx = 128;
    const auto atTwo = computeTaskbarBandGeometry(input);
    check(atTwo.screenRect.width == 632, "200% DPI scales the requested width");
    check(atTwo.screenRect.height <= input.taskbarRect.height, "200% placement fits taskbar height");
}

void testWidgetsAndNarrowTaskbar() {
    using namespace windows_platform;
    auto input = standardInput();
    input.leftOccupiedPx = 164;
    const auto widgets = computeTaskbarBandGeometry(input);
    check(widgets.screenRect.x >= 172, "placement leaves room for the Windows widgets area");

    input.monitorRect = {0, 0, 1920, 1080};
    input.taskbarRect = {0, 1032, 500, 48};
    input.trayRect = {360, 1032, 140, 48};
    input.leftOccupiedPx = 164;
    const auto narrow = computeTaskbarBandGeometry(input);
    check(narrow.screenRect.valid(), "narrow taskbar still provides usable space");
    check(narrow.screenRect.x >= 172, "narrow placement does not overlap occupied controls");
    check(narrow.screenRect.right() <= 352, "narrow placement stays before the tray");
    check(narrow.screenRect.width == 180, "narrow placement clamps to available width");
}

void testCrowdedTaskbarRemainsVisible() {
    using namespace windows_platform;
    auto input = standardInput();
    input.leftOccupiedPx = 1850;

    const auto crowded = computeTaskbarBandGeometry(input);
    check(crowded.screenRect.valid(), "crowded taskbar keeps a visible fallback placement");
    check(crowded.screenRect.width == 316, "crowded fallback preserves the requested widget width");
    check(crowded.screenRect.x == 8, "crowded fallback uses the taskbar's available span");
}

void testAutoHideAndFloatingFallback() {
    using namespace windows_platform;
    auto input = standardInput();
    input.taskbarRect = {0, 1079, 1920, 48};
    const auto hidden = computeTaskbarBandGeometry(input);
    check(hidden.taskbarHidden, "off-screen auto-hide taskbar is detected");
    check(!hidden.screenRect.valid(), "auto-hide taskbar has no visible placement");

    input = standardInput();
    input.floatingFallback = true;
    const auto bottomFallback = computeTaskbarBandGeometry(input);
    check(bottomFallback.floatingFallback, "bottom fallback is marked as floating");
    check(
        bottomFallback.screenRect.bottom() <= input.taskbarRect.y,
        "bottom fallback is anchored above the taskbar"
    );

    input.monitorRect = {0, 0, 1920, 1080};
    input.taskbarRect = {0, 0, 1920, 48};
    input.trayRect = {1680, 0, 240, 48};
    const auto topFallback = computeTaskbarBandGeometry(input);
    check(
        topFallback.screenRect.y >= input.taskbarRect.bottom(),
        "top fallback is anchored below the taskbar"
    );
}

void testInvalidInputsAreBounded() {
    using namespace windows_platform;
    auto input = standardInput();
    input.dpiScale = std::numeric_limits<double>::quiet_NaN();
    input.desiredWidthDp = (std::numeric_limits<int>::max)();
    const auto result = computeTaskbarBandGeometry(input);
    check(std::isfinite(result.dpiScale), "non-finite DPI uses a safe default");
    check(result.screenRect.valid(), "extreme requested width remains safely bounded");
    check(
        result.screenRect.right() <= input.trayRect.x - 8,
        "extreme requested width still respects the tray"
    );

    const TaskbarRectPx overflowingRect{
        (std::numeric_limits<int>::max)() - 3,
        0,
        100,
        10
    };
    check(
        overflowingRect.right() == (std::numeric_limits<int>::max)(),
        "rectangle edge calculation saturates instead of overflowing"
    );
}

void testHostLifecycle() {
    using namespace windows_platform;
    check(TaskbarBandHost::isSupportedOnPlatform(), "host is available on Windows");

    ErrorInfo error;
    auto host = TaskbarBandHost::create({}, &error);
    check(host != nullptr, "host factory creates an initially hidden host");
    check(static_cast<bool>(error), "successful factory reports success");
    if (!host) {
        return;
    }
    check(!host->isVisible(), "new host is initially hidden");
    check(static_cast<bool>(host->setVisible(false)), "hiding an already hidden host succeeds");
    check(!host->setDesiredSizeDp(0, 40), "invalid dimensions are rejected");
    check(!host->setPosition(static_cast<TaskbarBandPosition>(255)), "invalid position is rejected");
}

} // namespace

int main() {
    testStandardGeometry();
    testHighDpiGeometry();
    testWidgetsAndNarrowTaskbar();
    testCrowdedTaskbarRemainsVisible();
    testAutoHideAndFloatingFallback();
    testInvalidInputsAreBounded();
    testHostLifecycle();

    if (failures != 0) {
        std::cerr << "[FAIL] " << failures << " taskbar band test(s) failed\n";
        return 1;
    }
    std::cout << "[PASS] Taskbar band geometry and lifecycle tests passed.\n";
    return 0;
}
