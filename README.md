# BriansSoftwareiOS

A clean-room, open-source mobile operating system. The same phone interface runs in a desktop simulator and as PID 1 on an ARM64 Linux kernel, where it draws straight to the framebuffer and reads the touchscreen itself.

![Lock screen, home screen, Calculator, Music and Settings](docs/images/screens.jpg)

It is not iOS and does not run iOS apps. "Clean-room" means it is written from open specifications, with no proprietary code, headers or artwork.

## Run the simulator

Needs CMake 3.20+, a C++20 compiler and SDL2 (`brew install sdl2`, or `apt install libsdl2-dev`).

```bash
git clone --recurse-submodules https://github.com/bcroner/BriansSoftwareiOS.git
cd BriansSoftwareiOS
cmake -B build
cmake --build build -j
./build/bsios_sim
```

App data goes to `sandbox_root/` in the current directory; `--data-dir` moves it.

| Gesture (click and drag) | Does |
|---|---|
| Swipe up on the lock screen | Unlock |
| Swipe up from the bottom edge | Home |
| The same, holding for a moment | Open apps |
| Swipe left or right on the home screen | Change page |
| Swipe down on the home screen | Search |
| Pull down from the top left / top right | Notifications / Control Center |
| F12 | Power key |

## Boot the device image

```bash
# macOS
brew install qemu zig zstd e2fsprogs
# Debian / Ubuntu
sudo apt install g++-aarch64-linux-gnu qemu-system-arm zstd e2fsprogs

./scripts/run_qemu_arm64.sh
```

The first run downloads an Ubuntu ARM64 kernel (about 105 MB, checked against fixed hashes), builds the image and creates a data disk in `dist/`.

On the device, SafariClean and the `net` and `nslookup` commands use [BriansSoftwareNet](https://github.com/bcroner/BriansSoftwareNet) for DHCP, ARP, DNS and TCP.

<img src="docs/images/device-web.png" width="280" alt="SafariClean on the ARM64 image showing a test page fetched by BriansSoftwareNet">

## Connect a watch

The Watch app sends notifications, the time and time zone, and heart rate and activity from Health to [BriansSoftwareWatchOS](https://github.com/bcroner/BriansSoftwareWatchOS).

1. Start the watch with its `scripts/run_qemu.sh`, on the same computer.
2. Start the simulator or the device image, open Watch on the second home page, and turn on "Connect to my watch". The address is already filled in.
3. Tap "Send a Test".

For a watch elsewhere, enter its IPv4 address (`address:port` if it is not on port 5555). Messages are single UDP datagrams, unencrypted and unconfirmed: the phone can tell that nothing is listening, but not that a message was read.

## What works, and what does not yet

| | Simulator | ARM64 device |
|---|---|---|
| Shell, all 18 apps, backups, plugins | Yes | Yes; built-in plugins only (the image is static) |
| Web pages | HTTP and HTTPS, as readable text | HTTP on port 80 only: BriansSoftwareNet has no TLS |
| Map tiles | Yes (OpenStreetMap) | No, they need HTTPS; tiles already saved are shown |
| Sound and microphone | Yes | No audio driver |
| Camera | Test scene | Test scene |
| Watch link | Yes | Yes |
| Calls, messages to other phones | No | No modem driver; Messages is a local loopback |
| Wi-Fi and Bluetooth switches | Interface only | Interface only; networking is wired Ethernet |
| Weather | Sample data | Sample data |

It has been booted in QEMU, not on a physical phone. Hardware needs a kernel with drivers for its own display and touchscreen.

App containers keep each app's files apart, but they are a convention, not a security boundary: plugins run inside the system process.

## Develop

```bash
ctest --test-dir build --output-on-failure    # unit, UI and screen tests, no display needed
./build/bsios_sim --screenshots shots         # a PNG of every screen
python3 scripts/qemu_smoke.py                 # boot the image and use it by touch
```

- [Architecture](docs/ARCHITECTURE.md)
- [Writing a plugin](docs/PLUGIN_SDK.md) in C, C++, Rust or Swift

## License

Copyright (C) 2026 Brian Croner / Brians Software. GNU Affero General Public License v3.0 or later (`AGPL-3.0-or-later`).

Bundled third-party code: [Dear ImGui](ThirdParty/imgui) (MIT) and the Roboto Medium font (Apache 2.0).
