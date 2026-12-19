#include "map_internal.h"

#include <huxerui/state.h>

#include <cmath>
#include <stdexcept>
#include <utility>

namespace huxerui::googlemap {

struct MapController::Impl {
  State<bool> ready{false};
  detail::ControllerAccess::Send send;

  bool Request(std::string method, PlatformPayload payload = {}) const {
    return send && ready && send(std::move(method), std::move(payload));
  }
};

void detail::ControllerAccess::Connect(const MapController& controller, Send send) {
  if (controller.impl_->send) {
    throw std::logic_error("A MapController can only be attached to one GoogleMap at a time");
  }
  controller.impl_->send = std::move(send);
}

void detail::ControllerAccess::SetReady(const MapController& controller, bool ready) {
  controller.impl_->ready = ready && static_cast<bool>(controller.impl_->send);
}

void detail::ControllerAccess::Disconnect(const MapController& controller) {
  controller.impl_->send = {};
  controller.impl_->ready = false;
}

MapController::MapController() : impl_(std::make_shared<Impl>()) {}

bool MapController::IsReady() const {
  return impl_->ready;
}

bool MapController::MoveCamera(CameraTarget target) const {
  return impl_->Request("move", detail::EncodeTarget(target));
}

bool MapController::AnimateCamera(CameraTarget target) const {
  return impl_->Request("animate", detail::EncodeTarget(target));
}

bool MapController::ZoomBy(double delta) const {
  if (!std::isfinite(delta)) {
    throw std::invalid_argument("Zoom delta must be finite");
  }
  return impl_->Request("zoomBy", delta);
}

bool MapController::StopAnimation() const {
  return impl_->Request("stop");
}

MapController UseMapController(const std::source_location& location) {
  return UseState(MapController{}, location);
}

View GoogleMap(MapOptions options, std::optional<MapController> controller) {
  detail::Validate(options);
  if (!IsSupported()) {
    return Text("Google Maps requires Android or iOS.");
  }
  PlatformView map(detail::view_type, detail::MapProperties{std::move(options)});
  if (!controller) {
    return map;
  }
  return std::move(map)
      .Controller(*controller)
      .On<detail::Availability>([handle = *controller](bool ready) {
        detail::ControllerAccess::SetReady(handle, ready);
      });
}

} // namespace huxerui::googlemap
