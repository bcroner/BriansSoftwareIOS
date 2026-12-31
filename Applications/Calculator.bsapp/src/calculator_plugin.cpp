// SPDX-License-Identifier: AGPL-3.0-or-later
#include "calculator_engine.hpp"
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"

#include <algorithm>

namespace {

calculator::Engine g_engine;
bool g_scientific = false;

void on_launch(const foundationclean::BsAppHostContext*) { g_engine = {}; }
void on_terminate(const foundationclean::BsAppHostContext*) {}

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));
    const float w = ctx->viewport_width, h = ctx->viewport_height, gap = 8.0f, x0 = 14.0f;

    ImGui::SetCursorPos(ImVec2(w - 110.0f, 50.0f));
    if (ImGui::Button(g_scientific ? "Basic" : "Scientific", ImVec2(96.0f, 0.0f))) g_scientific = !g_scientific;

    static const char* const kSci[2][4] = {{"sin", "cos", "tan", "sqrt"}, {"x^2", "ln", "1/x", "pi"}};
    static const char* const kKeys[5][4] = {{"C", "+/-", "%", "/"}, {"7", "8", "9", "*"}, {"4", "5", "6", "-"}, {"1", "2", "3", "+"}, {"0", "0", ".", "="}};
    const float bw = (w - x0 * 2.0f - gap * 3.0f) / 4.0f;
    const float bh = std::min(76.0f, (h - (g_scientific ? 330.0f : 230.0f) - gap * 5.0f) / 5.0f);
    const float bottom = h - 44.0f;
    float top = bottom - (bh + gap) * 5.0f;

    auto key = [&](const char* k, float x, float y, float kw, float kh, ImU32 color) {
        ImGui::SetCursorPos(ImVec2(x, y));
        ImGui::PushStyleColor(ImGuiCol_Button, color);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, kh * 0.4f);
        if (ImGui::Button(k, ImVec2(kw, kh))) g_engine.press(k);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
    };
    const ImU32 grey = IM_COL32(58, 62, 72, 255), light = IM_COL32(96, 101, 114, 255), orange = IM_COL32(255, 159, 10, 255);
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (r == 4 && c == 1) continue; // covered by the wide 0
            const char* k = kKeys[r][c];
            bool active = k[1] == '\0' && k[0] == g_engine.pending() && g_engine.pending() != 0;
            key(k, x0 + static_cast<float>(c) * (bw + gap), top + static_cast<float>(r) * (bh + gap), r == 4 && c == 0 ? bw * 2.0f + gap : bw, bh,
                c == 3 ? (active ? IM_COL32(255, 205, 120, 255) : orange) : r == 0 ? light : grey);
        }
    }
    if (g_scientific) {
        top -= 2.0f * (44.0f + gap);
        for (int r = 0; r < 2; ++r) {
            for (int c = 0; c < 4; ++c) key(kSci[r][c], x0 + static_cast<float>(c) * (bw + gap), top + static_cast<float>(r) * (44.0f + gap), bw, 44.0f, IM_COL32(40, 44, 54, 255));
        }
    }

    const std::string text = g_engine.display();
    float size = 60.0f;
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, 10000.0f, 0.0f, text.c_str());
    if (ts.x > w - 40.0f) {
        size *= (w - 40.0f) / ts.x;
        ts = ImGui::GetFont()->CalcTextSizeA(size, 10000.0f, 0.0f, text.c_str());
    }
    ImVec2 win = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddText(nullptr, size, ImVec2(win.x + w - 20.0f - ts.x, win.y + top - ts.y - 14.0f), IM_COL32_WHITE, text.c_str());
}

const foundationclean::BsAppDescriptor kDescriptor = {
    1, "com.brianssoftware.calculator", "Calculator", 0xFFFF9F0A, false, on_launch, on_render, on_terminate};

} // namespace

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry() {
    return &kDescriptor;
}
