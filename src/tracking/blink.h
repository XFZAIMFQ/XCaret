#pragma once
#include "tracking.h"
#include <vector>
#include <cstdint>
namespace xc {
std::vector<RECT> stems(const uint32_t* pixels, int width, int height, int dpi);
struct BlinkTracker {
    struct Candidate {
        RECT box;
        bool present;
        ULONGLONG changed;
        unsigned transitions;
    };
    std::vector<Candidate> candidates;
    RECT confirmed{};
    ULONGLONG confirmedAt{};
    Location update(const std::vector<RECT>& lines, ULONGLONG now);
};
Location weixinCaret(Target t);
} // namespace xc
