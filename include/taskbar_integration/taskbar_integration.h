#pragma once

#include "types.h"
#include <Windows.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace windows_platform {

/**
 * @brief Windows Taskbar Integration
 * 
 * Provides native integration with Windows ITaskbarList3/ITaskbarList4:
 * - Progress bar in taskbar icon
 * - Icon overlay badges (Play/Pause/etc.)
 * - Thumbnail toolbar buttons (Preview window controls)
 * - Thumbnail clipping (Custom preview region)
 * 
 * Design:
 * - COM-based (ITaskbarList3/ITaskbarList4)
 * - Icon-agnostic (app provides HICON handles)
 * - Exception-free (ErrorInfo-based errors)
 * - PIMPL pattern (COM complexity hidden)
 * 
 * Usage:
 * @code
 * auto taskbar = TaskbarIntegration::create(hwnd);
 * 
 * // Progress bar
 * taskbar->setProgress(45); // 45%
 * taskbar->setProgressState(ProgressState::Normal);
 * 
 * // Overlay badge
 * HICON playIcon = LoadIcon(hInstance, IDI_PLAY_BADGE);
 * taskbar->setOverlay(playIcon, L"Playing");
 * 
 * // Thumbnail buttons
 * taskbar->addThumbnailButton(prevIcon, L"Previous", [&]{ player->prev(); });
 * taskbar->addThumbnailButton(playIcon, L"Play/Pause", [&]{ player->toggle(); });
 * @endcode
 * 
 * Thread Safety:
 * - NOT thread-safe (COM requirement)
 * - Call all methods from UI thread only
 * - Callbacks fire on UI thread
 */
class TaskbarIntegration {
public:
    /**
     * @brief Create taskbar integration instance
     * @param hwnd Main window handle
     * @return Unique pointer to TaskbarIntegration, or nullptr on failure
     */
    static std::unique_ptr<TaskbarIntegration> create(HWND hwnd) noexcept;

    virtual ~TaskbarIntegration() = default;

    // ========== Progress Bar ==========

    /**
     * @brief Set progress bar value
     * @param percent Progress percentage (0-100)
     * @return ErrorInfo with success status
     * 
     * Shows green progress bar by default.
     * Use setProgressState() to change color.
     */
    virtual ErrorInfo setProgress(uint8_t percent) noexcept = 0;

    /**
     * @brief Set progress bar state/color
     * @param state Progress state (Normal=green, Paused=yellow, Error=red, etc.)
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo setProgressState(ProgressState state) noexcept = 0;

    /**
     * @brief Clear progress bar
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo clearProgress() noexcept = 0;

    // ========== Icon Overlay ==========

    /**
     * @brief Set overlay icon badge
     * @param icon 16x16 icon handle (use LoadIcon() or CreateIconFromResource())
     * @param description Accessibility description (e.g., "Playing", "Paused")
     * @return ErrorInfo with success status
     * 
     * Icon appears as badge overlay on taskbar icon.
     * App must provide icon - library doesn't include assets.
     */
    virtual ErrorInfo setOverlay(HICON icon, const std::wstring& description) noexcept = 0;

    /**
     * @brief Clear overlay icon
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo clearOverlay() noexcept = 0;

    // ========== Thumbnail Toolbar ==========

    /**
     * @brief Add thumbnail toolbar button
     * @param icon Button icon (16x16 recommended)
     * @param tooltip Button tooltip text
     * @param callback Function called when button clicked
     * @return ErrorInfo with success status
     * 
     * Buttons appear in preview window when hovering taskbar icon.
     * Maximum 7 buttons per window.
     */
    virtual ErrorInfo addThumbnailButton(
        HICON icon,
        const std::wstring& tooltip,
        std::function<void()> callback
    ) noexcept = 0;

    /**
     * @brief Update thumbnail button icon
     * @param index Button index (0-based)
     * @param icon New icon handle
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo updateThumbnailButton(size_t index, HICON icon) noexcept = 0;

    /**
     * @brief Enable/disable thumbnail button
     * @param index Button index (0-based)
     * @param enabled True to enable, false to disable (grayed out)
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo setThumbnailButtonEnabled(size_t index, bool enabled) noexcept = 0;

    /**
     * @brief Clear all thumbnail buttons
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo clearThumbnailButtons() noexcept = 0;

    // ========== Thumbnail Preview ==========

    /**
     * @brief Set thumbnail clipping region
     * @param clipRect Rectangle in client coordinates
     * @return ErrorInfo with success status
     * 
     * Shows only specified region in preview.
     * Useful for hiding controls and showing only content.
     */
    virtual ErrorInfo setThumbnailClip(RECT clipRect) noexcept = 0;

    /**
     * @brief Clear thumbnail clipping (show full window)
     * @return ErrorInfo with success status
     */
    virtual ErrorInfo clearThumbnailClip() noexcept = 0;
};

} // namespace windows_platform
