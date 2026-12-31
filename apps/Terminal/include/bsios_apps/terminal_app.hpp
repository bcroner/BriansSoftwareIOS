// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/child_process.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

// Built-in commands work on the bare device image, which ships no userland.
// Anything else goes to /bin/sh when there is one, without blocking the UI.
class TerminalApp final : public uikitclean::App {
public:
    TerminalApp(bsios::HardwareHAL& hal, std::filesystem::path start_dir);

    void execute(const std::string& cmd);
    bool busy() const noexcept { return proc_.running(); }
    const std::string& output() const noexcept { return scrollback_; }
    const std::filesystem::path& cwd() const noexcept { return cwd_; }
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    bool builtin(const std::vector<std::string>& args);
    void print(const std::string& text);

    bsios::HardwareHAL& hal_;
    std::filesystem::path home_, cwd_;
    std::string scrollback_, input_;
    std::vector<std::string> history_;
    foundationclean::ChildProcess proc_;
    size_t shown_ = 0; // bytes of proc_ output already printed
    bool scroll_to_end_ = false;
};

// Splits on spaces, honouring quotes and backslashes.
std::vector<std::string> split_command(const std::string& line);

} // namespace bsios_apps
