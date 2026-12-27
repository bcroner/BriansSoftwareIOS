// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace bsios_apps {

struct AudioTrack {
    std::string title;
    std::string artist;
    double duration_sec;
    double base_freq_hz;
};

class MusicApp {
public:
    MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, bool enable_audio_device = true);
    ~MusicApp();

    void play_pause();
    void next_track();
    void prev_track();
    bool is_playing() const noexcept { return playing_.load(); }
    void render(float width, float height);

private:
    static void sdl_audio_callback(void* userdata, uint8_t* stream, int len);

    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<AudioTrack> playlist_;
    std::atomic<size_t> current_idx_{0};
    std::atomic<bool> playing_{false};
    double position_sec_ = 0.0;
    double synth_phase_ = 0.0;
    uint32_t audio_dev_id_ = 0;
};

} // namespace bsios_apps
