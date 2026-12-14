#pragma once
#include <stdint.h>

// near / far detection and the "wait" gate, as pure logic (no Arduino) so it can be tested on a pc
// (tools/presence_test.cpp). fed the ultrasonic median distance at ~50 hz.
//
// someone arrives the moment the distance drops below nearCm. they stay present while closer than
// nearCm + hystCm, and are gone once beyond that for goneMs.

struct PresenceParams {
  float nearCm, hystCm;
  uint32_t goneMs;       // out of range this long to count as gone
  uint32_t minVisitMs;   // visits at least this long are worth a goodbye
};

enum class PresenceEvent : uint8_t { None, Arrived, LeftEarly, LeftAfterVisit };

class Presence {
 public:
  explicit Presence(const PresenceParams& params) : params_(params) {}

  PresenceEvent update(uint32_t now, float cm) {
    if (!present_) {
      if (cm >= params_.nearCm) return PresenceEvent::None;
      present_ = true;
      arrivedAt_ = lastSeenAt_ = now;
      return PresenceEvent::Arrived;
    }
    if (cm < params_.nearCm + params_.hystCm) {
      lastSeenAt_ = now;
      return PresenceEvent::None;
    }
    if (now - lastSeenAt_ < params_.goneMs) return PresenceEvent::None;

    present_ = false;
    const bool longVisit = lastSeenAt_ - arrivedAt_ >= params_.minVisitMs;
    return longVisit ? PresenceEvent::LeftAfterVisit : PresenceEvent::LeftEarly;
  }

  bool present() const { return present_; }

 private:
  PresenceParams params_;
  bool present_ = false;
  uint32_t arrivedAt_ = 0, lastSeenAt_ = 0;
};

// decides whether a departure gets a "wait": a lucky roll, and not within the cooldown of the last one.
class WaitGate {
 public:
  explicit WaitGate(uint32_t cooldownMs) : cooldownMs_(cooldownMs) {}

  bool tryPlay(uint32_t now, bool luckyRoll) {
    if (!luckyRoll) return false;
    if (played_ && now - playedAt_ < cooldownMs_) return false;
    played_ = true;
    playedAt_ = now;
    return true;
  }

 private:
  uint32_t cooldownMs_;
  uint32_t playedAt_ = 0;
  bool played_ = false;
};
