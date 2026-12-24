# Tuffet's Garden: QA report

Date: 2026-11-28. Build: as flashed on the board at /dev/cu.usbmodem1101 (not rebuilt). Tester: QA evaluator agent.
Method: real taps, drags and holds injected through `tools/devctl.py`; dev commands used only to set up state. Every screenshot was reviewed and is in `shots/qa/`.
`D` = `~/.venvs/esp/bin/python tools/devctl.py`

## Scores

| Category | Weight | Score |
|---|---|---|
| Visual design & polish | 25% | 6.5 |
| UX & navigation | 20% | 5.0 |
| Feature completeness vs spec | 20% | 7.5 |
| Correctness / bugs | 25% | 6.0 |
| Performance / feel | 10% | 6.5 |
| **Overall (weighted)** | | **6.3 / 10** |

**Summary.** The game logic is solid. Every reward and stat calculation I checked matched the spec exactly:
- foods and dishes, and the "Again?" rule
- focus rewards and the set bonus
- study garden boost: +50 min of growth, checked on 30 min, 1 h, 2 h and 4 h crops
- sell, buy and Sell-all totals
- game rewards and energy cost

The art direction is cohesive and cute. What keeps it well below 8:
1. **Vertical scrolling is broken by touch on Stats and Settings.** More than half of Settings, including Reset and Name, and everything below the tiles on Stats cannot be reached with a finger.
2. **The Settings list scrolls itself when you tap a control,** so the next tap lands on the wrong control.
3. **Gestures leak into clicks,** so swipes change settings by accident.
4. Disabled radial buttons are see-through and look muddy, and several elements collide (night decor on the badges, long chips over the badges, the pet poking out of dialogs).

---

## Findings (ranked)

### BLOCKER

**B1. Stats page cannot be scrolled by touch**
- Screen: Stats (tile 0)
- Repro: `D cmd "SCREEN stats" -- cmd "SCROLL 0" -- drag 170 320 170 120 600 -- shot a.png`. Also tried from an empty area (`drag 300 190 300 60 600`) and with a slow 1200 ms drag.
- Expected: the content scrolls to Garden log, Pantry, Decor (with the Place L/R buttons) and Past bunnies.
- Actual: nothing moves. The sections are reachable only with the dev `SCROLL` command, so decor placement and the garden log cannot be used on the device.
- Cause (likely): `ui_stats.cpp` makes the scroller with `mk_box()`, which clears `LV_OBJ_FLAG_CLICKABLE`. In LVGL 8 a non-clickable object fails the hit test, so a press resolves to the tile, and the scroll chain goes tile → tileview (horizontal only). The rim and frame masks are siblings above it. Fix: `lv_obj_add_flag(scroll, LV_OBJ_FLAG_CLICKABLE)`, or mark the children with `SCROLL_CHAIN`/`EVENT_BUBBLE`.
- Shots: `shots/qa/03_stats_s1.png`, `03_stats_s4.png`, `03_stats_slow.png`, `42_stats_tiledrag.png`, `42_stats_emptydrag.png`; content that exists only via SCROLL: `03_stats_300.png`, `56_stats_decor2.png`

**B2. Settings list cannot be scrolled by touch, so Long every, Auto breaks, Name and Reset are unreachable**
- Screen: Settings (tile 4)
- Repro: `D cmd "SCREEN settings" -- cmd "SCROLL 0" -- drag 140 320 140 120 600` and `drag 312 320 312 120 600`
- Expected: the list scrolls to rows 5–9.
- Actual: no movement. Same `mk_box` cause as B1: the `list` and the rows are not clickable. By touch alone a user cannot rename the pet or factory-reset. The Market grid does scroll when the drag starts on a card (`41_buy_scroll2.png`); the cards are clickable, which supports the diagnosis.
- Shots: `04_settings_drag.png`, `04_settings_drag2.png`, `43_settings_rowdrag2.png`; rows that exist below: `43_settings_200.png`, `43_settings_bottom.png`

### MAJOR

**M1. Tapping a Settings control scrolls the list, and the next tap hits the wrong row**
- Repro: `D cmd "SCREEN settings" -- cmd "SCROLL 0" -- tap 331 185` (Sound switch), then `tap 263 251` (meant for Focus −).
- Expected: the list stays put and Focus drops to 25.
- Actual: the list jumped one row on focus (scroll-on-focus plus snap). The second tap hit Break − (5→4), and four more taps on the "Long break −" location took Long break 15→5.
- Fix: clear `LV_OBJ_FLAG_SCROLL_ON_FOCUS` on the controls and rows.
- Shots: `46_steppers_min.png`, `46_a.png`

**M2. Gestures that start on a control activate it**
- Repro: on Settings, `drag 360 240 120 240 300`, a horizontal swipe that starts on the Focus "+" button.
- Expected: a swipe and no value change.
- Actual: Focus went 25→30. Separately, a fast drag on the brightness slider scrolled the list instead of moving the slider, and its release toggled the **Sound** switch off (`45_bright_drag.png`, `45_bright_drag2.png`). Only a slow 1.5 s drag on the knob changed brightness.
- Fix: steppers should fire on `CLICKED`, and clicks should be ignored after scroll or gesture movement (`lv_indev_get_scroll_obj`, or a `LV_EVENT_PRESS_LOST` check).
- Shots: `04_settings.png` → `04_settings_drag3.png` (25→30 min)

**M3. A double-tap on the CARE button puts the pet to sleep**
- Repro: `D cmd "SCREEN home" -- tap 233 398 -- tap 233 398`
- Expected: the radial opens, and a second tap is ignored or closes it.
- Actual: the radial's SLEEP button (233,381) sits under the CARE button, so the second tap turns the lights off. The same happens to anyone double-tapping.
- Fix: ignore input for about 250 ms after the radial opens (`ovT0`), or move the radial so nothing sits under the CARE button.
- Shots: `51_rapid.png`, `51_rapid_eat.png`

**M4. Disabled radial buttons are translucent, so the scene shows through and labels become illegible**
- Screens: Care radial (MEDS when healthy; everything except Bath/Wake while asleep), Games picker when tired, Seed picker when you can't afford, Kitchen recipes and the Cook pill.
- Repro: `D cmd "SCREEN care"` (healthy pet); `D cmd "SET energy 5" -- cmd "SCREEN games"`
- Actual: the whole button is drawn at opa 110, so the clock, badges and status chip bleed through and labels like "MEDS", "COOK" and "GAMES" are unreadable. The disabled Cook pill text is unreadable too, and it gives no reason.
- Fix: draw an opaque PAPER3 fill, a MUTE icon recolour and an `ic_lock` badge instead of lowering opacity on the whole object.
- Shots: `10_care.png`, `18_sleep_care.png`, `18_sleep_tap.png`, `55_games_locked_tap.png`, `57_plant_broke_tap.png`, `22_pie_sel.png`

**M5. Night scene decorations collide with the stat badges, and the badges and arcs are dimmed until they look disabled**
- Repro: `D cmd "SKY night" -- cmd "SCREEN home"`
- Actual:
  - the moon sits behind the energy badge (365,123), and a star overlaps the hunger badge (101,123);
  - the zzz floats over the moon;
  - all four badges and arcs drop to roughly 40 % opacity, so stats are hard to read at night, which is exactly when people check on the pet before bed.
- Shots: `00_start.png`, `18_sleep_auto.png`, `99_final_home.png`

**M6. Settings Focus/Break/Long break steppers silently do nothing unless the preset is "Custom"**
- Repro: on Settings set Focus to 30 (`04_settings_drag3.png`), then `D cmd "SCREEN study"`.
- Actual: the timer still shows 25:00 with "25 / 5 • x4" (`05_study_idle.png`). The values only apply after cycling the Study chip to "Custom".
- Fix: changing a stepper should switch the preset to Custom (or show "applies to Custom").

**M7. Long feedback chips cover both lower stat badges**
- Repro: feed the same raw food twice → "Again? Cook me something!"
- Actual: the chip runs from about x 90 to 376 at y 346 and hides the heart and drop badges. "Yum! +45 food +10 joy" also touches them.
- Fix: cap the chip width at about 220 (use two lines or shorter copy), or move it up.
- Shots: `12_again.png`, `11_eat1.png`

### MINOR

