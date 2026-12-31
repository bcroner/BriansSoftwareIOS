// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/soft_renderer.hpp"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bsios {

namespace {

uint64_t hash_bytes(uint64_t h, const void* data, size_t n) {
    const auto* p = static_cast<const uint8_t*>(data);
    for (; n >= 8; n -= 8, p += 8) {
        uint64_t v;
        std::memcpy(&v, p, 8);
        h = (h ^ v) * 0x9E3779B97F4A7C15ull;
        h ^= h >> 29;
    }
    for (; n > 0; --n, ++p) h = (h ^ *p) * 0x100000001B3ull;
    return h;
}

inline uint32_t div255(uint32_t v) { return (v + 128 + ((v + 128) >> 8)) >> 8; }

inline void blend(uint32_t& dst, uint32_t src) {
    uint32_t a = src >> 24;
    if (a == 0) return;
    if (a == 255) {
        dst = src;
        return;
    }
    uint32_t ia = 255 - a, out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) out |= div255(((src >> s) & 255) * a + ((dst >> s) & 255) * ia) << s;
    dst = out;
}

inline uint32_t modulate(uint32_t a, uint32_t b) {
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) out |= div255(((a >> s) & 255) * ((b >> s) & 255)) << s;
    return out;
}

struct Texture {
    const uint8_t* px = nullptr;
    int w = 0, h = 0, bpp = 4;

    uint32_t sample(float u, float v) const {
        int x = std::clamp(static_cast<int>(u * static_cast<float>(w)), 0, w - 1);
        int y = std::clamp(static_cast<int>(v * static_cast<float>(h)), 0, h - 1);
        const uint8_t* p = px + (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * static_cast<size_t>(bpp);
        if (bpp == 1) return (static_cast<uint32_t>(*p) << 24) | 0xFFFFFFu;
        uint32_t c;
        std::memcpy(&c, p, 4);
        return c;
    }
};

struct Clip { int x0, y0, x1, y1; };

struct Vert { float x, y, u, v; uint32_t col; };

void draw_rect(mediaclean::Image& t, const Clip& c, const Texture& tex, const Vert& a, const Vert& b) {
    // Pixel centres decide coverage, as on a GPU.
    int x0 = std::max(c.x0, static_cast<int>(std::ceil(a.x - 0.5f))), x1 = std::min(c.x1, static_cast<int>(std::ceil(b.x - 0.5f)));
    int y0 = std::max(c.y0, static_cast<int>(std::ceil(a.y - 0.5f))), y1 = std::min(c.y1, static_cast<int>(std::ceil(b.y - 0.5f)));
    if (x0 >= x1 || y0 >= y1) return;
    bool solid = !tex.px || (a.u == b.u && a.v == b.v);
    uint32_t flat = tex.px && solid ? modulate(tex.sample(a.u, a.v), a.col) : a.col;
    float du = (b.u - a.u) / (b.x - a.x), dv = (b.v - a.v) / (b.y - a.y);
    for (int y = y0; y < y1; ++y) {
        uint32_t* row = t.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(t.width);
        if (solid) {
            if ((flat >> 24) == 255) std::fill(row + x0, row + x1, flat);
            else for (int x = x0; x < x1; ++x) blend(row[x], flat);
            continue;
        }
        float v = a.v + (static_cast<float>(y) + 0.5f - a.y) * dv;
        for (int x = x0; x < x1; ++x) {
            uint32_t s = tex.sample(a.u + (static_cast<float>(x) + 0.5f - a.x) * du, v);
            if (s >> 24) blend(row[x], modulate(s, a.col));
        }
    }
}

void draw_triangle(mediaclean::Image& t, const Clip& c, const Texture& tex, Vert a, Vert b, Vert d) {
    float area = (b.x - a.x) * (d.y - a.y) - (b.y - a.y) * (d.x - a.x);
    if (area == 0.0f || !std::isfinite(area)) return;
    if (area < 0.0f) {
        std::swap(b, d);
        area = -area;
    }
    int x0 = std::max(c.x0, static_cast<int>(std::floor(std::min({a.x, b.x, d.x})))), x1 = std::min(c.x1, static_cast<int>(std::ceil(std::max({a.x, b.x, d.x}))));
    int y0 = std::max(c.y0, static_cast<int>(std::floor(std::min({a.y, b.y, d.y})))), y1 = std::min(c.y1, static_cast<int>(std::ceil(std::max({a.y, b.y, d.y}))));
    if (x0 >= x1 || y0 >= y1) return;

    // Top-left rule: a pixel centre on a shared edge belongs to one triangle.
    struct Edge { float dx, dy, c; bool inclusive; };
    auto edge = [](const Vert& p, const Vert& q) {
        float dx = q.x - p.x, dy = q.y - p.y;
        return Edge{-dy, dx, dy * p.x - dx * p.y, dy < 0.0f || (dy == 0.0f && dx > 0.0f)};
    };
    const Edge e0 = edge(b, d), e1 = edge(d, a), e2 = edge(a, b);
    float inv = 1.0f / area;
    bool same_col = a.col == b.col && b.col == d.col;
    bool same_uv = !tex.px || (a.u == b.u && b.u == d.u && a.v == b.v && b.v == d.v);
    uint32_t tex_col = tex.px && same_uv ? tex.sample(a.u, a.v) : 0xFFFFFFFFu;

    for (int y = y0; y < y1; ++y) {
        float py = static_cast<float>(y) + 0.5f;
        uint32_t* row = t.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(t.width);
        for (int x = x0; x < x1; ++x) {
            float px = static_cast<float>(x) + 0.5f;
            float w0 = e0.dx * px + e0.dy * py + e0.c, w1 = e1.dx * px + e1.dy * py + e1.c, w2 = e2.dx * px + e2.dy * py + e2.c;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            if ((w0 == 0 && !e0.inclusive) || (w1 == 0 && !e1.inclusive) || (w2 == 0 && !e2.inclusive)) continue;
            float l0 = w0 * inv, l1 = w1 * inv, l2 = w2 * inv;
            uint32_t col = a.col;
            if (!same_col) {
                col = 0;
                for (int s = 0; s < 32; s += 8) {
                    float v = l0 * static_cast<float>((a.col >> s) & 255) + l1 * static_cast<float>((b.col >> s) & 255) + l2 * static_cast<float>((d.col >> s) & 255);
                    col |= static_cast<uint32_t>(std::clamp(v + 0.5f, 0.0f, 255.0f)) << s;
                }
            }
            uint32_t texel = same_uv ? tex_col : tex.sample(l0 * a.u + l1 * b.u + l2 * d.u, l0 * a.v + l1 * b.v + l2 * d.v);
            blend(row[x], modulate(texel, col));
        }
    }
}

} // namespace

