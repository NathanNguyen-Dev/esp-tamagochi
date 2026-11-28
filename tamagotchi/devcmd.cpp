// Dev / QA serial commands (DESIGN.md section 8). Registered with devhook_set_app_handler().
#include "devcmd.h"
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"

static void ok(const char *fmt = "", ...) {
  char b[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof(b), fmt, ap);
  va_end(ap);
  Serial.printf("OK %s\n", b);
}
static bool err(const char *r) { Serial.printf("ERR %s\n", r); return true; }

static const char *form_key(uint8_t f) {
  static const char *n[] = {"egg", "baby", "teen", "sage", "doze"};
  return n[f > 4 ? 0 : f];
}
static const char *timer_key(uint8_t s) {
  static const char *n[] = {"IDLE", "FOCUS", "PAUSED", "BREAK", "LONG_BREAK", "DONE"};
  return n[s > 5 ? 0 : s];
}

static void dump_state() {
  Serial.printf(
      "{\"stage\":%d,\"form\":\"%s\",\"name\":\"%s\",\"hunger\":%.1f,\"happy\":%.1f,\"energy\":%.1f,\"hygiene\":%.1f,"
      "\"weight\":%.1f,\"xp\":%lu,\"coins\":%u,\"care\":%.1f,\"sick\":%d,\"asleep\":%d,\"lights_off\":%d,\"poops\":%d,"
      "\"age_h\":%.2f,\"neglect_h\":%.2f,\"egg\":%.2f,\"timer\":\"%s\",\"remain\":%lu,\"session\":%d,\"done_in_set\":%d,"
      "\"preset\":%d,\"today_min\":%u,\"sessions\":%lu,\"today_sessions\":%u,\"streak\":%u,\"best_streak\":%u,"
      "\"times_sick\":%u,\"fast\":%lu,\"clock\":\"%02d:%02d\",\"bright\":%d,\"sound\":%d,\"sound_hw\":%d,\"screen\":\"%s\","
      "\"tile\":%d}\n",
      P.form > 2 ? 3 : P.form, form_key(P.form), P.name, P.hunger, P.happy, P.energy, P.hygiene, P.weight,
      (unsigned long)P.xp, P.coins, P.care, P.sick, pet_asleep(), P.lightsOff, P.poops, pet_age_h(), P.neglectH,
      pet_egg_progress(), timer_key(T.state), (unsigned long)study_remain_s(), T.done + 1, T.done, S.preset, P.todayMin,
      (unsigned long)P.sessions, P.todaySessions, P.streak, P.bestStreak, P.timesSick, (unsigned long)hw_fast(),
      hw_hour(now_s()), hw_minute(now_s()), S.bright, S.sound, sound_ok(), ui_screen_name(), ui_tile());
}

static int food_of(const String &s) {
  for (int i = 0; i < FOOD_N; i++) if (s == FOODS[i].key) return i;
  return -1;
}

