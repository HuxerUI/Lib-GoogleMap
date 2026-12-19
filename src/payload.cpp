#include "map_internal.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace huxerui::googlemap {
namespace {

PlatformPayload EncodePoint(LatLng point) {
  return PlatformPayload::Object{{"latitude", point.latitude}, {"longitude", point.longitude}};
}

std::uint32_t Argb(Color color) {
  auto component = [](float value) { return static_cast<std::uint32_t>(std::lround(value * 255)); };
  return (component(color.alpha) << 24) | (component(color.red) << 16) | (component(color.green) << 8) |
         component(color.blue);
}

} // namespace

PlatformPayload detail::MapProperties::Encode(const MapProperties& properties) {
  const auto& options = properties.options;
  Validate(options);
  const auto& padding = options.content_padding;
  const auto& gestures = options.gestures;
  constexpr std::array types{"normal", "satellite", "hybrid", "terrain", "none"};

  PlatformPayload::List markers;
  markers.reserve(options.markers.size());
  for (const auto& marker : options.markers) {
    markers.emplace_back(PlatformPayload::Object{
        {"id", marker.id},
        {"position", EncodePoint(marker.position)},
        {"title", marker.title},
        {"snippet", marker.snippet},
    });
  }
  PlatformPayload::List lines;
  lines.reserve(options.polylines.size());
  for (const auto& line : options.polylines) {
    PlatformPayload::List points;
    points.reserve(line.points.size());
    for (const auto point : line.points) {
      points.push_back(EncodePoint(point));
    }
    lines.emplace_back(PlatformPayload::Object{
        {"id", line.id},
        {"points", std::move(points)},
        {"color", Argb(line.color)},
        {"width", static_cast<double>(line.width)},
    });
  }
  return PlatformPayload::Object{
      {"androidId", options.map_ids.android},
      {"iosId", options.map_ids.ios},
      {"initialCamera", EncodeTarget(options.initial_camera)},
      {"type", types.at(static_cast<std::size_t>(options.type))},
      {"padding", PlatformPayload::Object{
          {"left", padding.left},
          {"top", padding.top},
          {"right", padding.right},
          {"bottom", padding.bottom},
      }},
      {"gestures", PlatformPayload::Object{
          {"scroll", gestures.scroll},
          {"zoom", gestures.zoom},
          {"rotate", gestures.rotate},
          {"tilt", gestures.tilt},
      }},
      {"traffic", options.traffic_enabled},
      {"compass", options.compass_enabled},
      {"markers", std::move(markers)},
      {"polylines", std::move(lines)},
  };
}

LatLng LatLng::Decode(const PlatformPayload& payload) {
  const auto& fields = payload.AsObject();
  LatLng point{fields.at("latitude").AsDouble(), fields.at("longitude").AsDouble()};
  detail::ValidateCoordinate(point);
  return point;
}

Viewport Viewport::Decode(const PlatformPayload& payload) {
  const auto& fields = payload.AsObject();
  const auto& position = fields.at("camera").AsObject();
  CameraPosition camera{
      LatLng::Decode(position.at("target")),
      position.at("zoom").AsDouble(),
      position.at("bearing").AsDouble(),
      position.at("tilt").AsDouble(),
  };
  if (!std::isfinite(camera.zoom) || !std::isfinite(camera.bearing) || !std::isfinite(camera.tilt)) {
    throw std::invalid_argument("Invalid platform camera");
  }
  return {camera, {LatLng::Decode(fields.at("southwest")), LatLng::Decode(fields.at("northeast"))}};
}

MapError MapError::Decode(const PlatformPayload& payload) {
  const auto& fields = payload.AsObject();
  const auto code = fields.at("code").AsString();
  auto kind = MapErrorCode::InitializationFailed;
  if (code == "missingApiKey") {
    kind = MapErrorCode::MissingApiKey;
  } else if (code == "playServicesUnavailable") {
    kind = MapErrorCode::PlayServicesUnavailable;
  } else if (code == "cameraUpdateFailed") {
    kind = MapErrorCode::CameraUpdateFailed;
  } else if (code != "initializationFailed") {
    throw std::invalid_argument("Unknown Google Maps error code");
  }
  return {kind, std::string(fields.at("message").AsString())};
}

} // namespace huxerui::googlemap
