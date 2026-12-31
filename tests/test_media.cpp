// SPDX-License-Identifier: AGPL-3.0-or-later
#include "check.hpp"
#include "foundationclean/foundationclean.hpp"
#include "mediaclean/audio.hpp"
#include "mediaclean/image.hpp"

using namespace mediaclean;

namespace {
std::string unhex(const char* h) {
    std::string out;
    for (; h[0] && h[1]; h += 2) out += static_cast<char>(std::stoi(std::string(h, 2), nullptr, 16));
    return out;
}
Image gradient(int w, int h) {
    Image i;
    i.resize(w, h);
    for (size_t k = 0; k < i.pixels.size(); ++k) i.pixels[k] = 0xFF000000u | static_cast<uint32_t>(k * 7919u & 0xFFFFFFu);
    return i;
}
} // namespace

TEST(png_and_ppm_round_trip) {
    for (auto [w, h] : {std::pair{1, 1}, {7, 3}, {300, 120}}) { // the last spans several deflate blocks
        Image src = gradient(w, h), png, ppm;
        CHECK(decode_png(encode_png(src), png));
        CHECK(png.pixels == src.pixels);
        CHECK(decode_ppm(encode_ppm(src), ppm));
        CHECK(ppm.pixels == src.pixels);
    }
}

#include "png_samples.inc"

TEST(png_from_other_encoders) {
    // Written by Pillow: dynamic Huffman codes and every filter and colour type.
    for (const auto& s : kPngSamples) {
        Image img;
        bool ok = decode_png(unhex(s.hex), img);
        CHECK(ok);
        if (!ok) { report_failure(__FILE__, __LINE__, s.name); continue; }
        CHECK_EQ(img.width, s.w);
        CHECK_EQ(img.height, s.h);
        uint64_t sum = 0;
        for (uint32_t p : img.pixels) sum = sum * 31 + p;
        if (sum != s.checksum) report_failure(__FILE__, __LINE__, std::string("pixels differ: ") + s.name);
    }
}

TEST(damaged_images_are_refused) {
    std::string good = encode_png(gradient(20, 20));
    Image img;
    for (size_t n = 0; n < good.size(); n += 7) decode_png(good.substr(0, n), img); // must not crash
    CHECK(!decode_png(good.substr(0, good.size() / 2), img));
    for (size_t at = 8; at < good.size(); at += 11) {
        std::string bad = good;
        bad[at] = static_cast<char>(bad[at] ^ 0x55);
        CHECK(!decode_png(bad, img));
    }
    CHECK(!decode_ppm("P6\n99999 99999\n255\n", img));
    CHECK(!decode_ppm("P6\n-4 4\n255\n", img));
    CHECK(!decode_ppm("P6\n2 2\n255\nabc", img));
    CHECK(decode_ppm("P6 # note\n1 1\n255\nabc", img));
    CHECK(!decode_ppm("", img));
}

TEST(inflate_respects_output_limit) {
    std::string out;
    const std::string z = encode_png(gradient(9, 9)).substr(41, 260); // the IDAT body
    CHECK(!zlib_inflate(reinterpret_cast<const uint8_t*>(z.data()), z.size(), out, 4));
}

TEST(wav_round_trip_and_damage) {
    TempDir t;
    PcmClip in{16000, {0, 1, -1, 32767, -32768, 1234}}, out;
    CHECK(write_wav(t.path / "a.wav", in));
    CHECK(read_wav(t.path / "a.wav", out));
    CHECK(out.samples == in.samples);
    CHECK_EQ(out.sample_rate, 16000);
    std::string raw = *foundationclean::read_file(t.path / "a.wav");
    for (size_t n = 0; n < raw.size(); ++n) {
        foundationclean::write_file_atomic(t.path / "b.wav", raw.substr(0, n));
        read_wav(t.path / "b.wav", out); // must not crash
    }
    CHECK(!read_wav(t.path / "none.wav", out));
}
