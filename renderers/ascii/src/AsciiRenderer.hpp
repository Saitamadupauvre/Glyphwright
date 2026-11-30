#pragma once
#include <string>
#include <vector>
#include "gw/IRenderer.hpp"

namespace gw {

class AsciiRenderer : public IRenderer {
public:
    bool init(RendererRect rect) override;
    void shutdown() override;
    void setRect(RendererRect rect) override;
    void beginFrame() override;
    void drawBatch(const DrawCommand* commands, size_t count) override;
    void endFrame() override;
    const char* frameText() const override { return _text.c_str(); }

private:
    struct Cell {
        bool filled = false;
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
    };

    void fillRect(const DrawCommand& command);

    std::vector<Cell> _cells;
    std::string _text;
    uint32_t _width = 0;
    uint32_t _height = 0;
};

} // namespace gw
