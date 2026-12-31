// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"

namespace {

int g_taps = 0;

void on_launch(const foundationclean::BsAppHostContext*) { g_taps = 0; }

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));
    ctx->ui->heading("__APP_NAME__");
    if (ImGui::Button("Tap me", ImVec2(ctx->viewport_width - 28.0f, 40.0f))) ++g_taps;
    ImGui::SetCursorPosX(14.0f);
    ImGui::Text("Tapped %d times", g_taps);
}

void on_terminate(const foundationclean::BsAppHostContext*) {}

const foundationclean::BsAppDescriptor kDescriptor = {
    2, "__BUNDLE_ID__", "__APP_NAME__", 0xFF30D158, false, on_launch, on_render, on_terminate};

} // namespace

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry() { return &kDescriptor; }
