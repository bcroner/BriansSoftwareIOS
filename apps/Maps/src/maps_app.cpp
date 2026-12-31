// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/maps_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "mediaclean/image.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kTile = 256.0f;
constexpr size_t kMaxTiles = 96;

std::string url_for(int z, int x, int y) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "https://tile.openstreetmap.org/%d/%d/%d.png", z, x, y);
    return buf;
}
} // namespace

MapsApp::MapsApp(std::filesystem::path container_dir, const bsios::HardwareHAL& hal)
    : cache_dir_(std::move(container_dir) / "Library" / "Caches" / "tiles"), hal_(hal) {
    set_coordinates(33.8366, -117.9143, 13);
}

void MapsApp::set_coordinates(double lat, double lon, int zoom) {
    lat = std::clamp(lat, -85.0511, 85.0511);
    lon = std::clamp(lon, -180.0, 180.0);
    x_ = std::min((lon + 180.0) / 360.0, std::nextafter(1.0, 0.0));
    y_ = std::clamp((1.0 - std::asinh(std::tan(lat * kPi / 180.0)) / kPi) / 2.0, 0.0, std::nextafter(1.0, 0.0));
    zoom_ = std::clamp(zoom, 1, 19);
}

double MapsApp::latitude() const { return std::atan(std::sinh(kPi * (1.0 - 2.0 * y_))) * 180.0 / kPi; }
double MapsApp::longitude() const { return x_ * 360.0 - 180.0; }

std::string MapsApp::tile_url() const {
    double n = static_cast<double>(1 << zoom_);
    return url_for(zoom_, static_cast<int>(x_ * n), static_cast<int>(y_ * n));
}

std::filesystem::path MapsApp::tile_path(const Key& k) const {
    auto [z, x, y] = k;
    return cache_dir_ / std::to_string(z) / std::to_string(x) / (std::to_string(y) + ".png");
}

bool MapsApp::load_cached(const Key& k, Tile& t) {
    mediaclean::Image img;
    if (!mediaclean::load_image(tile_path(k), img)) return false;
    t.texture.set(img);
    t.loaded = true;
    return true;
}

void MapsApp::update(double dt) {
    clock_ += dt;
    if (!fetch_.poll()) return;
    auto it = tiles_.find(fetching_);
    if (it == tiles_.end()) return;
    mediaclean::Image img;
    if (fetch_.ok() && mediaclean::decode_png(fetch_.body(), img)) {
        foundationclean::write_file_atomic(tile_path(fetching_), fetch_.body());
        it->second.texture.set(img);
        it->second.loaded = true;
        status_.clear();
    } else {
        it->second.retry_at = clock_ + 30.0;
        status_ = "Map tiles unavailable: " + (fetch_.ok() ? std::string("bad image") : fetch_.error().substr(0, fetch_.error().find('\n')));
    }
}

