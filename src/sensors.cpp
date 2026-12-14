#include "sensors.h"
#include <driver/gpio.h>
#include <esp_timer.h>

// ---------------------------------------------------------------- ultrasonic
static volatile uint32_t g_rise = 0, g_fall = 0;
static volatile bool g_high = false, g_done = false;

static void IRAM_ATTR onEcho() {
  uint32_t t = (uint32_t)esp_timer_get_time();
  if (gpio_get_level((gpio_num_t)PIN_US_ECHO)) {
    g_rise = t;
    g_high = true;
  } else if (g_high) {
    g_fall = t;
    g_high = false;
    g_done = true;
  }
}

void Ultrasonic::begin() {
  pinMode(PIN_US_TRIG, OUTPUT);
  digitalWrite(PIN_US_TRIG, LOW);
  pinMode(PIN_US_ECHO, INPUT);
  for (uint8_t i = 0; i < US_WINDOW; i++) samples_[i] = US_NO_ECHO_CM;
  attachInterrupt(digitalPinToInterrupt(PIN_US_ECHO), onEcho, CHANGE);
}

void Ultrasonic::push(float cm) {
  samples_[head_] = cm;
  head_ = (head_ + 1) % US_WINDOW;
  float s[US_WINDOW];
  memcpy(s, samples_, sizeof(s));
  for (uint8_t i = 1; i < US_WINDOW; i++) {  // insertion sort, tiny n
    float v = s[i];
    int8_t j = i - 1;
    while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; j--; }
    s[j + 1] = v;
  }
  median_ = s[US_WINDOW / 2];
}

void Ultrasonic::update(uint32_t now) {
  if (!waiting_) {
    if (now - lastPing_ >= US_PING_INTERVAL_MS) {
      g_done = false;
      g_high = false;
      digitalWrite(PIN_US_TRIG, HIGH);
      delayMicroseconds(10);
      digitalWrite(PIN_US_TRIG, LOW);
      lastPing_ = now;
      waiting_ = true;
    }
    return;
  }
  if (g_done) {
    const float cm = (g_fall - g_rise) / 58.0f;  // us of echo pulse -> cm
    echoes_++;
    waiting_ = false;
    push((cm < 2.0f || cm > 400.0f) ? US_NO_ECHO_CM : cm);
  } else if (now - lastPing_ >= US_TIMEOUT_MS) {
    timeouts_++;
    waiting_ = false;
    push(US_NO_ECHO_CM);
  }
}
