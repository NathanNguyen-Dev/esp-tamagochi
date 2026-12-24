// STATS page (scrollable): the character + level, 6 stat tiles, garden log, pantry, decor slots, past friends.
#include "ui.h"
#include "pet.h"
#include "sound.h"

static lv_obj_t *page, *scroll, *petImg, *nameLbl, *subLbl, *xpBar, *xpLbl;
static lv_obj_t *tileVal[6];
static lv_obj_t *logLbl[8], *pantryLbl[IT_N], *decorRow[DC_N], *decorBtn[DC_N][2], *pastLbl[5], *pastHdr;
static int yDecor = 0;

static void decor_cb(lv_event_t *e) {
  uint32_t v = ud_int(e);
  Decor d = (Decor)(v >> 1);
  int slot = v & 1;
  uint8_t cur = slot == 0 ? P.slotL : P.slotR;
  farm_place_decor(cur == d ? DC_NONE : d, slot);  // tap again to remove
  sound_play(SND_TAP);
  stats_refresh();
  home_refresh();
}

static lv_obj_t *hdr(const char *t, int y) {
  lv_obj_t *l = mk_label_left(scroll, F_M16, C_INK, t, 10, y);
  mk_rect(scroll, 10, y + 11, 300, 2, 1, C_PAPER3);
  return l;
}

