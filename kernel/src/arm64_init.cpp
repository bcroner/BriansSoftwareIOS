// SPDX-License-Identifier: AGPL-3.0-or-later
// /sbin/init of the device image: brings up Linux, then runs the phone UI on
// the framebuffer.
//
//   bsios_init --dry-run     no hardware: run the screen tour and exit
//
// Kernel command line: bsios.data=/dev/vda keeps app data on that ext4 disk.
// Without it, data lives in RAM and is lost at power-off.
// bsios.watch=<IPv4 address> is where the Watch app looks first.
// bsios.time=<unix time> sets the clock where there is no RTC driver.
#include "bsios/hal.hpp"
#include "bsios/linux_device.hpp"
#include "bsios/screen_tour.hpp"
#include "bsios/soft_renderer.hpp"
#include "bsios/system_ui.hpp"
#include "foundationclean/child_process.hpp"
#include "http_fetch.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <linux/kd.h>
#include <linux/rtc.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry_calculator();
extern "C" const foundationclean::BsAppDescriptor* bsios_plugin_entry_weather();

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

std::vector<const foundationclean::BsAppDescriptor*> builtin_plugins() {
    return {bsios_plugin_entry_calculator(), bsios_plugin_entry_weather()};
}

void mount_or_warn(const char* source, const char* target, const char* type, unsigned long flags = 0) {
    std::error_code ec;
    fs::create_directories(target, ec);
    if (mount(source, target, type, flags, nullptr) != 0 && errno != EBUSY) {
        std::printf("[bsios_init] mount %s: %s\n", target, std::strerror(errno));
    }
}

std::string boot_option(const std::string& name) {
    std::ifstream in("/proc/cmdline");
    for (std::string word; in >> word;) {
        if (word.starts_with(name + "=")) return word.substr(name.size() + 1);
    }
    return "";
}

// Drivers the kernel was not built with, in the order modules.load gives.
void load_modules() {
    const fs::path dir = "/lib/modules/bsios";
    std::ifstream list(dir / "modules.load");
    for (std::string name; std::getline(list, name);) {
        if (name.empty() || name[0] == '#') continue;
        int fd = open((dir / name).c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0 || syscall(SYS_finit_module, fd, "", 0) != 0) {
            if (errno != EEXIST) std::printf("[bsios_init] module %s: %s\n", name.c_str(), std::strerror(errno));
        }
        if (fd >= 0) close(fd);
    }
}

// Without this every file would be dated 1970. Sources: the hardware clock, or
// bsios.time=<seconds since 1970> for virtual machines without one.
void set_clock() {
    constexpr time_t kReleased = 1798675200; // 2026-12-31
    if (time(nullptr) > kReleased) return;   // the kernel already did it
    time_t now = 0;
    int fd = open("/dev/rtc0", O_RDONLY | O_CLOEXEC);
    rtc_time rt{};
    if (fd >= 0 && ioctl(fd, RTC_RD_TIME, &rt) == 0) {
        std::tm tm{};
        tm.tm_year = rt.tm_year;
        tm.tm_mon = rt.tm_mon;
        tm.tm_mday = rt.tm_mday;
        tm.tm_hour = rt.tm_hour;
        tm.tm_min = rt.tm_min;
        tm.tm_sec = rt.tm_sec;
        now = timegm(&tm);
    }
    if (fd >= 0) close(fd);
    if (now < kReleased) now = static_cast<time_t>(std::strtoll(boot_option("bsios.time").c_str(), nullptr, 10));
    timespec ts{now, 0};
    if (now < kReleased || clock_settime(CLOCK_REALTIME, &ts) != 0) std::printf("[bsios_init] No clock source: the time will be wrong\n");
}

void mount_data_disk() {
    std::string dev = boot_option("bsios.data");
    if (dev.empty()) {
        std::printf("[bsios_init] No bsios.data disk: app data will not survive a restart\n");
        return;
    }
    std::error_code ec;
    for (int i = 0; i < 30 && !fs::exists(dev, ec); ++i) usleep(100 * 1000);
    if (mount(dev.c_str(), "/var/mobile", "ext4", MS_NOSUID | MS_NODEV, nullptr) == 0) std::printf("[bsios_init] App data on %s\n", dev.c_str());
    else std::printf("[bsios_init] Cannot mount %s (%s): using RAM\n", dev.c_str(), std::strerror(errno));
}

void reap_orphans() {
    // Orphans are re-parented to PID 1. Only collect them while no ChildProcess
    // is waiting for its own child.
    if (foundationclean::ChildProcess::active_count() == 0) {
        while (waitpid(-1, nullptr, WNOHANG) > 0) {}
    }
}

[[noreturn]] void halt(const char* why) {
    std::printf("[bsios_init] %s\n", why);
    std::fflush(stdout);
    if (getpid() == 1) {
        sync();
        sleep(5);
        reboot(RB_POWER_OFF);
        while (true) pause(); // PID 1 must never exit
    }
    _exit(1);
}

