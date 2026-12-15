// swift-tools-version:6.0
import PackageDescription

// Release manifest. Each release's tag points this at that release's archive and
// checksum (on a commit that sits on no branch), so depend on a version tag, not on
// a branch.
let package = Package(
    name: "Core-SNES9x",
    platforms: [.iOS(.v17), .tvOS(.v17), .macOS(.v14), .macCatalyst(.v17), .visionOS(.v1), .watchOS(.v9)],
    products: [.library(name: "libsnes9x", targets: ["libsnes9x"])],
    targets: [
        .binaryTarget(
            name: "libsnes9x",
            url: "https://github.com/Provenance-Emu/Core-SNES9x/releases/download/v0.1.2/libsnes9x.xcframework.zip",
            checksum: "f2a73734737ee8e523c1d4d31686d0ea7eb38a4571dccde691957dbc5c7c553d"
        )
    ]
)
