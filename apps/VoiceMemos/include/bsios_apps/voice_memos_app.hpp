// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include "mediaclean/audio.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace bsios_apps {

class VoiceMemosApp final : public uikitclean::App {
public:
    VoiceMemosApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, mediaclean::AudioBackend& audio);
    ~VoiceMemosApp() override;

    void start_recording();
    // Without a microphone this saves a one-second test tone and says so.
    void stop_recording();
    void play_memo(const std::filesystem::path& wav_path);
    size_t memo_count() const noexcept { return memos_.size(); }
    const std::string& status() const noexcept { return status_text_; }
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    struct Memo {
        std::filesystem::path path;
        double seconds;
    };
    void refresh_memos();

    std::filesystem::path docs_dir_;
    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    mediaclean::AudioBackend& audio_;
    bool recording_ = false, have_mic_ = false, playing_ = false;
    double record_sec_ = 0.0;
    std::mutex sample_mutex_;
    std::vector<int16_t> recorded_samples_;
    std::vector<Memo> memos_;
    int confirm_delete_ = -1;
    std::string status_text_ = "Ready to record";
};

} // namespace bsios_apps
