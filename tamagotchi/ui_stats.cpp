// STATS tile (DESIGN.md 4.6)
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"

static lv_obj_t *scroll;
static PetView pet;
static lv_obj_t *nameLbl, *subLbl, *xpFill, *xpCap;
static lv_obj_t *tileVal[6];
static lv_obj_t *logTime[8], *logTxt[8], *logEmpty;
static lv_obj_t *todayVal[4];
static lv_obj_t *pastName[5], *pastInfo[5], *pastEmpty;

static const int LOG_Y = 546, TODAY_Y = 806, PAST_Y = 966;

static void set_text(lv_obj_t *l, const char *s) {
  if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s);
}

static lv_obj_t *lbl_right(lv_obj_t *p, const lv_font_t *f, uint32_t col, int xr, int cy) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, "");
  lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -(466 - xr), cy - lv_font_get_line_height(f) / 2);
  return l;
}
static lv_obj_t *lbl_left(lv_obj_t *p, const lv_font_t *f, uint32_t col, int x, int cy, const char *t = "") {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_label_set_text(l, t);
  lv_obj_set_pos(l, x, cy - lv_font_get_line_height(f) / 2);
  return l;
}
static lv_obj_t *lbl_center(lv_obj_t *p, const lv_font_t *f, uint32_t col, int cy, const char *t) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, COL(col), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, t);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, cy - lv_font_get_line_height(f) / 2);
  return l;
}

