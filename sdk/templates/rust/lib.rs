// SPDX-License-Identifier: AGPL-3.0-or-later
#![allow(non_camel_case_types)]
use std::ffi::c_void;
use std::os::raw::c_char;

#[repr(C)]
pub struct BsAppHostContext {
    pub bundle_id: *const c_char,
    pub container_path: *const c_char,
    pub viewport_width: f32,
    pub viewport_height: f32,
    pub imgui_context: *mut c_void,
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

unsafe impl Sync for BsAppDescriptor {}

extern "C" fn on_launch(_ctx: *const BsAppHostContext) {}
extern "C" fn on_render(_ctx: *const BsAppHostContext) {}
extern "C" fn on_terminate(_ctx: *const BsAppHostContext) {}

static BUNDLE_ID: &[u8] = b"__BUNDLE_ID__\0";
static DISPLAY_NAME: &[u8] = b"__APP_NAME__\0";

static DESCRIPTOR: BsAppDescriptor = BsAppDescriptor {
    abi_version: 1,
    bundle_id: BUNDLE_ID.as_ptr() as *const c_char,
    display_name: DISPLAY_NAME.as_ptr() as *const c_char,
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
