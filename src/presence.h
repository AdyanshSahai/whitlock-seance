#pragma once
#include <stdint.h>

// near / far detection and the "wait" gate, as pure logic (no Arduino) so it can be tested on a pc
// (tools/presence_test.cpp). fed the ultrasonic median distance at ~50 hz.
//
// someone arrives the moment the distance drops below nearCm. they stay present while closer than
// nearCm + hystCm, and are gone once beyond that for goneMs.

// the two calibrated distances. the gap between them is the hysteresis.
struct Thresholds {
  float enterCm;   // closer than this: someone has arrived
  float exitCm;    // further than this: they are leaving

  constexpr bool valid() const {
    return enterCm >= kMinEnterCm && exitCm <= kMaxExitCm && exitCm - enterCm >= kMinGapCm;
  }

  static constexpr float kMinEnterCm = 5, kMaxExitCm = 400, kMinGapCm = 5;   // sensor range, and least gap
};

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

  Thresholds thresholds() const { return {params_.nearCm, params_.nearCm + params_.hystCm}; }

  void setThresholds(const Thresholds& t) {
    params_.nearCm = t.enterCm;
    params_.hystCm = t.exitCm - t.enterCm;
  }

 private:
  PresenceParams params_;
  bool present_ = false;
  uint32_t arrivedAt_ = 0, lastSeenAt_ = 0;
};

// decides whether a departure gets a spoken line: a lucky roll, and not within the cooldown.
class LineGate {
 public:
  explicit LineGate(uint32_t cooldownMs) : cooldownMs_(cooldownMs) {}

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

// picks an index below count, never the same one twice running.
class NoRepeatPicker {
 public:
  explicit NoRepeatPicker(uint8_t count) : count_(count) {}

  uint8_t next(uint32_t roll) {
    // after the first pick, step 1..count-1 places on from the last one
    const uint32_t index = last_ < 0 ? roll % count_ : (last_ + 1 + roll % (count_ - 1)) % count_;
    last_ = index;
    return index;
  }

 private:
  uint8_t count_;
  int16_t last_ = -1;
};
