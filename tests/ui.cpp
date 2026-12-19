// LVGL regression tests with a real software-rotated display and no printer I/O.
#include "print_preview.h"
#include "screenshot.h"
#include "thumbnail.h"
#include "lvgl/src/draw/sw/lv_draw_sw.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using json = nlohmann::json;
static uint32_t tick;
extern "C" uint32_t custom_tick_get() { return tick; }

static void selection() {
  const json full = {{"width",300},{"height",240},{"relative_path","full.png"}};
  const json small = {{"width","32"},{"height","30"},{"relative_path","small.png"}};
  for (const auto &list : {json::array({full}), json::array({full,small}), json::array({small,full})}) {
    auto t = KUtils::select_thumbnail(list, 300);
    assert(t.path == "full.png" && t.width == 300 && t.height == 240);
  }
  for (auto bad : json::array({0, -5, 1.5, "", "3px", "999999999999999", nullptr, false})) {
    auto t = full;
    t["height"] = bad;
    assert(KUtils::select_thumbnail(json::array({t}), 300).path.empty());
    auto valid = KUtils::select_thumbnail(json::array({t, small}), 300);
    assert(valid.width == 32 && valid.height == 30);
  }
  assert(KUtils::select_thumbnail(json::array({nullptr, json::object()}), 300).path.empty());
  assert(KUtils::select_thumbnail(nullptr, 300).path.empty());
}

static std::vector<lv_color_t> screen;
static void flush(lv_disp_drv_t *d, const lv_area_t *area, lv_color_t *src) {
  for (int y = area->y1; y <= area->y2; ++y)
    for (int x = area->x1; x <= area->x2; ++x)
      screen.at(y * d->hor_res + x) = *src++;
  lv_disp_flush_ready(d);
}

static lv_color_t pixel(int x, int y) {
  auto *d = lv_disp_get_default()->driver;
  return screen.at(d->sw_rotate ? x * d->hor_res + d->hor_res - 1 - y : y * d->hor_res + x);
}

static void compare_capture(const std::string &path, int w, int h) {
  std::ifstream file(path, std::ios::binary);
  std::vector<unsigned char> data(std::istreambuf_iterator<char>(file), {});
  int stride = (w * 3 + 3) & ~3;
  assert(data.size() == size_t(54 + stride * h));
  assert(data[0]=='B' && data[1]=='M' && data[28]==24);
  assert((data[18] | data[19] << 8) == w && (data[22] | data[23] << 8) == h);
  for (int y=0; y<h; ++y) {
    auto *p = data.data() + 54 + (h - y - 1) * stride;
    for (int x=0; x<w; ++x, p+=3) {
      auto color = pixel(x, y);
      assert(p[0] == color.ch.blue && p[1] == color.ch.green && p[2] == color.ch.red);
    }
  }
}

static void click(lv_obj_t *obj, int count=1, int ms=100) {
  while (count--) {
    tick += ms;
    lv_event_send(obj, LV_EVENT_CLICKED, nullptr);
  }
}

