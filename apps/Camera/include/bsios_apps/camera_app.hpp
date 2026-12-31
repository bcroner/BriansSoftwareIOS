// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include "mediaclean/image.hpp"
#include "uikitclean/app.hpp"
#include "uikitclean/widgets.hpp"
#include <filesystem>
#include <string>

namespace bsios_apps {

// There is no camera driver yet, so the "sensor" is a synthetic test scene.
class CameraApp final : public uikitclean::App {
public:
    CameraApp(std::filesystem::path photos_container, foundationclean::PortBus& ipc_bus);

    // Returns the new file's name, or "" if it could not be written.
    std::string capture_snapshot();
    void update(double dt_seconds) override { phase_ += static_cast<float>(dt_seconds) * 0.2f; }
    void render(float width, float height) override;

private:
    mediaclean::Image render_scene(int w, int h) const;

    std::filesystem::path photos_docs_;
    foundationclean::PortBus& ipc_bus_;
    float exposure_ = 1.0f;
    int filter_mode_ = 0;
    float phase_ = 0.0f;
    std::string status_;
    uikitclean::Texture viewfinder_;
};

} // namespace bsios_apps
