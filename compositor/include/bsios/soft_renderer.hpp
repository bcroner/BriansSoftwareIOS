// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "mediaclean/image.hpp"
#include <cstdint>

struct ImDrawData;

namespace bsios {

// CPU rasterizer for Dear ImGui draw data. It is what puts the UI on a bare
// framebuffer, and what renders screens for tests without a window system.
class SoftRenderer {
public:
    // Declares renderer capabilities on the current ImGui context.
    void attach();
    void detach();

    // Draws into `target`, sized DisplaySize * FramebufferScale. Returns false
    // (leaving `target` alone) when nothing changed since the last call.
    bool render(ImDrawData* data, mediaclean::Image& target);

private:
    uint64_t last_hash_ = 0;
};

} // namespace bsios
