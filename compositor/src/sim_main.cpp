// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"
#include "bsios/shell.hpp"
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
#include "bsios_apps/photos_app.hpp"
#include "bsios_apps/safariclean_app.hpp"
#include "bsios_apps/terminal_app.hpp"
#include "bsios_apps/voice_memos_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "foundationclean/plugin_loader.hpp"

#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <iterator>
#include <string>

namespace {

std::string to_lower_copy(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool create_sandbox_backup(const std::filesystem::path& sandbox_root, const std::filesystem::path& backups_dir, std::string& out_name) {
    std::error_code ec;
    std::filesystem::create_directories(backups_dir, ec);
    char stamp[64];
    std::time_t now = std::time(nullptr);
    std::snprintf(stamp, sizeof(stamp), "bsios_backup_%lld", static_cast<long long>(now));
    std::filesystem::path dest = backups_dir / stamp;
    std::filesystem::copy(sandbox_root, dest, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return false;
    out_name = stamp;
    return true;
}

bool restore_latest_backup(const std::filesystem::path& sandbox_root, const std::filesystem::path& backups_dir, std::string& out_name) {
    std::error_code ec;
    if (!std::filesystem::exists(backups_dir, ec)) return false;
    std::filesystem::path latest;
    for (const auto& entry : std::filesystem::directory_iterator(backups_dir, ec)) {
        if (entry.is_directory(ec) && entry.path() > latest) {
            latest = entry.path();
        }
    }
    if (latest.empty()) return false;
    std::filesystem::copy(latest, sandbox_root, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return false;
    out_name = latest.filename().string();
    return true;
}

const bsios::AppIcon* find_app_meta(const bsios::TouchCompositor& comp, const std::string& bundle_id) {
    for (const auto& app : comp.apps()) {
        if (app.bundle_id == bundle_id) return &app;
    }
    return nullptr;
}

size_t sync_dynamic_plugins(
    bsios::TouchCompositor& comp,
    foundationclean::DynamicBsAppLoader& plugin_loader,
    const std::filesystem::path& apps_dir) {
    size_t added = plugin_loader.scan_and_load(apps_dir);
    uint8_t row = 1;
    uint8_t col = 1;
    for (const auto& p : plugin_loader.loaded_apps()) {
        const auto* d = p->descriptor();
        if (!d || find_app_meta(comp, d->bundle_id) != nullptr) continue;
        comp.register_app({d->bundle_id, d->display_name, d->accent_rgba, 1, row, col, d->in_dock});
        if (++col >= 4) {
            col = 0;
            ++row;
        }
    }
    return added;
}

void register_default_apps(
    bsios::TouchCompositor& comp,
    foundationclean::SandboxedBundleLoader& loader,
    foundationclean::DynamicBsAppLoader& plugin_loader) {
    comp.register_app({"com.brianssoftware.phone", "Phone", 0xFF34C759, 0, 0, 0, true});
    comp.register_app({"com.brianssoftware.safari", "SafariClean", 0xFF007AFF, 0, 0, 1, true});
    comp.register_app({"com.brianssoftware.messages", "Messages", 0xFF30D158, 0, 0, 2, true});
    comp.register_app({"com.brianssoftware.settings", "Settings", 0xFF8E8E93, 0, 0, 3, true});

    comp.register_app({"com.brianssoftware.files", "Files", 0xFF0A84FF, 0, 0, 0, false});
    comp.register_app({"com.brianssoftware.terminal", "Terminal", 0xFF1C1C1E, 0, 0, 1, false});
    comp.register_app({"com.brianssoftware.notes", "Notes", 0xFFFFD60A, 0, 0, 2, false});
    comp.register_app({"com.brianssoftware.maps", "Maps", 0xFF32ADE6, 0, 0, 3, false});
    comp.register_app({"com.brianssoftware.photos", "Photos", 0xFFFF9F0A, 0, 1, 0, false});
    comp.register_app({"com.brianssoftware.camera", "Camera", 0xFF636366, 0, 1, 1, false});
    comp.register_app({"com.brianssoftware.appstore", "OpenStore", 0xFF007AFF, 0, 1, 2, false});
    comp.register_app({"com.brianssoftware.health", "Health", 0xFFFF375F, 0, 1, 3, false});

    comp.register_app({"com.brianssoftware.music", "Music", 0xFFFF2D55, 1, 0, 0, false});
    comp.register_app({"com.brianssoftware.calendar", "Calendar", 0xFFFF3B30, 1, 0, 1, false});
    comp.register_app({"com.brianssoftware.clock", "Clock", 0xFFFF9500, 1, 0, 2, false});
    comp.register_app({"com.brianssoftware.activity", "Activity", 0xFF30D158, 1, 0, 3, false});
    comp.register_app({"com.brianssoftware.voicememos", "Voice Memos", 0xFFFF3B30, 1, 1, 0, false});

    for (const auto& app : comp.apps()) {
        loader.container_for(app.bundle_id);
    }

    sync_dynamic_plugins(comp, plugin_loader, std::filesystem::current_path() / "Applications");
}

void render_status_bar(bsios::TouchCompositor& comp, float width) {
    std::time_t now = std::time(nullptr);
    std::tm* local = std::localtime(&now);
    char time_buf[16];
    std::snprintf(time_buf, std::size(time_buf), "%02d:%02d", local->tm_hour, local->tm_min);

    ImGui::SetCursorPos(ImVec2(24.0f, 12.0f));
    ImGui::Text("%s", time_buf);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    float pill_w = 110.0f;
    float pill_h = 26.0f;
    float pill_x = win_pos.x + (width - pill_w) * 0.5f;
    float pill_y = win_pos.y + 8.0f;
    dl->AddRectFilled(ImVec2(pill_x, pill_y), ImVec2(pill_x + pill_w, pill_y + pill_h), IM_COL32(10, 10, 12, 255), 13.0f);

    const auto& tel = comp.hal().telemetry();
    char status_buf[64];
    std::snprintf(status_buf, std::size(status_buf), "%s  %.0f%%", tel.wifi_enabled ? "Wi-Fi" : "5G", tel.battery_percent);
    ImVec2 text_sz = ImGui::CalcTextSize(status_buf);
    ImGui::SetCursorPos(ImVec2(width - text_sz.x - 20.0f, 12.0f));
    ImGui::Text("%s", status_buf);
}

void render_live_banner(bsios::TouchCompositor& comp, float width) {
    const auto* banner = comp.active_banner();
    if (!banner || comp.active_overlay() == bsios::SystemOverlay::NotificationCenter) return;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    float bx = win_pos.x + 14.0f;
    float by = win_pos.y + 62.0f;
    float bw = width - 28.0f;
    float bh = 58.0f;
    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(22, 26, 36, 242), 16.0f);
    dl->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(95, 165, 255, 180), 16.0f, 0, 1.5f);

    ImGui::SetCursorPos(ImVec2(26.0f, 68.0f));
    ImGui::TextColored(ImVec4(0.45f, 0.80f, 1.0f, 1.0f), "%s", banner->title.c_str());
    ImGui::SetCursorPos(ImVec2(26.0f, 88.0f));
    ImGui::Text("%s", banner->body.c_str());

    ImGui::SetCursorPos(ImVec2(14.0f, 62.0f));
    if (ImGui::InvisibleButton("##LiveBannerTap", ImVec2(bw, bh))) {
        if (!banner->source_bundle.empty() && find_app_meta(comp, banner->source_bundle)) {
            comp.launch_app(banner->source_bundle);
        } else {
            comp.open_notification_center();
        }
    }
}

void render_lock_screen(bsios::TouchCompositor& comp, float width, float height) {
    std::time_t now = std::time(nullptr);
    std::tm* local = std::localtime(&now);
    char big_time[16];
    std::snprintf(big_time, std::size(big_time), "%02d:%02d", local->tm_hour, local->tm_min);

    ImGui::SetWindowFontScale(3.2f);
    ImVec2 sz = ImGui::CalcTextSize(big_time);
    ImGui::SetCursorPos(ImVec2((width - sz.x) * 0.5f, 110.0f - comp.lock_drag_offset() * 0.4f));
    ImGui::Text("%s", big_time);
    ImGui::SetWindowFontScale(1.0f);

    const char* sub = "BriansSoftwareiOS 1.4.0 • Voice Memos & Backups";
    ImVec2 sub_sz = ImGui::CalcTextSize(sub);
    ImGui::SetCursorPos(ImVec2((width - sub_sz.x) * 0.5f, 175.0f));
    ImGui::TextColored(ImVec4(0.85f, 0.88f, 0.95f, 0.9f), "%s", sub);

    ImGui::SetCursorPos(ImVec2((width - 180.0f) * 0.5f, height - 110.0f));
    if (ImGui::Button("Swipe Up / Tap to Unlock", ImVec2(180.0f, 38.0f))) {
        comp.unlock_device();
    }
}

void render_home_screen(bsios::TouchCompositor& comp, foundationclean::PortBus& ipc_bus, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();

    const float pad_x = 26.0f;
    const float start_y = 74.0f;
    const float icon_sz = 62.0f;
    const float col_step = (width - pad_x * 2.0f - icon_sz) / 3.0f;
    const float row_step = 96.0f;
    uint32_t page = comp.current_page();

    for (const auto& app : comp.apps()) {
        if (app.in_dock || app.grid_page != page) continue;
        float x = pad_x + app.col * col_step;
        float y = start_y + app.row * row_step;

        ImVec2 p0(win_pos.x + x, win_pos.y + y);
        ImVec2 p1(p0.x + icon_sz, p0.y + icon_sz);
        dl->AddRectFilled(p0, p1, app.accent_rgba, 15.0f);

        ImGui::SetCursorPos(ImVec2(x, y));
        ImGui::PushID(app.bundle_id.c_str());
        if (ImGui::InvisibleButton("##icon", ImVec2(icon_sz, icon_sz))) {
            ipc_bus.send_text("com.brianssoftware.springboard", "com.brianssoftware.kernel.ipc", "app.launch", app.bundle_id);
            comp.launch_app(app.bundle_id);
        }
        ImGui::PopID();

        ImVec2 lbl_sz = ImGui::CalcTextSize(app.display_name.c_str());
        ImGui::SetCursorPos(ImVec2(x + (icon_sz - lbl_sz.x) * 0.5f, y + icon_sz + 5.0f));
        ImGui::Text("%s", app.display_name.c_str());
    }

    float dock_h = 86.0f;
    float dock_y = height - dock_h - 24.0f;

    uint32_t pages = comp.total_pages();
    float dots_y = dock_y - 22.0f;
    float dots_w = pages * 16.0f;
    float dots_x0 = (width - dots_w) * 0.5f;
    for (uint32_t p = 0; p < pages; ++p) {
        ImU32 col = (p == page) ? IM_COL32(255, 255, 255, 240) : IM_COL32(255, 255, 255, 85);
        dl->AddCircleFilled(ImVec2(win_pos.x + dots_x0 + p * 16.0f + 6.0f, win_pos.y + dots_y + 6.0f), 4.0f, col);
        ImGui::SetCursorPos(ImVec2(dots_x0 + p * 16.0f, dots_y));
        ImGui::PushID(static_cast<int>(p + 900));
        if (ImGui::InvisibleButton("##pagedot", ImVec2(14.0f, 14.0f))) {
            comp.set_page(p);
        }
        ImGui::PopID();
    }

    dl->AddRectFilled(
        ImVec2(win_pos.x + 14.0f, win_pos.y + dock_y),
        ImVec2(win_pos.x + width - 14.0f, win_pos.y + dock_y + dock_h),
        IM_COL32(255, 255, 255, 42), 24.0f);

    for (const auto& app : comp.apps()) {
        if (!app.in_dock) continue;
        float x = pad_x + app.col * col_step;
        float y = dock_y + 12.0f;

        ImVec2 p0(win_pos.x + x, win_pos.y + y);
        ImVec2 p1(p0.x + icon_sz, p0.y + icon_sz);
        dl->AddRectFilled(p0, p1, app.accent_rgba, 15.0f);

        ImGui::SetCursorPos(ImVec2(x, y));
        ImGui::PushID(app.bundle_id.c_str());
        if (ImGui::InvisibleButton("##dock_icon", ImVec2(icon_sz, icon_sz))) {
            ipc_bus.send_text("com.brianssoftware.springboard", "com.brianssoftware.kernel.ipc", "app.launch", app.bundle_id);
            comp.launch_app(app.bundle_id);
        }
        ImGui::PopID();
    }
}

void render_spotlight(bsios::TouchCompositor& comp, const std::filesystem::path& sandbox_root, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    dl->AddRectFilled(win_pos, ImVec2(win_pos.x + width, win_pos.y + height), IM_COL32(12, 16, 26, 242));

    static std::array<char, 128> query_buf{};
    ImGui::SetCursorPos(ImVec2(16.0f, 64.0f));
    ImGui::PushItemWidth(width - 96.0f);
    ImGui::InputTextWithHint("##SpotlightQuery", "Search apps, plugins & notes...", query_buf.data(), query_buf.size());
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(64.0f, 0.0f))) {
        query_buf[0] = '\0';
        comp.open_spotlight();
        return;
    }