void stats_build(lv_obj_t *t) {
  scroll = mk_box(t);
  lv_obj_set_size(scroll, 466, 466);
  lv_obj_add_flag(scroll, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(scroll, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(scroll, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(scroll, LV_OBJ_FLAG_SCROLL_ELASTIC);

  pet.create(scroll, 3, 233, 86);
  nameLbl = mk_label(scroll, F_U16, C_TEXT, "", 233, 146);
  lv_obj_align(nameLbl, LV_ALIGN_TOP_MID, 0, 146 - 8);
  subLbl = lbl_center(scroll, F_M14, C_DIM, 167, "");
  mk_rect(scroll, 113, 182, 240, 12, 4, C_TRACK);
  xpFill = mk_rect(scroll, 113, 182, 120, 12, 4, C_XP);
  xpCap = lbl_center(scroll, F_M12, C_DIM, 207, "");

  static const lv_img_dsc_t *icons[6] = {&spr_ic_timer, &spr_ic_flame, &spr_ic_heart, &spr_ic_trophy, &spr_ic_food, &spr_ic_sick};
  static const char *labels[6] = {"focus total", "study streak", "care score", "sessions", "weight", "times sick"};
  for (int i = 0; i < 6; i++) {
    int x = 103 + (i % 2) * 134, y = 226 + (i / 2) * 56;
    lv_obj_t *r = mk_rect(scroll, x, y, 128, 50, 14, C_SURF);
    lv_obj_t *ic = lv_img_create(r);
    lv_img_set_src(ic, sx(icons[i], 2));
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 22 - 16, 0);
    tileVal[i] = lv_label_create(r);
    lv_obj_set_style_text_font(tileVal[i], F_M20, 0);
    lv_obj_set_style_text_color(tileVal[i], COL(C_TEXT), 0);
    lv_label_set_text(tileVal[i], "");
    lv_obj_set_pos(tileVal[i], 42, 18 - 11);
    lv_obj_t *lb = lv_label_create(r);
    lv_obj_set_style_text_font(lb, F_M12, 0);
    lv_obj_set_style_text_color(lb, COL(C_DIM), 0);
    lv_label_set_text(lb, labels[i]);
    lv_obj_set_pos(lb, 42, 37 - 7);
  }

  // ---- below the fold
  lbl_center(scroll, F_U16, C_TEXT, LOG_Y - 34, "CARE LOG");
  for (int i = 0; i < 8; i++) {
    int y = LOG_Y + i * 26;
    logTime[i] = lbl_left(scroll, F_M14, C_DIM, 92, y);
    logTxt[i] = lbl_left(scroll, F_M14, C_TEXT, 182, y);
  }
  logEmpty = lbl_center(scroll, F_M14, C_MUTE, LOG_Y, "Nothing yet");

  lbl_center(scroll, F_U16, C_TEXT, TODAY_Y - 34, "TODAY");
  static const char *tl[4] = {"Focus minutes", "Sessions", "Best streak", "Coins earned"};
  for (int i = 0; i < 4; i++) {
    int y = TODAY_Y + i * 28;
    lbl_left(scroll, F_M14, C_DIM, 110, y, tl[i]);
    todayVal[i] = lbl_right(scroll, F_M16, C_TEXT, 356, y);
  }

  lbl_center(scroll, F_U16, C_TEXT, PAST_Y - 34, "PAST PETS");
  for (int i = 0; i < 5; i++) {
    int y = PAST_Y + i * 40;
    pastName[i] = lbl_left(scroll, F_M14, C_TEXT, 110, y - 8);
    pastInfo[i] = lbl_left(scroll, F_M12, C_DIM, 110, y + 9);
  }
  pastEmpty = lbl_center(scroll, F_M14, C_MUTE, PAST_Y, "None yet");
  lv_obj_t *pad = mk_box(scroll);
  lv_obj_set_size(pad, 10, 10);
  lv_obj_set_pos(pad, 228, PAST_Y + 5 * 40 + 60);
  // bottom fade + band behind the page dots (dots stay fixed, content scrolls under)
  for (int i = 0; i < 6; i++) {
    lv_obj_t *band = mk_box(t);
    lv_obj_set_size(band, 466, 5);
    lv_obj_set_pos(band, 0, 396 + i * 5);
    lv_obj_set_style_bg_color(band, COL(0), 0);
    lv_obj_set_style_bg_opa(band, (lv_opa_t)(40 + i * 43), 0);
  }
  mk_rect(t, 0, 426, 466, 40, 0, 0);
  stats_refresh();
}

static void fmt_eta(char *b, size_t n, float hours) {
  if (hours >= 24) snprintf(b, n, "~%d day%s", (int)ceilf(hours / 24), ceilf(hours / 24) > 1 ? "s" : "");
  else snprintf(b, n, "~%d h", max(1, (int)ceilf(hours)));
}

void stats_refresh() {
  char b[64], e[24];
  set_text(nameLbl, P.name);
  if (P.form == F_EGG) snprintf(b, sizeof(b), "Glow Egg " BULLET " hatching soon");
  else snprintf(b, sizeof(b), "%s " BULLET " %s " BULLET " Day %d", pet_species(P.form), pet_stage_name(P.form), (int)(pet_age_h() / 24) + 1);
  set_text(subLbl, b);

  int tgt = pet_xp_target();
  int w;
  if (P.form == F_EGG) {
    w = (int)(240 * pet_egg_progress());
    snprintf(b, sizeof(b), "Hatching %d%%", (int)(pet_egg_progress() * 100));
  } else if (tgt == 0) {
    w = 240;
    snprintf(b, sizeof(b), "%lu XP " BULLET " max level", (unsigned long)P.xp);
  } else {
    w = (int)(240 * min(1.0f, (float)P.xp / tgt));
    float needAge = (P.form == F_BABY ? 24 : 72) - pet_age_h();
    const char *nx = P.form == F_BABY ? "teen" : "adult";
    if (needAge > 0) { fmt_eta(e, sizeof(e), needAge); snprintf(b, sizeof(b), "%lu / %d XP " BULLET " %s in %s", (unsigned long)P.xp, tgt, nx, e); }
    else if ((int)P.xp < tgt) snprintf(b, sizeof(b), "%lu / %d XP " BULLET " study to grow!", (unsigned long)P.xp, tgt);
    else snprintf(b, sizeof(b), "%lu / %d XP " BULLET " ready to grow!", (unsigned long)P.xp, tgt);
  }
  g_width(xpFill, max(8, w));
  set_text(xpCap, b);

  snprintf(b, sizeof(b), "%luh %02lum", (unsigned long)(P.totalFocusMin / 60), (unsigned long)(P.totalFocusMin % 60));
  if (P.totalFocusMin < 60) snprintf(b, sizeof(b), "%lum", (unsigned long)P.totalFocusMin);
  set_text(tileVal[0], b);
  snprintf(b, sizeof(b), "%u day%s", P.streak, P.streak == 1 ? "" : "s");
  set_text(tileVal[1], b);
  snprintf(b, sizeof(b), "%d%%", (int)(P.care + 0.5f));
  set_text(tileVal[2], b);
  snprintf(b, sizeof(b), "%lu", (unsigned long)P.sessions);
  set_text(tileVal[3], b);
  snprintf(b, sizeof(b), "%d g", (int)(P.weight + 0.5f));
  set_text(tileVal[4], b);
  snprintf(b, sizeof(b), "%u", P.timesSick);
  set_text(tileVal[5], b);

  uint32_t today = hw_day(now_s());
  for (int i = 0; i < 8; i++) {
    const LogEntry *le = pet_log_get(i);
    if (!le) { set_text(logTime[i], ""); set_text(logTxt[i], ""); continue; }
    uint32_t d = hw_day(le->t);
    if (d == today) snprintf(b, sizeof(b), "%02d:%02d", hw_hour(le->t), hw_minute(le->t));
    else if (d + 1 == today) snprintf(b, sizeof(b), "Yesterday");
    else snprintf(b, sizeof(b), "%lu days ago", (unsigned long)(today - d));
    set_text(logTime[i], b);
    set_text(logTxt[i], le->txt);
  }
  if (logCount) show(logEmpty, false);
  else show(logEmpty, true);

  snprintf(b, sizeof(b), "%u min", P.todayMin);
  set_text(todayVal[0], b);
  snprintf(b, sizeof(b), "%u", P.todaySessions);
  set_text(todayVal[1], b);
  snprintf(b, sizeof(b), "%u day%s", P.bestStreak, P.bestStreak == 1 ? "" : "s");
  set_text(todayVal[2], b);
  snprintf(b, sizeof(b), "%u", P.todayCoins);
  set_text(todayVal[3], b);

  static const char *how[3] = {"grew up", "wandered off", "reset"};
  for (int i = 0; i < 5; i++) {
    if (i >= pastCount) { set_text(pastName[i], ""); set_text(pastInfo[i], ""); continue; }
    set_text(pastName[i], PAST[i].name);
    snprintf(b, sizeof(b), "%s " BULLET " %u day%s " BULLET " %s", pet_species(PAST[i].form), PAST[i].days,
             PAST[i].days == 1 ? "" : "s", how[PAST[i].how % 3]);
    set_text(pastInfo[i], b);
  }
  if (pastCount) show(pastEmpty, false);
  else show(pastEmpty, true);
}

void stats_tick(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last > 1000) { last = ms; stats_refresh(); }
  pet.set_pose(ui_pose_set());
  pet.update(ms);
}

void stats_scroll(int dy) {
  if (dy == 0) lv_obj_scroll_to_y(scroll, 0, LV_ANIM_OFF);
  else lv_obj_scroll_by_bounded(scroll, 0, -dy, LV_ANIM_OFF);
  stats_refresh();
}