- **m1. Pet sprite overflows the dialog circle.** In the skip-confirm, reset-confirm and neglect alerts, the ear and hat cross the red border at the top (`07_skip_confirm.png`, `52_alert.png`, `60_reset_confirm.png`). There is also a large empty gap between the body and the buttons.
- **m2. Settings top row is always clipped.** The visible top row loses its top border under the title at every scroll position (snap start, list at y 90). Rows also run past the round edge at the bottom: the Long break/Long every "+" buttons are cut at x≈361, y≈383 (`04_settings.png`, `43_settings_200.png`).
- **m3. Reset during FOCUS has no confirmation.** One tap on ↺ throws away the session and costs happy −3 ("Next time!"), even with 3 s left. Skip does ask. Repro: `tap 233 346 -- cmd "TIMER sec 3" -- tap 147 346` (`07_reset.png`).
- **m4. Eat animation always shows the carrot that is part of the sprite,** whatever was eaten (soup, apple, pie). The eaten item ×2 at (300,250) shrinking in steps is missing (`11_eat1.png`, `12_again.png`).
- **m5. Wrong status chip copy for the ripe state.** It showed "What a harvest!" before anything was harvested. The spec copy is "Veggies are ready!" (`09_home_timerpill.png`).
- **m6. Pull game can never score "Great haul!"** It has 5 rounds against a ≥ 10 threshold. Give per-game thresholds (`15_pull_result.png`).
- **m7. Market Sell tab shows no coin balance,** and "Sell all" has no confirmation even though it also sells cooked dishes you may want to feed (`40_market_sell.png`).
- **m8. Garden toolbar buttons have no labels** (watering can, basket, stall). Tapping a locked plot or a cooled-down pet gives no visible feedback (`30_garden2.png`, `32_locked_tap.png`, `25_pat2.png`).
- **m9. Low-contrast hub reason text.** The disabled-tap reason ("Not sick", "Too sleepy") is small red M14 on YELLOW (`20_meds_disabled.png`). "Need 3 coins" in the seed picker sits outside the hub over the dark backdrop (`57_plant_broke_tap.png`).
- **m10. Welcome and reset flow.** The Welcome overlay always shows the kit and "Meet Tuffet!", even with a grown, renamed pet (`01_welcome.png`). After a factory reset the Welcome card does not appear (`61_after_reset.png`).
- **m11. Stats layout.**
  - Past-bunny rows are left-aligned at x 120 under a centred header and have no sprite.
  - The Decor section leaves a large empty gap.
  - The Decor Left/Right pills are about 50×26, under the 56 px target.
  - The XP bar draws a green stub at 0 XP.
  - Shots: `62_past2.png`, `62_past.png`, `62_stats_kit.png`.
- **m12. "Shake the board!" banner pill touches the frame ring at the top** (`16_shake0.png`).
- **m13. Pat heart pops on top of the coin/battery pill** (`25_pat.png`).

### NIT

- n1. Feed pantry slot order changes between openings as counts change, so muscle memory breaks (`10_feed.png` vs `12_feed_carrot.png`). It follows the spec, but consider fixed slots.
- n2. Focus start: the first frame has no ring knob, and the "current" pip (F7B3AD) is hard to tell from todo (`05_study_focus1.png`).
- n3. Session done overlay: the ×3 pet is crowded against the cloud and sun, and raindrops fall onto its face. The "+5" coin text (C9961A on cream) is low-contrast (`05_done_overlay.png`, `08_setdone2.png`).
- n4. Garden log repeats "Good morning / Lights off" pairs and adds noise (`56_stats_decor.png`).
- n5. Level-up (Lv 1→2 after the set) has no celebration or feedback.
- n6. Dev only: after `TIMER idle` from a long break the set counter is stale ("Session 4 of 4", all pips red). The real Skip path resets correctly (`47_focus_s5.png` vs `47_skip_long.png`).

### Art notes (current art; a redraw is in progress)

- Stage-2 carrot and turnip look identical (generic leaves), so you can't tell crops apart mid-growth (`36_stages.png`). `crop_seeded` reads as a dark hole (`34_planted.png`).
- `bun_harvest` always holds a carrot, including in the turnip-pull and apple-shake results (`15_pull2.png`, `16_shake_result.png`).
- Bunny ×3 is chunky pixel art against vector UI. The mismatch is most visible next to Montserrat text in dialogs.

---

## Verified working (correct per spec)

- **Navigation:** horizontal swipes between all 5 tiles; the Home timer pill navigates to Study; overlays block tile swipes.
- **Study:**
  - start, pause (digits MUTE, ring dimmed, "Paused" blinks), resume, skip-break, and skip-focus with its confirm (Keep/Skip);
  - auto break, then the long break after 4 focus sessions;
  - the timer counts down correctly in consecutive shots (24:59 → 24:56; 04:26 held while paused; 04:24 after resume);
  - presets 25/5×4 → 50/10×2 → 15/3×4 → Custom.
- **Focus rewards:** XP +L, coins +L/5, happy +10, hunger/energy −5, set bonus +20 XP +10 coins. Every crop advanced by exactly 50 min. Stats show 1h 40m, 4 sessions and a 1-day streak.
- **Care:**
  - Soup gives +45 hunger and +10 happy; Salad +30 hunger and +15 energy; Pie +40 hunger, +35 happy and +3 g; Apple +12 hunger and +4 happy. Eating Apple twice in a row gives "Again?", which cuts the happy gain by 2.
  - Bath clears mud and sets hygiene to 100.
  - Sleep and Wake work.
  - Meds cures sickness and shows "Feeling better!".
  - Sad and sick poses and chips render.
- **Games:**
  - Catch with drag: 11 carrots gave +11 carrots, +30 happy, +3 coins and −10 energy.
  - Pull: hit and miss pips, turnip pops.
  - Shake: 1–2 apples per shake.
  - The result card shows the correct reward row.
  - Games are locked when energy is below 10, with the "Too sleepy" hub message.
- **Farm:**
  - plant all 4 crops through the picker; seed costs are deducted, and owned seeds are used first;
  - water one, water all, wilt with a warning badge, revive by tap;
  - harvest one plot (strawberry ×2) and harvest all;
  - locked plots are labelled Lv 3 and Lv 6.
- **Market:** sell 1 (+3), long-press sells all of that item (+12), Sell all total of +201 is correct, buying a seed costs −2, decor shows Owned, the lamp is locked at Lv 5, and the grid scrolls when dragged from a card.
- **Kitchen:** cook soup and salad (ingredients deducted, steam, then the "is ready!" screen); pie is blocked when pumpkin is missing (red count).
- **Settings:** sound switch, name cycling (8-char cap; a long name fits the chips), and the 3 s hold-to-reset with progress fill, a Cancel that works, and a Reset that works (the pet moves to Past bunnies; the garden is reset).
- **Coins:** the 9999 cap and the 0 balance both render cleanly.

## Performance (`PERF`)

| Context | Result |
|---|---|
| Home, lifetime | 9.5 fps avg, 13.7 ms avg frame, **158 ms max** |
| Catch game | 14.6 fps, 23 ms avg, **116 ms max** |
| Result card | 23 fps |

At about 15 fps the falling carrots step 10–15 px per frame, which reads as choppy in the one twitch game. Heap is about 120 KB, stable.

---

## Top 10 fixes to reach 8/10

1. Make the Stats scroller and the Settings list clickable (or bubble/chain scroll from their children) so they scroll by touch (B1, B2).
2. Remove `SCROLL_ON_FOCUS` from Settings rows and controls so the list doesn't jump on tap (M1).
3. Suppress clicks after a drag or scroll: steppers on `CLICKED`, ignore the release after scroll or gesture, and make the slider capture horizontal drags (M2).
4. Add a roughly 250 ms input guard after any radial or overlay opens, so a double-tap on CARE can't hit SLEEP (M3).
5. Restyle disabled buttons as opaque muted fills with a lock badge and a readable reason; apply it to Care, Games, Seed, Kitchen and the Cook pill (M4, m9).
6. Fix night Home: keep the moon and stars clear of the badges, and keep the badges and arcs at full opacity or only lightly dimmed (M5).
7. Make the Settings timer steppers switch the preset to Custom, or label them "Custom preset" (M6).
8. Constrain the status/feedback chip width so it never covers the stat badges (M7).
9. Polish dialogs and layout:
   - keep the pet inside the alert circle;
   - fix the clipped first Settings row and the off-circle "+" buttons;
   - give the Decor pills targets of at least 56 px;
   - centre the Past-bunnies rows (m1, m2, m11).
10. Add a confirm to Reset-during-focus, show the eaten item in the eat animation, fix the "What a harvest!" copy, and give Pull its own result thresholds (m3–m6). Raise the Catch game's frame rate by invalidating only the sprites that move.

Board left on Home (fresh kit after the reset test; sky auto, brightness 3, sound on).

---
---

# Round 2: v3 art + fixes (commit 2ae3b6e)

