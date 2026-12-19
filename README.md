# Lib-GoogleMap

Embed Google Maps in HuxerUI on Android and iOS. The host app owns the API keys and the list of places. The map retains its camera across ordinary recompositions. The library draws supplied paths and markers. It does not request location permissions or calculate routes.

## Integration

```cmake
huxerui_use_library(my_app
    TARGET HuxerUI::GoogleMap
    URL "https://github.com/HuxerUI/Lib-GoogleMap.git"
    COMMIT "<full-commit-sha>"
)
```

Use the full SHA of a published commit. For a tagged release, replace `COMMIT "<full-commit-sha>"` with `TAG "<release-tag>"`. The two selectors are mutually exclusive. The C++ header is `<huxerui/googlemap.h>` and the module is `huxerui.googlemap`.

Add `huxerui::googlemap::Install` to `AppOptions::application_hooks` once. Give the component a bounded frame or use `Grow{}` in a bounded container.

```cpp
#include <huxerui/googlemap.h>
#include <huxerui/huxerui.h>

#include <string>
#include <utility>

using namespace huxerui;
namespace gm = huxerui::googlemap;

[[huxerui::composable]]
View StationMap(State<std::string> selected) {
  auto map = gm::UseMapController();
  constexpr gm::LatLng station{35.6812, 139.7671};
  const gm::CameraPosition home{station, 15.0};

  gm::MapOptions options;
  options.initial_camera = home;
  options.markers = {{"station", station, "Tokyo Station"}};

  return Column {
    gm::GoogleMap(std::move(options), map)
        .On<gm::MapEvents::MarkerClicked>([selected](const std::string& id) {
          selected = id;
          return true;
        })
        .With(Frame{.height = 320.0F}),
    Button("Recenter")
        .OnClick([map, home] { map.AnimateCamera(home); })
        .With(Enabled{map.IsReady()}),
  }.With(Spacing(12.0F));
}
```

## Platform setup

Enable the appropriate Maps SDK in a [Google Cloud project](https://developers.google.com/maps/documentation/android-sdk/cloud-setup) with billing configured. Use separate keys restricted to the respective app and SDK. Do not commit real keys. See [Google's key recommendations](https://developers.google.com/maps/api-security-best-practices).

### Android

Use API 24 or newer and Google Play services. The library defaults to `com.google.android.gms:play-services-maps:20.1.0`. In the host manifest, add this element inside `<application>` and supply the manifest placeholder from your build configuration.

```xml
<meta-data android:name="com.google.android.geo.API_KEY" android:value="${mapsApiKey}" />
```

Register the package name and signing certificate used by the build. The [Android SDK](https://developers.google.com/maps/documentation/android-sdk/config) supplies the native map. The adapter forwards lifecycle events and applies the latest options after asynchronous initialization.

The preview uses `huxeruiMinSdk=24` and `huxeruiStl=c++_shared` in `platform/android/gradle.properties` with the prebuilt HuxerUI 0.8.0 SDK. Match the C++ runtime to your host SDK.

### iOS

The Swift package depends on [Google Maps SDK 11.4.0](https://github.com/googlemaps/ios-maps-sdk/tree/11.4.0) and requires iOS 17 or newer. Set the application deployment target accordingly. Use one initialization path per process.

- In a host that already configures Google Maps, call [GMSServices.provideAPIKey](https://developers.google.com/maps/documentation/ios-sdk/reference/objc/Classes/GMSServices) once before creating maps. Omit the custom Info.plist key.
- Alternatively, set `HuxerUIGoogleMapsAPIKey` in the host's Info.plist from a build setting. The adapter calls `provideAPIKey` once on the first mount. This is the preview's configuration.

## Camera, overlays and events

- `GoogleMap(options)` works without a controller. With a controller, bind one copyable handle to one mounted map. UI-thread commands return false when the map cannot accept them. They are never queued for a future mount.
- `initial_camera` applies once per instance. Pass `CameraPosition{target, zoom, bearing, tilt}` or `FitPoints{points, margin, single_point_zoom}`. Positions are WGS-84 latitude and longitude in degrees. Fit uses the shortest longitude span, including across the antimeridian. One distinct position uses the specified zoom, default 15.
- Use `MoveCamera`, `AnimateCamera`, `ZoomBy` or `StopAnimation` for subsequent changes. `CameraIdle` reports the actual camera and geographic envelope in a `Viewport`. West greater than east means the envelope crosses the antimeridian. Save the camera in app state to restore it across mounts.
- Configure optional [map IDs](https://developers.google.com/maps/documentation/get-map-id) per platform using `map_ids.android` and `map_ids.ios`. Changing the current platform's ID creates a new map. Keys and map IDs serve different purposes.
- Markers and polylines use nonempty IDs unique within each collection. Submit complete lists. Omitted IDs are removed. Provide at least two points per polyline. Width, padding and fit margin use logical pixels. Set `content_padding` when placing app controls over the map. Keep attribution visible.
- `Ready` indicates that the SDK and layout can accept commands. `Loaded` reports the first completed render if available. Neither signal guarantees service authentication. `Clicked` and `LongPressed` provide a `LatLng`. Return true from `MarkerClicked` to consume the tap and show your own UI.
- Invalid inputs throw `std::invalid_argument`. `Failed` reports missing keys, unavailable Play services, initialization failures and rejected camera updates. Some service errors only appear in the SDK logs. After a setup failure, correct the configuration and remount the map.
- `IsSupported()` reports whether the build includes a platform adapter. Desktop and Web builds return false and display a notice.

## Build and test

Set `HUXERUI_HOME` to the SDK. The controller test uses the HuxerUI testing component.

```sh
cmake -S . -B build -DHUXERUI_GOOGLEMAP_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
huxerui build android --config debug --abi arm64-v8a -e preview
```

The [preview](examples/preview/README.md) opens in English and supports Simplified Chinese. The library is [MIT licensed](LICENSE). Google Maps SDKs and services have their own [terms](https://developers.google.com/maps/terms).
