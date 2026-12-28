// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/voice_memos_app.hpp"
#include "imgui.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace bsios_apps {

namespace {
constexpr int kSampleRate = 16000;
} // namespace

void VoiceMemosApp::sdl_capture_callback(void* userdata, uint8_t* stream, int len) {
    auto* self = static_cast<VoiceMemosApp*>(userdata);
    const auto* samples = reinterpret_cast<const int16_t*>(stream);
    size_t count = static_cast<size_t>(len) / sizeof(int16_t);
    std::lock_guard<std::mutex> lock(self->sample_mutex_);
    self->recorded_samples_.insert(self->recorded_samples_.end(), samples, samples + count);
}

VoiceMemosApp::VoiceMemosApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, bool enable_audio)
    : docs_dir_(std::move(container_dir) / "Documents"), hal_(hal), ipc_bus_(ipc_bus), enable_audio_(enable_audio) {
    std::error_code ec;
    std::filesystem::create_directories(docs_dir_, ec);
    refresh_memos();
}

VoiceMemosApp::~VoiceMemosApp() {
    if (capture_dev_id_ != 0) SDL_CloseAudioDevice(capture_dev_id_);
    if (playback_dev_id_ != 0) SDL_CloseAudioDevice(playback_dev_id_);
}

void VoiceMemosApp::refresh_memos() {
    memos_.clear();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".wav") {
            memos_.push_back(entry.path());
        }
    }
    std::sort(memos_.begin(), memos_.end());
}

void VoiceMemosApp::write_wav_file(const std::filesystem::path& path, const std::vector<int16_t>& samples, int sample_rate) {
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return;

    uint32_t data_bytes = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    uint32_t riff_size = 36 + data_bytes;
    uint16_t audio_fmt = 1;
    uint16_t num_channels = 1;
    uint32_t byte_rate = static_cast<uint32_t>(sample_rate * 2);
    uint16_t block_align = 2;
    uint16_t bits_per_sample = 16;
    uint32_t fmt_size = 16;
    uint32_t sr = static_cast<uint32_t>(sample_rate);

    ofs.write("RIFF", 4);
    ofs.write(reinterpret_cast<const char*>(&riff_size), 4);
    ofs.write("WAVEfmt ", 8);
    ofs.write(reinterpret_cast<const char*>(&fmt_size), 4);
    ofs.write(reinterpret_cast<const char*>(&audio_fmt), 2);
    ofs.write(reinterpret_cast<const char*>(&num_channels), 2);
    ofs.write(reinterpret_cast<const char*>(&sr), 4);
    ofs.write(reinterpret_cast<const char*>(&byte_rate), 4);
    ofs.write(reinterpret_cast<const char*>(&block_align), 2);
    ofs.write(reinterpret_cast<const char*>(&bits_per_sample), 2);
    ofs.write("data", 4);
    ofs.write(reinterpret_cast<const char*>(&data_bytes), 4);
    ofs.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(data_bytes));
}

void VoiceMemosApp::start_recording() {
    if (recording_) return;
    {
        std::lock_guard<std::mutex> lock(sample_mutex_);
        recorded_samples_.clear();
    }
    recording_ = true;
    hal_.trigger_haptic(1);

    if (enable_audio_) {
        if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
            SDL_InitSubSystem(SDL_INIT_AUDIO);
        }
        SDL_AudioSpec desired{};
        desired.freq = kSampleRate;
        desired.format = AUDIO_S16SYS;
        desired.channels = 1;
        desired.samples = 1024;
        desired.callback = &VoiceMemosApp::sdl_capture_callback;
        desired.userdata = this;
        capture_dev_id_ = SDL_OpenAudioDevice(nullptr, 1, &desired, nullptr, 0);
        if (capture_dev_id_ != 0) {
            SDL_PauseAudioDevice(capture_dev_id_, 0);
            status_text_ = "Recording live microphone...";
            return;
        }
    }
    status_text_ = "Recording clean-room voice buffer...";
}

void VoiceMemosApp::stop_recording() {
    if (!recording_) return;
    recording_ = false;
    if (capture_dev_id_ != 0) {
        SDL_CloseAudioDevice(capture_dev_id_);
        capture_dev_id_ = 0;
    }

    std::vector<int16_t> final_samples;
    {
        std::lock_guard<std::mutex> lock(sample_mutex_);
        final_samples = std::move(recorded_samples_);
    }

    if (final_samples.size() < 1600) {
        final_samples.resize(kSampleRate);
        for (int i = 0; i < kSampleRate; ++i) {
            double t = static_cast<double>(i) / kSampleRate;
            final_samples[static_cast<size_t>(i)] = static_cast<int16_t>(9000.0 * std::sin(6.28318 * 440.0 * t));
        }
    }

    char fname[64];
    std::snprintf(fname, sizeof(fname), "Memo_%03zu.wav", memos_.size() + 1);
    write_wav_file(docs_dir_ / fname, final_samples, kSampleRate);
    refresh_memos();
    hal_.trigger_haptic(2);
    status_text_ = std::string("Saved ") + fname;
    ipc_bus_.send_text("com.brianssoftware.voicememos", "com.brianssoftware.kernel.ipc", "memo.saved", fname);
}

void VoiceMemosApp::play_memo(const std::filesystem::path& wav_path) {
    stop_playback();
    if (!enable_audio_) return;
    SDL_AudioSpec spec{};
    uint8_t* wav_buf = nullptr;
    uint32_t wav_len = 0;
    if (SDL_LoadWAV(wav_path.string().c_str(), &spec, &wav_buf, &wav_len) != nullptr) {
        playback_dev_id_ = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
        if (playback_dev_id_ != 0) {
            SDL_QueueAudio(playback_dev_id_, wav_buf, wav_len);
            SDL_PauseAudioDevice(playback_dev_id_, 0);
            status_text_ = "Playing " + wav_path.filename().string();
        }
        SDL_FreeWAV(wav_buf);
    }
}

void VoiceMemosApp::stop_playback() {
    if (playback_dev_id_ != 0) {
        SDL_CloseAudioDevice(playback_dev_id_);
        playback_dev_id_ = 0;
    }
}

void VoiceMemosApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.25f, 1.0f), "Voice Memos (%zu Saved)", memos_.size());
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(16.0f, 88.0f));
    if (!recording_) {
        if (ImGui::Button("Record Memo", ImVec2(140.0f, 36.0f))) start_recording();
    } else {
        if (ImGui::Button("Stop & Save", ImVec2(140.0f, 36.0f))) stop_recording();
    }
    ImGui::SameLine();
    ImGui::TextWrapped("%s", status_text_.c_str());

    ImGui::SetCursorPos(ImVec2(16.0f, 136.0f));
    ImGui::BeginChild("##MemosList", ImVec2(width - 32.0f, height - 180.0f), true);
    for (size_t i = 0; i < memos_.size(); ++i) {
        std::string name = memos_[i].filename().string();
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s", name.c_str());
        ImGui::SameLine(width - 110.0f);
        if (ImGui::SmallButton("Play")) {
            play_memo(memos_[i]);
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
