/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "bsapp.h"
#include <stdio.h>

static int taps;

static void on_launch(const BsAppHostContext *ctx) {
    (void)ctx;
    taps = 0;
}

static void on_render(const BsAppHostContext *ctx) {
    char line[64];
    ctx->ui->heading("__APP_NAME__");
    if (ctx->ui->button("Tap me")) ++taps;
    snprintf(line, sizeof line, "Tapped %d times", taps);
    ctx->ui->text(line);
}

static void on_terminate(const BsAppHostContext *ctx) { (void)ctx; }

static const BsAppDescriptor descriptor = {
    2, "__BUNDLE_ID__", "__APP_NAME__", 0xFF0A84FF, false, on_launch, on_render, on_terminate};

const BsAppDescriptor *bsios_plugin_entry(void) { return &descriptor; }
