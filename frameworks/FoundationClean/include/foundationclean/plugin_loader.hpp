// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace foundationclean {

struct BsAppHostContext {
    const char* bundle_id;
    const char* container_path;
    float viewport_width;
    float viewport_height;
    void* imgui_context;
};

struct BsAppDescriptor {
    uint32_t abi_version;
    const char* bundle_id;
    const char* display_name;
    uint32_t accent_rgba;
    bool in_dock;
    void (*on_launch)(const BsAppHostContext* ctx);
    void (*on_render)(const BsAppHostContext* ctx);
    void (*on_terminate)(const BsAppHostContext* ctx);
};

using BsAppEntryFn = const BsAppDescriptor* (*)();

class LoadedBsApp {
public:
    LoadedBsApp(std::filesystem::path bundle_dir, void* dl_handle, const BsAppDescriptor* desc);
    ~LoadedBsApp();

    LoadedBsApp(const LoadedBsApp&) = delete;
    LoadedBsApp& operator=(const LoadedBsApp&) = delete;

    const BsAppDescriptor* descriptor() const noexcept { return desc_; }
    const std::filesystem::path& bundle_dir() const noexcept { return bundle_dir_; }

private:
    std::filesystem::path bundle_dir_;
    void* dl_handle_ = nullptr;
    const BsAppDescriptor* desc_ = nullptr;
};

class DynamicBsAppLoader {
public:
    explicit DynamicBsAppLoader(SandboxedBundleLoader& sandbox_loader);

    size_t scan_and_load(const std::filesystem::path& applications_dir);
    LoadedBsApp* find_by_bundle_id(const std::string& bundle_id) const noexcept;
    const std::vector<std::unique_ptr<LoadedBsApp>>& loaded_apps() const noexcept { return plugins_; }

private:
    SandboxedBundleLoader& sandbox_loader_;
    std::vector<std::unique_ptr<LoadedBsApp>> plugins_;
};

} // namespace foundationclean
