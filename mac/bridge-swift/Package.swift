// swift-tools-version:5.9
// Amiga VST Rack - Bridge in Swift (08/12/2026) - SkIzZoLFs / LfsCrew
import PackageDescription

let package = Package(
    name: "AmigaVSTBridge",
    platforms: [.macOS("12.3")],
    targets: [
        .executableTarget(
            name: "AmigaVSTBridge",
            path: "Sources/AmigaVSTBridge"
        )
    ]
)