    std::string q = to_lower_copy(query_buf.data());
    ImGui::SetCursorPos(ImVec2(16.0f, 102.0f));
    ImGui::BeginChild("##SpotlightResults", ImVec2(width - 32.0f, height - 144.0f), true);

    ImGui::TextDisabled("APPLICATIONS");
    for (const auto& app : comp.apps()) {
        std::string name_l = to_lower_copy(app.display_name);
        std::string bid_l = to_lower_copy(app.bundle_id);
        if (!q.empty() && name_l.find(q) == std::string::npos && bid_l.find(q) == std::string::npos) {
            continue;
        }
        ImGui::PushID(app.bundle_id.c_str());
        if (ImGui::Selectable(app.display_name.c_str(), false)) {
            query_buf[0] = '\0';
            comp.launch_app(app.bundle_id);
        }
        ImGui::SameLine(width - 140.0f);
        ImGui::TextDisabled("Page %u", app.grid_page + 1);
        ImGui::PopID();
    }

    ImGui::Separator();
    ImGui::TextDisabled("SANDBOXED NOTES");
    std::filesystem::path notes_dir = sandbox_root / "com.brianssoftware.notes" / "Documents";
    std::error_code ec;
    if (std::filesystem::exists(notes_dir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(notes_dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            std::string fname = entry.path().filename().string();
            if (!q.empty() && to_lower_copy(fname).find(q) == std::string::npos) continue;
            if (ImGui::Selectable(fname.c_str(), false)) {
                query_buf[0] = '\0';
                comp.launch_app("com.brianssoftware.notes");
            }
        }
    }

    ImGui::EndChild();
}

void render_app_switcher(bsios::TouchCompositor& comp, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    dl->AddRectFilled(win_pos, ImVec2(win_pos.x + width, win_pos.y + height), IM_COL32(12, 16, 26, 235));

    ImGui::SetCursorPos(ImVec2(20.0f, 64.0f));
    ImGui::Text("App Switcher (%zu Recent)", comp.recent_apps().size());
    ImGui::SameLine(width - 80.0f);
    if (ImGui::SmallButton("Done")) {
        comp.go_home();
    }

    ImGui::SetCursorPos(ImVec2(16.0f, 96.0f));
    ImGui::BeginChild("##SwitcherCards", ImVec2(width - 32.0f, height - 140.0f), false);

    if (comp.recent_apps().empty()) {
        ImGui::TextDisabled("No recent apps. Open any app from Home Screen.");
    } else {
        auto recent_copy = comp.recent_apps();
        for (size_t i = 0; i < recent_copy.size(); ++i) {
            const auto& bid = recent_copy[i];
            const auto* meta = find_app_meta(comp, bid);
            const char* name = meta ? meta->display_name.c_str() : bid.c_str();
            uint32_t color = meta ? meta->accent_rgba : IM_COL32(60, 120, 220, 255);

            ImGui::PushID(static_cast<int>(i));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(28, 34, 48, 255));
            ImGui::BeginChild("##Card", ImVec2(width - 48.0f, 118.0f), true);

            ImVec2 cpos = ImGui::GetWindowPos();
            ImGui::GetWindowDrawList()->AddRectFilled(
                ImVec2(cpos.x + 12.0f, cpos.y + 12.0f),
                ImVec2(cpos.x + 36.0f, cpos.y + 36.0f),
                color, 6.0f);

            ImGui::SetCursorPos(ImVec2(46.0f, 15.0f));
            ImGui::Text("%s", name);
            ImGui::SameLine(width - 122.0f);
            if (ImGui::SmallButton("Close")) {
                comp.close_app_card(bid);
            }

            ImGui::SetCursorPos(ImVec2(14.0f, 46.0f));
            ImGui::TextDisabled("%s", bid.c_str());

            ImGui::SetCursorPos(ImVec2(14.0f, 76.0f));
            if (ImGui::Button("Resume App", ImVec2(width - 76.0f, 28.0f))) {
                comp.launch_app(bid);
            }

            ImGui::EndChild();
            ImGui::PopStyleColor();
            ImGui::PopID();
        }
    }

