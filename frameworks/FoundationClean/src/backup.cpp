// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/backup.hpp"

#include <algorithm>
#include <ctime>

namespace foundationclean {

namespace fs = std::filesystem;

namespace {
const std::string kPrefix = "bsios_backup_";

fs::path sibling(const fs::path& p, const char* suffix) {
    fs::path out = p;
    out += suffix;
    return out;
}
} // namespace

std::vector<std::string> list_backups(const fs::path& backups_dir) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(backups_dir, ec)) {
        std::error_code ec2;
        std::string name = e.path().filename().string();
        if (e.is_directory(ec2) && name.starts_with(kPrefix) && !name.ends_with(".partial")) out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string create_backup(const fs::path& sandbox_root, const fs::path& backups_dir) {
    std::error_code ec;
    fs::create_directories(backups_dir, ec);
    const std::string base = kPrefix + std::to_string(static_cast<long long>(std::time(nullptr)));
    std::string name = base;
    for (int n = 2; fs::exists(backups_dir / name, ec); ++n) name = base + "_" + std::to_string(n);
    fs::path partial = backups_dir / (name + ".partial");
    fs::remove_all(partial, ec);
    fs::copy(sandbox_root, partial, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
    if (!ec) fs::rename(partial, backups_dir / name, ec);
    if (!ec) return name;
    std::error_code ignored;
    fs::remove_all(partial, ignored);
    return "";
}

bool restore_backup(const fs::path& sandbox_root, const fs::path& backups_dir, const std::string& name) {
    auto all = list_backups(backups_dir);
    if (std::find(all.begin(), all.end(), name) == all.end()) return false;
    std::error_code ec, ignored;
    fs::path fresh = sibling(sandbox_root, ".restoring"), old = sibling(sandbox_root, ".previous");
    fs::remove_all(fresh, ignored);
    fs::remove_all(old, ignored);
    fs::copy(backups_dir / name, fresh, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
    if (ec) {
        fs::remove_all(fresh, ignored);
        return false;
    }
    fs::rename(sandbox_root, old, ec);
    if (ec) {
        fs::remove_all(fresh, ignored);
        return false;
    }
    fs::rename(fresh, sandbox_root, ec);
    if (ec) {
        fs::rename(old, sandbox_root, ignored);
        return false;
    }
    fs::remove_all(old, ignored);
    return true;
}

} // namespace foundationclean