void SoftRenderer::attach() {
    ImGuiIO& io = ImGui::GetIO();
    io.BackendRendererName = "bsios_soft";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    ImGui::GetStyle().AntiAliasedLinesUseTex = false; // needs bilinear filtering
    last_hash_ = 0;
}

void SoftRenderer::detach() {
    for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
        tex->SetTexID(ImTextureID_Invalid);
        tex->SetStatus(ImTextureStatus_Destroyed);
    }
    ImGui::GetIO().BackendRendererName = nullptr;
    ImGui::GetIO().BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
}

bool SoftRenderer::render(ImDrawData* data, mediaclean::Image& target) {
    // Textures stay in main memory, so "uploading" is just handing out a pointer.
    bool textures_changed = false;
    if (data->Textures) {
        for (ImTextureData* tex : *data->Textures) {
            if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates) {
                tex->SetTexID(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(tex)));
                tex->SetStatus(ImTextureStatus_OK);
                textures_changed = true;
            } else if (tex->Status == ImTextureStatus_WantDestroy) {
                tex->SetTexID(ImTextureID_Invalid);
                tex->SetStatus(ImTextureStatus_Destroyed);
                textures_changed = true;
            }
        }
    }

    const ImVec2 scale = data->FramebufferScale;
    int w = static_cast<int>(std::lround(data->DisplaySize.x * scale.x)), h = static_cast<int>(std::lround(data->DisplaySize.y * scale.y));
    if (w <= 0 || h <= 0) return false;

    uint64_t hash = 0xCBF29CE484222325ull;
    for (const ImDrawList* list : data->CmdLists) {
        hash = hash_bytes(hash, list->VtxBuffer.Data, static_cast<size_t>(list->VtxBuffer.size_in_bytes()));
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            hash = hash_bytes(hash, &cmd.ClipRect, sizeof(cmd.ClipRect));
            hash = hash_bytes(hash, &cmd.ElemCount, sizeof(cmd.ElemCount));
        }
    }
    if (!textures_changed && hash == last_hash_ && target.width == w && target.height == h) return false;
    last_hash_ = hash;

    target.resize(w, h, 0xFF000000u);
    for (const ImDrawList* list : data->CmdLists) {
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            Clip c{std::max(0, static_cast<int>((cmd.ClipRect.x - data->DisplayPos.x) * scale.x)), std::max(0, static_cast<int>((cmd.ClipRect.y - data->DisplayPos.y) * scale.y)),
                   std::min(w, static_cast<int>(std::ceil((cmd.ClipRect.z - data->DisplayPos.x) * scale.x))), std::min(h, static_cast<int>(std::ceil((cmd.ClipRect.w - data->DisplayPos.y) * scale.y)))};
            if (c.x0 >= c.x1 || c.y0 >= c.y1) continue;

            Texture tex;
            if (ImTextureID id = cmd.GetTexID(); id != ImTextureID_Invalid) {
                const auto* td = reinterpret_cast<const ImTextureData*>(static_cast<uintptr_t>(id));
                if (td->Pixels) tex = {td->Pixels, td->Width, td->Height, td->BytesPerPixel};
            }
            const ImDrawVert* vb = list->VtxBuffer.Data + cmd.VtxOffset;
            const ImDrawIdx* ib = list->IdxBuffer.Data + cmd.IdxOffset;
            auto vert = [&](ImDrawIdx i) {
                const ImDrawVert& v = vb[i];
                return Vert{(v.pos.x - data->DisplayPos.x) * scale.x, (v.pos.y - data->DisplayPos.y) * scale.y, v.uv.x, v.uv.y, v.col};
            };
            for (unsigned i = 0; i + 3 <= cmd.ElemCount;) {
                // ImGui emits rectangles and glyphs as (0,1,2)(0,2,3).
                if (i + 6 <= cmd.ElemCount && ib[i] == ib[i + 3] && ib[i + 2] == ib[i + 4]) {
                    Vert a = vert(ib[i]), b = vert(ib[i + 1]), d = vert(ib[i + 2]), e = vert(ib[i + 5]);
                    if (a.y == b.y && b.x == d.x && d.y == e.y && e.x == a.x && a.x < b.x && a.y < d.y &&
                        a.col == b.col && b.col == d.col && d.col == e.col && a.v == b.v && b.u == d.u && d.v == e.v && e.u == a.u) {
                        draw_rect(target, c, tex, a, d);
                        i += 6;
                        continue;
                    }
                }
                draw_triangle(target, c, tex, vert(ib[i]), vert(ib[i + 1]), vert(ib[i + 2]));
                i += 3;
            }
        }
    }
    return true;
}

} // namespace bsios
