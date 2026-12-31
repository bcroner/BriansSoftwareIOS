// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "mediaclean/image.hpp"
#include <cstdint>
#include <string>

struct ImTextureData;

namespace uikitclean {

constexpr float kTitleY = 54.0f;   // first line below the status bar
constexpr float kContentY = 90.0f; // first line below the title rule

// App title and rule. Leaves the cursor at kContentY with a side margin.
void title_bar(const char* text, uint32_t accent_argb);
// Same line as the title, right-aligned. Call right after title_bar.
bool title_button(const char* label, float width);

// ImGui edits fixed buffers; these grow a std::string instead, so nothing the
// user typed or loaded is ever truncated.
bool input_text(const char* id, std::string& value, const char* hint = "", bool submit_on_enter = false);
bool input_multiline(const char* id, std::string& value, float width, float height);

// 0xAARRGGBB (how accents are written in this codebase) to ImGui's packing.
uint32_t argb_to_imgui(uint32_t argb);

// An Image the renderer can draw. Safe to replace or destroy at any time.
class Texture {
public:
    Texture() = default;
    ~Texture() { reset(); }
    Texture(Texture&& o) noexcept : data_(o.data_) { o.data_ = nullptr; }
    Texture& operator=(Texture&& o) noexcept;
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    void set(const mediaclean::Image& img);
    void reset();
    bool valid() const noexcept { return data_ != nullptr; }
    int width() const noexcept;
    int height() const noexcept;
    // Screen coordinates, on the current window's draw list.
    void draw(float x, float y, float w, float h) const;
    void draw_fit(float x, float y, float w, float h) const; // keeps aspect

    static void collect();     // once per frame: frees textures the renderer is done with
    static void release_all(); // after ImGui::DestroyContext

private:
    ImTextureData* data_ = nullptr;
};

} // namespace uikitclean
