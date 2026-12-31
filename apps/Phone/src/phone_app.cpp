// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/phone_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <sstream>

namespace bsios_apps {

PhoneApp::PhoneApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal)
    : log_file_(std::move(container_dir) / "Documents" / "calls.log"), hal_(hal) {
    std::istringstream in(foundationclean::read_file(log_file_).value_or(""));
    for (std::string line; std::getline(in, line);) log_.push_back(line);
}

bool PhoneApp::dial(const std::string& number) {
    bool digit = std::any_of(number.begin(), number.end(), [](unsigned char c) { return std::isdigit(c); });
    bool ok = digit && number.size() <= 32 && std::all_of(number.begin(), number.end(), [](unsigned char c) {
        return std::isdigit(c) || c == '+' || c == '*' || c == '#' || c == '-' || c == ' ' || c == '(' || c == ')';
    });
    if (!ok) {
        status_ = "Enter a phone number first.";
        return false;
    }
    hal_.trigger_haptic(2);
    std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_r(&now, &t);
    char when[32];
    std::strftime(when, sizeof(when), "%b %d %H:%M", &t);
    log_.insert(log_.begin(), number + "   " + when + "   not connected");
    if (log_.size() > 100) log_.resize(100);
    std::string out;
    for (const auto& l : log_) out += l + "\n";
    foundationclean::write_file_atomic(log_file_, out);
    status_ = "Call not placed: this device has no modem driver.";
    return true;
}

void PhoneApp::render(float width, float height) {
    uikitclean::title_bar("Phone", 0xFF34C759);
    ImGui::SetWindowFontScale(1.7f);
    float tw = ImGui::CalcTextSize(number_.c_str()).x;
    ImGui::SetCursorPos(ImVec2(std::max(14.0f, (width - tw) * 0.5f), 96.0f));
    ImGui::TextUnformatted(number_.c_str());
    ImGui::SetWindowFontScale(1.0f);

    static const char* const kKeys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"};
    const float key = 68.0f, gap = 16.0f, x0 = (width - key * 3 - gap * 2) * 0.5f, y0 = 140.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, key * 0.5f);
    for (int i = 0; i < 12; ++i) {
        ImGui::SetCursorPos(ImVec2(x0 + static_cast<float>(i % 3) * (key + gap), y0 + static_cast<float>(i / 3) * (key + 10.0f)));
        if (ImGui::Button(kKeys[i], ImVec2(key, key)) && number_.size() < 32) {
            number_ += kKeys[i];
            status_.clear();
            hal_.trigger_haptic(1);
        }
    }
    const float row = y0 + 4 * (key + 10.0f);
    ImGui::SetCursorPos(ImVec2(x0 + key + gap, row));
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(40, 170, 75, 255));
    if (ImGui::Button("Call", ImVec2(key, key))) dial(number_);
    ImGui::PopStyleColor();
    ImGui::SetCursorPos(ImVec2(x0 + 2 * (key + gap), row));
    if (ImGui::Button("Del", ImVec2(key, key)) && !number_.empty()) number_.pop_back();
    ImGui::PopStyleVar();

    ImGui::SetCursorPos(ImVec2(14.0f, row + key + 10.0f));
    ImGui::TextDisabled("%s", status_.c_str());
    ImGui::SetCursorPos(ImVec2(14.0f, row + key + 34.0f));
    ImGui::BeginChild("##Calls", ImVec2(width - 28.0f, height - row - key - 70.0f), ImGuiChildFlags_Borders);
    if (log_.empty()) ImGui::TextDisabled("No recent calls");
    for (size_t i = 0; i < log_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(log_[i].c_str())) number_ = log_[i].substr(0, log_[i].find("   "));
        ImGui::PopID();
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
