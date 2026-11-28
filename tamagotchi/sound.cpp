// Square-wave beeps through the ES8311 codec (I2S, 16 kHz). A small task plays queued patterns.
#include "pin_config.h"
#include "sound.h"
#include "ESP_I2S.h"
extern "C" {
#include "es8311.h"
}

static I2SClass i2s;
static QueueHandle_t q = nullptr;
static bool ok = false;
static es8311_handle_t esh = nullptr;
static volatile bool enabled = true;
static const int RATE = 16000;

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

static int16_t buf[256 * 2];

static void play_note(const Note &n, uint8_t vol) {
  int total = RATE * n.ms / 1000;
  int amp = 60 * vol;  // ~ -15 dBFS max
  int period = n.hz ? RATE / n.hz : 0;
  int ramp = RATE * 3 / 1000;  // 3 ms attack/release to avoid clicks
  int i = 0, ph = 0;
  while (i < total) {
    int k = 0;
    for (; k < 256 && i < total; k++, i++) {
      int16_t v = 0;
      if (period) {
        int a = amp;
        if (i < ramp) a = amp * i / ramp;
        else if (total - i < ramp) a = amp * (total - i) / ramp;
        v = (ph < period / 2) ? a : -a;
        if (++ph >= period) ph = 0;
      }
      buf[2 * k] = v;
      buf[2 * k + 1] = v;
    }
    i2s.write((uint8_t *)buf, k * 4);
  }
}

static void task(void *) {
  uint8_t ev;
  for (;;) {
    if (xQueueReceive(q, &ev, portMAX_DELAY) != pdTRUE) continue;
    if (ev >= SND_COUNT) continue;
    for (const Note *n = PATTERNS[ev]; n->ms; n++) play_note(*n, VOL[ev]);
    play_note({0, 40}, 0);  // flush with silence
  }
}

void sound_init() {
  pinMode(PA, OUTPUT);
  digitalWrite(PA, HIGH);
  i2s.setPins(BCLKPIN, WSPIN, DIPIN, DOPIN, MCLKPIN);
  if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) {
    Serial.println("I2S init failed");
    return;
  }
  gpio_hold_dis((gpio_num_t)PA);  // released after a deep-sleep hold
  es8311_handle_t es = es8311_create(0, ES8311_ADDRRES_0);
  esh = es;
  if (!es) { Serial.println("ES8311 create failed"); return; }
  const es8311_clock_config_t clk = {
    .mclk_inverted = false, .sclk_inverted = false, .mclk_from_mclk_pin = true,
    .mclk_frequency = RATE * 256, .sample_frequency = RATE};
  if (es8311_init(es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) {
    Serial.println("ES8311 init failed");
    return;
  }
  es8311_sample_frequency_config(es, clk.mclk_frequency, clk.sample_frequency);
  es8311_voice_volume_set(es, 75, NULL);
  q = xQueueCreate(6, 1);
  xTaskCreatePinnedToCore(task, "snd", 4096, NULL, 3, NULL, 0);
  ok = true;
}

void sound_play(Snd s) {
  if (!ok || !enabled || !q) return;
  uint8_t v = s;
  xQueueSend(q, &v, 0);
}
void sound_enable(bool on) { enabled = on; }
bool sound_ok() { return ok; }

// Before deep sleep / power off: mute the codec, stop I2S clocks, amp off and held low through sleep.
void sound_shutdown() {
  if (q) xQueueReset(q);
  if (esh) es8311_voice_mute(esh, true);
  if (ok) i2s.end();
  ok = false;
  digitalWrite(PA, LOW);
  gpio_hold_en((gpio_num_t)PA);
}
