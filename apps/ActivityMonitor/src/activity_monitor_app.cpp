// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/activity_monitor_app.hpp"
#include "imgui.h"
#include <cmath>

namespace bsios_apps {

ActivityMonitorApp::ActivityMonitorApp(
    bsios::HardwareHAL& hal,
    bsios::TouchCompositor& compositor,
    foundationclean::DynamicBsAppLoader& plugin_loader,
    std::filesystem::path sandbox_root)
    : hal_(hal),
      compositor_(compositor),
      plugin_loader_(plugin_loader),
      sandbox_root_(std::move(sandbox_root)) {
    cpu_load_history_.fill(14.0f);
}

void ActivityMonitorApp::render(float width, float height) {
    double t = static_cast<double>(hal_.uptime_ms()) / 1000.0;
    float load = 12.0f + 5.0f * static_cast<float>(std::sin(t * 2.1)) +
                 static_cast<float>(compositor_.recent_apps().size()) * 3.5f;
    cpu_load_history_[sample_cursor_] = load;
    sample_cursor_ = (sample_cursor_ + 1) % cpu_load_history_.size();

    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.25f, 0.90f, 0.55f, 1.0f), "Activity Monitor — Kernel & Sandbox Telemetry");
    ImGui::Separator();

    const auto& tel = hal_.telemetry();
    ImGui::SetCursorPos(ImVec2(16.0f, 86.0f));
    ImGui::Text("Uptime: %.1fs  |  Battery: %.0f%%", t, tel.battery_percent);
    ImGui::SetCursorPos(ImVec2(16.0f, 108.0f));
    ImGui::Text("Installed Apps: %zu  |  Dynamic .bsapp: %zu",
                compositor_.apps().size(), plugin_loader_.loaded_apps().size());

    ImGui::SetCursorPos(ImVec2(16.0f, 136.0f));
    ImGui::PlotLines("##CpuPlot", cpu_load_history_.data(), static_cast<int>(cpu_load_history_.size()),
                     static_cast<int>(sample_cursor_), "Compositor CPU Load (%)", 0.0f, 100.0f,
                     ImVec2(width - 32.0f, 96.0f));

    ImGui::SetCursorPos(ImVec2(16.0f, 244.0f));
    ImGui::TextDisabled("SANDBOX CONTAINERS (%s)", sandbox_root_.filename().string().c_str());
    ImGui::BeginChild("##SandboxContainers", ImVec2(width - 32.0f, height - 294.0f), true);
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(sandbox_root_, ec)) {
        if (entry.is_directory(ec)) {
            ImGui::BulletText("%s", entry.path().filename().string().c_str());
        }
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
