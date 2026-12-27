// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"
#include <chrono>

namespace bsios {

namespace {
uint64_t now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
} // namespace

SimulatorHAL::SimulatorHAL() : start_epoch_ms_(now_ms()) {}

void SimulatorHAL::trigger_haptic(uint8_t /*intensity*/) {}

uint64_t SimulatorHAL::uptime_ms() const noexcept {
    return now_ms() - start_epoch_ms_;
}

} // namespace bsios
