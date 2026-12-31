// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/shell.hpp"
#include <string>
#include <vector>

namespace bsios {

// Touch keyboard. It hit-tests itself instead of using ImGui widgets, because
// pressing a widget would take focus away from the field being typed into.
class OnScreenKeyboard {
public:
    static constexpr float kHeight = 216.0f;

    // Once per frame. `wanted`: a text field is active right now. Fields that take a line and refocus
    // (Terminal, Messages) lose it for a few frames after Return, so the
    // keyboard lingers briefly, holding key presses until the field is back.
    void set_wanted(bool wanted, double dt_seconds);
    void hide();
    bool visible() const noexcept { return visible_; }
    float top() const noexcept;

    bool pointer(TouchPoint::Phase phase, float x, float y); // true: consumed
    void update(double dt_seconds); // key repeat
    void draw() const;
    // True once after the user pressed the hide key.
    bool take_hide_request() noexcept;

private:
    enum class Kind { Text, Shift, Delete, Page, Space, Return, Hide };
    struct Key {
        std::string label;
        Kind kind;
        float x0, y0, x1, y1;
    };
    void layout();
    void press(const Key& key);
    void deliver(const Key& key);
    void flush();
    void show();

    std::vector<Key> keys_, waiting_;
    bool wanted_ = false;
    double unwanted_sec_ = 0.0;
    int return_barrier_ = 0; // frames left to wait for the field to react to Return
    int page_ = 0; // letters, numbers, symbols
    bool shift_ = false;
    bool visible_ = false;
    bool hide_requested_ = false;
    bool tracking_ = false;
    int down_ = -1;
    double held_sec_ = 0.0;
};

} // namespace bsios
