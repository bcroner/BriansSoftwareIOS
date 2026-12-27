// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/foundationclean.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>

namespace foundationclean {

namespace {

std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n\"");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n\"");
    return s.substr(b, e - b + 1);
}

std::string escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::unordered_map<std::string, std::string> parse_flat_json(const std::string& content) {
    std::unordered_map<std::string, std::string> map;
    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line)) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string k = trim(line.substr(0, colon));
        std::string v = line.substr(colon + 1);
        if (!v.empty() && v.back() == ',') v.pop_back();
        v = trim(v);
        if (!k.empty()) {
            map[k] = v;
        }
    }
    return map;
}

} // namespace

void PortBus::register_port(const std::string& port_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    queues_.try_emplace(port_name);
}

bool PortBus::send(const std::string& sender, const std::string& destination, const std::string& topic, const std::vector<uint8_t>& payload) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = queues_.find(destination);
    if (it == queues_.end()) return false;
    it->second.push_back(IpcMessage{next_id_++, sender, destination, topic, payload});
    return true;
}

bool PortBus::send_text(const std::string& sender, const std::string& destination, const std::string& topic, const std::string& text) {
    std::vector<uint8_t> bytes(text.begin(), text.end());
    return send(sender, destination, topic, bytes);
}

std::optional<IpcMessage> PortBus::receive(const std::string& port_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = queues_.find(port_name);
    if (it == queues_.end() || it->second.empty()) return std::nullopt;
    IpcMessage msg = std::move(it->second.front());
    it->second.pop_front();
    return msg;
}

size_t PortBus::pending_count(const std::string& port_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = queues_.find(port_name);
    return it == queues_.end() ? 0 : it->second.size();
}

SandboxedBundleLoader::SandboxedBundleLoader(std::filesystem::path sandbox_root)
    : sandbox_root_(std::move(sandbox_root)) {
    std::error_code ec;
    std::filesystem::create_directories(sandbox_root_, ec);
}

std::filesystem::path SandboxedBundleLoader::container_for(const std::string& bundle_id) const {
    std::filesystem::path container = sandbox_root_ / bundle_id;
    std::error_code ec;
    std::filesystem::create_directories(container / "Documents", ec);
    std::filesystem::create_directories(container / "Library" / "Preferences", ec);
    std::filesystem::create_directories(container / "tmp", ec);
    return container;
}

std::optional<AppBundleManifest> SandboxedBundleLoader::load_manifest(const std::filesystem::path& bundle_dir) const {
    std::filesystem::path manifest_path = bundle_dir / "Manifest.json";
    std::ifstream ifs(manifest_path);
    if (!ifs.is_open()) return std::nullopt;

    std::stringstream buffer;
    buffer << ifs.rdbuf();
    auto kv = parse_flat_json(buffer.str());

    if (kv["bundle_id"].empty() || kv["display_name"].empty()) return std::nullopt;

    AppBundleManifest manifest;
    manifest.bundle_id = kv["bundle_id"];
    manifest.display_name = kv["display_name"];
    manifest.version = kv.count("version") ? kv["version"] : "1.0.0";
    manifest.executable_relpath = kv.count("executable") ? kv["executable"] : "";
    manifest.in_dock = (kv.count("in_dock") && kv["in_dock"] == "true");
    if (kv.count("accent_rgba")) {
        manifest.accent_rgba = static_cast<uint32_t>(std::stoul(kv["accent_rgba"], nullptr, 0));
    }
    return manifest;
}

std::vector<AppBundleManifest> SandboxedBundleLoader::discover_bundles(const std::filesystem::path& applications_dir) const {
    std::vector<AppBundleManifest> result;
    std::error_code ec;
    if (!std::filesystem::exists(applications_dir, ec)) return result;

    for (const auto& entry : std::filesystem::directory_iterator(applications_dir, ec)) {
        if (!entry.is_directory(ec)) continue;
        if (auto manifest = load_manifest(entry.path())) {
            container_for(manifest->bundle_id);
            result.push_back(std::move(*manifest));
        }
    }
    return result;
}

UserDefaultsClean::UserDefaultsClean(std::filesystem::path storage_file)
    : storage_file_(std::move(storage_file)) {
    load();
}

void UserDefaultsClean::set_string(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_[key] = value;
}

void UserDefaultsClean::set_bool(const std::string& key, bool value) {
    set_string(key, value ? "true" : "false");
}

void UserDefaultsClean::set_double(const std::string& key, double value) {
    set_string(key, std::to_string(value));
}

std::string UserDefaultsClean::get_string(const std::string& key, const std::string& fallback) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(key);
    return it == entries_.end() ? fallback : it->second;
}

bool UserDefaultsClean::get_bool(const std::string& key, bool fallback) const {
    std::string val = get_string(key, "");
    if (val == "true") return true;
    if (val == "false") return false;
    return fallback;
}

double UserDefaultsClean::get_double(const std::string& key, double fallback) const {
    std::string val = get_string(key, "");
    if (val.empty()) return fallback;
    try {
        return std::stod(val);
    } catch (...) {
        return fallback;
    }
}

bool UserDefaultsClean::save() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::error_code ec;
    if (storage_file_.has_parent_path()) {
        std::filesystem::create_directories(storage_file_.parent_path(), ec);
    }
    std::ofstream ofs(storage_file_, std::ios::trunc);
    if (!ofs.is_open()) return false;

    ofs << "{\n";
    size_t idx = 0;
    for (const auto& [k, v] : entries_) {
        ofs << "  \"" << escape_json(k) << "\": \"" << escape_json(v) << "\"";
        if (++idx < entries_.size()) ofs << ",";
        ofs << "\n";
    }
    ofs << "}\n";
    return true;
}

bool UserDefaultsClean::load() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ifstream ifs(storage_file_);
    if (!ifs.is_open()) return false;
    std::stringstream buffer;
    buffer << ifs.rdbuf();
    entries_ = parse_flat_json(buffer.str());
    return true;
}

} // namespace foundationclean
