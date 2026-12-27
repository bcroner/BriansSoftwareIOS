// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/music_app.hpp"
#include "imgui.h"
#include <SDL.h>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

namespace {
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kSampleRate = 44100;
} // namespace

void MusicApp::sdl_audio_callback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<MusicApp*>(userdata);
    auto* out = reinterpret_cast<float*>(stream);
    int samples = len / static_cast<int>(sizeof(float));

    if (!self->playing_.load() || self->playlist_.empty()) {
        for (int i = 0; i < samples; ++i) out[i] = 0.0f;
        return;
    }

    size_t idx = self->current_idx_.load() % self->playlist_.size();
    double f0 = self->playlist_[idx].base_freq_hz;
    float vol = self->hal_.telemetry().volume * 0.18f;

    for (int i = 0; i < samples; ++i) {
        double t = self->synth_phase_;
        double s1 = std::sin(kTwoPi * f0 * t);
        double s2 = 0.5 * std::sin(kTwoPi * (f0 * 1.25) * t);
        double s3 = 0.35 * std::sin(kTwoPi * (f0 * 1.50) * t);
        double env = 0.75 + 0.25 * std::sin(kTwoPi * 1.5 * t);
        out[i] = static_cast<float>((s1 + s2 + s3) * env * vol);
        self->synth_phase_ += 1.0 / kSampleRate;
    }
}

MusicApp::MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, bool enable_audio_device)
    : hal_(hal), ipc_bus_(ipc_bus) {
    playlist_ = {
        {"Clean-Room Overture (C Maj)", "BriansSound SDL2 Synth", 184.0, 261.63},
        {"SpringBoard Pulse (F Maj)", "AGPL Acoustic Ensemble", 212.0, 349.23},
        {"ARM64 Boot Sequence (G Maj)", "Kernel Audio DSP", 165.0, 392.00}
    };

    if (enable_audio_device) {
        if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
            SDL_InitSubSystem(SDL_INIT_AUDIO);
        }
        SDL_AudioSpec desired{};
        desired.freq = kSampleRate;
        desired.format = AUDIO_F32SYS;
        desired.channels = 1;
        desired.samples = 1024;
        desired.callback = &MusicApp::sdl_audio_callback;
        desired.userdata = this;
        audio_dev_id_ = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
        if (audio_dev_id_ != 0) {
            SDL_PauseAudioDevice(audio_dev_id_, 0);
        }
    }
}

MusicApp::~MusicApp() {
    if (audio_dev_id_ != 0) {
        SDL_CloseAudioDevice(audio_dev_id_);
        audio_dev_id_ = 0;
    }
}

void MusicApp::play_pause() {
    bool next_state = !playing_.load();
    playing_.store(next_state);
    hal_.trigger_haptic(1);
    if (next_state && !playlist_.empty()) {
        size_t idx = current_idx_.load() % playlist_.size();
        ipc_bus_.send_text("com.brianssoftware.music", "com.brianssoftware.kernel.ipc",
                           "music.now_playing", playlist_[idx].title);
    }
}

void MusicApp::next_track() {
    if (playlist_.empty()) return;
    current_idx_.store((current_idx_.load() + 1) % playlist_.size());
    position_sec_ = 0.0;
    hal_.trigger_haptic(1);
}

void MusicApp::prev_track() {
    if (playlist_.empty()) return;
    current_idx_.store((current_idx_.load() + playlist_.size() - 1) % playlist_.size());
    position_sec_ = 0.0;
    hal_.trigger_haptic(1);
}

void MusicApp::render(float width, float height) {
    size_t idx = current_idx_.load() % playlist_.size();
    if (playing_.load()) {
        position_sec_ += 1.0 / 60.0;
        if (position_sec_ >= playlist_[idx].duration_sec) {
            next_track();
            idx = current_idx_.load() % playlist_.size();
        }
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.45f, 1.0f), "Music — Live SDL2 44.1kHz Synth");
    ImGui::Separator();

    const auto& track = playlist_[idx];
    ImGui::SetCursorPos(ImVec2(16.0f, 92.0f));
    ImGui::Text("%s", track.title.c_str());
    ImGui::SetCursorPos(ImVec2(16.0f, 114.0f));
    ImGui::TextDisabled("%s (%.0f Hz)", track.artist.c_str(), track.base_freq_hz);

    float progress = static_cast<float>(position_sec_ / track.duration_sec);
    ImGui::SetCursorPos(ImVec2(16.0f, 144.0f));
    ImGui::ProgressBar(progress, ImVec2(width - 32.0f, 14.0f));

    ImGui::SetCursorPos(ImVec2(16.0f, 172.0f));
    if (ImGui::Button("Prev", ImVec2(80.0f, 34.0f))) prev_track();
    ImGui::SameLine();
    if (ImGui::Button(playing_.load() ? "Pause" : "Play", ImVec2(110.0f, 34.0f))) play_pause();
    ImGui::SameLine();
    if (ImGui::Button("Next", ImVec2(80.0f, 34.0f))) next_track();

    ImGui::SetCursorPos(ImVec2(16.0f, 214.0f));
    ImGui::SliderFloat("Master Volume", &hal_.telemetry().volume, 0.0f, 1.0f);

    ImGui::SetCursorPos(ImVec2(16.0f, 248.0f));
    ImGui::Separator();
    for (size_t i = 0; i < playlist_.size(); ++i) {
        bool sel = (i == idx);
        if (ImGui::Selectable(playlist_[i].title.c_str(), sel)) {
            current_idx_.store(i);
            position_sec_ = 0.0;
        }
    }
    (void)height;
}

} // namespace bsios_apps