    ImGui::EndChild();
}

void render_notification_center(bsios::TouchCompositor& comp, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    dl->AddRectFilled(win_pos, ImVec2(win_pos.x + width, win_pos.y + height), IM_COL32(14, 18, 28, 240));

    ImGui::SetCursorPos(ImVec2(20.0f, 64.0f));
    ImGui::Text("Notification Center (%zu)", comp.notifications().size());
    ImGui::SameLine(width - 130.0f);
    if (ImGui::SmallButton("Clear")) {
        comp.clear_all_notifications();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Close")) {
        comp.open_notification_center();
    }

    ImGui::SetCursorPos(ImVec2(16.0f, 96.0f));
    ImGui::BeginChild("##NotifScroll", ImVec2(width - 32.0f, height - 140.0f), false);

    if (comp.notifications().empty()) {
        ImGui::TextDisabled("No notifications.");
    } else {
        auto copy = comp.notifications();
        for (size_t i = 0; i < copy.size(); ++i) {
            const auto& n = copy[i];
            ImGui::PushID(static_cast<int>(n.id));
            ImGui::BeginChild("##NotifCard", ImVec2(width - 48.0f, 76.0f), true);
            ImGui::TextColored(ImVec4(0.45f, 0.80f, 1.0f, 1.0f), "%s", n.title.c_str());
            ImGui::SameLine(width - 102.0f);
            if (ImGui::SmallButton("X")) {
                comp.dismiss_notification(n.id);
            }
            ImGui::TextWrapped("%s", n.body.c_str());
            ImGui::EndChild();
            ImGui::PopID();
        }
    }

    ImGui::EndChild();
}

