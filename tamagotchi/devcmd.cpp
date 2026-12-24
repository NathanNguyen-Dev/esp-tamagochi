// Dev / QA serial commands (DESIGN.md section 8). Registered with devhook_set_app_handler().
#include "devcmd.h"
#include "diag.h"
#include "power.h"
#include <Preferences.h>
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"

extern bool g_shakeEvent;
void ui_dev_shake();

static void ok(const char *fmt = "", ...) {
  char b[200];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof(b), fmt, ap);
  va_end(ap);
  Serial.printf("OK %s\n", b);
}
static bool err(const char *r) { Serial.printf("ERR %s\n", r); return true; }

static const char *timer_key(uint8_t s) {
  static const char *n[] = {"IDLE", "FOCUS", "PAUSED", "BREAK", "LONG_BREAK", "DONE"};
  return n[s > 5 ? 0 : s];
}
static int item_of(const String &s) {
  for (int i = 0; i < IT_N; i++) if (s == ITEMS[i].key) return i;
  return -1;
}
static int stream_of(const String &s) {
  static const char *k[ST_N] = {"study", "karaoke", "gaming", "talk"};
  for (int i = 0; i < ST_N; i++) if (s == k[i]) return i;
  return -1;
}

static void dump_state() {
  Serial.printf(
      "{\"stage\":%d,\"form\":\"%s\",\"name\":\"%s\",\"hunger\":%.1f,\"happy\":%.1f,\"energy\":%.1f,\"hygiene\":%.1f,"
      "\"weight\":%.0f,\"xp\":%lu,\"level\":%d,\"coins\":%u,\"care\":%.1f,\"sick\":%d,\"asleep\":%d,\"lights_off\":%d,"
      "\"dust\":%d,\"age_h\":%.2f,\"neglect_h\":%.2f,",
      P.form, P.form ? "v2" : "v1", P.name, P.hunger, P.happy, P.energy, P.hygiene, P.weight, (unsigned long)P.xp,
      pet_level(), P.coins, P.care, P.sick, pet_asleep(), P.lightsOff, P.mess, pet_age_h(), P.neglectH);
  Serial.print("\"pantry\":{");
  for (int i = 0; i < IT_N; i++) Serial.printf("%s\"%s\":%u", i ? "," : "", ITEMS[i].key, PANTRY[i]);
  static const char *sk[ST_N] = {"study", "karaoke", "gaming", "talk"};
  Serial.printf("},\"live\":%d,\"stream\":\"%s\",\"viewers\":%d,\"peak\":%u,\"quality\":%d,\"superchats\":%lu,\"sc_coins\":%lu,"
                "\"sc_stream\":%u,\"sc_done\":%u,\"chat_fans\":%u,\"raid\":%u,",
                study_focus_running(), sk[P.streamType < ST_N ? P.streamType : 0], studio_viewers(), P.peak, studio_quality(),
                (unsigned long)P.superchats, (unsigned long)P.scCoins, P.lastScCoins, P.scDone, P.chatFans, P.raid);
  Serial.printf(
      "\"timer\":\"%s\",\"remain\":%lu,\"session\":%d,\"done_in_set\":%d,\"preset\":%d,\"today_min\":%u,\"sessions\":%lu,"
      "\"today_sessions\":%u,\"streak\":%u,\"best_streak\":%u,\"fans\":%lu,\"mail\":%d,\"dishes\":%lu,\"times_sick\":%u,"
      "\"fast\":%lu,\"clock\":\"%02d:%02d\",\"sky\":%d,\"bright\":%d,\"sound\":%d,\"sound_hw\":%d,\"screen\":\"%s\","
      "\"tile\":%d,\"last_reset\":\"%s\",\"crashes\":%lu,\"heap\":%u,\"psram\":%u,\"uptime_s\":%lu}\n",
      timer_key(T.state), (unsigned long)study_remain_s(), T.done + 1, T.done, S.preset, P.todayMin,
      (unsigned long)P.sessions, P.todaySessions, P.streak, P.bestStreak, (unsigned long)P.fans, P.mail,
      (unsigned long)P.dishesCooked, P.timesSick, (unsigned long)hw_fast(), hw_hour(now_s()), hw_minute(now_s()),
      sky_now(), S.bright, S.sound, sound_ok(), ui_screen_name(), ui_tile(), diag_reset_reason(),
      (unsigned long)diag_crashes(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned long)(millis() / 1000));
}

