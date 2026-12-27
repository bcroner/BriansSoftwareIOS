// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"

namespace {

int g_city_idx = 0;

void on_launch(const foundationclean::BsAppHostContext* /*ctx*/) {}

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));
    ImGui::SetCursorPos(ImVec2(16.0f, 54.0f));
    ImGui::TextColored(ImVec4(0.35f, 0.80f, 1.0f, 1.0f), "WeatherClean (.bsapp Plugin)");
    ImGui::Separator();

    const char* cities[] = {"Anaheim, CA", "San Francisco, CA", "Tokyo, JP"};
    const char* temps[] = {"74 F  Clear & Sunny", "61 F  Coastal Breeze", "52 F  Crisp Evening"};

    ImGui::SetCursorPos(ImVec2(16.0f, 88.0f));
    for (int i = 0; i < 3; ++i) {
        if (ImGui::SmallButton(cities[i])) {
            g_city_idx = i;
        }
        if (i < 2) ImGui::SameLine();
    }

    ImGui::SetWindowFontScale(1.8f);
    ImGui::SetCursorPos(ImVec2(16.0f, 134.0f));
    ImGui::Text("%s", cities[g_city_idx]);
    ImGui::SetWindowFontScale(1.2f);
    ImGui::SetCursorPos(ImVec2(16.0f, 174.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.84f, 0.25f, 1.0f), "%s", temps[g_city_idx]);
    ImGui::SetWindowFontScale(1.0f);

    ImGui::SetCursorPos(ImVec2(16.0f, 224.0f));
    ImGui::TextDisabled("Sandbox: %s", ctx->container_path);
}

void on_terminate(const foundationclean::BsAppHostContext* /*ctx*/) {}

const foundationclean::BsAppDescriptor kDesc = {
    1,
    "com.brianssoftware.weatherclean",
    "Weather",
    0xFF32ADE6,
    false,
    on_launch,
    on_render,
    on_terminate
};

} // namespace

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry() {
    return &kDesc;
}
