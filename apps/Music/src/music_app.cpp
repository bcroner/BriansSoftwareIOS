// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/music_app.hpp"
#include "imgui.h"
#include <cmath>
#include <cstdio>

namespace bsios_apps {

MusicApp::MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus)
    : hal_(hal), ipc_bus_(ipc_bus) {
    playlist_ = {
        {"Clean-Room Overture", "BriansSound Synthesizer", 184.0},
        {"SpringBoard Pulse", "AGPL Acoustic Ensemble", 212.0},
        {"ARM64 Boot Sequence", "Kernel Audio DSP", 165.0}
    };
}

void MusicApp::play_pause() {
    playing_ = !playing_;
    hal_.trigger_haptic(1);
    if (playing_ && !playlist_.empty()) {
        ipc_bus_.send_text("com.brianssoftware.music", "com.brianssoftware.kernel.ipc",
                           "music.now_playing", playlist_[current_idx_].title);
    }
}

void MusicApp::next_track() {
    if (playlist_.empty()) return;
    current_idx_ = (current_idx_ + 1) % playlist_.size();
    position_sec_ = 0.0;
    hal_.trigger_haptic(1);
}

void MusicApp::prev_track() {
    if (playlist_.empty()) return;
    current_idx_ = (current_idx_ + playlist_.size() - 1) % playlist_.size();
    position_sec_ = 0.0;
    hal_.trigger_haptic(1);
}

void MusicApp::render(float width, float height) {
    if (playing_) {
        position_sec_ += 1.0 / 60.0;
        if (position_sec_ >= playlist_[current_idx_].duration_sec) {
            next_track();
        }
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.45f, 1.0f), "Music — Clean-Room Audio DSP");
    ImGui::Separator();

    const auto& track = playlist_[current_idx_];
    ImGui::SetCursorPos(ImVec2(16.0f, 92.0f));
    ImGui::Text("%s", track.title.c_str());
    ImGui::SetCursorPos(ImVec2(16.0f, 114.0f));
    ImGui::TextDisabled("%s", track.artist.c_str());

    float progress = static_cast<float>(position_sec_ / track.duration_sec);
    ImGui::SetCursorPos(ImVec2(16.0f, 144.0f));
    ImGui::ProgressBar(progress, ImVec2(width - 32.0f, 14.0f));

    ImGui::SetCursorPos(ImVec2(16.0f, 172.0f));
    if (ImGui::Button("Prev", ImVec2(80.0f, 34.0f))) prev_track();
    ImGui::SameLine();
    if (ImGui::Button(playing_ ? "Pause" : "Play", ImVec2(110.0f, 34.0f))) play_pause();
    ImGui::SameLine();
    if (ImGui::Button("Next", ImVec2(80.0f, 34.0f))) next_track();

    ImGui::SetCursorPos(ImVec2(16.0f, 224.0f));
    ImGui::Separator();
    for (size_t i = 0; i < playlist_.size(); ++i) {
        bool sel = (i == current_idx_);
        if (ImGui::Selectable(playlist_[i].title.c_str(), sel)) {
            current_idx_ = i;
            position_sec_ = 0.0;
        }
    }
    (void)height;
}

} // namespace bsios_apps
