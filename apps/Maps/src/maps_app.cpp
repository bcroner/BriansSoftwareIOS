// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/maps_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace bsios_apps {

namespace {

constexpr double kPi = 3.14159265358979323846;

int lon_to_tile_x(double lon, int z) {
    return static_cast<int>(std::floor((lon + 180.0) / 360.0 * (1 << z)));
}

int lat_to_tile_y(double lat, int z) {
    double rad = lat * kPi / 180.0;
    return static_cast<int>(std::floor((1.0 - std::asinh(std::tan(rad)) / kPi) / 2.0 * (1 << z)));
}

} // namespace

MapsApp::MapsApp(std::filesystem::path container_dir)
    : docs_dir_(std::move(container_dir) / "Documents") {
    std::error_code ec;
    std::filesystem::create_directories(docs_dir_, ec);
    status_msg_ = "OpenStreetMap Slippy Tile Ready";
}

void MapsApp::set_coordinates(double lat, double lon, int zoom) {
    lat_ = std::clamp(lat, -85.0, 85.0);
    lon_ = std::clamp(lon, -180.0, 180.0);
    zoom_ = std::clamp(zoom, 1, 18);
}

std::string MapsApp::tile_url() const {
    int tx = lon_to_tile_x(lon_, zoom_);
    int ty = lat_to_tile_y(lat_, zoom_);
    char buf[256];
    std::snprintf(buf, sizeof(buf), "https://openstreetmap.org", zoom_, tx, ty);
    return buf;
}

void MapsApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.20f, 0.78f, 0.95f, 1.0f), "Maps — %s (z=%d)", location_label_.c_str(), zoom_);
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(14.0f, 84.0f));
    if (ImGui::SmallButton("Anaheim")) {
        location_label_ = "Anaheim, CA";
        set_coordinates(33.8366, -117.9143, 13);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("San Francisco")) {
        location_label_ = "San Francisco, CA";
        set_coordinates(37.7749, -122.4194, 13);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Tokyo")) {
        location_label_ = "Tokyo, JP";
        set_coordinates(35.6762, 139.6503, 13);
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    float mx = win_pos.x + 14.0f;
    float my = win_pos.y + 116.0f;
    float mw = width - 28.0f;
    float mh = height - 265.0f;

    dl->AddRectFilled(ImVec2(mx, my), ImVec2(mx + mw, my + mh), IM_COL32(28, 48, 56, 255), 12.0f);
    for (int gx = 1; gx < 6; ++gx) {
        float x = mx + (mw / 6.0f) * gx;
        dl->AddLine(ImVec2(x, my), ImVec2(x, my + mh), IM_COL32(60, 110, 125, 130), 1.0f);
    }
    for (int gy = 1; gy < 6; ++gy) {
        float y = my + (mh / 6.0f) * gy;
        dl->AddLine(ImVec2(mx, y), ImVec2(mx + mw, y), IM_COL32(60, 110, 125, 130), 1.0f);
    }

    ImVec2 center(mx + mw * 0.5f, my + mh * 0.5f);
    dl->AddCircleFilled(center, 18.0f, IM_COL32(0, 122, 255, 65));
    dl->AddCircleFilled(center, 7.0f, IM_COL32(0, 145, 255, 255));
    dl->AddCircle(center, 7.0f, IM_COL32(255, 255, 255, 255), 0, 2.0f);

    ImGui::SetCursorPos(ImVec2(14.0f, height - 140.0f));
    if (ImGui::Button("Zoom +", ImVec2(76.0f, 28.0f))) set_coordinates(lat_, lon_, zoom_ + 1);
    ImGui::SameLine();
    if (ImGui::Button("Zoom -", ImVec2(76.0f, 28.0f))) set_coordinates(lat_, lon_, zoom_ - 1);
    ImGui::SameLine();
    if (ImGui::Button("Cache Tile Meta", ImVec2(140.0f, 28.0f))) {
        std::string url = tile_url();
        std::ofstream ofs(docs_dir_ / "cached_tile.txt", std::ios::trunc);
        ofs << location_label_ << "\n" << url << "\n";
        status_msg_ = "Cached: " + url;
    }

    ImGui::SetCursorPos(ImVec2(14.0f, height - 104.0f));
    ImGui::Text("Lat: %.4f  Lon: %.4f", lat_, lon_);
    ImGui::SetCursorPos(ImVec2(14.0f, height - 82.0f));
    ImGui::TextWrapped("%s", status_msg_.c_str());
}

} // namespace bsios_apps
