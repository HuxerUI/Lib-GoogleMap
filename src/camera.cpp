#include "map_internal.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>

namespace huxerui::googlemap::detail {
namespace {

void ValidateTarget(const CameraTarget& target) {
  if (const auto* camera = std::get_if<CameraPosition>(&target)) {
    ValidateCoordinate(camera->target);
    if (!std::isfinite(camera->zoom) || !std::isfinite(camera->bearing) || !std::isfinite(camera->tilt) ||
        camera->tilt < 0 || camera->tilt > 90) {
      throw std::invalid_argument("Camera values must be finite and tilt must be in [0, 90]");
    }
    return;
  }
  const auto& fit = std::get<FitPoints>(target);
  if (fit.points.empty() || !std::isfinite(fit.margin) || fit.margin < 0 || !std::isfinite(fit.single_point_zoom)) {
    throw std::invalid_argument("FitPoints requires points, a finite zoom and a nonnegative finite margin");
  }
  for (const auto point : fit.points) {
    ValidateCoordinate(point);
  }
}

template <class Overlay>
void ValidateIds(const std::vector<Overlay>& overlays) {
  std::unordered_set<std::string_view> seen;
  for (const auto& overlay : overlays) {
    if (overlay.id.empty() || !seen.insert(overlay.id).second) {
      throw std::invalid_argument("Each overlay must have a nonempty ID unique within its collection");
    }
  }
}

PlatformPayload Pose(const CameraPosition& camera) {
  return PlatformPayload::Object{
      {"kind", "position"},
      {"latitude", camera.target.latitude},
      {"longitude", camera.target.longitude},
      {"zoom", camera.zoom},
      {"bearing", std::fmod(camera.bearing, 360.0)},
      {"tilt", camera.tilt},
  };
}

} // namespace

void ValidateCoordinate(LatLng point) {
  if (!std::isfinite(point.latitude) || !std::isfinite(point.longitude) || std::abs(point.latitude) > 90 ||
      std::abs(point.longitude) > 180) {
    throw std::invalid_argument("Expected finite latitude in [-90, 90] and longitude in [-180, 180]");
  }
}

void Validate(const MapOptions& options) {
  ValidateTarget(options.initial_camera);
  if (options.type < MapType::Normal || options.type > MapType::None) {
    throw std::invalid_argument("Invalid map type");
  }
  const auto& padding = options.content_padding;
  for (float inset : {padding.left, padding.top, padding.right, padding.bottom}) {
    if (!std::isfinite(inset) || inset < 0) {
      throw std::invalid_argument("Map padding must be finite and nonnegative");
    }
  }
  ValidateIds(options.markers);
  ValidateIds(options.polylines);
  for (const auto& marker : options.markers) {
    ValidateCoordinate(marker.position);
  }
  for (const auto& line : options.polylines) {
    if (line.points.size() < 2 || !std::isfinite(line.width) || line.width <= 0) {
      throw std::invalid_argument("A polyline requires at least two points and a positive finite width");
    }
    for (const auto point : line.points) {
      ValidateCoordinate(point);
    }
    const auto& color = line.color;
    for (float component : {color.red, color.green, color.blue, color.alpha}) {
      if (!std::isfinite(component) || component < 0 || component > 1) {
        throw std::invalid_argument("Color components must be finite and in [0, 1]");
      }
    }
  }
}

LatLngBounds Bounds(const std::vector<LatLng>& points) {
  if (points.empty()) {
    throw std::invalid_argument("Cannot frame an empty set of points");
  }
  double south = 90;
  double north = -90;
  std::vector<double> longitudes;
  longitudes.reserve(points.size());
  for (const auto point : points) {
    south = std::min(south, point.latitude);
    north = std::max(north, point.latitude);
    longitudes.push_back(point.longitude == 180 ? -180 : point.longitude);
  }
  std::sort(longitudes.begin(), longitudes.end());

  // The complement of the widest empty arc is the shortest interval containing every longitude.
  double west = longitudes.front();
  double east = longitudes.back();
  double largest_gap = 360 - (east - west);
  for (std::size_t i = 1; i < longitudes.size(); ++i) {
    const double gap = longitudes[i] - longitudes[i - 1];
    if (gap > largest_gap) {
      largest_gap = gap;
      west = longitudes[i];
      east = longitudes[i - 1];
    }
  }
  return {{south, west}, {north, east}};
}

PlatformPayload EncodeTarget(const CameraTarget& target) {
  ValidateTarget(target);
  if (const auto* camera = std::get_if<CameraPosition>(&target)) {
    return Pose(*camera);
  }
  const auto& fit = std::get<FitPoints>(target);
  const auto [sw, ne] = Bounds(fit.points);
  if (sw == ne) {
    return Pose({sw, fit.single_point_zoom});
  }
  return PlatformPayload::Object{
      {"kind", "bounds"},
      {"south", sw.latitude},
      {"west", sw.longitude},
      {"north", ne.latitude},
      {"east", ne.longitude},
      {"margin", static_cast<double>(fit.margin)},
  };
}

} // namespace huxerui::googlemap::detail
