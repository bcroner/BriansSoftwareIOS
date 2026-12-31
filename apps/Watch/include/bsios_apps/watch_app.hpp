// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "uikitclean/app.hpp"
#include "watch_link.hpp"

namespace bsios_apps {

// Settings for the link to a watch running BriansSoftwareWatchOS.
class WatchApp final : public uikitclean::App {
public:
    explicit WatchApp(bsnet::WatchLink& link) : link_(link), address_(link.settings().address) {}

    void on_show() override { address_ = link_.settings().address; }
    void render(float width, float height) override;

private:
    bsnet::WatchLink& link_;
    std::string address_; // as typed; applied when the field is left
};

} // namespace bsios_apps
