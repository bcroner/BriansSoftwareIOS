// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/on_screen_keyboard.hpp"
#include "bsios/system_ui.hpp"
#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace bsios {

float OnScreenKeyboard::top() const noexcept { return kScreenHeight - 28.0f - kHeight; }

void OnScreenKeyboard::show() {
    visible_ = true;
    page_ = 0;
    shift_ = false;
    layout();
}

void OnScreenKeyboard::hide() {
    visible_ = false;
    down_ = -1;
    waiting_.clear();
    return_barrier_ = 0;
    // tracking_ stays: the finger that pressed Hide has yet to lift, and that
    // must not count as a touch on the app below.
}

void OnScreenKeyboard::set_wanted(bool wanted, double dt) {
    wanted_ = wanted;
    if (!wanted) return_barrier_ = 0; // Return was handled; now wait for focus
    if (wanted) {
        unwanted_sec_ = 0.0;
        if (!visible_) show();
        if (return_barrier_ > 0) --return_barrier_; // a multi-line field keeps focus
        flush();
    } else if (visible_) {
        // At least three frames, however slow the device is.
        unwanted_sec_ += std::min(dt, 0.09);
        if (unwanted_sec_ > 0.25) hide();
    }
}

bool OnScreenKeyboard::take_hide_request() noexcept { return std::exchange(hide_requested_, false); }

void OnScreenKeyboard::layout() {
    static const char* const kRows[3][3] = {
        {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
        {"1234567890", "-/:;()$&@\"", ".,?!'_~"},
        {"[]{}#%^*+=", "\\|<>`$&@~\"", ".,?!'_-"},
    };
    keys_.clear();
    const float gap = 5.0f, row_h = (kHeight - gap) / 4.0f, y0 = top() + gap;
    auto text_row = [&](const char* chars, float x0, float x1, float y) {
        size_t n = std::char_traits<char>::length(chars);
        float w = (x1 - x0 + gap) / static_cast<float>(n);
        for (size_t i = 0; i < n; ++i) {
            char c = shift_ && page_ == 0 ? static_cast<char>(std::toupper(static_cast<unsigned char>(chars[i]))) : chars[i];
            float x = x0 + w * static_cast<float>(i);
            keys_.push_back({std::string(1, c), Kind::Text, x, y, x + w - gap, y + row_h - gap});
        }
    };
    auto key = [&](const char* label, Kind kind, float x0, float x1, float y) { keys_.push_back({label, kind, x0, y, x1, y + row_h - gap}); };
    const float l = 4.0f, r = kScreenWidth - 4.0f;
    text_row(kRows[page_][0], l, r, y0);
    text_row(kRows[page_][1], page_ == 0 ? l + 18.0f : l, page_ == 0 ? r - 18.0f : r, y0 + row_h);
    float y = y0 + row_h * 2.0f;
    if (page_ == 0) key("Shift", Kind::Shift, l, l + 50.0f, y);
    else key(page_ == 1 ? "#+=" : "123", Kind::Page, l, l + 50.0f, y);
    text_row(kRows[page_][2], l + 55.0f, r - 55.0f, y);
    key("Del", Kind::Delete, r - 50.0f, r, y);
    y += row_h;
    key(page_ == 0 ? "123" : "ABC", Kind::Page, l, l + 58.0f, y);
    key("Hide", Kind::Hide, l + 63.0f, l + 113.0f, y);
    key("space", Kind::Space, l + 118.0f, r - 90.0f, y);
    key("return", Kind::Return, r - 85.0f, r, y);
}

void OnScreenKeyboard::flush() {
    while (wanted_ && return_barrier_ == 0 && !waiting_.empty()) {
        Key k = waiting_.front();
        waiting_.erase(waiting_.begin());
        deliver(k);
    }
}

void OnScreenKeyboard::press(const Key& k) {
    bool types = k.kind == Kind::Text || k.kind == Kind::Space || k.kind == Kind::Delete || k.kind == Kind::Return;
    if (!types) {
        deliver(k);
        return;
    }
    waiting_.push_back(k);
    flush();
}

void OnScreenKeyboard::deliver(const Key& k) {
    ImGuiIO& io = ImGui::GetIO();
    auto tap = [&](ImGuiKey key) {
        io.AddKeyEvent(key, true);
        io.AddKeyEvent(key, false);
    };
    switch (k.kind) {
        case Kind::Text:
            io.AddInputCharactersUTF8(k.label.c_str());
            if (shift_) {
                shift_ = false;
                layout();
            }
            break;
        case Kind::Space: io.AddInputCharacter(' '); break;
        case Kind::Delete: tap(ImGuiKey_Backspace); break;
        case Kind::Return:
            tap(ImGuiKey_Enter);
            return_barrier_ = 10;
            break;
        case Kind::Hide: hide_requested_ = true; break;
        case Kind::Shift:
            shift_ = !shift_;
            layout();
            break;
        case Kind::Page:
            page_ = k.label == "#+=" ? 2 : k.label == "123" ? 1 : 0;
            shift_ = false;
            layout();
            break;
    }
}

bool OnScreenKeyboard::pointer(TouchPoint::Phase phase, float x, float y) {
    if (phase == TouchPoint::Phase::Began) {
        if (!visible_ || y < top() || y > top() + kHeight) return false;
        tracking_ = true;
        held_sec_ = 0.0;
        down_ = -1;
        for (size_t i = 0; i < keys_.size(); ++i) {
            // Gaps between keys count for the nearer key.
            if (x >= keys_[i].x0 - 2.5f && x < keys_[i].x1 + 2.5f && y >= keys_[i].y0 - 2.5f && y < keys_[i].y1 + 2.5f) {
                down_ = static_cast<int>(i);
                press(Key(keys_[i])); // copy: press() may rebuild keys_
                break;
            }
        }
        return true;
    }
    if (!tracking_) return false;
    if (phase != TouchPoint::Phase::Moved) {
        tracking_ = false;
        down_ = -1;
    }
    return true;
}

void OnScreenKeyboard::update(double dt) {
    if (down_ < 0 || down_ >= static_cast<int>(keys_.size()) || keys_[static_cast<size_t>(down_)].kind != Kind::Delete) return;
    held_sec_ += dt;
    if (held_sec_ > 0.45) {
        held_sec_ -= 0.07;
        press(Key(keys_[static_cast<size_t>(down_)]));
    }
}

void OnScreenKeyboard::draw() const {
    if (!visible_) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(0.0f, top()), ImVec2(kScreenWidth, kScreenHeight), IM_COL32(30, 32, 38, 255));
    for (size_t i = 0; i < keys_.size(); ++i) {
        const Key& k = keys_[i];
        bool plain = k.kind == Kind::Text || k.kind == Kind::Space;
        ImU32 bg = static_cast<int>(i) == down_ || (k.kind == Kind::Shift && shift_) ? IM_COL32(150, 156, 170, 255) : plain ? IM_COL32(92, 96, 108, 255) : IM_COL32(58, 61, 70, 255);
        dl->AddRectFilled(ImVec2(k.x0, k.y0), ImVec2(k.x1, k.y1), bg, 6.0f);
        float size = k.kind == Kind::Text ? 21.0f : 14.0f;
        ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, 1000.0f, 0.0f, k.label.c_str());
        dl->AddText(nullptr, size, ImVec2((k.x0 + k.x1 - ts.x) * 0.5f, (k.y0 + k.y1 - ts.y) * 0.5f), IM_COL32_WHITE, k.label.c_str());
    }
}

} // namespace bsios
