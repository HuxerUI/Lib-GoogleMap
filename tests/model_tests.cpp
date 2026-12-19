#include "map_internal.h"

#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

using namespace huxerui::googlemap;

namespace {

void Check(bool value, const std::source_location& where = std::source_location::current()) {
  if (!value) {
    throw std::runtime_error("Unexpected Google Maps model result at line " + std::to_string(where.line()));
  }
}

template <class Change>
void Reject(Change change) {
  MapOptions options;
  change(options);
  try {
    detail::Validate(options);
  } catch (const std::invalid_argument&) {
    return;
  }
  throw std::runtime_error("Invalid map input was accepted");
}

} // namespace

int main() try {
  detail::Validate({});
  const auto nan = std::numeric_limits<double>::quiet_NaN();
  Reject([](auto& o) { o.initial_camera = FitPoints{}; });
  Reject([](auto& o) { o.initial_camera = FitPoints{{{0, 1}}, -1}; });
  Reject([](auto& o) { o.initial_camera = CameraPosition{{91, 0}}; });
  Reject([](auto& o) { o.initial_camera = CameraPosition{{0, -181}}; });
  Reject([nan](auto& o) { o.initial_camera = CameraPosition{{0, 0}, nan}; });
  Reject([](auto& o) { o.initial_camera = CameraPosition{{}, 4, 90, 91}; });
  Reject([](auto& o) { o.type = static_cast<MapType>(99); });
  Reject([](auto& o) { o.content_padding.left = -1; });
  Reject([](auto& o) { o.markers = {{"", {}}}; });
  Reject([](auto& o) { o.markers = {{"a", {}}, {"a", {1, 2}}}; });
  Reject([](auto& o) { o.polylines = {{"route", {{0, 1}}}}; });
  Reject([](auto& o) { o.polylines = {{"route", {{0, 1}, {2, 3}}, {}, 0}}; });
  Reject([](auto& o) { o.polylines = {{"a", {{}, {}}}, {"a", {{}, {}}}}; });
  Reject([nan](auto& o) { o.polylines = {{"a", {{}, {0, nan}}}}; });

  const auto crossing = detail::Bounds({{8, 179}, {-2, -179}, {3, 178}});
  Check(crossing == LatLngBounds{{-2, 178}, {8, -179}});
  Check(detail::Bounds({{12, -180}, {12, 180}}) == LatLngBounds{{12, -180}, {12, -180}});
  Check(detail::Bounds({{0, -10}, {15, 20}, {-5, 0}}) == LatLngBounds{{-5, -10}, {15, 20}});
  const auto world = detail::Bounds({{1, -170}, {1, -80}, {1, 0}, {1, 100}});
  Check(world == LatLngBounds{{1, 100}, {1, 0}});

  MapOptions valid;
  valid.initial_camera = FitPoints{{{90, -180}, {-90, 180}}};
  valid.markers = {{"trip", {90, 180}}};
  valid.polylines = {{"trip", {{90, 180}, {-90, -180}}}};
  detail::Validate(valid);
  Check(valid == MapOptions(valid));
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
