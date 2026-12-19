#pragma once

#include "lvgl/lvgl.h"

#include <string>

// One instance per System panel. The capture button lives on the top layer so
// it can follow the user to other pages without changing the saved config.
class ScreenshotTool {
 public:
  explicit ScreenshotTool(lv_obj_t *tap_area, std::string directory = "/tmp");
  ~ScreenshotTool();
  ScreenshotTool(const ScreenshotTool &) = delete;
  ScreenshotTool &operator=(const ScreenshotTool &) = delete;
  void reset_taps() { taps = 0; }

 private:
  void tap();
  void capture();
  void hide_notice();

  std::string directory;
  lv_obj_t *tap_area;
  lv_obj_t *button;
  lv_obj_t *notice;
  lv_timer_t *notice_timer = nullptr;
  uint32_t first_tap = 0;
  unsigned taps = 0;
};
