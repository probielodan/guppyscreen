#include "file_panel.h"
#include "config.h"
#include "state.h"
#include "utils.h"
#include "spdlog/spdlog.h"

#include "thumbnail_image.h"
#include <ctime>
#include <iomanip>
#include <sstream>
#include <vector>
#include <experimental/filesystem>

namespace fs = std::experimental::filesystem;

FilePanel::FilePanel(lv_obj_t *parent)
  : file_cont(lv_obj_create(parent))
  , thumbnail_container(lv_obj_create(file_cont))
  , thumbnail(lv_img_create(thumbnail_container))
  , fname_label(lv_label_create(file_cont))
  , detail_label(lv_label_create(file_cont))
{
  // Setup main container
  lv_obj_set_size(file_cont, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(file_cont, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(file_cont, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(file_cont, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
  lv_obj_set_style_pad_all(file_cont, 0, 0);
  lv_obj_set_style_pad_row(file_cont, 0, 0);

  // Setup thumbnail container inside main container
  lv_obj_set_width(thumbnail_container, LV_PCT(100));
  lv_obj_clear_flag(thumbnail_container, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(thumbnail_container, 0, 0);
  lv_obj_set_flex_grow(thumbnail_container, 1);

  // Now set thumbnail parent to container and setup
  lv_obj_clear_flag(thumbnail, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_all(thumbnail, 0, 0);

  // Setup filename label
  lv_label_set_long_mode(fname_label, LV_LABEL_LONG_SCROLL);
  lv_obj_set_width(fname_label, LV_PCT(100));
  lv_obj_set_style_pad_all(fname_label, 0, 0);

  // Setup detail label
  lv_obj_set_width(detail_label, LV_PCT(100));
  lv_obj_set_style_pad_all(detail_label, 0, 0);
}

FilePanel::~FilePanel() {
  if (file_cont != NULL) {
    lv_obj_del(file_cont);
    file_cont = NULL;
  }
}

void FilePanel::refresh_view(json &j, const std::string &gcode_path) {
  auto v = j["/result/modified"_json_pointer];
  std::stringstream time_stream;
  if (!v.is_null()) {
    std::time_t timestamp = v.template get<std::time_t>();
    std::tm lt = *std::localtime(&timestamp);
    time_stream << std::put_time(&lt, "%Y-%m-%d %H:%M");
  } else {
    time_stream << "(unknown)";
  }

  v = j["/result/estimated_time"_json_pointer];
  int eta = v.is_null() ? -1 : v.template get<int>();
  v = j["/result/filament_weight_total"_json_pointer];
  int fweight = v.is_null() ? -1 : v.template get<int>();

  auto filename = fs::path(gcode_path).filename();
  lv_label_set_text(fname_label, filename.string().c_str());

  std::string detail = fmt::format("Filament Weight: {} g\nPrint Time: {}\nSize: {} MB\nModified: {}",
    fweight > 0 ? std::to_string(fweight) : "(unknown)",
    eta > 0 ? KUtils::eta_string(eta) : "(unknown)",
    KUtils::bytes_to_mb(j["result"]["size"].template get<size_t>()),
    time_stream.str());

  const auto width_scale = lv_disp_get_hor_res(nullptr) / 800.0;
  auto thumb_result = KUtils::get_thumbnail(gcode_path, j, width_scale);
  const auto &fullpath = thumb_result.first;

  lv_label_set_text(detail_label, detail.c_str());
  lv_obj_update_layout(thumbnail_container);
  const int w = lv_obj_get_content_width(thumbnail_container);
  const int h = lv_obj_get_content_height(thumbnail_container);
  const auto path = "A:" + fullpath;
  lv_img_header_t header{};
  if (!fullpath.empty()) lv_img_cache_invalidate_src(path.c_str());
  const int zoom = fullpath.empty() ? 0 : KUtils::thumbnail_zoom(path.c_str(), w, h, header);
  if (zoom) {
    lv_img_set_src(thumbnail, path.c_str());
    lv_img_set_zoom(thumbnail, zoom);
    lv_obj_center(thumbnail);
    lv_obj_clear_flag(thumbnail, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(thumbnail, LV_OBJ_FLAG_HIDDEN);
    lv_img_set_src(thumbnail, nullptr);
  }
}

void FilePanel::foreground() {
  lv_obj_move_foreground(file_cont);
}

lv_obj_t *FilePanel::get_container() {
  return file_cont;
}

const char *FilePanel::get_thumbnail_path() {
  return (const char *)lv_img_get_src(thumbnail);
}
