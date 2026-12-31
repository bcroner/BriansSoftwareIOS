// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/app.hpp"
#include "uikitclean/uikitclean.hpp"
#include <filesystem>
#include <string>

namespace bsios_apps {

// Browses `root` and never leaves it.
class FilesApp final : public uikitclean::App {
public:
    explicit FilesApp(std::filesystem::path root);

    void open_directory(const std::filesystem::path& dir);
    const std::filesystem::path& current() const noexcept { return current_; }
    void on_show() override;
    void render(float width, float height) override;

private:
    void list();
    void preview(const std::filesystem::path& file);
    bool inside_root(const std::filesystem::path& p) const;

    std::filesystem::path root_, current_, file_;
    uikitclean::TableView table_;
    std::string text_;
    bool confirm_delete_ = false;
};

} // namespace bsios_apps
