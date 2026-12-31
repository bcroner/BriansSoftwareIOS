// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/system_ui.hpp"

#include "bsios/icons.hpp"
#include "bsios_apps/activity_monitor_app.hpp"
#include "bsios_apps/calendar_app.hpp"
#include "bsios_apps/camera_app.hpp"
#include "bsios_apps/clock_app.hpp"
#include "bsios_apps/files_app.hpp"
#include "bsios_apps/health_app.hpp"
#include "bsios_apps/maps_app.hpp"
#include "bsios_apps/messages_app.hpp"
#include "bsios_apps/music_app.hpp"
#include "bsios_apps/notes_app.hpp"
#include "bsios_apps/phone_app.hpp"
#include "bsios_apps/photos_app.hpp"
#include "bsios_apps/safariclean_app.hpp"
#include "bsios_apps/terminal_app.hpp"
#include "bsios_apps/voice_memos_app.hpp"
#include "bsios_apps/watch_app.hpp"
#include "foundationclean/backup.hpp"
#include "http_fetch.hpp"
#include "imgui.h"
#include "imgui_internal.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <utility>

namespace bsios {

namespace {

#include "roboto_medium.inc"

constexpr float W = kScreenWidth, H = kScreenHeight;
const std::string kId = "com.brianssoftware.";

std::tm local_now() {
    std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_r(&now, &t);
    return t;
}

bool contains_ci(const std::string& haystack, const std::string& needle) {
    auto eq = [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); };
    return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(), eq) != haystack.end();
}

void text_centered(const char* text, float y, float size, ImU32 color) {
    ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    ImVec2 win = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddText(nullptr, size, ImVec2(win.x + (W - ts.x) * 0.5f, win.y + y), color, text);
}

const foundationclean::BsAppUiApi kPluginUi = {
    [](const char* s) { ImGui::PushTextWrapPos(W - 14.0f); ImGui::SetCursorPosX(std::max(14.0f, ImGui::GetCursorPosX())); ImGui::TextUnformatted(s ? s : ""); ImGui::PopTextWrapPos(); },
    [](const char* s) { uikitclean::title_bar(s ? s : "", 0xFF64B5FF); },
    [](const char* s) { ImGui::SetCursorPosX(std::max(14.0f, ImGui::GetCursorPosX())); return ImGui::Button(s ? s : "##"); },
    [](const char* s, bool* v) { ImGui::SetCursorPosX(std::max(14.0f, ImGui::GetCursorPosX())); return v && ImGui::Checkbox(s ? s : "##", v); },
    [](const char* s, float* v, float lo, float hi) { ImGui::SetCursorPosX(14.0f); ImGui::SetNextItemWidth(W * 0.6f); return v && ImGui::SliderFloat(s ? s : "##", v, lo, hi, "%.2f"); },
    [] { ImGui::Separator(); },
    [] { ImGui::SameLine(); },
};

} // namespace

// ---------------------------------------------------------------- Settings

class SettingsApp final : public uikitclean::App {
public:
    explicit SettingsApp(SystemUI& ui) : ui_(ui) {}
    void on_show() override {
        backups_ = foundationclean::list_backups(ui_.config_.backups_dir);
        confirm_restore_ = false;
    }

