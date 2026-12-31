# Architecture

```
 bsios_sim (SDL2 window)      bsios_init (PID 1)        tests, --headless
        |                  framebuffer + evdev               |
        +------------------------+---------------------------+
                                 |
                        bsios::SystemUI          compositor/
            shell, overlays, on-screen keyboard, apps, plugins
                                 |
     +------------+--------------+-------------+--------------+
 UIKitClean   MediaClean   FoundationClean   HardwareHAL   bsnet::HttpFetch
```

`SystemUI` is the whole phone and knows nothing about windows or devices. A host owns the ImGui context, forwards input to `SystemUI::pointer`, and calls `SystemUI::frame` between `NewFrame` and `Render`. It always works in 393 x 852 points; hosts scale.

## Kernel layer (`kernel/`)

- `HardwareHAL`: battery, brightness, haptics, power. `SimulatorHAL` is inert. `LinuxDeviceHAL` uses sysfs, and takes the sysfs path as a parameter so tests can fake it.
- `Framebuffer`: `/dev/fb0` in 16, 24 or 32 bpp. It re-applies the video mode on opening, because kernels that defer the console otherwise leave the panel off.
- `EvdevInput`: touchscreens (multitouch protocol B), tablets, mice, keyboards and the power key, with hot-plug.
- `arm64_init.cpp`: mounts filesystems, loads the drivers listed in `/lib/modules/bsios/modules.load`, sets the clock, mounts the data disk, then runs the UI. Orphaned processes are reaped.

Kernel options: `bsios.data=/dev/vda` (ext4 disk for app data; without it data is lost at power-off) and `bsios.time=<unix time>` (when there is no RTC driver).

## Compositor (`compositor/`)

- `TouchCompositor`: the state machine for locking, gestures, pages, recents and notifications. Pure logic, no drawing.
- `SoftRenderer`: draws ImGui output on the CPU, and skips frames where nothing changed.
- `OnScreenKeyboard`: hit-tests itself, because pressing an ImGui widget would take focus from the field being typed into. Keys typed while a field is refocusing are held, not dropped.

## Frameworks (`frameworks/`)

- **FoundationClean**: JSON settings, atomic file writes, per-app containers, backups, the `PortBus` message queues, plugin loading, and `ChildProcess` for work that must not block a frame.
- **MediaClean**: PNG and PPM, WAV, and the `AudioBackend` interface (SDL in the simulator, silent on the device).
- **UIKitClean**: the `App` interface, tables, navigation, text fields and textures.

## Networking (`src/`)

`HttpFetch` runs each request in a child process. The simulator uses the host's `curl`, passing the address as one argument so that nothing in it can reach a shell. The device uses BriansSoftwareNet over a raw Ethernet socket: that stack busy-waits, so a child with a deadline keeps the UI responsive and PID 1 safe. `ios_net_bridge` rejects malformed names and paths before a child is spent on them.

`WatchLink` sends the watch single UDP datagrams the same two ways: a non-blocking socket in the simulator, a child running BriansSoftwareNet on the device. `SystemUI` feeds it every new notification and the Health app's numbers.

## Apps

Each app is a `uikitclean::App` under `apps/`. `update` runs every frame, even in the background, which is what keeps timers, alarms and downloads going. Settings and OpenStore live in `system_ui.cpp` because they drive the system itself.
