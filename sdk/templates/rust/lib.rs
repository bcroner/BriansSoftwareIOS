// SPDX-License-Identifier: AGPL-3.0-or-later
use std::ffi::{c_char, c_void, CString};
use std::sync::atomic::{AtomicU32, Ordering};

#[repr(C)]
pub struct BsAppUiApi {
    pub text: extern "C" fn(*const c_char),
    pub heading: extern "C" fn(*const c_char),
    pub button: extern "C" fn(*const c_char) -> bool,
    pub checkbox: extern "C" fn(*const c_char, *mut bool) -> bool,
    pub slider: extern "C" fn(*const c_char, *mut f32, f32, f32) -> bool,
    pub separator: extern "C" fn(),
    pub same_line: extern "C" fn(),
}

#[repr(C)]
pub struct BsAppHostContext {
    pub bundle_id: *const c_char,
    pub container_path: *const c_char,
    pub viewport_width: f32,
    pub viewport_height: f32,
    pub imgui_context: *mut c_void,
    pub ui: *const BsAppUiApi,
}

#[repr(C)]
pub struct BsAppDescriptor {
    pub abi_version: u32,
    pub bundle_id: *const c_char,
    pub display_name: *const c_char,
    pub accent_rgba: u32,
    pub in_dock: bool,
    pub on_launch: extern "C" fn(*const BsAppHostContext),
    pub on_render: extern "C" fn(*const BsAppHostContext),
    pub on_terminate: extern "C" fn(*const BsAppHostContext),
}

// The pointers refer to string literals, which are immutable.
unsafe impl Sync for BsAppDescriptor {}

static TAPS: AtomicU32 = AtomicU32::new(0);

extern "C" fn on_launch(_ctx: *const BsAppHostContext) {
    TAPS.store(0, Ordering::Relaxed);
}

extern "C" fn on_render(ctx: *const BsAppHostContext) {
    // The host passes a valid context and UI table for the whole call.
    let ui = unsafe { &*(*ctx).ui };
    (ui.heading)(DISPLAY_NAME.as_ptr().cast());
    if (ui.button)(b"Tap me\0".as_ptr().cast()) {
        TAPS.fetch_add(1, Ordering::Relaxed);
    }
    if let Ok(line) = CString::new(format!("Tapped {} times", TAPS.load(Ordering::Relaxed))) {
        (ui.text)(line.as_ptr());
    }
}

extern "C" fn on_terminate(_ctx: *const BsAppHostContext) {}

const BUNDLE_ID: &[u8] = b"__BUNDLE_ID__\0";
const DISPLAY_NAME: &[u8] = b"__APP_NAME__\0";

static DESCRIPTOR: BsAppDescriptor = BsAppDescriptor {
    abi_version: 2,
    bundle_id: BUNDLE_ID.as_ptr().cast(),
    display_name: DISPLAY_NAME.as_ptr().cast(),
    accent_rgba: 0xFFFF9F0A,
    in_dock: false,
    on_launch,
    on_render,
    on_terminate,
};

#[no_mangle]
pub extern "C" fn bsios_plugin_entry() -> *const BsAppDescriptor {
    &DESCRIPTOR
}
