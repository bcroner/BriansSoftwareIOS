// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/safariclean_app.hpp"
#include "imgui.h"
#include <array>
#include <cstdio>
#include <iterator>

namespace bsios_apps {

SafariCleanApp::SafariCleanApp(std::filesystem::path container_dir)
    : prefs_(std::move(container_dir) / "Library" / "Preferences" / "safari_prefs.json") {
    std::string default_url = std::string("https://github.com") + "/bcroner/BriansSoftwareiOS";
    std::string last = prefs_.get_string("last_url", default_url);
    std::snprintf(url_buf_, std::size(url_buf_), "%s", last.c_str());

    bookmarks_.push_back(default_url);
    bookmarks_.push_back(std::string("https://gnu.org") + "/licenses/agpl-3.0.txt");
    page_preview_ = "Tap 'Go' to fetch a clean-room sandboxed preview of:\n" + std::string(url_buf_);
}

void SafariCleanApp::add_bookmark(const std::string& url) {
    if (url.empty()) return;
    bookmarks_.push_back(url);
    prefs_.set_string("bookmark_latest", url);
    prefs_.save();
}

void SafariCleanApp::navigate(const std::string& url) {
    if (url.empty()) return;
    prefs_.set_string("last_url", url);
    prefs_.save();

    std::string cmd = "curl -fsSL --max-time 4 \"" + url + "\" 2>&1 | head -c 1400";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        page_preview_ = "[SafariClean] Failed to start network worker.";
        return;
    }

    std::array<char, 256> buf{};
    std::string result;
    while (std::fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        result += buf.data();
    }
    pclose(pipe);

    page_preview_ = result.empty() ? "[SafariClean] Empty response or offline." : result;
}

void SafariCleanApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.15f, 0.65f, 1.0f, 1.0f), "SafariClean");
    ImGui::SameLine(width - 96.0f);
    if (ImGui::SmallButton("+ Bookmark")) {
        add_bookmark(url_buf_);
    }
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(12.0f, 84.0f));
    ImGui::PushItemWidth(width - 84.0f);
    bool enter = ImGui::InputText("##UrlBar", url_buf_, std::size(url_buf_), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Go", ImVec2(54.0f, 0.0f)) || enter) {
        navigate(url_buf_);
    }

    ImGui::SetCursorPos(ImVec2(12.0f, 118.0f));
    for (size_t i = 0; i < bookmarks_.size() && i < 3; ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton(bookmarks_[i].c_str())) {
            std::snprintf(url_buf_, std::size(url_buf_), "%s", bookmarks_[i].c_str());
            navigate(url_buf_);
        }
        ImGui::PopID();
    }

    ImGui::SetCursorPos(ImVec2(12.0f, 198.0f));
    ImGui::BeginChild("##WebViewport", ImVec2(width - 24.0f, height - 238.0f), true);
    ImGui::TextWrapped("%s", page_preview_.c_str());
    ImGui::EndChild();
}

} // namespace bsios_apps
