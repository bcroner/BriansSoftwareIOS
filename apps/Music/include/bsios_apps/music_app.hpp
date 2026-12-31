// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include "mediaclean/audio.hpp"
#include "uikitclean/app.hpp"
#include <atomic>
#include <string>
#include <vector>

namespace bsios_apps {

struct AudioTrack {
    std::string title;
    std::string artist;
    double duration_sec;
    double base_freq_hz;
};

class MusicApp final : public uikitclean::App {
public:
    MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus, mediaclean::AudioBackend& audio);
    ~MusicApp() override;

    void play_pause();
    void next_track() { select((current_ + 1) % playlist_.size()); }
    void prev_track() { select((current_ + playlist_.size() - 1) % playlist_.size()); }
    bool is_playing() const noexcept { return playing_; }
    double position() const noexcept { return position_sec_; }
    size_t current() const noexcept { return current_; }
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    void select(size_t index);
    void announce();

    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    mediaclean::AudioBackend& audio_;
    std::vector<AudioTrack> playlist_;
    size_t current_ = 0;
    bool playing_ = false;
    bool audible_ = true;
    double position_sec_ = 0.0;
    // Shared with the audio thread.
    std::atomic<float> freq_{0.0f}, gain_{0.0f};
};

} // namespace bsios_apps
