// SPDX-License-Identifier: AGPL-3.0-or-later
// Built with -import-objc-header sdk/include/bsapp.h, which supplies the types.
#if canImport(Darwin)
import Darwin
#else
import Glibc
#endif

private var taps = 0

// The host keeps this pointer for the life of the process, so it is allocated
// once and never freed.
private let descriptor: UnsafeMutablePointer<BsAppDescriptor> = {
    let d = UnsafeMutablePointer<BsAppDescriptor>.allocate(capacity: 1)
    d.initialize(to: BsAppDescriptor(
        abi_version: 2,
        bundle_id: UnsafePointer(strdup("__BUNDLE_ID__")),
        display_name: UnsafePointer(strdup("__APP_NAME__")),
        accent_rgba: 0xFFFF375F,
        in_dock: false,
        on_launch: { _ in taps = 0 },
        on_render: { ctx in
            guard let ui = ctx?.pointee.ui?.pointee else { return }
            ui.heading("__APP_NAME__")
            if ui.button("Tap me") { taps += 1 }
            ui.text("Tapped \(taps) times")
        },
        on_terminate: { _ in }
    ))
    return d
}()

@_cdecl("bsios_plugin_entry")
public func pluginEntry() -> UnsafeRawPointer { UnsafeRawPointer(descriptor) }