int run_device() {
    bsios::Framebuffer fb;
    for (int i = 0; i < 100 && !fb.is_open(); ++i) {
        if (!fb.open()) usleep(100 * 1000);
    }
    if (!fb.is_open()) halt("No usable display at /dev/fb0. Powering off.");
    // Stop the kernel console from drawing over the UI.
    int tty = open("/dev/tty0", O_RDWR | O_CLOEXEC);
    if (tty >= 0) ioctl(tty, KDSETMODE, KD_GRAPHICS);

    bsios::EvdevInput input;
    std::printf("[bsios_init] Display %dx%d (scale %.2f), %zu input device(s)\n", fb.width(), fb.height(), fb.ui_scale(), input.scan());

    bsnet::set_transport(bsnet::Transport::BriansNet);
    ImGui::CreateContext();
    bsios::SystemUI::apply_theme();
    bsios::SoftRenderer renderer;
    renderer.attach();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(bsios::kScreenWidth, bsios::kScreenHeight);
    io.DisplayFramebufferScale = ImVec2(fb.ui_scale(), fb.ui_scale());

    bsios::LinuxDeviceHAL hal;
    mediaclean::AudioBackend no_audio;
    bsios::SystemUI::Config cfg;
    cfg.sandbox_root = "/var/mobile/sandbox_root";
    cfg.backups_dir = "/var/mobile/backups";
    cfg.builtin_plugins = builtin_plugins();
    cfg.on_screen_keyboard = true;
    cfg.watch_address = boot_option("bsios.watch");
    cfg.default_time_zone = "PST8PDT,M3.2.0,M11.1.0"; // an initramfs has no zone data
    bsios::SystemUI ui(cfg, hal, no_audio);

    double idle = 0.0;
    bsios::EvdevInput::Sink sink;
    sink.pointer = [&](bsios::TouchPoint::Phase phase, float nx, float ny) {
        float x = (nx * static_cast<float>(fb.width()) - static_cast<float>(fb.offset_x())) / fb.ui_scale();
        float y = (ny * static_cast<float>(fb.height()) - static_cast<float>(fb.offset_y())) / fb.ui_scale();
        idle = 0.0;
        if (ui.pointer(phase, x, y)) return;
        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
        io.AddMousePosEvent(x, y);
        if (phase == bsios::TouchPoint::Phase::Moved) return;
        io.AddMouseButtonEvent(0, phase == bsios::TouchPoint::Phase::Began);
        if (phase != bsios::TouchPoint::Phase::Began) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    };
    sink.key = [&](int code, bool down) {
        idle = 0.0;
        bsios::imgui_key_event(code, down);
    };
    sink.power = [&] {
        idle = 0.0;
        ui.power_key();
    };

    mediaclean::Image screen;
    auto last = Clock::now(), last_scan = last;
    bool announced = false;
    while (true) {
        // 60 Hz while in use, 10 Hz once nothing has been touched for a while.
        const auto frame_ms = idle < 3.0 ? 16 : 100;
        input.poll(sink, frame_ms);
        auto now = Clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        if (dt < 0.008) { // input arrived early: finish the frame interval
            usleep(static_cast<useconds_t>((0.008 - dt) * 1e6));
            now = Clock::now();
            dt = std::chrono::duration<double>(now - last).count();
        }
        last = now;
        idle += dt;
        if (now - last_scan > std::chrono::seconds(2)) {
            last_scan = now;
            input.scan();
            reap_orphans();
        }
        io.DeltaTime = static_cast<float>(std::max(dt, 0.001));
        ImGui::NewFrame();
        ui.frame(dt);
        ImGui::Render();
        if (renderer.render(ImGui::GetDrawData(), screen)) fb.blit(screen);
        if (!announced) {
            announced = true;
            std::printf("[bsios_init] SpringBoard ready (%zu apps, %zu plugins)\n", ui.compositor().apps().size(), ui.plugins().loaded_apps().size());
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (argc > 1 && std::strcmp(argv[1], "--dry-run") == 0) {
        std::printf("BriansSoftwareiOS %s ARM64 init, dry run\n", BSIOS_VERSION);
        return bsios::run_screen_tour({}, builtin_plugins(), argc > 2 ? argv[2] : "") ? 0 : 1;
    }
    if (getpid() != 1) {
        std::fprintf(stderr, "bsios_init is the device's PID 1. Use --dry-run to test it here.\n");
        return 2;
    }

    signal(SIGPIPE, SIG_IGN);
    reboot(RB_DISABLE_CAD);
    mount_or_warn("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC);
    mount_or_warn("sysfs", "/sys", "sysfs", MS_NOSUID | MS_NODEV | MS_NOEXEC);
    mount_or_warn("devtmpfs", "/dev", "devtmpfs", MS_NOSUID);
    mount_or_warn("tmpfs", "/tmp", "tmpfs", MS_NOSUID | MS_NODEV);
    std::error_code ec;
    fs::create_directories("/var/mobile", ec);
    // devtmpfs just hid the console the kernel opened for us, if there was one.
    if (fcntl(STDOUT_FILENO, F_GETFD) < 0) {
        int con = open("/dev/console", O_RDWR);
        if (con >= 0) {
            for (int fd = 0; fd < 3; ++fd) dup2(con, fd);
            if (con > 2) close(con);
        }
    }

    std::printf("\nBriansSoftwareiOS %s (ARM64)\nFree software under GNU AGPL-3.0-or-later\n\n", BSIOS_VERSION);
    load_modules();
    set_clock();
    mount_data_disk();
    return run_device();
}
