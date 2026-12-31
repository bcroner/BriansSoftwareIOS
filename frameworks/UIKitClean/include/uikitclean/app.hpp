// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

namespace uikitclean {

// A built-in application. The system UI owns one instance of each.
class App {
public:
    virtual ~App() = default;
    // Every frame, whether or not the app is on screen (timers, downloads).
    virtual void update(double /*dt_seconds*/) {}
    // When the app comes to the foreground.
    virtual void on_show() {}
    // Draws into the current ImGui window. Content starts below the status bar.
    virtual void render(float width, float height) = 0;
};

} // namespace uikitclean
