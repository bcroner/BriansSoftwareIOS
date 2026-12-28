// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace bsios_apps {

class VoiceMemosApp {
public:
    VoiceMemosApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, bool enable_audio = true);
    ~VoiceMemosApp();

    void start_recording();
    void stop_recording();
    void play_memo(const std::filesystem::path& wav_path);
    void stop_playback();
    size_t memo_count() const noexcept { return memos_.size(); }
    void render(float width, float height);

private:
    static void sdl_capture_callback(void* userdata, uint8_t* stream, int len);
    void refresh_memos();
    void write_wav_file(const std::filesystem::path& path, const std::vector<int16_t>& samples, int sample_rate);

    std::filesystem::path docs_dir_;
    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    bool enable_audio_ = true;

    bool recording_ = false;
    uint32_t capture_dev_id_ = 0;
    uint32_t playback_dev_id_ = 0;
    mutable std::mutex sample_mutex_;
    std::vector<int16_t> recorded_samples_;
    std::vector<std::filesystem::path> memos_;
    std::string status_text_ = "Ready to record";
};

} // namespace bsios_apps
