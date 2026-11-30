#include "AsciiRenderer.hpp"
#include <algorithm>
#include "gw/CellRect.hpp"

namespace gw {

namespace {

constexpr char kFilledCharacter = '#';

void append_color(std::string& out, uint8_t r, uint8_t g, uint8_t b) {
    out += "\x1b[38;2;";
    out += std::to_string(r);
    out += ';';
    out += std::to_string(g);
    out += ';';
    out += std::to_string(b);
    out += 'm';
}

} // namespace

bool AsciiRenderer::init(RendererRect rect) {
    setRect(rect);
    return true;
}

void AsciiRenderer::shutdown() {
    _cells.clear();
    _text.clear();
    _width = 0;
    _height = 0;
}

void AsciiRenderer::setRect(RendererRect rect) {
    _width = rect.width;
    _height = rect.height;
    _cells.assign(static_cast<size_t>(_width) * _height, Cell{});
    _text.clear();
}

void AsciiRenderer::beginFrame() {
    std::fill(_cells.begin(), _cells.end(), Cell{});
}

void AsciiRenderer::drawBatch(const DrawCommand* commands, size_t count) {
    if (commands == nullptr) return;
    for (size_t i = 0; i < count; ++i) {
        if (commands[i].kind == DrawCommandKind::FilledRect) fillRect(commands[i]);
    }
}

void AsciiRenderer::fillRect(const DrawCommand& command) {
    const CellRect area = to_cell_rect(command, _width, _height);
    for (uint32_t y = area.top; y < area.bottom; ++y) {
        for (uint32_t x = area.left; x < area.right; ++x) {
            _cells[static_cast<size_t>(y) * _width + x] = Cell{true, command.r, command.g, command.b};
        }
    }
}

void AsciiRenderer::endFrame() {
    _text.clear();
    for (uint32_t y = 0; y < _height; ++y) {
        if (y > 0) _text += '\n';
        Cell active;
        for (uint32_t x = 0; x < _width; ++x) {
            const Cell& cell = _cells[static_cast<size_t>(y) * _width + x];
            if (!cell.filled) {
                if (active.filled) _text += "\x1b[0m";
                active = Cell{};
                _text += ' ';
                continue;
            }
            if (!active.filled || active.r != cell.r || active.g != cell.g || active.b != cell.b) {
                append_color(_text, cell.r, cell.g, cell.b);
                active = cell;
            }
            _text += kFilledCharacter;
        }
        if (active.filled) _text += "\x1b[0m";
    }
}

} // namespace gw
