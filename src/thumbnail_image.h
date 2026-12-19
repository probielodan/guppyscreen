#pragma once

#include "lvgl/lvgl.h"

#include <algorithm>

namespace KUtils {

// Use the decoded image rather than trusting the dimensions in metadata.
// Warming LVGL's cache also catches truncated PNGs with an intact header.
inline int thumbnail_zoom(const void *source, int width, int height, lv_img_header_t &info) {
  if (!source || width <= 0 || height <= 0 ||
      lv_img_decoder_get_info(source, &info) != LV_RES_OK || !info.w || !info.h) return 0;
  if (!_lv_img_cache_open(source, lv_color_black(), 0)) return 0;
  return std::clamp(std::min(width * 256 / int(info.w), height * 256 / int(info.h)), 1, 65535);
}

}  // namespace KUtils
