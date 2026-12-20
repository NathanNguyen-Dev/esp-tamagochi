// Study (pomodoro) timer state machine. Time base = sim epoch (survives reboot).
#pragma once
#include <Arduino.h>

enum TState : uint8_t { T_IDLE, T_FOCUS, T_PAUSED, T_BREAK, T_LONG, T_DONE };

struct Timer {
  uint32_t magic;
  uint8_t state;
  uint8_t pausedFrom;     // T_FOCUS / T_BREAK / T_LONG
  uint8_t done;           // focus sessions completed in the current set
  uint8_t pending;        // IDLE waiting to start: 0 focus, 1 break, 2 long break
  int64_t phaseEndMs;     // sim epoch ms
  uint32_t phaseLen;      // seconds
  uint32_t pausedRemainMs;
  uint16_t lastFocusMin;  // length of the last completed focus (for DONE overlay)
  uint8_t lastSetDone;    // last completion finished a set
  uint8_t pad;
};
extern Timer T;

enum TimerEv : uint32_t { TEV_FOCUS_DONE = 1, TEV_BREAK_DONE = 2, TEV_CHANGED = 4, TEV_RESET_PENALTY = 8 };
uint32_t study_take_events();

void study_defaults();
void study_tick();                  // checks phase end
int study_focus_min();
int study_break_min();
int study_long_min();
int study_long_every();
const char *study_preset_label();  // "25 / 5  \xE2\x80\xA2  x4"
void study_cycle_preset();
void study_set_preset(int p);
uint32_t study_remain_s();          // remaining seconds of current phase (or idle preview)
float study_frac();                 // elapsed fraction 0..1
uint8_t study_mode();               // display mode: T_IDLE/T_FOCUS/T_PAUSED/T_BREAK/T_LONG/T_DONE
bool study_focus_running();         // FOCUS (not paused)
bool study_phase_active();          // FOCUS/PAUSED/BREAK/LONG

void study_primary();               // play/pause
void study_reset();
void study_skip();                  // in FOCUS the UI asks for confirmation first
void study_skip_confirmed();
void study_after_done(bool userTap);  // DONE overlay closed
void study_start_focus();
void study_start_break(bool longBreak);
void study_finish_now();            // dev: complete the current phase
void study_set_remain(uint32_t s);
void study_go_idle();
void study_time_shift(int32_t d);