void render_active_app(
    bsios::TouchCompositor& comp,
    bsios_apps::TerminalApp& term_app,
    bsios_apps::FilesApp& files_app,
    bsios_apps::NotesApp& notes_app,
    bsios_apps::MessagesApp& messages_app,
    bsios_apps::SafariCleanApp& safari_app,
    bsios_apps::CameraApp& camera_app,
    bsios_apps::PhotosApp& photos_app,
    bsios_apps::MapsApp& maps_app,
    bsios_apps::HealthApp& health_app,
    bsios_apps::MusicApp& music_app,
    bsios_apps::CalendarApp& calendar_app,
    bsios_apps::ClockApp& clock_app,
    bsios_apps::ActivityMonitorApp& activity_app,
    bsios_apps::VoiceMemosApp& memos_app,
    foundationclean::SandboxedBundleLoader& loader,
    foundationclean::DynamicBsAppLoader& plugin_loader,
    foundationclean::UserDefaultsClean& defaults,
    const std::filesystem::path& sandbox_root,
    float width,
    float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    dl->AddRectFilled(
        ImVec2(win_pos.x, win_pos.y + 42.0f),
        ImVec2(win_pos.x + width, win_pos.y + height),
        IM_COL32(20, 22, 28, 255));

    const auto& bid = comp.foreground_bundle_id();
    if (bid == "com.brianssoftware.terminal") { term_app.render(width, height); return; }
    if (bid == "com.brianssoftware.files") { files_app.render(width, height); return; }
    if (bid == "com.brianssoftware.notes") { notes_app.render(width, height); return; }
    if (bid == "com.brianssoftware.messages") { messages_app.render(width, height); return; }
    if (bid == "com.brianssoftware.safari") { safari_app.render(width, height); return; }
    if (bid == "com.brianssoftware.camera") { camera_app.render(width, height); return; }
    if (bid == "com.brianssoftware.photos") { photos_app.render(width, height); return; }
    if (bid == "com.brianssoftware.maps") { maps_app.render(width, height); return; }
    if (bid == "com.brianssoftware.health") { health_app.render(width, height); return; }
    if (bid == "com.brianssoftware.music") { music_app.render(width, height); return; }
    if (bid == "com.brianssoftware.calendar") { calendar_app.render(width, height); return; }
    if (bid == "com.brianssoftware.clock") { clock_app.render(width, height); return; }
    if (bid == "com.brianssoftware.activity") { activity_app.render(width, height); return; }
    if (bid == "com.brianssoftware.voicememos") { memos_app.render(width, height); return; }

    if (auto* plugin = plugin_loader.find_by_bundle_id(bid)) {
        const auto* desc = plugin->descriptor();
        if (desc && desc->on_render) {
            std::string container = loader.container_for(bid).string();
            foundationclean::BsAppHostContext ctx{
                bid.c_str(),
                container.c_str(),
                width,
                height,
                ImGui::GetCurrentContext()
            };
            desc->on_render(&ctx);
            return;
        }
    }

    ImGui::SetCursorPos(ImVec2(20.0f, 56.0f));
    ImGui::TextColored(ImVec4(0.35f, 0.75f, 1.0f, 1.0f), "Running App: %s", bid.c_str());
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(20.0f, 92.0f));
    if (bid == "com.brianssoftware.appstore") {
        ImGui::Text("OpenStore — Dynamic .bsapp Plugin Manager");
        ImGui::TextDisabled("Loaded .bsapp Plugins: %zu", plugin_loader.loaded_apps().size());
        if (ImGui::Button("Scan Applications/*.bsapp", ImVec2(width - 40.0f, 34.0f))) {
            size_t found = sync_dynamic_plugins(comp, plugin_loader, std::filesystem::current_path() / "Applications");
            comp.post_notification("com.brianssoftware.appstore", "OpenStore", "Scanned plugins (newly loaded: " + std::to_string(found) + ")");
        }
        ImGui::Separator();
        for (const auto& p : plugin_loader.loaded_apps()) {
            const auto* d = p->descriptor();
            if (!d) continue;
            ImGui::BulletText("%s (%s)", d->display_name, d->bundle_id);
            ImGui::SameLine();
            ImGui::PushID(d->bundle_id);
            if (ImGui::SmallButton("Open")) {
                comp.launch_app(d->bundle_id);
            }
            ImGui::PopID();
        }
    } else if (bid == "com.brianssoftware.settings") {
        auto& tel = comp.hal().telemetry();
        bool changed = false;
        changed |= ImGui::Checkbox("Wi-Fi", &tel.wifi_enabled);
        changed |= ImGui::Checkbox("Bluetooth", &tel.bluetooth_enabled);
        changed |= ImGui::Checkbox("Airplane Mode", &tel.airplane_mode);
        changed |= ImGui::SliderFloat("Display Brightness", &tel.brightness, 0.1f, 1.0f);
        changed |= ImGui::SliderFloat("Audio Volume", &tel.volume, 0.0f, 1.0f);
        if (changed) {
            defaults.set_bool("wifi_enabled", tel.wifi_enabled);
            defaults.set_bool("bluetooth_enabled", tel.bluetooth_enabled);
            defaults.set_bool("airplane_mode", tel.airplane_mode);
            defaults.set_double("brightness", tel.brightness);
            defaults.set_double("volume", tel.volume);
            defaults.save();
        }
        ImGui::Separator();
        ImGui::Text("Sandbox Backup & Restore");
        std::filesystem::path backups_dir = std::filesystem::current_path() / "backups";
        if (ImGui::Button("Backup Sandbox Now", ImVec2(170.0f, 32.0f))) {
            std::string bname;
            if (create_sandbox_backup(sandbox_root, backups_dir, bname)) {
                comp.post_notification("com.brianssoftware.settings", "System Backup", "Saved " + bname);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Restore Latest", ImVec2(150.0f, 32.0f))) {
            std::string rname;
            if (restore_latest_backup(sandbox_root, backups_dir, rname)) {
                comp.post_notification("com.brianssoftware.settings", "System Restore", "Restored " + rname);
            }
        }
        ImGui::Separator();
        if (ImGui::Button("Lock Screen", ImVec2(width - 40.0f, 32.0f))) {
            comp.lock_device();
        }
    } else if (bid == "com.brianssoftware.phone") {
        static std::array<char, 64> dial_buf{};
        ImGui::InputText("Number", dial_buf.data(), dial_buf.size());
        if (ImGui::Button("Place Clean-Room VoIP/Modem Call", ImVec2(260.0f, 36.0f))) {
            comp.hal().trigger_haptic(2);
            comp.post_notification("com.brianssoftware.phone", "Outgoing Call", std::string("Dialing ") + dial_buf.data());
        }
    } else {
        auto container = loader.container_for(bid);
        ImGui::TextWrapped("Sandboxed Container:\n%s", container.string().c_str());
    }
}

