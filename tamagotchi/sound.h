#pragma once
#include <Arduino.h>

enum Snd : uint8_t {
  SND_TAP, SND_EAT, SND_HAPPY, SND_POOP, SND_SICK, SND_FOCUS_DONE, SND_BREAK_DONE, SND_EVOLVE, SND_WARN, SND_CATCH,
  SND_COUNT
};

void sound_init();              // codec + I2S + player task (call after Wire is up)
void sound_play(Snd s);         // non-blocking; respects the Sound setting
void sound_enable(bool on);
bool sound_ok();
