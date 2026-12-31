// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/shell.hpp"
#include "imgui.h"

namespace bsios {

// Rounded tile in the app's accent colour with an original vector glyph.
// Apps without one (plugins) get their first letter.
void draw_app_icon(ImDrawList* dl, const AppIcon& app, ImVec2 at, float size);

} // namespace bsios