Date: 2026-11-28. Re-ran the full test plan on the device and checked every claimed fix myself rather than trusting the build agent's claims. Screenshots are in `shots/qa2/`. `D` is the same devctl alias as in round 1.

## Scores (round 2)

| Category | Weight | R1 | **R2** |
|---|---|---|---|
| Visual design & polish | 25% | 6.5 | **7.5** |
| UX & navigation | 20% | 5.0 | **7.5** |
| Feature completeness vs spec | 20% | 7.5 | **8.0** |
| Correctness / bugs | 25% | 6.0 | **8.0** |
| Performance / feel | 10% | 6.5 | **7.0** |
| **Overall** | | 6.3 | **7.7 / 10** |

**Summary.** This is a large step up. Both blockers are fixed, and every major issue is fixed or nearly fixed. The v3 storybook art is cute and consistent, and it suits the round AMOLED much better than the chunky pixel art did.

It is not yet at 8 for three reasons:
- Page swipes still render at about 8–14 fps (70 ms average frame during the slide).
- One sprite reads badly: the sick pose looks like the bunny is smoking.
- A handful of small layout collisions and art/state mismatches remain.

## Status of round-1 items (checked independently)

| ID | Item | Status | Evidence |
|---|---|---|---|
| B1 | Stats touch scroll | **VERIFIED fixed.** Drags from empty areas and from tiles both scroll, with momentum, and scroll back up. | `qa2/01_stats_drag1.png`, `01_stats_drag2.png`, `01_stats_back.png` |
| B2 | Settings touch scroll | **VERIFIED fixed.** All 9 rows plus the footer are reachable. A "swipe up for more" hint and a top fade were added. | `03_settings_drag.png`, `03_settings_drag2.png` |
| M1 | Scroll-on-focus jump | **VERIFIED fixed.** Tapping Sound no longer moves the list. | `02_sound_tap.png` |
| M2 | Gestures triggering controls | **VERIFIED fixed.** Horizontal and vertical swipes that start on "+" leave the values unchanged. A fast slider drag moves the slider (bright 5), a tap sets it, and Sound does not toggle. | `04_swipe_on_plus.png`, `05_slider_fast.png` |
| M3 | Double-tap CARE → sleep | **VERIFIED fixed.** Two taps 150 ms apart leave the radial open and the pet awake. | `10_care_doubletap.png` |
| M4 | Translucent disabled buttons | **VERIFIED fixed.** Buttons are opaque and muted with a lock badge, and the hub shows a readable reason ("Not sick", "Need 1 pumpkin"). | `11_meds_disabled.png`, `19_sleep_care.png`, `20_pie_disabled.png`, `12_feed.png` (salad x0) |
| M5 | Night collisions and dim badges | **VERIFIED fixed.** Badges and arcs are at full opacity, and the moon and zzz are clear of the badges. | `00_start.png`, `19_sleep_night.png`, `63_kit_home_night.png` |
| M6 | Steppers → Custom | **VERIFIED fixed.** Focus + switches the preset to Custom (preset 3, 30:00) and Study shows "Custom 30 / 5 • x4". | `06_focus30.png`, `06_study_custom.png` |
| M7 | Chip covers badges | **VERIFIED fixed.** "Again? Cook for me!" and "Yum! +45 food" fit between the badges. | `13_again.png`, `12_eat1.png` |
| m1 | Pet overflows dialogs | **VERIFIED fixed** | `07_reset_confirm.png`, `50_alert.png`, `51_skip_confirm.png`, `61_reset_confirm.png` |
| m2 | Settings top row clipped / off-circle "+" | **Mostly fixed.** The top row now fades under the title instead of being hard-clipped, and the "+" buttons sit inside the circle. | `02_settings.png` |
| m3 | Reset in focus has no confirm | **VERIFIED fixed.** A "Stop this session?" dialog with Keep and Stop works. | `07_reset_confirm.png`, `51_stopped.png` |
| m4 | Eat anim ignores the item | **PARTIAL.** The eaten dish now appears beside her, but the eat frames still have a carrot in her mouth, so she "eats a carrot" while the soup sits next to her. | `12_eat1.png`, `52_levelup3.png` |
| m5 | "What a harvest!" copy | **VERIFIED fixed** ("Veggies are ready!") | `10_home_day.png` |
| m6 | Pull can't reach "Great haul" | **Fixed in code.** Thresholds are per game (`ui_games.cpp:360`). I only scored 1 hit, so the higher titles were not exercised on the device. | `15_pull_result.png` |
| m7 | Market balance / Sell-all confirm | **VERIFIED fixed.** The balance pill shows on the Sell tab, and Sell all needs a second "Confirm?" tap. | `40_market.png`, `41_sellall_confirm.png` |
| m8 | Toolbar labels, locked-plot feedback | **VERIFIED fixed.** The Water, Harvest and Market labels are present, and a locked plot shows "Unlocks at Lv 3". | `30_garden.png`, `30_locked_tap.png` |
| m9 | Low-contrast reasons | **VERIFIED fixed.** "Not sick" is INK on yellow, and "Need 1 pumpkin" is in a paper chip. | `11_meds_disabled.png`, `20_pie_disabled.png` |
| m10 | Welcome form-aware and shown after reset | **VERIFIED fixed.** A grown pet gets "Your garden bunny is home." After a factory reset the kit gets "A little garden bunny kit." | `50_welcome.png`, `62_after_reset.png` |
| m11 | Stats layout | **VERIFIED fixed.** Past bunnies are centred, the Decor pills are larger (about 60×40), and there is no XP stub at 0. | `01_stats_drag2.png`, `63_stats_kit.png` |
| m12 | Shake banner touches the ring | **NOT fixed** (as admitted) | `16_shake0.png` |
| m13 | Pat heart over the coin pill | **VERIFIED fixed** | `52_levelup.png` |
| n1 | Pantry order shifts | **Effectively fixed.** Slots stayed stable between openings (soup stayed top at x1). | `12_feed.png`, `13_feed2.png` |
| n5 | No level-up feedback | **VERIFIED fixed.** The chip shows "Level up! Now Lv 2". | `52_levelup3.png` |
| Perf | Catch fps | **VERIFIED.** Catch ran at 28.0 fps with a 64 ms max frame (was 14.6 fps / 116 ms). | PERF log |

**Logic regression check.** I re-verified the numbers after the art swap:
- **Study:** focus rewards were +25 XP, +5 coins, +5 happy (capped at 100) and −5 hunger/energy. The turnip boost of +50 min took it from 0.00 to 0.84.
- **Food:** soup gave +45, and "Again?" took −2 happy.
- **Catch:** 10 carrots gave +10 carrots, +30 happy, +3 coins and −10 energy.
- **Planting:** the seeds cost 10 + 6 + 3 = 19 coins.
- **Market:** Sell all totalled +200, sell 1 gave +3, and buying a seed cost −3.
- **Kitchen:** soup cooked and the pie was blocked.
- **Care:** bath cleared mud, meds cured, and sleep/wake worked.

All of these are correct.

## New findings (round 2)

### MAJOR

**R2-M1. Sick pose reads as a bunny smoking a cigarette.**
- Repro: `D cmd "SICK 1"`
- At device size the thermometer is a thin white stick with a red tip, angled out of the mouth. It reads strongly as a cigarette, which is a brand risk for a cute pet.
- Fix: draw a clearly medical cue instead, such as an ice pack on the head, a bandage, or a fat thermometer held in the paw with a visible scale.
- Shot: `qa2/18_sick.png`

**R2-M2. Page swipes are choppy.**
- Repro: `D cmd PERF -- drag 360 240 100 240 300 …×4 -- cmd PERF`
- During swipes the frame averages 70.7 ms (max 98 ms), with about 174 k pixels per frame, which is roughly 14 fps while the page slides. Swiping between pages is the most frequent interaction, so this dominates the feel.
- Possible fixes: render the tile change as a snapshot slide, reduce the full-screen redraw (the scene disc plus rim arcs), or use a short fade instead of a scroll.

### MINOR

- **R2-m1. "Harvest" pose always holds a carrot.** It shows in Pull (turnip) and Shake (apple) results and on the done overlay (known, not fixed). `qa2/15_pull_result.png`, `16_shake_result.png`
- **R2-m2. The bunny design drifts from the spec.**
  - Spec: one lop ear, a blue band and red flower on the hat, tomato overalls with a leaf patch.
  - v3: two upright ears, the right one only slightly bent, and a green hat band.
  - The overalls are small, so the bunny reads as mostly head. This is acceptable if intentional; otherwise update DESIGN.md to match the new character.
  - `qa2/10_home_day.png`
