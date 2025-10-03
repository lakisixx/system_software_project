#pragma once
#include <cstdint>
#include <chrono>

inline std::chrono::milliseconds configured_interval(uint32_t val) {
    switch (val) {
        case 0x0: return std::chrono::milliseconds(500);
        case 0x1: return std::chrono::milliseconds(1000);
        case 0x2: return std::chrono::milliseconds(1500);
        case 0x3: return std::chrono::milliseconds(2000);
        case 0x4: return std::chrono::milliseconds(5000);
        case 0x5: return std::chrono::milliseconds(10000);
        case 0x6: return std::chrono::milliseconds(30000);
        case 0x7: return std::chrono::milliseconds(60000);
        default:  return std::chrono::milliseconds::zero();
    }
}
