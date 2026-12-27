// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include <filesystem>
#include <string>

namespace bsios_apps {

class CameraApp {
public:
    CameraApp(std::filesystem::path photos_container, foundationclean::PortBus& ipc_bus);
    std::string capture_snapshot();
    void render(float width, float height);

private:
    std::filesystem::path photos_docs_;
    foundationclean::PortBus& ipc_bus_;
    float exposure_ = 1.0f;
    int filter_mode_ = 0;
    int capture_count_ = 0;
    std::string last_saved_file_;
};

} // namespace bsios_apps
