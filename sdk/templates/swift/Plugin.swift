// SPDX-License-Identifier: AGPL-3.0-or-later
import Foundation

public struct BsAppHostContext {
    public let bundleId: UnsafePointer<CChar>?
    public let containerPath: UnsafePointer<CChar>?
    public let viewportWidth: Float
    public let viewportHeight: Float
    public let imguiContext: UnsafeMutableRawPointer?
}

public typealias BsAppCallback = @convention(c) (UnsafePointer<BsAppHostContext>?) -> Void

public struct BsAppDescriptor {
    public let abiVersion: UInt32
    public let bundleId: UnsafePointer<CChar>?
    public let displayName: UnsafePointer<CChar>?
    public let accentRgba: UInt32
    public let inDock: Bool
    public let onLaunch: BsAppCallback?
    public let onRender: BsAppCallback?
    public let onTerminate: BsAppCallback?
}

private let bundleIdCString = strdup("__BUNDLE_ID__")
private let displayNameCString = strdup("__APP_NAME__")

private var descriptor = BsAppDescriptor(
    abiVersion: 1,
    bundleId: bundleIdCString,
    displayName: displayNameCString,
    accentRgba: 0xFFFF375F,
    inDock: false,
    onLaunch: { _ in },
    onRender: { _ in },
    onTerminate: { _ in }
)

@_cdecl("bsios_plugin_entry")
public func bsiosPluginEntry() -> UnsafePointer<BsAppDescriptor> {
    return withUnsafePointer(to: &descriptor) { $0 }
}
