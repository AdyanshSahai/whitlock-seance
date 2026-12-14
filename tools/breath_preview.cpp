// renders the breathing heard while someone is near, built like the murmur's voices: noise through
// formant resonators, gated by an envelope, 8 kHz / 8-bit. it starts fairly calm and builds over a
// minute to a quick, high laboured pace, followed by a stretch at that pace for the firmware to loop.
// the out-breath is always pitched below the in-breath.
//   g++ -O2 -std=c++17 tools/breath_preview.cpp -o /tmp/breath_preview
//   /tmp/breath_preview docs/breathing.wav      (also writes docs/breathing.loop: the loop's first sample)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

constexpr int   kRate = 8000;
constexpr float kPi = 3.14159265f;
constexpr int   kCtl = 64;              // filters retuned every 64 samples (8 ms), as in murmur.cpp
constexpr float kPeak = 0.75f;          // loudest sample, as a fraction of full scale
constexpr float kThroatPole = 0.96f;                        // the main resonance
constexpr float kMouthPole  = 0.94f, kMouthMix = 0.45f;
constexpr float kAirPole    = 0.82f, kAirMix = 0.12f;       // faint top-end hiss
constexpr float kThumpSmooth = 0.11f;   // low-pass step for the thump, about 150 Hz
constexpr float kFlutter = 0.015f;       // depth of the uneven wobble in the airflow

// one half of a breath. formants glide from start to end over the phase.
struct Phase {
  float seconds;
  float attack;        // fraction of the phase spent swelling
  float fallPower;     // larger = quicker drop with a longer, fainter tail
  float level;
  float thump;         // amount of low rumble
  float throatHz, mouthHz, airHz;   // resonances: every exhale one sits below its inhale one
};
constexpr Phase kInhale = {0.61f, 0.50f, 0.8f, 0.55f, 0.0f, 1300, 480, 2700};
constexpr Phase kExhale = {0.70f, 0.32f, 1.3f, 1.00f, 1.0f,  750, 300, 1800};

// the crescendo. each "start" value eases to the full pace above by kRampSeconds.
constexpr float kRampSeconds = 60.0f;
constexpr float kLoopSeconds = 11.0f;                              // full-pace stretch that repeats
constexpr float kStartStretch = 1.6f;                              // breaths this much longer
constexpr float kStartPitch = 0.8f, kStartLevel = 0.7f, kStartThump = 0.6f;
constexpr float kStartHoldSeconds = 0.15f, kStartRestSeconds = 0.6f;   // after in / out; fade to none

constexpr float kTimingJitter = 0.02f;  // healthy breaths are very alike: only a hint of difference

struct Resonator {
  float c1 = 0, c2 = 0, gain = 0, y1 = 0, y2 = 0;
  void tune(float hz, float r) {
    const float th = 2 * kPi * hz / kRate;
    c1 = 2 * r * cosf(th);
    c2 = -r * r;
    gain = (1 - r * r) * sinf(th);
  }
  float step(float x) {
    const float y = gain * x + c1 * y1 + c2 * y2;
    y2 = y1;
    y1 = y;
    return y;
  }
};

static float randomIn(float lo, float hi) { return lo + (hi - lo) * (rand() / (float)RAND_MAX); }
static float jitter() { return randomIn(1 - kTimingJitter, 1 + kTimingJitter); }

// 0..1 loudness at position u (0..1) of a phase: a smooth swell, then a curved fall to silence.
static float envelope(float u, const Phase& p) {
  if (u < p.attack) return 0.5f - 0.5f * cosf(kPi * u / p.attack);
  return powf(1 - (u - p.attack) / (1 - p.attack), p.fallPower);
}

static void addPhase(std::vector<float>& out, const Phase& p) {
  const int n = (int)(p.seconds * jitter() * kRate);
  const float level = p.level * jitter();
  const float pitch = jitter();                             // the throat never sits quite still
  Resonator throat, mouth, air;
  throat.tune(p.throatHz * pitch, kThroatPole);
  mouth.tune(p.mouthHz * pitch, kMouthPole);
  air.tune(p.airHz, kAirPole);
  float low1 = 0, low2 = 0, flutter = 0, flutterTarget = 0;
  for (int i = 0; i < n; i++) {
    if (i % (kCtl * 8) == 0) flutterTarget = randomIn(-kFlutter, kFlutter);   // about 15 changes a second
    flutter += (flutterTarget - flutter) * 0.005f;
    const float noise = randomIn(-1, 1);
    low1 += (noise - low1) * kThumpSmooth;                   // two one-pole low-passes in series
    low2 += (low1 - low2) * kThumpSmooth;
    const float s = throat.step(noise) + kMouthMix * mouth.step(noise) + kAirMix * air.step(noise) + p.thump * low2;
    out.push_back(s * envelope(i / (float)n, p) * level * (1 + flutter));
  }
}

static void writeWav(const char* path, const std::vector<float>& x) {
  float top = 0;
  for (float v : x) top = std::max(top, fabsf(v));
  FILE* f = fopen(path, "wb");
  if (!f) { perror(path); exit(1); }
  const uint32_t n = x.size();
  auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
  auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); w32(36 + n); fwrite("WAVEfmt ", 1, 8, f);
  w32(16); w16(1); w16(1); w32(kRate); w32(kRate); w16(1); w16(8);   // pcm, mono, 8-bit
  fwrite("data", 1, 4, f); w32(n);
  for (float v : x) {
    const float dither = randomIn(-0.5f, 0.5f);              // keeps the quiet tails smooth
    fputc((int)lroundf(128 + v / top * kPeak * 127 + dither), f);
  }
  fclose(f);
}

static float mix(float from, float to, float k) { return from + (to - from) * k; }

// the breath as it sounds a fraction k (0..1) of the way through the crescendo.
static Phase atIntensity(Phase p, float k) {
  const float pitch = mix(kStartPitch, 1, k);
  p.seconds *= mix(kStartStretch, 1, k);
  p.level *= mix(kStartLevel, 1, k);
  p.thump *= mix(kStartThump, 1, k);
  p.throatHz *= pitch;
  p.mouthHz *= pitch;
  p.airHz *= pitch;
  return p;
}

static void addBreath(std::vector<float>& out, float k) {
  addPhase(out, atIntensity(kInhale, k));
  out.insert(out.end(), (size_t)(kStartHoldSeconds * (1 - k) * kRate), 0.0f);
  addPhase(out, atIntensity(kExhale, k));
  out.insert(out.end(), (size_t)(kStartRestSeconds * (1 - k) * kRate), 0.0f);
}

int main(int argc, char** argv) {
  const std::string path = argc > 1 ? argv[1] : "docs/breathing.wav";
  const std::string loopPath = path.substr(0, path.rfind('.')) + ".loop";
  srand(12345);                                              // same render every run
  std::vector<float> out;
  const size_t rampSamples = (size_t)(kRampSeconds * kRate);
  while (out.size() < rampSamples) addBreath(out, out.size() / (float)rampSamples);

  const size_t loopStart = out.size();
  while (out.size() < loopStart + (size_t)(kLoopSeconds * kRate)) addBreath(out, 1);

  writeWav(path.c_str(), out);
  FILE* f = fopen(loopPath.c_str(), "w");
  if (!f) { perror(loopPath.c_str()); return 1; }
  fprintf(f, "%zu\n", loopStart);
  fclose(f);
  printf("wrote %s: %.1f s, loops from %.1f s\n", path.c_str(), out.size() / (float)kRate, loopStart / (float)kRate);
}
