#include "eyes.h"
#include <FastLED.h>

static CRGB g_leds[LED_COUNT];

static inline float r01() { return random(10000) / 10000.0f; }

void Eyes::begin() {
  FastLED.addLeds<WS2812, PIN_LED_DATA, GRB>(g_leds, LED_COUNT);
  FastLED.setBrightness(255);                 // no global dimming: we scale the values ourselves
  FastLED.setCorrection(UncorrectedColor);
  FastLED.setDither(0);                       // our own temporal dithering below
  FastLED.show();                             // strip starts black
}

// one eye's candle: quick uneven wobble plus an occasional deeper dip, each eye on its own dice.
float Eyes::candle(uint8_t e, uint32_t now, uint32_t dt) {
  Candle& c = cd_[e];
  if (reached(now, c.nextChange)) {
    c.target = CANDLE_LO + (CANDLE_HI - CANDLE_LO) * (0.15f + 0.85f * r01());
    c.nextChange = now + 60 + random(140);               // new wobble every 60-200 ms
  }
  float k = dt / 38.0f;                                  // chase the target with ~40 ms lag
  c.cur += (c.target - c.cur) * (k > 1 ? 1 : k);
  if (reached(now, c.nextDip)) {                                // a draught: short, fast-recovering dip
    c.dipStart = now;
    c.dipDur = 180 + random(280);
    c.dipDepth = (0.14f + 0.22f * r01()) * (CANDLE_HI - CANDLE_FLOOR) * 2.0f;
    c.nextDip = now + 4000 + random(7000);
  }
  float d = 0;
  if (now - c.dipStart < c.dipDur) {
    float u = (float)(now - c.dipStart) / c.dipDur;
    d = c.dipDepth * (u < 0.25f ? u / 0.25f : (1.0f - u) / 0.75f);
  }
  float lvl = c.cur - d;
  if (lvl < CANDLE_FLOOR) lvl = CANDLE_FLOOR;
  return lvl;
}

void Eyes::paint(uint8_t eye, float level) {
  level = constrain(level, 0.0f, 1.0f);
  float p = powf(level, EYE_GAMMA) * CANDLE_BRIGHTNESS;  // red channel, 0..255 (float)
  const float g = EYE_FAR_G + (EYE_NEAR_G - EYE_FAR_G) * tint_;
  const float b = EYE_FAR_B + (EYE_NEAR_B - EYE_FAR_B) * tint_;
  float col[3] = {p, p * (g / 255.0f), p * (b / 255.0f)};
  if (p > 0.01f) {                                      // keep the candle amber, not blood red
    float floor = EYE_MIN_GREEN_PWM * (p * 0.25f > 1.0f ? 1.0f : p * 0.25f);
    if (col[1] < floor) col[1] = floor;
  }
  uint8_t first = eye ? EYE_RIGHT_FIRST : EYE_LEFT_FIRST;
  for (uint8_t i = 0; i < EYE_LEDS_PER_EYE; i++) {
    float* a = acc_[first + i];
    uint8_t out[3];
    for (uint8_t ch = 0; ch < 3; ch++) {                // error diffusion: average equals the float value
      a[ch] += col[ch];
      int o = (int)a[ch];
      if (o > 255) o = 255;
      a[ch] -= o;
      out[ch] = (uint8_t)o;
    }
    g_leds[first + i] = CRGB(out[0], out[1], out[2]);
  }
}

void Eyes::update(uint32_t now, bool near, float breath) {
  uint32_t dt = now - last_;
  last_ = now;
  if (dt > 100) dt = 100;

  fade_ = min(1.0f, fade_ + dt / (float)EYE_FADE_IN_MS);
  const float tintStep = dt / (float)EYE_TINT_MS;
  tint_ = near ? min(1.0f, tint_ + tintStep) : max(0.0f, tint_ - tintStep);
  const float swell = BREATH_EYE_LOW + (BREATH_EYE_HIGH - BREATH_EYE_LOW) * breath;
  for (uint8_t e = 0; e < 2; e++) {
    const float flame = candle(e, now, dt);
    paint(e, (flame + (swell - flame) * tint_) * fade_);   // crossfades candle -> breath
  }
  FastLED.show();
}