bool devcmd_handle(const String &raw) {
  hw_wake();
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

  if (cmd == "SCREEN" || cmd == "SWIPE") {
    if (cmd == "SWIPE") {
      int t = ui_tile() + (a1 == "l" || a1 == "left" ? 1 : -1);
      if (ov_kind() != OV_NONE) ov_close();
      ui_goto(constrain(t, 0, 3), true);
      ok("%s", ui_screen_name());
      return true;
    }
    if (a1 == "home" || a1 == "stats" || a1 == "study" || a1 == "settings") {
      if (ov_kind() != OV_NONE) ov_close();
      ui_goto(a1 == "stats" ? 0 : a1 == "home" ? 1 : a1 == "study" ? 2 : 3, false);
    } else if (a1 == "care") { ui_goto(TILE_HOME, false); ov_open_care(); }
    else if (a1 == "feed") { ui_goto(TILE_HOME, false); ov_open_feed(); }
    else if (a1 == "play") ov_open_play();
    else if (a1 == "result") { ui_goto(TILE_HOME, false); ov_open_result(12, false); }
    else if (a1 == "hatch") ov_open_hatch(P.form != F_EGG);
    else if (a1 == "evolve") {
      int from = P.form == F_EGG ? F_BABY : P.form, to;
      if (from == F_BABY) to = F_TEEN;
      else if (from == F_TEEN) to = (P.care >= 70 && P.teenFocusMin >= 150) ? F_SAGE : F_DOZE;
      else { to = from; from = F_TEEN; }
      ov_open_evolve(from, to, false);
    }
    else if (a1 == "alert") ov_open_alert(AL_NEGLECT);
    else if (a1 == "runaway") ov_open_alert(AL_RUNAWAY);
    else if (a1 == "done") { ui_goto(TILE_STUDY, false); ov_open_done(true); }
    else if (a1 == "reset") { ui_goto(TILE_SETTINGS, false); ov_open_alert(AL_RESET); }
    else if (a1 == "skip") { ui_goto(TILE_STUDY, false); ov_open_alert(AL_SKIP); }
    else return err("screen?");
    ok("%s", ui_screen_name());
    return true;
  }

  if (cmd == "SET") {
    float v = a2.toFloat();
    if (a1 == "hunger") P.hunger = clamp100(v);
    else if (a1 == "happy") P.happy = clamp100(v);
    else if (a1 == "energy") P.energy = clamp100(v);
    else if (a1 == "hygiene" || a1 == "clean") P.hygiene = clamp100(v);
    else if (a1 == "weight") P.weight = constrain(v, 1, 99);
    else if (a1 == "xp") P.xp = max(0.f, v);
    else if (a1 == "coins") P.coins = constrain((int)v, 0, 999);
    else if (a1 == "care") P.care = clamp100(v);
    else if (a1 == "age_h") { if (P.form != F_EGG) P.born = now_s() - (uint32_t)(max(0.f, v) * 3600); }
    else if (a1 == "neglect_h") { P.neglectH = max(0.f, v); if (v < 12) P.neglectWarn = 0; else if (v < 36) P.neglectWarn = min<uint8_t>(P.neglectWarn, 1); }
    else if (a1 == "streak") { P.streak = max(0, (int)v); if (P.streak > P.bestStreak) P.bestStreak = P.streak; }
    else if (a1 == "today_min") P.todayMin = max(0, (int)v);
    else if (a1 == "sessions") P.sessions = max(0, (int)v);
    else if (a1 == "teen_focus") P.teenFocusMin = max(0, (int)v);
    else return err("stat?");
    store_save();
    ui_refresh();
    ok("%s=%s", a1.c_str(), a2.c_str());
    return true;
  }

  if (cmd == "STAGE") {
    int s = arg.toInt();
    if (s < 0 || s > 4 || !arg.length()) return err("0-4");
    if (s == 0) { pet_set_form(F_EGG); }
    else {
      if (P.form == F_EGG) { pet_hatch(); }
      pet_set_form(s);
    }
    if (ov_kind() == OV_HATCH || ov_kind() == OV_EVOLVE) ov_close();
    store_save();
    ui_refresh();
    ok("%s", form_key(P.form));
    return true;
  }

  if (cmd == "EVOLVE") {
    if (P.form == F_EGG) { ov_hatch_now(); ok("hatch"); return true; }
    if (P.form >= F_SAGE) return err("already adult");
    int to = P.form == F_BABY ? F_TEEN : ((P.care >= 70 && P.teenFocusMin >= 150) ? F_SAGE : F_DOZE);
    ui_goto(TILE_HOME, false);
    ov_open_evolve(P.form, to, true);
    ok("%s", form_key(to));
    return true;
  }

  if (cmd == "HATCH") {
    if (P.form != F_EGG) return err("not an egg");
    ov_hatch_now();
    ok("hatching");
    return true;
  }

  if (cmd == "POSE") {
    static const char *names[] = {"idle", "blink", "happy", "sad", "sleep", "eat", "study", "sick"};
    static const uint8_t poses[] = {POSE_IDLE_0, POSE_BLINK, POSE_HAPPY, POSE_SAD, POSE_SLEEP_0, POSE_EAT_0, POSE_STUDY_0, POSE_SICK};
    for (int i = 0; i < 8; i++)
      if (a1 == names[i]) { g_forcePose = poses[i]; g_forceUntil = millis() + 10000; ok("%s", names[i]); return true; }
    if (a1 == "none" || a1 == "off") { g_forcePose = -1; ok("none"); return true; }
    return err("pose?");
  }

  if (cmd == "ANIM") {
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_HOME, false);
    if (a1 == "eat") home_action(ACT_EAT, FOOD_BUN);
    else if (a1 == "clean") home_action(ACT_CLEAN);
    else if (a1 == "med") home_action(ACT_MED, 2);
    else if (a1 == "pet") home_action(ACT_PET);
    else if (a1 == "refuse") home_action(ACT_REFUSE);
    else if (a1 == "happy") home_action(ACT_HAPPY);
    else return err("anim?");
    ok("%s", a1.c_str());
    return true;
  }

  if (cmd == "POOP") {
    int n = arg.length() ? arg.toInt() : 1;
    n = constrain(n, 1, 3);
    for (int i = 0; i < n; i++) pet_add_poop();
    store_save();
    ui_refresh();
    ok("poops=%d", P.poops);
    return true;
  }

  if (cmd == "CLEAN") {
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_HOME, false);
    home_action(ACT_CLEAN);
    pet_clean();
    ok("clean");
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
    int f = food_of(a1);
    if (f < 0) return err("food?");
    if (ov_kind() != OV_NONE) ov_close();
    ui_goto(TILE_HOME, false);
    FeedRes r = pet_feed((FoodId)f, true);
    if (r == FEED_OK) home_action(ACT_EAT, f);
    else home_action(ACT_REFUSE);
    ok("%s", r == FEED_OK ? "ate" : "refused");
    return true;
  }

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
      if (T.state == T_IDLE) study_primary();
      else if (T.state == T_PAUSED) study_primary();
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
    // keep log entries relative
    ok("%02d:%02d", h, m);
    return true;
  }

  if (cmd == "ALERT") {
    if (a1 == "neglect") { ui_goto(TILE_HOME, false); ov_open_alert(AL_NEGLECT); }
    else if (a1 == "runaway") { ui_goto(TILE_HOME, false); ov_open_alert(AL_RUNAWAY); }
    else if (a1 == "none") { if (ov_kind() == OV_ALERT) ov_close(); }
    else return err("neglect|runaway|none");
    ok("%s", a1.c_str());
    return true;
  }

  if (cmd == "GAME") {
    if (a1 == "start") ov_open_play();
    else if (a1 == "end") ov_play_end_now(a2.length() ? a2.toInt() : -1);
    else return err("start|end");
    ok("%s", ov_name());
    return true;
  }

  if (cmd == "NAME") {
    String n = c.substring(sp + 1);
    n.trim();
    if (!n.length() || sp < 0) return err("name");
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
    if (s < 0 || s >= SND_COUNT) return err("0-9");
    sound_play((Snd)s);
    ok("beep %d", s);
    return true;
  }

  if (cmd == "SCROLL") {  // SCROLL <dy px> | SCROLL TOP : scroll the Stats / Settings list
    int dy = (a1 == "top") ? 0 : a1.toInt();
    if (ui_tile() == TILE_STATS) stats_scroll(dy);
    else if (ui_tile() == TILE_SETTINGS) settings_scroll(dy);
    else return err("only on stats/settings");
    ok("scrolled %d", dy);
    return true;
  }
  if (cmd == "PERF") { char b[200]; hw_perf(b, sizeof(b)); ok("%s", b); return true; }
  if (cmd == "SAVE") { store_save(); store_save_settings(); ok("saved"); return true; }
  if (cmd == "LOAD") { store_init(); hw_set_bright_level(S.bright); sound_enable(S.sound); ui_refresh(); ok("loaded"); return true; }
  if (cmd == "RESET") {
    if (ov_kind() != OV_NONE) ov_close();
    pet_new_egg(2);
    ui_refresh();
    ok("new egg");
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
    ok("STATE SCREEN SWIPE SET STAGE EVOLVE HATCH POSE ANIM POOP CLEAN SICK SLEEP FEED FAST TIMER PRESET TIME ALERT GAME NAME "
       "SCROLL PERF BRIGHT SOUND BEEP SAVE LOAD RESET WIPE");
    return true;
  }
  return false;
}
