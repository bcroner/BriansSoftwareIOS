// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

namespace bsios_apps {

class TerminalApp {
public:
    TerminalApp();
    void execute(const std::string& cmd);
    void render(float width, float height);

private:
    char input_buf_[512]{};
    std::string cwd_;
    std::vector<std::string> scrollback_;
};

} // namespace bsios_apps
