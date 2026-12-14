#include "audio.h"
#include "config.h"
#include "murmur.h"

namespace audio {

namespace {

constexpr int32_t ENV_ONE = 65536;      // full volume for the fade envelope (q16)
constexpr uint32_t MIN_FADE_IN_MS = 30; // covers the amp's wake-up time
// loudness follower for the eyes: rises over about 8 ms, falls over about 64 ms.
constexpr int32_t RISE_SHIFT = 6, FALL_SHIFT = 9;
constexpr float FULL_LOUDNESS = 30 * 256.0f;   // follower value of a loud breath (q8 samples)

struct Voice {
  const uint8_t* data = nullptr;
  uint32_t len = 0;
  int32_t loopStart = PLAY_ONCE;
  uint32_t pos = 0;
  volatile bool active = false;
  bool synth = false;  // true: samples come from the murmur ring buffer, not a clip
  int32_t env = 0;
  int32_t target = 0;
  int32_t step = ENV_ONE;
};

Voice g_voice;
volatile int32_t g_volume = 256;       // q8 gain on everything played
volatile int32_t g_loudness = 0;       // smoothed signal size (q8), written by the isr

// the murmur synth renders ahead into a ring buffer (pump() fills it, the isr drains it).
constexpr uint16_t kRing = 2048;  // 256 ms
int8_t g_ring[kRing];
volatile uint16_t g_head = 0, g_tail = 0;
Murmur g_murmur;
bool g_ampOn = false;
uint32_t g_idleSince = 0;
portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
hw_timer_t* g_timer = nullptr;

// returns a signed sample (-128..127) and advances the voice.
inline int32_t IRAM_ATTR nextSample(Voice& v) {
  if (v.env < v.target) v.env = (v.env + v.step < v.target) ? v.env + v.step : v.target;
  else if (v.env > v.target) v.env = (v.env - v.step > v.target) ? v.env - v.step : v.target;
  if (!v.active) return 0;

  int32_t s = 0;  // stays silent on a ring underrun rather than glitching
  if (v.synth) {
    const uint16_t t = g_tail;
    if (t != g_head) {
      s = g_ring[t & (kRing - 1)];
      g_tail = t + 1;
    }
  } else {
    s = (int32_t)v.data[v.pos] - 128;
    if (++v.pos >= v.len) {
      if (v.loopStart == PLAY_ONCE) v.active = false;
      else v.pos = v.loopStart;
    }
  }
  if (v.target == 0 && v.env == 0) v.active = false;  // fade-out finished
  return (s * (v.env >> 8)) >> 8;
}

void IRAM_ATTR onTick() {
  const int32_t sample = nextSample(g_voice);
  const int32_t size = (sample < 0 ? -sample : sample) << 8;
  const int32_t was = g_loudness;
  g_loudness = was + ((size - was) >> (size > was ? RISE_SHIFT : FALL_SHIFT));
  const int32_t out = 128 + ((sample * g_volume) >> 8);
  dacWrite(PIN_DAC, (uint8_t)(out < 0 ? 0 : (out > 255 ? 255 : out)));
}

void setAmp(bool on) {
#if USE_AMP_SD
  digitalWrite(PIN_AMP_SD, on ? AMP_ON_LEVEL : !AMP_ON_LEVEL);
#endif
  g_ampOn = on;
  g_idleSince = 0;
}

// envelope increment per sample for a full-scale fade lasting ms.
int32_t stepFor(uint32_t ms) {
  const uint32_t samples = ms * (AUDIO_RATE_HZ / 1000);
  if (samples == 0) return ENV_ONE;
  const int32_t s = ENV_ONE / (int32_t)samples;
  return s < 1 ? 1 : s;
}

// restarts the voice from silence; a clip without data selects the murmur synth.
void start(const Clip& clip, uint32_t fadeInMs) {
  setAmp(true);
  portENTER_CRITICAL(&g_mux);
  g_head = 0;  // empty the ring
  g_tail = 0;
  g_voice.data = clip.data;
  g_voice.len = clip.len;
  g_voice.loopStart = clip.loopStart;
  g_voice.pos = 0;
  g_voice.synth = (clip.data == nullptr);
  g_voice.env = 0;
  g_voice.target = ENV_ONE;
  g_voice.step = stepFor(fadeInMs < MIN_FADE_IN_MS ? MIN_FADE_IN_MS : fadeInMs);
  g_voice.active = true;
  portEXIT_CRITICAL(&g_mux);
}

}  // namespace

void begin() {
  g_murmur.begin((uint32_t)random(2147483647L) | 1u);
  g_murmur.setVoices(MURMUR_VOICES);
#if USE_AMP_SD
  pinMode(PIN_AMP_SD, OUTPUT);
  digitalWrite(PIN_AMP_SD, !AMP_ON_LEVEL);
#endif
  // the first dacWrite() allocates the dac driver, so do it before the isr runs.
  dacWrite(PIN_DAC, 128);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  g_timer = timerBegin(1000000);
  timerAttachInterrupt(g_timer, &onTick);
  timerAlarm(g_timer, 1000000 / AUDIO_RATE_HZ, true, 0);
#else
  g_timer = timerBegin(0, 80, true);
  timerAttachInterrupt(g_timer, &onTick, true);
  timerAlarmWrite(g_timer, 1000000 / AUDIO_RATE_HZ, true);
  timerAlarmEnable(g_timer);
#endif
}

void playMurmur(uint32_t fadeInMs) { start(Clip{nullptr, 0, PLAY_ONCE}, fadeInMs); }

void playClip(const Clip& clip, uint32_t fadeInMs) {
  if (!clip.data || clip.len == 0) return;
  start(clip, fadeInMs);
}

bool playing() { return g_voice.active; }
bool murmurPlaying() { return g_voice.active && g_voice.synth; }

void fadeOut(uint32_t fadeOutMs) {
  portENTER_CRITICAL(&g_mux);
  if (g_voice.active) {
    g_voice.target = 0;
    g_voice.step = stepFor(fadeOutMs);
  }
  portEXIT_CRITICAL(&g_mux);
}

void setVolume(uint8_t percent) {
  const int32_t p = percent > 100 ? 100 : percent;
  g_volume = p * p * 256 / 10000;   // squared, so the slider sounds even from end to end
}

float level() {
  const float l = g_loudness / FULL_LOUDNESS;
  return l > 1.0f ? 1.0f : l;
}

void pump() {
  if (!(g_voice.active && g_voice.synth)) return;
  uint16_t h = g_head;
  while ((uint16_t)(h - g_tail) < kRing - 1) {
    g_ring[h & (kRing - 1)] = g_murmur.next();
    h = h + 1;
  }
  g_head = h;
}

void service(uint32_t now) {
  if (g_voice.active) {
    g_idleSince = 0;
    return;
  }
  if (!g_ampOn) return;
  if (g_idleSince == 0) g_idleSince = now ? now : 1;
  else if (now - g_idleSince > AMP_OFF_DELAY_MS) setAmp(false);
}

}  // namespace audio
