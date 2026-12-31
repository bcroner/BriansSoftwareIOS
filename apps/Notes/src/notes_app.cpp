// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/notes_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>

namespace bsios_apps {

NotesApp::NotesApp(std::filesystem::path container_dir) : docs_dir_(std::move(container_dir) / "Documents") {
    refresh_notes();
    if (note_files_.empty()) {
        create_note("Welcome.txt", "Welcome to BriansSoftwareiOS Notes!\nNotes are plain text files in this app's Documents folder.");
    }
    open_note(note_files_.empty() ? "" : note_files_.front());
}

void NotesApp::refresh_notes() {
    note_files_.clear();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(docs_dir_, ec)) {
        std::error_code ec2;
        std::string name = entry.path().filename().string();
        if (entry.is_regular_file(ec2) && !name.ends_with(".tmp~")) note_files_.push_back(name);
    }
    std::sort(note_files_.begin(), note_files_.end());
}

std::string NotesApp::create_note(const std::string& title, const std::string& body) {
    std::string name = foundationclean::safe_file_name(title);
    if (name.empty()) return "";
    if (name.find('.') == std::string::npos) name += ".txt";
    if (!foundationclean::write_file_atomic(docs_dir_ / name, body)) return "";
    refresh_notes();
    return name;
}

bool NotesApp::open_note(const std::string& file_name) {
    if (std::find(note_files_.begin(), note_files_.end(), file_name) == note_files_.end()) return false;
    auto text = foundationclean::read_file(docs_dir_ / file_name);
    if (!text) return false;
    open_file_ = title_ = file_name;
    body_ = std::move(*text);
    status_.clear();
    confirm_delete_ = false;
    return true;
}

void NotesApp::new_note() {
    open_file_.clear();
    body_.clear();
    status_.clear();
    confirm_delete_ = false;
    for (int n = 1;; ++n) {
        title_ = "Note " + std::to_string(n) + ".txt";
        if (std::find(note_files_.begin(), note_files_.end(), title_) == note_files_.end()) break;
    }
}

void NotesApp::render(float width, float height) {
    uikitclean::title_bar(("Notes (" + std::to_string(note_files_.size()) + ")").c_str(), 0xFFFFD60A);
    if (uikitclean::title_button("New", width)) new_note();

    ImGui::BeginChild("##NotesList", ImVec2(width - 28.0f, std::min(130.0f, height * 0.2f)), ImGuiChildFlags_Borders);
    std::string pick;
    for (const auto& f : note_files_) {
        if (ImGui::Selectable(f.c_str(), f == open_file_)) pick = f;
    }
    ImGui::EndChild();
    if (!pick.empty()) open_note(pick);

    ImGui::SetCursorPosX(14.0f);
    ImGui::SetNextItemWidth(width - 28.0f);
    uikitclean::input_text("##NoteTitle", title_, "Title");
    ImGui::SetCursorPosX(14.0f);
    uikitclean::input_multiline("##NoteBody", body_, width - 28.0f, std::max(60.0f, height - ImGui::GetCursorPosY() - 92.0f));

    ImGui::SetCursorPos(ImVec2(14.0f, height - 84.0f));
    if (ImGui::Button("Save", ImVec2(100.0f, 34.0f))) {
        std::string target = foundationclean::safe_file_name(title_);
        if (!target.empty() && target.find('.') == std::string::npos) target += ".txt";
        std::error_code ec;
        if (target != open_file_ && std::filesystem::exists(docs_dir_ / target, ec) && !target.empty()) {
            status_ = "Another note already has that name.";
        } else if (std::string saved = create_note(title_, body_); saved.empty()) {
            status_ = "Not saved. Check the title.";
        } else {
            if (!open_file_.empty() && open_file_ != saved) { // renamed
                std::filesystem::remove(docs_dir_ / open_file_, ec);
                refresh_notes();
            }
            open_file_ = title_ = saved;
            status_ = "Saved";
        }
    }
    if (!open_file_.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(confirm_delete_ ? "Really delete" : "Delete", ImVec2(110.0f, 34.0f))) {
            if (confirm_delete_) {
                std::error_code ec;
                std::filesystem::remove(docs_dir_ / open_file_, ec);
                refresh_notes();
                new_note();
            } else {
                confirm_delete_ = true;
            }
        }
    }
    ImGui::SetCursorPos(ImVec2(14.0f, height - 46.0f));
    ImGui::TextDisabled("%s", status_.c_str());
}

} // namespace bsios_apps
