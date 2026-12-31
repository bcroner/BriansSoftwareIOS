// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/photos_app.hpp"
#include "imgui.h"
#include "mediaclean/image.hpp"

#include <algorithm>

namespace bsios_apps {

namespace {

mediaclean::Image shrink(const mediaclean::Image& img, int side) {
    int step = std::max(1, std::max(img.width, img.height) / side);
    if (step == 1) return img;
    mediaclean::Image out;
    out.resize(std::max(1, img.width / step), std::max(1, img.height / step));
    for (int y = 0; y < out.height; ++y) {
        for (int x = 0; x < out.width; ++x) {
            uint32_t sum[4] = {};
            uint32_t n = 0;
            for (int j = y * step; j < std::min(img.height, (y + 1) * step); ++j) {
                for (int i = x * step; i < std::min(img.width, (x + 1) * step); ++i, ++n) {
                    uint32_t p = img.pixels[static_cast<size_t>(j) * static_cast<size_t>(img.width) + static_cast<size_t>(i)];
                    for (int c = 0; c < 4; ++c) sum[c] += (p >> (8 * c)) & 255;
                }
            }
            uint32_t v = 0;
            for (int c = 0; c < 4; ++c) v |= (sum[c] / std::max(1u, n)) << (8 * c);
            out.pixels[static_cast<size_t>(y) * static_cast<size_t>(out.width) + static_cast<size_t>(x)] = v;
        }
    }
    return out;
}

} // namespace

PhotosApp::PhotosApp(std::filesystem::path container_dir) : docs_dir_(std::move(container_dir) / "Documents") {
    refresh_library();
}

void PhotosApp::refresh_library() {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        std::error_code ec2;
        auto ext = entry.path().extension();
        if (entry.is_regular_file(ec2) && (ext == ".ppm" || ext == ".png")) files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    std::string open_name = selected_idx_ >= 0 ? library_[static_cast<size_t>(selected_idx_)].path.string() : "";
    std::vector<Photo> next;
    for (auto& f : files) {
        auto old = std::find_if(library_.begin(), library_.end(), [&](const Photo& p) { return p.path == f; });
        if (old != library_.end()) {
            next.push_back(std::move(*old));
            old->path.clear();
        } else {
            next.emplace_back().path = f;
        }
    }
    library_ = std::move(next);
    selected_idx_ = -1;
    for (size_t i = 0; i < library_.size(); ++i) {
        if (!open_name.empty() && library_[i].path == open_name) selected_idx_ = static_cast<int>(i);
    }
}

void PhotosApp::open(int index) {
    selected_idx_ = index;
    confirm_delete_ = false;
    mediaclean::Image img;
    if (mediaclean::load_image(library_[static_cast<size_t>(index)].path, img)) full_.set(shrink(img, 2048));
    else full_.reset();
}

void PhotosApp::render(float width, float height) {
    if (selected_idx_ >= 0) {
        auto& photo = library_[static_cast<size_t>(selected_idx_)];
        uikitclean::title_bar(photo.path.filename().string().c_str(), 0xFFFF9F0A);
        if (uikitclean::title_button("All Photos", width)) {
            selected_idx_ = -1;
            full_.reset();
            return;
        }
        ImVec2 win = ImGui::GetWindowPos();
        float h = height - uikitclean::kContentY - 80.0f;
        if (full_.valid()) full_.draw_fit(win.x + 14.0f, win.y + uikitclean::kContentY, width - 28.0f, h);
        else ImGui::TextDisabled("This file could not be decoded.");
        int count = static_cast<int>(library_.size());
        ImGui::SetCursorPos(ImVec2(14.0f, height - 74.0f));
        if (ImGui::Button("<", ImVec2(60.0f, 34.0f))) { open((selected_idx_ + count - 1) % count); return; }
        ImGui::SameLine();
        if (ImGui::Button(">", ImVec2(60.0f, 34.0f))) { open((selected_idx_ + 1) % count); return; }
        ImGui::SameLine(width - 134.0f);
        if (ImGui::Button(confirm_delete_ ? "Really delete" : "Delete", ImVec2(120.0f, 34.0f))) {
            if (confirm_delete_) {
                std::error_code ec;
                std::filesystem::remove(photo.path, ec);
                selected_idx_ = -1;
                full_.reset();
                refresh_library();
            }
            confirm_delete_ = !confirm_delete_;
        }
        return;
    }

    uikitclean::title_bar(("Photos (" + std::to_string(library_.size()) + ")").c_str(), 0xFFFF9F0A);
    if (library_.empty()) {
        ImGui::PushTextWrapPos(width - 14.0f);
        ImGui::TextUnformatted("No photos yet. Take one with Camera, or put .png or .ppm files in this app's Documents folder.");
        ImGui::PopTextWrapPos();
        return;
    }
    ImGui::BeginChild("##PhotoGrid", ImVec2(width - 28.0f, height - uikitclean::kContentY - 36.0f));
    const float thumb = (width - 28.0f - 24.0f) / 3.0f;
    int decoded = 0;
    for (size_t i = 0; i < library_.size(); ++i) {
        auto& p = library_[i];
        ImGui::PushID(static_cast<int>(i));
        ImVec2 at(static_cast<float>(i % 3) * (thumb + 6.0f), static_cast<float>(i / 3) * (thumb + 28.0f));
        ImGui::SetCursorPos(at);
        if (ImGui::InvisibleButton("##thumb", ImVec2(thumb, thumb))) open(static_cast<int>(i));
        ImVec2 lo = ImGui::GetItemRectMin();
        if (ImGui::IsItemVisible()) {
            if (!p.tried && decoded < 2) { // spread decoding over frames
                p.tried = true;
                ++decoded;
                mediaclean::Image img;
                if (mediaclean::load_image(p.path, img)) p.thumb.set(shrink(img, 256));
            }
            ImGui::GetWindowDrawList()->AddRectFilled(lo, ImVec2(lo.x + thumb, lo.y + thumb), IM_COL32(255, 255, 255, 14), 8.0f);
            p.thumb.draw_fit(lo.x, lo.y, thumb, thumb);
        }
        ImGui::SetCursorPos(ImVec2(at.x, at.y + thumb + 2.0f));
        ImGui::TextDisabled("%s", p.path.stem().string().c_str());
        ImGui::PopID();
        if (selected_idx_ >= 0) break;
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
