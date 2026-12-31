// SPDX-License-Identifier: AGPL-3.0-or-later
// PNG (ISO/IEC 15948), zlib (RFC 1950) and DEFLATE (RFC 1951), written from the
// specifications.
#include "mediaclean/image.hpp"
#include "foundationclean/foundationclean.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>

namespace mediaclean {

namespace {

struct BitReader {
    const uint8_t* p;
    size_t size;
    size_t at = 0;
    uint32_t bits = 0;
    int count = 0;
    bool overrun = false;

    int bit() {
        if (count == 0) {
            if (at >= size) { overrun = true; return 0; }
            bits = p[at++];
            count = 8;
        }
        int b = static_cast<int>(bits & 1u);
        bits >>= 1;
        --count;
        return b;
    }
    uint32_t take(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v |= static_cast<uint32_t>(bit()) << i;
        return v;
    }
};

struct Huffman {
    std::array<uint16_t, 16> count{};
    std::array<uint16_t, 288> symbol{};

    bool build(const uint8_t* lengths, int n) {
        count.fill(0);
        for (int i = 0; i < n; ++i) ++count[lengths[i]];
        count[0] = 0;
        int left = 1;
        for (int len = 1; len < 16; ++len) {
            left = (left << 1) - count[static_cast<size_t>(len)];
            if (left < 0) return false; // over-subscribed
        }
        std::array<uint16_t, 16> offs{};
        for (size_t len = 1; len < 15; ++len) offs[len + 1] = static_cast<uint16_t>(offs[len] + count[len]);
        for (int i = 0; i < n; ++i) {
            if (lengths[i]) symbol[offs[lengths[i]]++] = static_cast<uint16_t>(i);
        }
        return true;
    }

    int decode(BitReader& br) const {
        int code = 0, first = 0, index = 0;
        for (size_t len = 1; len < 16; ++len) {
            code |= br.bit();
            int c = count[len];
            if (code - c < first) return symbol[static_cast<size_t>(index + (code - first))];
            index += c;
            first = (first + c) << 1;
            code <<= 1;
        }
        return -1;
    }
};

constexpr uint16_t kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool inflate_codes(BitReader& br, const Huffman& lit, const Huffman& dist, std::string& out, size_t max_out) {
    while (true) {
        int sym = lit.decode(br);
        if (sym < 0 || br.overrun) return false;
        if (sym < 256) {
            if (out.size() >= max_out) return false;
            out += static_cast<char>(sym);
        } else if (sym == 256) {
            return true;
        } else {
            sym -= 257;
            if (sym >= 29) return false;
            size_t len = kLenBase[sym] + br.take(kLenExtra[sym]);
            int ds = dist.decode(br);
            if (ds < 0 || ds >= 30) return false;
            size_t d = kDistBase[ds] + br.take(kDistExtra[ds]);
            if (br.overrun || d > out.size() || out.size() + len > max_out) return false;
            for (size_t i = 0; i < len; ++i) out += out[out.size() - d];
        }
    }
}

uint32_t adler32(const std::string& s) {
    uint32_t a = 1, b = 0;
    for (unsigned char c : s) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

uint32_t crc32(const char* p, size_t n) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = table[(c ^ static_cast<uint8_t>(p[i])) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

uint32_t be32(const std::string& s, size_t at) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(s[at])) << 24) | (static_cast<uint32_t>(static_cast<uint8_t>(s[at + 1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(s[at + 2])) << 8) | static_cast<uint32_t>(static_cast<uint8_t>(s[at + 3]));
}

void put_be32(std::string& s, uint32_t v) {
    for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF);
}

bool size_ok(long long w, long long h) {
    return w > 0 && h > 0 && w <= kMaxImageSide && h <= kMaxImageSide && static_cast<size_t>(w * h) <= kMaxImagePixels;
}

uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return r | (g << 8) | (b << 16) | (a << 24); }

} // namespace