void stats_build(lv_obj_t *t) {
  page = t;
  scroll = lv_obj_create(page);
  lv_obj_remove_style_all(scroll);
  lv_obj_set_size(scroll, SCR_W, PAGE_H);
  lv_obj_set_style_bg_color(scroll, COL(C_PAPER), 0);
  lv_obj_set_style_bg_opa(scroll, LV_OPA_COVER, 0);
  lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(scroll, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(scroll, 10, 0);

  petImg = mk_pet(scroll, PS_IDLE, 2, 52, 92);
  nameLbl = mk_label_left(scroll, F_M24, C_INK, "Sim", 108, 22);
  subLbl = mk_label_left(scroll, F_M12, C_DIM, "", 108, 46);
  xpBar = mk_bar(scroll, 108, 60, 200, 10, C_GREEN);
  xpLbl = mk_label_left(scroll, F_M12, C_DIM, "", 108, 82);

  static const lv_img_dsc_t *const IC[6] = {&spr_ic_timer, &spr_ic_flame, &spr_it_carrot, &spr_ic_kitchen, &spr_ic_heart, &spr_ic_trophy};
  static const char *const LB[6] = {"focused", "streak", "picked", "dishes", "care", "sessions"};
  for (int i = 0; i < 6; i++) {
    int x = 6 + (i % 3) * 104, y = 106 + (i / 3) * 46;
    lv_obj_t *c = mk_rect(scroll, x, y, 100, 42, 12, C_PAPER2, 2);
    mk_img(c, IC[i], 18, 19);
    tileVal[i] = mk_label_left(c, F_M14, C_INK, "0", 34, 12);
    mk_label_left(c, F_M12, C_DIM, LB[i], 34, 28);
  }
  int y = 210;
  hdr("Garden log", y);
  y += 22;
  for (int i = 0; i < 8; i++) { logLbl[i] = mk_label_left(scroll, F_M12, C_INK, "", 12, y); y += 17; }
  y += 6;
  hdr("Pantry", y);
  y += 26;
  for (int i = 0; i < IT_N; i++) {
    int x = 10 + (i % 5) * 62, yy = y + (i / 5) * 40;
    mk_img(scroll, ITEMS[i].spr, x + 15, yy + 14);
    pantryLbl[i] = mk_label_left(scroll, F_M14, C_INK, "x0", x + 32, yy + 14);
  }
  y += ((IT_N + 4) / 5) * 40 + 6;
  hdr("Garden decor  (tap L / R to place)", y);
  y += 24;
  yDecor = y;
  for (int d = 0; d < DC_N; d++) {
    decorRow[d] = mk_box(scroll);
    lv_obj_set_size(decorRow[d], 300, 36);
    lv_obj_set_pos(decorRow[d], 10, y + d * 38);
    mk_img(decorRow[d], DECORS[d].spr, 18, 18);
    mk_label_left(decorRow[d], F_M14, C_INK, DECORS[d].name, 42, 18);
    for (int s = 0; s < 2; s++)
      decorBtn[d][s] = mk_btn(decorRow[d], 196 + s * 52, 4, 46, 28, C_PAPER, s ? "R" : "L", C_INK, decor_cb,
                              (void *)(uintptr_t)((d << 1) | s), F_M14);
  }
  y += DC_N * 38 + 6;
  pastHdr = hdr("Past versions", y);
  y += 22;
  for (int i = 0; i < 5; i++) { pastLbl[i] = mk_label_left(scroll, F_M12, C_INK, "", 12, y); y += 17; }
  stats_refresh();
}

void stats_refresh() {
  if (!page) return;
  char b[64];
  pet_img_place(petImg, pet_px(1), 52, P.form ? 92 : 80);
  pet_img_pose(petImg, (P.happy > 50 && P.hunger > 40 && !P.sick && !pet_asleep()) ? PS_CHEER : ui_pose_set());
  set_text(nameLbl, nick());
  snprintf(b, sizeof(b), "%s " BULLET " Day %d " BULLET " Lv %d", pet_form_name(), (int)(pet_age_h() / 24) + 1, pet_level());
  set_text(subLbl, b);
  int need;
  int have = pet_level_xp(&need);
  bar_set(xpBar, need ? have * 100 / need : 0, C_GREEN);
  snprintf(b, sizeof(b), "%d / %d XP to Lv %d", have, need, pet_level() + 1);
  set_text(xpLbl, b);
  uint32_t vals[6] = {P.totalFocusMin, P.streak, P.harvested, P.dishesCooked, (uint32_t)P.care, P.sessions};
  for (int i = 0; i < 6; i++) {
    if (i == 0 && vals[0] >= 60) snprintf(b, sizeof(b), "%luh %lum", (unsigned long)(vals[0] / 60), (unsigned long)(vals[0] % 60));
    else if (i == 0) snprintf(b, sizeof(b), "%lu min", (unsigned long)vals[0]);
    else snprintf(b, sizeof(b), "%lu", (unsigned long)vals[i]);
    set_text(tileVal[i], b);
  }
  for (int i = 0; i < 8; i++) {
    const LogEntry *e = pet_log_get(i);
    if (e) snprintf(b, sizeof(b), "%02d:%02d  %s", hw_hour(e->t), hw_minute(e->t), e->txt);
    else snprintf(b, sizeof(b), i == 0 ? "Nothing yet" : "");
    set_text(logLbl[i], b);
  }
  for (int i = 0; i < IT_N; i++) {
    snprintf(b, sizeof(b), "x%u", PANTRY[i]);
    set_text(pantryLbl[i], b);
  }
  int row = 0;
  for (int d = 0; d < DC_N; d++) {
    bool own = P.decorOwned & (1 << d);
    show(decorRow[d], own);
    if (!own) continue;
    lv_obj_set_y(decorRow[d], yDecor + row * 38);
    row++;
    g_bg_col(decorBtn[d][0], P.slotL == d ? C_YELLOW : C_PAPER);
    g_bg_col(decorBtn[d][1], P.slotR == d ? C_YELLOW : C_PAPER);
  }
  int y = yDecor + row * 38 + 6;
  lv_obj_set_y(pastHdr, y - F_M16->line_height / 2);
  // the header underline sits right after pastHdr in creation order
  lv_obj_t *ul = lv_obj_get_child(scroll, lv_obj_get_index(pastHdr) + 1);
  if (ul) lv_obj_set_y(ul, y + 11);
  y += 22;
  static const char *const HOW[3] = {"", "back at Hojo Academy", "started over"};
  for (int i = 0; i < 5; i++) {
    if (i < pastCount) {
      char nm[12];
      strlcpy(nm, PAST[i].name, sizeof(nm));
      for (int k = 1; nm[k]; k++) nm[k] = tolower(nm[k]);
      snprintf(b, sizeof(b), "%s " BULLET " %d days " BULLET " %s", nm, PAST[i].days, HOW[PAST[i].how % 3]);
    } else {
      snprintf(b, sizeof(b), i == 0 ? "None yet" : "");
    }
    set_text(pastLbl[i], b);
    lv_obj_set_y(pastLbl[i], y - F_M12->line_height / 2);
    y += 17;
  }
}
