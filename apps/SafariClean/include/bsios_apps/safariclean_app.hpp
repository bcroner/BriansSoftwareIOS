// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class SafariCleanApp {
public:
    explicit SafariCleanApp(std::filesystem::path container_dir);
    void navigate(const std::string& url);
    void add_bookmark(const std::string& url);
    void render(float width, float height);

private:
    foundationclean::UserDefaultsClean prefs_;
    std::vector<std::string> bookmarks_;
    char url_buf_[512]{};
    std::string page_preview_;
};

} // namespace bsios_apps
