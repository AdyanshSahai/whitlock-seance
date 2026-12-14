// whitlock seance display. see README.md for wiring and tuning.
#include <Arduino.h>
#include "audio.h"
#include "config.h"
#include "eyes.h"
#include "presence.h"
#include "sensors.h"

constexpr uint32_t TICK_MS = 20;          // 50 hz logic
constexpr uint32_t LOG_EVERY_MS = 2000;
constexpr uint32_t WAIT_DELAY_MS = MURMUR_FADE_MS + 100;   // lets the murmur finish fading first

static Ultrasonic ultrasonic;
static Eyes eyes;
static Presence presence(PresenceParams{NEAR_CM, NEAR_HYST_CM, GONE_MS, MIN_VISIT_MS});
static WaitGate waitGate(WAIT_COOLDOWN_MS);

static bool murmurOn = false;
static bool waitPending = false;          // a departure that may still earn a "wait"
static uint32_t waitDueAt = 0;
static uint32_t lastTick = 0, lastEyes = 0, lastLog = 0;

// ------------------------------------------------------------------ murmur
// the murmur plays without a break for as long as someone is near.

static void updateMurmur() {
  if (!presence.present() || murmurOn || audio::clipPlaying()) return;   // never cut "wait" off
  audio::playMurmur(MURMUR_FADE_MS);
  murmurOn = true;
}

// ------------------------------------------------------------------ presence
// leaving fades the murmur out and, after a real visit, may earn a "wait".

static void onArrive() {
  LOG("arrived\n");
  waitPending = false;   // someone is back: no goodbye
}

static void onLeave(uint32_t now, bool longVisit) {
  LOG("left\n");
  if (murmurOn) audio::fadeOut(MURMUR_FADE_MS);
  murmurOn = false;
  waitPending = longVisit;
  waitDueAt = now + WAIT_DELAY_MS;
}

static void updateWait(uint32_t now) {
  if (!waitPending || !reached(now, waitDueAt)) return;
  waitPending = false;
  if (!waitGate.tryPlay(now, random(WAIT_CHANCE_OUT_OF) < WAIT_CHANCE_PLAYS)) return;
  audio::playClip(CLIP_WAIT);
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
    updateWait(now);
    updateMurmur();
    audio::service(now);
    logStatus(now);
  }
  delay(1);
}
