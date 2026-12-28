# BriansSoftwareiOS v1.0.0 Architecture

**BriansSoftwareiOS** is a clean-room mobile operating system and touch desktop environment licensed under **GNU AGPL-3.0-or-later**.

## 1. Kernel & Hardware Abstraction Layer (`kernel/`)
- `bsios::HardwareHAL` defines a uniform interface for battery telemetry, display brightness, audio volume, wireless toggles, haptics, and monotonic uptime.
- `kernel/src/hal_sim.cpp` backs the desktop SDL2 simulator.
- `kernel/src/hal_arm64.cpp` and `kernel/src/arm64_init.cpp` provide `/sbin/init` (PID 1) for ARM64 mobile hardware and QEMU (`virt` + `ramfb`), reading `/sys/class/power_supply` and `/sys/class/leds/vibrator`.

## 2. Touch Compositor & SpringBoard (`compositor/`)
- `bsios::TouchCompositor` manages touch gestures (`Began`, `Moved`, `Ended`), Lock Screen swipe-to-unlock, Home Screen grid and dock, App Switcher card carousel, Notification Center, and Control Center.
- Live 4.5-second notification banners are driven asynchronously by `foundationclean::PortBus`.

## 3. FoundationClean & UIKitClean (`frameworks/`)
- **FoundationClean**:
  - `PortBus`: Thread-safe named IPC message queues (`com.brianssoftware.kernel.ipc`, `com.brianssoftware.springboard`).
  - `SandboxedBundleLoader`: Provisions isolated per-app `Documents/`, `Library/Preferences/`, and `tmp/` directories.
  - `UserDefaultsClean`: Zero-dependency JSON key-value persistence.
  - `DynamicBsAppLoader`: POSIX `dlopen`/`dlsym` plugin loader for `.bsapp` bundles.
- **UIKitClean**: Clean-room `View`, `TableView`, and `NavigationController` stack primitives.

## 4. Built-In Sandboxed Applications (`apps/`)
- `Phone`, `SafariClean`, `Messages`, `Settings`, `Files`, `Terminal`, `Notes`, `Maps`, `Photos`, `Camera`, `OpenStore`, and `Health`.
