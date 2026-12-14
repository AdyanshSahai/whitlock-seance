// whitlock seance display. see README.md for wiring and tuning.
#include <Arduino.h>
#include "audio.h"
#include "config.h"
#include "eyes.h"
#include "presence.h"
#include "sensors.h"

constexpr uint32_t TICK_MS = 20;          // 50 hz logic
constexpr uint32_t LOG_EVERY_MS = 2000;

static Ultrasonic ultrasonic;
static Eyes eyes;
static Presence presence(PresenceParams{NEAR_CM, NEAR_HYST_CM, GONE_MS, MIN_VISIT_MS});
static WaitGate waitGate(WAIT_COOLDOWN_MS);

static bool murmurOn = false;
static uint32_t murmurToggleAt = 0;       // when the current stretch or gap ends
static uint32_t lastTick = 0, lastEyes = 0, lastLog = 0;

static uint32_t randomBetween(uint32_t lo, uint32_t hi) { return lo + (uint32_t)random(hi - lo + 1); }

// ------------------------------------------------------------------ murmur
// the murmur plays in stretches with random gaps, and only while nobody is near.

static void startGap(uint32_t now) {
  murmurOn = false;
  murmurToggleAt = now + randomBetween(MURMUR_OFF_MIN_MS, MURMUR_OFF_MAX_MS);
}

static void updateMurmur(uint32_t now) {
  if (presence.present() || !reached(now, murmurToggleAt)) return;
  if (murmurOn) {
    audio::stop(audio::CH_MURMUR, MURMUR_FADE_OUT_MS);
    startGap(now);
    return;
  }
  audio::playMurmur(MURMUR_FADE_IN_MS);
  murmurOn = true;
  murmurToggleAt = now + randomBetween(MURMUR_ON_MIN_MS, MURMUR_ON_MAX_MS);
}

// ------------------------------------------------------------------ presence
// arriving hushes the murmur; leaving restarts its schedule and may earn a "wait".

static void onArrive() {
  LOG("arrived\n");
  if (!murmurOn) return;
  audio::stop(audio::CH_MURMUR, MURMUR_HUSH_MS);
  murmurOn = false;
}

static void onLeave(uint32_t now, bool longVisit) {
  LOG("left\n");
  startGap(now);
  if (!longVisit || !waitGate.tryPlay(now, random(WAIT_CHANCE_ONE_IN) == 0)) return;
  audio::play(audio::CH_LINES, CLIPS_REACT[0], false, 0);   // clip 0 of the pool is "wait"
  LOG("wait\n");
}

static void updatePresence(uint32_t now) {
  const PresenceEvent event = presence.update(now, ultrasonic.distanceCm());
  if (event == PresenceEvent::None) return;
  if (event == PresenceEvent::Arrived) onArrive();
  else onLeave(now, event == PresenceEvent::LeftAfterVisit);
}

// ------------------------------------------------------------------ main

static void logStatus(uint32_t now) {
#if DEBUG_LOG
  if (now - lastLog < LOG_EVERY_MS) return;
  lastLog = now;
  LOG("d=%.0fcm near=%d echoes=%lu timeouts=%lu | echo pin=%d\n", ultrasonic.distanceCm(), presence.present(),
      (unsigned long)ultrasonic.echoes(), (unsigned long)ultrasonic.timeouts(), digitalRead(PIN_US_ECHO));
#endif
}

void setup() {
#if DEBUG_LOG
  Serial.begin(115200);
#endif
  // keep the onboard rgb led's data line quiet; nothing is wired to it.
  pinMode(PIN_UNUSED_RGB, OUTPUT);
  digitalWrite(PIN_UNUSED_RGB, LOW);
  audio::begin();
  eyes.begin();
  ultrasonic.begin();

  murmurToggleAt = millis() + randomBetween(STARTUP_MURMUR_MIN_MS, STARTUP_MURMUR_MAX_MS);
  LOG("whitlock up\n");
}

void loop() {
  const uint32_t now = millis();
  ultrasonic.update(now);
  audio::pump();
  if (now - lastEyes >= EYE_UPDATE_MS) {  // eyes run faster than the logic for smooth dithering
    lastEyes = now;
    eyes.update(now, presence.present());
  }
  if (now - lastTick >= TICK_MS) {
    lastTick = now;
    updatePresence(now);
    updateMurmur(now);
    audio::service(now);
    logStatus(now);
  }
  delay(1);
}