void MapsApp::render(float width, float height) {
    ++frame_;
    uikitclean::title_bar(("Maps: " + place_).c_str(), 0xFF64D2FF);
    struct Place { const char* button; const char* name; double lat, lon; };
    static constexpr Place kPlaces[] = {{"Anaheim", "Anaheim, CA", 33.8366, -117.9143}, {"San Francisco", "San Francisco, CA", 37.7749, -122.4194}, {"Tokyo", "Tokyo, JP", 35.6762, 139.6503}};
    for (const auto& p : kPlaces) {
        if (ImGui::Button(p.button)) {
            place_ = p.name;
            set_coordinates(p.lat, p.lon, 13);
        }
        ImGui::SameLine();
    }
    ImGui::NewLine();

    ImVec2 win = ImGui::GetWindowPos();
    const float top = 126.0f, mw = width - 28.0f, mh = height - top - 104.0f;
    ImVec2 p0(win.x + 14.0f, win.y + top), p1(p0.x + mw, p0.y + mh);
    ImGui::SetCursorPos(ImVec2(14.0f, top));
    ImGui::InvisibleButton("##Map", ImVec2(mw, mh));
    const int n = 1 << zoom_;
    const double world = static_cast<double>(n) * kTile;
    if (ImGui::IsItemActive()) {
        ImVec2 d = ImGui::GetIO().MouseDelta;
        if (d.x != 0.0f || d.y != 0.0f) place_ = "Dropped pin";
        x_ -= d.x / world;
        x_ -= std::floor(x_);
        y_ = std::clamp(y_ - d.y / world, 0.0, std::nextafter(1.0, 0.0));
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(p0, p1, true);
    dl->AddRectFilled(p0, p1, IM_COL32(38, 50, 58, 255));
    const double left = x_ * world - mw * 0.5, up = y_ * world - mh * 0.5;
    const int tx0 = static_cast<int>(std::floor(left / kTile)), tx1 = static_cast<int>(std::floor((left + mw) / kTile));
    const int ty0 = std::max(0, static_cast<int>(std::floor(up / kTile))), ty1 = std::min(n - 1, static_cast<int>(std::floor((up + mh) / kTile)));
    Key want{};
    double want_dist = 1e18;
    int decoded = 0;
    for (int ty = ty0; ty <= ty1; ++ty) {
        for (int tx = tx0; tx <= tx1; ++tx) {
            Key k{zoom_, ((tx % n) + n) % n, ty};
            auto [it, fresh] = tiles_.try_emplace(k);
            Tile& t = it->second;
            if (fresh) {
                std::error_code ec;
                if (!std::filesystem::exists(tile_path(k), ec)) t.retry_at = 0.0;
                else if (decoded < 3) { load_cached(k, t); ++decoded; }
                else { tiles_.erase(it); continue; } // next frame
            }
            t.last_used = frame_;
            float sx = p0.x + static_cast<float>(tx * static_cast<double>(kTile) - left), sy = p0.y + static_cast<float>(ty * static_cast<double>(kTile) - up);
            sx = std::floor(sx);
            sy = std::floor(sy);
            if (t.loaded) {
                t.texture.draw(sx, sy, kTile, kTile);
                continue;
            }
            dl->AddRect(ImVec2(sx, sy), ImVec2(sx + kTile + 1.0f, sy + kTile + 1.0f), IM_COL32(80, 105, 118, 120));
            double dx = (tx + 0.5) * kTile - (left + mw * 0.5), dy = (ty + 0.5) * kTile - (up + mh * 0.5);
            if (clock_ >= t.retry_at && dx * dx + dy * dy < want_dist) {
                want_dist = dx * dx + dy * dy;
                want = k;
            }
        }
    }
    ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
    dl->AddCircleFilled(c, 16.0f, IM_COL32(0, 122, 255, 60));
    dl->AddCircleFilled(c, 7.0f, IM_COL32(255, 255, 255, 255));
    dl->AddCircleFilled(c, 5.0f, IM_COL32(0, 122, 255, 255));
    const char* credit = "\xC2\xA9 OpenStreetMap contributors";
    ImVec2 cs = ImGui::CalcTextSize(credit);
    dl->AddRectFilled(ImVec2(p1.x - cs.x - 10.0f, p1.y - cs.y - 6.0f), p1, IM_COL32(255, 255, 255, 200));
    dl->AddText(ImVec2(p1.x - cs.x - 5.0f, p1.y - cs.y - 3.0f), IM_COL32(20, 20, 20, 255), credit);
    dl->PopClipRect();

    if (want_dist < 1e17 && !fetch_.running()) {
        const auto& tel = hal_.telemetry();
        if (tel.airplane_mode) {
            status_ = "Airplane Mode is on. Showing saved tiles only.";
        } else {
            fetching_ = want;
            auto [z, x, y] = want;
            if (!fetch_.start(url_for(z, x, y), 1024 * 1024)) {
                status_ = fetch_.error();
                tiles_[want].retry_at = clock_ + 30.0;
            }
        }
    }
    while (tiles_.size() > kMaxTiles) {
        auto old = std::min_element(tiles_.begin(), tiles_.end(), [](const auto& a, const auto& b) { return a.second.last_used < b.second.last_used; });
        if (old->second.last_used == frame_) break;
        tiles_.erase(old);
    }

    ImGui::SetCursorPos(ImVec2(14.0f, height - 96.0f));
    if (ImGui::Button("+", ImVec2(48.0f, 32.0f))) zoom_ = std::min(19, zoom_ + 1);
    ImGui::SameLine();
    if (ImGui::Button("-", ImVec2(48.0f, 32.0f))) zoom_ = std::max(1, zoom_ - 1);
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("%.4f, %.4f  zoom %d", latitude(), longitude(), zoom_);
    ImGui::SetCursorPos(ImVec2(14.0f, height - 58.0f));
    ImGui::PushTextWrapPos(width - 14.0f);
    ImGui::TextDisabled("%s", status_.c_str());
    ImGui::PopTextWrapPos();
}

} // namespace bsios_apps
