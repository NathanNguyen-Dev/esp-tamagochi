// STATS tile (DESIGN.md 4.9): paper disc, vertical scroll, dots fixed.
#include "ui.h"
#include "pet.h"
#include "study.h"
#include "hw.h"
#include "sound.h"

static lv_obj_t *scroll;
static PetView pet;
static lv_obj_t *nameLbl, *subLbl, *xpFill, *xpCap;
static lv_obj_t *tileVal[6];
static lv_obj_t *logTime[8], *logTxt[8], *logEmpty;
static lv_obj_t *pantryCnt[IT_N];
static lv_obj_t *decorRow[DC_N], *decorBtn[DC_N][2], *decorEmpty;
static lv_obj_t *pastName[5], *pastInfo[5], *pastEmpty, *pastHdr;

static const int LOG_Y = 500, PANTRY_Y = 750, DECOR_Y = 890, PAST_Y = 1170;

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

static void decor_cb(lv_event_t *e) {
  int v = (int)(intptr_t)lv_event_get_user_data(e);
  farm_place_decor((Decor)(v >> 1), v & 1);
  sound_play(SND_TAP);
  stats_refresh();
  home_refresh();
}

void stats_build(lv_obj_t *t) {
  scene_img(t, SC_PAPER);
  scroll = mk_box(t);
  lv_obj_set_size(scroll, 466, 424);  // viewport ends above the page dots: nothing leaks into the rim at rest
  lv_obj_add_flag(scroll, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);  // clickable: must hit-test to scroll
  lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(scroll, LV_SCROLLBAR_MODE_OFF);
  lv_obj_add_flag(scroll, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(scroll, LV_OBJ_FLAG_SCROLL_ELASTIC);

  pet.create(scroll, 2, 233, 114);  // ears stay inside the disc
  nameLbl = lbl_center(scroll, F_M24, C_INK, 186, "");
  subLbl = lbl_center(scroll, F_M14, C_DIM, 207, "");
  mk_rect(scroll, 113, 218, 240, 12, 6, C_PAPER3, 2);
  xpFill = mk_rect(scroll, 115, 220, 120, 8, 4, C_GREEN);
  xpCap = lbl_center(scroll, F_M12, C_DIM, 240, "");

  static const lv_img_dsc_t *icons[6] = {&spr_ic_timer, &spr_ic_flame, &spr_it_carrot, &spr_ic_kitchen, &spr_ic_heart, &spr_ic_trophy};
  static const char *labels[6] = {"focused", "streak", "harvested", "dishes", "care score", "sessions"};
  for (int i = 0; i < 6; i++) {
    int x = 111 + (i % 2) * 124, y = 252 + (i / 2) * 46;
    lv_obj_t *r = mk_rect(scroll, x, y, 120, 42, 14, C_PAPER2, 2);
    lv_obj_t *ic = lv_img_create(r);
    lv_img_set_src(ic, sx(icons[i], 1));
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 20 - 10 - 2, 0);
    tileVal[i] = lbl_left(r, F_M16, C_INK, 34, 14 - 2);
    lbl_left(r, F_M12, C_DIM, 34, 30 - 2, labels[i]);
  }

  // ---- below the fold
  lbl_center(scroll, F_M20, C_INK, LOG_Y - 30, "Garden log");
  for (int i = 0; i < 8; i++) {
    int y = LOG_Y + i * 24;
    logTime[i] = lbl_left(scroll, F_M14, C_DIM, 96, y);
    logTxt[i] = lbl_left(scroll, F_M14, C_INK, 156, y);
  }
  logEmpty = lbl_center(scroll, F_M14, C_MUTE, LOG_Y, "Nothing yet");

  lbl_center(scroll, F_M20, C_INK, PANTRY_Y - 30, "Pantry");
  for (int i = 0; i < IT_N; i++) {
    int c = i % 4, r = i / 4;
    int x = 113 + c * 66, y = PANTRY_Y + r * 34;
    lv_obj_t *ic = lv_img_create(scroll);
    lv_img_set_src(ic, sx(ITEMS[i].spr, 1));
    lv_obj_set_pos(ic, x, y - 10);
    pantryCnt[i] = lbl_left(scroll, F_M14, C_INK, x + 24, y, "0");
  }

  lbl_center(scroll, F_M20, C_INK, DECOR_Y - 30, "Decor");
  for (int d = 0; d < DC_N; d++) {
    int y = DECOR_Y + d * 42;
    decorRow[d] = mk_box(scroll);
    lv_obj_set_size(decorRow[d], 280, 44);
    lv_obj_set_pos(decorRow[d], 93, y - 22);
    lv_obj_t *ic = lv_img_create(decorRow[d]);
    lv_img_set_src(ic, sx(DECORS[d].spr, 1));
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 0, 0);
    lbl_left(decorRow[d], F_M14, C_INK, 42, 22, DECORS[d].name);
    for (int s = 0; s < 2; s++) {
      lv_obj_t *b = mk_rect(decorRow[d], 0, 0, 62, 40, 20, C_PAPER, 2);
      lv_obj_align(b, LV_ALIGN_RIGHT_MID, s == 0 ? -68 : 0, 0);
      make_pressable(b, C_PAPER2);
      lv_obj_set_ext_click_area(b, 6);
      lv_obj_add_event_cb(b, decor_cb, LV_EVENT_CLICKED, (void *)(intptr_t)(d * 2 + s));
      lv_obj_t *l = lv_label_create(b);
      lv_obj_set_style_text_font(l, F_M14, 0);
      lv_obj_set_style_text_color(l, COL(C_INK), 0);
      lv_label_set_text(l, s == 0 ? "Left" : "Right");
      lv_obj_center(l);
      decorBtn[d][s] = b;
    }
  }
  decorEmpty = lbl_center(scroll, F_M14, C_MUTE, DECOR_Y, "Buy decor at the Market");

  pastHdr = lbl_center(scroll, F_M20, C_INK, PAST_Y - 30, "Past bunnies");
  for (int i = 0; i < 5; i++) {
    pastName[i] = lbl_center(scroll, F_M14, C_INK, PAST_Y + i * 42 - 8, "");
    pastInfo[i] = lbl_center(scroll, F_M12, C_DIM, PAST_Y + i * 42 + 9, "");
  }
  pastEmpty = lbl_center(scroll, F_M14, C_MUTE, PAST_Y, "None yet");

  // keep scrolled content inside the picture: cream frame + black rim masks, fixed above the scroller
  static lv_obj_t *rim, *fr;
  rim = mk_box(t);
  lv_obj_set_size(rim, 520, 520);
  place(rim, 233, 233);
  lv_obj_set_style_radius(rim, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(rim, 260 - 204, 0);
  lv_obj_set_style_border_color(rim, COL(0), 0);
  lv_obj_set_style_border_opa(rim, LV_OPA_COVER, 0);
  fr = mk_box(t);
  lv_obj_set_size(fr, 408, 408);
  place(fr, 233, 233);
  lv_obj_set_style_radius(fr, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(fr, 6, 0);
  lv_obj_set_style_border_color(fr, COL(C_PAPER), 0);
  lv_obj_set_style_border_opa(fr, LV_OPA_COVER, 0);
  // the masks are full-screen circle draws: only needed while content is scrolled off the top
  show(rim, false);
  show(fr, false);
  lv_obj_add_event_cb(scroll, [](lv_event_t *) {
    bool need = lv_obj_get_scroll_y(scroll) > 4;
    show(rim, need);
    show(fr, need);
  }, LV_EVENT_SCROLL, NULL);
  stats_refresh();
}

void stats_refresh() {
  char b[64];
  set_text(nameLbl, nick());
  snprintf(b, sizeof(b), "%s " BULLET " Day %d " BULLET " Lv %d", pet_form_name(), (int)(pet_age_h() / 24) + 1, pet_level());
  set_text(subLbl, b);
  int need;
  int in = pet_level_xp(&need);
  g_width(xpFill, max(8, 236 * in / need));
  show(xpFill, in > 0);
  snprintf(b, sizeof(b), "%d / %d XP to Lv %d", in, need, pet_level() + 1);
  set_text(xpCap, b);

  if (P.totalFocusMin < 60) snprintf(b, sizeof(b), "%lum", (unsigned long)P.totalFocusMin);
  else snprintf(b, sizeof(b), "%luh %02lum", (unsigned long)(P.totalFocusMin / 60), (unsigned long)(P.totalFocusMin % 60));
  set_text(tileVal[0], b);
  snprintf(b, sizeof(b), "%u day%s", P.streak, P.streak == 1 ? "" : "s");
  set_text(tileVal[1], b);
  snprintf(b, sizeof(b), "%lu", (unsigned long)P.harvested);
  set_text(tileVal[2], b);
  snprintf(b, sizeof(b), "%lu", (unsigned long)P.dishesCooked);
  set_text(tileVal[3], b);
  snprintf(b, sizeof(b), "%d%%", (int)(P.care + 0.5f));
  set_text(tileVal[4], b);
  snprintf(b, sizeof(b), "%lu", (unsigned long)P.sessions);
  set_text(tileVal[5], b);

  uint32_t today = hw_day(now_s());
  for (int i = 0; i < 8; i++) {
    const LogEntry *le = pet_log_get(i);
    if (!le) { set_text(logTime[i], ""); set_text(logTxt[i], ""); continue; }
    uint32_t d = hw_day(le->t);
    if (d == today) snprintf(b, sizeof(b), "%02d:%02d", hw_hour(le->t), hw_minute(le->t));
    else if (d + 1 == today) snprintf(b, sizeof(b), "Yday");
    else snprintf(b, sizeof(b), "%lud ago", (unsigned long)(today - d));
    set_text(logTime[i], b);
    set_text(logTxt[i], le->txt);
  }
  show(logEmpty, logCount == 0);
  for (int i = 0; i < IT_N; i++) {
    snprintf(b, sizeof(b), "%u", P.pantry[i]);
    set_text(pantryCnt[i], b);
  }
  int row = 0;
  for (int d = 0; d < DC_N; d++) {
    bool own = P.decorOwned & (1 << d);
    show(decorRow[d], own);
    if (!own) continue;
    lv_obj_set_pos(decorRow[d], 93, DECOR_Y + row * 48 - 22);
    row++;
    for (int s = 0; s < 2; s++) {
      bool on = (s == 0 ? P.slotL : P.slotR) == d;
      g_bg_col(decorBtn[d][s], on ? C_YELLOW : C_PAPER);
    }
  }
  show(decorEmpty, row == 0);
  int pastY = DECOR_Y + max(1, row) * 48 + 46;
  lv_obj_align(pastHdr, LV_ALIGN_TOP_MID, 0, pastY - 30 - lv_font_get_line_height(F_M20) / 2);
  for (int i = 0; i < 5; i++) {
    lv_obj_align(pastName[i], LV_ALIGN_TOP_MID, 0, pastY + i * 42 - 8 - lv_font_get_line_height(F_M14) / 2);
    lv_obj_align(pastInfo[i], LV_ALIGN_TOP_MID, 0, pastY + i * 42 + 9 - lv_font_get_line_height(F_M12) / 2);
  }
  lv_obj_align(pastEmpty, LV_ALIGN_TOP_MID, 0, pastY - lv_font_get_line_height(F_M14) / 2);
  static lv_obj_t *pad = nullptr;
  if (!pad) { pad = mk_box(scroll); lv_obj_set_size(pad, 10, 10); }
  lv_obj_set_pos(pad, 228, pastY + max(1, (int)pastCount) * 42 + 60);
  static const char *how[3] = {"", "at Grandma's farm", "reset"};
  for (int i = 0; i < 5; i++) {
    if (i >= pastCount) { set_text(pastName[i], ""); set_text(pastInfo[i], ""); continue; }
    char nm[12];
    strlcpy(nm, PAST[i].name, sizeof(nm));
    for (int k = 1; nm[k]; k++) nm[k] = tolower(nm[k]);
    set_text(pastName[i], nm);
    snprintf(b, sizeof(b), "%s " BULLET " %u day%s " BULLET " %s", PAST[i].form ? "Grown" : "Kit", PAST[i].days,
             PAST[i].days == 1 ? "" : "s", how[PAST[i].how % 3]);
    set_text(pastInfo[i], b);
  }
  show(pastEmpty, pastCount == 0);
}

void stats_tick(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last > 1000) { last = ms; stats_refresh(); }
  bool good = P.hunger > 50 && P.happy > 50 && !P.sick && !pet_asleep();
  pet.set_pose(good ? PS_HAPPY : ui_pose_set());
  pet.update(ms);
}

void stats_scroll(int dy) {
  if (dy == 0) lv_obj_scroll_to_y(scroll, 0, LV_ANIM_OFF);
  else lv_obj_scroll_by_bounded(scroll, 0, -dy, LV_ANIM_OFF);
  stats_refresh();
}
