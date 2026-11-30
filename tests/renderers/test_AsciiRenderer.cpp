#include <gtest/gtest.h>
#include <limits>
#include <string>
#include "AsciiRenderer.hpp"
#include "gw/RendererLoader.hpp"

namespace {

gw::DrawCommand rect(float x, float y, float w, float h, uint8_t r = 255, uint8_t g = 0, uint8_t b = 0,
                     uint8_t a = 255) {
    return gw::DrawCommand{gw::DrawCommandKind::FilledRect, x, y, w, h, r, g, b, a};
}

std::string plain(const char* frame) {
    std::string out;
    for (const char* c = frame; *c != '\0'; ++c) {
        if (*c == '\x1b') {
            while (*c != 'm') ++c;
            continue;
        }
        out += *c;
    }
    return out;
}

std::string draw(gw::AsciiRenderer& renderer, const gw::DrawCommand& command) {
    renderer.beginFrame();
    renderer.drawBatch(&command, 1);
    renderer.endFrame();
    return plain(renderer.frameText());
}

gw::AsciiRenderer make(uint32_t width, uint32_t height) {
    gw::AsciiRenderer renderer;
    renderer.init({0, 0, width, height});
    return renderer;
}

} // namespace

TEST(AsciiRenderer, ZeroSizedRectProducesEmptyFrame) {
    gw::AsciiRenderer renderer = make(0, 0);
    EXPECT_EQ(draw(renderer, rect(0, 0, 3, 3)), "");
}

TEST(AsciiRenderer, ZeroDrawCommandsProduceBlankFrame) {
    gw::AsciiRenderer renderer = make(3, 2);
    renderer.beginFrame();
    renderer.drawBatch(nullptr, 0);
    renderer.endFrame();
    EXPECT_STREQ(renderer.frameText(), "   \n   ");
}

TEST(AsciiRenderer, FillsTheCellsOfARect) {
    gw::AsciiRenderer renderer = make(4, 3);
    EXPECT_EQ(draw(renderer, rect(1, 1, 2, 2)), "    \n ## \n ## ");
}

TEST(AsciiRenderer, ClipsRectsCrossingTheEdges) {
    gw::AsciiRenderer renderer = make(3, 2);
    EXPECT_EQ(draw(renderer, rect(-2, -1, 3, 2)), "#  \n   ");
    EXPECT_EQ(draw(renderer, rect(2, 1, 10, 10)), "   \n  #");
}

TEST(AsciiRenderer, SkipsRectsEntirelyOutside) {
    gw::AsciiRenderer renderer = make(2, 1);
    EXPECT_EQ(draw(renderer, rect(5, 0, 1, 1)), "  ");
    EXPECT_EQ(draw(renderer, rect(-9, 0, 1, 1)), "  ");
    EXPECT_EQ(draw(renderer, rect(1.0e30f, 0, 1.0e30f, 1)), "  ");
}

TEST(AsciiRenderer, SmallRectStillCoversOneCell) {
    gw::AsciiRenderer renderer = make(3, 1);
    EXPECT_EQ(draw(renderer, rect(1, 0, 0.1f, 0.1f)), " # ");
}

TEST(AsciiRenderer, SkipsEmptyTransparentAndNonFiniteRects) {
    gw::AsciiRenderer renderer = make(2, 1);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(draw(renderer, rect(0, 0, 0, 1)), "  ");
    EXPECT_EQ(draw(renderer, rect(0, 0, -1, 1)), "  ");
    EXPECT_EQ(draw(renderer, rect(0, 0, 1, 1, 1, 1, 1, 0)), "  ");
    EXPECT_EQ(draw(renderer, rect(nan, 0, 1, 1)), "  ");
}

TEST(AsciiRenderer, EmitsColourAndLetsLaterCommandsOverwrite) {
    gw::AsciiRenderer renderer = make(2, 1);
    const gw::DrawCommand commands[] = {rect(0, 0, 2, 1, 255, 0, 0), rect(1, 0, 1, 1, 0, 255, 0)};
    renderer.beginFrame();
    renderer.drawBatch(commands, 2);
    renderer.endFrame();
    EXPECT_STREQ(renderer.frameText(), "\x1b[38;2;255;0;0m#\x1b[38;2;0;255;0m#\x1b[0m");
}

TEST(AsciiRenderer, BeginFrameClearsThePreviousFrame) {
    gw::AsciiRenderer renderer = make(2, 1);
    draw(renderer, rect(0, 0, 2, 1));
    renderer.beginFrame();
    renderer.endFrame();
    EXPECT_STREQ(renderer.frameText(), "  ");
}

TEST(AsciiRenderer, SetRectResizesTheFrame) {
    gw::AsciiRenderer renderer = make(2, 1);
    renderer.setRect({0, 0, 3, 2});
    EXPECT_EQ(draw(renderer, rect(2, 1, 1, 1)), "   \n  #");
    renderer.setRect({0, 0, 1, 1});
    EXPECT_EQ(draw(renderer, rect(2, 1, 1, 1)), " ");
}

TEST(AsciiRenderer, BuiltLibraryLoadsWithAnEmptyRectAndDraws) {
    gw::RendererLoader loader;
    ASSERT_TRUE(loader.load(GW_TEST_RENDERER_ASCII_PATH, {0, 0, 0, 0}));
    loader.setRect({0, 0, 2, 1});
    const gw::DrawCommand command = rect(0, 0, 1, 1);
    loader.beginFrame();
    loader.drawBatch(&command, 1);
    loader.endFrame();
    EXPECT_EQ(plain(loader.frameText()), "# ");
}
