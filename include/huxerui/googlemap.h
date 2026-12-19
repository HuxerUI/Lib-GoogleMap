#pragma once

#include <huxerui/app.h>
#include <huxerui/color.h>
#include <huxerui/geometry.h>
#include <huxerui/platform_registry.h>
#include <huxerui/view.h>

#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/// Native Google Maps views, camera controls and overlays for HuxerUI.
namespace huxerui::googlemap {

/// Checks whether this build includes a native Google Maps adapter.
/// @return True on Android and iOS. The adapter checks runtime prerequisites when the map mounts.
bool IsSupported() noexcept;

/// Registers the Google Maps view factory when the application starts.
/// @param context Application context supplied by HuxerUI. Register this hook once per application.
/// @code{.cpp}
/// const huxerui::Application application{
///     App,
///     {.application_hooks = {huxerui::googlemap::Install}},
/// };
/// @endcode
void Install(ApplicationContext& context);

/// A WGS-84 position in degrees, with latitude first.
struct LatLng {
  /// Latitude in the inclusive range [-90, 90].
  double latitude = 0.0;
  /// Longitude in the inclusive range [-180, 180].
  double longitude = 0.0;

  bool operator==(const LatLng&) const = default;

  /// Decodes the coordinates of a tap or long press.
  /// @param payload Native event data containing latitude and longitude in degrees.
  /// @return The position selected on the map.
  /// @throws std::invalid_argument If either coordinate is nonfinite or out of range.
  static LatLng Decode(const PlatformPayload& payload);
};

/// Geographic bounds of a map region.
/// The region crosses the antimeridian when the western longitude exceeds the eastern longitude.
struct LatLngBounds {
  /// Southern latitude and western longitude.
  LatLng southwest;
  /// Northern latitude and eastern longitude.
  LatLng northeast;

  bool operator==(const LatLngBounds&) const = default;
};

/// An absolute map camera position. The SDK may constrain zoom and tilt.
/// Read the resulting position from MapEvents::CameraIdle.
struct CameraPosition {
  /// Location at the center of the padded viewport.
  LatLng target;
  /// Finite zoom level. Larger values show a smaller area.
  double zoom = 2.0;
  /// Clockwise rotation from north in degrees.
  double bearing = 0.0;
  /// Angle from a straight-down view in degrees, in the inclusive range [0, 90].
  double tilt = 0.0;

  bool operator==(const CameraPosition&) const = default;
};

/// Frames a set of locations with north up and the camera pointing straight down.
/// The fit uses the shortest longitude span, including across the antimeridian.
/// @code{.cpp}
/// map.AnimateCamera(FitPoints{{{35.6812, 139.7671}, {35.6852, 139.7571}}, 32.0F});
/// @endcode
struct FitPoints {
  /// One or more locations to keep visible. Repeated positions count as one.
  std::vector<LatLng> points;
  /// Nonnegative inset in logical pixels on each side, added to MapOptions::content_padding.
  float margin = 24.0F;
  /// Zoom level to use when all points resolve to the same location.
  double single_point_zoom = 15.0;

  bool operator==(const FitPoints&) const = default;
};

/// Camera request expressed as an absolute position or a set of locations to frame.
using CameraTarget = std::variant<CameraPosition, FitPoints>;

/// Snapshot delivered when the camera stops moving.
struct Viewport {
  /// Camera position after the SDK applies its constraints.
  CameraPosition camera;
  /// Geographic envelope of the visible area, including any rotation or tilt.
  LatLngBounds bounds;

  bool operator==(const Viewport&) const = default;

  /// Decodes a MapEvents::CameraIdle event.
  /// @param payload Native camera position and the two corners of its visible bounds.
  /// @return The camera and bounds reported by the SDK.
  /// @throws std::invalid_argument If coordinates are invalid or camera values are nonfinite.
  static Viewport Decode(const PlatformPayload& payload);
};

/// Optional Google Cloud map IDs. Configure the API key separately in the host application.
/// Leave a platform ID empty to use the default map on that platform.
struct MapIds {
  /// Map ID created for the Maps SDK for Android.
  std::string android;
  /// Map ID created for the Maps SDK for iOS.
  std::string ios;

