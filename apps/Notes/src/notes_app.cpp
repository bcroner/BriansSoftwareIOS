// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/notes_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>

namespace bsios_apps {

NotesApp::NotesApp(std::filesystem::path container_dir)
    : docs_dir_(std::move(container_dir) / "Documents") {
    std::error_code ec;
    std::filesystem::create_directories(docs_dir_, ec);
    refresh_notes();
    if (note_files_.empty()) {
        create_note("Welcome.txt", "Welcome to BriansSoftwareIOS Notes!\nStored inside your sandboxed Documents container.");
    }
}

void NotesApp::refresh_notes() {
    note_files_.clear();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        if (entry.is_regular_file(ec)) {
            note_files_.push_back(entry.path().filename().string());
        }
    }
    std::sort(note_files_.begin(), note_files_.end());
}

void NotesApp::create_note(const std::string& title, const std::string& body) {
    if (title.empty()) return;
    std::string filename = title;
    if (filename.find('.') == std::string::npos) {
        filename += ".txt";
    }
    std::ofstream ofs(docs_dir_ / filename, std::ios::trunc);
    if (ofs.is_open()) {
        ofs << body;
        ofs.close();
    }
    refresh_notes();
}

void NotesApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.84f, 0.04f, 1.0f), "Notes (%zu)", note_files_.size());
    ImGui::SameLine(width - 96.0f);
    if (ImGui::SmallButton("+ New Note")) {
        selected_index_ = -1;
        std::snprintf(title_buf_, std::size(title_buf_), "Note_%zu.txt", note_files_.size() + 1);
        body_buf_[0] = '\0';
    }
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(12.0f, 84.0f));
    ImGui::BeginChild("##NotesList", ImVec2(width - 24.0f, 120.0f), true);
    for (int i = 0; i < static_cast<int>(note_files_.size()); ++i) {
        bool is_sel = (i == selected_index_);
        if (ImGui::Selectable(note_files_[i].c_str(), is_sel)) {
            selected_index_ = i;
            std::snprintf(title_buf_, std::size(title_buf_), "%s", note_files_[i].c_str());
            std::ifstream ifs(docs_dir_ / note_files_[i]);
            std::stringstream ss;
            ss << ifs.rdbuf();
            std::snprintf(body_buf_, std::size(body_buf_), "%s", ss.str().c_str());
        }
    }
    ImGui::EndChild();

    ImGui::SetCursorPos(ImVec2(12.0f, 212.0f));
    ImGui::PushItemWidth(width - 24.0f);
    ImGui::InputText("##NoteTitle", title_buf_, std::size(title_buf_));
    ImGui::InputTextMultiline("##NoteBody", body_buf_, std::size(body_buf_), ImVec2(width - 24.0f, height - 315.0f));
    ImGui::PopItemWidth();

    ImGui::SetCursorPos(ImVec2(12.0f, height - 68.0f));
    if (ImGui::Button("Save to Sandbox", ImVec2(width - 24.0f, 32.0f))) {
        create_note(title_buf_, body_buf_);
    }
}

} // namespace bsios_apps
