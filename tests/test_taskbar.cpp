// ==============================================================================
// test_taskbar.cpp - Taskbar Integration Unit Tests
// ==============================================================================

#include <taskbar_integration/taskbar_integration.h>
#include <iostream>
#include <windows.h>

int main() {
    std::cout << "Taskbar Integration Tests\n";
    std::cout << "==========================\n\n";
    
    // Get console window handle
    HWND hwnd = GetConsoleWindow();
    
    if (!hwnd) {
        std::cerr << "ERROR: Could not get window handle\n";
        return 1;
    }
    
    std::cout << "[TEST 1] Creating TaskbarIntegration instance...\n";
    try {
        taskbar::TaskbarIntegration taskbar(hwnd);
        std::cout << "  PASS: Instance created successfully\n\n";
        
        std::cout << "[TEST 2] Setting progress bar...\n";
        taskbar.set_progress(50);
        std::cout << "  PASS: Progress set to 50%\n\n";
        
        std::cout << "[TEST 3] Clearing progress bar...\n";
        taskbar.clear_progress();
        std::cout << "  PASS: Progress cleared\n\n";
        
    } catch (const std::exception& ex) {
        std::cerr << "  FAIL: " << ex.what() << "\n";
        return 1;
    }
    
    std::cout << "All tests passed!\n";
    
    return 0;
}
