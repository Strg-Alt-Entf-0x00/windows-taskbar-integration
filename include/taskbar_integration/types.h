#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace windows_platform {

/**
 * @brief Progress bar state (color/animation)
 */
enum class ProgressState : uint8_t {
    NoProgress = 0,      ///< No progress bar
    Indeterminate = 1,   ///< Animated loading (no percentage)
    Normal = 2,          ///< Green progress bar
    Error = 4,           ///< Red progress bar
    Paused = 8           ///< Yellow progress bar
};

/**
 * @brief Thumbnail button state flags
 */
enum class ButtonState : uint8_t {
    Enabled = 0x00,      ///< Button is clickable
    Disabled = 0x01,     ///< Button is grayed out
    DismissOnClick = 0x02, ///< Close preview on click
    NoBackground = 0x04, ///< No button background
    Hidden = 0x08,       ///< Button is not visible
    NonInteractive = 0x10 ///< Button shown but not clickable
};

/**
 * @brief Error information structure
 */
struct ErrorInfo {
    bool success = false;
    uint32_t errorCode = 0;
    std::string message;

    ErrorInfo() = default;
    
    ErrorInfo(bool s, uint32_t code, std::string msg)
        : success(s), errorCode(code), message(std::move(msg)) {}

    static ErrorInfo ok() {
        return ErrorInfo(true, 0, "Success");
    }

    static ErrorInfo error(uint32_t code, std::string msg) {
        return ErrorInfo(false, code, std::move(msg));
    }

    explicit operator bool() const noexcept {
        return success;
    }
};

} // namespace windows_platform
