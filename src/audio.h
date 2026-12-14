#pragma once
#include <Arduino.h>
#include "audio_data.h"

// one 8 kHz / 8-bit voice on the dac, driven from a timer isr. it plays either the procedural murmur
// (see murmur.h) or a flash clip; they are never wanted at once.
namespace audio {

void begin();
void playMurmur(uint32_t fadeInMs);   // never repeats
void playClip(const Clip& clip, uint32_t fadeInMs);   // from the start; loops if the clip says so
void fadeOut(uint32_t fadeOutMs);     // ramp whatever is playing to silence
bool playing();                       // anything audible, including a fade-out
bool murmurPlaying();
void setVolume(uint8_t percent);      // 0..100, applies to everything
float level();                        // 0..1 loudness of what is playing, before the volume control
void pump();                          // call every loop(): keeps the murmur sample buffer topped up
void service(uint32_t now);           // call often: mutes the idle amp

}  // namespace audio
