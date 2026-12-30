#pragma once
#include <iostream>
#include <cstdlib>

// Тест всегда выполняется, даже в режиме Release.
inline void check(bool result, const char* message) {
    if (!result) {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
