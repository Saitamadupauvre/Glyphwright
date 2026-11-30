#include "gw/editor/panels/ViewportPanel.hpp"
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>

namespace gw::editor {

namespace {

size_t utf8Length(unsigned char lead) {
    if ((lead & 0x80) == 0x00) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;
}

std::vector<int> parseSgrValues(std::string_view params) {
    std::vector<int> values{0};
    for (const char c : params) {
        if (c == ';') {
            values.push_back(0);
        } else if (c >= '0' && c <= '9' && values.back() < 1000) {
            values.back() = values.back() * 10 + (c - '0');
        }
    }
    return values;
}

void applySgr(std::string_view params, ViewportCell& style) {
    const std::vector<int> values = parseSgrValues(params);
    for (size_t v = 0; v < values.size(); ++v) {
        const bool isTrueColor = (values[v] == 38 || values[v] == 48) && v + 4 < values.size() && values[v + 1] == 2;
        if (values[v] == 0) {
            style.hasColor = false;
            style.hasBackground = false;
        } else if (isTrueColor && values[v] == 38) {
            style.hasColor = true;
            style.r = static_cast<uint8_t>(values[v + 2]);
            style.g = static_cast<uint8_t>(values[v + 3]);
            style.b = static_cast<uint8_t>(values[v + 4]);
            v += 4;
        } else if (isTrueColor) {
            style.hasBackground = true;
            style.backgroundR = static_cast<uint8_t>(values[v + 2]);
            style.backgroundG = static_cast<uint8_t>(values[v + 3]);
            style.backgroundB = static_cast<uint8_t>(values[v + 4]);
            v += 4;
        } else if (values[v] == 39) {
            style.hasColor = false;
        } else if (values[v] == 49) {
            style.hasBackground = false;
        }
    }
}

class ViewportFrameNode : public ftxui::Node {
public:
    explicit ViewportFrameNode(std::vector<std::vector<ViewportCell>> rows) : _rows(std::move(rows)) {}

    void ComputeRequirement() override {
        requirement_.min_x = 0;
        requirement_.min_y = 0;
        requirement_.flex_grow_x = 1;
        requirement_.flex_grow_y = 1;
    }

    void Render(ftxui::Screen& screen) override {
        const int width = box_.x_max - box_.x_min + 1;
        const int height = box_.y_max - box_.y_min + 1;
        if (width <= 0 || height <= 0) return;

        for (int y = 0; y < height && y < static_cast<int>(_rows.size()); ++y) {
            const auto& row = _rows[y];
            for (int x = 0; x < width && x < static_cast<int>(row.size()); ++x) {
                const ViewportCell& cell = row[x];
                ftxui::Cell& screenCell = screen.PixelAt(box_.x_min + x, box_.y_min + y);
                screenCell.character = cell.character;
                if (cell.hasColor) {
                    screenCell.foreground_color = ftxui::Color(cell.r, cell.g, cell.b);
                }
                if (cell.hasBackground) {
                    screenCell.background_color =
                        ftxui::Color(cell.backgroundR, cell.backgroundG, cell.backgroundB);
                }
            }
        }
    }

private:
    std::vector<std::vector<ViewportCell>> _rows;
};

} // namespace

std::vector<std::vector<ViewportCell>> ViewportPanel::parseFrame(std::string_view frameText) {
    std::vector<std::vector<ViewportCell>> rows;
    if (frameText.empty()) return rows;

    rows.emplace_back();
    ViewportCell style;

    size_t i = 0;
    while (i < frameText.size()) {
        const unsigned char c = static_cast<unsigned char>(frameText[i]);

        if (c == '\n') {
            rows.emplace_back();
            ++i;
            continue;
        }

        if (c == 0x1b && i + 1 < frameText.size() && frameText[i + 1] == '[') {
            size_t end = i + 2;
            while (end < frameText.size() && (frameText[end] < 0x40 || frameText[end] > 0x7e)) ++end;
            if (end == frameText.size()) break;
            if (frameText[end] == 'm') applySgr(frameText.substr(i + 2, end - (i + 2)), style);
            i = end + 1;
            continue;
        }

        const size_t length = utf8Length(c);
        ViewportCell cell = style;
        cell.character = std::string(frameText.substr(i, std::min(length, frameText.size() - i)));
        rows.back().push_back(std::move(cell));
        i += length;
    }

    return rows;
}

ftxui::Element ViewportPanel::render(std::string_view frameText) const {
    return std::make_shared<ViewportFrameNode>(parseFrame(frameText));
}

} // namespace gw::editor
