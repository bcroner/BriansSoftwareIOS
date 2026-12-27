// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"

namespace {

void on_launch(const foundationclean::BsAppHostContext* /*ctx*/) {}

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));
    ImGui::SetCursorPos(ImVec2(18.0f, 58.0f));
    ImGui::TextColored(ImVec4(0.35f, 0.80f, 1.0f, 1.0f), "__APP_NAME__ (C++ .bsapp)");
    ImGui::Separator();
    ImGui::SetCursorPos(ImVec2(18.0f, 92.0f));
    ImGui::TextWrapped("Sandbox Container:\n%s", ctx->container_path);
}

void on_terminate(const foundationclean::BsAppHostContext* /*ctx*/) {}

const foundationclean::BsAppDescriptor kDesc = {
    1,
    "__BUNDLE_ID__",
    "__APP_NAME__",
    0xFF30D158,
    false,
    on_launch,
    on_render,
    on_terminate
};

} // namespace

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry() {
    return &kDesc;
}
