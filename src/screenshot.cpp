#include "screenshot.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <new>
#include <utility>
#include <sys/statvfs.h>
#include <unistd.h>
#include <vector>

namespace {
constexpr size_t header_size = 54;

// Collect one complete, composited LVGL refresh before any panel-specific
// rotation. The physical K1 framebuffer has two pages and is portrait.
struct Bitmap {
  const int width;
  const int height;
  const size_t stride;
  std::vector<uint8_t> bytes;
  size_t pixels = 0;

  Bitmap(int w, int h)
      : width(w), height(h), stride((w * 3u + 3u) & ~3u),
        bytes(header_size + stride * h) {
    bytes[0] = 'B';
    bytes[1] = 'M';
    put32(2, bytes.size());
    put32(10, header_size);
    put32(14, 40);
    put32(18, width);
    put32(22, height);
    bytes[26] = 1;
    bytes[28] = 24;
    put32(34, stride * height);
  }

  void put32(size_t at, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes[at + i] = value >> (8 * i);
  }

  static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *src) {
    auto &bmp = *static_cast<Bitmap *>(driver->user_data);
    const int x = area->x1 - driver->offset_x;
    const int y = area->y1 - driver->offset_y;
    const int w = lv_area_get_width(area);
    const int h = lv_area_get_height(area);
    if (x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= bmp.width && y + h <= bmp.height) {
      for (int row = 0; row < h; ++row) {
        auto dst = bmp.bytes.data() + header_size + (bmp.height - 1 - y - row) * bmp.stride + x * 3;
        for (int col = 0; col < w; ++col, ++src) {
          *dst++ = src->ch.blue;
          *dst++ = src->ch.green;
          *dst++ = src->ch.red;
        }
      }
      bmp.pixels += size_t(w) * h;
    }
    lv_disp_flush_ready(driver);
  }

  bool render(lv_disp_t *display) {
    // Runs synchronously in the LVGL event loop, under the normal UI lock.
    auto *driver = display->driver;
    struct RestoreDriver {
      lv_disp_drv_t *driver;
      decltype(driver->flush_cb) output;
      void *data;
      bool rotate;
      lv_disp_t *display;
      ~RestoreDriver() {
        driver->sw_rotate = rotate;
        driver->user_data = data;
        driver->flush_cb = output;
        lv_obj_invalidate(lv_disp_get_scr_act(display));
      }
    } restore{driver, driver->flush_cb, driver->user_data, bool(driver->sw_rotate), display};
    driver->flush_cb = flush;
    driver->user_data = this;
    driver->sw_rotate = 0;
    lv_obj_invalidate(lv_disp_get_scr_act(display));
    lv_refr_now(display);
    return pixels == size_t(width) * height;
  }

  std::string save(const std::string &directory) const {
    struct statvfs space {};
    if (statvfs(directory.c_str(), &space) != 0) return {};
    // Leave room on the printer's shared tmpfs for its other services.
    if (uint64_t(space.f_bavail) * space.f_frsize < bytes.size() + 8u * 1024 * 1024) return {};
    for (unsigned i = 0; i < 1000; ++i) {
      char name[32];
      std::snprintf(name, sizeof(name), "/guppyscreen_%03u.bmp", i);
      const std::string path = directory + name;
      const int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
      if (fd == -1) {
        if (errno == EEXIST) continue;
        return {};
      }
      size_t offset = 0;
      while (offset < bytes.size()) {
        const auto written = write(fd, bytes.data() + offset, bytes.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) break;
        offset += written;
      }
      if (close(fd) == 0 && offset == bytes.size()) return path;
      unlink(path.c_str());
      return {};
    }
    return {};
  }
};
}  // namespace

ScreenshotTool::ScreenshotTool(lv_obj_t *tap_area, std::string path)
    : directory(std::move(path)), tap_area(tap_area), button(lv_btn_create(lv_layer_top())),
      notice(lv_label_create(lv_layer_top())) {
  lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING);
  lv_obj_add_flag(notice, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING);
  lv_obj_clear_flag(notice, LV_OBJ_FLAG_CLICKABLE);
  const bool small = lv_disp_get_hor_res(nullptr) < 600;
  const int size = small ? 40 : 56;
  lv_obj_set_size(button, size, size);
  lv_obj_set_style_pad_all(button, 0, 0);
  lv_obj_align(button, LV_ALIGN_TOP_RIGHT, -4, 4);
  auto *icon = lv_label_create(button);
  lv_label_set_text(icon, LV_SYMBOL_IMAGE);
  lv_obj_set_style_text_font(icon, small ? &lv_font_montserrat_20 : &lv_font_montserrat_40, 0);
  lv_obj_center(icon);
  lv_obj_set_style_bg_color(notice, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(notice, LV_OPA_90, 0);
  lv_obj_set_style_text_color(notice, lv_color_white(), 0);
  lv_obj_set_style_text_font(notice, &lv_font_montserrat_16, 0);
  lv_obj_set_style_pad_all(notice, 6, 0);
  lv_obj_set_style_radius(notice, 5, 0);
  lv_obj_align(notice, LV_ALIGN_TOP_RIGHT, -size - 10, 6);
  lv_obj_add_event_cb(tap_area, [](lv_event_t *event) {
    auto *tool = static_cast<ScreenshotTool *>(lv_event_get_user_data(event));
    if (lv_event_get_code(event) == LV_EVENT_CLICKED) tool->tap();
    if (lv_event_get_code(event) == LV_EVENT_DELETE) tool->tap_area = nullptr;
  }, LV_EVENT_ALL, this);
  lv_obj_add_event_cb(button, [](lv_event_t *event) {
    static_cast<ScreenshotTool *>(lv_event_get_user_data(event))->capture();
  }, LV_EVENT_CLICKED, this);
}

ScreenshotTool::~ScreenshotTool() {
  if (tap_area) lv_obj_remove_event_cb_with_user_data(tap_area, nullptr, this);
  hide_notice();
  lv_obj_del(notice);
  lv_obj_del(button);
}

void ScreenshotTool::tap() {
  const auto now = lv_tick_get();
  if (!taps || now - first_tap >= 1000) {
    taps = 0;
    first_tap = now;
  }
  if (++taps < 6) return;
  reset_taps();
  hide_notice();
  if (lv_obj_has_flag(button, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_move_foreground(button);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN);
  }
}

void ScreenshotTool::hide_notice() {
  if (notice_timer) lv_timer_del(notice_timer);
  notice_timer = nullptr;
  lv_obj_add_flag(notice, LV_OBJ_FLAG_HIDDEN);
}

void ScreenshotTool::capture() {
  hide_notice();
  lv_obj_add_flag(button, LV_OBJ_FLAG_HIDDEN);
  auto *display = lv_obj_get_disp(button);
  const int w = lv_disp_get_hor_res(display);
  const int h = lv_disp_get_ver_res(display);
  std::string saved;
  try {
    if (w > 0 && h > 0 && w * h <= 4096 * 2160) {
      Bitmap bmp(w, h);
      if (bmp.render(display)) saved = bmp.save(directory);
    }
  } catch (const std::bad_alloc &) {
    // Saving a screenshot is optional even when the printer is low on RAM.
  }
  lv_obj_clear_flag(button, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(notice, saved.empty() ? "Screenshot failed" : saved.c_str());
  lv_obj_clear_flag(notice, LV_OBJ_FLAG_HIDDEN);
  notice_timer = lv_timer_create([](lv_timer_t *t) {
    static_cast<ScreenshotTool *>(t->user_data)->hide_notice();
  }, 1800, this);
}
