// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>

namespace bsios_apps {

class MapsApp {
public:
    explicit MapsApp(std::filesystem::path container_dir);
    void set_coordinates(double lat, double lon, int zoom);
    std::string tile_url() const;
    void render(float width, float height);

private:
    std::filesystem::path docs_dir_;
    double lat_ = 33.8366;
    double lon_ = -117.9143;
    int zoom_ = 13;
    std::string location_label_ = "Anaheim, CA";
    std::string status_msg_;
};

} // namespace bsios_apps
