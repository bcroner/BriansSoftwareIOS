// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include "imgui.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

double g_accumulator = 0.0;
double g_current = 0.0;
char g_pending_op = 0;
bool g_reset_next = true;

void apply_op() {
    if (g_pending_op == '+') g_accumulator += g_current;
    else if (g_pending_op == '-') g_accumulator -= g_current;
    else if (g_pending_op == '*') g_accumulator *= g_current;
    else if (g_pending_op == '/' && g_current != 0.0) g_accumulator /= g_current;
    else g_accumulator = g_current;
    g_current = g_accumulator;
}

void on_launch(const foundationclean::BsAppHostContext* /*ctx*/) {
    g_accumulator = 0.0;
    g_current = 0.0;
    g_pending_op = 0;
    g_reset_next = true;
}

void on_render(const foundationclean::BsAppHostContext* ctx) {
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx->imgui_context));

    ImGui::SetCursorPos(ImVec2(16.0f, 54.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.62f, 0.04f, 1.0f), "Calculator (.bsapp Dynamic Plugin)");
    ImGui::Separator();

    char readout[64];
    std::snprintf(readout, sizeof(readout), "%.6g", g_current);
    ImGui::SetWindowFontScale(2.0f);
    ImGui::SetCursorPos(ImVec2(20.0f, 92.0f));
    ImGui::Text("%s", readout);
    ImGui::SetWindowFontScale(1.0f);

    const char* keys[4][4] = {
        {"7", "8", "9", "/"},
        {"4", "5", "6", "*"},
        {"1", "2", "3", "-"},
        {"C", "0", "=", "+"}
    };

    float btn_w = (ctx->viewport_width - 56.0f) / 4.0f;
    float btn_h = 54.0f;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            ImGui::SetCursorPos(ImVec2(16.0f + c * (btn_w + 8.0f), 156.0f + r * (btn_h + 8.0f)));
            const char* k = keys[r][c];
            if (ImGui::Button(k, ImVec2(btn_w, btn_h))) {
                if (k[0] >= '0' && k[0] <= '9') {
                    int digit = k[0] - '0';
                    if (g_reset_next) {
                        g_current = digit;
                        g_reset_next = false;
                    } else {
                        g_current = g_current * 10.0 + digit;
                    }
                } else if (k[0] == 'C') {
                    g_accumulator = 0.0;
                    g_current = 0.0;
                    g_pending_op = 0;
                    g_reset_next = true;
                } else if (k[0] == '=') {
                    apply_op();
                    g_pending_op = 0;
                    g_reset_next = true;
                } else {
                    apply_op();
                    g_pending_op = k[0];
                    g_reset_next = true;
                }
            }
        }
    }
}

void on_terminate(const foundationclean::BsAppHostContext* /*ctx*/) {}

const foundationclean::BsAppDescriptor kDescriptor = {
    1,
    "com.brianssoftware.calculator",
    "Calculator",
    0xFFFF9F0A,
    false,
    on_launch,
    on_render,
    on_terminate
};

} // namespace

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry() {
    return &kDescriptor;
}
