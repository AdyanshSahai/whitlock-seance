#pragma once
#include <Arduino.h>
#include "config.h"

// two candle-flicker eyes (4 leds each) that fade to dark and back.
//  - candle: random uneven flicker with occasional deeper "draught" dips, different for each eye
//  - fade: slews to 0 while `dark`, back to 1 otherwise
// output uses float maths with per-channel error diffusion (temporal dithering).
class Eyes {
 public:
  void begin();
  void update(uint32_t now, bool dark);

 private:
  struct Candle {
    float cur = 0.55f, target = 0.55f;
    uint32_t nextChange = 0, nextDip = 0, dipStart = 0, dipDur = 0;
    float dipDepth = 0;
  };
  float candle(uint8_t eye, uint32_t now, uint32_t dt);
  void paint(uint8_t eye, float level);

  float fade_ = 0;                  // 0 dark .. 1 lit; starts dark so the eyes rise at power-up
  Candle cd_[2];
  float acc_[LED_COUNT][3] = {};    // dithering residue per led channel
  uint32_t last_ = 0;
};