  bool operator==(const MapIds&) const = default;
};

/// Base imagery displayed beneath markers and polylines.
enum class MapType {
  /// Standard road map.
  Normal,
  /// Satellite imagery.
  Satellite,
  /// Satellite imagery with road labels and other map features.
  Hybrid,
  /// Topographic map with elevation shading.
  Terrain,
  /// Hide the base map while keeping application overlays.
  None,
};

/// Controls user gestures independently of programmatic camera movement.
struct Gestures {
  /// Allow dragging to pan.
  bool scroll = true;
  /// Allow pinch and tap gestures to change zoom.
  bool zoom = true;
  /// Allow rotation gestures to change bearing.
  bool rotate = true;
  /// Allow gestures to change the viewing angle.
  bool tilt = true;

  bool operator==(const Gestures&) const = default;
};

/// A place represented by the default Google Maps pin.
struct Marker {
  /// Stable, nonempty ID unique among markers on this map. MapEvents::MarkerClicked reports this ID.
  std::string id;
  /// Geographic position of the pin.
  LatLng position;
  /// Optional heading for the native info window.
  std::string title;
  /// Optional detail text below the title.
  std::string snippet;

  bool operator==(const Marker&) const = default;
};

/// A path connecting the supplied points in order.
struct Polyline {
  /// Stable, nonempty ID unique among polylines on this map.
  std::string id;
  /// At least two locations. The application supplies the route geometry.
  std::vector<LatLng> points;
  /// Stroke color with each component in the inclusive range [0, 1].
  Color color = Color::Rgb(37, 99, 235);
  /// Positive, finite stroke width in logical pixels.
  float width = 4.0F;

  bool operator==(const Polyline&) const = default;
};

/// Complete configuration for one map. Updating overlays or controls preserves the current camera.
/// The adapter updates overlays by ID and removes any IDs omitted from the next snapshot.
struct MapOptions {
  /// Changing the active platform ID recreates the native map and reapplies initial_camera.
  MapIds map_ids;
  /// Initial view applied once per map instance after layout. Use MapController for subsequent moves.
  CameraTarget initial_camera = CameraPosition{};
  /// Base imagery to display.
  MapType type = MapType::Normal;
  /// Nonnegative insets in logical pixels reserved for application controls.
  EdgeInsets content_padding;
  /// User interactions the map accepts.
  Gestures gestures;
  /// Show live traffic where available.
  bool traffic_enabled = false;
  /// Allow the SDK to show its compass control.
  bool compass_enabled = true;
  /// All pins to display. An empty list removes every pin.
  std::vector<Marker> markers;
  /// All paths to display. An empty list removes every path.
  std::vector<Polyline> polylines;

  bool operator==(const MapOptions&) const = default;
};

/// Failures the adapter can detect during setup or camera updates.
enum class MapErrorCode {
  /// The adapter could not find a configured API key or an initialized iOS SDK.
  MissingApiKey,
  /// Google Play services are unavailable on this Android device.
  PlayServicesUnavailable,
  /// The SDK could not create or configure the native map.
  InitializationFailed,
  /// The map could not apply a camera request, for example when the fit margin exceeds the viewport.
  CameraUpdateFailed,
};

/// Diagnostic delivered by MapEvents::Failed. Some authentication errors appear only in the SDK logs.
struct MapError {
  /// Stable category for error handling and localized messages.
  MapErrorCode code;
  /// Diagnostic text supplied by the platform adapter.
  std::string message;

  /// Decodes a native failure event.
  /// @param payload Platform error code and diagnostic message.
  /// @return The corresponding error category and message.
  /// @throws std::invalid_argument If the adapter reports an unknown error code.
  static MapError Decode(const PlatformPayload& payload);
};

/// Bind GoogleMap() events with View::On. Callbacks run on the application UI thread.
/// Copy referenced arguments before retaining them beyond the callback.
/// @code{.cpp}
/// return GoogleMap(options)
///     .On<MapEvents::MarkerClicked>([selected](const std::string& id) {
///       selected = id;
///       return true;
///     })
///     .With(Frame{.height = 320.0F});
/// @endcode
struct MapEvents {
  /// Fires once per map instance after layout and submission of the initial camera request.
  /// Camera commands are available even if imagery is still loading.
  struct Ready : Event<void()> {
    /// Native event key for the first usable layout.
    static constexpr std::string_view Name = "ready";
  };

  /// Fires at most once when the SDK reports a completed render. Delivery is optional.
  /// Use Ready for camera controls. Loaded does not establish successful authentication.
  struct Loaded : Event<void()> {
    /// Native event key for the first completed render.
    static constexpr std::string_view Name = "loaded";
  };

