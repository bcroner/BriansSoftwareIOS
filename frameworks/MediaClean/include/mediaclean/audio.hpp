// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>

namespace mediaclean {

struct PcmClip {
    int sample_rate = 0;
    std::vector<int16_t> samples; // mono
    double seconds() const noexcept { return sample_rate > 0 ? static_cast<double>(samples.size()) / sample_rate : 0.0; }
};

bool write_wav(const std::filesystem::path& path, const PcmClip& clip);
// 16-bit PCM WAV, mono or stereo (mixed down).
bool read_wav(const std::filesystem::path& path, PcmClip& out);

// Host audio. The base class is a silent device, used headless and on boards
// without a sound driver; callers must check the returned bools.
class AudioBackend {
public:
    using Render = std::function<void(float* out, size_t frames)>;       // audio thread
    using Capture = std::function<void(const int16_t* in, size_t frames)>; // audio thread

    virtual ~AudioBackend() = default;
    virtual bool start_stream(int /*sample_rate*/, Render /*render*/) { return false; }
    virtual void stop_stream() {}
    virtual bool start_capture(int /*sample_rate*/, Capture /*capture*/) { return false; }
    virtual void stop_capture() {}
    virtual bool play(const PcmClip& /*clip*/, float /*volume*/) { return false; }
    virtual bool playing() const { return false; }
    virtual void stop_play() {}
};

} // namespace mediaclean
