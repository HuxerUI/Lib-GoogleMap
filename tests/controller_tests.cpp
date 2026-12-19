#include "map_internal.h"

#include <huxerui/huxerui.h>
#include <huxerui/testing/ui_test.h>

#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>

using namespace huxerui::googlemap;
using huxerui::PlatformPayload;
using Access = detail::ControllerAccess;

namespace {

void Check(bool value, const std::source_location& where = std::source_location::current()) {
  if (!value) {
    throw std::runtime_error("Unexpected Google Maps controller result at line " + std::to_string(where.line()));
  }
}

template <class Error, class Action>
void ExpectError(Action action) {
  try {
    action();
  } catch (const Error&) {
    return;
  }
  throw std::runtime_error("Expected a controller exception");
}

void CheckCommands(MapController controller) {
  const auto handle = controller;
  Check(handle == controller && handle != MapController{});
  Check(!handle.IsReady() && !handle.StopAnimation());

  std::string method;
  PlatformPayload payload;
  Access::Connect(controller, [&](std::string name, PlatformPayload value) {
    method = std::move(name);
    payload = std::move(value);
    return true;
  });
  Check(!handle.MoveCamera(CameraPosition{}));
  Check(method.empty());
  ExpectError<std::logic_error>([&] {
    Access::Connect(handle, [](std::string, PlatformPayload) { return true; });
  });
  Access::SetReady(controller, true);
  Check(handle.IsReady());
  Check(handle.MoveCamera(CameraPosition{{36, 139}, 12}));
  Check(method == "move" && payload.AsObject().at("zoom").AsDouble() == 12);
  Check(handle.AnimateCamera(FitPoints{{{36, 139}, {37, 140}}}));
  Check(method == "animate" && payload.AsObject().at("kind").AsString() == "bounds");
  Check(handle.ZoomBy(-0.5) && method == "zoomBy" && payload.AsDouble() == -0.5);
  Check(handle.StopAnimation() && method == "stop" && payload.IsNull());
  ExpectError<std::invalid_argument>([&] { handle.ZoomBy(std::numeric_limits<double>::infinity()); });
  ExpectError<std::invalid_argument>([&] { handle.AnimateCamera(FitPoints{}); });
  Access::SetReady(controller, false);
  Check(!handle.IsReady() && !handle.ZoomBy(1));
  Access::Disconnect(controller);
  Access::SetReady(controller, true);
  Check(!handle.IsReady());
  Access::Connect(handle, [](std::string, PlatformPayload) { return false; });
  Access::SetReady(handle, true);
  Check(!controller.ZoomBy(1));
  Access::Disconnect(handle);
  Check(!controller.IsReady());
}

} // namespace

int main() try {
  using namespace huxerui::testing;
  huxerui::Application app([] {
    auto controller = UseMapController();
    return huxerui::Button(controller.IsReady() ? "Disconnect" : "Connect")
        .OnClick([controller] {
          if (controller.IsReady()) {
            Access::Disconnect(controller);
          } else {
            CheckCommands(controller);
            Access::Connect(controller, [](std::string, PlatformPayload) { return true; });
            Access::SetReady(controller, true);
          }
        });
  });
  UiTest ui(app);
  ui.Find(UiSelector::Text("Connect")).Tap();
  ui.Pump();
  ui.Find(UiSelector::Text("Disconnect")).Tap();
  ui.Pump();
  Check(ui.Find(UiSelector::Text("Connect")).Exists());
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
