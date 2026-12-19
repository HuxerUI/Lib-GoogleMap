#include "map_internal.h"

#include <huxerui/android/platform_registry.h>

#include <utility>

namespace huxerui::googlemap {

bool IsSupported() noexcept {
  return true;
}

void Install(ApplicationContext& context) {
  android::JavaPlatformViewFactory<detail::MapProperties, MapController> factory{
      .class_name = "org.huxerui.lib.googlemap.GoogleMapFactory",
      .connect = [](const MapController& controller, PlatformChannel channel) {
        detail::ControllerAccess::Connect(controller, [channel](std::string method, PlatformPayload payload) {
          if (!channel.IsOpen()) {
            return false;
          }
          channel.Invoke(std::move(method), std::move(payload), [](PlatformResult<PlatformPayload>) {});
          return true;
        });
        channel.Invoke<std::monostate>("sync", [](PlatformResult<std::monostate>) {});
      },
      .disconnect = detail::ControllerAccess::Disconnect,
  };
  context.RegisterPlatformView<detail::MapProperties, MapController>(detail::view_type, std::move(factory));
}

} // namespace huxerui::googlemap
