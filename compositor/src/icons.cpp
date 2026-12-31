// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/icons.hpp"
#include "uikitclean/widgets.hpp"

#include <cmath>
#include <string>

namespace bsios {

void draw_app_icon(ImDrawList* dl, const AppIcon& app, ImVec2 at, float size) {
    const ImU32 base = uikitclean::argb_to_imgui(app.accent_rgba | 0xFF000000u);
    const ImU32 white = IM_COL32_WHITE, soft = IM_COL32(255, 255, 255, 150);
    dl->AddRectFilled(at, ImVec2(at.x + size, at.y + size), base, size * 0.24f);
    dl->AddRect(at, ImVec2(at.x + size, at.y + size), IM_COL32(255, 255, 255, 36), size * 0.24f);

    // Glyphs are drawn on a 0..1 square.
    auto p = [&](float x, float y) { return ImVec2(at.x + x * size, at.y + y * size); };
    auto line = [&](float x0, float y0, float x1, float y1, float w = 0.055f, ImU32 c = IM_COL32_WHITE) { dl->AddLine(p(x0, y0), p(x1, y1), c, w * size); };
    auto rect = [&](float x0, float y0, float x1, float y1, float r, ImU32 c) { dl->AddRectFilled(p(x0, y0), p(x1, y1), c, r * size); };
    auto disc = [&](float x, float y, float r, ImU32 c) { dl->AddCircleFilled(p(x, y), r * size, c); };
    auto ring = [&](float x, float y, float r, float w = 0.055f) { dl->AddCircle(p(x, y), r * size, IM_COL32_WHITE, 0, w * size); };

    static const std::string kSystem = "com.brianssoftware.";
    const std::string id = app.bundle_id.starts_with(kSystem) ? app.bundle_id.substr(kSystem.size()) : "";
    if (id == "phone") {
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 3; ++c) if (r < 3 || c == 1) disc(0.3f + 0.2f * static_cast<float>(c), 0.23f + 0.18f * static_cast<float>(r), 0.06f, white);
        }
    } else if (id == "safari") {
        ring(0.5f, 0.5f, 0.31f, 0.045f);
        line(0.19f, 0.5f, 0.81f, 0.5f, 0.035f);
        dl->AddEllipse(p(0.5f, 0.5f), ImVec2(0.14f * size, 0.31f * size), white, 0.0f, 0, 0.035f * size);
    } else if (id == "messages") {
        rect(0.18f, 0.24f, 0.82f, 0.68f, 0.18f, white);
        dl->AddTriangleFilled(p(0.28f, 0.62f), p(0.46f, 0.66f), p(0.26f, 0.80f), white);
    } else if (id == "settings") {
        const float knobs[3] = {0.36f, 0.64f, 0.45f};
        for (int i = 0; i < 3; ++i) {
            float y = 0.29f + 0.21f * static_cast<float>(i);
            line(0.2f, y, 0.8f, y, 0.045f, soft);
            disc(knobs[i], y, 0.075f, white);
        }
    } else if (id == "files") {
        rect(0.2f, 0.27f, 0.5f, 0.45f, 0.05f, soft);
        rect(0.2f, 0.35f, 0.8f, 0.74f, 0.06f, white);
    } else if (id == "terminal") {
        line(0.24f, 0.32f, 0.42f, 0.48f, 0.06f);
        line(0.42f, 0.48f, 0.24f, 0.64f, 0.06f);
        line(0.48f, 0.68f, 0.76f, 0.68f, 0.06f);
    } else if (id == "notes") {
        rect(0.24f, 0.18f, 0.76f, 0.82f, 0.06f, white);
        for (int i = 0; i < 4; ++i) line(0.33f, 0.33f + 0.12f * static_cast<float>(i), i == 3 ? 0.53f : 0.67f, 0.33f + 0.12f * static_cast<float>(i), 0.035f, base);
    } else if (id == "maps") {
        dl->AddTriangleFilled(p(0.31f, 0.47f), p(0.69f, 0.47f), p(0.5f, 0.82f), white);
        disc(0.5f, 0.38f, 0.205f, white);
        disc(0.5f, 0.38f, 0.085f, base);
    } else if (id == "photos") {
        rect(0.18f, 0.24f, 0.82f, 0.76f, 0.07f, white);
        disc(0.34f, 0.39f, 0.06f, base);
        dl->AddTriangleFilled(p(0.25f, 0.70f), p(0.45f, 0.46f), p(0.62f, 0.70f), base);
        dl->AddTriangleFilled(p(0.50f, 0.70f), p(0.63f, 0.53f), p(0.76f, 0.70f), base);
    } else if (id == "camera") {
        rect(0.38f, 0.24f, 0.62f, 0.40f, 0.05f, white);
        rect(0.17f, 0.32f, 0.83f, 0.74f, 0.09f, white);
        disc(0.5f, 0.53f, 0.145f, base);
        disc(0.5f, 0.53f, 0.085f, white);
    } else if (id == "appstore") {
        for (int i = 0; i < 3; ++i) rect(i == 1 ? 0.54f : 0.24f, i == 2 ? 0.54f : 0.24f, i == 1 ? 0.76f : 0.46f, i == 2 ? 0.76f : 0.46f, 0.05f, white);
        line(0.65f, 0.54f, 0.65f, 0.76f, 0.05f);
        line(0.54f, 0.65f, 0.76f, 0.65f, 0.05f);
    } else if (id == "health") {
        const ImVec2 pts[] = {p(0.16f, 0.52f), p(0.34f, 0.52f), p(0.42f, 0.30f), p(0.54f, 0.72f), p(0.62f, 0.52f), p(0.84f, 0.52f)};
        dl->AddPolyline(pts, 6, white, ImDrawFlags_None, 0.06f * size);
    } else if (id == "music") {
        disc(0.34f, 0.70f, 0.10f, white);
        disc(0.66f, 0.64f, 0.10f, white);
        line(0.42f, 0.70f, 0.42f, 0.30f, 0.05f);
        line(0.74f, 0.64f, 0.74f, 0.24f, 0.05f);
        line(0.395f, 0.29f, 0.765f, 0.23f, 0.10f);
    } else if (id == "calendar") {
        rect(0.2f, 0.22f, 0.8f, 0.80f, 0.07f, white);
        rect(0.2f, 0.34f, 0.8f, 0.38f, 0.0f, base);
        for (int i = 0; i < 6; ++i) disc(0.34f + 0.16f * static_cast<float>(i % 3), 0.50f + 0.16f * static_cast<float>(i / 3), 0.045f, base);
    } else if (id == "clock") {
        disc(0.5f, 0.5f, 0.32f, white);
        line(0.5f, 0.5f, 0.5f, 0.28f, 0.05f, base);
        line(0.5f, 0.5f, 0.65f, 0.58f, 0.05f, base);
    } else if (id == "activity") {
        const float h[4] = {0.22f, 0.42f, 0.30f, 0.52f};
        for (int i = 0; i < 4; ++i) {
            float x = 0.21f + 0.155f * static_cast<float>(i);
            rect(x, 0.77f - h[i], x + 0.11f, 0.77f, 0.03f, white);
        }
    } else if (id == "watch") {
        rect(0.37f, 0.13f, 0.63f, 0.87f, 0.05f, soft);
        rect(0.27f, 0.26f, 0.73f, 0.74f, 0.11f, white);
        rect(0.74f, 0.42f, 0.79f, 0.54f, 0.02f, white);
        line(0.5f, 0.5f, 0.5f, 0.35f, 0.045f, base);
        line(0.5f, 0.5f, 0.61f, 0.56f, 0.045f, base);
    } else if (id == "voicememos") {
        const float h[7] = {0.08f, 0.18f, 0.30f, 0.14f, 0.24f, 0.12f, 0.06f};
        for (int i = 0; i < 7; ++i) {
            float x = 0.2f + 0.1f * static_cast<float>(i);
            line(x, 0.5f - h[i], x, 0.5f + h[i], 0.045f);
        }
    } else {
        std::string letter = app.display_name.substr(0, 1);
        ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size * 0.58f, 1000.0f, 0.0f, letter.c_str());
        dl->AddText(nullptr, size * 0.58f, ImVec2(at.x + (size - ts.x) * 0.5f, at.y + (size - ts.y) * 0.5f), white, letter.c_str());
    }
}

} // namespace bsios
