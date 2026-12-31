// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

// Dialer and call log. There is no modem driver, so a call is recorded as an
// attempt and the UI says why it did not connect.
class PhoneApp final : public uikitclean::App {
public:
    PhoneApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal);

    bool dial(const std::string& number); // false: not a phone number
    const std::vector<std::string>& log() const noexcept { return log_; }
    void render(float width, float height) override;

private:
    std::filesystem::path log_file_;
    bsios::HardwareHAL& hal_;
    std::string number_, status_;
    std::vector<std::string> log_; // newest first
};

} // namespace bsios_apps
