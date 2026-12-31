// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace foundationclean {

// Drawing calls for plugins that cannot use the C++ ImGui API (C, Rust, Swift).
// Only present for descriptors that declare abi_version 2.
struct BsAppUiApi {
    void (*text)(const char* utf8);
    void (*heading)(const char* utf8);
    bool (*button)(const char* label);
    bool (*checkbox)(const char* label, bool* value);
    bool (*slider)(const char* label, float* value, float min, float max);
    void (*separator)();
    void (*same_line)();
};

struct BsAppHostContext {
    const char* bundle_id;
    const char* container_path;
    float viewport_width;
    float viewport_height;
    void* imgui_context;
    const BsAppUiApi* ui; // abi_version >= 2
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

constexpr uint32_t kMaxPluginAbi = 2;

class LoadedBsApp {
public:
    LoadedBsApp(std::filesystem::path bundle_dir, void* dl_handle, const BsAppDescriptor* desc, AppBundleManifest manifest);
    ~LoadedBsApp();

    LoadedBsApp(const LoadedBsApp&) = delete;
    LoadedBsApp& operator=(const LoadedBsApp&) = delete;

    const BsAppDescriptor* descriptor() const noexcept { return desc_; }
    const std::filesystem::path& bundle_dir() const noexcept { return bundle_dir_; }
    const AppBundleManifest& manifest() const noexcept { return manifest_; }
    bool is_builtin() const noexcept { return dl_handle_ == nullptr; }

    bool running() const noexcept { return running_; }
    void launch(const BsAppHostContext& ctx);
    void terminate(const BsAppHostContext& ctx);

private:
    std::filesystem::path bundle_dir_;
    void* dl_handle_ = nullptr;
    const BsAppDescriptor* desc_ = nullptr;
    AppBundleManifest manifest_;
    bool running_ = false;
};

class DynamicBsAppLoader {
public:
    explicit DynamicBsAppLoader(SandboxedBundleLoader& sandbox_loader);

    // Loads every new .bsapp bundle; reasons for refusals land in errors().
    size_t scan_and_load(const std::filesystem::path& applications_dir);
    // Registers an app linked into the binary (used by the static ARM64 image).
    bool register_builtin(const BsAppDescriptor* desc);

    LoadedBsApp* find_by_bundle_id(const std::string& bundle_id) const noexcept;
    const std::vector<std::unique_ptr<LoadedBsApp>>& loaded_apps() const noexcept { return plugins_; }
    const std::vector<std::string>& errors() const noexcept { return errors_; }

private:
    bool descriptor_ok(const BsAppDescriptor* desc, std::string& why) const;

    SandboxedBundleLoader& sandbox_loader_;
    std::vector<std::unique_ptr<LoadedBsApp>> plugins_;
    std::vector<std::string> errors_;
};

} // namespace foundationclean
