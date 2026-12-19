#pragma once

#include "lvgl/lvgl.h"

class PrintPreview {
 public:
  explicit PrintPreview(lv_obj_t *parent);
  lv_obj_t *container() const { return root; }
  void reset();
  bool set_image(const void *source);
  void set_progress(int percent);

 private:
  void render();
  lv_obj_t *root;
  lv_obj_t *upper;
  lv_obj_t *lower;
  lv_obj_t *dim;
  lv_obj_t *bright;
  lv_obj_t *badge;
  lv_obj_t *label;
  lv_obj_t *fallback;
  int percent = -1;
  int image_height = 0;
  int image_top = 0;
};
