// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/shell.hpp"
#include "mediaclean/image.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace bsios {

// /dev/fb0. Accepts 16, 24 and 32 bpp in any channel order.
class Framebuffer {
public:
    ~Framebuffer();
    bool open(const char* path = "/dev/fb0");
    bool is_open() const noexcept { return map_ != nullptr; }
    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }

    // Largest whole-pixel UI size with the phone's aspect ratio, and where it
    // sits when the panel has a different shape.
    float ui_scale() const noexcept { return scale_; }
    int offset_x() const noexcept { return off_x_; }
    int offset_y() const noexcept { return off_y_; }

    void blit(const mediaclean::Image& img); // centred; the border stays black

private:
    int fd_ = -1;
    uint8_t* map_ = nullptr;
    size_t map_len_ = 0;
    int width_ = 0, height_ = 0, stride_ = 0, bytes_ = 0;
    struct Channel { unsigned offset, length; } red_{}, green_{}, blue_{};
    float scale_ = 1.0f;
    int off_x_ = 0, off_y_ = 0;
};

// Every /dev/input/event* node: touchscreens, tablets, mice, keyboards.
class EvdevInput {
public:
    struct Sink {
        std::function<void(TouchPoint::Phase, float x, float y)> pointer; // 0..1 across the panel
        std::function<void(int key_code, bool down)> key;
        std::function<void()> power;
    };
    ~EvdevInput();
    size_t scan(); // opens nodes that appeared since the last call
    void poll(const Sink& sink, int timeout_ms);

private:
    struct Device {
        int fd = -1;
        int node = -1;
        bool absolute = false, multitouch = false, relative = false;
        int x_min = 0, x_max = 1, y_min = 0, y_max = 1;
        float x = 0.5f, y = 0.5f;
        int slot = 0;
        bool down = false, was_down = false, moved = false;
    };
    void handle(Device& d, uint16_t type, uint16_t code, int32_t value, const Sink& sink);
    std::vector<Device> devices_;
};

// Feeds a Linux key code to ImGui, tracking modifiers and US-layout text.
void imgui_key_event(int key_code, bool down);

} // namespace bsios
