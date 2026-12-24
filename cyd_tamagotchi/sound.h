#pragma once
#include <Arduino.h>

enum Snd : uint8_t {
  SND_TAP, SND_EAT, SND_HAPPY, SND_DUST, SND_SICK, SND_FOCUS_DONE, SND_BREAK_DONE, SND_GROW, SND_WARN, SND_CATCH,
  SND_GO_LIVE, SND_SUPERCHAT, SND_PRIZE, SND_COIN, SND_COOK, SND_RAID, SND_MISS, SND_SHAKE, SND_GAME_END,
  SND_COUNT
};

void sound_init();              // codec + I2S + player task (call after Wire is up)
void sound_play(Snd s);         // non-blocking; respects the Sound setting
void sound_enable(bool on);
bool sound_ok();
void sound_shutdown();          // codec muted, I2S stopped, amp (GPIO46) held low
