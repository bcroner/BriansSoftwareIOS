/* SPDX-License-Identifier: AGPL-3.0-or-later
 * C declarations of the .bsapp plugin ABI, version 2. They mirror
 * frameworks/FoundationClean/include/foundationclean/plugin_loader.hpp. */
#ifndef BSAPP_H
#define BSAPP_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Call these only from on_render. Strings are UTF-8. */
typedef struct {
    void (*text)(const char *utf8);
    void (*heading)(const char *utf8);
    bool (*button)(const char *label);               /* true on the frame it is pressed */
    bool (*checkbox)(const char *label, bool *value); /* true when changed */
    bool (*slider)(const char *label, float *value, float min, float max);
    void (*separator)(void);
    void (*same_line)(void);
} BsAppUiApi;

typedef struct {
    const char *bundle_id;
    const char *container_path; /* private folder: Documents, Library, tmp */
    float viewport_width;
    float viewport_height;
    void *imgui_context; /* for C++ plugins built against Dear ImGui */
    const BsAppUiApi *ui;
} BsAppHostContext;

typedef struct {
    uint32_t abi_version; /* 2 */
    const char *bundle_id;
    const char *display_name;
    uint32_t accent_rgba; /* 0xAARRGGBB */
    bool in_dock;         /* reserved: plugins go on the home screen */
    void (*on_launch)(const BsAppHostContext *ctx);
    void (*on_render)(const BsAppHostContext *ctx);
    void (*on_terminate)(const BsAppHostContext *ctx);
} BsAppDescriptor;

/* The one symbol a plugin exports. The descriptor must stay valid forever. */
const BsAppDescriptor *bsios_plugin_entry(void);

#ifdef __cplusplus
}
#endif
#endif
