#include "taskbar_integration_impl.h"
#include <comdef.h>
#include <new>

namespace windows_platform {

// ========== Factory ==========

std::unique_ptr<TaskbarIntegration> TaskbarIntegration::create(HWND hwnd) noexcept {
    if (!hwnd || !IsWindow(hwnd)) {
        return nullptr;
    }

    std::unique_ptr<TaskbarIntegrationImpl> impl(
        new (std::nothrow) TaskbarIntegrationImpl(hwnd)
    );
    if (!impl || !impl->isInitialized()) {
        return nullptr;
    }

    return impl;
}

// ========== Implementation ==========

TaskbarIntegrationImpl::TaskbarIntegrationImpl(HWND hwnd) noexcept
    : hwnd_(hwnd)
{
    auto result = initializeCOM();
    initialized_ = result.success;
}

TaskbarIntegrationImpl::~TaskbarIntegrationImpl() {
    if (taskbarList3_) {
        clearProgress();
        clearOverlay();
        clearThumbnailButtons();
    }

    if (comInitialized_) {
        CoUninitialize();
    }
}

ErrorInfo TaskbarIntegrationImpl::initializeCOM() noexcept {
    // Initialize COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to initialize COM");
    }
    comInitialized_ = SUCCEEDED(hr);

    // Create ITaskbarList3
    hr = CoCreateInstance(
        CLSID_TaskbarList,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&taskbarList3_)
    );
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to create ITaskbarList3");
    }

    // Initialize taskbar list
    hr = taskbarList3_->HrInit();
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to initialize taskbar list");
    }

    // Try to get ITaskbarList4 (Windows 7+)
    taskbarList3_.As(&taskbarList4_);
    // ITaskbarList4 is optional, don't fail if unavailable

    return ErrorInfo::ok();
}

// ========== Progress Bar ==========

ErrorInfo TaskbarIntegrationImpl::setProgress(uint8_t percent) noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    ULONGLONG completed = percent;
    ULONGLONG total = 100;
    
    HRESULT hr = taskbarList3_->SetProgressValue(hwnd_, completed, total);
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to set progress value");
    }

    return ErrorInfo::ok();
}

ErrorInfo TaskbarIntegrationImpl::setProgressState(ProgressState state) noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    TBPFLAG flag;
    switch (state) {
        case ProgressState::NoProgress:
            flag = TBPF_NOPROGRESS;
            break;
        case ProgressState::Indeterminate:
            flag = TBPF_INDETERMINATE;
            break;
        case ProgressState::Normal:
            flag = TBPF_NORMAL;
            break;
        case ProgressState::Error:
            flag = TBPF_ERROR;
            break;
        case ProgressState::Paused:
            flag = TBPF_PAUSED;
            break;
        default:
            return ErrorInfo::error(static_cast<uint32_t>(E_INVALIDARG), "Invalid progress state");
    }

    HRESULT hr = taskbarList3_->SetProgressState(hwnd_, flag);
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to set progress state");
    }

    return ErrorInfo::ok();
}

ErrorInfo TaskbarIntegrationImpl::clearProgress() noexcept {
    return setProgressState(ProgressState::NoProgress);
}

// ========== Icon Overlay ==========

ErrorInfo TaskbarIntegrationImpl::setOverlay(HICON icon, const std::wstring& description) noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    if (!icon) {
        return ErrorInfo::error(static_cast<uint32_t>(E_INVALIDARG), "Invalid icon handle");
    }

    HRESULT hr = taskbarList3_->SetOverlayIcon(
        hwnd_,
        icon,
        description.c_str()
    );
    
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to set overlay icon");
    }

    return ErrorInfo::ok();
}

ErrorInfo TaskbarIntegrationImpl::clearOverlay() noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    HRESULT hr = taskbarList3_->SetOverlayIcon(hwnd_, nullptr, L"");
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to clear overlay icon");
    }

    return ErrorInfo::ok();
}

// ========== Thumbnail Toolbar ==========

