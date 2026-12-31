// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <chrono>
#include <functional>
#include <string>
#include <sys/types.h>
#include <vector>

namespace foundationclean {

// Runs work outside the UI process and collects its output without blocking a
// frame. Commands are passed as argv, never through a shell, unless the caller
// explicitly runs one.
class ChildProcess {
public:
    ChildProcess() = default;
    ~ChildProcess() { cancel(); }
    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;

    bool start(const std::vector<std::string>& argv, const std::string& cwd, double timeout_sec, size_t max_output);
    // Forks and runs `fn(output_fd)`; its return value is the exit code. Only
    // for single-threaded hosts (the ARM64 init), since it runs C++ after fork.
    bool start_function(std::function<int(int)> fn, double timeout_sec, size_t max_output);

    // Drains output. Returns true once, on the call that sees it finish.
    bool poll();
    void cancel();

    bool running() const noexcept { return pid_ > 0; }
    const std::string& output() const noexcept { return output_; }
    int exit_code() const noexcept { return exit_code_; }
    bool timed_out() const noexcept { return timed_out_; }
    bool truncated() const noexcept { return truncated_; }

    // Number of live children, so PID 1 knows when it may reap orphans.
    static int active_count() noexcept;

private:
    bool launch(const std::function<int(int)>& child, double timeout_sec, size_t max_output);
    void finish(int status);

    pid_t pid_ = -1;
    int fd_ = -1;
    size_t max_output_ = 0;
    std::chrono::steady_clock::time_point deadline_{};
    std::string output_;
    int exit_code_ = -1;
    bool timed_out_ = false;
    bool truncated_ = false;
};

} // namespace foundationclean
