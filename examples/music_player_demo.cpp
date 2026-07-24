/**
 * Music Player Demo - Windows Taskbar Integration
 * 
 * Demonstrates all features:
 * - Progress bar (song position)
 * - Icon overlay (Play/Pause badge)
 * - Thumbnail buttons (Prev/Play/Next)
 * 
 * Note: You must provide your own icon files!
 */

#include <taskbar_integration/taskbar_integration.h>
#include <Windows.h>
#include <iostream>
#include <thread>
#include <chrono>

using namespace windows_platform;

// Simulated player state
struct PlayerState {
    bool playing = false;
    int position = 0;  // seconds
    int duration = 240; // 4 minutes
};

PlayerState g_player;
std::unique_ptr<TaskbarIntegration> g_taskbar;

// TODO: Load your actual icons here
// These would come from your app's resources (.rc file)
// Example:
// HICON g_playBadge = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_PLAY_BADGE));
// HICON g_pauseBadge = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_PAUSE_BADGE));

void updateProgress() {
    if (!g_taskbar || !g_player.playing) return;

    // Calculate progress percentage
    uint8_t percent = (g_player.position * 100) / g_player.duration;
    
    g_taskbar->setProgress(percent);
    g_taskbar->setProgressState(ProgressState::Normal);
    
    std::cout << "[Progress] " << g_player.position << "s / " 
              << g_player.duration << "s (" << (int)percent << "%)\n";
}

void updateOverlay() {
    if (!g_taskbar) return;

    if (g_player.playing) {
        // TODO: Use your actual play badge icon
        // g_taskbar->setOverlay(g_playBadge, L"Playing");
        std::cout << "[Overlay] Playing badge set\n";
    } else {
        // TODO: Use your actual pause badge icon
        // g_taskbar->setOverlay(g_pauseBadge, L"Paused");
        std::cout << "[Overlay] Paused badge set\n";
    }
}

void togglePlayPause() {
    g_player.playing = !g_player.playing;
    std::cout << "[Player] " << (g_player.playing ? "Playing" : "Paused") << "\n";
    
    updateOverlay();
    
    if (!g_player.playing) {
        g_taskbar->setProgressState(ProgressState::Paused);
    }
}

void previous() {
    std::cout << "[Player] Previous track\n";
    g_player.position = 0;
    updateProgress();
}

void next() {
    std::cout << "[Player] Next track\n";
    g_player.position = 0;
    updateProgress();
}

// Message loop to handle button clicks
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND: {
            // Handle thumbnail button clicks
            auto* impl = reinterpret_cast<TaskbarIntegrationImpl*>(g_taskbar.get());
            if (impl && impl->handleButtonClick(wParam)) {
                return 0;
            }
            break;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int main() {
    std::cout << "========================================\n";
    std::cout << "Music Player - Taskbar Integration Demo\n";
    std::cout << "========================================\n\n";

    // Create invisible window (needed for taskbar)
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"TaskbarDemo";
    RegisterClassEx(&wc);

    HWND hwnd = CreateWindowEx(
        0, L"TaskbarDemo", L"Music Player Demo",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 300,
        NULL, NULL, GetModuleHandle(NULL), NULL
    );

    if (!hwnd) {
        std::cerr << "[ERROR] Failed to create window\n";
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);

    // Create taskbar integration
    g_taskbar = TaskbarIntegration::create(hwnd);
    if (!g_taskbar) {
        std::cerr << "[ERROR] Failed to create taskbar integration\n";
        return 1;
    }

    std::cout << "[OK] Taskbar integration created\n\n";

    // Add thumbnail buttons
    // TODO: Use your actual icon handles
    /*
    g_taskbar->addThumbnailButton(g_prevIcon, L"Previous", previous);
    g_taskbar->addThumbnailButton(g_playIcon, L"Play/Pause", togglePlayPause);
    g_taskbar->addThumbnailButton(g_nextIcon, L"Next", next);
    std::cout << "[OK] Thumbnail buttons added\n\n";
    */

    std::cout << "Instructions:\n";
    std::cout << "- Hover over taskbar icon to see preview window\n";
    std::cout << "- Click buttons in preview to control playback\n";
    std::cout << "- Watch progress bar in taskbar icon\n";
    std::cout << "- Watch overlay badge change (Play/Pause)\n\n";

    std::cout << "Starting playback simulation...\n\n";

    // Start "playback"
    togglePlayPause();

    // Simulation loop
    std::thread([&]() {
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            
            if (g_player.playing) {
                g_player.position++;
                if (g_player.position >= g_player.duration) {
                    g_player.position = 0;
                    next();
                }
                updateProgress();
            }
        }
    }).detach();

    // Message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