static void go_home() {
  if (ov_kind() != OV_NONE) ov_close();
  ui_goto(TILE_HOME, false);
}

static bool screen_cmd(const String &a1) {
  static const char *tiles[] = {"stats", "home", "studio", "study", "settings"};
  for (int i = 0; i < 5; i++)
    if (a1 == tiles[i]) { if (ov_kind() != OV_NONE) ov_close(); ui_goto(i, false); return true; }
  if (a1 == "care") { go_home(); ov_open_care(); }
  else if (a1 == "feed") { go_home(); ov_open_feed(); }
  else if (a1 == "games") { go_home(); ov_open_games(); }
  else if (a1 == "golive") { if (ov_kind() != OV_NONE) ov_close(); ui_goto(TILE_STUDIO, false); ov_open_golive(); }
  else if (a1 == "shop" || a1 == "market" || a1 == "buy") { ui_goto(TILE_STUDIO, false); ov_open_shop(); }
  else if (a1 == "kitchen") { go_home(); ov_open_kitchen(); }
  else if (a1 == "cooking") { go_home(); ov_open_cooking(0, false); }
  else if (a1 == "burnt") { go_home(); ov_open_cooking(RECIPE_BEEF, true); }
  else if (a1 == "catch" || a1 == "aim") ov_open_game(0);
  else if (a1 == "pull" || a1 == "karaoke") ov_open_game(1);
  else if (a1 == "shake" || a1 == "gacha") ov_open_game(2);
  else if (a1 == "puzzle") ov_open_game(3);
  else if (a1 == "result") { go_home(); ov_open_result(0, 12, false); }
  else if (a1 == "done") { ui_goto(TILE_STUDIO, false); ov_open_done(true); }
  else if (a1 == "growup") { go_home(); ov_open_growup(false); }
  else if (a1 == "alert") { go_home(); ov_open_alert(AL_NEGLECT); }
  else if (a1 == "leaves") { go_home(); ov_open_alert(AL_LEAVES); }
  else if (a1 == "welcome") ov_open_welcome();
  else if (a1 == "goodnight") ov_open_goodnight(false);   // the card only: nothing powers down
  else if (a1 == "reset") { ui_goto(TILE_SETTINGS, false); ov_open_alert(AL_RESET); }
  else if (a1 == "skip") { ui_goto(TILE_STUDY, false); ov_open_alert(AL_SKIP); }
  else if (a1 == "party") { if (ov_kind() != OV_NONE) ov_close(); ui_goto(TILE_STUDIO, false); studio_party(); }
  else return false;
  return true;
}

