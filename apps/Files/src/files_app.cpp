// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/files_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cstdio>

namespace bsios_apps {

namespace {
std::string human_size(uintmax_t n) {
    char buf[32];
    if (n < 1024) std::snprintf(buf, sizeof(buf), "%u B", static_cast<unsigned>(n));
    else if (n < 1024 * 1024) std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(n) / 1024.0);
    else std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(n) / (1024.0 * 1024.0));
    return buf;
}
} // namespace

FilesApp::FilesApp(std::filesystem::path root) {
    std::error_code ec;
    root_ = std::filesystem::weakly_canonical(root, ec);
    if (ec) root_ = std::move(root);
    current_ = root_;
}

bool FilesApp::inside_root(const std::filesystem::path& p) const {
    std::error_code ec;
    auto rel = std::filesystem::weakly_canonical(p, ec).lexically_relative(root_);
    return !ec && !rel.empty() && *rel.begin() != "..";
}

void FilesApp::open_directory(const std::filesystem::path& dir) {
    if (!inside_root(dir)) return;
    current_ = dir;
    list();
}

void FilesApp::on_show() {
    std::error_code ec;
    if (!std::filesystem::is_directory(current_, ec)) current_ = root_;
    list();
}

void FilesApp::list() {
    std::vector<uikitclean::TableRow> rows;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(current_, ec)) {
        std::error_code ec2;
        uikitclean::TableRow row;
        std::filesystem::path path = entry.path();
        row.primary_text = path.filename().string();
        row.is_directory = entry.is_directory(ec2);
        if (row.is_directory) {
            row.secondary_text = ">";
            row.on_select = [this, path] { open_directory(path); };
        } else {
            auto size = entry.file_size(ec2);
            if (!ec2) row.secondary_text = human_size(size);
            row.on_select = [this, path] { preview(path); };
        }
        rows.push_back(std::move(row));
    }
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        if (a.is_directory != b.is_directory) return a.is_directory;
        return a.primary_text < b.primary_text;
    });
    table_.set_rows(std::move(rows));
}

void FilesApp::preview(const std::filesystem::path& file) {
    if (!inside_root(file)) return;
    file_ = file;
    confirm_delete_ = false;
    text_ = foundationclean::read_file(file, 64 * 1024).value_or("");
    if (text_.find('\0') != std::string::npos) text_ = "(binary file)";
    else if (text_.size() == 64 * 1024) text_ += "\n... (first 64 KB shown)";
}

void FilesApp::render(float width, float height) {
    if (!file_.empty()) {
        uikitclean::title_bar(file_.filename().string().c_str(), 0xFF64B5FF);
        if (uikitclean::title_button("Done", width)) {
            file_.clear();
            list();
            return;
        }
        ImGui::BeginChild("##FileText", ImVec2(width - 28.0f, height - uikitclean::kContentY - 84.0f), ImGuiChildFlags_Borders);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text_.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        ImGui::SetCursorPos(ImVec2(14.0f, height - 74.0f));
        if (ImGui::Button(confirm_delete_ ? "Tap again to delete" : "Delete", ImVec2(170.0f, 34.0f))) {
            if (confirm_delete_) {
                std::error_code ec;
                std::filesystem::remove(file_, ec);
                file_.clear();
                list();
            }
            confirm_delete_ = !confirm_delete_;
        }
        return;
    }
    bool at_root = current_ == root_;
    uikitclean::title_bar(at_root ? "Files" : current_.filename().string().c_str(), 0xFF64B5FF);
    if (!at_root && uikitclean::title_button("Back", width)) {
        open_directory(current_.parent_path());
        return;
    }
    if (table_.rows().empty()) ImGui::TextDisabled("Empty folder");
    else table_.render(width, height);
}

} // namespace bsios_apps
