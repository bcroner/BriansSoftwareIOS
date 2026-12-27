// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace foundationclean {

struct IpcMessage {
    uint64_t message_id = 0;
    std::string sender_port;
    std::string destination_port;
    std::string topic;
    std::vector<uint8_t> payload;
};

class PortBus {
public:
    void register_port(const std::string& port_name);
    bool send(const std::string& sender, const std::string& destination, const std::string& topic, const std::vector<uint8_t>& payload);
    bool send_text(const std::string& sender, const std::string& destination, const std::string& topic, const std::string& text);
    std::optional<IpcMessage> receive(const std::string& port_name);
    size_t pending_count(const std::string& port_name) const;

private:
    mutable std::mutex mutex_;
    uint64_t next_id_ = 1;
    std::unordered_map<std::string, std::deque<IpcMessage>> queues_;
};

struct AppBundleManifest {
    std::string bundle_id;
    std::string display_name;
    std::string version;
    std::string executable_relpath;
    uint32_t accent_rgba = 0xFF007AFF;
    bool in_dock = false;
    std::vector<std::string> entitlements;
};

class SandboxedBundleLoader {
public:
    explicit SandboxedBundleLoader(std::filesystem::path sandbox_root);

    std::filesystem::path container_for(const std::string& bundle_id) const;
    std::optional<AppBundleManifest> load_manifest(const std::filesystem::path& bundle_dir) const;
    std::vector<AppBundleManifest> discover_bundles(const std::filesystem::path& applications_dir) const;

private:
    std::filesystem::path sandbox_root_;
};

class UserDefaultsClean {
public:
    explicit UserDefaultsClean(std::filesystem::path storage_file);

    void set_string(const std::string& key, const std::string& value);
    void set_bool(const std::string& key, bool value);
    void set_double(const std::string& key, double value);

    std::string get_string(const std::string& key, const std::string& fallback = "") const;
    bool get_bool(const std::string& key, bool fallback = false) const;
    double get_double(const std::string& key, double fallback = 0.0) const;

    bool save() const;
    bool load();

private:
    std::filesystem::path storage_file_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::string> entries_;
};

} // namespace foundationclean
