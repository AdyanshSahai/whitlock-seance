// renders a sample of synthesised breathing to a wav, built the same way as the murmur's voices:
// noise through three broad formant resonators, gated by an envelope, 8 kHz / 8-bit.
//   g++ -O2 -std=c++17 tools/breath_preview.cpp -o /tmp/breath_preview
//   /tmp/breath_preview docs/breath_preview.wav 20     (file, seconds)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

constexpr int   kRate = 8000;
constexpr float kPi = 3.14159265f;
constexpr int   kCtl = 64;              // filters retuned every 64 samples (8 ms), as in murmur.cpp
constexpr float kPeak = 0.75f;          // loudest sample, as a fraction of full scale
constexpr float kPole = 0.78f;          // wide, soft resonances: sharper ones whistle like wind
constexpr float kMixF2 = 0.7f, kMixF3 = 0.3f;   // upper resonances relative to the first
constexpr float kChestMix = 0.45f;      // low body under the hiss
constexpr float kFlutter = 0.07f;       // depth of the uneven wobble in the airflow

// one half of a breath. formants glide from start to end over the phase.
struct Phase {
  float seconds;
  float f1, f2, f3;    // mouth shape (Hz)
  float drift;         // formants move by this factor over the phase
  float attack;        // fraction of the phase spent swelling
  float fallPower;     // larger = quicker drop with a longer, fainter tail
  float level;
};
constexpr Phase kInhale = {1.4f, 900, 1750, 2800, 1.08f, 0.55f, 1.3f, 0.55f};   // airy "hhih", builds up
constexpr Phase kExhale = {2.1f, 620, 1150, 2450, 0.85f, 0.18f, 2.2f, 1.00f};   // open "haah", sighs away
constexpr float kHoldSeconds = 0.15f, kRestSeconds = 0.9f;             // after inhale / exhale
constexpr float kTimingJitter = 0.15f;  // no two breaths quite the same length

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

static void addSilence(std::vector<float>& out, float seconds) {
  out.insert(out.end(), (size_t)(seconds * jitter() * kRate), 0.0f);
}

// 0..1 loudness at position u (0..1) of a phase: a smooth swell, then a curved fall to silence.
static float envelope(float u, const Phase& p) {
  if (u < p.attack) return 0.5f - 0.5f * cosf(kPi * u / p.attack);
  return powf(1 - (u - p.attack) / (1 - p.attack), p.fallPower);
}

static void addPhase(std::vector<float>& out, const Phase& p) {
  const int n = (int)(p.seconds * jitter() * kRate);
  const float level = p.level * jitter();
  Resonator r1, r2, r3;
  float chest = 0, flutter = 0, flutterTarget = 0;
  for (int i = 0; i < n; i++) {
    const float u = i / (float)n;
    if (i % kCtl == 0) {
      const float shape = 1 + (p.drift - 1) * u;
      r1.tune(p.f1 * shape, kPole);
      r2.tune(p.f2 * shape, kPole);
      r3.tune(p.f3 * shape, kPole);
    }
    if (i % (kCtl * 8) == 0) flutterTarget = randomIn(-kFlutter, kFlutter);   // about 15 changes a second
    flutter += (flutterTarget - flutter) * 0.005f;
    const float noise = randomIn(-1, 1);
    chest += (noise - chest) * 0.2f;                         // one-pole low-pass, about 280 Hz
    const float s = r1.step(noise) + kMixF2 * r2.step(noise) + kMixF3 * r3.step(noise) + kChestMix * chest;
    out.push_back(s * envelope(u, p) * level * (1 + flutter));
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

int main(int argc, char** argv) {
  const char* path = argc > 1 ? argv[1] : "breath_preview.wav";
  const int seconds = argc > 2 ? atoi(argv[2]) : 20;
  srand(12345);                                              // same render every run
  std::vector<float> out;
  while ((int)out.size() < seconds * kRate) {
    addPhase(out, kInhale);
    addSilence(out, kHoldSeconds);
    addPhase(out, kExhale);
    addSilence(out, kRestSeconds);
  }
  writeWav(path, out);
  printf("wrote %s: %.1f s\n", path, out.size() / (float)kRate);
}
