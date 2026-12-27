// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/uikitclean.hpp"
#include <filesystem>
#include <memory>

namespace bsios_apps {

class FilesApp {
public:
    FilesApp();
    void open_directory(const std::filesystem::path& dir);
    void render(float width, float height);

private:
    uikitclean::NavigationController nav_;
};

} // namespace bsios_apps
