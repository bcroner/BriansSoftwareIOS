// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/voice_memos_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

namespace {
constexpr int kSampleRate = 16000;
constexpr size_t kMaxSamples = static_cast<size_t>(kSampleRate) * 60 * 60; // one hour
} // namespace

VoiceMemosApp::VoiceMemosApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, mediaclean::AudioBackend& audio)
    : docs_dir_(std::move(container_dir) / "Documents"), hal_(hal), ipc_bus_(ipc_bus), audio_(audio) {
    refresh_memos();
}

VoiceMemosApp::~VoiceMemosApp() {
    if (recording_) audio_.stop_capture();
    if (playing_) audio_.stop_play();
}

void VoiceMemosApp::refresh_memos() {
    memos_.clear();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        std::error_code ec2;
        if (!entry.is_regular_file(ec2) || entry.path().extension() != ".wav") continue;
        auto size = entry.file_size(ec2);
        memos_.push_back({entry.path(), size > 44 ? static_cast<double>(size - 44) / (2.0 * kSampleRate) : 0.0});
    }
    std::sort(memos_.begin(), memos_.end(), [](const Memo& a, const Memo& b) { return a.path < b.path; });
}

void VoiceMemosApp::start_recording() {
    if (recording_) return;
    recorded_samples_.clear();
    record_sec_ = 0.0;
    recording_ = true;
    hal_.trigger_haptic(1);
    have_mic_ = audio_.start_capture(kSampleRate, [this](const int16_t* in, size_t n) {
        std::lock_guard<std::mutex> lock(sample_mutex_);
        if (recorded_samples_.size() < kMaxSamples) recorded_samples_.insert(recorded_samples_.end(), in, in + n);
    });
    status_text_ = have_mic_ ? "Recording..." : "No microphone: a test tone will be saved";
}

void VoiceMemosApp::stop_recording() {
    if (!recording_) return;
    recording_ = false;
    audio_.stop_capture();
    hal_.trigger_haptic(2);

    mediaclean::PcmClip clip;
    clip.sample_rate = kSampleRate;
    {
        std::lock_guard<std::mutex> lock(sample_mutex_);
        clip.samples = std::move(recorded_samples_);
        recorded_samples_.clear();
    }
    if (!have_mic_) {
        clip.samples.resize(kSampleRate);
        for (size_t i = 0; i < clip.samples.size(); ++i) {
            clip.samples[i] = static_cast<int16_t>(9000.0 * std::sin(6.283185307 * 440.0 * static_cast<double>(i) / kSampleRate));
        }
    }
    if (clip.samples.empty()) {
        status_text_ = "Nothing was recorded";
        return;
    }

    char fname[32];
    std::error_code ec;
    for (int n = 1;; ++n) { // next free number, so deleting one never overwrites another
        std::snprintf(fname, sizeof(fname), "Memo_%03d.wav", n);
        if (!std::filesystem::exists(docs_dir_ / fname, ec)) break;
    }
    if (!mediaclean::write_wav(docs_dir_ / fname, clip)) {
        status_text_ = "Could not save the memo";
        return;
    }
    refresh_memos();
    status_text_ = std::string("Saved ") + fname + (have_mic_ ? "" : " (test tone)");
    ipc_bus_.send_text("com.brianssoftware.voicememos", "com.brianssoftware.kernel.ipc", "memo.saved", fname);
}

void VoiceMemosApp::play_memo(const std::filesystem::path& wav_path) {
    mediaclean::PcmClip clip;
    if (!mediaclean::read_wav(wav_path, clip)) {
        status_text_ = "That file is not a playable recording";
        return;
    }
    playing_ = audio_.play(clip, hal_.telemetry().volume);
    status_text_ = playing_ ? "Playing " + wav_path.filename().string() : "No audio output on this device";
}

void VoiceMemosApp::update(double dt) {
    if (recording_) record_sec_ += dt;
    if (playing_ && !audio_.playing()) {
        playing_ = false;
        status_text_ = "Ready to record";
    }
}

void VoiceMemosApp::render(float width, float height) {
    uikitclean::title_bar(("Voice Memos (" + std::to_string(memos_.size()) + ")").c_str(), 0xFFFF453A);
    if (recording_) {
        if (ImGui::Button("Stop & Save", ImVec2(130.0f, 38.0f))) stop_recording();
    } else if (ImGui::Button("Record", ImVec2(130.0f, 38.0f))) {
        start_recording();
    }
    ImGui::SameLine();
    ImGui::PushTextWrapPos(width - 14.0f);
    if (recording_) ImGui::Text("%02d:%02d  %s", static_cast<int>(record_sec_) / 60, static_cast<int>(record_sec_) % 60, status_text_.c_str());
    else ImGui::TextUnformatted(status_text_.c_str());
    ImGui::PopTextWrapPos();

    ImGui::SetCursorPos(ImVec2(14.0f, 142.0f));
    ImGui::BeginChild("##MemosList", ImVec2(width - 28.0f, height - 178.0f), ImGuiChildFlags_Borders);
    if (memos_.empty()) ImGui::TextDisabled("No recordings yet.");
    std::filesystem::path remove;
    for (size_t i = 0; i < memos_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s  (%.1f s)", memos_[i].path.filename().string().c_str(), memos_[i].seconds);
        ImGui::SameLine(width - 180.0f);
        if (ImGui::Button("Play")) play_memo(memos_[i].path);
        ImGui::SameLine();
        bool sure = confirm_delete_ == static_cast<int>(i);
        if (ImGui::Button(sure ? "Sure?" : "Delete", ImVec2(66.0f, 0.0f))) {
            if (sure) remove = memos_[i].path;
            confirm_delete_ = sure ? -1 : static_cast<int>(i);
        }
        ImGui::PopID();
    }
    if (!remove.empty()) {
        std::error_code ec;
        std::filesystem::remove(remove, ec);
        refresh_memos();
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
