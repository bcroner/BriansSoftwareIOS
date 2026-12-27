// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class CalendarApp {
public:
    explicit CalendarApp(std::filesystem::path container_dir);
    void add_event(const std::string& date_str, const std::string& title);
    size_t event_count() const noexcept { return events_.size(); }
    void render(float width, float height);

private:
    void load_events();
    void save_events() const;

    std::filesystem::path events_file_;
    std::vector<std::string> events_;
    std::array<char, 32> date_buf_{};
    std::array<char, 128> title_buf_{};
};

} // namespace bsios_apps
