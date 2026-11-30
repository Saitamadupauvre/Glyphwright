#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "gw/DrawCommand.hpp"

namespace gw {

class DrawBuffer {
public:
    void clear() {
        _commands.clear();
        _layers.clear();
    }

    void push(const DrawCommand& command, int32_t layer = 0) {
        _commands.push_back(command);
        _layers.push_back(layer);
    }

    void sortByLayer() {
        std::vector<size_t> order(_commands.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(),
                         [this](size_t a, size_t b) { return _layers[a] < _layers[b]; });
        _scratchCommands.resize(_commands.size());
        _scratchLayers.resize(_layers.size());
        for (size_t i = 0; i < order.size(); ++i) {
            _scratchCommands[i] = _commands[order[i]];
            _scratchLayers[i] = _layers[order[i]];
        }
        _commands.swap(_scratchCommands);
        _layers.swap(_scratchLayers);
    }

    void translate(float dx, float dy) {
        for (DrawCommand& c : _commands) {
            c.x += dx;
            c.y += dy;
        }
    }

    const DrawCommand* data() const { return _commands.data(); }
    size_t size() const { return _commands.size(); }
    bool empty() const { return _commands.empty(); }
    const DrawCommand& operator[](size_t i) const { return _commands[i]; }

private:
    std::vector<DrawCommand> _commands;
    std::vector<int32_t> _layers;
    std::vector<DrawCommand> _scratchCommands;
    std::vector<int32_t> _scratchLayers;
};

} // namespace gw