    void render(float width, float height) override {
        uikitclean::title_bar("Settings", 0xFFC7C7CC);
        ImGui::BeginChild("##Settings", ImVec2(width - 28.0f, height - uikitclean::kContentY - 36.0f));
        auto& t = ui_.hal_.telemetry();
        bool changed = false;

        ImGui::SeparatorText("Connections");
        bool air = t.airplane_mode;
        if (ImGui::Checkbox("Airplane Mode", &air)) {
            ui_.compositor_.set_airplane_mode(air);
            changed = true;
        }
        ImGui::BeginDisabled(t.airplane_mode);
        changed |= ImGui::Checkbox("Wi-Fi", &t.wifi_enabled);
        changed |= ImGui::Checkbox("Bluetooth", &t.bluetooth_enabled);
        ImGui::EndDisabled();

        ImGui::SeparatorText("Display, sound and input");
        ImGui::SetNextItemWidth(width - 140.0f);
        changed |= ImGui::SliderFloat("Brightness", &t.brightness, 0.1f, 1.0f, "%.2f");
        ImGui::SetNextItemWidth(width - 140.0f);
        changed |= ImGui::SliderFloat("Volume", &t.volume, 0.0f, 1.0f, "%.2f");
        changed |= ImGui::Checkbox("On-screen keyboard", &ui_.keyboard_enabled_);

        struct Zone { const char* name; const char* tz; };
        static constexpr Zone kZones[] = {
            {"Device default", ""}, {"Pacific", "PST8PDT,M3.2.0,M11.1.0"}, {"Mountain", "MST7MDT,M3.2.0,M11.1.0"}, {"Arizona", "MST7"},
            {"Central", "CST6CDT,M3.2.0,M11.1.0"}, {"Eastern", "EST5EDT,M3.2.0,M11.1.0"}, {"UTC", "UTC0"}, {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
            {"Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"India", "IST-5:30"}, {"Tokyo", "JST-9"}};
        const char* current = "Custom";
        for (const auto& z : kZones) if (ui_.time_zone_ == z.tz) current = z.name;
        ImGui::SetNextItemWidth(width - 140.0f);
        if (ImGui::BeginCombo("Time zone", current)) {
            for (const auto& z : kZones) {
                if (ImGui::Selectable(z.name, ui_.time_zone_ == z.tz)) {
                    ui_.time_zone_ = z.tz;
                    ui_.apply_time_zone();
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        if (changed) ui_.settings_dirty_ = true;

        ImGui::SeparatorText("Backup");
        if (ImGui::Button("Back Up Now", ImVec2(150.0f, 34.0f))) {
            std::string name = foundationclean::create_backup(ui_.sandbox_.root(), ui_.config_.backups_dir);
            ui_.compositor_.post_notification(kId + "settings", "Backup", name.empty() ? "Backup failed. Is storage full?" : "Saved " + name);
            on_show();
        }
        ImGui::BeginDisabled(backups_.empty());
        ImGui::SameLine();
        if (ImGui::Button(confirm_restore_ ? "Replace all app data?" : "Restore Latest", ImVec2(170.0f, 34.0f))) {
            if (confirm_restore_) ui_.pending_restore_ = backups_.back(); // applied between frames
            confirm_restore_ = !confirm_restore_;
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("%zu backup(s)%s%s", backups_.size(), backups_.empty() ? "" : ", latest ", backups_.empty() ? "" : backups_.back().substr(13).c_str());

        ImGui::SeparatorText("System");
        if (ImGui::Button("Lock", ImVec2(90.0f, 34.0f))) ui_.compositor_.lock_device();
        ImGui::SameLine();
        if (ImGui::Button("Restart", ImVec2(90.0f, 34.0f))) power(PowerAction::Restart);
        ImGui::SameLine();
        if (ImGui::Button("Power Off", ImVec2(100.0f, 34.0f))) power(PowerAction::PowerOff);
        ImGui::Text("BriansSoftwareiOS %s", BSIOS_VERSION);
        ImGui::TextDisabled("%s", ui_.hal_.device_name());
        ImGui::TextDisabled("Free software under GNU AGPL-3.0-or-later");
        ImGui::EndChild();
    }

private:
    void power(PowerAction a) {
        ui_.save_settings();
        if (!ui_.hal_.request_power(a)) ui_.compositor_.post_notification(kId + "settings", "Power", "Only available on the device.");
    }
    SystemUI& ui_;
    std::vector<std::string> backups_;
    bool confirm_restore_ = false;
};

// ---------------------------------------------------------------- OpenStore

class OpenStoreApp final : public uikitclean::App {
public:
    explicit OpenStoreApp(SystemUI& ui) : ui_(ui) {}

    void render(float width, float height) override {
        uikitclean::title_bar("OpenStore", 0xFF4DA3FF);
        bool dynamic = !ui_.config_.applications_dir.empty();
        ImGui::BeginDisabled(!dynamic);
        if (ImGui::Button("Scan for new .bsapp bundles", ImVec2(width - 28.0f, 36.0f))) {
            size_t before = ui_.plugins_.loaded_apps().size();
            ui_.sync_plugins();
            size_t n = ui_.plugins_.loaded_apps().size() - before;
            ui_.compositor_.post_notification(kId + "appstore", "OpenStore", n == 0 ? "No new apps found." : std::to_string(n) + " new app(s) installed.");
        }
        ImGui::EndDisabled();
        ImGui::SetCursorPosX(14.0f);
        ImGui::PushTextWrapPos(width - 14.0f);
        ImGui::TextDisabled("%s", dynamic ? "Plugins run inside the system process with full access. Install only ones you trust." : "This image is statically linked, so it runs its built-in plugins only.");
        ImGui::PopTextWrapPos();
        ImGui::SetCursorPosX(14.0f);
        ImGui::BeginChild("##Plugins", ImVec2(width - 28.0f, height - ImGui::GetCursorPosY() - 36.0f), ImGuiChildFlags_Borders);
        for (const auto& p : ui_.plugins_.loaded_apps()) {
            const auto* d = p->descriptor();
            ImGui::PushID(d->bundle_id);
            ImGui::TextUnformatted(d->display_name);
            ImGui::SameLine(width - 100.0f);
            if (ImGui::Button("Open")) ui_.compositor_.launch_app(d->bundle_id);
            ImGui::TextDisabled("%s  %s", d->bundle_id, p->manifest().version.c_str());
            for (const auto& e : p->manifest().entitlements) ImGui::TextDisabled("  uses: %s", e.c_str());
            ImGui::Separator();
            ImGui::PopID();
        }
        for (const auto& e : ui_.plugins_.errors()) ImGui::TextWrapped("Skipped %s", e.c_str());
        ImGui::EndChild();
    }

private:
    SystemUI& ui_;
};

// ---------------------------------------------------------------- SystemUI

SystemUI::SystemUI(Config config, HardwareHAL& hal, mediaclean::AudioBackend& audio)
    : config_(std::move(config)), hal_(hal), audio_(audio), sandbox_(config_.sandbox_root), plugins_(sandbox_),
      compositor_(static_cast<uint32_t>(W), static_cast<uint32_t>(H), 3.0f, hal) {
    bus_.register_port("com.brianssoftware.kernel.ipc");
    bus_.register_port("com.brianssoftware.springboard");

    struct Entry { const char* id; const char* name; uint32_t color; uint32_t page; uint8_t row, col; bool dock; };
    static constexpr Entry kApps[] = {
        {"phone", "Phone", 0xFF34C759, 0, 0, 0, true}, {"safari", "SafariClean", 0xFF007AFF, 0, 0, 1, true},
        {"messages", "Messages", 0xFF30D158, 0, 0, 2, true}, {"settings", "Settings", 0xFF8E8E93, 0, 0, 3, true},
        {"files", "Files", 0xFF0A84FF, 0, 0, 0, false}, {"terminal", "Terminal", 0xFF1C1C1E, 0, 0, 1, false},
        {"notes", "Notes", 0xFFFFB800, 0, 0, 2, false}, {"maps", "Maps", 0xFF32ADE6, 0, 0, 3, false},
        {"photos", "Photos", 0xFFFF9F0A, 0, 1, 0, false}, {"camera", "Camera", 0xFF636366, 0, 1, 1, false},
        {"appstore", "OpenStore", 0xFF007AFF, 0, 1, 2, false}, {"health", "Health", 0xFFFF375F, 0, 1, 3, false},
        {"music", "Music", 0xFFFF2D55, 1, 0, 0, false}, {"calendar", "Calendar", 0xFFFF3B30, 1, 0, 1, false},
        {"clock", "Clock", 0xFFFF9500, 1, 0, 2, false}, {"activity", "Activity", 0xFF30D158, 1, 0, 3, false},
        {"voicememos", "Voice Memos", 0xFFFF3B30, 1, 1, 0, false}, {"watch", "Watch", 0xFF3A3A3C, 1, 1, 1, false},
    };
    for (const auto& e : kApps) compositor_.register_app({kId + e.id, e.name, e.color, e.page, e.row, e.col, e.dock});

    if (const char* tz = std::getenv("TZ")) host_time_zone_ = tz;
    load_settings();
    create_apps();
    for (const auto* d : config_.builtin_plugins) plugins_.register_builtin(d);
    sync_plugins();
}

SystemUI::~SystemUI() {
    run_plugin_lifecycle(true);
    save_settings();
}

void SystemUI::apply_theme() {
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigInputTrickleEventQueue = true;
    ImFontConfig fc;
    fc.OversampleH = 2;
    io.Fonts->AddFontFromMemoryCompressedBase85TTF(RobotoMedium_compressed_data_base85, 15.0f, &fc);

    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0.0f;
    s.ChildRounding = 10.0f;
    s.FrameRounding = 8.0f;
    s.GrabRounding = 8.0f;
    s.PopupRounding = 10.0f;
    s.FramePadding = ImVec2(10.0f, 6.0f);
    s.ItemSpacing = ImVec2(8.0f, 8.0f);
    s.WindowPadding = ImVec2(10.0f, 10.0f);
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    s.ScrollbarSize = 7.0f;
    s.GrabMinSize = 20.0f;
    s.TouchExtraPadding = ImVec2(2.0f, 2.0f);
    ImVec4* c = s.Colors;
    c[ImGuiCol_Button] = ImVec4(0.22f, 0.25f, 0.31f, 1.0f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.27f, 0.31f, 0.39f, 1.0f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.04f, 0.48f, 1.0f, 1.0f);
    c[ImGuiCol_FrameBg] = ImVec4(0.17f, 0.19f, 0.24f, 1.0f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.21f, 0.24f, 0.30f, 1.0f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.23f, 0.27f, 0.34f, 1.0f);
    c[ImGuiCol_Border] = ImVec4(1.0f, 1.0f, 1.0f, 0.09f);
    c[ImGuiCol_Separator] = ImVec4(1.0f, 1.0f, 1.0f, 0.12f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.62f, 0.65f, 0.71f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.04f, 0.48f, 1.0f, 0.38f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.04f, 0.48f, 1.0f, 0.22f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.30f, 0.62f, 1.0f, 1.0f);
}

uikitclean::App* SystemUI::app(const std::string& bundle_id) const {
    auto it = apps_.find(bundle_id);
    return it == apps_.end() ? nullptr : it->second.get();
}

void SystemUI::create_apps() {
    auto box = [&](const char* id) { return sandbox_.container_for(kId + id); };
    auto add = [&](const char* id, std::unique_ptr<uikitclean::App> a) { apps_[kId + id] = std::move(a); };
    for (const auto& a : compositor_.apps()) sandbox_.container_for(a.bundle_id);
    using namespace bsios_apps;
    watch_.load(box("watch") / "Library" / "Preferences" / "watch.json", config_.watch_address);
    add("watch", std::make_unique<WatchApp>(watch_));
    add("phone", std::make_unique<PhoneApp>(box("phone"), hal_));
    add("safari", std::make_unique<SafariCleanApp>(box("safari")));
    add("messages", std::make_unique<MessagesApp>(box("messages"), bus_));
    add("settings", std::make_unique<SettingsApp>(*this));
    add("files", std::make_unique<FilesApp>(sandbox_.root()));
    add("terminal", std::make_unique<TerminalApp>(hal_, box("terminal") / "Documents"));
    add("notes", std::make_unique<NotesApp>(box("notes")));
    add("maps", std::make_unique<MapsApp>(box("maps"), hal_));
    add("photos", std::make_unique<PhotosApp>(box("photos")));
    add("camera", std::make_unique<CameraApp>(box("photos"), bus_));
    add("appstore", std::make_unique<OpenStoreApp>(*this));
    add("health", std::make_unique<HealthApp>(box("health"), hal_, bus_));
    add("music", std::make_unique<MusicApp>(hal_, bus_, audio_));
    add("calendar", std::make_unique<CalendarApp>(box("calendar")));
    add("clock", std::make_unique<ClockApp>(box("clock"), hal_, bus_));
    add("activity", std::make_unique<ActivityMonitorApp>(hal_, compositor_, plugins_, sandbox_.root()));
    add("voicememos", std::make_unique<VoiceMemosApp>(box("voicememos"), hal_, bus_, audio_));
}

void SystemUI::load_settings() {
    defaults_ = std::make_unique<foundationclean::UserDefaultsClean>(sandbox_.container_for(kId + "system") / "Library" / "Preferences" / "system_defaults.json");
    auto& t = hal_.telemetry();
    // Radios are stored as they were before Airplane Mode, then it is re-applied.
    t.airplane_mode = false;
    t.wifi_enabled = defaults_->get_bool("wifi_enabled", true);
    t.bluetooth_enabled = defaults_->get_bool("bluetooth_enabled", true);
    compositor_.set_airplane_mode(defaults_->get_bool("airplane_mode", false));
    t.brightness = std::clamp(static_cast<float>(defaults_->get_double("brightness", 0.8)), 0.1f, 1.0f);
    t.volume = std::clamp(static_cast<float>(defaults_->get_double("volume", 0.65)), 0.0f, 1.0f);
    keyboard_enabled_ = defaults_->get_bool("on_screen_keyboard", config_.on_screen_keyboard);
    time_zone_ = defaults_->get_string("time_zone");
    apply_time_zone();
}

void SystemUI::apply_time_zone() {
    const std::string& tz = time_zone_.empty() ? config_.default_time_zone : time_zone_;
    if (!tz.empty()) setenv("TZ", tz.c_str(), 1);
    else if (host_time_zone_) setenv("TZ", host_time_zone_->c_str(), 1);
    else unsetenv("TZ");
    tzset();
}

void SystemUI::save_settings() {
    const auto& t = hal_.telemetry();
    if (!t.airplane_mode) {
        defaults_->set_bool("wifi_enabled", t.wifi_enabled);
        defaults_->set_bool("bluetooth_enabled", t.bluetooth_enabled);
    }
    defaults_->set_bool("airplane_mode", t.airplane_mode);
    defaults_->set_double("brightness", t.brightness);
    defaults_->set_double("volume", t.volume);
    defaults_->set_bool("on_screen_keyboard", keyboard_enabled_);
    defaults_->set_string("time_zone", time_zone_);
    defaults_->set_string("os_version", BSIOS_VERSION);
    defaults_->save();
    settings_dirty_ = false;
}

void SystemUI::reload() {
    run_plugin_lifecycle(true);
    shown_app_.clear();
    apps_.clear();
    load_settings();
    create_apps();
    applied_brightness_ = -1.0f;
}

void SystemUI::sync_plugins() {
    if (!config_.applications_dir.empty()) plugins_.scan_and_load(config_.applications_dir);
    for (const auto& p : plugins_.loaded_apps()) {
        const auto* d = p->descriptor();
        compositor_.register_app_auto({d->bundle_id, d->display_name, d->accent_rgba, 0, 0, 0, false}, 1);
    }
}

foundationclean::BsAppHostContext SystemUI::plugin_context(const foundationclean::LoadedBsApp& p, std::string& container, float h) const {
    container = sandbox_.container_for(p.descriptor()->bundle_id).string();
    return {p.descriptor()->bundle_id, container.c_str(), W, h, ImGui::GetCurrentContext(), &kPluginUi};
}

// A plugin runs from its first launch until its card leaves the app switcher.
void SystemUI::run_plugin_lifecycle(bool shutting_down) {
    for (const auto& p : plugins_.loaded_apps()) {
        const auto& recent = compositor_.recent_apps();
        bool open = !shutting_down && std::find(recent.begin(), recent.end(), p->descriptor()->bundle_id) != recent.end();
        if (open == p->running()) continue;
        std::string container;
        auto ctx = plugin_context(*p, container, H);
        if (open) p->launch(ctx);
        else p->terminate(ctx);
    }
}

void SystemUI::pump_ipc() {
    while (auto msg = bus_.receive("com.brianssoftware.kernel.ipc")) {
        std::string text(msg->payload.begin(), msg->payload.end());
        const std::string& from = msg->sender_port;
        bool visible = compositor_.active_overlay() == SystemOverlay::None && compositor_.foreground_bundle_id() == from;
        if (msg->topic == "health.heart_rate") watch_.heart_rate(std::atoi(text.c_str()));
        else if (msg->topic == "clock.alarm") compositor_.post_notification(from, "Alarm", text);
        else if (msg->topic == "clock.timer_done") compositor_.post_notification(from, "Timer", text);
        else if (visible) continue; // the app on screen already shows these
        else if (msg->topic == "message.sent") compositor_.post_notification(from, "Messages", text);
        else if (msg->topic == "photo.captured") compositor_.post_notification(kId + "photos", "Camera", "Saved " + text);
        else if (msg->topic == "music.now_playing") compositor_.post_notification(from, "Now Playing", text);
        else if (msg->topic == "memo.saved") compositor_.post_notification(from, "Voice Memos", "Saved " + text);
    }
}

void SystemUI::update_watch(double dt) {
    watch_.set_online(!hal_.telemetry().airplane_mode);
    if (auto* h = dynamic_cast<bsios_apps::HealthApp*>(app(kId + "health"))) {
        const auto& a = h->activity();
        watch_.set_activity(a.kcal, a.exercise_min, a.stand_hours);
    }
    const auto& all = compositor_.notifications(); // newest first
    uint64_t newest = last_watch_notification_;
    for (auto n = all.rbegin(); n != all.rend(); ++n) {
        if (n->id <= last_watch_notification_) continue;
        watch_.notify(n->title, n->body);
        newest = n->id;
    }
    last_watch_notification_ = newest;
    watch_.update(dt);
}

bool SystemUI::pointer(TouchPoint::Phase phase, float x, float y) {
    if (keyboard_.pointer(phase, x, y)) return true;
    compositor_.dispatch_touch({0, x, y, 1.0f, phase});
    return false;
}

// Finger scrolling: a vertical drag that starts on a list moves the list and
// cancels whatever button or row the finger went down on.
void SystemUI::touch_scroll() {
    ImGuiContext& g = *GImGui;
    const ImGuiIO& io = g.IO;
    if (!io.MouseDown[0]) {
        scroll_window_ = nullptr;
        scrolling_ = false;
        return;
    }
    if (io.MouseClicked[0]) {
        scrolling_ = false;
        scroll_window_ = nullptr;
        for (ImGuiWindow* w = g.HoveredWindow; w; w = w->ParentWindow) {
            if (w->ScrollMax.y > 0.0f && !(w->Flags & ImGuiWindowFlags_NoScrollWithMouse)) {
                scroll_window_ = w;
                break;
            }
        }
        return;
    }
    if (!scroll_window_) return;
    if (!scrolling_) {
        ImVec2 d = ImGui::GetMouseDragDelta(0, 0.0f);
        if (std::max(std::abs(d.x), std::abs(d.y)) < 8.0f) return;
        // Sliders and text fields claim directions; let them keep the drag.
        bool widget_owns_drag = g.ActiveId != 0 && (g.ActiveIdUsingNavDirMask != 0 || g.ActiveId == ImGui::GetWindowScrollbarID(scroll_window_, ImGuiAxis_Y));
        if (widget_owns_drag || std::abs(d.x) > std::abs(d.y)) {
            scroll_window_ = nullptr;
            return;
        }
        scrolling_ = true;
    }
    ImGui::ClearActiveID();
    ImGui::SetScrollY(scroll_window_, std::clamp(scroll_window_->Scroll.y - io.MouseDelta.y, 0.0f, scroll_window_->ScrollMax.y));
}

void SystemUI::frame(double dt) {
    dt = std::clamp(dt, 0.0, 60.0); // a suspended host must not fast-forward for hours
    uikitclean::Texture::collect();
    if (!pending_restore_.empty()) {
        std::string name = std::exchange(pending_restore_, {});
        bool ok = foundationclean::restore_backup(sandbox_.root(), config_.backups_dir, name);
        if (ok) reload();
        compositor_.post_notification(kId + "settings", "Restore", ok ? "Restored " + name : "Restore failed. Nothing was changed.");
    }

    since_poll_ += dt;
    if (since_poll_ > 5.0) {
        since_poll_ = 0.0;
        hal_.poll();
    }
    bsnet::set_online(!hal_.telemetry().airplane_mode);
    for (auto& [id, a] : apps_) a->update(dt);
    pump_ipc();
    update_watch(dt);
    compositor_.tick(dt);
    if (settings_dirty_ && !ImGui::GetIO().MouseDown[0]) save_settings(); // once, when a slider is let go
    if (hal_.telemetry().brightness != applied_brightness_) {
        applied_brightness_ = hal_.telemetry().brightness;
        backlight_ = hal_.apply_brightness();
    }

    if (!keyboard_enabled_ || compositor_.locked() || compositor_.active_overlay() == SystemOverlay::HomeScreen) keyboard_.hide();
    else {
        // Not io.WantTextInput: that lags a frame behind the field losing focus.
        const ImGuiContext& g = *GImGui;
        keyboard_.set_wanted(g.ActiveId != 0 && g.ActiveId == g.InputTextState.ID, dt);
    }
    keyboard_.update(dt);
    if (keyboard_.take_hide_request()) {
        keyboard_.hide();
        ImGui::ClearActiveID();
    }
    touch_scroll();
    run_plugin_lifecycle(false);

    const std::string front = compositor_.active_overlay() == SystemOverlay::None ? compositor_.foreground_bundle_id() : "";
    if (front != shown_app_) {
        shown_app_ = front;
        if (auto* a = app(front)) a->on_show();
    }

    if (compositor_.active_overlay() != SystemOverlay::Spotlight) spotlight_focused_ = false;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(W, H));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##DeviceScreen", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
    ImGui::PopStyleVar(2);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, H), IM_COL32(28, 56, 118, 255), IM_COL32(72, 42, 134, 255), IM_COL32(18, 92, 148, 255), IM_COL32(14, 28, 68, 255));

    switch (compositor_.active_overlay()) {
        case SystemOverlay::LockScreen: draw_lock_screen(); break;
        case SystemOverlay::HomeScreen: draw_home(); break;
        case SystemOverlay::None: draw_app(keyboard_.visible() ? keyboard_.top() + 26.0f : H); break;
        case SystemOverlay::ControlCenter: draw_control_center(); break;
        case SystemOverlay::AppSwitcher: draw_app_switcher(); break;
        case SystemOverlay::NotificationCenter: draw_notification_center(); break;
        case SystemOverlay::Spotlight: draw_spotlight(); break;
    }
    draw_status_bar();
    draw_home_indicator();
    ImGui::End();

    draw_banner();
    keyboard_.draw();
    if (keyboard_.visible()) {
        ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2((W - 134.0f) * 0.5f, H - 13.0f), ImVec2((W + 134.0f) * 0.5f, H - 8.0f), IM_COL32(255, 255, 255, 210), 2.5f);
    }
    if (!backlight_) {
        int alpha = static_cast<int>((1.0f - hal_.telemetry().brightness) * 170.0f);
        if (alpha > 0) ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, alpha));
    }
}

void SystemUI::draw_status_bar() {
    std::tm t = local_now();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(ImVec2(28.0f, 14.0f), IM_COL32_WHITE, buf);
    dl->AddRectFilled(ImVec2((W - 110.0f) * 0.5f, 9.0f), ImVec2((W + 110.0f) * 0.5f, 35.0f), IM_COL32(8, 8, 10, 255), 13.0f);

    const auto& tel = hal_.telemetry();
    float x = W - 24.0f;
    // Battery outline, level, and a percentage to its left.
    dl->AddRect(ImVec2(x - 25.0f, 16.0f), ImVec2(x - 2.0f, 28.0f), IM_COL32(255, 255, 255, 160), 3.5f);
    dl->AddRectFilled(ImVec2(x - 1.0f, 20.0f), ImVec2(x + 1.0f, 24.0f), IM_COL32(255, 255, 255, 160));
    ImU32 level = tel.is_charging || !tel.has_battery ? IM_COL32(52, 199, 89, 255) : tel.battery_percent <= 20.0f ? IM_COL32(255, 69, 58, 255) : IM_COL32_WHITE;
    dl->AddRectFilled(ImVec2(x - 23.0f, 18.0f), ImVec2(x - 23.0f + 19.0f * tel.battery_percent / 100.0f, 26.0f), level, 2.0f);
    x -= 31.0f;
    auto label = [&](const char* s) {
        x -= ImGui::CalcTextSize(s).x;
        dl->AddText(ImVec2(x, 14.0f), IM_COL32_WHITE, s);
        x -= 8.0f;
    };
    if (tel.has_battery) {
        std::snprintf(buf, sizeof(buf), "%.0f%%", tel.battery_percent);
        label(buf);
    }
    label(tel.airplane_mode ? "Airplane" : tel.wifi_enabled ? "Wi-Fi" : tel.signal_bars > 0 ? "5G" : "Offline");
}

void SystemUI::draw_banner() {
    const auto* b = compositor_.active_banner();
    if (!b || compositor_.active_overlay() == SystemOverlay::NotificationCenter) return;
    const uint64_t id = b->id;
    const std::string source = b->source_bundle;
    ImGui::SetNextWindowPos(ImVec2(12.0f, 48.0f));
    ImGui::SetNextWindowSize(ImVec2(W - 24.0f, 62.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(44, 48, 60, 246));
    ImGui::Begin("##Banner", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    bool tapped = ImGui::InvisibleButton("##tap", ImVec2(W - 44.0f, 42.0f));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float text_x = 28.0f;
    if (const auto* app = compositor_.find_app(source)) {
        draw_app_icon(dl, *app, ImVec2(24.0f, 60.0f), 38.0f);
        text_x = 74.0f;
    }
    dl->AddText(ImVec2(text_x, 59.0f), IM_COL32_WHITE, b->title.c_str());
    dl->AddText(ImVec2(text_x, 80.0f), IM_COL32(210, 214, 224, 255), b->body.c_str());
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (tapped) {
        compositor_.dismiss_notification(id);
        compositor_.launch_app(source);
    }
}

void SystemUI::draw_lock_screen() {
    std::tm t = local_now();
    char clock[16], date[48];
    std::snprintf(clock, sizeof(clock), "%02d:%02d", t.tm_hour, t.tm_min);
    std::strftime(date, sizeof(date), "%A, %B %d", &t);
    const float lift = compositor_.lock_drag_offset();
    const int alpha = static_cast<int>(255.0f * std::clamp(1.0f - lift / 260.0f, 0.2f, 1.0f));
    text_centered(date, 106.0f - lift * 0.4f, 19.0f, IM_COL32(230, 235, 250, alpha));
    text_centered(clock, 126.0f - lift * 0.4f, 84.0f, IM_COL32(255, 255, 255, alpha));

    float y = 250.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    size_t shown = 0;
    for (const auto& n : compositor_.notifications()) {
        if (++shown > 4) break;
        dl->AddRectFilled(ImVec2(18.0f, y), ImVec2(W - 18.0f, y + 56.0f), IM_COL32(20, 24, 40, 170), 14.0f);
        dl->PushClipRect(ImVec2(18.0f, y), ImVec2(W - 26.0f, y + 56.0f), true);
        dl->AddText(ImVec2(32.0f, y + 9.0f), IM_COL32_WHITE, n.title.c_str());
        dl->AddText(ImVec2(32.0f, y + 30.0f), IM_COL32(205, 210, 225, 255), n.body.c_str());
        dl->PopClipRect();
        y += 64.0f;
    }
    text_centered("Swipe up to unlock", H - 62.0f - lift * 0.25f, 15.0f, IM_COL32(255, 255, 255, alpha * 3 / 4));
}

void SystemUI::draw_home() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float pad = 27.0f, icon = 62.0f, step_x = (W - pad * 2.0f - icon) / 3.0f, step_y = 98.0f, top = 72.0f;
    const float dock_y = H - 114.0f;
    dl->AddRectFilled(ImVec2(12.0f, dock_y), ImVec2(W - 12.0f, dock_y + 86.0f), IM_COL32(255, 255, 255, 40), 26.0f);

    std::string launch;
    for (const auto& app : compositor_.apps()) {
        if (!app.in_dock && app.grid_page != compositor_.current_page()) continue;
        ImVec2 at(pad + step_x * static_cast<float>(app.col), app.in_dock ? dock_y + 12.0f : top + step_y * static_cast<float>(app.row));
        ImGui::PushID(app.bundle_id.c_str());
        ImGui::SetCursorPos(at);
        if (ImGui::InvisibleButton("##icon", ImVec2(icon, icon))) launch = app.bundle_id;
        draw_app_icon(dl, app, at, icon);
        if (ImGui::IsItemActive()) dl->AddRectFilled(at, ImVec2(at.x + icon, at.y + icon), IM_COL32(0, 0, 0, 90), icon * 0.24f);
        ImGui::PopID();
        if (!app.in_dock) {
            ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(13.0f, FLT_MAX, 0.0f, app.display_name.c_str());
            dl->AddText(nullptr, 13.0f, ImVec2(at.x + (icon - ts.x) * 0.5f, at.y + icon + 6.0f), IM_COL32_WHITE, app.display_name.c_str());
        }
    }

    // Mouse-friendly equivalents of the gestures.
    struct Pill { const char* label; void (TouchCompositor::*action)(); };
    static constexpr Pill kPills[] = {{"Search", &TouchCompositor::open_spotlight}, {"Apps", &TouchCompositor::open_app_switcher}, {"Alerts", &TouchCompositor::open_notification_center}, {"Controls", &TouchCompositor::toggle_control_center}};
    ImGui::SetCursorPos(ImVec2(27.0f, dock_y - 66.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(255, 255, 255, 34));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 14.0f);
    void (TouchCompositor::*action)() = nullptr;
    for (const auto& p : kPills) {
        if (ImGui::Button(p.label, ImVec2((W - 54.0f - 24.0f) / 4.0f, 28.0f))) action = p.action;
        ImGui::SameLine();
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    const uint32_t pages = compositor_.total_pages();
    const float x0 = (W - static_cast<float>(pages) * 18.0f) * 0.5f, dots_y = dock_y - 26.0f;
    for (uint32_t p = 0; p < pages; ++p) {
        ImVec2 at(x0 + static_cast<float>(p) * 18.0f, dots_y);
        ImGui::SetCursorPos(at);
        ImGui::PushID(static_cast<int>(p));
        if (ImGui::InvisibleButton("##dot", ImVec2(18.0f, 18.0f))) compositor_.set_page(p);
        ImGui::PopID();
        dl->AddCircleFilled(ImVec2(at.x + 9.0f, at.y + 9.0f), 3.5f, p == compositor_.current_page() ? IM_COL32(255, 255, 255, 240) : IM_COL32(255, 255, 255, 90));
    }
    if (action) (compositor_.*action)();
    else if (!launch.empty()) compositor_.launch_app(launch);
}

void SystemUI::draw_app(float height) {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(20, 22, 28, 255));
    const std::string id = compositor_.foreground_bundle_id();
    if (auto* a = app(id)) {
        a->render(W, height);
    } else if (auto* p = plugins_.find_by_bundle_id(id)) {
        std::string container;
        auto ctx = plugin_context(*p, container, height);
        if (p->running() && p->descriptor()->on_render) {
            if (p->descriptor()->abi_version == 1) uikitclean::title_bar(p->descriptor()->display_name, 0xFFFFFFFF); // later ones call ui->heading
            p->descriptor()->on_render(&ctx);
        }
    }
}

void SystemUI::draw_app_switcher() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(12, 16, 26, 235));
    uikitclean::title_bar("Open Apps", 0xFFFFFFFF);
    if (uikitclean::title_button("Done", W)) compositor_.go_home();
    ImGui::BeginChild("##Cards", ImVec2(W - 28.0f, H - uikitclean::kContentY - 36.0f));
    if (compositor_.recent_apps().empty()) ImGui::TextDisabled("No open apps.");
    const auto recent = compositor_.recent_apps(); // copy: Close edits the list
    for (const auto& id : recent) {
        const auto* meta = compositor_.find_app(id);
        if (!meta) continue;
        ImGui::PushID(id.c_str());
        ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(at, ImVec2(at.x + W - 38.0f, at.y + 74.0f), IM_COL32(36, 42, 58, 255), 16.0f);
        ImVec2 local = ImGui::GetCursorPos();
        if (ImGui::InvisibleButton("##card", ImVec2(W - 128.0f, 74.0f))) compositor_.launch_app(id);
        draw_app_icon(dl, *meta, ImVec2(at.x + 14.0f, at.y + 14.0f), 46.0f);
        dl->AddText(ImVec2(at.x + 74.0f, at.y + 28.0f), IM_COL32_WHITE, meta->display_name.c_str());
        ImGui::SetCursorPos(ImVec2(local.x + W - 118.0f, local.y + 22.0f));
        if (ImGui::Button("Close", ImVec2(66.0f, 30.0f))) compositor_.close_app_card(id);
        ImGui::SetCursorPos(ImVec2(local.x, local.y + 84.0f));
        ImGui::Dummy(ImVec2(1.0f, 0.0f));
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void SystemUI::draw_notification_center() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(14, 18, 28, 238));
    uikitclean::title_bar("Notifications", 0xFFFFFFFF);
    if (uikitclean::title_button("Close", W)) compositor_.open_notification_center();
    if (!compositor_.notifications().empty() && ImGui::Button("Clear all")) compositor_.clear_all_notifications();
    ImGui::SetCursorPosX(14.0f);
    ImGui::BeginChild("##Notifs", ImVec2(W - 28.0f, H - ImGui::GetCursorPosY() - 36.0f));
    if (compositor_.notifications().empty()) ImGui::TextDisabled("No notifications.");
    const auto list = compositor_.notifications();
    for (const auto& n : list) {
        ImGui::PushID(static_cast<int>(n.id));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(40, 46, 62, 255));
        ImGui::BeginChild("##Card", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::TextUnformatted(n.title.c_str());
        ImGui::PushTextWrapPos(W - 130.0f);
        ImGui::TextDisabled("%s", n.body.c_str());
        ImGui::PopTextWrapPos();
        ImGui::SetCursorPos(ImVec2(W - 110.0f, 12.0f));
        if (ImGui::Button("Open")) {
            compositor_.dismiss_notification(n.id);
            compositor_.launch_app(n.source_bundle);
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void SystemUI::draw_control_center() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(15, 18, 24, 235));
    uikitclean::title_bar("Control Center", 0xFFFFFFFF);
    if (uikitclean::title_button("Close", W)) compositor_.toggle_control_center();
    auto& t = hal_.telemetry();
    bool changed = false;
    auto tile = [&](const char* label, bool on, bool enabled) {
        ImGui::BeginDisabled(!enabled);
        ImGui::PushStyleColor(ImGuiCol_Button, on ? IM_COL32(10, 122, 255, 255) : IM_COL32(56, 62, 76, 255));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 18.0f);
        bool hit = ImGui::Button(label, ImVec2((W - 28.0f - 16.0f) / 3.0f, 76.0f));
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        changed |= hit;
        return hit;
    };
    if (tile("Airplane", t.airplane_mode, true)) compositor_.set_airplane_mode(!t.airplane_mode);
    ImGui::SameLine();
    if (tile("Wi-Fi", t.wifi_enabled, !t.airplane_mode)) t.wifi_enabled = !t.wifi_enabled;
    ImGui::SameLine();
    if (tile("Bluetooth", t.bluetooth_enabled, !t.airplane_mode)) t.bluetooth_enabled = !t.bluetooth_enabled;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 14.0f));
    for (auto [label, value, low] : {std::tuple{"Brightness", &t.brightness, 0.1f}, std::tuple{"Volume", &t.volume, 0.0f}}) {
        ImGui::SetCursorPosX(14.0f);
        ImGui::TextUnformatted(label);
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetNextItemWidth(W - 28.0f);
        ImGui::PushID(label);
        changed |= ImGui::SliderFloat("##v", value, low, 1.0f, "");
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    if (auto* m = dynamic_cast<bsios_apps::MusicApp*>(app(kId + "music"))) {
        ImGui::SetCursorPosX(14.0f);
        if (ImGui::Button(m->is_playing() ? "Pause music" : "Play music", ImVec2(W - 28.0f, 44.0f))) m->play_pause();
    }
    ImGui::SetCursorPosX(14.0f);
    if (ImGui::Button("Lock screen", ImVec2(W - 28.0f, 44.0f))) compositor_.lock_device();
    if (changed) settings_dirty_ = true;
}

