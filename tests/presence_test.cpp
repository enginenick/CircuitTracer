#include "../CircuitTracer/Mode.h"
#include <assert.h>
#include <stdint.h>
#include "../CircuitTracer/Presence.h"
#include "../CircuitTracer/Battery.h"
#include "../CircuitTracer/PowerButton.h"
using namespace tracer;

int main() {
  static_assert(batteryBars(2000) == -1 && batteryBars(4400) == -1);
  static_assert(batteryBars(3549) == 0 && batteryBars(3550) == 1);
  static_assert(batteryBars(3750) == 2 && batteryBars(3950) == 3);
  const uint64_t local = 0x0123456789abULL;
  const uint64_t remote = 0xcdef01234567ULL;
  uint8_t pkt[kPacketSize]{};
  encode(remote, pkt);
  assert(decode(pkt, sizeof(pkt)) == remote);
  assert(decode(pkt, sizeof(pkt) - 1) == 0);
  pkt[3]++;
  assert(decode(pkt, sizeof(pkt)) == 0);
  Presence p;
  assert(p.peers(0) == 0);
  p.observe(local, local, 0);
  p.observe(0, local, 0);
  assert(p.peers(0) == 0);
  p.observe(remote, local, 0);
  assert(p.peers(kExpiryMs - 1) == 1);
  assert(p.peers(kExpiryMs) == 0);
  p.observe(remote, local, 3010);
  p.observe(remote, local, 3020);
  p.observe(1, local, 3030);
  assert(p.peers(3030) == 2);
  assert(p.peers(3020 + kExpiryMs) == 1);
  assert(p.peers(3030 + kExpiryMs) == 0);
  p.observe(remote, local, UINT32_MAX - 99);
  assert(p.peers(kExpiryMs - 101) == 1);
  assert(p.peers(kExpiryMs - 100) == 0);
  // Model two powered boards + two consecutive dropped packets, then a real outage.
  Presence panel, outlet;
  uint8_t a[kPacketSize]{}, b[kPacketSize]{};
  encode(local, a);
  encode(remote, b);
  for (uint32_t t = 0; t <= 3 * kHeartbeatMaxMs; t += kHeartbeatMaxMs) {
    outlet.observe(decode(a, sizeof(a)), remote, t);
    if (t == 0 || t == 3 * kHeartbeatMaxMs) panel.observe(decode(b, sizeof(b)), local, t);
    assert(panel.peers(t) == 1 && outlet.peers(t) == 1);
  }
  const uint32_t lostAt = 3 * kHeartbeatMaxMs + kExpiryMs;
  assert(panel.peers(lostAt - 1) == 1);
  assert(panel.peers(lostAt) == 0);
  panel.observe(decode(b, sizeof(b)), local, lostAt + 200);
  assert(panel.peers(lostAt + 200) == 1);
  PowerButton gesture;
  assert(gesture.update(true, true, 100) == ButtonAction::None);
  assert(gesture.update(false, false, 180) == ButtonAction::ToggleMode);
  assert(gesture.update(true, true, 500) == ButtonAction::None);
  assert(gesture.countdown(1499) == 0 && gesture.countdown(1500) == 30 && gesture.countdown(1600) == 29);
  assert(gesture.countdown(2500) == 20 && gesture.countdown(3500) == 10 && gesture.countdown(4499) == 1 && gesture.countdown(4500) == 0);
  assert(gesture.update(false, false, 4499) == ButtonAction::None);
  assert(gesture.countdown(4500) == 0);
  assert(gesture.update(true, true, 7000) == ButtonAction::None);
  assert(gesture.update(true, false, 11000) == ButtonAction::None);
  assert(gesture.update(false, false, 11030) == ButtonAction::None);
  assert(gesture.update(true, true, UINT32_MAX - 999) == ButtonAction::None);
  assert(gesture.countdown(0) == 30);
  assert(gesture.update(true, true, 2999) == ButtonAction::None);
  assert(gesture.update(true, true, 3000) == ButtonAction::Sleep);
  assert(gesture.update(true, true, 3100) == ButtonAction::None);
  return 0;
}
