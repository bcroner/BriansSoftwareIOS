// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"
#include "bsios/shell.hpp"
#include "foundationclean/foundationclean.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#if defined(__linux__)
#include <fcntl.h>
#include <sys/mount.h>
#include <unistd.h>
#endif

namespace {

void mount_early_filesystems() {
#if defined(__linux__)
    std::error_code ec;
    std::filesystem::create_directories("/proc", ec);
    std::filesystem::create_directories("/sys", ec);
    std::filesystem::create_directories("/dev", ec);
    std::filesystem::create_directories("/var/mobile/sandbox_root", ec);
    mount("proc", "/proc", "proc", 0, nullptr);
    mount("sysfs", "/sys", "sysfs", 0, nullptr);
    mount("devtmpfs", "/dev", "devtmpfs", 0, nullptr);
#endif
}

void paint_framebuffer_splash() {
#if defined(__linux__)
    int fb = open("/dev/fb0", O_WRONLY);
    if (fb >= 0) {
        uint32_t row[393];
        for (uint32_t x = 0; x < 393; ++x) {
            row[x] = 0xFF1C3876;
        }
        for (uint32_t y = 0; y < 852; ++y) {
            ssize_t written = write(fb, row, sizeof(row));
            (void)written;
        }
        close(fb);
    }
#endif
}

} // namespace

int main(int argc, char** argv) {
    bool dry_run = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--dry-run") == 0) {
            dry_run = true;
        }
    }

    if (!dry_run) {
        mount_early_filesystems();
    }

    std::printf("\n====================================================\n");
    std::printf("  BriansSoftwareiOS v0.6.0 (ARM64 Clean-Room Init)\n");
    std::printf("  License: GNU AGPL-3.0-or-later\n");
    std::printf("====================================================\n");

    std::filesystem::path sandbox = dry_run
        ? (std::filesystem::current_path() / "sandbox_root")
        : std::filesystem::path("/var/mobile/sandbox_root");

    foundationclean::SandboxedBundleLoader loader(sandbox);
    auto sys_dir = loader.container_for("com.brianssoftware.system");
    foundationclean::UserDefaultsClean defaults(sys_dir / "Library" / "Preferences" / "system_defaults.json");
    defaults.set_string("arch", "aarch64");
    defaults.set_string("os_version", "0.6.0");
    defaults.save();

    foundationclean::PortBus ipc_bus;
    ipc_bus.register_port("com.brianssoftware.kernel.ipc");
    ipc_bus.register_port("com.brianssoftware.springboard");

    bsios::SimulatorHAL hal;
    bsios::TouchCompositor compositor(393, 852, 3.0f, hal);
    compositor.register_app({"com.brianssoftware.phone", "Phone", 0xFF34C759, 0, 0, 0, true});
    compositor.register_app({"com.brianssoftware.safari", "SafariClean", 0xFF007AFF, 0, 0, 1, true});
    compositor.register_app({"com.brianssoftware.messages", "Messages", 0xFF30D158, 0, 0, 2, true});
    compositor.register_app({"com.brianssoftware.settings", "Settings", 0xFF8E8E93, 0, 0, 3, true});

    compositor.unlock_device();
    paint_framebuffer_splash();

    std::printf("[bsios_init] SpringBoard ready (%zu core apps, battery=%.0f%%, sandbox=%s)\n",
                compositor.apps().size(),
                hal.telemetry().battery_percent,
                sandbox.string().c_str());

    if (dry_run) {
        return 0;
    }

#if defined(__linux__)
    while (true) {
        compositor.tick(0.016);
        usleep(16000);
    }
#endif
    return 0;
}
