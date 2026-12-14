// whitlock seance display. see README.md for wiring and tuning.
#include <Arduino.h>
#include "audio.h"
#include "calibration.h"
#include "config.h"
#include "eyes.h"
#include "presence.h"
#include "sensors.h"

constexpr uint32_t TICK_MS = 20;          // 50 hz logic
constexpr uint32_t LOG_EVERY_MS = 2000;
constexpr uint32_t LINE_DELAY_MS = BREATH_FADE_OUT_MS + 100;   // lets the breathing finish fading first

static Ultrasonic ultrasonic;
static Eyes eyes;
static Presence presence(PresenceParams{NEAR_CM, NEAR_HYST_CM, GONE_MS, MIN_VISIT_MS});
static LineGate lineGate(LINE_COOLDOWN_MS);
static NoRepeatPicker linePicker(LEAVE_LINES);

static bool murmurOn = false;             // in a murmur stretch
static uint32_t murmurToggleAt = 0;       // when the current stretch or gap ends
static bool breathingOn = false;
static bool linePending = false;          // a departure that may still earn a line
static uint32_t lineDueAt = 0;
static uint32_t lastTick = 0, lastEyes = 0, lastLog = 0;

static uint32_t randomBetween(uint32_t lo, uint32_t hi) { return lo + (uint32_t)random(hi - lo + 1); }

// ------------------------------------------------------------------ sound
// nobody near: the murmur, in stretches with random gaps. someone near: breathing, without a break.

static void startGap(uint32_t now) {
  murmurOn = false;
  murmurToggleAt = now + randomBetween(MURMUR_OFF_MIN_MS, MURMUR_OFF_MAX_MS);
}

static void updateMurmur(uint32_t now) {
  if (!reached(now, murmurToggleAt)) return;
  if (murmurOn) {
    audio::fadeOut(MURMUR_FADE_OUT_MS);
    startGap(now);
    return;
  }
  if (audio::playing()) return;           // let a fade or a line finish first
  audio::playMurmur(MURMUR_FADE_IN_MS);
  murmurOn = true;
  murmurToggleAt = now + randomBetween(MURMUR_ON_MIN_MS, MURMUR_ON_MAX_MS);
}

static void updateBreathing() {
  if (breathingOn || audio::playing()) return;   // waits out the murmur cut or a line
  audio::playClip(CLIP_BREATHING, BREATH_FADE_IN_MS);   // each visit starts calm again
  breathingOn = true;
}

static void updateSound(uint32_t now) {
  if (presence.present()) updateBreathing();
  else updateMurmur(now);
}

// ------------------------------------------------------------------ presence
// arriving cuts the murmur; leaving fades the breathing and, after a real visit, may earn a line.

static void onArrive() {
  LOG("arrived\n");
  linePending = false;   // someone is back: no goodbye
  murmurOn = false;
  if (audio::murmurPlaying()) audio::fadeOut(MURMUR_CUT_MS);
}

static void onLeave(uint32_t now, bool longVisit) {
  LOG("left\n");
  if (breathingOn) audio::fadeOut(BREATH_FADE_OUT_MS);
  breathingOn = false;
  startGap(now);
  linePending = longVisit;
  lineDueAt = now + LINE_DELAY_MS;
}

static void updateLine(uint32_t now) {
  if (!linePending || !reached(now, lineDueAt)) return;
  linePending = false;
  if (!lineGate.tryPlay(now, random(LINE_CHANCE_OUT_OF) < LINE_CHANCE_PLAYS)) return;
  const uint8_t line = linePicker.next(random(1000));
  audio::playClip(CLIPS_LEAVE[line], 0);
  LOG("line %d\n", line);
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
  calibration::begin(presence, ultrasonic);

  murmurToggleAt = millis() + randomBetween(STARTUP_MURMUR_MIN_MS, STARTUP_MURMUR_MAX_MS);
  LOG("whitlock up\n");
}

void loop() {
  const uint32_t now = millis();
  ultrasonic.update(now);
  audio::pump();
  calibration::handle();
  if (now - lastEyes >= EYE_UPDATE_MS) {  // eyes run faster than the logic for smooth dithering
    lastEyes = now;
    eyes.update(now, presence.present(), audio::level());
  }
  if (now - lastTick >= TICK_MS) {
    lastTick = now;
    updatePresence(now);
    updateLine(now);
    updateSound(now);
    audio::service(now);
    logStatus(now);
  }
  delay(1);
}
