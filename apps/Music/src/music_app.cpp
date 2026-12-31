// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/music_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

namespace {
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kSampleRate = 44100;
} // namespace

MusicApp::MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, mediaclean::AudioBackend& audio)
    : hal_(hal), ipc_bus_(ipc_bus), audio_(audio) {
    playlist_ = {
        {"Clean-Room Overture (C Maj)", "BriansSound Synth", 184.0, 261.63},
        {"SpringBoard Pulse (F Maj)", "AGPL Acoustic Ensemble", 212.0, 349.23},
        {"ARM64 Boot Sequence (G Maj)", "Kernel Audio DSP", 165.0, 392.00},
    };
}

MusicApp::~MusicApp() {
    if (playing_) audio_.stop_stream();
}

void MusicApp::announce() {
    ipc_bus_.send_text("com.brianssoftware.music", "com.brianssoftware.kernel.ipc", "music.now_playing", playlist_[current_].title);
}

void MusicApp::play_pause() {
    hal_.trigger_haptic(1);
    if (playing_) {
        playing_ = false;
        audio_.stop_stream();
        return;
    }
    playing_ = true;
    freq_ = static_cast<float>(playlist_[current_].base_freq_hz);
    gain_ = hal_.telemetry().volume * 0.18f;
    // Phases accumulate per partial, so changing track cannot click or drift.
    audible_ = audio_.start_stream(kSampleRate, [this, ph = std::array<double, 4>{}](float* out, size_t frames) mutable {
        static constexpr double kRatio[3] = {1.0, 1.25, 1.5};
        static constexpr double kLevel[3] = {1.0, 0.5, 0.35};
        const double f = freq_.load(std::memory_order_relaxed), gain = gain_.load(std::memory_order_relaxed);
        for (size_t i = 0; i < frames; ++i) {
            double v = 0.0;
            for (size_t k = 0; k < 3; ++k) {
                v += kLevel[k] * std::sin(kTwoPi * ph[k]);
                ph[k] = std::fmod(ph[k] + f * kRatio[k] / kSampleRate, 1.0);
            }
            ph[3] = std::fmod(ph[3] + 1.5 / kSampleRate, 1.0);
            out[i] = static_cast<float>(v * (0.75 + 0.25 * std::sin(kTwoPi * ph[3])) * gain);
        }
    });
    announce();
}

void MusicApp::select(size_t index) {
    current_ = index;
    position_sec_ = 0.0;
    freq_ = static_cast<float>(playlist_[current_].base_freq_hz);
    hal_.trigger_haptic(1);
    if (playing_) announce();
}

void MusicApp::update(double dt) {
    if (!playing_) return;
    gain_ = hal_.telemetry().volume * 0.18f;
    position_sec_ += dt;
    if (position_sec_ >= playlist_[current_].duration_sec) next_track();
}

void MusicApp::render(float width, float height) {
    uikitclean::title_bar("Music", 0xFFFF375F);
    const auto& track = playlist_[current_];

    ImVec2 win = ImGui::GetWindowPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float art = std::min(width - 120.0f, height * 0.3f), ax = win.x + (width - art) * 0.5f, ay = win.y + uikitclean::kContentY + 8.0f;
    dl->AddRectFilledMultiColor(ImVec2(ax, ay), ImVec2(ax + art, ay + art), IM_COL32(255, 55, 95, 255), IM_COL32(191, 90, 242, 255), IM_COL32(94, 92, 230, 255), IM_COL32(255, 159, 10, 255));
    for (int i = 0; i < 24; ++i) {
        float level = playing_ ? 0.35f + 0.3f * static_cast<float>(std::sin(position_sec_ * (3.0 + i % 5) + i)) : 0.08f;
        float bw = art / 24.0f, bh = art * 0.6f * level;
        dl->AddRectFilled(ImVec2(ax + bw * static_cast<float>(i) + 2.0f, ay + art * 0.75f - bh), ImVec2(ax + bw * static_cast<float>(i + 1) - 2.0f, ay + art * 0.75f), IM_COL32(255, 255, 255, 190), 2.0f);
    }

    float y = uikitclean::kContentY + art + 24.0f;
    ImGui::SetCursorPos(ImVec2(14.0f, y));
    ImGui::TextUnformatted(track.title.c_str());
    ImGui::SetCursorPosX(14.0f);
    ImGui::TextDisabled("%s", track.artist.c_str());
    ImGui::SetCursorPosX(14.0f);
    char overlay[32];
    int p = static_cast<int>(position_sec_), d = static_cast<int>(track.duration_sec);
    std::snprintf(overlay, sizeof(overlay), "%d:%02d / %d:%02d", p / 60, p % 60, d / 60, d % 60);
    ImGui::ProgressBar(static_cast<float>(position_sec_ / track.duration_sec), ImVec2(width - 28.0f, 18.0f), overlay);
    ImGui::SetCursorPosX((width - 286.0f) * 0.5f);
    if (ImGui::Button("Prev", ImVec2(80.0f, 36.0f))) prev_track();
    ImGui::SameLine();
    if (ImGui::Button(playing_ ? "Pause" : "Play", ImVec2(110.0f, 36.0f))) play_pause();
    ImGui::SameLine();
    if (ImGui::Button("Next", ImVec2(80.0f, 36.0f))) next_track();
    ImGui::SetCursorPosX(14.0f);
    ImGui::SetNextItemWidth(width - 90.0f);
    ImGui::SliderFloat("Volume", &hal_.telemetry().volume, 0.0f, 1.0f, "%.2f");
    ImGui::SetCursorPosX(14.0f);
    ImGui::TextDisabled("%s", audible_ ? "Tones are synthesized live." : "No audio output on this device: playing silently.");
    ImGui::Separator();
    for (size_t i = 0; i < playlist_.size(); ++i) {
        ImGui::SetCursorPosX(14.0f);
        if (ImGui::Selectable(playlist_[i].title.c_str(), i == current_, 0, ImVec2(width - 28.0f, 28.0f))) select(i);
    }
}

} // namespace bsios_apps