void SystemUI::draw_spotlight() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(12, 16, 26, 242));
    ImGui::SetCursorPos(ImVec2(14.0f, 58.0f));
    ImGui::SetNextItemWidth(W - 28.0f - 78.0f);
    if (!spotlight_focused_) ImGui::SetKeyboardFocusHere(); // once per visit
    spotlight_focused_ = true;
    bool enter = uikitclean::input_text("##Query", spotlight_query_, "Search apps and notes", true);
    ImGui::SameLine();
    std::string open;
    bool close = ImGui::Button("Cancel", ImVec2(70.0f, 0.0f));

    ImGui::SetCursorPos(ImVec2(14.0f, 100.0f));
    float bottom = keyboard_.visible() ? keyboard_.top() - 8.0f : H - 36.0f;
    ImGui::BeginChild("##Results", ImVec2(W - 28.0f, bottom - 100.0f), ImGuiChildFlags_Borders);
    ImGui::TextDisabled("Apps");
    for (const auto& a : compositor_.apps()) {
        if (!contains_ci(a.display_name, spotlight_query_)) continue;
        ImGui::PushID(a.bundle_id.c_str());
        ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable("##row", false, 0, ImVec2(0.0f, 32.0f)) || enter) open = a.bundle_id;
        draw_app_icon(ImGui::GetWindowDrawList(), a, ImVec2(at.x + 2.0f, at.y + 2.0f), 28.0f);
        ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + 42.0f, at.y + 8.0f), IM_COL32_WHITE, a.display_name.c_str());
        ImGui::PopID();
        enter = false; // Return opens the first match
    }
    if (auto* notes = dynamic_cast<bsios_apps::NotesApp*>(app(kId + "notes"))) {
        ImGui::TextDisabled("Notes");
        std::string pick;
        for (const auto& n : notes->notes()) {
            if (!contains_ci(n, spotlight_query_)) continue;
            if (ImGui::Selectable(n.c_str(), false, 0, ImVec2(0.0f, 26.0f))) pick = n;
        }
        if (!pick.empty() && notes->open_note(pick)) open = kId + "notes";
    }
    ImGui::EndChild();
    if (close || !open.empty()) {
        spotlight_query_.clear();
        ImGui::ClearActiveID();
        if (open.empty()) compositor_.open_spotlight();
        else compositor_.launch_app(open);
    }
}

void SystemUI::draw_home_indicator() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2((W - 134.0f) * 0.5f, H - 13.0f), ImVec2((W + 134.0f) * 0.5f, H - 8.0f), IM_COL32(255, 255, 255, 210), 2.5f);
    ImGui::SetCursorPos(ImVec2((W - 160.0f) * 0.5f, H - 26.0f));
    if (ImGui::InvisibleButton("##home_bar", ImVec2(160.0f, 26.0f))) {
        if (compositor_.locked()) compositor_.unlock_device();
        else compositor_.go_home();
    }
}

} // namespace bsios
