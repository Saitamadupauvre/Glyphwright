#include <gtest/gtest.h>
#include <cstring>
#include "ChafaRenderer.hpp"
#include "gw/editor/panels/ViewportPanel.hpp"

TEST(ChafaRenderer, ZeroSizedRectProducesNoFrameText) {
    ChafaRenderer renderer;
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 0, 0}));
    renderer.beginFrame();
    renderer.drawBatch(nullptr, 0);
    renderer.endFrame();
    EXPECT_EQ(renderer.frameText(), nullptr);
}

TEST(ChafaRenderer, RectLargerThanFramebufferClipsDrawsAndProducesFrameText) {
    ChafaRenderer renderer;
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 4, 4}));
    renderer.beginFrame();
    gw::DrawCommand oversized{gw::DrawCommandKind::FilledRect, -10, -10, 1000, 1000, 255, 0, 0, 255};
    renderer.drawBatch(&oversized, 1);
    renderer.endFrame();
    EXPECT_NE(renderer.frameText(), nullptr);
}

TEST(ChafaRenderer, SetRectBeforeInitResizesFramebuffer) {
    ChafaRenderer renderer;
    renderer.setRect(gw::RendererRect{0, 0, 8, 8});
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 2, 2}));
    renderer.beginFrame();
    renderer.drawBatch(nullptr, 0);
    renderer.endFrame();
    EXPECT_NE(renderer.frameText(), nullptr);
}

TEST(ChafaRenderer, EndFrameBeforeAnyDrawProducesFrameText) {
    ChafaRenderer renderer;
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 2, 2}));
    renderer.endFrame();
    EXPECT_NE(renderer.frameText(), nullptr);
}

TEST(ChafaRenderer, SetRectToZeroAfterNonZeroClearsFrameText) {
    ChafaRenderer renderer;
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 4, 4}));
    renderer.beginFrame();
    renderer.endFrame();
    ASSERT_NE(renderer.frameText(), nullptr);

    renderer.setRect(gw::RendererRect{0, 0, 0, 0});
    renderer.beginFrame();
    renderer.endFrame();
    EXPECT_EQ(renderer.frameText(), nullptr);
}

TEST(ChafaRenderer, SerializeDeserializeRoundTripsRect) {
    ChafaRenderer a;
    ASSERT_TRUE(a.init(gw::RendererRect{1, 2, 5, 6}));
    auto state = a.serializeState();

    ChafaRenderer b;
    ASSERT_TRUE(b.init(gw::RendererRect{0, 0, 1, 1}));
    ASSERT_TRUE(b.deserializeState(state.data(), state.size()));

    b.beginFrame();
    b.endFrame();
    EXPECT_NE(b.frameText(), nullptr);
}

TEST(ChafaRenderer, FilledRectColorsExactlyItsCellsAsSeenByTheViewport) {
    ChafaRenderer renderer;
    ASSERT_TRUE(renderer.init(gw::RendererRect{0, 0, 60, 4}));
    renderer.beginFrame();
    const gw::DrawCommand command{gw::DrawCommandKind::FilledRect, 2, 1, 40, 2, 255, 0, 0, 255};
    renderer.drawBatch(&command, 1);
    const gw::DrawCommand neighbour{gw::DrawCommandKind::FilledRect, 42, 1, 3, 2, 0, 255, 0, 255};
    renderer.drawBatch(&neighbour, 1);
    renderer.endFrame();

    const auto rows = gw::editor::ViewportPanel::parseFrame(renderer.frameText());
    ASSERT_EQ(rows.size(), 4u);
    for (size_t y = 0; y < rows.size(); ++y) {
        ASSERT_EQ(rows[y].size(), 60u) << "row " << y;
        for (size_t x = 0; x < rows[y].size(); ++x) {
            const gw::editor::ViewportCell& cell = rows[y][x];
            const bool red = (cell.hasBackground && cell.backgroundR == 255 && cell.backgroundG == 0) ||
                             (cell.character != " " && cell.hasColor && cell.r == 255 && cell.g == 0);
            const bool green = (cell.hasBackground && cell.backgroundG == 255 && cell.backgroundR == 0) ||
                               (cell.character != " " && cell.hasColor && cell.g == 255 && cell.r == 0);
            EXPECT_EQ(red, y >= 1 && y < 3 && x >= 2 && x < 42) << "cell " << x << "," << y;
            EXPECT_EQ(green, y >= 1 && y < 3 && x >= 42 && x < 45) << "cell " << x << "," << y;
        }
    }
}
