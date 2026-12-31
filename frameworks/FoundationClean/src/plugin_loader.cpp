// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include <algorithm>
#include <cstdio>
#include <dlfcn.h>

namespace foundationclean {

LoadedBsApp::LoadedBsApp(std::filesystem::path bundle_dir, void* dl_handle, const BsAppDescriptor* desc, AppBundleManifest manifest)
    : bundle_dir_(std::move(bundle_dir)), dl_handle_(dl_handle), desc_(desc), manifest_(std::move(manifest)) {}

LoadedBsApp::~LoadedBsApp() {
    if (dl_handle_) dlclose(dl_handle_);
}

void LoadedBsApp::launch(const BsAppHostContext& ctx) {
    if (running_) return;
    running_ = true;
    if (desc_->on_launch) desc_->on_launch(&ctx);
}

void LoadedBsApp::terminate(const BsAppHostContext& ctx) {
    if (!running_) return;
    running_ = false;
    if (desc_->on_terminate) desc_->on_terminate(&ctx);
}

DynamicBsAppLoader::DynamicBsAppLoader(SandboxedBundleLoader& sandbox_loader)
    : sandbox_loader_(sandbox_loader) {}

bool DynamicBsAppLoader::descriptor_ok(const BsAppDescriptor* desc, std::string& why) const {
    if (!desc) why = "bsios_plugin_entry returned null";
    else if (desc->abi_version < 1 || desc->abi_version > kMaxPluginAbi) why = "unsupported ABI version " + std::to_string(desc->abi_version);
    else if (!desc->bundle_id || !is_valid_bundle_id(desc->bundle_id)) why = "invalid bundle id";
    else if (!desc->display_name || !*desc->display_name) why = "missing display name";
    else return true;
    return false;
}

bool DynamicBsAppLoader::register_builtin(const BsAppDescriptor* desc) {
    std::string why;
    if (!descriptor_ok(desc, why) || find_by_bundle_id(desc->bundle_id)) return false;
    AppBundleManifest m;
    m.bundle_id = desc->bundle_id;
    m.display_name = desc->display_name;
    m.version = "built-in";
    sandbox_loader_.container_for(desc->bundle_id);
    plugins_.push_back(std::make_unique<LoadedBsApp>(std::filesystem::path{}, nullptr, desc, std::move(m)));
    return true;
}

size_t DynamicBsAppLoader::scan_and_load(const std::filesystem::path& applications_dir) {
    errors_.clear();
    std::error_code ec;
#if defined(__APPLE__)
    const char* dylib_ext = ".dylib";
#else
    const char* dylib_ext = ".so";
#endif

    std::vector<std::filesystem::path> bundles;
    for (const auto& entry : std::filesystem::directory_iterator(applications_dir, ec)) {
        std::error_code ec2;
        if (entry.is_directory(ec2) && entry.path().extension() == ".bsapp") bundles.push_back(entry.path());
    }
    std::sort(bundles.begin(), bundles.end());

    size_t newly_loaded = 0;
    for (const auto& bundle : bundles) {
        bool already = std::any_of(plugins_.begin(), plugins_.end(), [&](const auto& p) { return p->bundle_dir() == bundle; });
        if (already) continue;

        auto refuse = [&](const std::string& why) {
            errors_.push_back(bundle.filename().string() + ": " + why);
            std::fprintf(stderr, "[DynamicBsAppLoader] %s\n", errors_.back().c_str());
        };

        std::vector<std::filesystem::path> binaries;
        for (const auto& file : std::filesystem::directory_iterator(bundle, ec)) {
            std::error_code ec2;
            if (file.is_regular_file(ec2) && file.path().extension() == dylib_ext) binaries.push_back(file.path());
        }
        if (binaries.empty()) {
            refuse(std::string("not built (no ") + dylib_ext + " file)");
            continue;
        }
        std::sort(binaries.begin(), binaries.end());

        auto manifest = sandbox_loader_.load_manifest(bundle);
        if (std::filesystem::exists(bundle / "Manifest.json", ec) && !manifest) {
            refuse("Manifest.json is not valid");
            continue;
        }

        void* handle = dlopen(binaries.front().c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle) {
            const char* err = dlerror();
            refuse(err ? err : "dlopen failed");
            continue;
        }
        auto entry_fn = reinterpret_cast<BsAppEntryFn>(dlsym(handle, "bsios_plugin_entry"));
        const BsAppDescriptor* desc = entry_fn ? entry_fn() : nullptr;
        std::string why;
        if (!entry_fn) why = "missing symbol bsios_plugin_entry";
        else if (!descriptor_ok(desc, why)) {}
        else if (manifest && manifest->bundle_id != desc->bundle_id) why = "Manifest.json bundle_id does not match the binary";
        else if (find_by_bundle_id(desc->bundle_id)) why = std::string("bundle id already in use: ") + desc->bundle_id;
        if (!why.empty()) {
            refuse(why);
            dlclose(handle);
            continue;
        }
        if (!manifest) {
            manifest.emplace();
            manifest->bundle_id = desc->bundle_id;
            manifest->display_name = desc->display_name;
            manifest->version = "1.0.0";
        }

        sandbox_loader_.container_for(desc->bundle_id);
        plugins_.push_back(std::make_unique<LoadedBsApp>(bundle, handle, desc, std::move(*manifest)));
        ++newly_loaded;
    }
    return newly_loaded;
}

LoadedBsApp* DynamicBsAppLoader::find_by_bundle_id(const std::string& bundle_id) const noexcept {
    for (const auto& p : plugins_) {
        if (bundle_id == p->descriptor()->bundle_id) return p.get();
    }
    return nullptr;
}

} // namespace foundationclean
