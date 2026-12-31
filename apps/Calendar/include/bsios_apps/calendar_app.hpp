// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class CalendarApp final : public uikitclean::App {
public:
    explicit CalendarApp(std::filesystem::path container_dir);

    // False when the date is not a real YYYY-MM-DD day or the title is blank.
    bool add_event(const std::string& date_str, const std::string& title);
    size_t event_count() const noexcept { return events_.size(); }
    void render(float width, float height) override;

private:
    struct Event {
        std::string date;
        std::string title;
    };
    void load_events();
    void save_events() const;

    std::filesystem::path events_file_;
    std::vector<Event> events_;
    int year_ = 2026, month_ = 1;
    std::string selected_;
    std::string title_;
};

} // namespace bsios_apps
