#pragma once

#include "../include/taskbar_integration/taskbar_integration.h"
#include <ShObjIdl.h>
#include <wrl/client.h>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace windows_platform {

/**
 * @brief Thumbnail button data
 */
struct ThumbnailButton {
    HICON icon = nullptr;
    std::wstring tooltip;
    std::function<void()> callback;
    bool enabled = true;
    uint32_t id = 0;
};

/**
 * @brief Implementation class (PIMPL pattern)
 * 
 * Hides COM complexity from public API.
 * Wraps ITaskbarList3/ITaskbarList4 interfaces.
 */
class TaskbarIntegrationImpl : public TaskbarIntegration {
public:
    explicit TaskbarIntegrationImpl(HWND hwnd) noexcept;
    ~TaskbarIntegrationImpl() override;

    // Prevent copying
    TaskbarIntegrationImpl(const TaskbarIntegrationImpl&) = delete;
    TaskbarIntegrationImpl& operator=(const TaskbarIntegrationImpl&) = delete;

    // Progress Bar
    ErrorInfo setProgress(uint8_t percent) noexcept override;
    ErrorInfo setProgressState(ProgressState state) noexcept override;
    ErrorInfo clearProgress() noexcept override;

    // Icon Overlay
    ErrorInfo setOverlay(HICON icon, const std::wstring& description) noexcept override;
    ErrorInfo clearOverlay() noexcept override;

    // Thumbnail Toolbar
    ErrorInfo addThumbnailButton(
        HICON icon,
        const std::wstring& tooltip,
        std::function<void()> callback
    ) noexcept override;
    
    ErrorInfo updateThumbnailButton(size_t index, HICON icon) noexcept override;
    ErrorInfo setThumbnailButtonEnabled(size_t index, bool enabled) noexcept override;
    ErrorInfo clearThumbnailButtons() noexcept override;

    // Thumbnail Preview
    ErrorInfo setThumbnailClip(RECT clipRect) noexcept override;
    ErrorInfo clearThumbnailClip() noexcept override;

    // Message handler for button clicks
    bool handleButtonClick(WPARAM wParam);

    bool isInitialized() const noexcept { return initialized_; }

private:
    ErrorInfo initializeCOM() noexcept;
    ErrorInfo updateThumbnailToolbar() noexcept;
    uint32_t getNextButtonId() noexcept { return nextButtonId_++; }

    HWND hwnd_ = nullptr;
    ComPtr<ITaskbarList3> taskbarList3_;
    ComPtr<ITaskbarList4> taskbarList4_;
    
    std::vector<ThumbnailButton> buttons_;
    uint32_t nextButtonId_ = 1000;
    
    bool initialized_ = false;
    bool comInitialized_ = false;
};

} // namespace windows_platform
