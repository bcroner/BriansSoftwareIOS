// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include <string>
#include <vector>

namespace bsios_apps {

struct AudioTrack {
    std::string title;
    std::string artist;
    double duration_sec;
};

class MusicApp {
public:
    MusicApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus);
    void play_pause();
    void next_track();
    void prev_track();
    bool is_playing() const noexcept { return playing_; }
    void render(float width, float height);

private:
    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<AudioTrack> playlist_;
    size_t current_idx_ = 0;
    bool playing_ = false;
    double position_sec_ = 0.0;
};

} // namespace bsios_apps