- **R2-m3. Sprites are small for their slots after the native-res swap,** leaving a lot of empty space:
  - the Home pet is about 130 px against the spec's 192;
  - the Pull game bunny and turnip are tiny in a large sky;
  - in Shake, the tree and basket are small;
  - ripe crops are about 40 px on 92 px plots.
  - Shots: `qa2/15_pull0.png`, `16_shake0.png`, `34_ripe.png`
- **R2-m4. Catch basket overflows the disc at the clamp limits** (x 120/346). Both edges go about 15–20 px past the scene circle, under the frame ring. Clamp to about 140–326. `qa2/14_catch_left.png`, `14_catch_right.png`
- **R2-m5. Kitchen "Need 1 pumpkin" chip covers the pot body.** The Cook pill still overlaps the tablecloth line and the jam/pie bubbles, and the title is squeezed between the soup and salad bubbles. `qa2/20_pie_disabled.png`, `20_kitchen.png`
- **R2-m6. The catch bug can spawn on top of the score pill** at y about 70. `qa2/14_catch_left.png`
- **R2-m7. The "Sell all +200" pill's right edge touches the circle edge** at y 396. `qa2/40_market.png`

### NIT

- **R2-n1. Study set progress survives a factory reset.** After reset, STATE shows `session 2, done_in_set 1`. It is arguably fine but surprising.
- **R2-n2. Pressing Stop early gives no happy penalty,** even though the copy says "Tuffet will be a little sad". The penalty probably depends on elapsed time; either soften the copy for early stops or always apply a small penalty.
- **R2-n3. Pat during the 30 s cooldown gives no visible feedback** (no heart, no wiggle).
- **R2-n4. The locked-plot message temporarily replaces the "Garden" title** and sits tight against the sun icon. `qa2/30_locked_tap.png`

### Art quality (v3) on device

The v3 art is a clear win:
- Smooth outlines, consistent line weight, and soft pastel shading.
- Faces on the clouds, sun, sunflower and ripe crops give the whole thing a cohesive, kawaii storybook feel.
- The Session done, Grow up, result and Welcome screens are genuinely charming (`08_done.png`, `50_growup2.png`, `14_catch_result.png`).
- The new rounded timer digits read well.
- The seeded plot and crop stages are now distinguishable: the strawberry flower, pumpkin bud and turnip/carrot ripe faces (`34_stages.png`, `34_ripe.png`).

What still needs work:
- the thermometer pose (R2-M1);
- the carrot built into the eat and harvest frames (m4, R2-m1);
- overall sprite scale (R2-m3).

## Top fixes to reach 8/10

1. Make page swipes smooth, aiming for at least 25 fps: snapshot the tile during the slide, or cut the redraw area (R2-M2).
2. Redraw the sick pose so it can't read as smoking (R2-M1).
3. Remove the built-in carrot from the eat and harvest frames, and overlay the actual item (soup, turnip, apple) instead (m4, R2-m1).
4. Scale the main sprites up toward the spec sizes: Home pet about 170–190 px, larger Pull and Shake scenes, crops about 56–64 px (R2-m3).
5. Tidy the layout: clamp the Catch basket, keep the Shake banner off the ring, and stop the Kitchen chip covering the pot and the Sell-all pill touching the edge (R2-m4…m7, m12).

Board left on **Home** with a fresh kit (factory reset done last; Welcome dismissed). Sky is auto, brightness 3, sound **on**.

---
---

# Round 3: v4 "silly" art + DMA flush + snapshot swipes (commit 223fd9d)

Date: 2026-11-28. Full plan re-run on the device. I checked every claim myself and specifically hunted for regressions from the new flush path and the swipe snapshots. Screenshots are in `shots/qa3/`. They come from the LVGL snapshot, not the panel; the user is checking the panel separately for display artifacts.

## Scores (round 3)

| Category | Weight | R1 | R2 | **R3** |
|---|---|---|---|---|
| Visual design & polish | 25% | 6.5 | 7.5 | **8.0** |
| UX & navigation | 20% | 5.0 | 7.5 | **8.0** |
| Feature completeness vs spec | 20% | 7.5 | 8.0 | **8.0** |
| Correctness / bugs | 25% | 6.0 | 8.0 | **7.5** |
| Performance / feel | 10% | 6.5 | 7.0 | **8.0** |
| **Overall** | | 6.3 | 7.7 | **7.9 / 10** |

**Summary.** This round is very close to shippable. The v4 art is charming and genuinely funny: the deadpan dot-eyed face, the flopped-over sleep, the book-over-face study pose, the ice pack, and the bunny stirring a pot under the steam. Food in the paws now matches what she eats. Swipes are now smooth enough.

It does not quite reach 8 because the perf work introduced a **visible regression on Stats**: text leaks outside the picture under the page dots on every visit. There are also a few new overlaps.

## Performance (my own PERF runs)

| Scenario | Result | R2 |
|---|---|---|
| Quick swipes (6 × 250 ms) | **38.9 ms avg, 72 ms max** (about 26 fps), flush 20 ms | 70.7 ms avg / 98 max |
| Slow drags (2 × 1500 ms) | **30.8 ms avg, 68 ms max** (about 32 fps) | — |
| Catch game | **40.3 fps, 20 ms avg, 42 ms max** | 28 fps / 64 ms |
| Idle Home | 3.8 ms avg | — |

Heap dropped from about 122 KB to about 94–97 KB because of the double buffers. It is still stable.

## Snapshot and flush regression checks

| Check | Result |
|---|---|
| Change coins on Home, then swipe to Garden (mid-swipe shot) | Fresh: 500 is shown on both sides (`01_midswipe_garden.png`, `01_garden_after.png`) |
| Change coins and hunger on Garden, then swipe to Home | Fresh: 777, red hunger arc, "I'm hungry..." (`02_midswipe_home.png`, `02_home_after.png`) |
| Rename and set XP on Home, then swipe to Stats | Fresh: "Pebble", 60/100 XP (`03_midswipe_stats.png`, `03_stats.png`) |
| Tap while a swipe is in progress | Safe: no stray click and the page stays put (`06_tap_during_swipe.png`) |
| Swipe while the Care radial is open | Closes the overlay and stays on Home, as in R1/R2 (`06_overlay_swipe.png`) |
| **Stats at scroll 0** | **REGRESSION:** see R3-M1 |

## Status of round-2 items

| ID | Item | Status | Evidence |
|---|---|---|---|
| R2-M1 | Sick pose reads as smoking | **VERIFIED fixed.** An ice pack on her head, and the pose reads clearly as unwell. | `13_sick.png` |
| R2-M2 | Choppy swipes | **VERIFIED fixed** (see the perf table above) | PERF |
| m4 / R2-m1 | Carrot built into the eat and harvest frames | **VERIFIED fixed.** Carrot, apple and soup are each shown in her paws while eating. Results show the real item (an apple for Shake, empty paws for a 0-score result). The done overlay shows a carrot. | `12_eat_carrot.png`, `12_eat_apple.png`, `12_eat_soup.png`, `24_shake_res.png`, `21_pull_result.png` |
| R2-m3 | Sprites too small | **VERIFIED fixed.** The Home bun is about 170 px, ripe crops about 84 px, and the Pull bunny and turnip are larger. | `00_home.png`, `41_ripe.png`, `21_pull0.png` |
| R2-m4 | Catch basket overflows the disc | **VERIFIED fixed.** It is clamped inside the disc at both ends. | `20_catch_left.png`, `20_catch_right.png` |
| m12 | Shake banner touches the ring | **VERIFIED fixed** | `24_shake0.png` |
| R2-m5 | Kitchen reason covers the pot | **Fixed:** the reason now sits inside the Cook pill. **But** that pill still overlaps the jam and pie bubbles (see R3-m2). | `30_kitchen_pie.png` |
| R2-m6 | Spawns over the score pill | **Not fixed.** Carrots and bugs still spawn on top of the score pill (nit). | `20_catch_right.png` |
| R2-m7 | Sell-all pill touches the edge | **Fixed,** but the raised footer now covers the third card row (see R3-m1). | `42_market.png` |
| R2-m2 | Spec drift of the character | **N/A.** The user chose a new style. The spec was synced (commit a67d5dd). | — |
| R2-n1 | Study set survives a factory reset | **Not fixed** (after reset: `session 3, done_in_set 2`) | STATE |

**Logic re-check, all correct:**
- **Food:** carrot +15 hunger; soup +45 hunger; raw food twice in a row gives "Again?".
- **Catch:**
  - 17 caught → +17 carrots, +30 happy, +5 coins;
  - 2 caught → +2 carrots, +6 happy, +0 coins.
