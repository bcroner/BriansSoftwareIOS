// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class NotesApp final : public uikitclean::App {
public:
    explicit NotesApp(std::filesystem::path container_dir);

    void refresh_notes();
    // Returns the file name used, or "" when the title is unusable or the
    // write failed.
    std::string create_note(const std::string& title, const std::string& body);
    bool open_note(const std::string& file_name);
    const std::vector<std::string>& notes() const noexcept { return note_files_; }
    const std::string& body() const noexcept { return body_; }
    void on_show() override { refresh_notes(); }
    void render(float width, float height) override;

private:
    void new_note();

    std::filesystem::path docs_dir_;
    std::vector<std::string> note_files_;
    std::string open_file_; // on-disk name of the note being edited, if any
    std::string title_, body_, status_;
    bool confirm_delete_ = false;
};

} // namespace bsios_apps
