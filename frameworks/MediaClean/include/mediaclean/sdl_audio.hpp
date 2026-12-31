// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "mediaclean/audio.hpp"

namespace mediaclean {

class SdlAudioBackend final : public AudioBackend {
public:
    ~SdlAudioBackend() override;
    bool start_stream(int sample_rate, Render render) override;
    void stop_stream() override;
    bool start_capture(int sample_rate, Capture capture) override;
    void stop_capture() override;
    bool play(const PcmClip& clip, float volume) override;
    bool playing() const override;
    void stop_play() override;

private:
    bool ensure_audio();
    uint32_t stream_dev_ = 0, capture_dev_ = 0, play_dev_ = 0;
    Render render_;
    Capture capture_;
};

} // namespace mediaclean
