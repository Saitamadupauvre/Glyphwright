#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "gw/DrawCommand.hpp"

namespace gw {

struct CellRect {
    uint32_t left = 0;
    uint32_t top = 0;
    uint32_t right = 0;
    uint32_t bottom = 0;
};

namespace detail {

inline void clip_cell_span(float start, float length, uint32_t limit, uint32_t& begin, uint32_t& end) {
    const double first = std::floor(static_cast<double>(start) + 0.5);
    double last = std::floor(static_cast<double>(start) + static_cast<double>(length) + 0.5);
    if (last <= first) last = first + 1.0;
    const double max = static_cast<double>(limit);
    begin = static_cast<uint32_t>(std::clamp(first, 0.0, max));
    end = static_cast<uint32_t>(std::clamp(last, 0.0, max));
}

} // namespace detail

inline CellRect to_cell_rect(const DrawCommand& command, uint32_t width, uint32_t height) {
    CellRect cells;
    if (!std::isfinite(command.x) || !std::isfinite(command.y) || !std::isfinite(command.w) ||
        !std::isfinite(command.h)) {
        return cells;
    }
    if (command.w <= 0.0f || command.h <= 0.0f || command.a == 0) return cells;
    detail::clip_cell_span(command.x, command.w, width, cells.left, cells.right);
    detail::clip_cell_span(command.y, command.h, height, cells.top, cells.bottom);
    return cells;
}

} // namespace gw
