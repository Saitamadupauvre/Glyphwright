#include "gw/editor/app/border_highlight.hpp"
#include <memory>
#include <utility>
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>

namespace gw::editor {

namespace {

class BorderHighlightNode : public ftxui::Node {
public:
    BorderHighlightNode(ftxui::Element window, int titleWidth, ftxui::Color color)
        : ftxui::Node(ftxui::Elements{std::move(window)}), _titleWidth(titleWidth), _color(color) {}

    void ComputeRequirement() override {
        ftxui::Node::ComputeRequirement();
        requirement_ = children_[0]->requirement();
    }

    void SetBox(ftxui::Box box) override {
        ftxui::Node::SetBox(box);
        children_[0]->SetBox(box);
    }

    void Render(ftxui::Screen& screen) override {
        children_[0]->Render(screen);
        if (box_.x_min >= box_.x_max || box_.y_min >= box_.y_max) return;
        for (int x = box_.x_min; x <= box_.x_max; ++x) {
            const bool isTitle = x > box_.x_min && x <= box_.x_min + _titleWidth && x < box_.x_max;
            if (!isTitle) paint(screen, x, box_.y_min);
            paint(screen, x, box_.y_max);
        }
        for (int y = box_.y_min + 1; y < box_.y_max; ++y) {
            paint(screen, box_.x_min, y);
            paint(screen, box_.x_max, y);
        }
    }

private:
    void paint(ftxui::Screen& screen, int x, int y) { screen.PixelAt(x, y).foreground_color = _color; }

    int _titleWidth;
    ftxui::Color _color;
};

} // namespace

ftxui::Element highlight_border(ftxui::Element window, int titleWidth, ftxui::Color color) {
    return std::make_shared<BorderHighlightNode>(std::move(window), titleWidth, color);
}

} // namespace gw::editor
