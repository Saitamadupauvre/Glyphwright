#include <gtest/gtest.h>
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>
#include "gw/editor/app/border_highlight.hpp"

namespace {

ftxui::Screen render(ftxui::Element element, int width, int height) {
    ftxui::Screen screen(width, height);
    ftxui::Render(screen, element);
    return screen;
}

bool isYellow(ftxui::Screen& screen, int x, int y) {
    return screen.PixelAt(x, y).foreground_color == ftxui::Color(ftxui::Color::Yellow);
}

} // namespace

TEST(BorderHighlight, ColorsTheFrameButNeitherTheTitleNorTheContent) {
    auto element = gw::editor::highlight_border(ftxui::window(ftxui::text(" T "), ftxui::text("ab")), 3,
                                                ftxui::Color::Yellow);
    ftxui::Screen screen = render(element, 10, 4);
    for (const auto& [x, y] : {std::pair{0, 0}, std::pair{9, 0}, std::pair{4, 0}, std::pair{0, 2},
                               std::pair{9, 2}, std::pair{0, 3}, std::pair{5, 3}}) {
        EXPECT_TRUE(isYellow(screen, x, y)) << x << "," << y;
    }
    for (const auto& [x, y] : {std::pair{1, 0}, std::pair{2, 0}, std::pair{3, 0}, std::pair{1, 1},
                               std::pair{2, 1}, std::pair{5, 2}}) {
        EXPECT_FALSE(isYellow(screen, x, y)) << x << "," << y;
    }
}

TEST(BorderHighlight, ATitleWiderThanTheWindowKeepsBothCornersColored) {
    auto element = gw::editor::highlight_border(ftxui::window(ftxui::text("long title"), ftxui::text("")), 10,
                                                ftxui::Color::Yellow);
    ftxui::Screen screen = render(element, 5, 3);
    EXPECT_TRUE(isYellow(screen, 0, 0));
    EXPECT_TRUE(isYellow(screen, 4, 0));
}

TEST(BorderHighlight, ATooSmallBoxDoesNotCrash) {
    auto element = gw::editor::highlight_border(ftxui::text("x"), 3, ftxui::Color::Yellow);
    ftxui::Screen screen = render(element, 1, 1);
    EXPECT_FALSE(isYellow(screen, 0, 0));
}