- **Shake:** 3 apples → +3 apples, +9 happy, +1 coin.
- **Coins:** 777 → 783 → 786 (sell 1) → 736 (gnome pot 50).
- **Market:** Sell-all total +213 is correct.
- **Kitchen:** cooking soup uses 2 carrots.
- **Study:**
  - focus gives +25 XP, +5 coins and the study rain;
  - Settings stepper → Custom preset;
  - slider (fast drag → 5, tap → 3);
  - reset with confirm → Welcome for the new kit.
- **Care:** meds cure and sleep/wake work.

## New findings (round 3)

### MAJOR

**R3-M1. Stats page leaks content outside the picture at rest (regression from the perf change).**
- Repro: `D cmd "SCREEN stats" -- cmd "SCROLL 0"`, or simply swipe to Stats.
- Actual: the "Garden log" heading draws at y ≈ 440, in the black rim, behind and over the page dots. Every Stats visit shows this.
- Cause: `ui_stats.cpp` now hides the black-rim and frame masks unless `scroll_y > 4` ("only needed while content is scrolled off the top"). Content also overflows at the **bottom**, so the masks are needed at rest too.
- Fix (any one of these):
  - always show the bottom half of the masks;
  - clip the scroller to the disc (a circle mask or `clip_corner` on a round parent);
  - move the Garden log start below y 420.
- Shots: `03_stats.png`, `04_stats_top.png`, `04_stats_reenter.png`, `71_stats_kit.png`

### MINOR

- **R3-m1. Market Sell grid: the raised footer covers the third card row.** The apple and soup cards lose their bottom border and part of their content behind the balance and "Sell all" pills. The grid needs bottom padding or a shorter viewport. `42_market.png`
- **R3-m2. Kitchen Cook pill overlaps the jam and pie bubbles.** Its edges cut into both lower bubbles, and the reason text ("Need 1 pumpkin") makes it wider. Move the pill up, or shrink the bubbles or their radius. `30_kitchen_pie.png`
- **R3-m3. Feed pantry selection ring doesn't follow the tap on an empty (x0) slot.** The hub switches to "None left • cook it in the kitchen" while the red ring stays on Carrot, so the two contradict each other. Repro: open Feed and tap the soup x0 slot. `11_eat1.png`
- **R3-m4. Buying in a scrolled Buy list jumps it back to the top.** Repro: scroll to the gnome pot and tap it. The list rebuilds at the top (`42_buy_pot.png`), which is annoying when buying several decor items.

### NIT

- R3-n1. Carrots and bugs in Catch spawn over the score pill (carried from R2-m6).
- R3-n2. The disabled "Eat" pill (when a slot is empty) is semi-transparent salmon with near-invisible text. The rest of the disabled styling is opaque PAPER3 (`11_eat1.png`).
- R3-n3. The ripe-garden chip copy changed to "Fresh veggies!" while the spec says "Veggies are ready!". Pick one.
- R3-n4. Study set progress still survives a factory reset (R2-n1).

### Art (v4 "silly") on device

The silly brief lands:
- The deadpan dot-eye face and wobbly hand-drawn line read as picture-book, and the poses are genuinely funny:
  - flopped asleep with the hat off (`60_sleep.png`);
  - sad-slump lying sideways (`02_home_after.png`);
  - book over the face while studying (`50_focus1.png`);
  - stirring under the steam (`30_cooking.png`);
  - the ice pack (`13_sick.png`).
- The wobbly clock digits match.
- Ripe crops with little faces are cute and readable at 84 px.

Nits:
- Some icons and UI chrome (the Shake tree, the basket, the market items) are still the cleaner v3 line, so they are slightly less wobbly than the bunny.
- The Break pose (empty paws at the mouth) reads a little odd without food.

## Top fixes to reach 8/10

1. **R3-M1:** keep the rim and frame masks (or a circular clip) on Stats at rest, so nothing draws under the page dots. On its own this would likely take the score to about 8.1.
2. **R3-m1, R3-m2:** stop the Market footer covering cards (add padding) and the Kitchen Cook pill overlapping the bubbles.
3. **R3-m3, R3-m4:** make the pantry selection ring follow the tapped slot, and keep the Buy list's scroll position after a purchase.

Board left on **Home**: fresh kit (factory reset done last, Welcome dismissed), sky auto, brightness 3, sound on, preset 25/5.

---
---

# Round 4: QA-R3 fixes (commit f2d49fb)

Date: 2026-11-28. Full sweep with every claimed fix checked on the device: every page, every overlay, all 3 games, a full focus → break → set → long-break cycle, settings, factory reset and PERF. Screenshots are in `shots/qa4/`.

## Scores (round 4)

| Category | Weight | R1 | R2 | R3 | **R4** |
|---|---|---|---|---|---|
| Visual design & polish | 25% | 6.5 | 7.5 | 8.0 | **8.0** |
| UX & navigation | 20% | 5.0 | 7.5 | 8.0 | **8.0** |
| Feature completeness vs spec | 20% | 7.5 | 8.0 | 8.0 | **8.0** |
| Correctness / bugs | 25% | 6.0 | 8.0 | 7.5 | **7.5** |
| Performance / feel | 10% | 6.5 | 7.0 | 8.0 | **8.0** |
| **Overall** | | 6.3 | 7.7 | 7.9 | **7.9 / 10** |

**Summary.** Every round-3 item is fixed, and verified on the device. Without new problems this round would score about 8.1. It doesn't, because of:
- **one firmware freeze** during the sweep: serial went dead and I needed a hardware reset. It did not reproduce;
- a small set of state and pose mismatches.

If the freeze is explained, or a watchdog plus resume-safe state is confirmed, I would score Correctness 8.5 and the overall about 8.1.

## Round-3 items

| ID | Item | Status | Evidence |
|---|---|---|---|
| R3-M1 | Stats text leaks into the rim | **VERIFIED fixed.** The rim is clean at rest and while scrolled, and the content stops above the dots. | `qa4/01_stats.png`, `01_stats_s1.png`, `01_stats_end.png` |
| R3-m1 | Market footer covers cards | **VERIFIED fixed.** The list viewport ends at about y 360. Max scroll on Sell (jam row) and Buy (lamp/fence) shows full cards above the footer. | `10_market.png`, `10_market_scroll.png`, `11_buy_max.png` |
| R3-m2 | Cook pill overlaps the bubbles | **VERIFIED fixed.** It is raised and clear, even with "Need 1 pumpkin". | `20_kitchen.png`, `20_kitchen_pie.png`, `20_kitchen_jam.png` |
| R3-m3 | Feed ring on an empty slot | **VERIFIED fixed.** The ring clears, and the Eat pill is opaque and disabled (a tap does nothing). | `22_feed_empty_tap.png` |
| R3-m4 | Buy list jumps to the top | **VERIFIED fixed.** It stayed scrolled after buying the gnome pot (coins 300 → 250, owned). | `11_buy_scroll.png`, `11_buy_after.png` |
| R3-n1 | Catch spawns over the pill | **VERIFIED fixed** | `30_catch_a.png`, `30_catch_c.png` |
| R3-n2 | Disabled Eat translucent | **VERIFIED fixed** | `22_feed_empty_tap.png` |
| R3-n3 / chip copy | Harvest copy | **Fixed.** The ripe chip says "Veggies are ready!" and the after-harvest feedback says "Harvested!". | `41_home_ripe2.png`, `42_home_harvested.png` |
| R3-n4 | Study set survives a reset | **VERIFIED fixed** (after reset: `session 1, done_in_set 0`) | STATE |

**Regression sweep, all correct:**
- **Food:** jam cooks from 3 strawberries and gives +20 hunger / +30 happy when eaten; it sells for 54 (2× its ingredients).
- **Market:** Sell-all total +213 is correct.
- **Catch:** 15 caught → +15 carrots, +30 happy, +5 coins, −10 energy. "Again" restarts the game.
- **Pull:** 1 hit → +1 turnip; the turnip is shown in her paws.
- **Shake:** 5 apples → "Nice picking!", +5 apples, +15 happy, +1 coin.
- **Garden:** plant through the picker, water all, ripe, harvest all.
- **Study:**
  - focus → done overlay (+25 XP, +5 coins) → break;
  - pause and resume (digits muted);
  - 4 sessions → "Set complete!" (+20 XP, +10 coins) → long break.
- **Settings:**
  - touch scroll works;
  - Name cycles through all 8 names and back to TUFFET;
  - factory reset → Welcome → fresh kit, study set cleared.
- **Care and overlays:** sick (ice pack), meds, sleep and wake at night, the neglect alert, and the grow-up cutscene all work.
- **Disabled styling:** Games is locked while sick, with the opaque style.

## Performance (my own PERF runs)

