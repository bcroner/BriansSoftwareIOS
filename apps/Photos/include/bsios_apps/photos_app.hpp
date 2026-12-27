// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

struct PpmPreview {
    std::string filename;
    int width = 0;
    int height = 0;
    std::vector<uint32_t> rgba_pixels;
};

class PhotosApp {
public:
    explicit PhotosApp(std::filesystem::path container_dir);
    void refresh_library();
    size_t photo_count() const noexcept { return library_.size(); }
    void render(float width, float height);

private:
    std::filesystem::path docs_dir_;
    std::vector<PpmPreview> library_;
    int selected_idx_ = -1;
};

} // namespace bsios_apps
