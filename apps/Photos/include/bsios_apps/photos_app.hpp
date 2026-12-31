// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/app.hpp"
#include "uikitclean/widgets.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class PhotosApp final : public uikitclean::App {
public:
    explicit PhotosApp(std::filesystem::path container_dir);

    void refresh_library();
    size_t photo_count() const noexcept { return library_.size(); }
    void on_show() override { refresh_library(); }
    void render(float width, float height) override;

private:
    struct Photo {
        std::filesystem::path path;
        uikitclean::Texture thumb; // decoded when first scrolled into view
        bool tried = false;
    };
    void open(int index);

    std::filesystem::path docs_dir_;
    std::vector<Photo> library_;
    int selected_idx_ = -1;
    bool confirm_delete_ = false;
    uikitclean::Texture full_;
};

} // namespace bsios_apps
