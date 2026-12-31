// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mediaclean/sdl_audio.hpp"

#include <SDL.h>
#include <algorithm>

namespace mediaclean {

bool SdlAudioBackend::ensure_audio() {
    return SDL_WasInit(SDL_INIT_AUDIO) != 0 || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
}

SdlAudioBackend::~SdlAudioBackend() {
    stop_stream();
    stop_capture();
    stop_play();
}

bool SdlAudioBackend::start_stream(int sample_rate, Render render) {
    stop_stream();
    if (!ensure_audio()) return false;
    render_ = std::move(render);
    SDL_AudioSpec want{};
    want.freq = sample_rate;
    want.format = AUDIO_F32SYS;
    want.channels = 1;
    want.samples = 1024;
    want.userdata = this;
    want.callback = [](void* self, Uint8* stream, int len) {
        static_cast<SdlAudioBackend*>(self)->render_(reinterpret_cast<float*>(stream), static_cast<size_t>(len) / sizeof(float));
    };
    stream_dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (stream_dev_ == 0) return false;
    SDL_PauseAudioDevice(stream_dev_, 0);
    return true;
}

void SdlAudioBackend::stop_stream() {
    if (stream_dev_ != 0) SDL_CloseAudioDevice(stream_dev_); // joins the callback
    stream_dev_ = 0;
}

bool SdlAudioBackend::start_capture(int sample_rate, Capture capture) {
    stop_capture();
    if (!ensure_audio()) return false;
    capture_ = std::move(capture);
    SDL_AudioSpec want{};
    want.freq = sample_rate;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.userdata = this;
    want.callback = [](void* self, Uint8* stream, int len) {
        static_cast<SdlAudioBackend*>(self)->capture_(reinterpret_cast<const int16_t*>(stream), static_cast<size_t>(len) / sizeof(int16_t));
    };
    capture_dev_ = SDL_OpenAudioDevice(nullptr, 1, &want, nullptr, 0);
    if (capture_dev_ == 0) return false;
    SDL_PauseAudioDevice(capture_dev_, 0);
    return true;
}

void SdlAudioBackend::stop_capture() {
    if (capture_dev_ != 0) SDL_CloseAudioDevice(capture_dev_);
    capture_dev_ = 0;
}

bool SdlAudioBackend::play(const PcmClip& clip, float volume) {
    stop_play();
    if (clip.samples.empty() || !ensure_audio()) return false;
    SDL_AudioSpec want{};
    want.freq = clip.sample_rate;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    play_dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (play_dev_ == 0) return false;
    std::vector<int16_t> scaled(clip.samples);
    for (auto& s : scaled) s = static_cast<int16_t>(static_cast<float>(s) * std::clamp(volume, 0.0f, 1.0f));
    SDL_QueueAudio(play_dev_, scaled.data(), static_cast<Uint32>(scaled.size() * sizeof(int16_t)));
    SDL_PauseAudioDevice(play_dev_, 0);
    return true;
}

bool SdlAudioBackend::playing() const {
    return play_dev_ != 0 && SDL_GetQueuedAudioSize(play_dev_) > 0;
}

void SdlAudioBackend::stop_play() {
    if (play_dev_ != 0) SDL_CloseAudioDevice(play_dev_);
    play_dev_ = 0;
}

} // namespace mediaclean
