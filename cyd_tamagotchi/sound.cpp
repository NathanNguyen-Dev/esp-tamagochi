// Square-wave beeps on the CYD speaker connector (P4, GPIO26 -> on-board amplifier) using LEDC PWM.
// Same note patterns as the original ES8311 version; a small task plays queued patterns.
#include "config.h"
#include "hw.h"
#include "sound.h"

static QueueHandle_t q = nullptr;
static bool ok = false;
static volatile bool enabled = true;

struct Note { uint16_t hz; uint16_t ms; };  // hz 0 = rest

#define END {0, 0}
// note helpers (Hz)
#define G3 196
#define E4 330
#define G4 392
#define C5 523
#define E5 659
#define G5 784
#define B5 988
#define C6 1047
#define D6 1175
#define E6 1319
#define F6 1397
#define G6 1568
#define A6 1760
#define B6 1976
#define C7 2093
#define E7 2637
static const Note P_TAP[] = {{2000, 15}, END};
static const Note P_EAT[] = {{C6, 60}, {0, 20}, {E6, 60}, {0, 20}, {G6, 60}, END};
static const Note P_HAPPY[] = {{C6, 90}, {0, 20}, {G6, 130}, END};
static const Note P_MUD[] = {{G3, 80}, END};
static const Note P_SICK[] = {{660, 140}, {0, 30}, {440, 220}, END};
static const Note P_FOCUS[] = {{C5, 110}, {E5, 110}, {G5, 110}, {C6, 160}, {E6, 260}, END};
static const Note P_BREAK[] = {{G5, 120}, {0, 40}, {E5, 120}, {0, 40}, {C5, 200}, END};
static const Note P_GROW[] = {{C5, 70}, {E5, 70}, {G5, 70}, {C6, 70}, {E6, 70}, {G6, 70}, {C7, 70}, {E7, 200}, END};
static const Note P_WARN[] = {{880, 120}, {0, 80}, {880, 120}, {0, 80}, {880, 120}, END};
static const Note P_CATCH[] = {{3000, 20}, END};
static const Note P_PLANT[] = {{E4, 70}, {0, 20}, {G4, 70}, END};
static const Note P_WATER[] = {{C7, 30}, {0, 25}, {A6, 30}, {0, 25}, {F6, 30}, {0, 25}, {D6, 30}, END};
static const Note P_HARVEST[] = {{900, 25}, {0, 30}, {G5, 70}, {B5, 70}, {D6, 110}, END};
static const Note P_COIN[] = {{B6, 50}, {E7, 90}, END};
static const Note P_COOK[] = {{E6, 150}, {0, 30}, {C6, 220}, END};
static const Note P_RAIN[] = {{C7, 20}, {0, 180}, {A6, 20}, {0, 230}, {E7, 20}, {0, 160}, {B6, 20}, {0, 220}, {F6, 20}, {0, 190}, {D6, 20}, END};
static const Note P_MISS[] = {{110, 120}, END};
static const Note P_SHAKE[] = {{300, 10}, {600, 10}, {300, 10}, {600, 10}, {300, 10}, {600, 10}, END};
static const Note P_END[] = {{G5, 100}, {C6, 100}, {E6, 100}, {G6, 240}, END};
static const Note *const PATTERNS[SND_COUNT] = {P_TAP, P_EAT, P_HAPPY, P_MUD, P_SICK, P_FOCUS, P_BREAK, P_GROW, P_WARN, P_CATCH,
                                               P_PLANT, P_WATER, P_HARVEST, P_COIN, P_COOK, P_RAIN, P_MISS, P_SHAKE, P_END};
static const uint8_t VOL[SND_COUNT] = {60, 80, 80, 90, 80, 90, 55, 85, 90, 60, 80, 60, 80, 70, 80, 50, 90, 70, 85};

static void play_note(const Note &n, uint8_t vol) {
  if (n.hz) {
    ledcChangeFrequency(PIN_SPEAKER, n.hz, 8);
    // duty sets loudness: 50 % is loudest for a square wave; scale by pattern volume and CYD_SOUND_VOLUME
    uint32_t d = (uint32_t)CYD_SOUND_VOLUME * vol / 90;
    ledcWrite(PIN_SPEAKER, d > 127 ? 127 : (d < 1 ? 1 : d));
  } else {
    ledcWrite(PIN_SPEAKER, 0);
  }
  vTaskDelay(pdMS_TO_TICKS(n.ms));
}

static void task(void *) {
  uint8_t ev;
  for (;;) {
    if (xQueueReceive(q, &ev, portMAX_DELAY) != pdTRUE) continue;
    if (ev >= SND_COUNT) continue;
    for (const Note *n = PATTERNS[ev]; n->ms; n++) play_note(*n, VOL[ev]);
    ledcWrite(PIN_SPEAKER, 0);
  }
}

void sound_init() {
  if (!ledcAttach(PIN_SPEAKER, 2000, 8)) { Serial.println("speaker LEDC failed"); return; }
  ledcWrite(PIN_SPEAKER, 0);
  q = xQueueCreate(6, 1);
  xTaskCreatePinnedToCore(task, "snd", 2048, NULL, 3, NULL, 0);
  ok = true;
}

void sound_play(Snd s) {
  if (!ok || !enabled || !q) return;
  uint8_t v = s;
  xQueueSend(q, &v, 0);
}
void sound_enable(bool on) { enabled = on; }
bool sound_ok() { return ok; }
void sound_shutdown() {
  if (q) xQueueReset(q);
  if (ok) ledcWrite(PIN_SPEAKER, 0);
}
