// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/plugin_loader.hpp"
#include <filesystem>
#include <vector>

namespace bsios {

// Runs the full UI off-screen in a throwaway sandbox: unlocks, opens every app
// and overlay, and checks that each one draws. Writes PNGs to `out_dir` unless
// it is empty. Returns false, with the reason on stderr, if a check fails.
bool run_screen_tour(const std::filesystem::path& applications_dir,
                     const std::vector<const foundationclean::BsAppDescriptor*>& builtin_plugins,
                     const std::filesystem::path& out_dir);

} // namespace bsios
