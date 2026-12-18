#pragma once

#include <cstdint>

namespace tracer {
enum class Mode : uint8_t { Outlet, Panel };

constexpr bool isReceive(Mode mode) { return mode == Mode::Panel; }
constexpr Mode nextMode(Mode mode) { return isReceive(mode) ? Mode::Outlet : Mode::Panel; }
constexpr Mode modeFromStorage(uint8_t receive) { return receive == 1 ? Mode::Panel : Mode::Outlet; }
constexpr uint32_t kRippleFreshMs = 450;
constexpr uint32_t kRippleFrameMs = 42;
constexpr uint8_t kRipplePositions = 27;
constexpr uint8_t kRippleWaves = 3;
constexpr uint8_t kRippleHidden = 255;
constexpr uint8_t nextRipplePhase(uint8_t phase) { return (phase + 1) % kRipplePositions; }
constexpr uint8_t outletWaveRadius(uint8_t phase, uint8_t wave) {
  return 5 + (phase + wave * (kRipplePositions / kRippleWaves)) % kRipplePositions;
}

// Map -120 to -60 dBm into a 48-pixel meter. A valid weak signal always fills one pixel.
constexpr uint8_t signalBarWidth(int dbm) {
  return dbm <= -120 ? 1 : dbm >= -60 ? 48 : 1 + ((dbm + 120) * 47) / 60;
}

static_assert(nextMode(Mode::Outlet) == Mode::Panel && nextMode(Mode::Panel) == Mode::Outlet,
              "Button alternates between two modes");
static_assert(modeFromStorage(1) == Mode::Panel && modeFromStorage(0) == Mode::Outlet,
              "Preserve the receive role from older firmware");
static_assert(outletWaveRadius(0, 0) == 5 && outletWaveRadius(1, 0) == 6 &&
              outletWaveRadius(0, 1) == 14 && outletWaveRadius(1, 1) == 15 &&
              outletWaveRadius(0, 2) == 23 && outletWaveRadius(1, 2) == 24,
              "Each wavefront advances one pixel");
static_assert(outletWaveRadius(26, 0) == 31 && nextRipplePhase(26) == 0 &&
              outletWaveRadius(18, 1) == 5 && outletWaveRadius(9, 2) == 5, "Wavelets repeat out of phase");
static_assert(signalBarWidth(-130) == 1 && signalBarWidth(-90) == 24 &&
              signalBarWidth(-60) == 48 && signalBarWidth(-25) == 48, "Meter clamps and scales");
}
