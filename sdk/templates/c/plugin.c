// SPDX-License-Identifier: AGPL-3.0-or-later
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    const char* bundle_id;
    const char* container_path;
    float viewport_width;
    float viewport_height;
    void* imgui_context;
} BsAppHostContext;

typedef struct {
    uint32_t abi_version;
    const char* bundle_id;
    const char* display_name;
    uint32_t accent_rgba;
    bool in_dock;
    void (*on_launch)(const BsAppHostContext* ctx);
    void (*on_render)(const BsAppHostContext* ctx);
    void (*on_terminate)(const BsAppHostContext* ctx);
} BsAppDescriptor;

static void on_launch(const BsAppHostContext* ctx) {
    (void)ctx;
}

static void on_render(const BsAppHostContext* ctx) {
    (void)ctx;
}

static void on_terminate(const BsAppHostContext* ctx) {
    (void)ctx;
}

static const BsAppDescriptor kDesc = {
    1,
    "__BUNDLE_ID__",
    "__APP_NAME__",
    0xFF0A84FF,
    false,
    on_launch,
    on_render,
    on_terminate
};

const BsAppDescriptor* bsios_plugin_entry(void) {
    return &kDesc;
}
