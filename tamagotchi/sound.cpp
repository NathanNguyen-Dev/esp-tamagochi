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
static volatile bool enabled = true;
static const int RATE = 16000;

struct Note { uint16_t hz; uint16_t ms; };  // hz 0 = rest

#define END {0, 0}
static const Note P_TAP[] = {{2000, 15}, END};
static const Note P_EAT[] = {{900, 45}, {0, 25}, {1200, 45}, {0, 25}, {1600, 60}, END};
static const Note P_HAPPY[] = {{1047, 90}, {0, 20}, {1568, 130}, END};
static const Note P_POOP[] = {{220, 160}, END};
static const Note P_SICK[] = {{660, 140}, {0, 30}, {440, 220}, END};
static const Note P_FOCUS[] = {{523, 110}, {659, 110}, {784, 110}, {1047, 160}, {1319, 260}, END};
static const Note P_BREAK[] = {{784, 120}, {0, 40}, {659, 120}, {0, 40}, {523, 200}, END};
static const Note P_EVOLVE[] = {{523, 70}, {659, 70}, {784, 70}, {1047, 70}, {1319, 70}, {1568, 70}, {2093, 70}, {2637, 200}, END};
static const Note P_WARN[] = {{880, 120}, {0, 80}, {880, 120}, {0, 80}, {880, 120}, END};
static const Note P_CATCH[] = {{3000, 20}, END};
static const Note *const PATTERNS[SND_COUNT] = {P_TAP, P_EAT, P_HAPPY, P_POOP, P_SICK, P_FOCUS, P_BREAK, P_EVOLVE, P_WARN, P_CATCH};
// softer volume for the "soft" patterns
static const uint8_t VOL[SND_COUNT] = {60, 80, 80, 90, 80, 90, 55, 85, 90, 60};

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
  es8311_handle_t es = es8311_create(0, ES8311_ADDRRES_0);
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