bool zlib_inflate(const uint8_t* data, size_t size, std::string& out, size_t max_out) {
    out.clear();
    if (size < 6 || (data[0] & 0x0F) != 8 || ((data[0] << 8) | data[1]) % 31 != 0 || (data[1] & 0x20)) return false;
    BitReader br{data, size, 2};
    bool last = false;
    while (!last) {
        last = br.bit() != 0;
        uint32_t type = br.take(2);
        if (type == 0) {
            br.count = 0;
            if (br.at + 4 > size) return false;
            uint32_t len = data[br.at] | (static_cast<uint32_t>(data[br.at + 1]) << 8);
            uint32_t nlen = data[br.at + 2] | (static_cast<uint32_t>(data[br.at + 3]) << 8);
            br.at += 4;
            if ((len ^ 0xFFFF) != nlen || br.at + len > size || out.size() + len > max_out) return false;
            out.append(reinterpret_cast<const char*>(data + br.at), len);
            br.at += len;
        } else if (type == 1 || type == 2) {
            std::array<uint8_t, 320> lengths{};
            int nlit = 288, ndist = 30;
            if (type == 1) {
                for (size_t i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                for (size_t i = 0; i < 30; ++i) lengths[288 + i] = 5;
            } else {
                static constexpr uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                nlit = static_cast<int>(br.take(5)) + 257;
                ndist = static_cast<int>(br.take(5)) + 1;
                int ncode = static_cast<int>(br.take(4)) + 4;
                if (nlit > 286 || ndist > 30) return false;
                std::array<uint8_t, 19> cl{};
                for (int i = 0; i < ncode; ++i) cl[kOrder[i]] = static_cast<uint8_t>(br.take(3));
                Huffman ch;
                if (!ch.build(cl.data(), 19)) return false;
                for (int i = 0; i < nlit + ndist;) {
                    int sym = ch.decode(br);
                    if (sym < 0 || br.overrun) return false;
                    if (sym < 16) { lengths[static_cast<size_t>(i++)] = static_cast<uint8_t>(sym); continue; }
                    uint8_t prev = 0;
                    int rep;
                    if (sym == 16) {
                        if (i == 0) return false;
                        prev = lengths[static_cast<size_t>(i - 1)];
                        rep = 3 + static_cast<int>(br.take(2));
                    } else if (sym == 17) {
                        rep = 3 + static_cast<int>(br.take(3));
                    } else {
                        rep = 11 + static_cast<int>(br.take(7));
                    }
                    if (i + rep > nlit + ndist) return false;
                    while (rep-- > 0) lengths[static_cast<size_t>(i++)] = prev;
                }
            }
            Huffman lit, dist;
            if (!lit.build(lengths.data(), nlit) || !dist.build(lengths.data() + nlit, ndist)) return false;
            if (!inflate_codes(br, lit, dist, out, max_out)) return false;
        } else {
            return false;
        }
        if (br.overrun) return false;
    }
    if (br.at + 4 > size) return false;
    uint32_t want = (static_cast<uint32_t>(data[br.at]) << 24) | (static_cast<uint32_t>(data[br.at + 1]) << 16) |
                    (static_cast<uint32_t>(data[br.at + 2]) << 8) | data[br.at + 3];
    return want == adler32(out);
}

bool decode_png(const std::string& s, Image& out) {
    static const std::string kSig("\x89PNG\r\n\x1a\n", 8);
    if (s.size() < 33 || s.compare(0, 8, kSig) != 0) return false;
    uint32_t w = 0, h = 0;
    int depth = 0, type = -1;
    std::string idat, plte, trns;
    bool ended = false;
    for (size_t at = 8; at + 12 <= s.size() && !ended;) {
        size_t len = be32(s, at);
        if (len > s.size() - at - 12) return false;
        std::string id = s.substr(at + 4, 4);
        if (crc32(s.data() + at + 4, len + 4) != be32(s, at + 8 + len)) return false;
        size_t d = at + 8;
        if (id == "IHDR") {
            if (len != 13) return false;
            w = be32(s, d);
            h = be32(s, d + 4);
            depth = s[d + 8];
            type = s[d + 9];
            if (s[d + 10] != 0 || s[d + 11] != 0 || s[d + 12] != 0) return false; // interlace unsupported
        } else if (id == "PLTE") plte = s.substr(d, len);
        else if (id == "tRNS") trns = s.substr(d, len);
        else if (id == "IDAT") idat.append(s, d, len);
        else if (id == "IEND") ended = true;
        at += 12 + len;
    }
    if (!size_ok(w, h)) return false;
    int channels = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
    bool depth_ok = type == 0 ? (depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16)
                  : type == 3 ? (depth == 1 || depth == 2 || depth == 4 || depth == 8)
                              : (depth == 8 || depth == 16);
    if (!channels || !depth_ok || (type == 3 && plte.empty())) return false;

    size_t bpp_bits = static_cast<size_t>(channels * depth);
    size_t stride = (w * bpp_bits + 7) / 8, bpp = std::max<size_t>(1, bpp_bits / 8);
    std::string raw;
    size_t expect = (stride + 1) * h;
    if (!zlib_inflate(reinterpret_cast<const uint8_t*>(idat.data()), idat.size(), raw, expect) || raw.size() != expect) return false;

    auto* px = reinterpret_cast<uint8_t*>(raw.data());
    for (size_t y = 0; y < h; ++y) {
        uint8_t* row = px + y * (stride + 1);
        uint8_t filter = *row++;
        const uint8_t* up = y ? row - (stride + 1) : nullptr;
        if (filter > 4) return false;
        for (size_t x = 0; x < stride; ++x) {
            int a = x >= bpp ? row[x - bpp] : 0, b = up ? up[x] : 0, c = (up && x >= bpp) ? up[x - bpp] : 0;
            int pred = 0;
            if (filter == 1) pred = a;
            else if (filter == 2) pred = b;
            else if (filter == 3) pred = (a + b) / 2;
            else if (filter == 4) {
                int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
                pred = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
            }
            row[x] = static_cast<uint8_t>(row[x] + pred);
        }
    }

    out.resize(static_cast<int>(w), static_cast<int>(h));
    size_t step = depth == 16 ? 2 : 1;
    for (size_t y = 0; y < h; ++y) {
        const uint8_t* row = px + y * (stride + 1) + 1;
        for (size_t x = 0; x < w; ++x) {
            auto sample = [&](size_t c) -> uint32_t {
                if (depth >= 8) return row[(x * static_cast<size_t>(channels) + c) * step];
                size_t bit = x * static_cast<size_t>(depth);
                return (row[bit / 8] >> (8 - depth - static_cast<int>(bit % 8))) & ((1u << depth) - 1);
            };
            uint32_t v;
            if (type == 3) {
                size_t i = sample(0);
                if (i * 3 + 2 >= plte.size()) return false;
                v = rgba(static_cast<uint8_t>(plte[i * 3]), static_cast<uint8_t>(plte[i * 3 + 1]), static_cast<uint8_t>(plte[i * 3 + 2]),
                         i < trns.size() ? static_cast<uint8_t>(trns[i]) : 255u);
            } else if (type == 0 || type == 4) {
                uint32_t g = sample(0);
                uint32_t a = type == 4 ? sample(1) : 255u;
                if (type == 0 && trns.size() == 2 && depth <= 8 && g == static_cast<uint8_t>(trns[1])) a = 0;
                if (depth < 8) g = g * 255u / ((1u << depth) - 1);
                v = rgba(g, g, g, a);
            } else {
                uint32_t r = sample(0), g = sample(1), b = sample(2), a = type == 6 ? sample(3) : 255u;
                if (type == 2 && depth == 8 && trns.size() == 6 && r == static_cast<uint8_t>(trns[1]) && g == static_cast<uint8_t>(trns[3]) && b == static_cast<uint8_t>(trns[5])) a = 0;
                v = rgba(r, g, b, a);
            }
            out.pixels[y * w + x] = v;
        }
    }
    return true;
}

std::string encode_png(const Image& img) {
    std::string raw;
    raw.reserve(static_cast<size_t>(img.height) * (static_cast<size_t>(img.width) * 3 + 1));
    for (int y = 0; y < img.height; ++y) {
        raw += '\0';
        for (int x = 0; x < img.width; ++x) {
            uint32_t p = img.pixels[static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x)];
            raw += static_cast<char>(p & 0xFF);
            raw += static_cast<char>((p >> 8) & 0xFF);
            raw += static_cast<char>((p >> 16) & 0xFF);
        }
    }
    std::string z("\x78\x01", 2); // stored blocks: simple and always valid
    for (size_t at = 0; at < raw.size() || at == 0;) {
        size_t n = std::min<size_t>(65535, raw.size() - at);
        z += static_cast<char>(at + n >= raw.size() ? 1 : 0);
        z += static_cast<char>(n & 0xFF);
        z += static_cast<char>(n >> 8);
        z += static_cast<char>(~n & 0xFF);
        z += static_cast<char>((~n >> 8) & 0xFF);
        z.append(raw, at, n);
        at += n;
        if (n == 0) break;
    }
    put_be32(z, adler32(raw));

    std::string out("\x89PNG\r\n\x1a\n", 8);
    auto chunk = [&](const char* id, const std::string& body) {
        put_be32(out, static_cast<uint32_t>(body.size()));
        std::string payload = std::string(id, 4) + body;
        out += payload;
        put_be32(out, crc32(payload.data(), payload.size()));
    };
    std::string hdr;
    put_be32(hdr, static_cast<uint32_t>(img.width));
    put_be32(hdr, static_cast<uint32_t>(img.height));
    hdr += std::string("\x08\x02\x00\x00\x00", 5);
    chunk("IHDR", hdr);
    chunk("IDAT", z);
    chunk("IEND", "");
    return out;
}

