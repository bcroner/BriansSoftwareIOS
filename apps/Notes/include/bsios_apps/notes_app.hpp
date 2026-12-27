// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class NotesApp {
public:
    explicit NotesApp(std::filesystem::path container_dir);
    void refresh_notes();
    void create_note(const std::string& title, const std::string& body);
    void render(float width, float height);

private:
    std::filesystem::path docs_dir_;
    std::vector<std::string> note_files_;
    int selected_index_ = -1;
    char title_buf_[128]{};
    char body_buf_[4096]{};
};

} // namespace bsios_apps
