#include "map_internal.h"

#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>

using namespace huxerui::googlemap;
using huxerui::PlatformPayload;

namespace {

void Check(bool value, const std::source_location& where = std::source_location::current()) {
  if (!value) {
    throw std::runtime_error("Unexpected Google Maps platform payload at line " + std::to_string(where.line()));
  }
}

} // namespace

int main() try {
  MapOptions options;
  options.map_ids = {"android-map", "ios-map"};
  options.initial_camera = FitPoints{{{3, 179}, {4, -179}}, 36};
  options.markers = {{"start", {3, 179}, "Start", "Station"}};
  options.polylines = {{"line", {{3, 179}, {4, -179}}, huxerui::Color::Argb32(0xFF2563EB), 6}};
  options.content_padding.bottom = 52.0F;
  options.gestures.rotate = false;

  const auto encoded = detail::MapProperties::Encode({options});
  Check(PlatformPayload::Decode(encoded.Encode()) == encoded);
  const auto& fields = encoded.AsObject();
  Check(fields.at("iosId").AsString() == "ios-map");
  Check(fields.at("androidId").AsString() == "android-map");
  Check(fields.at("padding").AsObject().at("bottom").AsDouble() == 52);
  Check(!fields.at("gestures").AsObject().at("rotate").AsBoolean());
  const auto& target = fields.at("initialCamera").AsObject();
  Check(target.at("kind").AsString() == "bounds");
  Check(target.at("west").AsDouble() == 179 && target.at("east").AsDouble() == -179);
  const auto& marker = fields.at("markers").AsList().front().AsObject();
  Check(LatLng::Decode(marker.at("position")) == options.markers.front().position);
  Check(fields.at("polylines").AsList().front().AsObject().at("color").AsInteger() == 0xFF2563EBLL);

  const auto one = detail::EncodeTarget(FitPoints{{{1, 180}, {1, -180}}, 20, 13.5});
  Check(one.AsObject().at("kind").AsString() == "position");
  Check(one.AsObject().at("zoom").AsDouble() == 13.5);
  options.traffic_enabled = true;
  const auto changed = detail::MapProperties::Encode({options});
  Check(changed.AsObject().at("initialCamera") == fields.at("initialCamera"));
  Check(changed.AsObject().at("markers") == fields.at("markers"));
  Check(changed != encoded);

  const PlatformPayload origin = PlatformPayload::Object{{"latitude", 3.0}, {"longitude", 179.0}};
  const PlatformPayload other = PlatformPayload::Object{{"latitude", 4.0}, {"longitude", -179.0}};
  const auto view = Viewport::Decode(PlatformPayload::Object{
      {"camera", PlatformPayload::Object{{"target", origin}, {"zoom", 4.5}, {"bearing", 90.0}, {"tilt", 12.0}}},
      {"southwest", origin},
      {"northeast", other},
  });
  Check(view.camera == CameraPosition{{3, 179}, 4.5, 90, 12});
  Check(view.bounds == LatLngBounds{{3, 179}, {4, -179}});
  const auto error = MapError::Decode(PlatformPayload::Object{
      {"code", "playServicesUnavailable"},
      {"message", "Unavailable"},
  });
  Check(error.code == MapErrorCode::PlayServicesUnavailable && error.message == "Unavailable");
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
