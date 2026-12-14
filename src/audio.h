#pragma once
#include <Arduino.h>
#include "audio_data.h"

// one 8 kHz / 8-bit voice on the dac, driven from a timer isr. it plays either the procedural murmur
// (see murmur.h) or a flash clip; the two are never wanted at once.
namespace audio {

void begin();
void playMurmur(uint32_t fadeInMs);   // never repeats; picks a fading murmur back up smoothly
void playClip(const Clip& clip);      // once, from the start
void fadeOut(uint32_t fadeOutMs);     // ramp whatever is playing to silence
bool clipPlaying();
void pump();                          // call every loop(): keeps the murmur sample buffer topped up
void service(uint32_t now);           // call often: mutes the idle amp

}  // namespace audio
