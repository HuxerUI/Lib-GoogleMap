module;

#include <typeinfo>
#include <huxerui/googlemap.h>

export module huxerui.googlemap;

export import huxerui;

export namespace huxerui::googlemap {
  using huxerui::googlemap::IsSupported;
  using huxerui::googlemap::Install;

  using huxerui::googlemap::LatLng;
  using huxerui::googlemap::LatLngBounds;
  using huxerui::googlemap::CameraPosition;
  using huxerui::googlemap::FitPoints;
  using huxerui::googlemap::CameraTarget;
  using huxerui::googlemap::Viewport;

  using huxerui::googlemap::MapIds;
  using huxerui::googlemap::MapType;
  using huxerui::googlemap::Gestures;
  using huxerui::googlemap::Marker;
  using huxerui::googlemap::Polyline;
  using huxerui::googlemap::MapOptions;

  using huxerui::googlemap::MapErrorCode;
  using huxerui::googlemap::MapError;
  using huxerui::googlemap::MapEvents;

  using huxerui::googlemap::MapController;
  using huxerui::googlemap::UseMapController;
  using huxerui::googlemap::GoogleMap;
}
