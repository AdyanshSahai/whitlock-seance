#pragma once
#include <Arduino.h>

// ============================ tune on site ===================================
// the knobs expected to change once the mask is in place.
constexpr float    CANDLE_BRIGHTNESS  = 120.0f;  // red channel at full level, 0-255. lower = dimmer
constexpr float    NEAR_CM            = 90.0f;   // closer than this means someone is near
constexpr float    NEAR_HYST_CM       = 15.0f;   // they stay near until beyond NEAR_CM + this
constexpr uint32_t WAIT_CHANCE_ONE_IN = 3;       // "wait" plays on 1 in this many departures
constexpr uint32_t WAIT_COOLDOWN_MS   = 180000;  // minimum gap between two plays of "wait" (3 min)

// ============================ build options ==================================
// TEST_MODE 1 squeezes the murmur stretches and gaps for bench testing. keep 0 for the install.
#define TEST_MODE 0
#define TV(normal, test) ((TEST_MODE) ? (test) : (normal))
#define DEBUG_LOG 1                 // serial status every 2s; set 0 for the install
#define USE_AMP_SD 1                // 0 if your pam8302 clones have no usable sd pin
constexpr uint8_t AMP_ON_LEVEL = HIGH;   // sd level that enables the amp

// ======================= pins (esp32-s2-devkitm-1 gpio) ======================
// header j1 (3v3/5v side): gpio4 led strip data, gpio11 amp sd, gpio17 dac (speaker).
// header j3 (rst side):    gpio39 trig, gpio40 echo.
// gpio18 drives the board's onboard rgb led and is not used.
constexpr uint8_t PIN_DAC        = 17;  // dac1 -> 100nF -> pam8302 in+
constexpr uint8_t PIN_AMP_SD     = 11;  // pam8302 sd
constexpr uint8_t PIN_LED_DATA   = 4;   // ws2812 data
constexpr uint8_t PIN_UNUSED_RGB = 18;  // onboard rgb led data: held low
constexpr uint8_t PIN_US_TRIG    = 39;  // hc-sr04 trig (jtag pin used as plain gpio)
constexpr uint8_t PIN_US_ECHO    = 40;  // hc-sr04 echo, through the divider

// ============================ lights =========================================
// candle-glow eyes. colours are relative to red = 255. the strip is driven by our own float maths
// with temporal dithering (see eyes.cpp), so even the dimmest flicker has fine steps and the colour
// does not turn red or stepped at the bottom.
#define LED_COUNT 8
constexpr uint8_t EYE_LEFT_FIRST   = 0;   // leds 0..3
constexpr uint8_t EYE_RIGHT_FIRST  = 4;   // leds 4..7
constexpr uint8_t EYE_LEDS_PER_EYE = 4;
constexpr float EYE_G = 90.0f, EYE_B = 15.0f;   // amber candle (r:g:b = 255:90:15)
constexpr float EYE_MIN_GREEN_PWM = 1.5f;       // green never drops below this while lit
constexpr float EYE_GAMMA = 1.8f;
// flicker range (perceived level 0..1). the deepest dip still stays above CANDLE_FLOOR.
constexpr float CANDLE_LO = 0.42f, CANDLE_HI = 0.72f, CANDLE_FLOOR = 0.30f;
constexpr uint32_t EYE_UPDATE_MS   = 5;      // 200 hz updates: smooth flicker and fast dithering
constexpr uint32_t EYE_FADE_IN_MS  = 1800;   // dark -> candle glow
constexpr uint32_t EYE_FADE_OUT_MS = 2000;   // candle glow -> dark when someone comes near

// ============================ presence =======================================
constexpr uint32_t GONE_MS      = 1500;   // must be out of range this long to count as gone
constexpr uint32_t MIN_VISIT_MS = 3000;   // shorter visits never get a "wait"

// ============================ ultrasonic =====================================
constexpr uint8_t  US_WINDOW = 5;          // median of the last 5 pings
constexpr uint32_t US_PING_INTERVAL_MS = 60;
constexpr uint32_t US_TIMEOUT_MS = 35;
constexpr float    US_NO_ECHO_CM = 999.0f;

// ============================ audio ==========================================
constexpr uint32_t AUDIO_RATE_HZ = 8000;
// software gain, 0..256. keep 256 and set loudness with the amp's trimpot (full 8 bits).
constexpr uint16_t GAIN_MURMUR = 256;
constexpr uint16_t GAIN_LINES  = 256;
// while a clip plays, the murmur is turned down to this (0..256, 256 = no ducking).
constexpr int32_t DUCK_LEVEL = 90;
constexpr uint32_t AMP_OFF_DELAY_MS = 300;   // mute amp this long after the audio goes quiet

constexpr uint8_t  MURMUR_VOICES = 4;        // whisperers in the murmur (1-8)
constexpr uint32_t MURMUR_ON_MIN_MS = TV(20000, 6000),  MURMUR_ON_MAX_MS = TV(60000, 10000);
constexpr uint32_t MURMUR_OFF_MIN_MS = TV(10000, 3000), MURMUR_OFF_MAX_MS = TV(40000, 6000);
constexpr uint32_t MURMUR_FADE_IN_MS = 800, MURMUR_FADE_OUT_MS = 1500;
constexpr uint32_t MURMUR_HUSH_MS = 2000;    // ramp to silence when someone comes near
constexpr uint32_t STARTUP_MURMUR_MIN_MS = TV(5000, 1000), STARTUP_MURMUR_MAX_MS = TV(15000, 3000);

// ============================ helpers ========================================
// true once `now` has passed `deadline`; safe across the millis() wrap on a long mains-powered run.
inline bool reached(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) >= 0; }

#if DEBUG_LOG
#define LOG(...) Serial.printf(__VA_ARGS__)
#else
#define LOG(...) do {} while (0)
#endif