void render_control_center(bsios::TouchCompositor& comp, foundationclean::UserDefaultsClean& defaults, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    dl->AddRectFilled(win_pos, ImVec2(win_pos.x + width, win_pos.y + height), IM_COL32(15, 18, 24, 235));

    auto& tel = comp.hal().telemetry();
    ImGui::SetCursorPos(ImVec2(24.0f, 64.0f));
    ImGui::Text("Control Center");
    ImGui::SetCursorPos(ImVec2(24.0f, 96.0f));
    bool changed = false;
    changed |= ImGui::Checkbox("Wi-Fi", &tel.wifi_enabled);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Bluetooth", &tel.bluetooth_enabled);

    ImGui::SetCursorPos(ImVec2(24.0f, 136.0f));
    changed |= ImGui::SliderFloat("Brightness", &tel.brightness, 0.1f, 1.0f);
    ImGui::SetCursorPos(ImVec2(24.0f, 172.0f));
    changed |= ImGui::SliderFloat("Volume", &tel.volume, 0.0f, 1.0f);

    if (changed) {
        defaults.set_bool("wifi_enabled", tel.wifi_enabled);
        defaults.set_bool("bluetooth_enabled", tel.bluetooth_enabled);
        defaults.set_double("brightness", tel.brightness);
        defaults.set_double("volume", tel.volume);
        defaults.save();
    }

    ImGui::SetCursorPos(ImVec2(24.0f, 224.0f));
    if (ImGui::Button("Close Control Center", ImVec2(width - 48.0f, 36.0f))) {
        comp.toggle_control_center();
    }
}

