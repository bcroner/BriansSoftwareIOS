// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/foundationclean.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace foundationclean {

namespace {

std::string escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Parses one JSON object whose values are strings, numbers, literals or arrays
// of scalars (arrays are stored newline-joined). Nested objects are rejected.
class FlatJsonParser {
public:
    explicit FlatJsonParser(const std::string& text) : s_(text) {}

    bool parse(JsonMap& out) {
        ws();
        if (!eat('{')) return false;
        ws();
        if (eat('}')) return at_end();
        while (true) {
            std::string key, value;
            ws();
            if (!string(key)) return false;
            ws();
            if (!eat(':') || !any_value(value)) return false;
            out[key] = value;
            ws();
            if (eat(',')) continue;
            return eat('}') && at_end();
        }
    }

private:
    const std::string& s_;
    size_t i_ = 0;

    void ws() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\r' || s_[i_] == '\n')) ++i_;
    }
    bool eat(char c) {
        if (i_ < s_.size() && s_[i_] == c) { ++i_; return true; }
        return false;
    }
    bool at_end() { ws(); return i_ == s_.size(); }

    bool hex4(uint32_t& out) {
        if (i_ + 4 > s_.size()) return false;
        out = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s_[i_++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= static_cast<uint32_t>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool string(std::string& out) {
        if (!eat('"')) return false;
        while (i_ < s_.size()) {
            char c = s_[i_++];
            if (c == '"') return true;
            if (c != '\\') { out += c; continue; }
            if (i_ >= s_.size()) return false;
            char e = s_[i_++];
            switch (e) {
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case '"': case '\\': case '/': out += e; break;
                case 'u': {
                    uint32_t cp = 0;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp < 0xDC00) {
                        uint32_t lo = 0;
                        if (!eat('\\') || !eat('u') || !hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    }
                    append_utf8(out, cp);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool scalar(std::string& out) {
        ws();
        if (i_ < s_.size() && s_[i_] == '"') return string(out);
        size_t b = i_;
        while (i_ < s_.size() && (std::isalnum(static_cast<unsigned char>(s_[i_])) || s_[i_] == '-' || s_[i_] == '+' || s_[i_] == '.')) ++i_;
        out = s_.substr(b, i_ - b);
        return i_ > b;
    }

    bool any_value(std::string& out) {
        ws();
        if (!eat('[')) return scalar(out);
        ws();
        if (eat(']')) return true;
        while (true) {
            std::string item;
            if (!scalar(item)) return false;
            if (!out.empty()) out += '\n';
            out += item;
            ws();
            if (eat(',')) continue;
            return eat(']');
        }
    }
};

} // namespace

bool parse_flat_json(const std::string& text, JsonMap& out) {
    JsonMap parsed;
    if (!FlatJsonParser(text).parse(parsed)) return false;
    out = std::move(parsed);
    return true;
}

bool write_file_atomic(const std::filesystem::path& path, const std::string& data) {
    std::error_code ec;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
    std::filesystem::path tmp = path;
    tmp += ".tmp~";
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
        ofs.flush();
        if (!ofs) {
            ofs.close();
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::error_code ignored;
        std::filesystem::remove(tmp, ignored);
        return false;
    }
    return true;
}

std::optional<std::string> read_file(const std::filesystem::path& path, size_t max_bytes) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) return std::nullopt;
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return std::nullopt;
    std::string out;
    char buf[8192];
    while (out.size() < max_bytes && (ifs.read(buf, sizeof(buf)) || ifs.gcount() > 0)) {
        out.append(buf, std::min(static_cast<size_t>(ifs.gcount()), max_bytes - out.size()));
    }
    return out;
}

bool is_valid_bundle_id(const std::string& id) {
    if (id.empty() || id.size() > 128 || id.front() == '.' || id.back() == '.') return false;
    if (id.find("..") != std::string::npos) return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '-' || c == '_';
    });
}

std::string safe_file_name(const std::string& name) {
    std::string out;
    for (char c : name) {
        out += (c == '/' || c == '\\' || static_cast<unsigned char>(c) < 0x20) ? '_' : c;
    }
    size_t b = out.find_first_not_of(" .");
    if (b == std::string::npos) return "";
    out = out.substr(b);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > 120) {
        size_t cut = 120;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
        out.resize(cut);
    }
    return out;
}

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
    // An id is attacker-controlled when it comes from a plugin, so it must never
    // be able to name a directory outside the sandbox root.
    std::filesystem::path container = sandbox_root_ / (is_valid_bundle_id(bundle_id) ? bundle_id : "invalid.bundle");
    std::error_code ec;
    std::filesystem::create_directories(container / "Documents", ec);
    std::filesystem::create_directories(container / "Library" / "Preferences", ec);
    std::filesystem::create_directories(container / "tmp", ec);
    return container;
}

std::optional<AppBundleManifest> SandboxedBundleLoader::load_manifest(const std::filesystem::path& bundle_dir) const {
    auto text = read_file(bundle_dir / "Manifest.json", 64 * 1024);
    JsonMap kv;
    if (!text || !parse_flat_json(*text, kv)) return std::nullopt;
    if (!is_valid_bundle_id(kv["bundle_id"]) || kv["display_name"].empty()) return std::nullopt;

    AppBundleManifest manifest;
    manifest.bundle_id = kv["bundle_id"];
    manifest.display_name = kv["display_name"];
    manifest.version = kv.count("version") ? kv["version"] : "1.0.0";
    manifest.executable_relpath = kv.count("executable") ? kv["executable"] : "";
    manifest.in_dock = (kv.count("in_dock") && kv["in_dock"] == "true");
    if (kv.count("accent_rgba")) {
        const std::string& v = kv["accent_rgba"];
        char* end = nullptr;
        unsigned long long parsed = std::strtoull(v.c_str(), &end, 0);
        if (end != v.c_str() && *end == '\0' && parsed <= 0xFFFFFFFFull) {
            manifest.accent_rgba = static_cast<uint32_t>(parsed);
        }
    }
    std::istringstream ents(kv["entitlements"]);
    for (std::string e; std::getline(ents, e);) {
        if (!e.empty()) manifest.entitlements.push_back(e);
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
    std::string out = "{\n";
    size_t idx = 0;
    for (const auto& [k, v] : entries_) {
        out += "  \"" + escape_json(k) + "\": \"" + escape_json(v) + "\"";
        if (++idx < entries_.size()) out += ",";
        out += "\n";
    }
    out += "}\n";
    return write_file_atomic(storage_file_, out);
}

bool UserDefaultsClean::load() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto text = read_file(storage_file_, 1024 * 1024);
    if (!text) return false;
    return parse_flat_json(*text, entries_);
}

} // namespace foundationclean
