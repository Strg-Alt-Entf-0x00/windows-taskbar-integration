#include <taskbar_integration/taskbar_integration.h>
#include <iostream>

int main() {
    const auto nullHandle =
        windows_platform::TaskbarIntegration::create(nullptr);
    if (nullHandle) {
        std::cerr << "Factory accepted a null window handle\n";
        return 1;
    }

    const auto invalidHandle = windows_platform::TaskbarIntegration::create(
        reinterpret_cast<HWND>(static_cast<std::uintptr_t>(1))
    );
    if (invalidHandle) {
        std::cerr << "Factory accepted an invalid window handle\n";
        return 1;
    }

    std::cout << "Invalid window handles are rejected.\n";
    return 0;
}
