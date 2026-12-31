// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/linux_device.hpp"
#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace bsios {

namespace {
template <size_t N>
bool has_bit(const unsigned long (&bits)[N], unsigned bit) {
    constexpr unsigned kWord = sizeof(unsigned long) * 8;
    return bit / kWord < N && ((bits[bit / kWord] >> (bit % kWord)) & 1ul);
}
constexpr size_t words(unsigned max) { return max / (sizeof(unsigned long) * 8) + 1; }
} // namespace

EvdevInput::~EvdevInput() {
    for (auto& d : devices_) close(d.fd);
}

size_t EvdevInput::scan() {
    size_t added = 0;
    for (int n = 0; n < 32; ++n) {
        if (std::any_of(devices_.begin(), devices_.end(), [&](const Device& d) { return d.node == n; })) continue;
        std::string path = "/dev/input/event" + std::to_string(n);
        int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long abs[words(ABS_MAX)] = {}, rel[words(REL_MAX)] = {};
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(abs)), abs);
        ioctl(fd, EVIOCGBIT(EV_REL, sizeof(rel)), rel);
        Device d;
        d.fd = fd;
        d.node = n;
        d.multitouch = has_bit(abs, ABS_MT_POSITION_X) && has_bit(abs, ABS_MT_TRACKING_ID);
        d.absolute = d.multitouch || (has_bit(abs, ABS_X) && has_bit(abs, ABS_Y));
        d.relative = !d.absolute && has_bit(rel, REL_X);
        input_absinfo ai{};
        if (d.absolute) {
            if (ioctl(fd, EVIOCGABS(d.multitouch ? ABS_MT_POSITION_X : ABS_X), &ai) == 0) { d.x_min = ai.minimum; d.x_max = std::max(ai.maximum, ai.minimum + 1); }
            if (ioctl(fd, EVIOCGABS(d.multitouch ? ABS_MT_POSITION_Y : ABS_Y), &ai) == 0) { d.y_min = ai.minimum; d.y_max = std::max(ai.maximum, ai.minimum + 1); }
        }
        devices_.push_back(d);
        ++added;
    }
    return added;
}

void EvdevInput::handle(Device& d, uint16_t type, uint16_t code, int32_t value, const Sink& sink) {
    auto unit = [](int v, int lo, int hi) { return std::clamp(static_cast<float>(v - lo) / static_cast<float>(hi - lo), 0.0f, 1.0f); };
    if (type == EV_ABS && d.multitouch) {
        // One-finger UI: follow slot 0 and ignore the rest.
        if (code == ABS_MT_SLOT) d.slot = value;
        else if (d.slot != 0) return;
        else if (code == ABS_MT_TRACKING_ID) d.down = value >= 0;
        else if (code == ABS_MT_POSITION_X) { d.x = unit(value, d.x_min, d.x_max); d.moved = true; }
        else if (code == ABS_MT_POSITION_Y) { d.y = unit(value, d.y_min, d.y_max); d.moved = true; }
    } else if (type == EV_ABS && d.absolute) {
        if (code == ABS_X) { d.x = unit(value, d.x_min, d.x_max); d.moved = true; }
        else if (code == ABS_Y) { d.y = unit(value, d.y_min, d.y_max); d.moved = true; }
    } else if (type == EV_REL && d.relative) {
        if (code == REL_X) { d.x = std::clamp(d.x + static_cast<float>(value) / 600.0f, 0.0f, 1.0f); d.moved = true; }
        else if (code == REL_Y) { d.y = std::clamp(d.y + static_cast<float>(value) / 1200.0f, 0.0f, 1.0f); d.moved = true; }
    } else if (type == EV_KEY) {
        if (code == KEY_POWER) {
            if (value == 1) sink.power();
        } else if (code == BTN_TOUCH || code == BTN_LEFT) {
            if (!d.multitouch) d.down = value != 0;
        } else if (code < BTN_MISC) {
            sink.key(code, value != 0);
        }
    } else if (type == EV_SYN && code == SYN_REPORT) {
        if (d.down != d.was_down) sink.pointer(d.down ? TouchPoint::Phase::Began : TouchPoint::Phase::Ended, d.x, d.y);
        else if (d.down && d.moved) sink.pointer(TouchPoint::Phase::Moved, d.x, d.y);
        d.was_down = d.down;
        d.moved = false;
    } else if (type == EV_SYN && code == SYN_DROPPED) {
        // Events were lost, so the finger state is unknown: let go.
        if (d.was_down) sink.pointer(TouchPoint::Phase::Cancelled, d.x, d.y);
        d.down = d.was_down = false;
    }
}

