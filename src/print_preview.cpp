#include "print_preview.h"
#include "thumbnail_image.h"

namespace {
void visible(lv_obj_t *obj, bool show) {
  if (show) lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}
}  // namespace

PrintPreview::PrintPreview(lv_obj_t *parent)
    : root(lv_obj_create(parent)), upper(lv_obj_create(root)), lower(lv_obj_create(root)),
      dim(lv_img_create(upper)), bright(lv_img_create(lower)), badge(lv_obj_create(root)),
      label(lv_label_create(badge)), fallback(lv_bar_create(root)) {
  lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(root, 0, 0);
  for (auto obj : {upper, lower, badge}) {
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
  }
  // Clip two views of the same cached image. Recoloring just the upper
  // portion preserves the transparency around the model and inside holes.
  lv_obj_set_style_img_recolor(dim, lv_color_black(), 0);
  lv_obj_set_style_img_recolor_opa(dim, LV_OPA_60, 0);
  lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(badge, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(badge, LV_OPA_60, 0);
  const bool small = lv_disp_get_hor_res(nullptr) < 600;
  lv_obj_set_size(badge, small ? 74 : 120, small ? 74 : 120);
  lv_obj_set_style_text_font(label, small ? &lv_font_montserrat_20 : &lv_font_montserrat_40, 0);
  lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_obj_center(label);
  lv_obj_set_size(fallback, LV_PCT(85), small ? 8 : 12);
  lv_obj_align(fallback, LV_ALIGN_CENTER, 0, small ? 44 : 76);
  reset();
}

void PrintPreview::reset() {
  lv_img_set_src(dim, nullptr);
  lv_img_set_src(bright, nullptr);
  image_height = 0;
  percent = -1;
  set_progress(0);
}

bool PrintPreview::set_image(const void *source) {
  lv_obj_update_layout(root);
  const int w = lv_obj_get_content_width(root);
  const int h = lv_obj_get_content_height(root);
  lv_img_header_t info{};
  const int zoom = KUtils::thumbnail_zoom(source, w, h, info);
  if (!zoom) return false;
  image_top = (h - int(info.h)) / 2;
  image_height = std::max(1, int(info.h) * zoom / 256);
  for (auto image : {dim, bright}) {
    lv_img_set_src(image, source);
    lv_img_set_zoom(image, zoom);
  }
  lv_obj_align(dim, LV_ALIGN_TOP_MID, 0, image_top);
  render();
  return true;
}

void PrintPreview::set_progress(int value) {
  value = std::clamp(value, 0, 100);
  if (value == percent) return;
  percent = value;
  lv_label_set_text_fmt(label, "%d%%", percent);
  lv_bar_set_value(fallback, percent, LV_ANIM_OFF);
  render();
}

void PrintPreview::render() {
  const bool have_image = image_height > 0;
  if (have_image) {
    const int h = lv_obj_get_content_height(root);
    const int split = (h - image_height) / 2 + image_height * (100 - percent) / 100;
    lv_obj_set_size(upper, LV_PCT(100), split);
    lv_obj_set_size(lower, LV_PCT(100), h - split);
    lv_obj_set_y(lower, split);
    lv_obj_align(bright, LV_ALIGN_TOP_MID, 0, image_top - split);
  }
  visible(upper, have_image && percent < 100);
  visible(lower, have_image && percent > 0);
  visible(fallback, !have_image);
  visible(badge, !have_image || percent < 100);
  lv_obj_align(badge, LV_ALIGN_CENTER, 0, have_image ? 0 : -8);
}
