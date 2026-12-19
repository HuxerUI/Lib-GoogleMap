#pragma once

#include <huxerui/googlemap.h>

#include <functional>
#include <string>

namespace huxerui::googlemap::detail {

inline constexpr char view_type[] = "huxerui.googlemap/GoogleMap";

struct MapProperties {
  MapOptions options;

  bool operator==(const MapProperties&) const = default;

  static PlatformPayload Encode(const MapProperties& properties);
};

struct Availability : Event<void(bool)> {
  static constexpr std::string_view Name = "availability";
};

struct ControllerAccess {
  using Send = std::function<bool(std::string, PlatformPayload)>;

  static void Connect(const MapController& controller, Send send);

  static void SetReady(const MapController& controller, bool ready);

  static void Disconnect(const MapController& controller);
};

void Validate(const MapOptions& options);

void ValidateCoordinate(LatLng point);

LatLngBounds Bounds(const std::vector<LatLng>& points);

PlatformPayload EncodeTarget(const CameraTarget& target);

} // namespace huxerui::googlemap::detail
