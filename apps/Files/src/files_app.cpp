// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/files_app.hpp"
#include <algorithm>
#include <system_error>
#include <vector>

namespace bsios_apps {

FilesApp::FilesApp() {
    open_directory(std::filesystem::current_path());
}

void FilesApp::open_directory(const std::filesystem::path& dir) {
    auto table = std::make_shared<uikitclean::TableView>(dir.filename().empty() ? dir.string() : dir.filename().string());
    std::vector<uikitclean::TableRow> rows;

    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        uikitclean::TableRow row;
        row.primary_text = entry.path().filename().string();
        row.is_directory = entry.is_directory(ec);
        if (row.is_directory) {
            row.secondary_text = "Folder";
            std::filesystem::path next_path = entry.path();
            row.on_select = [this, next_path]() {
                open_directory(next_path);
            };
        } else {
            auto sz = entry.file_size(ec);
            row.secondary_text = ec ? "" : (std::to_string(sz) + " B");
        }
        rows.push_back(std::move(row));
    }

    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        if (a.is_directory != b.is_directory) return a.is_directory > b.is_directory;
        return a.primary_text < b.primary_text;
    });

    table->set_rows(std::move(rows));
    nav_.push(std::move(table));
}

void FilesApp::render(float width, float height) {
    nav_.render(width, height);
}

} // namespace bsios_apps
