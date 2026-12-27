# BriansSoftwareIOS (`bcroner/BriansSoftwareIOS`)

A clean-room, open-source mobile operating system and touch desktop environment built from scratch and licensed under **GNU AGPL-3.0-or-later**.

## Architecture Pillars
- **Clean-Room Implementation:** Zero proprietary code, headers, or reverse-engineered binaries. Built exclusively against open specifications.
- **Touch-First Compositor (`compositor/`):** Hardware-accelerated spring-physics home grid, gesture navigation bar, Notification Center, and Control Center.
- **UIKitClean (`frameworks/UIKitClean`):** Declarative and imperative C++20/Swift-compatible mobile UI toolkit with multi-touch gesture recognizers.
- **BriansTriadOS & BriansPhone Ready:** Targets ARM64 mobile SoCs, RISC-V boards, and desktop QEMU simulation.

## Quick Start (Desktop Simulator)
```bash
mkdir build && cd build
cmake .. -DBSIOS_BUILD_SIMULATOR=ON
cmake --build . -j\$(sysctl -n hw.ncpu 2>/dev/null || nproc)
./bsios_sim
```

## License
Copyright (C) 2026 Brian Croner / Brians Software.  
Licensed under the **GNU Affero General Public License v3.0 or later** (`AGPL-3.0-or-later`).
