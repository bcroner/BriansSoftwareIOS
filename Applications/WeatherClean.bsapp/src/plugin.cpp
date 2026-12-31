// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"

#include <cstdio>

namespace {

int g_city_idx = 0;

void on_launch(const foundationclean::BsAppHostContext* /*ctx*/) {}

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));
    struct City { const char* name; int temp_f; const char* sky; };
    static constexpr City kCities[] = {{"Anaheim", 74, "Clear and sunny"}, {"San Francisco", 61, "Coastal breeze"}, {"Tokyo", 52, "Crisp evening"}};

    ImGui::SetCursorPos(ImVec2(14.0f, 90.0f));
    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine();
        if (ImGui::Button(kCities[i].name)) g_city_idx = i;
    }
    const City& c = kCities[g_city_idx];
    ImVec2 win = ImGui::GetWindowPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    char temp[16];
    std::snprintf(temp, sizeof(temp), "%d\xC2\xB0", c.temp_f);
    dl->AddText(nullptr, 26.0f, ImVec2(win.x + 20.0f, win.y + 150.0f), IM_COL32_WHITE, c.name);
    dl->AddText(nullptr, 92.0f, ImVec2(win.x + 16.0f, win.y + 176.0f), IM_COL32_WHITE, temp);
    dl->AddText(nullptr, 19.0f, ImVec2(win.x + 20.0f, win.y + 280.0f), IM_COL32(255, 214, 64, 255), c.sky);
    ImGui::SetCursorPos(ImVec2(20.0f, 322.0f));
    ImGui::PushTextWrapPos(ctx->viewport_width - 14.0f);
    ImGui::TextDisabled("Sample data for the plugin demo, not a live forecast.");
    ImGui::PopTextWrapPos();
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
