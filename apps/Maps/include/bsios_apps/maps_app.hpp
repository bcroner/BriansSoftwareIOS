// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "http_fetch.hpp"
#include "uikitclean/app.hpp"
#include "uikitclean/widgets.hpp"
#include <filesystem>
#include <map>
#include <string>
#include <tuple>

namespace bsios_apps {

// OpenStreetMap slippy map. Tiles are cached on disk; only what is on screen is
// ever requested, one at a time, per the OSM tile usage policy.
class MapsApp final : public uikitclean::App {
public:
    MapsApp(std::filesystem::path container_dir, const bsios::HardwareHAL& hal);

    void set_coordinates(double lat, double lon, int zoom);
    double latitude() const;
    double longitude() const;
    int zoom() const noexcept { return zoom_; }
    std::string tile_url() const; // tile under the centre pin
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    using Key = std::tuple<int, int, int>; // z, x, y
    struct Tile {
        uikitclean::Texture texture;
        bool loaded = false;
        double retry_at = 0.0;
        uint64_t last_used = 0;
    };
    std::filesystem::path tile_path(const Key& k) const;
    bool load_cached(const Key& k, Tile& t);

    std::filesystem::path cache_dir_;
    const bsios::HardwareHAL& hal_;
    double x_ = 0.0, y_ = 0.0; // Web Mercator position, 0..1 across the world
    int zoom_ = 13;
    std::string place_ = "Anaheim, CA", status_;
    std::map<Key, Tile> tiles_;
    bsnet::HttpFetch fetch_;
    Key fetching_{};
    double clock_ = 0.0;
    uint64_t frame_ = 0;
};

} // namespace bsios_apps