void render_home_indicator(bsios::TouchCompositor& comp, float width, float height) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_pos = ImGui::GetWindowPos();
    float bar_w = 134.0f;
    float bar_h = 5.0f;
    float bar_x = win_pos.x + (width - bar_w) * 0.5f;
    float bar_y = win_pos.y + height - 13.0f;
    dl->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_w, bar_y + bar_h), IM_COL32(255, 255, 255, 210), 2.5f);

    ImGui::SetCursorPos(ImVec2((width - bar_w) * 0.5f, height - 26.0f));
    if (ImGui::InvisibleButton("##home_bar", ImVec2(bar_w, 24.0f))) {
        if (comp.active_overlay() == bsios::SystemOverlay::LockScreen) {
            comp.unlock_device();
        } else {
            comp.go_home();
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    bool headless = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            headless = true;
        }
    }

    std::filesystem::path sandbox_root = std::filesystem::current_path() / "sandbox_root";
    foundationclean::SandboxedBundleLoader bundle_loader(sandbox_root);
    foundationclean::DynamicBsAppLoader plugin_loader(bundle_loader);

    auto system_container = bundle_loader.container_for("com.brianssoftware.system");
    foundationclean::UserDefaultsClean defaults(system_container / "Library" / "Preferences" / "system_defaults.json");

    foundationclean::PortBus ipc_bus;
    ipc_bus.register_port("com.brianssoftware.kernel.ipc");
    ipc_bus.register_port("com.brianssoftware.springboard");

    bsios::SimulatorHAL hal;
    auto& tel = hal.telemetry();
    tel.wifi_enabled = defaults.get_bool("wifi_enabled", true);
    tel.bluetooth_enabled = defaults.get_bool("bluetooth_enabled", true);
    tel.airplane_mode = defaults.get_bool("airplane_mode", false);
    tel.brightness = static_cast<float>(defaults.get_double("brightness", 0.80));
    tel.volume = static_cast<float>(defaults.get_double("volume", 0.65));

    constexpr uint32_t kWidth = 393;
    constexpr uint32_t kHeight = 852;
    bsios::TouchCompositor compositor(kWidth, kHeight, 3.0f, hal);
    register_default_apps(compositor, bundle_loader, plugin_loader);

    auto photos_container = bundle_loader.container_for("com.brianssoftware.photos");
    bsios_apps::TerminalApp terminal_app;
    bsios_apps::FilesApp files_app;
    bsios_apps::NotesApp notes_app(bundle_loader.container_for("com.brianssoftware.notes"));
    bsios_apps::MessagesApp messages_app(bundle_loader.container_for("com.brianssoftware.messages"), ipc_bus);
    bsios_apps::SafariCleanApp safari_app(bundle_loader.container_for("com.brianssoftware.safari"));
    bsios_apps::CameraApp camera_app(photos_container, ipc_bus);
    bsios_apps::PhotosApp photos_app(photos_container);
    bsios_apps::MapsApp maps_app(bundle_loader.container_for("com.brianssoftware.maps"));
    bsios_apps::HealthApp health_app(bundle_loader.container_for("com.brianssoftware.health"), hal);
    bsios_apps::MusicApp music_app(hal, ipc_bus, !headless);
    bsios_apps::CalendarApp calendar_app(bundle_loader.container_for("com.brianssoftware.calendar"));
    bsios_apps::ClockApp clock_app(hal, ipc_bus);
    bsios_apps::ActivityMonitorApp activity_app(hal, compositor, plugin_loader, sandbox_root);
    bsios_apps::VoiceMemosApp memos_app(bundle_loader.container_for("com.brianssoftware.voicememos"), hal, ipc_bus, !headless);

    if (headless) {
        memos_app.start_recording();
        memos_app.stop_recording();
        std::string bname;
        create_sandbox_backup(sandbox_root, std::filesystem::current_path() / "backups", bname);
        compositor.unlock_device();
        compositor.launch_app("com.brianssoftware.voicememos");
        compositor.go_home();
        std::printf("[bsios_sim v1.4.0] Headless smoke test passed (apps=%zu, plugins=%zu, memos=%zu)\n",
                    compositor.apps().size(), plugin_loader.loaded_apps().size(), memos_app.memo_count());
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "BriansSoftwareiOS Simulator v1.4.0 (AGPL-3.0)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        static_cast<int>(kWidth), static_cast<int>(kHeight),
        SDL_WINDOW_ALLOW_HIGHDPI);

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                compositor.dispatch_touch({0, static_cast<float>(event.button.x), static_cast<float>(event.button.y), 1.0f, bsios::TouchPoint::Phase::Began});
            } else if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
                compositor.dispatch_touch({0, static_cast<float>(event.motion.x), static_cast<float>(event.motion.y), 1.0f, bsios::TouchPoint::Phase::Moved});
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                compositor.dispatch_touch({0, static_cast<float>(event.button.x), static_cast<float>(event.button.y), 0.0f, bsios::TouchPoint::Phase::Ended});
            }
        }

        while (auto msg = ipc_bus.receive("com.brianssoftware.kernel.ipc")) {
            std::string text(msg->payload.begin(), msg->payload.end());
            if (msg->topic == "message.sent") {
                compositor.post_notification(msg->sender_port, "Messages", text);
            } else if (msg->topic == "photo.captured") {
                photos_app.refresh_library();
                compositor.post_notification("com.brianssoftware.photos", "Camera Capture", "Saved " + text);
            } else if (msg->topic == "music.now_playing") {
                compositor.post_notification("com.brianssoftware.music", "Now Playing", text);
            } else if (msg->topic == "clock.timer_done") {
                compositor.post_notification("com.brianssoftware.clock", "Clock Timer", text);
            } else if (msg->topic == "memo.saved") {
                compositor.post_notification("com.brianssoftware.voicememos", "Voice Memos", "Saved " + text);
            }
        }

        compositor.tick(1.0 / 60.0);

        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(static_cast<float>(kWidth), static_cast<float>(kHeight)));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::Begin("##DeviceScreen", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoSavedSettings);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilledMultiColor(
            ImVec2(0, 0), ImVec2(static_cast<float>(kWidth), static_cast<float>(kHeight)),
            IM_COL32(28, 56, 118, 255), IM_COL32(72, 42, 134, 255),
            IM_COL32(18, 92, 148, 255), IM_COL32(14, 28, 68, 255));

        render_status_bar(compositor, static_cast<float>(kWidth));

        if (compositor.active_overlay() != bsios::SystemOverlay::LockScreen) {
            ImGui::SetCursorPos(ImVec2(16.0f, 34.0f));
            if (ImGui::SmallButton("Notifs")) {
                compositor.open_notification_center();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Switcher")) {
                compositor.open_app_switcher();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Search")) {
                compositor.open_spotlight();
            }
            ImGui::SetCursorPos(ImVec2(kWidth - 95.0f, 34.0f));
            if (ImGui::SmallButton("Control Ctr")) {
                compositor.toggle_control_center();
            }
        }

        switch (compositor.active_overlay()) {
            case bsios::SystemOverlay::LockScreen:
                render_lock_screen(compositor, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::HomeScreen:
                render_home_screen(compositor, ipc_bus, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::None:
                render_active_app(compositor, terminal_app, files_app, notes_app, messages_app, safari_app, camera_app, photos_app, maps_app, health_app, music_app, calendar_app, clock_app, activity_app, memos_app, bundle_loader, plugin_loader, defaults, sandbox_root, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::ControlCenter:
                render_control_center(compositor, defaults, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::AppSwitcher:
                render_app_switcher(compositor, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::NotificationCenter:
                render_notification_center(compositor, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
            case bsios::SystemOverlay::Spotlight:
                render_spotlight(compositor, sandbox_root, static_cast<float>(kWidth), static_cast<float>(kHeight));
                break;
        }

        render_live_banner(compositor, static_cast<float>(kWidth));
        render_home_indicator(compositor, static_cast<float>(kWidth), static_cast<float>(kHeight));

        ImGui::End();
        ImGui::PopStyleVar(2);

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