| Scenario | R4 | R3 |
|---|---|---|
| Quick swipes ×6 | **39.8 ms avg / 88 ms max**, flush 19.8 ms | 38.9 / 72 |
| Catch game | **56.3 fps, 11.6 ms avg, 30 ms max** | 40 fps |
| Idle Home | 6 ms avg | 3.8 ms |

There is no swipe regression; the max frame varies between runs. Heap is about 94–96 KB and stable.

## New findings (round 4)

### MAJOR

**R4-M1. Firmware froze once: serial completely unresponsive, recovered only by a hardware reset. Not reproduced.**

The sequence that froze it, run back to back:

1. `D cmd "SKY auto" -- cmd "SCREEN home" -- cmd "SICK 1"`
2. tap CARE → MEDS
3. tap CARE → SLEEP
4. tap CARE → WAKE
5. `cmd "SCREEN alert" -- cmd "ALERT none" -- cmd "SCREEN growup" -- wait 6 -- shot`

What happened:
- The shot failed with "no SHOT header".
- STATE, PING and raw serial writes got no reply for more than 30 s. The USB port stayed enumerated, so the app loop was hung rather than the board rebooting.
- No watchdog reset happened.
- I recovered with a DTR/RTS reset (no flash).
- **After the reboot, hunger and energy were each about 15 lower** than three minutes before: 34.7 → 19.5 for hunger, and the same for energy. That suggests either a long blocking period with time catch-up, or a stale or misapplied save.

Re-running the grow-up cutscene and the exact alert → grow-up sequence did not freeze again. A plain reboot after `SAVE` kept the stats unchanged.

What to do:
- Enable the task watchdog on the LVGL/app loop.
- Log the reset reason on boot.
- Check whether the snapshot-swipe or DMA flush path can block, for example by waiting on a flush-done semaphore that never fires.

Shot before the freeze: `qa4/72_alert.png`; the missing shot is `73_growup.png`.

### MINOR

- **R4-m1. Action feedback shows the wrong pose.**
  - After Water all, Home showed the chip "Watering the garden" while the kit held a **carrot** (a stale harvest hold item), not the watering-can pose (`41_home_ripe.png`; compare the correct `POSE water` in `41_pose_water.png`).
  - After a harvest, the chip says "Harvested!" but the pet stays idle with empty paws instead of holding the crop (`42_home_harvested.png`, `43_h1.png`, `43_h2.png`).
  - Looks like `pet.holdItem` is not cleared or set per action.
- **R4-m2. Wrong hint for an empty apple slot.** Feed says "grow it in the garden", but apples have no plot; they come from Apple Shake. Use "shake the apple tree (Games)" instead. Repro: apple 0, then tap the apple slot. `22_feed_apple0.png`
- **R4-m3. The kit's tall ear pokes above the disc on Stats** at scroll 0. The pink ear tip crosses the cream frame into the black rim at about y 22. Lower the Stats pet by about 12 px or clip it. `01_stats.png`, `81_stats_after_reset.png`

### NIT

- R4-n1. In Feed, tapping the centre hub (outside the Eat pill) doesn't close the overlay. Only swipe-down or a dish action closes it. The Care hub closes on tap, so this is inconsistent.

## Verdict

The product is feature-complete, charming and smooth. The core UX and every earlier QA item are fixed.

What stands between it and a confident 8+:
- the unexplained freeze (R4-M1), which must be ruled out or guarded by a watchdog;
- the action pose and item mismatches (R4-m1).

Board left on **Home**: fresh kit (factory reset done last), sky auto, brightness 3, sound on, preset 25/5.

---
---

# Round 5: freeze hardening + R4 fixes (commit f7682e6)

Date: 2026-11-28. This round focused on stability: bursts of screenshots, an 11-minute soak with FAST, a repeat of the exact R4 freeze sequence, watchdog and persistence checks, and a full functional sweep. Screenshots are in `shots/qa5/`.

## Scores (round 5)

| Category | Weight | R1 | R2 | R3 | R4 | **R5** |
|---|---|---|---|---|---|---|
| Visual design & polish | 25% | 6.5 | 7.5 | 8.0 | 8.0 | **8.0** |
| UX & navigation | 20% | 5.0 | 7.5 | 8.0 | 8.0 | **8.0** |
| Feature completeness vs spec | 20% | 7.5 | 8.0 | 8.0 | 8.0 | **8.0** |
| Correctness / bugs | 25% | 6.0 | 8.0 | 7.5 | 7.5 | **8.5** |
| Performance / feel | 10% | 6.5 | 7.0 | 8.0 | 8.0 | **8.0** |
| **Overall** | | 6.3 | 7.7 | 7.9 | 7.9 | **8.1 / 10** |

**Verdict.** This is shippable consumer quality with minor nits:
- I could not make the device freeze or silently reboot under heavy stress;
- the watchdog recovery works;
- persistence holds;
- every R4 item is fixed.

## Stability results

