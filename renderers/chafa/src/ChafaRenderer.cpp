#include "ChafaRenderer.hpp"
#include <algorithm>
#include <chafa.h>
#include <cstring>
#include "gw/CellRect.hpp"

namespace {

constexpr uint32_t kPixelsPerCell = 8;

void clearFramebuffer(std::vector<uint8_t> &framebuffer) {
  std::fill(framebuffer.begin(), framebuffer.end(), uint8_t{0});
}

void rasterizeFilledRect(std::vector<uint8_t> &framebuffer,
                         const gw::RendererRect &rect,
                         const gw::DrawCommand &cmd) {
  const gw::CellRect area = gw::to_cell_rect(cmd, rect.width, rect.height);
  const size_t stride = static_cast<size_t>(rect.width) * kPixelsPerCell;
  for (uint32_t y = area.top * kPixelsPerCell; y < area.bottom * kPixelsPerCell;
       ++y) {
    for (uint32_t x = area.left * kPixelsPerCell;
         x < area.right * kPixelsPerCell; ++x) {
      const size_t offset = (y * stride + x) * 4;
      framebuffer[offset + 0] = cmd.r;
      framebuffer[offset + 1] = cmd.g;
      framebuffer[offset + 2] = cmd.b;
      framebuffer[offset + 3] = cmd.a;
    }
  }
}

} // namespace

bool ChafaRenderer::init(gw::RendererRect rect) {
  resizeFramebuffer(rect);
  return true;
}

void ChafaRenderer::shutdown() { _framebuffer.clear(); }

void ChafaRenderer::setRect(gw::RendererRect rect) { resizeFramebuffer(rect); }

void ChafaRenderer::resizeFramebuffer(gw::RendererRect rect) {
  _rect = rect;
  _framebuffer.assign(static_cast<size_t>(rect.width) * rect.height *
                          kPixelsPerCell * kPixelsPerCell * 4,
                      uint8_t{0});
}

void ChafaRenderer::beginFrame() { clearFramebuffer(_framebuffer); }

void ChafaRenderer::drawBatch(const gw::DrawCommand *commands, size_t count) {
  if (_rect.width == 0 || _rect.height == 0)
    return;
  for (size_t i = 0; i < count; ++i) {
    if (commands[i].kind == gw::DrawCommandKind::FilledRect) {
      rasterizeFilledRect(_framebuffer, _rect, commands[i]);
    }
  }
}

void ChafaRenderer::endFrame() {
  _frameText.clear();
  if (_rect.width == 0 || _rect.height == 0)
    return;

  ChafaTermInfo *termInfo = chafa_term_info_new();
  chafa_term_info_supplement(
      termInfo, chafa_term_db_get_fallback_info(chafa_term_db_get_default()));

  ChafaCanvasConfig *config = chafa_canvas_config_new();
  chafa_canvas_config_set_canvas_mode(config, CHAFA_CANVAS_MODE_TRUECOLOR);
  chafa_canvas_config_set_pixel_mode(config, CHAFA_PIXEL_MODE_SYMBOLS);
  chafa_canvas_config_set_geometry(config, static_cast<gint>(_rect.width),
                                   static_cast<gint>(_rect.height));

  ChafaCanvas *canvas = chafa_canvas_new(config);
  const gint pixelWidth = static_cast<gint>(_rect.width * kPixelsPerCell);
  const gint pixelHeight = static_cast<gint>(_rect.height * kPixelsPerCell);
  chafa_canvas_draw_all_pixels(canvas, CHAFA_PIXEL_RGBA8_UNASSOCIATED,
                               _framebuffer.data(), pixelWidth, pixelHeight,
                               pixelWidth * 4);

  GString *output = chafa_canvas_print(canvas, termInfo);
  _frameText.assign(output->str, output->len);
  g_string_free(output, TRUE);

  chafa_term_info_unref(termInfo);
  chafa_canvas_unref(canvas);
  chafa_canvas_config_unref(config);
}

const char *ChafaRenderer::frameText() const {
  return _frameText.empty() ? nullptr : _frameText.c_str();
}

std::vector<uint8_t> ChafaRenderer::serializeState() {
  std::vector<uint8_t> bytes(sizeof(gw::RendererRect));
  std::memcpy(bytes.data(), &_rect, sizeof(gw::RendererRect));
  return bytes;
}

bool ChafaRenderer::deserializeState(const uint8_t *data, size_t size) {
  if (size != sizeof(gw::RendererRect))
    return false;
  gw::RendererRect rect;
  std::memcpy(&rect, data, sizeof(gw::RendererRect));
  resizeFramebuffer(rect);
  return true;
}