  /// Receives the final Viewport after a gesture or camera command stops moving the map.
  struct CameraIdle : Event<void(const Viewport&)> {
    /// Native event key for a settled viewport.
    static constexpr std::string_view Name = "cameraIdle";
  };

  /// Receives the WGS-84 position of a tap on the map background.
  struct Clicked : Event<void(const LatLng&)> {
    /// Native event key for a background tap.
    static constexpr std::string_view Name = "clicked";
  };

  /// Receives the WGS-84 position of a long press on the map background.
  struct LongPressed : Event<void(const LatLng&)> {
    /// Native event key for a background long press.
    static constexpr std::string_view Name = "longPressed";
  };

  /// Receives the stable Marker::id synchronously.
  /// Return true to consume the tap or false to allow the native marker action.
  struct MarkerClicked : Event<bool(const std::string&)> {
    /// Native event key for a marker tap.
    static constexpr std::string_view Name = "markerClicked";
  };

  /// Receives a MapError when the adapter detects a setup or camera failure.
  /// After correcting a setup failure, remount the map to retry.
  struct Failed : Event<void(const MapError&)> {
    /// Native event key for adapter diagnostics.
    static constexpr std::string_view Name = "failed";
  };
};

namespace detail {
struct ControllerAccess;
} // namespace detail

/// Copyable handle for controlling one mounted GoogleMap() on its UI thread.
/// Copies share the same connection. Unmounting the map disconnects every copy.
/// Commands return false while disconnected or unavailable and are never queued.
/// Use MapEvents::CameraIdle to observe the final camera position after an accepted request.
class MapController {
public:
  /// Creates a disconnected handle on the active application thread.
  /// Inside a composition, prefer UseMapController() to retain the handle across recompositions.
  MapController();

  /// Observes command availability. Reading this value during composition subscribes the UI to changes.
  /// @return True while the controller is connected and the native map has a usable viewport.
  bool IsReady() const;

  /// Moves the camera without animation.
  /// @param target Absolute position or locations to frame in the padded viewport.
  /// @return True if the adapter accepted the request.
  /// @throws std::invalid_argument If the camera values or fit parameters are invalid.
  bool MoveCamera(CameraTarget target) const;

  /// Starts a native camera animation. A new camera command or user gesture may interrupt it.
  /// @param target Destination position or locations to frame in the padded viewport.
  /// @return True if the adapter accepted the request.
  /// @throws std::invalid_argument If the camera values or fit parameters are invalid.
  bool AnimateCamera(CameraTarget target) const;

  /// Adjusts zoom relative to the current camera position.
  /// @param delta Number of zoom levels. Positive values zoom in and negative values zoom out.
  /// @return True if the adapter accepted the request.
  /// @throws std::invalid_argument If delta is nonfinite.
  bool ZoomBy(double delta) const;

  /// Requests cancellation of the current camera animation.
  /// @return True if the adapter accepted the request, even if no animation was running.
  bool StopAnimation() const;

  bool operator==(const MapController&) const = default;

private:
  friend struct detail::ControllerAccess;
  struct Impl;
  std::shared_ptr<Impl> impl_;
};

/// Retains a controller at the current call site across recompositions.
/// @param location Identifies the hook in the current composition scope. Use the default at the call site.
/// @return A handle that can be copied into UI callbacks.
/// @code{.cpp}
/// auto map = UseMapController();
/// return Column {
///   GoogleMap({}, map).With(Frame{.height = 320.0F}),
///   Button("Zoom in")
///       .OnClick([map] { map.ZoomBy(1.0); })
///       .With(Enabled{map.IsReady()}),
/// };
/// @endcode
MapController UseMapController(const std::source_location& location = std::source_location::current());

/// Embeds a native map in a bounded HuxerUI layout. Register Install() once at application startup.
/// @param options Complete map configuration. The initial camera applies once per native instance.
/// @param controller Optional handle for camera commands. Bind each controller to only one mounted map at a time.
/// @return A map view on supported platforms or a text notice on other platforms.
/// @throws std::invalid_argument If coordinates, camera parameters, padding, overlay IDs or geometry are invalid.
/// @code{.cpp}
/// return GoogleMap({.initial_camera = CameraPosition{{35.6812, 139.7671}, 14.0}})
///     .With(Frame{.height = 320.0F});
/// @endcode
View GoogleMap(MapOptions options = {}, std::optional<MapController> controller = std::nullopt);

} // namespace huxerui::googlemap
