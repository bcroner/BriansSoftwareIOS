// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/linux_device.hpp"
#include "bsios/system_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace bsios {

Framebuffer::~Framebuffer() {
    if (map_) munmap(map_, map_len_);
    if (fd_ >= 0) close(fd_);
}

bool Framebuffer::open(const char* path) {
    fd_ = ::open(path, O_RDWR | O_CLOEXEC);
    if (fd_ < 0) return false;
    fb_var_screeninfo var{};
    fb_fix_screeninfo fix{};
    // Kernels that defer the console never switch the panel on by themselves:
    // re-applying the current mode is what performs the mode-set.
    if (ioctl(fd_, FBIOGET_VSCREENINFO, &var) == 0) {
        var.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
        var.xoffset = var.yoffset = 0;
        ioctl(fd_, FBIOPUT_VSCREENINFO, &var);
        ioctl(fd_, FBIOBLANK, FB_BLANK_UNBLANK);
    }
    if (ioctl(fd_, FBIOGET_VSCREENINFO, &var) != 0 || ioctl(fd_, FBIOGET_FSCREENINFO, &fix) != 0) return false;
    if (var.bits_per_pixel != 16 && var.bits_per_pixel != 24 && var.bits_per_pixel != 32) return false;
    if (var.xres == 0 || var.yres == 0 || fix.type != FB_TYPE_PACKED_PIXELS) return false;
    width_ = static_cast<int>(var.xres);
    height_ = static_cast<int>(var.yres);
    stride_ = static_cast<int>(fix.line_length);
    bytes_ = static_cast<int>(var.bits_per_pixel / 8);
    red_ = {var.red.offset, var.red.length};
    green_ = {var.green.offset, var.green.length};
    blue_ = {var.blue.offset, var.blue.length};
    map_len_ = static_cast<size_t>(stride_) * var.yres_virtual;
    if (static_cast<size_t>(stride_) * var.yres > map_len_ || (fix.smem_len != 0 && map_len_ > fix.smem_len)) map_len_ = fix.smem_len;
    void* m = mmap(nullptr, map_len_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    if (m == MAP_FAILED) return false;
    map_ = static_cast<uint8_t*>(m);
    std::memset(map_, 0, static_cast<size_t>(stride_) * static_cast<size_t>(height_));

    scale_ = std::min(static_cast<float>(width_) / kScreenWidth, static_cast<float>(height_) / kScreenHeight);
    off_x_ = (width_ - static_cast<int>(std::lround(kScreenWidth * scale_))) / 2;
    off_y_ = (height_ - static_cast<int>(std::lround(kScreenHeight * scale_))) / 2;
    return true;
}

void Framebuffer::blit(const mediaclean::Image& img) {
    if (!map_) return;
    auto pack = [](uint32_t v8, Channel c) { return (c.length >= 8 ? v8 << (c.length - 8) : v8 >> (8 - c.length)) << c.offset; };
    const uint32_t opaque = bytes_ == 4 ? ~(pack(255, red_) | pack(255, green_) | pack(255, blue_)) : 0;
    const int w = std::min(img.width, width_ - off_x_), h = std::min(img.height, height_ - off_y_);
    std::vector<uint8_t> line(static_cast<size_t>(std::max(0, w)) * static_cast<size_t>(bytes_));
    for (int y = 0; y < h; ++y) {
        const uint32_t* src = img.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(img.width);
        uint8_t* out = line.data();
        for (int x = 0; x < w; ++x, out += bytes_) {
            uint32_t p = src[x], v = pack(p & 255, red_) | pack((p >> 8) & 255, green_) | pack((p >> 16) & 255, blue_) | opaque;
            std::memcpy(out, &v, static_cast<size_t>(bytes_)); // little-endian
        }
        std::memcpy(map_ + static_cast<size_t>(y + off_y_) * static_cast<size_t>(stride_) + static_cast<size_t>(off_x_) * static_cast<size_t>(bytes_), line.data(), line.size());
    }
}

} // namespace bsios