bool devcmd_handle(const String &raw) {
  if (!raw.startsWith("POWER")) hw_wake();
  String c = raw;
  c.trim();
  String up = c;
  up.toUpperCase();
  int sp = up.indexOf(' ');
  String cmd = sp < 0 ? up : up.substring(0, sp);
  String arg = sp < 0 ? "" : up.substring(sp + 1);
  arg.trim();
  String argLow = arg;
  argLow.toLowerCase();
  String a1 = argLow, a2 = "";
  int sp2 = argLow.indexOf(' ');
  if (sp2 >= 0) { a1 = argLow.substring(0, sp2); a2 = argLow.substring(sp2 + 1); a2.trim(); }

  if (cmd == "STATE") { dump_state(); return true; }

  if (cmd == "SWIPE") {
    int t = ui_tile() + (a1 == "l" || a1 == "left" ? 1 : -1);
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(constrain(t, 0, 4), true);
    ok("%s", ui_screen_name());
    return true;
  }
  if (cmd == "SCREEN") {
    if (!screen_cmd(a1)) return err("screen?");
    ok("%s", ui_screen_name());
    return true;
  }

  if (cmd == "SET") {
    float v = a2.toFloat();
    if (a1 == "hunger") P.hunger = clamp100(v);
    else if (a1 == "happy") P.happy = clamp100(v);
    else if (a1 == "energy") P.energy = clamp100(v);
    else if (a1 == "hygiene" || a1 == "clean") P.hygiene = clamp100(v);
    else if (a1 == "weight") P.weight = constrain(v, 100, 3000);
    else if (a1 == "xp") P.xp = max(0.f, v);
    else if (a1 == "coins") P.coins = constrain((int)v, 0, 9999);
    else if (a1 == "care") P.care = clamp100(v);
    else if (a1 == "age_h") P.born = now_s() - (uint32_t)(max(0.f, v) * 3600);
    else if (a1 == "neglect_h") {
      P.neglectH = max(0.f, v);
      if (v < 12) P.neglectWarn = 0;
      else if (v < 36) P.neglectWarn = min<uint8_t>(P.neglectWarn, 1);
    }
    else if (a1 == "streak") { P.streak = max(0, (int)v); if (P.streak > P.bestStreak) P.bestStreak = P.streak; }
    else if (a1 == "today_min") P.todayMin = max(0, (int)v);
    else if (a1 == "sessions") P.sessions = max(0, (int)v);
    else if (a1 == "dust" || a1 == "mud") P.mess = constrain((int)v, 0, 3);
    else if (a1 == "fans") P.fans = max(0, (int)v);
    else if (a1 == "gifts" || a1 == "mail") P.mail = constrain((int)v, 0, 9);
    else return err("stat?");
    store_save();
    ui_refresh();
    ok("%s=%s", a1.c_str(), a2.c_str());
    return true;
  }

  if (cmd == "STAGE") {
    int s = arg.toInt();
    if (!arg.length() || s < 0 || s > 1) return err("0|1");
    pet_set_form(s);
    if (ov_kind() == OV_GROWUP) ov_close();
    store_save();
    ui_refresh();
    ok("%s", P.form ? "v2" : "v1");
    return true;
  }

  if (cmd == "EVOLVE" || cmd == "GROWUP") {
    go_home();
    ov_open_growup(P.form == F_V1);
    ok("growup");
    return true;
  }

  if (cmd == "POSE") {
    static const char *names[] = {"idle", "blink", "happy", "sad", "sleep", "eat", "study", "sick", "sing", "prize", "cook",
                                  "hi", "angry", "love", "tired", "sulk", "rude", "cheer", "chew", "game", "talk"};
    static const uint8_t poses[] = {PS_IDLE, PS_BLINK, PS_HAPPY, PS_SAD, PS_SLEEP, PS_EAT, PS_STUDY, PS_SICK, PS_SING, PS_PRIZE,
                                    PS_COOK, PS_HI, PS_ANGRY, PS_LOVE, PS_TIRED, PS_SULK, PS_RUDE, PS_CHEER, PS_EAT_SLOW, PS_GAME, PS_TALK};
    for (int i = 0; i < 21; i++)
      if (a1 == names[i]) { g_forcePose = poses[i]; g_forceUntil = millis() + 10000; ok("%s", names[i]); return true; }
    if (a1 == "none" || a1 == "off") { g_forcePose = -1; ok("none"); return true; }
    return err("pose?");
  }

  if (cmd == "ANIM") {
    go_home();
    if (a1 == "eat") home_action(ACT_EAT, IT_CUPCAKE);
    else if (a1 == "bath" || a1 == "clean") home_action(ACT_POLISH);
    else if (a1 == "med") home_action(ACT_MED, 2);
    else if (a1 == "pet") home_action(ACT_PET);
    else if (a1 == "refuse") home_action(ACT_REFUSE);
    else if (a1 == "happy") home_action(ACT_HAPPY);
    else if (a1 == "hi") home_action(ACT_HI, 1);
    else if (a1 == "angry") home_action(ACT_ANGRY, 1);
    else if (a1 == "rude") home_action(ACT_RUDE, 1);
    else if (a1 == "sad") home_action(ACT_SAD);
    else if (a1 == "prize" || a1 == "harvest") home_action(ACT_PRIZE, 1);
    else if (a1 == "cook") home_action(ACT_COOK);
    else return err("anim?");
    ok("%s", a1.c_str());
    return true;
  }

  if (cmd == "DUST" || cmd == "MUD") {
    int n = arg.length() ? arg.toInt() : 1;
    n = constrain(n, 1, 3);
    for (int i = 0; i < n; i++) pet_add_dust();
    store_save();
    ui_refresh();
    ok("dust=%d", P.mess);
    return true;
  }

  if (cmd == "POLISH" || cmd == "BATH" || cmd == "CLEAN") {
    go_home();
    home_action(ACT_POLISH);
    pet_polish();
    ok("polish");
    return true;
  }

  if (cmd == "SICK") {
    if (arg.toInt()) pet_make_sick("dev");
    else { P.sick = 0; P.sickDoses = 0; }
    store_save();
    ui_refresh();
    ok("sick=%d", P.sick);
    return true;
  }

  if (cmd == "SLEEP") {
    bool off = arg.toInt() != 0;
    pet_set_lights(off);
    if (!off) P.dozing = 0;
    ui_refresh();
    ok("lights_off=%d", P.lightsOff);
    return true;
  }

  if (cmd == "FEED") {
    int it = item_of(a1);
    if (it < 0) return err("item?");
    go_home();
    bool again = false;
    FeedRes r = pet_eat((Item)it, true, &again);
    if (r == FEED_OK) home_action(ACT_EAT, it | (again ? 0x100 : 0));
    else home_action(ACT_REFUSE);
    ok("%s", r == FEED_OK ? "ate" : "refused");
    return true;
  }

  // ---------------------------------------------------------------- stream studio
  if (cmd == "STREAM") {   // STREAM <study|karaoke|gaming|talk> [now]: go live from the Studio (3-2-1, or at once with "now")
    int t = stream_of(a1);
    if (t < 0) return err("study|karaoke|gaming|talk [now]");
    if (study_phase_active()) return err("timer is running");
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_STUDIO, false);
    if (a2 == "now") { studio_set_next_type(t); study_start_focus(); study_ui_refresh(); }
    else studio_go_live(t);
    ok("stream %s", a1.c_str());
    return true;
  }
  if (cmd == "SUPERCHAT") {
    if (!study_focus_running()) return err("not live");
    studio_dev_superchat();
    ok("superchat +%d", g_lastSuperchat);
    return true;
  }
  if (cmd == "THANKS") {   // answer the newest superchat as a tap would
    ok("%s", studio_superchat_thanks() ? "doubled" : "too late");
    ui_refresh();
    return true;
  }
  if (cmd == "RAID") {   // RAID: raiders arrive | RAID welcome | RAID miss
    if (a1 == "welcome") { ok("%s", studio_raid_welcome() ? "welcomed" : "no raid"); ui_refresh(); return true; }
    if (a1 == "miss") { studio_raid_dismiss(); ui_refresh(); ok("dismissed"); return true; }
    studio_dev_raid();
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_STUDIO, false);
    ok("raid=%d", P.raid);
    return true;
  }
  if (cmd == "CHAT") {   // read chat as a tap on her would
    ok("%s chat_fans=%u", studio_read_chat() ? "+1 fan" : "no fan", P.chatFans);
    ui_refresh();
    return true;
  }
  if (cmd == "BURN") {   // BURN 0|1|auto: the next fried beef never / always burns, or back to chance
    g_forceBurn = a1 == "auto" ? -1 : (a1.toInt() ? 1 : 0);
    ok("burn=%d", g_forceBurn);
    return true;
  }
  if (cmd == "PANTRY") {
    int it = item_of(a1);
    if (it < 0) return err("item?");
    PANTRY[it] = constrain(a2.toInt(), 0, 999);
    store_save();
    ui_refresh();
    ok("%s=%u", ITEMS[it].key, PANTRY[it]);
    return true;
  }
  if (cmd == "COINS") {
    P.coins = constrain(a1.toInt(), 0, 9999);
    store_save();
    ui_refresh();
    ok("coins=%u", P.coins);
    return true;
  }
  if (cmd == "XP") {
    P.xp = max(0, (int)a1.toInt());
    store_save();
    ui_refresh();
    ok("xp=%lu level=%d", (unsigned long)P.xp, pet_level());
    return true;
  }
  if (cmd == "LEVEL") {
    int lv = constrain((int)a1.toInt(), 1, 50);
    uint32_t x = 0;
    for (int l = 1; l < lv; l++) x += 100 * l;
    P.xp = x;
    store_save();
    ui_refresh();
    ok("level=%d", pet_level());
    return true;
  }
  if (cmd == "COOK") {   // COOK <jam|salad|pie|beef>: cook for free and show the result
    static const char *rk[RECIPE_N] = {"jam", "salad", "pie", "beef"};
    int r = -1;
    for (int i = 0; i < RECIPE_N; i++) if (a1 == rk[i]) r = i;
    if (r < 0) return err("jam|salad|pie|beef");
    bool burnt = false;
    kitchen_cook(r, true, &burnt);
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_HOME, false);
    ov_open_cooking(r, burnt);
    ui_refresh();
    ok("cooked %s%s", rk[r], burnt ? " (burnt)" : "");
    return true;
  }
  if (cmd == "BUY") {
    int it = item_of(a1);
    if (it < 0) return err("item?");
    bool done = shop_buy((Item)it);
    ui_refresh();
    ok("%s coins=%u", done ? "bought" : "not bought", P.coins);
    return true;
  }
  if (cmd == "GAME") {
    int g = (a1 == "catch" || a1 == "aim") ? 0 : (a1 == "pull" || a1 == "karaoke") ? 1 : (a1 == "shake" || a1 == "gacha") ? 2 : a1 == "puzzle" ? 3 : -1;
    if (g < 0) {
      // legacy: GAME start|end [score]
      if (a1 == "start") { ov_open_game(0); ok("catch"); return true; }
      if (a1 == "end") { ov_game_end_now(a2.length() ? a2.toInt() : -1); ok("result"); return true; }
      return err("GAME <aim|karaoke|gacha|puzzle> [end <score>]");
    }
    String verb = a2, sc = "";
    int sp3 = a2.indexOf(' ');
    if (sp3 >= 0) { verb = a2.substring(0, sp3); sc = a2.substring(sp3 + 1); sc.trim(); }
    if (verb == "end") {
      OvKind k = ov_kind();
      bool sameRunning = (g == 0 && k == OV_AIM) || (g == 1 && k == OV_KARAOKE) || (g == 2 && k == OV_GACHA) || (g == 3 && k == OV_PUZZLE);
      if (sameRunning) ov_game_end_now(sc.length() ? sc.toInt() : -1);
      else ov_open_result(g, sc.length() ? sc.toInt() : 0, true);
      ok("result");
    } else {
      ov_open_game(g);
      ok("%s", ov_name());
    }
    return true;
  }
  if (cmd == "SHAKE") {
    g_shakeEvent = true;
    ui_dev_shake();
    ok("shake");
    return true;
  }
  if (cmd == "PARTY") {
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_STUDIO, false);
    studio_party();
    ok("party");
    return true;
  }
  if (cmd == "SKY") {
    g_skyOverride = a1 == "day" ? 0 : a1 == "dusk" ? 1 : a1 == "night" ? 2 : -1;
    if (a1 != "auto" && g_skyOverride < 0) return err("day|dusk|night|auto");
    ok("sky=%s", a1.c_str());
    return true;
  }

  // ---------------------------------------------------------------- time / timer / settings
  if (cmd == "FAST") {
    int n = arg.toInt();
    if (n < 1 || n > 3600) return err("1-3600");
    hw_set_fast(n);
    ok("fast=%d", n);
    return true;
  }
  if (cmd == "TIMER") {
    if (a1 == "sec") {
      int n = a2.toInt();
      if (n < 0) return err("n");
      study_set_remain(n);
    } else if (a1 == "start") {
      if (T.state == T_IDLE || T.state == T_PAUSED) study_primary();
    } else if (a1 == "pause") { if (T.state == T_FOCUS || T.state == T_BREAK || T.state == T_LONG) study_primary(); }
    else if (a1 == "resume") { if (T.state == T_PAUSED) study_primary(); }
    else if (a1 == "reset") study_reset();
    else if (a1 == "skip") {
      if (T.state == T_FOCUS || (T.state == T_PAUSED && T.pausedFrom == T_FOCUS)) study_skip_confirmed();
      else study_skip();
    }
    else if (a1 == "done") study_finish_now();
    else if (a1 == "focus") study_start_focus();
    else if (a1 == "break") study_start_break(false);
    else if (a1 == "long") study_start_break(true);
    else if (a1 == "idle") { if (ov_kind() == OV_DONE) ov_close(); study_go_idle(); }
    else return err("timer?");
    study_ui_refresh();
    ok("%s remain=%lu", timer_key(T.state), (unsigned long)study_remain_s());
    return true;
  }
  if (cmd == "PRESET") {
    int p = a1 == "25" ? 0 : a1 == "50" ? 1 : a1 == "15" ? 2 : a1 == "custom" ? 3 : -1;
    if (p < 0) return err("25|50|15|custom");
    if (T.state != T_IDLE) study_go_idle();
    study_set_preset(p);
    study_ui_refresh();
    ok("%s", study_preset_label());
    return true;
  }
  if (cmd == "TIME") {
    int h, m;
    if (sscanf(arg.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return err("HH:MM");
    int32_t d = hw_set_clock(h, m);
    pet_time_shift(d);
    study_time_shift(d);
    ok("%02d:%02d", h, m);
    return true;
  }
  if (cmd == "ALERT") {
    if (a1 == "neglect") { go_home(); ov_open_alert(AL_NEGLECT); }
    else if (a1 == "leaves" || a1 == "runaway") { go_home(); ov_open_alert(AL_LEAVES); }
    else if (a1 == "none") { if (ov_kind() == OV_ALERT) ov_close(); }
    else return err("neglect|leaves|none");
    ok("%s", a1.c_str());
    return true;
  }
  if (cmd == "NAME") {
    if (sp < 0) return err("name");
    String n = c.substring(sp + 1);
    n.trim();
    if (!n.length()) return err("name");
    pet_set_name(n.c_str());
    store_save();
    ui_refresh();
    ok("%s", P.name);
    return true;
  }
  if (cmd == "BRIGHT") {
    int b = arg.toInt();
    if (b < 1 || b > 5) return err("1-5");
    S.bright = b;
    hw_set_bright_level(b);
    store_save_settings();
    settings_refresh();
    ok("bright=%d", b);
    return true;
  }
  if (cmd == "SOUND") {
    S.sound = arg.toInt() ? 1 : 0;
    sound_enable(S.sound);
    store_save_settings();
    settings_refresh();
    if (S.sound) sound_play(SND_HAPPY);
    ok("sound=%d", S.sound);
    return true;
  }
  if (cmd == "BEEP") {
    int s = arg.toInt();
    if (s < 0 || s >= SND_COUNT) return err("0-18");
    sound_play((Snd)s);
    ok("beep %d", s);
    return true;
  }
  if (cmd == "SCROLL") {
    int dy = (a1 == "top") ? 0 : a1.toInt();
    if (ui_tile() == TILE_STATS) stats_scroll(dy);
    else if (ui_tile() == TILE_SETTINGS) settings_scroll(dy);
    else return err("only on stats/settings");
    ok("scrolled %d", dy);
    return true;
  }
  if (cmd == "TOUCHLOG") { hw_touch_log(a1.toInt() != 0); ok("touchlog=%d", a1.toInt() != 0); return true; }
  if (cmd == "HOMEHIDE") {  // HOMEHIDE <mask>: 1 arcs 2 badges 4 pet 8 (unused) 16 clock/pill 32 care/chip 64 scene 128 shadow
    extern void home_debug_hide(int);
    home_debug_hide(a1.toInt());
    ui_goto(TILE_HOME, false);
    uint32_t f0 = hw_flush_us(), t0 = micros();
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(NULL);
    ok("home redraw %lums (flush %lums)", (unsigned long)((micros() - t0) / 1000), (unsigned long)((hw_flush_us() - f0) / 1000));
    return true;
  }
  if (cmd == "HIDESCENE") { extern void scene_debug_hide(bool); scene_debug_hide(a1.toInt()); ok("hidescene"); return true; }
  if (cmd == "FLUSH") {  // FLUSH dma | FLUSH default dma|gfx (boot default, NVS)
    if (a1 == "dma") { bool okk = hw_flush_dma(); ok("dma=%d", okk); return true; }
    if (a1 == "default") {
      Preferences pr;
      pr.begin("tuffet", false);
      pr.putUChar("flushdma", a2 == "dma");
      pr.end();
      ok("default=%s", a2 == "dma" ? "dma" : "gfx");
      return true;
    }
    ok("mode=%s", hw_flush_is_dma() ? "dma" : "gfx");
    return true;
  }
  if (cmd == "POWER") {  // POWER screenoff | wake | sleep | off | menu
    if (a1 == "screenoff") { hw_screen_off(); ok("screen off"); return true; }
    if (a1 == "wake") { hw_wake(); ok("awake"); return true; }
    if (a1 == "menu") { ov_open_alert(AL_POWER); ok("menu"); return true; }
    if (a1 == "sleep") { ok("deep sleep in ~1.4 s, wake timer %lus", (unsigned long)power_next_wake_s()); Serial.flush(); power_sleep_now(); return true; }
    if (a1 == "off") { ok("power off in ~1.8 s"); Serial.flush(); power_off_now(); return true; }
    return err("screenoff|wake|sleep|off|menu");
  }
  if (cmd == "POWERINFO") {
    char b[160];
    hw_power_info(b, sizeof(b));
    ok("%s wake=%s reset=%s screen_off=%s auto_sleep=%s screen=%s next_wake=%lus", b, hw_wake_cause(), diag_reset_reason(),
       power_screen_label(), power_deep_label(), hw_display_asleep() ? "off" : "on", (unsigned long)power_next_wake_s());
    return true;
  }
  if (cmd == "HANG") {  // watchdog test: busy-loop the app task; the task WDT must reboot the board
    ok("hanging...");
    Serial.flush();
    for (;;) {}
  }
  if (cmd == "DIAG") {
    ok("reset=%s crashes=%lu last_assert=%s heap=%u min_heap=%u psram=%u", diag_reset_reason(), (unsigned long)diag_crashes(),
       diag_last_assert(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
       (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return true;
  }
  if (cmd == "BENCH") {  // full-screen redraw time per tile: total / flush
    char out[200];
    int len = 0;
    int keep = ui_tile();
    for (int t = 0; t < 5; t++) {
      ui_goto(t, false);
      lv_refr_now(NULL);
      uint32_t f0 = hw_flush_us(), t0 = micros();
      lv_obj_invalidate(lv_scr_act());
      lv_refr_now(NULL);
      uint32_t tot = micros() - t0, fl = hw_flush_us() - f0;
      len += snprintf(out + len, sizeof(out) - len, "t%d=%lu/%lums ", t, (unsigned long)(tot / 1000), (unsigned long)(fl / 1000));
    }
    ui_goto(keep, false);
    ok("%s", out);
    return true;
  }
  if (cmd == "PERF") { char b[200]; hw_perf(b, sizeof(b)); ok("%s", b); return true; }
  if (cmd == "SAVE") {
    if (a1 == "v2") { store_dev_save_v2(); ok("saved in v2 layout"); return true; }   // then LOAD runs the upgrade
    if (a1 == "garden") { store_dev_save_garden(); ok("saved as a garden-era save"); return true; }   // then LOAD migrates it
    store_save(); store_save_settings(); ok("saved"); return true;
  }
  if (cmd == "LOAD") { store_init(); hw_set_bright_level(S.bright); sound_enable(S.sound); ui_refresh(); ok("loaded"); return true; }
  if (cmd == "RESET") {
    if (ov_kind() != OV_NONE) ov_close();
    pet_reset_all();
    ui_refresh();
    ok("new unit");
    return true;
  }
  if (cmd == "WIPE") {
    if (ov_kind() != OV_NONE) ov_close();
    store_wipe();
    hw_set_bright_level(S.bright);
    sound_enable(S.sound);
    ui_refresh();
    ok("wiped");
    return true;
  }
  if (cmd == "HELP") {
    ok("STATE SCREEN SWIPE SET STAGE EVOLVE POSE ANIM DUST POLISH SICK SLEEP FEED STREAM SUPERCHAT THANKS RAID CHAT BURN "
       "PANTRY COINS XP LEVEL COOK BUY GAME SHAKE PARTY SKY FAST TIMER PRESET TIME ALERT "
       "NAME BRIGHT SOUND BEEP SCROLL PERF SAVE LOAD RESET WIPE (+devhook: SHOT TAP HOLD DRAG PING)");
    return true;
  }
  return false;
}
