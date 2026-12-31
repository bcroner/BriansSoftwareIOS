// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace foundationclean {

// Oldest first. Incomplete backups are never listed.
std::vector<std::string> list_backups(const std::filesystem::path& backups_dir);

// Copies the sandbox into a new directory under `backups_dir`. Returns its name,
// or "" on failure (leaving nothing behind).
std::string create_backup(const std::filesystem::path& sandbox_root, const std::filesystem::path& backups_dir);

// Replaces the sandbox with the backup, so files created since are gone too.
// On failure the current sandbox is left as it was.
bool restore_backup(const std::filesystem::path& sandbox_root, const std::filesystem::path& backups_dir, const std::string& name);

} // namespace foundationclean
