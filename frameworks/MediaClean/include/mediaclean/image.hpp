// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace mediaclean {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels; // R in the low byte, A in the high byte

    bool empty() const noexcept { return pixels.empty(); }
    void resize(int w, int h, uint32_t fill = 0xFF000000u) {
        width = w;
        height = h;
        pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), fill);
    }
};

// Largest side and total size accepted from files or the network.
constexpr int kMaxImageSide = 16384;
constexpr size_t kMaxImagePixels = 40u * 1000 * 1000;

bool decode_ppm(const std::string& data, Image& out); // P6, 8-bit
bool decode_png(const std::string& data, Image& out); // all colour types, non-interlaced
bool load_image(const std::filesystem::path& path, Image& out);

std::string encode_ppm(const Image& img);
std::string encode_png(const Image& img); // opaque RGB

// RFC 1950 / 1951. `max_out` bounds decompression bombs.
bool zlib_inflate(const uint8_t* data, size_t size, std::string& out, size_t max_out);

} // namespace mediaclean