| Test | Result |
|---|---|
| Baseline `DIAG` at start | `reset=task_wdt crashes=2` (left over from the build agent's own HANG tests) |
| **Screenshot burst**: 12 loops of 7 SHOTs, interleaved with swipes and the Care, Market, Grow-up, Done and Stats overlays | **84/84 shots OK.** No crash, the crash count did not change, and uptime kept counting. |
| **Exact R4 freeze sequence** (sick → meds → sleep → wake → alert → ALERT none → grow-up → wait 6 → SHOT), ×3 | **3/3 OK** |
| **11-minute soak at FAST 60**: 15 loops of mixed activity (Catch, Garden water/harvest/plant, Market sell/buy/scroll, a focus session to done and break, skip, Settings scroll, Stats scroll, feed/eat), each with 5 SHOTs | **75/75 shots OK, 0 errors.** Uptime ran unbroken to 987 s, crashes stayed at 3 (the only increase was my deliberate HANG test), and `last_assert` was empty. About 11 game-hours passed: the pet got sick and muddy and reached Lv 4, and plot 5 unlocked correctly. |
| **Watchdog**: `cmd HANG` | Rebooted in about 5–10 s. STATE shows `last_reset:"task_wdt"` and the crash count went 2 → 3. State was kept (coins 23, home). |
| **Persistence**: sell 1 carrot (coins 20 → 23), wait 3 s, hardware reset | **Persisted** (coins 23, carrot 3, `last_reset:"usb"`) |
| **Memory** | Free PSRAM fell from 4.87 MB to 2.37 MB during the first stress phase, then **plateaued**: unchanged over 4 more mixed loops and stable through the reset (2.36 MB). Internal heap is about 96 KB, with a minimum free of 63.5 KB. That looks like cache warm-up rather than a leak, but worth watching over a multi-day soak. |

## Performance (my own PERF runs)

| Scenario | Result |
|---|---|
| Quick swipes ×6 | 42.8 ms avg / 84 ms max (R4: 39.8 / 88). Unchanged within noise. |
| Lifetime of this boot (over 1100 s of stress) | 21.3 ms avg / 142 ms max |

## R4 items

| ID | Item | Status | Evidence |
|---|---|---|---|
| R4-M1 | Freeze / silent hang | **Not reproduced under heavy stress, and now guarded.** The watchdog reboot is verified, and the assert path logs and persists (`last_assert` stayed empty). | see the stability table |
| R4-m1 | Water/harvest pose mismatch | **VERIFIED fixed.** "Watering the garden" shows the watering-can pose. "Harvested!" shows the real crop in her paws (a turnip after harvest-all, a carrot after a single harvest, reached by a real swipe). | `qa5/03_water_a.png`, `04_harvall_a.png`, `05_single_harvest_home.png` |
| R4-m2 | Wrong apple hint | **VERIFIED fixed** ("play Shake in Games") | `02_feed_apple0.png` |
| R4-m3 | Kit ear past the disc on Stats | **VERIFIED fixed.** The kit sits fully inside the disc. | `01_stats_kit.png` |

**Functional sweep.** I re-ran everything from earlier rounds: feed, cook, games and their rewards, market maths and scrolling, the study cycle, settings, factory reset → Welcome. No regressions; the soak exercised all of it repeatedly. A swipe-down closes Feed.

## Remaining nits (none blocks 8/10)

- **R5-n1. Stats header is a little cramped.** With the kit moved down, the subtitle, XP bar and the "30 / 200 XP" caption sit tight against the tiles (`01_stats_kit.png`).
- **R5-n2. Garden is always daytime.** Its sky stays bright while Home shows night (`11_garden_5plots.png`). This matches the spec's "Field = SKY" but feels inconsistent.
- **R5-n3. FAST permanently advances the RTC clock (dev only).** After `FAST 60` for 11 min and then `FAST 1`, the clock read 10:06 instead of about 23:50. I fixed it with `TIME`. Dev-only, but QA and owners should know.
- **R5-n4. `POSE harvest` (dev) shows empty paws,** because it has no hold item. Dev only.
- **R5-n5. A dev `SCREEN home` jump after a harvest shows "Harvested!" without the crop.** A real swipe works. Dev only.
- Carried over: Feed's centre hub doesn't close on tap (R4-n1).

Board left on **Home**: fresh kit (factory reset done last), plus 1 carrot from the final harvest-pose check. The clock is restored to real time (23:51), sky auto, brightness 3, sound on. DIAG: `crashes=3` (from my deliberate HANG test).

# Round 3: v5 pixel-art character, rooms and bakery (2026-12-24, uncommitted working tree)

Scope: the new character, rooms and foods from `art/pixel/` (DESIGN.md section 11).
Board: Waveshare AMOLED at /dev/cu.usbmodem1101, firmware built and flashed from this tree (1,678,980 bytes, 53% of
the app partition). Method: `tools/devctl.py` with real taps and drags for the interactions; dev commands only to
set up state. 116 screenshots in `shots/v5/` (git-ignored), all reviewed.

**CYD: compile only.** `./tools/flash_cyd.sh build` succeeds (1,459,915 bytes, 46%). No CYD board was attached, so
nothing below was checked on it: layout, colours, redraw speed of the run-painted character and touch targets of
the 8-per-row pantry are all untested there.

## Checked on the AMOLED board

| Area | Result | Shots |
|---|---|---|
| Home rooms: day, dusk, night | pass | 02, 91, 01 |
| Every mood / reaction pose, grown, day | pass | 10_* |
| Every pose incl. sleep, study, water, sick; little, night | pass | 90_* |
| Feeding: hold, arms up, chew, hearts | pass | 20_* |
| Burnt beef: "smells burnt" then angry "Yuck! Overcooked!" | pass | 21_* |
| Refusing food when full | pass | 23 |
| Pat, tickle, angry at pokes 3-4, rude on the 5th (real taps) | pass | 30-33 |
| Shake: wave "Wheee!"; shaken awake: grumpy | pass after fix | 60, 57 |
| Mud, bath from the care menu (taps) | pass | 35-38 |
| Lights off, sleeping, wake happy / wake grumpy (taps) | pass | 52-56 |
| Sick, medicine from the care menu (taps) | pass | 61, 62 |
| Watering and harvest poses on Home | pass after fix | 63, 93 |
| Study: focus, paused, done card, break, long break | pass | 65-70, 97 |
| Grow-up sequence, good-night card, welcome, alerts | pass | 71-74, 00, 40_alert, 40_leaves |
| Feed wheel with 7+ foods, paging, eat from page 2 (taps) | pass after fix | 92_*, 82, 83 |
| Market: buy treats (taps), coins and pantry update | pass | 84, 85 |
| Stats: 16-item pantry, decor and past sections below it | pass | 94, 95 |
| Garden with decor on the horizon; kitchen; pull / catch games | pass | 98, 40_*, 99 |
| Save from the previous firmware loads without a reset | pass after fix | `SAVE v2`, `LOAD`, `STATE` |

Memory after the full run: heap 82,772 bytes free, PSRAM 4.1 MB free, crash counter unchanged at 3.

## Bugs found and fixed in this round

1. **Save reset on upgrade (blocker).** The size check for the old save used the unpadded struct offset (318) but the
   old blob is 320 bytes, so the first flash started a new game. Fixed in `store_init()`; verified with the old layout.
   The pet on the test board was reset by this before the fix and was put back by hand: stats, coins, pantry, seeds,
   the two carrot plots, sessions and streak. Not recoverable: the garden log, `harvested` (1, now 0), XP is 44
   instead of 43.
2. Feed wheel page 2 repeated foods already shown on page 1. Now fills with not-owned foods only.
3. The dev `SHAKE` command set a flag nothing on Home read, so the shake reaction could not be tested. It now
   calls the real handler.
4. Harvest item was drawn off the top of her head; food rose above her head while eating. Both re-anchored.
5. Stats: the decor and past sections overlapped the longer pantry grid. Offsets follow the item count.

## Not covered

- CYD hardware (see above).
- A real IMU shake and real audio; reactions were triggered through the same handler by command.
- Tummy-ache from sweets and neglect timing over real hours: rules unchanged, only spot-checked ("feels sick"
  appeared after repeated tiramisu).
- Long soak. The session ran about 25 minutes of animation without a crash.

## Design notes for the artist / owner

- "Study", "water", "sick" and the day-time "sleep" are derived from the supplied frames (added book and watering
  can, recoloured face, recoloured night sleep). Proper frames would look better.
- The "rude" animation is a middle-finger gag. It is used for the 5th poke and for being woken early.
- The pack has one character, so little / grown differ only in size.
- The stat arcs and clock sit on top of busy room art; the night clock is the least readable.

## Round 3b: full QA of the pixel-art character and the Sim Chan persona pass

Scope: everything new since the bunny build (DESIGN.md 11 and 11.1). Run on the AMOLED board with real taps, drags
and dev commands, about 130 screenshots in `shots/qa5/` (a = Home, b = food, c = games, d = cards, e = settings/boot,
f = retest after fixes). Final build 1,681,212 bytes. CYD: compiles (1,451,595 bytes), not run on hardware.
The board's saved data was backed up before testing and written back afterwards.

### Results

| Area | What was checked | Result |
|---|---|---|
| Home moods | idle, hungry, unhappy, low battery, glitching, lonely chips and poses; day, dusk and night rooms; little and grown size | pass |
| Touch | pat ("Moe moe kyun~"), 2 to 5 pokes (tickle, "Stop poking me!", "Hmph!" with the rude pose), shake ("Wheee!") | pass |
| Care menu | meds twice cures ("Bug patched!"), meds locked when well, bath clears mud, games locked under 10 energy | pass |
| Sleep | goodnight card, "Recharging" chip, wake rested, wake tired (grumpy), shaken awake | pass after fix 1 |
| Foods | all 7 new foods: held sprite, chip with the right value, hearts; fried beef makes her glitch | pass after fix 2 |
| Feed wheel | page 1 owned, page 2 the rest, select, Eat, "No thanks!" when full | pass after fix 3 |
| Market | Buy list with all bakery items and counts, purchase adds 1, Sell list and "Sell all" total | pass |
| Karaoke | opens from the picker; result cards for 0, 2, 3 and 5 hits; Again and Done; cupcakes added | pass after fix 4 |
| Catch | basket drag, carrots, bugs, lucky clover, 30 s to the result card (14 points) | pass |
| Shake | 3 shakes dropped 4 apples, result card after 15 s | pass |
| Cards | welcome, neglect warning and "Care now", upgrading and "v2.0", "See you soon" and the new Sim after it | pass |
| Stats | "Robot v1.0 / v2.0", Past versions with one entry | pass after fix 5 |
| Study | focus, studying pose on Home, Session done, break, long break | pass |
| Settings | rename cycles names, reset dialog wording, version line | pass |
| Save | values survive a reboot; a save from the old build loads with progress kept | pass |
| Stability | about 14 minutes of scripted use, crash counter unchanged at 3, heap 76 to 82 KB free, PSRAM 3.4 MB free | pass |

### Fixed in this round

1. Tired wake-up line "Still charging... 5 more min!" was cut off by the chip. Now "5 more min... charging".
2. "My fried beef... smells burnt" was cut off. Now "Fried beef... burnt?".
3. "Blueberry Cake" overflowed the feed wheel hub. Names over 11 letters use the smaller font.
4. Game result with a score of 0 still showed her cheering, and after any game she held up the last garden crop
   (a carrot after Karaoke). Now 0 shows the sad pose and a sulk on Home, and she holds what the game gave
   (carrot, cupcake or apple).
5. Past versions said "Grown"; now "v1.0" / "v2.0". The games lockout said "Too sleepy"; now "Low battery".
   The goodnight card said "Sleeping..."; now "Recharging... tap to wake".
6. The wave lasted 1.4 s but the wave animation needs about 1.8 s; extended so it is not cut short.

### Performance

| Context | Result |
|---|---|
| Home, 97 s | 16.4 fps, 10.7 ms avg frame, 116 ms max |
| Whole session, 513 s | 13.4 fps, 21.5 ms avg, 146 ms max |

In line with Round 3; the pixel-art frames did not slow anything down.

### Not covered

- Karaoke hits with real timing (taps here were scripted blind; result cards were opened with a set score).
- The real accelerometer, the speaker, and battery or deep-sleep behaviour.
- The "Low battery" text on the locked Games button (the lock itself is confirmed).
- The CYD board: no hardware. It shares the logic and the same wording changes, but its layouts are unverified.
- Vietnamese text: the built-in fonts have no Vietnamese glyphs, so all copy is English.

### For the client to confirm

Robot wording, the "rule humanity" line, "Moe moe kyun~", cupcakes as the Karaoke prize, and whether the rude
gesture on a grumpy wake-up or repeated poking is acceptable for her channel.

---

## Round 3c: stream studio and new games

Changes in DESIGN.md 11.2: the garden page became the Studio, and Catch and Shake were replaced by Aim, Gacha and
Blob Pop. Run on the AMOLED board with taps and dev commands, screenshots in `shots/qa6/`. Final builds: AMOLED
1,696,620 bytes, CYD 1,419,907 bytes (compiles, not run on hardware). The board's saved data was backed up first
and written back afterwards.

| Area | What was checked | Result |
|---|---|---|
| Old save | loads with coins, pantry and sessions intact; old plots cleared; fans start at 0 | pass |
| Studio page | OFFLINE / ON AIR pill, fan count, goal bar, viewer count and time left while live | pass after fix 1 |
| Go live | starts the focus timer and opens the Study page ("Stream 1 of 4, on air") | pass |
| Stream end | "Stream over!" card with +fans, "Stream ended! +50 fans" on the Studio, mail badge | pass |
| Fan goal | crossing 250 fans paid 20 coins and logged it | pass |
| Fan mail | opening gives a treat or coins, badge counts down, empty mailbox shakes | pass after fix 2 |
| Home | "On air! Studying live" during a session, "Fan mail arrived!" after | pass |
| Stats | fans and streams tiles, Stream log entries, no decor section | pass |
| Market | ingredients and treats on Buy, no seeds or decor; Sell prices lowered | pass |
| Games picker | four games: Aim, Karaoke, Gacha, Blob Pop | pass |
| Aim | 48 real taps hit 17 targets; clover target appears; result cards for 0, 17 and 20 | pass |
| Gacha | 4 shakes + 2 taps fill the 6 pips, capsule drops, prize added; timeout and super-rare cards | pass |
| Blob Pop | tapping a group of 5 scored 7 and cost one tap; columns fell and refilled; result card | pass |
| Stability | crash counter unchanged at 3, heap 98 KB free, 23 fps average over the session | pass |

Fixed in this round:

1. Studio button labels were clipped by the screen edge and the white captions were hard to read on the room
   picture. Moved everything up 8 px and gave the captions a dark plate.
2. "A fan sent Berry Cupcake!" was cut off in the chip. Now "Got Berry Cupcake!".

Not covered: the real accelerometer for Gacha (shakes were sent by dev command), Aim with a finger (taps were
scripted on a grid), a full 12-tap Blob Pop game, a full-length 25-minute stream (the timer was ended by dev
command), sound, and anything on the CYD board.

For the client to confirm: the Studio uses her night bedroom as its background, and the targets, gacha machine and
blobs are drawn with plain shapes, not her artist's pixel art.

## Round 4: live stream room, stream interactions, garden removal

Firmware built from the working tree of 25 Dec 2026 (AMOLED 1,497,980 bytes, 47 %; CYD 1,713,375 bytes, 54 %).
Tested on the round AMOLED board with touch, dev commands and about 350 screenshots: one independent QA pass
(about 55 minutes of driving) and a regression pass after the fixes. The CYD build compiles but was not run on
hardware.

| Area | What was checked | Result |
|---|---|---|
| Every screen | all 27 `SCREEN` names render, no error, no crash | pass |
| Rooms | Home keeps the living room (day, dusk) and the bedroom (night) at all times, also on air. The stream room is only on the Studio page: offline by day, lit and dimmed while on air | pass |
| Go live | Go live button, four-way wheel (Study, Karaoke, Gaming, Free talk), 3-2-1 countdown, greeting, locked "Asleep" | pass after fix 4 |
| On air | viewer count ramps, chat bubbles, tap her to read chat (+1 fan, 10 per stream), stream pose per type, BRB when paused | pass |
| Superchats | banner and flash, tap within 8 s doubles, too late pays the base amount only | pass after fix 3 |
| Stream end | summary card (peak viewers, quality, fans, coins, XP), party on the Studio page, break | pass |
| Numbers | fans for all 12 type x quality cases, set bonus, fan goals 250 to 1000, raid +10 / +25, game fans 5/3/1/0, shop prices, recipes, burn rule | pass |
| Raid | banner stays 5 s, shake or tap welcomes (+15 on top of +10), missed raid keeps +10 | pass after fix 1 (10 of 10 trials) |
| Fan mail | five letters opened by tap, treats or coins, empty mailbox message | pass |
| Shop and kitchen | buy, cook all four recipes, burnt beef clip, feed | pass after fix 5 |
| Games | Aim by real taps; Karaoke, Gacha and Blob Pop by forced results; navy backdrop | pass |
| Care | feed, polish, meds, sleep, wake, dusty and sick states, both forms, three skies | pass |
| Garden removal | no garden, crop, decor, seed or sell screen, text or icon left on screen; old save migrates (veggies paid in coins, "Veggies sold +36 coins") | pass after fix 7 |
| Persona wording | robot / conquer-humanity voice on Home, Studio, cards and alerts | pass after fix 8 |
| Stability | idle heap flat at about 108 KB; 15.7 fps average, 132 ms worst frame | one watchdog reset, see below |

Fixed in this round:

1. **Raid banner vanished at once, about half the time.** The banner's start time could be a millisecond newer
   than the tick's clock sample, so the unsigned age wrapped and the raid ended unwelcomed. Age is now compared
   signed; the go-live countdown and the superchat flash got the same guard.
2. **Five-minute streams were a coin farm.** A 5-minute stream could roll three superchats. Now one superchat
   below 10 minutes, up to two below 25, up to three from 25 on.
3. **A superchat could be thanked after the stream was stopped.** The banner stayed up offline and still paid
   double. Thanks now need a stream on air and the banner goes with the stream.
4. **Stream type lost.** Picking Karaoke and then pressing play on the Timer page during the countdown started a
   Study stream. The picked type is now set when the countdown starts.
5. **"Need 3 strawberries" was clipped** in the kitchen's Cook pill. The pill now grows with its text.
6. **Sickness did not hurt the stream.** A glitching Sim still got "Great stream!". Sick now counts as lagging
   ("Glitching on stream...").
7. **Bath and plant leftovers.** The shine badge and "Need a polish!" used a water drop, Polish used soap bubbles:
   both are sparkles now. The rename list was bunny-era (Biscuit, Pebble, Maple, ...): now Sim, Simchan, Clover,
   Pixel, Robo, No.4, Hojo, Kyun.
8. **Generic wording.** "I'm hungry..." -> "Fuel low... feed me!", "No thanks!" -> "Request denied!",
   "Play with me?" -> "Play with me, human?", "Hehe, that tickles!" -> "Hehe, sensors tickle!",
   "Ready to focus?" -> "Ready to go live?", "Something special is happening..." -> "Installing update v2.0...".
9. **Smaller ones.** Stream summary survives a reboot. Study streams show their real XP on the card. Paused break
   shows "BREAK • paused" and tapping her says "Break time~ back soon". Tapping her asleep says "Zzz...". Only one
   first chat bubble. Viewer and fan counts use thousands separators everywhere. Banner text is dark on yellow.
   "Welcome, raiders! +15 fans" matches what is added at that moment. A weak game round no longer cheers. The
   shop footer refreshes when a superchat lands.

Open:

- **Watchdog reset, seen once.** During a scripted loop sending commands every 0.15 s the board stopped for 5 s
  and restarted (`task_wdt`, no backtrace). The stream survived the restart. 57 repeats by the QA pass and 40 more
  on the fixed build did not reproduce it, so the cause is unknown.
- Lowest free heap dipped to about 61 KB once during the QA pass (idle is 108 KB). Not isolated; the screenshot
  path is a suspect.
- Cosmetic, left as is: chat bubbles and a long sub-line can touch the ON AIR sign; dust clouds on Home sit
  partly behind the status chip; the feed list uses the shop backdrop; shop and kitchen show icons without names.

Not covered: sound, the real accelerometer (shake was sent by dev command), a real-time 25-minute stream (the
clock was sped up), battery power, power-off and deep sleep, the first-run and reset flow, and anything on the
CYD board.

For the client to confirm: the stream room, its props and the four stream poses were drawn in code in the
artist's style, not by the artist; the stream types, fan goals (250 to 1,000,000), superchat amounts and chat
lines are our proposals for her persona.
