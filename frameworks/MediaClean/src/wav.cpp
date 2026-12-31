// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/foundationclean.hpp"
#include "mediaclean/audio.hpp"

#include <algorithm>

namespace mediaclean {

namespace {
void put(std::string& s, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}
uint32_t get(const std::string& s, size_t at, int bytes) {
    uint32_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(static_cast<uint8_t>(s[at + static_cast<size_t>(i)])) << (8 * i);
    return v;
}
} // namespace

bool write_wav(const std::filesystem::path& path, const PcmClip& clip) {
    uint32_t bytes = static_cast<uint32_t>(clip.samples.size() * 2);
    uint32_t rate = static_cast<uint32_t>(clip.sample_rate);
    std::string s;
    s.reserve(44 + bytes);
    s += "RIFF"; put(s, 36 + bytes, 4);
    s += "WAVEfmt "; put(s, 16, 4);
    put(s, 1, 2); put(s, 1, 2);
    put(s, rate, 4); put(s, rate * 2, 4);
    put(s, 2, 2); put(s, 16, 2);
    s += "data"; put(s, bytes, 4);
    for (int16_t v : clip.samples) put(s, static_cast<uint16_t>(v), 2);
    return foundationclean::write_file_atomic(path, s);
}

bool read_wav(const std::filesystem::path& path, PcmClip& out) {
    auto data = foundationclean::read_file(path, 256u * 1024 * 1024);
    if (!data || data->size() < 12 || data->compare(0, 4, "RIFF") != 0 || data->compare(8, 4, "WAVE") != 0) return false;
    const std::string& s = *data;
    uint32_t fmt = 0, channels = 0, rate = 0, bits = 0;
    for (size_t at = 12; at + 8 <= s.size();) {
        std::string id = s.substr(at, 4);
        size_t len = get(s, at + 4, 4);
        at += 8;
        if (id == "fmt " && len >= 16 && at + 16 <= s.size()) {
            fmt = get(s, at, 2);
            channels = get(s, at + 2, 2);
            rate = get(s, at + 4, 4);
            bits = get(s, at + 14, 2);
        } else if (id == "data") {
            if (fmt != 1 || bits != 16 || (channels != 1 && channels != 2) || rate < 1000 || rate > 384000) return false;
            len = std::min(len, s.size() - at);
            size_t frame = channels * 2, n = len / frame;
            out.sample_rate = static_cast<int>(rate);
            out.samples.resize(n);
            for (size_t i = 0; i < n; ++i) {
                int32_t sum = 0;
                for (size_t c = 0; c < channels; ++c) sum += static_cast<int16_t>(get(s, at + i * frame + c * 2, 2));
                out.samples[i] = static_cast<int16_t>(sum / static_cast<int32_t>(channels));
            }
            return true;
        }
        if (len > s.size() - at) return false;
        at += len + (len & 1);
    }
    return false;
}

} // namespace mediaclean
