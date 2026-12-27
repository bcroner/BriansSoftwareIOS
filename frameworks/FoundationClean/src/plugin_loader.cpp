// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/plugin_loader.hpp"
#include <cstdio>
#include <dlfcn.h>

namespace foundationclean {

LoadedBsApp::LoadedBsApp(std::filesystem::path bundle_dir, void* dl_handle, const BsAppDescriptor* desc)
    : bundle_dir_(std::move(bundle_dir)), dl_handle_(dl_handle), desc_(desc) {}

LoadedBsApp::~LoadedBsApp() {
    if (dl_handle_) {
        dlclose(dl_handle_);
        dl_handle_ = nullptr;
    }
}

DynamicBsAppLoader::DynamicBsAppLoader(SandboxedBundleLoader& sandbox_loader)
    : sandbox_loader_(sandbox_loader) {}

size_t DynamicBsAppLoader::scan_and_load(const std::filesystem::path& applications_dir) {
    std::error_code ec;
    if (!std::filesystem::exists(applications_dir, ec)) {
        return 0;
    }

#if defined(__APPLE__)
    const char* dylib_ext = ".dylib";
#else
    const char* dylib_ext = ".so";
#endif

    size_t newly_loaded = 0;
    for (const auto& entry : std::filesystem::directory_iterator(applications_dir, ec)) {
        if (!entry.is_directory(ec)) continue;
        if (entry.path().extension() != ".bsapp") continue;

        std::filesystem::path binary_path;
        for (const auto& file : std::filesystem::directory_iterator(entry.path(), ec)) {
            if (file.is_regular_file(ec) && file.path().extension() == dylib_ext) {
                binary_path = file.path();
                break;
            }
        }
        if (binary_path.empty()) continue;

        void* handle = dlopen(binary_path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle) {
            std::fprintf(stderr, "[DynamicBsAppLoader] dlopen failed for %s: %s\n",
                         binary_path.c_str(), dlerror());
            continue;
        }

        auto entry_fn = reinterpret_cast<BsAppEntryFn>(dlsym(handle, "bsios_plugin_entry"));
        if (!entry_fn) {
            std::fprintf(stderr, "[DynamicBsAppLoader] Missing bsios_plugin_entry in %s\n",
                         binary_path.c_str());
            dlclose(handle);
            continue;
        }

        const BsAppDescriptor* desc = entry_fn();
        if (!desc || desc->abi_version != 1 || !desc->bundle_id || !desc->display_name) {
            dlclose(handle);
            continue;
        }

        if (find_by_bundle_id(desc->bundle_id) != nullptr) {
            dlclose(handle);
            continue;
        }

        sandbox_loader_.container_for(desc->bundle_id);
        plugins_.push_back(std::make_unique<LoadedBsApp>(entry.path(), handle, desc));
        ++newly_loaded;
    }

    return newly_loaded;
}

LoadedBsApp* DynamicBsAppLoader::find_by_bundle_id(const std::string& bundle_id) const noexcept {
    for (const auto& p : plugins_) {
        if (p->descriptor() && bundle_id == p->descriptor()->bundle_id) {
            return p.get();
        }
    }
    return nullptr;
}

} // namespace foundationclean
