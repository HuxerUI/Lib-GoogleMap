# Google Maps preview

[Library guide](../../README.md)

Explore three stops in Tokyo. Switch between English and Simplified Chinese, change the map type, toggle traffic and gestures, or hide the markers and their connecting line. The line connects the supplied coordinates directly. The app does not need the device's location.

Run the commands below from `examples/preview` with `HUXERUI_HOME` set to your SDK. Use a separate, restricted API key for each platform. Keep the keys out of version control.

## Android

Use Android 7.0 (API 24) or newer with Google Play services. Enable Maps SDK for Android. Restrict the key to `org.huxerui.lib.googlemap.preview` and the signing certificate of your build.

Set `GOOGLE_MAPS_ANDROID_API_KEY` in the build environment or add `googlemaps.apiKey=YOUR_ANDROID_KEY` to `platform/android/local.properties`. The environment variable takes precedence.

```sh
huxerui build android --config debug --abi arm64-v8a
huxerui run android
```

For an x86_64 emulator, build with `--abi x86_64`.

## iOS

On macOS, use Xcode with an iOS 17 or newer target. Enable Maps SDK for iOS. Restrict the key to the app's bundle ID, initially `org.huxerui.lib.googlemap.preview`.

Copy [Local.xcconfig.example](platform/ios/Config/Local.xcconfig.example) to `platform/ios/Config/Local.xcconfig`. Set `GOOGLE_MAPS_IOS_API_KEY` and your signing team in `DEVELOPMENT_TEAM`. Run the preview with the HuxerUI CLI so it integrates the Google Maps Swift package.

```sh
huxerui run ios
```

## What to check

- Without a key, the preview explains the configuration and disables camera controls. On desktop it shows a platform notice.
- With a valid key, choose **Tokyo Station**, then **Show all stops**. Pan away and switch languages. The camera should stay where you left it.
- Tap a marker, tap or long-press the background and check the status. Change the zoom and check the coordinates after the camera stops.
- Unmount and remount the map. It should frame all three stops again. If controls work but tiles stay blank, check the platform logs and key restrictions.
