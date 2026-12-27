// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/photos_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <fstream>

namespace bsios_apps {

namespace {

bool load_ppm_p6(const std::filesystem::path& path, PpmPreview& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::string magic;
    int maxval = 0;
    ifs >> magic >> out.width >> out.height >> maxval;
    if (magic != "P6" || out.width <= 0 || out.height <= 0 || maxval <= 0) return false;
    ifs.get();

    size_t count = static_cast<size_t>(out.width) * static_cast<size_t>(out.height);
    std::vector<unsigned char> raw(count * 3);
    ifs.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
    if (!ifs) return false;

    out.filename = path.filename().string();
    out.rgba_pixels.resize(count);
    for (size_t i = 0; i < count; ++i) {
        out.rgba_pixels[i] = IM_COL32(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2], 255);
    }
    return true;
}

void draw_ppm_canvas(const PpmPreview& img, ImVec2 p0, ImVec2 size) {
    if (img.width <= 0 || img.height <= 0 || img.rgba_pixels.empty()) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    constexpr int kStep = 4;
    float cell_w = size.x / (static_cast<float>(img.width) / kStep);
    float cell_h = size.y / (static_cast<float>(img.height) / kStep);
    for (int y = 0; y < img.height; y += kStep) {
        for (int x = 0; x < img.width; x += kStep) {
            uint32_t col = img.rgba_pixels[static_cast<size_t>(y) * img.width + x];
            float rx = p0.x + (x / kStep) * cell_w;
            float ry = p0.y + (y / kStep) * cell_h;
            dl->AddRectFilled(ImVec2(rx, ry), ImVec2(rx + cell_w + 1.0f, ry + cell_h + 1.0f), col);
        }
    }
}

} // namespace

PhotosApp::PhotosApp(std::filesystem::path container_dir)
    : docs_dir_(std::move(container_dir) / "Documents") {
    std::error_code ec;
    std::filesystem::create_directories(docs_dir_, ec);
    refresh_library();
}

void PhotosApp::refresh_library() {
    library_.clear();
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".ppm") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        PpmPreview p;
        if (load_ppm_p6(f, p)) {
            library_.push_back(std::move(p));
        }
    }
}

void PhotosApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.62f, 0.04f, 1.0f), "Photos (%zu)", library_.size());
    ImGui::SameLine(width - 90.0f);
    if (ImGui::SmallButton("Refresh")) {
        refresh_library();
    }
    ImGui::Separator();

    if (library_.empty()) {
        ImGui::SetCursorPos(ImVec2(16.0f, 96.0f));
        ImGui::TextWrapped("No photos yet. Open Camera and tap 'Capture Frame' to save a clean-room PPM snapshot.");
        return;
    }

    if (selected_idx_ >= 0 && selected_idx_ < static_cast<int>(library_.size())) {
        ImGui::SetCursorPos(ImVec2(14.0f, 84.0f));
        if (ImGui::SmallButton("< All Photos")) {
            selected_idx_ = -1;
            return;
        }
        ImGui::SameLine();
        ImGui::Text("%s", library_[selected_idx_].filename.c_str());
        ImVec2 win_pos = ImGui::GetWindowPos();
        draw_ppm_canvas(library_[selected_idx_], ImVec2(win_pos.x + 16.0f, win_pos.y + 116.0f), ImVec2(width - 32.0f, height - 180.0f));
        return;
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 86.0f));
    ImGui::BeginChild("##PhotoGrid", ImVec2(width - 28.0f, height - 130.0f), false);
    ImVec2 win_pos = ImGui::GetWindowPos();
    float thumb = (width - 52.0f) / 2.0f;
    for (int i = 0; i < static_cast<int>(library_.size()); ++i) {
        int col = i % 2;
        int row = i / 2;
        float tx = 6.0f + col * (thumb + 10.0f);
        float ty = 6.0f + row * (thumb + 26.0f);
        draw_ppm_canvas(library_[i], ImVec2(win_pos.x + tx, win_pos.y + ty), ImVec2(thumb, thumb));
        ImGui::SetCursorPos(ImVec2(tx, ty));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##thumb", ImVec2(thumb, thumb))) {
            selected_idx_ = i;
        }
        ImGui::PopID();
        ImGui::SetCursorPos(ImVec2(tx, ty + thumb + 2.0f));
        ImGui::TextDisabled("%s", library_[i].filename.c_str());
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
