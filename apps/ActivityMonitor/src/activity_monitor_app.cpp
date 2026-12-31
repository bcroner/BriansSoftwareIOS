// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/activity_monitor_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sys/resource.h>
#include <unistd.h>

namespace bsios_apps {

namespace {

double process_cpu_seconds() {
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
    auto sec = [](const timeval& t) { return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_usec) * 1e-6; };
    return sec(u.ru_utime) + sec(u.ru_stime);
}

float process_memory_mb() {
#if defined(__linux__)
    std::ifstream statm("/proc/self/statm");
    double total = 0, resident = 0;
    if (statm >> total >> resident) return static_cast<float>(resident * static_cast<double>(sysconf(_SC_PAGESIZE)) / 1048576.0);
#endif
    rusage u{};
    getrusage(RUSAGE_SELF, &u);
#if defined(__APPLE__)
    return static_cast<float>(static_cast<double>(u.ru_maxrss) / 1048576.0); // bytes
#else
    return static_cast<float>(static_cast<double>(u.ru_maxrss) / 1024.0); // KiB
#endif
}

} // namespace

ActivityMonitorApp::ActivityMonitorApp(bsios::HardwareHAL& hal, bsios::TouchCompositor& compositor,
                                       foundationclean::DynamicBsAppLoader& plugin_loader, std::filesystem::path sandbox_root)
    : hal_(hal), compositor_(compositor), plugin_loader_(plugin_loader), sandbox_root_(std::move(sandbox_root)), last_cpu_sec_(process_cpu_seconds()) {}

void ActivityMonitorApp::update(double dt) {
    since_sample_ += dt;
    if (since_sample_ < 1.0) return;
    double cpu = process_cpu_seconds();
    cpu_history_[cursor_] = static_cast<float>((cpu - last_cpu_sec_) / since_sample_ * 100.0);
    cursor_ = (cursor_ + 1) % cpu_history_.size();
    last_cpu_sec_ = cpu;
    since_sample_ = 0.0;
    memory_mb_ = process_memory_mb();
}

void ActivityMonitorApp::measure_containers() {
    containers_.clear();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(sandbox_root_, ec)) {
        std::error_code ec2;
        if (!entry.is_directory(ec2)) continue;
        uintmax_t bytes = 0;
        for (const auto& f : std::filesystem::recursive_directory_iterator(entry.path(), ec2)) {
            std::error_code ec3;
            if (f.is_regular_file(ec3)) {
                auto n = f.file_size(ec3);
                if (!ec3) bytes += n;
            }
        }
        containers_.push_back({entry.path().filename().string(), bytes});
    }
    std::sort(containers_.begin(), containers_.end(), [](const auto& a, const auto& b) { return a.bytes > b.bytes; });
}

void ActivityMonitorApp::render(float width, float height) {
    uikitclean::title_bar("Activity", 0xFF30D158);
    auto up = hal_.uptime_ms() / 1000;
    float now = cpu_history_[(cursor_ + cpu_history_.size() - 1) % cpu_history_.size()];
    ImGui::Text("Up %02u:%02u:%02u    CPU %.0f%%    Memory %.0f MB", static_cast<unsigned>(up / 3600), static_cast<unsigned>(up / 60 % 60), static_cast<unsigned>(up % 60), now, memory_mb_);
    ImGui::SetCursorPosX(14.0f);
    ImGui::Text("%zu apps, %zu plugins, %zu open", compositor_.apps().size(), plugin_loader_.loaded_apps().size(), compositor_.recent_apps().size());
    ImGui::SetCursorPosX(14.0f);
    float peak = *std::max_element(cpu_history_.begin(), cpu_history_.end());
    ImGui::PlotLines("##Cpu", cpu_history_.data(), static_cast<int>(cpu_history_.size()), static_cast<int>(cursor_), "CPU %, last minute", 0.0f, std::max(25.0f, peak * 1.2f), ImVec2(width - 28.0f, 110.0f));

    ImGui::SetCursorPosX(14.0f);
    ImGui::TextDisabled("App storage");
    ImGui::SetCursorPosX(14.0f);
    ImGui::BeginChild("##Containers", ImVec2(width - 28.0f, height - ImGui::GetCursorPosY() - 36.0f), ImGuiChildFlags_Borders);
    for (const auto& c : containers_) {
        const auto* app = compositor_.find_app(c.id);
        ImGui::TextUnformatted(app ? app->display_name.c_str() : c.id.c_str());
        ImGui::SameLine(width - 130.0f);
        ImGui::TextDisabled("%.1f KB", static_cast<double>(c.bytes) / 1024.0);
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
