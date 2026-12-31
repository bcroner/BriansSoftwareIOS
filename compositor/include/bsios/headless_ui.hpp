// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/soft_renderer.hpp"
#include "bsios/system_ui.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <memory>

namespace bsios {

// SystemUI on the software renderer with a simulated finger.
class HeadlessUI {
public:
    HeadlessUI(SystemUI::Config cfg, HardwareHAL& hal, mediaclean::AudioBackend& audio, float scale = 1.0f) {
        ImGui::CreateContext();
        SystemUI::apply_theme();
        renderer_.attach();
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(kScreenWidth, kScreenHeight);
        io.DisplayFramebufferScale = ImVec2(scale, scale);
        ui_ = std::make_unique<SystemUI>(std::move(cfg), hal, audio);
    }
    ~HeadlessUI() {
        ui_.reset();
        renderer_.detach();
        ImGui::DestroyContext();
        uikitclean::Texture::release_all();
    }
    HeadlessUI(const HeadlessUI&) = delete;
    HeadlessUI& operator=(const HeadlessUI&) = delete;

    void step(int frames = 1, double dt = 1.0 / 60.0) {
        for (int i = 0; i < frames; ++i) {
            ImGui::GetIO().DeltaTime = static_cast<float>(dt);
            ImGui::NewFrame();
            ui_->frame(dt);
            ImGui::Render();
            renderer_.render(ImGui::GetDrawData(), screen_);
        }
    }
    void touch(TouchPoint::Phase phase, float x, float y) {
        bool consumed = ui_->pointer(phase, x, y);
        if (!consumed) {
            ImGuiIO& io = ImGui::GetIO();
            io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
            io.AddMousePosEvent(x, y);
            if (phase != TouchPoint::Phase::Moved) io.AddMouseButtonEvent(0, phase == TouchPoint::Phase::Began);
        }
        step();
        // A lifted finger is nowhere, so nothing stays highlighted.
        if (phase == TouchPoint::Phase::Ended) ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
    void tap(float x, float y) {
        touch(TouchPoint::Phase::Began, x, y);
        step(2);
        touch(TouchPoint::Phase::Ended, x, y);
        step(3);
    }
    void swipe(float x0, float y0, float x1, float y1, int frames = 8) {
        touch(TouchPoint::Phase::Began, x0, y0);
        for (int i = 1; i <= frames; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(frames);
            touch(TouchPoint::Phase::Moved, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t);
        }
        touch(TouchPoint::Phase::Ended, x1, y1);
        step(3);
    }

    SystemUI& ui() { return *ui_; }
    const mediaclean::Image& screen() const { return screen_; }

private:
    SoftRenderer renderer_;
    std::unique_ptr<SystemUI> ui_;
    mediaclean::Image screen_;
};

} // namespace bsios
