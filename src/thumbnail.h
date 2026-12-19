#pragma once

#include "hv/json.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace KUtils {

struct Thumbnail {
  std::string path;
  int width = 0;
  int height = 0;
};

// Moonraker can report numeric strings. Ignore malformed candidates so a
// broken thumbnail doesn't prevent the remaining metadata from being used.
inline int thumbnail_dimension(const nlohmann::json &value) {
  if (value.is_number()) {
    double n = value.get<double>();
    return n > 0 && n <= 65535 && std::floor(n) == n ? static_cast<int>(n) : 0;
  }
  if (!value.is_string()) return 0;
  int n = 0;
  for (char c : value.get_ref<const std::string &>()) {
    if (c < '0' || c > '9') return 0;
    n = n * 10 + (c - '0');
    if (n > 65535) return 0;
  }
  return n;
}

inline Thumbnail select_thumbnail(const nlohmann::json &thumbs, double target_width) {
  Thumbnail best;
  if (!thumbs.is_array()) return best;
  double closest = std::numeric_limits<double>::infinity();
  for (const auto &item : thumbs) {
    if (!item.contains("relative_path") || !item["relative_path"].is_string()
        || !item.contains("width") || !item.contains("height")) continue;
    const auto &path = item["relative_path"].get_ref<const std::string &>();
    const int w = thumbnail_dimension(item["width"]);
    const int h = thumbnail_dimension(item["height"]);
    if (path.empty() || !w || !h) continue;
    const double distance = std::abs(target_width - w);
    if (distance < closest) {
      best = {path, w, h};
      closest = distance;
    }
  }
  return best;
}

}  // namespace KUtils
