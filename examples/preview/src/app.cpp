#include <app_resources.h>
#include <huxerui/googlemap.h>
#include <huxerui/huxerui.h>

#include <optional>
#include <string>
#include <utility>

namespace preview {

using namespace huxerui;
namespace gm = huxerui::googlemap;
namespace labels = app::strings;

constexpr gm::LatLng station{35.6812, 139.7671};
constexpr gm::LatLng garden{35.6852, 139.7571};
constexpr gm::LatLng bridge{35.6795, 139.7536};

StringVariant FailureMessage(gm::MapErrorCode code) {
  switch (code) {
    case gm::MapErrorCode::MissingApiKey:
      return StringVariant{labels::missing_key};
    case gm::MapErrorCode::PlayServicesUnavailable:
      return StringVariant{labels::play_services};
    case gm::MapErrorCode::CameraUpdateFailed:
      return StringVariant{labels::camera_error};
    case gm::MapErrorCode::InitializationFailed:
      return StringVariant{labels::init_error};
  }
  return StringVariant{labels::failed};
}

[[huxerui::composable]]
View Content(State<bool> chinese) {
  const auto& theme = UseTheme();
  auto map = gm::UseMapController();
  auto mounted = UseState(true);
  auto hybrid = UseState(false);
  auto traffic = UseState(false);
  auto overlays = UseState(true);
  auto gestures = UseState(true);
  auto failed = UseState(false);
  auto status = UseState(StringVariant{labels::hint});
  auto viewport = UseState(std::optional<gm::Viewport>{});
  const gm::FitPoints overview{{station, garden, bridge}, 36.0F};

  const StringVariant& message = status;
  View content = Text(labels::unmounted);
  if (mounted && !gm::IsSupported()) {
    content = Column {
      Text(labels::unsupported, TextRole::Title),
      Text(labels::mobile_hint),
    }.With(Padding(20.0F), Spacing(10.0F));
  } else if (mounted && failed) {
    content = Column {
      Text(labels::failed, TextRole::Title),
      Text(message),
    }.With(Padding(20.0F), Spacing(10.0F));
  } else if (mounted) {
    gm::MapOptions options;
    options.initial_camera = overview;
    options.type = hybrid ? gm::MapType::Hybrid : gm::MapType::Normal;
    options.traffic_enabled = traffic;
    options.gestures = {gestures, gestures, gestures, gestures};
    if (overlays) {
      options.markers = {
          {"station", station, UseString(labels::station), "Tokyo"},
          {"garden", garden, UseString(labels::garden), "Tokyo"},
          {"bridge", bridge, UseString(labels::bridge), "Tokyo"},
      };
      options.polylines = {
          {"stops", overview.points, Color::Rgb(29, 109, 219), 4.0F},
      };
    }
    content = gm::GoogleMap(std::move(options), map)
        .On<gm::MapEvents::Ready>([status] { status = StringVariant{labels::ready}; })
        .On<gm::MapEvents::Loaded>([status] { status = StringVariant{labels::loaded}; })
        .On<gm::MapEvents::Clicked>([status](const gm::LatLng& point) {
          status = StringVariant::Format(labels::tapped, point.latitude, point.longitude);
        })
        .On<gm::MapEvents::LongPressed>([status](const gm::LatLng& point) {
          status = StringVariant::Format(labels::long_press, point.latitude, point.longitude);
        })
        .On<gm::MapEvents::MarkerClicked>([status](const std::string& id) {
          status = StringVariant::Format(labels::selected, id);
          return true;
        })
        .On<gm::MapEvents::CameraIdle>([viewport](const gm::Viewport& value) {
          viewport = std::optional{value};
        })
        .On<gm::MapEvents::Failed>([status, failed](const gm::MapError& error) {
          status = FailureMessage(error.code);
          failed = error.code != gm::MapErrorCode::CameraUpdateFailed;
        });
  }

  const bool can_move = mounted && map.IsReady();
  return Column {
    Row {
      Text(labels::app_name, TextRole::Title).With(Grow{}),
      Button(labels::language)
          .OnClick([chinese] { chinese = !chinese; })
          .Key("language"),
    }.With(Spacing(8.0F), CrossAlign(CrossAxisAlignment::Center)),
    Flow {
      Button(labels::show_all)
          .OnClick([map, overview] { map.AnimateCamera(overview); })
          .With(Enabled{can_move}),
      Button(labels::station)
          .OnClick([map] { map.AnimateCamera(gm::CameraPosition{station, 16.0, 25.0, 35.0}); })
          .With(Enabled{can_move}),
      Button(labels::zoom_in)
          .OnClick([map] { map.ZoomBy(1); })
          .With(Enabled{can_move}),
      Button(labels::zoom_out)
          .OnClick([map] { map.ZoomBy(-1); })
          .With(Enabled{can_move}),
    }.With(Spacing(8.0F)),
    Flow {
      Checkbox(labels::hybrid, hybrid)
          .OnChanged([hybrid](bool value) { hybrid = value; })
          .Key("hybrid"),
      Checkbox(labels::traffic, traffic)
          .OnChanged([traffic](bool value) { traffic = value; }),
      Checkbox(labels::overlays, overlays)
          .OnChanged([overlays](bool value) { overlays = value; }),
      Checkbox(labels::gestures, gestures)
          .OnChanged([gestures](bool value) { gestures = value; }),
    }.With(Spacing(12.0F)),
    std::move(content)
        .With(Grow{}, Background{theme.colors.surface_container_low})
        .Key("map"),
    Row {
      Text(failed ? StringVariant{labels::setup} : message)
          .With(Grow{}, Foreground{theme.colors.on_surface_variant})
          .Key("status"),
      Button(mounted ? labels::unmount : labels::mount)
          .OnClick([mounted, viewport, status, failed] {
            mounted = !mounted;
            failed = false;
            viewport = std::optional<gm::Viewport>{};
            status = StringVariant{labels::hint};
          })
          .Key("mount"),
    }.With(Spacing(12.0F), CrossAlign(CrossAxisAlignment::Center)),
    viewport->has_value()
        ? View(Text::Format(labels::camera, viewport->value().camera.target.latitude,
                            viewport->value().camera.target.longitude, viewport->value().camera.zoom))
        : View(Text(labels::coordinate_system)),
  }.With(
      Padding(16.0F),
      Spacing(12.0F),
      CrossAlign(CrossAxisAlignment::Stretch),
      Background{theme.colors.background}
  );
}

View App() {
  auto chinese = UseState(false);
  auto locale = chinese ? Locale::FromLanguageTag("zh-CN") : Locale::Default();
  return MaterialTheme {
    ProvideEnvironment(std::move(locale), Content(chinese)),
  };
}

} // namespace preview

const huxerui::Application application{
    preview::App,
    {
        .window = {.title = "Google Maps Preview", .initial_size = {960.0F, 760.0F}},
        .show_debug_overlay = false,
        .application_hooks = {huxerui::googlemap::Install},
    },
};
