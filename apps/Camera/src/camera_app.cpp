// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/camera_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace bsios_apps {

CameraApp::CameraApp(std::filesystem::path photos_container, foundationclean::PortBus& ipc_bus)
    : photos_docs_(std::move(photos_container) / "Documents"), ipc_bus_(ipc_bus) {
    std::error_code ec;
    std::filesystem::create_directories(photos_docs_, ec);
}

std::string CameraApp::capture_snapshot() {
    ++capture_count_;
    char filename[64];
    std::snprintf(filename, sizeof(filename), "IMG_%04d.ppm", capture_count_);
    std::filesystem::path out_path = photos_docs_ / filename;

    constexpr int kW = 160;
    constexpr int kH = 120;
    std::ofstream ofs(out_path, std::ios::binary | std::ios::trunc);
    if (ofs.is_open()) {
        ofs << "P6\n" << kW << " " << kH << "\n255\n";
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                float u = static_cast<float>(x) / kW;
                float v = static_cast<float>(y) / kH;
                float r = std::clamp((0.2f + 0.7f * u) * exposure_, 0.0f, 1.0f);
                float g = std::clamp((0.3f + 0.6f * v) * exposure_, 0.0f, 1.0f);
                float b = std::clamp((0.5f + 0.4f * std::sin((u + v + capture_count_ * 0.2f) * 6.28f)) * exposure_, 0.0f, 1.0f);
                if (filter_mode_ == 1) {
                    float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                    r = g = b = lum;
                }
                unsigned char rgb[3] = {
                    static_cast<unsigned char>(r * 255.0f),
                    static_cast<unsigned char>(g * 255.0f),
                    static_cast<unsigned char>(b * 255.0f)
                };
                ofs.write(reinterpret_cast<const char*>(rgb), 3);
            }
        }
    }

    last_saved_file_ = filename;
    ipc_bus_.send_text("com.brianssoftware.camera", "com.brianssoftware.kernel.ipc", "photo.captured", filename);
    return filename;
}

void CameraApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.25f, 1.0f), "Camera — Clean-Room Framebuffer ISP");
    ImGui::Separator();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    float vx = win_pos.x + 16.0f;
    float vy = win_pos.y + 88.0f;
    float vw = width - 32.0f;
    float vh = height - 270.0f;

    ImU32 c1 = (filter_mode_ == 1) ? IM_COL32(70, 70, 75, 255) : IM_COL32(36, 98, 178, 255);
    ImU32 c2 = (filter_mode_ == 1) ? IM_COL32(140, 140, 145, 255) : IM_COL32(196, 94, 62, 255);
    dl->AddRectFilledMultiColor(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh), c1, c2, c2, c1);
    dl->AddRect(ImVec2(vx + vw * 0.35f, vy + vh * 0.35f), ImVec2(vx + vw * 0.65f, vy + vh * 0.65f), IM_COL32(255, 215, 0, 220), 4.0f, 0, 2.0f);

    ImGui::SetCursorPos(ImVec2(16.0f, height - 170.0f));
    ImGui::SliderFloat("Exposure", &exposure_, 0.4f, 1.8f);
    ImGui::SetCursorPos(ImVec2(16.0f, height - 138.0f));
    ImGui::RadioButton("Vivid Color", &filter_mode_, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Mono Noir", &filter_mode_, 1);

    ImGui::SetCursorPos(ImVec2((width - 160.0f) * 0.5f, height - 96.0f));
    if (ImGui::Button("Capture Frame", ImVec2(160.0f, 38.0f))) {
        capture_snapshot();
    }

    if (!last_saved_file_.empty()) {
        ImGui::SetCursorPos(ImVec2(16.0f, height - 52.0f));
        ImGui::TextDisabled("Saved: %s", last_saved_file_.c_str());
    }
}

} // namespace bsios_apps
