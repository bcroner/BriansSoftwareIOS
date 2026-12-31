// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

struct ChatBubble {
    std::string sender;
    std::string text;
    bool outgoing = false;
};

// Loopback only: messages travel over the local PortBus, not to other devices.
class MessagesApp final : public uikitclean::App {
public:
    MessagesApp(std::filesystem::path container_dir, foundationclean::PortBus& ipc_bus);

    void send_message(const std::string& recipient, const std::string& text);
    const std::vector<ChatBubble>& thread() const noexcept { return thread_; }
    void render(float width, float height) override;

private:
    void load_history();
    void save_history() const;

    std::filesystem::path history_file_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<ChatBubble> thread_;
    std::string recipient_ = "BriansPhone Mesh";
    std::string compose_;
    bool scroll_to_end_ = true;
};

} // namespace bsios_apps