void EvdevInput::poll(const Sink& sink, int timeout_ms) {
    std::vector<pollfd> fds;
    for (const auto& d : devices_) fds.push_back({d.fd, POLLIN, 0});
    if (::poll(fds.data(), fds.size(), timeout_ms) <= 0) return;
    for (size_t i = 0; i < fds.size(); ++i) {
        if (fds[i].revents & POLLIN) {
            input_event ev[64];
            ssize_t n;
            while ((n = read(devices_[i].fd, ev, sizeof(ev))) > 0) {
                for (size_t k = 0; k < static_cast<size_t>(n) / sizeof(input_event); ++k) handle(devices_[i], ev[k].type, ev[k].code, ev[k].value, sink);
            }
            if (n < 0 && errno == ENODEV) fds[i].revents |= POLLHUP;
        }
    }
    for (size_t i = fds.size(); i-- > 0;) {
        if (!(fds[i].revents & (POLLHUP | POLLERR | POLLNVAL))) continue; // unplugged
        if (devices_[i].was_down) sink.pointer(TouchPoint::Phase::Cancelled, devices_[i].x, devices_[i].y);
        close(devices_[i].fd);
        devices_.erase(devices_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

void imgui_key_event(int code, bool down) {
    struct Map { int linux_key; ImGuiKey imgui; char plain, shifted; };
    static const Map kKeys[] = {
        {KEY_1, ImGuiKey_1, '1', '!'}, {KEY_2, ImGuiKey_2, '2', '@'}, {KEY_3, ImGuiKey_3, '3', '#'}, {KEY_4, ImGuiKey_4, '4', '$'}, {KEY_5, ImGuiKey_5, '5', '%'},
        {KEY_6, ImGuiKey_6, '6', '^'}, {KEY_7, ImGuiKey_7, '7', '&'}, {KEY_8, ImGuiKey_8, '8', '*'}, {KEY_9, ImGuiKey_9, '9', '('}, {KEY_0, ImGuiKey_0, '0', ')'},
        {KEY_Q, ImGuiKey_Q, 'q', 'Q'}, {KEY_W, ImGuiKey_W, 'w', 'W'}, {KEY_E, ImGuiKey_E, 'e', 'E'}, {KEY_R, ImGuiKey_R, 'r', 'R'}, {KEY_T, ImGuiKey_T, 't', 'T'},
        {KEY_Y, ImGuiKey_Y, 'y', 'Y'}, {KEY_U, ImGuiKey_U, 'u', 'U'}, {KEY_I, ImGuiKey_I, 'i', 'I'}, {KEY_O, ImGuiKey_O, 'o', 'O'}, {KEY_P, ImGuiKey_P, 'p', 'P'},
        {KEY_A, ImGuiKey_A, 'a', 'A'}, {KEY_S, ImGuiKey_S, 's', 'S'}, {KEY_D, ImGuiKey_D, 'd', 'D'}, {KEY_F, ImGuiKey_F, 'f', 'F'}, {KEY_G, ImGuiKey_G, 'g', 'G'},
        {KEY_H, ImGuiKey_H, 'h', 'H'}, {KEY_J, ImGuiKey_J, 'j', 'J'}, {KEY_K, ImGuiKey_K, 'k', 'K'}, {KEY_L, ImGuiKey_L, 'l', 'L'},
        {KEY_Z, ImGuiKey_Z, 'z', 'Z'}, {KEY_X, ImGuiKey_X, 'x', 'X'}, {KEY_C, ImGuiKey_C, 'c', 'C'}, {KEY_V, ImGuiKey_V, 'v', 'V'}, {KEY_B, ImGuiKey_B, 'b', 'B'},
        {KEY_N, ImGuiKey_N, 'n', 'N'}, {KEY_M, ImGuiKey_M, 'm', 'M'},
        {KEY_MINUS, ImGuiKey_Minus, '-', '_'}, {KEY_EQUAL, ImGuiKey_Equal, '=', '+'}, {KEY_LEFTBRACE, ImGuiKey_LeftBracket, '[', '{'}, {KEY_RIGHTBRACE, ImGuiKey_RightBracket, ']', '}'},
        {KEY_SEMICOLON, ImGuiKey_Semicolon, ';', ':'}, {KEY_APOSTROPHE, ImGuiKey_Apostrophe, '\'', '"'}, {KEY_GRAVE, ImGuiKey_GraveAccent, '`', '~'}, {KEY_BACKSLASH, ImGuiKey_Backslash, '\\', '|'},
        {KEY_COMMA, ImGuiKey_Comma, ',', '<'}, {KEY_DOT, ImGuiKey_Period, '.', '>'}, {KEY_SLASH, ImGuiKey_Slash, '/', '?'}, {KEY_SPACE, ImGuiKey_Space, ' ', ' '},
        {KEY_ENTER, ImGuiKey_Enter, 0, 0}, {KEY_KPENTER, ImGuiKey_KeypadEnter, 0, 0}, {KEY_BACKSPACE, ImGuiKey_Backspace, 0, 0}, {KEY_DELETE, ImGuiKey_Delete, 0, 0},
        {KEY_TAB, ImGuiKey_Tab, 0, 0}, {KEY_ESC, ImGuiKey_Escape, 0, 0}, {KEY_LEFT, ImGuiKey_LeftArrow, 0, 0}, {KEY_RIGHT, ImGuiKey_RightArrow, 0, 0},
        {KEY_UP, ImGuiKey_UpArrow, 0, 0}, {KEY_DOWN, ImGuiKey_DownArrow, 0, 0}, {KEY_HOME, ImGuiKey_Home, 0, 0}, {KEY_END, ImGuiKey_End, 0, 0},
        {KEY_PAGEUP, ImGuiKey_PageUp, 0, 0}, {KEY_PAGEDOWN, ImGuiKey_PageDown, 0, 0}, {KEY_LEFTSHIFT, ImGuiKey_LeftShift, 0, 0}, {KEY_RIGHTSHIFT, ImGuiKey_RightShift, 0, 0},
        {KEY_LEFTCTRL, ImGuiKey_LeftCtrl, 0, 0}, {KEY_RIGHTCTRL, ImGuiKey_RightCtrl, 0, 0}, {KEY_LEFTALT, ImGuiKey_LeftAlt, 0, 0}, {KEY_RIGHTALT, ImGuiKey_RightAlt, 0, 0},
    };
    static bool shift[2] = {}, ctrl[2] = {}, caps = false;
    ImGuiIO& io = ImGui::GetIO();
    if (code == KEY_CAPSLOCK && down) caps = !caps;
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT) shift[code == KEY_RIGHTSHIFT] = down;
    if (code == KEY_LEFTCTRL || code == KEY_RIGHTCTRL) ctrl[code == KEY_RIGHTCTRL] = down;
    const bool s = shift[0] || shift[1], c = ctrl[0] || ctrl[1];
    io.AddKeyEvent(ImGuiMod_Shift, s);
    io.AddKeyEvent(ImGuiMod_Ctrl, c);
    for (const auto& k : kKeys) {
        if (k.linux_key != code) continue;
        io.AddKeyEvent(k.imgui, down);
        if (down && k.plain && !c) {
            bool upper = s != (caps && std::isalpha(static_cast<unsigned char>(k.plain)));
            io.AddInputCharacter(static_cast<unsigned>(upper ? k.shifted : k.plain));
        }
        return;
    }
}

} // namespace bsios
