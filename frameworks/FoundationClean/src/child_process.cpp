// SPDX-License-Identifier: AGPL-3.0-or-later
#include "foundationclean/child_process.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace foundationclean {

namespace {
int g_active = 0;
} // namespace

int ChildProcess::active_count() noexcept { return g_active; }

bool ChildProcess::launch(const std::function<int(int)>& child, double timeout_sec, size_t max_output) {
    cancel();
    output_.clear();
    exit_code_ = -1;
    timed_out_ = truncated_ = false;
    max_output_ = max_output;

    int fds[2];
    if (pipe(fds) != 0) return false;
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[0], F_SETFL, O_NONBLOCK);

    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return false;
    }
    if (pid == 0) {
        setpgid(0, 0); // own group, so cancel() also reaches grandchildren
        close(fds[0]);
        _exit(child(fds[1]));
    }
    setpgid(pid, pid);
    close(fds[1]);
    pid_ = pid;
    fd_ = fds[0];
    ++g_active;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<long long>(timeout_sec * 1000.0));
    return true;
}

bool ChildProcess::start(const std::vector<std::string>& argv, const std::string& cwd, double timeout_sec, size_t max_output) {
    if (argv.empty()) return false;
    std::vector<char*> args;
    for (const auto& a : argv) args.push_back(const_cast<char*>(a.c_str()));
    args.push_back(nullptr);
    const char* dir = cwd.empty() ? nullptr : cwd.c_str();
    char** av = args.data();
    return launch([av, dir](int out) {
        int null_fd = open("/dev/null", O_RDONLY);
        if (null_fd >= 0) dup2(null_fd, STDIN_FILENO);
        dup2(out, STDOUT_FILENO);
        dup2(out, STDERR_FILENO);
        if (out > STDERR_FILENO) close(out);
        if (dir && chdir(dir) != 0) return 126;
        signal(SIGPIPE, SIG_DFL);
        execvp(av[0], av);
        return 127;
    }, timeout_sec, max_output);
}

bool ChildProcess::start_function(std::function<int(int)> fn, double timeout_sec, size_t max_output) {
    return launch(fn, timeout_sec, max_output);
}

void ChildProcess::finish(int status) {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    pid_ = -1;
    --g_active;
    if (WIFEXITED(status)) exit_code_ = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) exit_code_ = 128 + WTERMSIG(status);
}

bool ChildProcess::poll() {
    if (pid_ <= 0) return false;

    int status = 0;
    pid_t r = waitpid(pid_, &status, WNOHANG); // before draining: nothing written after exit is missed
    char buf[4096];
    while (true) {
        ssize_t n = read(fd_, buf, sizeof(buf));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        size_t room = max_output_ - output_.size();
        output_.append(buf, std::min(static_cast<size_t>(n), room));
        if (static_cast<size_t>(n) >= room) {
            truncated_ = true;
            if (r == 0) {
                kill(-pid_, SIGKILL);
                kill(pid_, SIGKILL);
                waitpid(pid_, &status, 0);
                r = pid_;
            }
            break;
        }
    }
    if (r == pid_ || (r < 0 && errno == ECHILD)) {
        finish(status);
        if (truncated_) exit_code_ = 0;
        return true;
    }
    if (std::chrono::steady_clock::now() > deadline_) {
        kill(-pid_, SIGKILL);
        kill(pid_, SIGKILL);
        waitpid(pid_, &status, 0);
        finish(status);
        timed_out_ = true;
        return true;
    }
    return false;
}

void ChildProcess::cancel() {
    if (pid_ <= 0) return;
    int status = 0;
    kill(-pid_, SIGKILL);
    kill(pid_, SIGKILL);
    waitpid(pid_, &status, 0);
    finish(status);
}

} // namespace foundationclean
