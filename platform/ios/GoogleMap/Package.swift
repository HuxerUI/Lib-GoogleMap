// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "Lib-GoogleMap",
    platforms: [.iOS(.v17)],
    products: [.library(name: "GoogleMap", targets: ["GoogleMap"])],
    dependencies: [
        .package(url: "https://github.com/googlemaps/ios-maps-sdk.git", exact: "11.4.0")
    ],
    targets: [
        .target(
            name: "GoogleMap",
            dependencies: [.product(name: "GoogleMaps", package: "ios-maps-sdk")],
            publicHeadersPath: "include"
        )
    ]
)