bool decode_ppm(const std::string& s, Image& out) {
    if (s.compare(0, 2, "P6") != 0) return false;
    size_t at = 2;
    long long v[3];
    for (auto& n : v) {
        while (at < s.size() && (std::isspace(static_cast<unsigned char>(s[at])) || s[at] == '#')) {
            if (s[at] == '#') while (at < s.size() && s[at] != '\n') ++at;
            else ++at;
        }
        size_t b = at;
        n = 0;
        while (at < s.size() && std::isdigit(static_cast<unsigned char>(s[at])) && at - b < 9) n = n * 10 + (s[at++] - '0');
        if (at == b) return false;
    }
    ++at; // the single whitespace byte before the pixels
    if (!size_ok(v[0], v[1]) || v[2] < 1 || v[2] > 255) return false;
    size_t n = static_cast<size_t>(v[0] * v[1]);
    if (at > s.size() || s.size() - at < n * 3) return false;
    out.resize(static_cast<int>(v[0]), static_cast<int>(v[1]));
    auto scale = [&](char c) { return std::min<uint32_t>(255, static_cast<uint8_t>(c) * 255u / static_cast<uint32_t>(v[2])); };
    for (size_t i = 0; i < n; ++i) out.pixels[i] = rgba(scale(s[at + i * 3]), scale(s[at + i * 3 + 1]), scale(s[at + i * 3 + 2]), 255);
    return true;
}

std::string encode_ppm(const Image& img) {
    std::string s = "P6\n" + std::to_string(img.width) + " " + std::to_string(img.height) + "\n255\n";
    for (uint32_t p : img.pixels) {
        s += static_cast<char>(p & 0xFF);
        s += static_cast<char>((p >> 8) & 0xFF);
        s += static_cast<char>((p >> 16) & 0xFF);
    }
    return s;
}

bool load_image(const std::filesystem::path& path, Image& out) {
    auto data = foundationclean::read_file(path, 128u * 1024 * 1024);
    return data && (data->compare(0, 2, "P6") == 0 ? decode_ppm(*data, out) : decode_png(*data, out));
}

} // namespace mediaclean
