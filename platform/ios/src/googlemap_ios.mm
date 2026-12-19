#include "map_internal.h"

#include <huxerui/ios/platform_registry.h>

#import "../GoogleMap/Sources/GoogleMap/include/HUIGoogleMapHost.h"

#include <memory>
#include <stdexcept>
#include <utility>

namespace huxerui::googlemap {
namespace {

NSString* String(std::string_view text) {
  return [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
}

// Keep the Swift package independent of the host application's C++ framework headers.
id FoundationValue(const PlatformPayload& value) {
  switch (value.Kind()) {
    case PlatformPayloadKind::Null:
      return NSNull.null;
    case PlatformPayloadKind::Boolean:
      return @(value.AsBoolean());
    case PlatformPayloadKind::Integer:
      return @(value.AsInteger());
    case PlatformPayloadKind::Double:
      return @(value.AsDouble());
    case PlatformPayloadKind::String:
      return String(value.AsString());
    case PlatformPayloadKind::List: {
      NSMutableArray* list = [NSMutableArray arrayWithCapacity:value.AsList().size()];
      for (const auto& item : value.AsList()) {
        [list addObject:FoundationValue(item)];
      }
      return list;
    }
    case PlatformPayloadKind::Object: {
      NSMutableDictionary* object = [NSMutableDictionary dictionaryWithCapacity:value.AsObject().size()];
      for (const auto& [key, item] : value.AsObject()) {
        object[String(key)] = FoundationValue(item);
      }
      return object;
    }
    default:
      throw std::invalid_argument("Unsupported Google Maps property");
  }
}

LatLng PointFrom(NSDictionary* fields) {
  return {[fields[@"latitude"] doubleValue], [fields[@"longitude"] doubleValue]};
}

BOOL Dispatch(const PlatformEventEmitter& events, NSString* name, id value) {
  if ([name isEqualToString:@"availability"]) {
    events.Emit<detail::Availability>(static_cast<bool>([value boolValue]));
  } else if ([name isEqualToString:@"ready"]) {
    events.Emit<MapEvents::Ready>();
  } else if ([name isEqualToString:@"loaded"]) {
    events.Emit<MapEvents::Loaded>();
  } else if ([name isEqualToString:@"markerClicked"]) {
    return events.Emit<MapEvents::MarkerClicked>(std::string([value UTF8String])).value_or(false);
  } else if ([name isEqualToString:@"clicked"]) {
    events.Emit<MapEvents::Clicked>(PointFrom(value));
  } else if ([name isEqualToString:@"longPressed"]) {
    events.Emit<MapEvents::LongPressed>(PointFrom(value));
  } else if ([name isEqualToString:@"cameraIdle"]) {
    NSDictionary* camera = value[@"camera"];
    events.Emit<MapEvents::CameraIdle>(Viewport{
        {PointFrom(camera[@"target"]), [camera[@"zoom"] doubleValue], [camera[@"bearing"] doubleValue],
         [camera[@"tilt"] doubleValue]},
        {PointFrom(value[@"southwest"]), PointFrom(value[@"northeast"])},
    });
  } else if ([name isEqualToString:@"failed"]) {
    events.Emit<MapEvents::Failed>(MapError::Decode(PlatformPayload::Object{
        {"code", [value[@"code"] UTF8String]},
        {"message", [value[@"message"] UTF8String]},
    }));
  }
  return NO;
}

struct Instance {
  HUIGoogleMapHost* host = [HUIGoogleMapHost new];

  void Apply(const detail::MapProperties& properties) {
    [host applyOptions:FoundationValue(detail::MapProperties::Encode(properties))];
  }
};

} // namespace

bool IsSupported() noexcept {
  return true;
}

void Install(ApplicationContext& context) {
  ios::PlatformViewFactory<detail::MapProperties, Instance, MapController> factory{
      .create = [](UIViewController*, const detail::MapProperties& properties, PlatformEventEmitter events) {
        auto instance = std::make_shared<Instance>();
        instance->host.emit = ^BOOL(NSString* name, id value) {
          try {
            return Dispatch(events, name, value);
          } catch (...) {
            return NO;
          }
        };
        instance->Apply(properties);
        return instance;
      },
      .view = [](const std::shared_ptr<Instance>& instance) -> UIView* { return instance->host; },
      .update = [](Instance& instance, const detail::MapProperties& properties) { instance.Apply(properties); },
      .dispose = [](Instance& instance) { [instance.host dispose]; },
      .connect = [](Instance& instance, const MapController& controller) {
        __weak HUIGoogleMapHost* host = instance.host;
        detail::ControllerAccess::Connect(controller, [host](std::string method, PlatformPayload args) {
          return static_cast<bool>([host performCommand:String(method) arguments:FoundationValue(args)]);
        });
        [host syncAvailability];
      },
      .disconnect = [](Instance&, const MapController& controller) { detail::ControllerAccess::Disconnect(controller); },
  };
  context.RegisterPlatformView<detail::MapProperties, MapController>(detail::view_type, std::move(factory));
}

} // namespace huxerui::googlemap