ErrorInfo TaskbarIntegrationImpl::addThumbnailButton(
    HICON icon,
    const std::wstring& tooltip,
    std::function<void()> callback
) noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(E_NOT_VALID_STATE, "Taskbar not initialized");
    }

    if (buttons_.size() >= 7) {
        return ErrorInfo::error(static_cast<uint32_t>(E_FAIL), "Maximum 7 buttons allowed");
    }

    ThumbnailButton button;
    button.icon = icon;
    button.tooltip = tooltip;
    button.callback = std::move(callback);
    button.enabled = true;
    button.id = getNextButtonId();

    buttons_.push_back(std::move(button));

    return updateThumbnailToolbar();
}

ErrorInfo TaskbarIntegrationImpl::updateThumbnailButton(size_t index, HICON icon) noexcept {
    if (index >= buttons_.size()) {
        return ErrorInfo::error(static_cast<uint32_t>(E_INVALIDARG), "Invalid button index");
    }

    buttons_[index].icon = icon;
    return updateThumbnailToolbar();
}

ErrorInfo TaskbarIntegrationImpl::setThumbnailButtonEnabled(size_t index, bool enabled) noexcept {
    if (index >= buttons_.size()) {
        return ErrorInfo::error(static_cast<uint32_t>(E_INVALIDARG), "Invalid button index");
    }

    buttons_[index].enabled = enabled;
    return updateThumbnailToolbar();
}

ErrorInfo TaskbarIntegrationImpl::clearThumbnailButtons() noexcept {
    buttons_.clear();
    
    if (taskbarList3_) {
        // Send empty button array to clear
        HRESULT hr = taskbarList3_->ThumbBarSetImageList(hwnd_, nullptr);
        if (FAILED(hr)) {
            return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to clear thumbnail buttons");
        }
    }

    return ErrorInfo::ok();
}

ErrorInfo TaskbarIntegrationImpl::updateThumbnailToolbar() noexcept {
    if (!taskbarList3_ || buttons_.empty()) {
        return ErrorInfo::ok();
    }

    // Create THUMBBUTTON array
    std::vector<THUMBBUTTON> thumbButtons;
    thumbButtons.reserve(buttons_.size());

    for (const auto& button : buttons_) {
        THUMBBUTTON tb = {};
        tb.dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS;
        tb.iId = button.id;
        tb.hIcon = button.icon;
        
        // Copy tooltip (max 259 chars + null terminator)
        wcsncpy_s(tb.szTip, button.tooltip.c_str(), _TRUNCATE);
        
        tb.dwFlags = button.enabled ? THBF_ENABLED : THBF_DISABLED;

        thumbButtons.push_back(tb);
    }

    // Add buttons to taskbar
    HRESULT hr = taskbarList3_->ThumbBarAddButtons(
        hwnd_,
        static_cast<UINT>(thumbButtons.size()),
        thumbButtons.data()
    );

    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to add thumbnail buttons");
    }

    return ErrorInfo::ok();
}

bool TaskbarIntegrationImpl::handleButtonClick(WPARAM wParam) {
    uint32_t buttonId = LOWORD(wParam);

    for (const auto& button : buttons_) {
        if (button.id == buttonId && button.callback) {
            button.callback();
            return true;
        }
    }

    return false;
}

// ========== Thumbnail Preview ==========

ErrorInfo TaskbarIntegrationImpl::setThumbnailClip(RECT clipRect) noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    HRESULT hr = taskbarList3_->SetThumbnailClip(hwnd_, &clipRect);
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to set thumbnail clip");
    }

    return ErrorInfo::ok();
}

ErrorInfo TaskbarIntegrationImpl::clearThumbnailClip() noexcept {
    if (!taskbarList3_) {
        return ErrorInfo::error(static_cast<uint32_t>(E_NOT_VALID_STATE), "Taskbar not initialized");
    }

    HRESULT hr = taskbarList3_->SetThumbnailClip(hwnd_, nullptr);
    if (FAILED(hr)) {
        return ErrorInfo::error(static_cast<uint32_t>(hr), "Failed to clear thumbnail clip");
    }

    return ErrorInfo::ok();
}

} // namespace windows_platform
