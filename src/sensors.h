#pragma once
#include <Arduino.h>
#include "config.h"

// hc-sr04: non-blocking (echo timed in an edge isr), median of the last few pings.
// near / far decisions live in presence.h.
class Ultrasonic {
 public:
  void begin();
  void update(uint32_t now);
  float distanceCm() const { return median_; }
  // diagnostics: echoes seen and timeouts
  uint32_t echoes() const { return echoes_; }
  uint32_t timeouts() const { return timeouts_; }

 private:
  void push(float cm);
  float samples_[US_WINDOW];
  uint8_t head_ = 0;
  float median_ = US_NO_ECHO_CM;
  bool waiting_ = false;
  uint32_t lastPing_ = 0;
  uint32_t echoes_ = 0, timeouts_ = 0;
};