int main(int argc, char **argv) {
  assert(argc == 3);
  selection();
  const bool rotate = std::string(argv[1]) == "k1";
  const int width = rotate ? 800 : 481, height = rotate ? 480 : 320;
  const std::string dir = argv[2];
  lv_init();
  std::vector<lv_color_t> a(width * 60), b(a.size());
  screen.resize(width * height);
  lv_disp_draw_buf_t buffers;
  lv_disp_draw_buf_init(&buffers, a.data(), b.data(), a.size());
  lv_disp_drv_t driver;
  lv_disp_drv_init(&driver);
  driver.draw_buf = &buffers;
  driver.hor_res = rotate ? height : width;
  driver.ver_res = rotate ? width : height;
  driver.sw_rotate = rotate;
  driver.rotated = rotate ? LV_DISP_ROT_270 : LV_DISP_ROT_NONE;
  driver.flush_cb = flush;
  driver.user_data = &screen;
  auto *display = lv_disp_drv_register(&driver);
  lv_disp_set_theme(display, lv_theme_default_init(display, lv_palette_main(LV_PALETTE_GREEN),
      lv_palette_main(LV_PALETTE_BLUE), true, &lv_font_montserrat_20));
  auto *root = lv_scr_act();
  const int size = rotate ? 320 : 220;
  PrintPreview preview(root);
  lv_obj_set_size(preview.container(), size, size);
  lv_obj_align(preview.container(), LV_ALIGN_LEFT_MID, 8, 0);
  auto *area = lv_obj_create(root);
  lv_obj_set_size(area, width / 3, height / 2);
  lv_obj_align(area, LV_ALIGN_RIGHT_MID, -10, 0);
  auto *text = lv_label_create(area);
  lv_label_set_text(text, "Network");
  std::vector<lv_color_t> red(200 * 160, lv_color_hex(0xff0000));
  lv_img_dsc_t image{};
  image.header.cf = LV_IMG_CF_TRUE_COLOR;
  image.header.w = 200;
  image.header.h = 160;
  image.data = reinterpret_cast<uint8_t *>(red.data());
  image.data_size = red.size() * sizeof(lv_color_t);
  auto redraw = [display]() { lv_obj_invalidate(lv_scr_act()); lv_refr_now(display); };
  preview.set_progress(57);
  assert(!preview.set_image("A:/nonexistent-thumbnail.png"));
  assert(preview.set_image(&image));
  redraw();
  const int cx = 8 + size / 2, cy = height / 2;
  const auto upper = pixel(cx - size / 3, cy - size / 4);
  const auto lower = pixel(cx - size / 3, cy + size / 4);
  assert(upper.ch.red > 30 && upper.ch.red < 120 && lower.ch.red > 240);
  preview.set_progress(105);
  redraw();
  assert(pixel(cx,cy).ch.red > 240 && pixel(cx,cy).ch.green < 5);
  preview.reset();
  preview.set_progress(100);
  assert(preview.set_image(&image));  // late metadata must not re-show the badge
  redraw();
  assert(pixel(cx,cy).ch.red > 240 && pixel(cx,cy).ch.green < 5);
  preview.reset();
  assert(preview.set_image(&image));
  redraw();
  assert(pixel(cx - size / 3, cy + size / 4).ch.red < 120);
  preview.set_progress(57);
  redraw();
  {
    ScreenshotTool tool(area, dir);
    auto *button = lv_obj_get_child(lv_layer_top(), 0);
    auto hidden = [button](){return lv_obj_has_flag(button, LV_OBJ_FLAG_HIDDEN);};
    click(area,5); assert(hidden());
    click(area,1,601); assert(hidden()); // the first five taps expired
    tool.reset_taps();
    click(area,6); assert(!hidden());
    click(button); assert(!hidden()); // nonexistent directory
    assert(mkdir(dir.c_str(),0700) == 0);
    std::ofstream(dir + "/guppyscreen_000.bmp") << "keep";
    click(button);
    assert(!hidden() && driver.user_data == &screen && driver.flush_cb == flush);
    assert(bool(driver.sw_rotate) == rotate);
    compare_capture(dir + "/guppyscreen_001.bmp",width,height);
    click(button);  // don't include the previous confirmation
    compare_capture(dir + "/guppyscreen_002.bmp",width,height);
    std::string sentinel;
    std::ifstream(dir + "/guppyscreen_000.bmp") >> sentinel;
    assert(sentinel == "keep");
    tick += 1900;
    lv_timer_handler();
    assert(lv_obj_has_flag(lv_obj_get_child(lv_layer_top(),0), LV_OBJ_FLAG_HIDDEN));
    click(area,6);
    assert(hidden());
  }
  // Both teardown orders occur when a panel or its screen goes away.
  click(area, 6);
  assert(lv_obj_get_child_cnt(lv_layer_top()) == 0);
  {
    ScreenshotTool tool(area, dir);
    click(area, 6);
    lv_obj_del(area);
  }
  assert(lv_obj_get_child_cnt(lv_layer_top()) == 0);
  lv_img_cache_invalidate_src(&image);
  lv_disp_remove(display);
  // LVGL 8.3 removes the display but leaves the driver's draw context intact.
  lv_draw_sw_deinit_ctx(&driver, driver.draw_ctx);
  lv_mem_free(driver.draw_ctx);
  driver.draw_ctx = nullptr;
  std::cout << width << "x" << height << " selection, progress, taps and pixel comparison passed\n";
}
