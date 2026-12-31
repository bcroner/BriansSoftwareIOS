// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/camera_app.hpp"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

CameraApp::CameraApp(std::filesystem::path photos_container, foundationclean::PortBus& ipc_bus)
    : photos_docs_(std::move(photos_container) / "Documents"), ipc_bus_(ipc_bus) {}

mediaclean::Image CameraApp::render_scene(int w, int h) const {
    mediaclean::Image img;
    img.resize(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float u = static_cast<float>(x) / static_cast<float>(w), v = static_cast<float>(y) / static_cast<float>(h);
            float c[3] = {0.2f + 0.7f * u, 0.3f + 0.6f * v, 0.5f + 0.4f * std::sin((u + v + phase_) * 6.28f)};
            for (float& k : c) k = std::clamp(k * exposure_, 0.0f, 1.0f);
            if (filter_mode_ == 1) c[0] = c[1] = c[2] = 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2];
            img.pixels[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] =
                IM_COL32(static_cast<int>(c[0] * 255.0f), static_cast<int>(c[1] * 255.0f), static_cast<int>(c[2] * 255.0f), 255);
        }
    }
    return img;
}

std::string CameraApp::capture_snapshot() {
    // Next free number on disk, so a restart never overwrites older photos.
    char name[32];
    std::error_code ec;
    for (int n = 1;; ++n) {
        std::snprintf(name, sizeof(name), "IMG_%04d", n);
        if (!std::filesystem::exists(photos_docs_ / (std::string(name) + ".ppm"), ec) && !std::filesystem::exists(photos_docs_ / (std::string(name) + ".png"), ec)) break;
    }
    std::string filename = std::string(name) + ".png";
    if (!foundationclean::write_file_atomic(photos_docs_ / filename, mediaclean::encode_png(render_scene(480, 640)))) {
        status_ = "Could not save the photo.";
        return "";
    }
    status_ = "Saved " + filename + " to Photos";
    ipc_bus_.send_text("com.brianssoftware.camera", "com.brianssoftware.kernel.ipc", "photo.captured", filename);
    return filename;
}

void CameraApp::render(float width, float height) {
    uikitclean::title_bar("Camera", 0xFFFFD60A);
    viewfinder_.set(render_scene(90, 120));
    ImVec2 win = ImGui::GetWindowPos();
    float vh = height - (uikitclean::kContentY + 190.0f);
    viewfinder_.draw_fit(win.x + 14.0f, win.y + uikitclean::kContentY, width - 28.0f, vh);

    float y = uikitclean::kContentY + vh + 8.0f;
    ImGui::SetCursorPos(ImVec2(16.0f, y));
    ImGui::TextDisabled("Test scene: this device has no camera driver.");
    ImGui::SetCursorPos(ImVec2(16.0f, y + 24.0f));
    ImGui::SetNextItemWidth(width - 110.0f);
    ImGui::SliderFloat("Exposure", &exposure_, 0.4f, 1.8f, "%.2f");
    ImGui::SetCursorPos(ImVec2(16.0f, y + 54.0f));
    ImGui::RadioButton("Color", &filter_mode_, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Mono", &filter_mode_, 1);
    ImGui::SetCursorPos(ImVec2((width - 160.0f) * 0.5f, y + 84.0f));
    if (ImGui::Button("Capture", ImVec2(160.0f, 40.0f))) capture_snapshot();
    ImGui::SetCursorPos(ImVec2(16.0f, y + 130.0f));
    ImGui::TextDisabled("%s", status_.c_str());
}

} // namespace bsios_apps
