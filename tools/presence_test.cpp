// host test for src/presence.h:  g++ -std=c++17 -Isrc tools/presence_test.cpp -o /tmp/presence_test && /tmp/presence_test
#include <cstdio>
#include "presence.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, msg); fails++; } } while (0)

struct Sim {
  Presence presence{PresenceParams{90, 15, 1500, 3000}};
  uint32_t now = 1000;
  int arrivals = 0, earlyLeaves = 0, visitLeaves = 0;
  // hold distance cm for ms, stepping 20 ms
  void hold(float cm, uint32_t ms) {
    for (uint32_t i = 0; i < ms; i += 20, now += 20) {
      const PresenceEvent event = presence.update(now, cm);
      arrivals += event == PresenceEvent::Arrived;
      earlyLeaves += event == PresenceEvent::LeftEarly;
      visitLeaves += event == PresenceEvent::LeftAfterVisit;
    }
  }
};

int main() {
  {  // arrival is immediate below the threshold, and only there
    Sim s; s.hold(999, 2000); s.hold(91, 2000);
    CHECK(!s.presence.present(), "nobody beyond 90 cm");
    s.hold(89, 20);
    CHECK(s.presence.present() && s.arrivals == 1, "arrived below 90 cm");
  }
  {  // hysteresis: up to 105 cm still counts as near
    Sim s; s.hold(50, 1000); s.hold(104, 5000);
    CHECK(s.presence.present() && s.arrivals == 1, "still near at 104 cm");
  }
  {  // a real visit: present over 3 s, then gone 1.5 s
    Sim s; s.hold(50, 3500); s.hold(150, 1400);
    CHECK(s.visitLeaves == 0, "not gone yet at 1.4 s");
    s.hold(150, 300);
    CHECK(s.visitLeaves == 1 && s.earlyLeaves == 0, "left after a visit");
  }
  {  // a short visit is reported as such, so it gets no "wait"
    Sim s; s.hold(50, 2000); s.hold(999, 3000);
    CHECK(s.earlyLeaves == 1 && s.visitLeaves == 0, "2 s visit is not a real one");
  }
  {  // brief dropouts don't end a visit
    Sim s; s.hold(50, 2000); s.hold(999, 1000); s.hold(50, 2000);
    CHECK(s.arrivals == 1 && s.earlyLeaves + s.visitLeaves == 0, "1 s dropout ignored");
  }
  {  // the line gate needs a lucky roll and respects the cooldown
    LineGate gate(180000);
    CHECK(!gate.tryPlay(1000, false), "unlucky roll");
    CHECK(gate.tryPlay(2000, true), "first lucky roll plays");
    CHECK(!gate.tryPlay(181000, true), "still cooling down");
    CHECK(gate.tryPlay(182000, true), "plays again after 3 min");
  }
  {  // lines never repeat back to back, and all of them get used
    NoRepeatPicker picker(4);
    int last = -1, seen = 0;
    for (uint32_t roll = 0; roll < 200; roll++) {
      const int i = picker.next(roll * 7 + roll / 3);
      CHECK(i != last && i < 4, "no immediate repeat");
      seen |= 1 << i;
      last = i;
    }
    CHECK(seen == 0xF, "every line gets picked");
  }
  {  // calibrated thresholds take effect, and bad pairs are refused
    Sim s;
    s.presence.setThresholds({40, 60});
    s.hold(45, 1000);
    CHECK(!s.presence.present(), "45 cm is outside a 40 cm threshold");
    s.hold(39, 20); s.hold(59, 3000);
    CHECK(s.presence.present(), "59 cm is inside the hysteresis");
    s.hold(61, 2000);
    CHECK(!s.presence.present(), "gone past 60 cm");
    CHECK(!(Thresholds{100, 102}).valid(), "gap too small");
    CHECK(!(Thresholds{100, 80}).valid(), "exit inside enter");
    CHECK((Thresholds{120, 135}).valid(), "defaults are fine");
  }
  printf(fails ? "\n%d FAILED\n" : "all presence tests passed\n", fails);
  return fails ? 1 : 0;
}
