// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/foundationclean.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

struct ChatBubble {
    std::string sender;
    std::string text;
    bool outgoing = false;
};

class MessagesApp {
public:
    MessagesApp(std::filesystem::path container_dir, foundationclean::PortBus& ipc_bus);
    void send_message(const std::string& recipient, const std::string& text);
    void render(float width, float height);

private:
    void load_history();
    void save_history() const;

    std::filesystem::path history_file_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<ChatBubble> thread_;
    char recipient_buf_[64] = "BriansPhone Mesh";
    char compose_buf_[256]{};
};

} // namespace bsios_apps
