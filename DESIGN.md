# LUMBIT — design spec (single source of truth for the build)

Device: Waveshare ESP32-S3-Touch-AMOLED-1.75, round 466×466 AMOLED, LVGL 8.4, RGB565 (no swap).
Mockups of every screen: `art/preview/screen_*.png` (pixel-accurate fonts + real sprites). Sprite sheet: `art/preview/sheet.png`.
When this doc and a mockup disagree, **this doc wins**.

---------------------------------------------------------------------------------------------------
## 1. Concept

**Lumbits** are pocket lantern-sprites: round, lantern-blue creatures with a dominant antenna **bulb that glows when you focus**, a warm glowing **belly window**, drooping petal-ears and tiny yellow **glow freckles** (no round blush).
They feed on attention: care keeps them happy, and studying beside them (the study timer) is what makes them grow.
The look is original: no Pokémon/Digimon/Tamagotchi names, silhouettes or palettes are used. The line deliberately avoids yellow/brown bodies, tall pointed ears, round red cheeks and bushy tails.

| Stage | Species | Look | Sprite prefix |
|---|---|---|---|
| 0 Egg | **Glow Egg** | cream egg with lantern-blue spots and a zig-zag band | `egg_` |
| 1 Baby | **Pipli** | round blue dumpling, tiny feet, bulb on a curly stalk | `baby_` |
| 2 Teen | **Lumbit** | lantern body with navy cap-rim, drooping petal ears, glowing yellow belly window, bulb antenna (no tail) | `teen_` |
| 3a Adult (great care + study) | **Sagelume** | big lantern: navy lantern-roof, **star** bulb on top, long hanging petal-tassels, red scholar scarf with gold pin, belly window | `sage_` |
| 3b Adult (relaxed care) | **Dozelume** | wide lavender softie in a navy nightcap; the pom-pom is a dim bulb, sleepy half-lidded eyes | `doze_` |

The pet also has a nickname (default picked at random from `MOCHI, PIP, NOVA, TOFU, BEAN, MOMO, LUMI, KIKI`, which Settings can change).
UI copy uses the nickname. Species names appear on Stats and in evolution text.

---------------------------------------------------------------------------------------------------
## 2. Visual system

### 2.1 Direction
Retro handheld pixel art floating on **true black** (pixels off). There are no full-screen backgrounds or gradients. Colour comes from the
sprites, from thin rim arcs and from small dark-plum "surfaces". Vector UI (arcs, pills, circles) is antialiased LVGL; sprites are
**always nearest-neighbour at integer scale**. Everything sits inside the safe circle **r = 215 around (233,233)**.

### 2.2 UI palette (LVGL `lv_color_hex`)
| Token | Hex | Use |
|---|---|---|
| BG | `000000` | screen background (everywhere) |
| SURF | `1C1426` | chips, buttons, tiles, list rows |
| SURF_HI | `2E2240` | pressed state, centre hubs, ± buttons |
| TRACK | `2A2234` | arc/bar tracks |
| STROKE | `3D2F52` | 2–3 px button borders, inactive page dots |
| TEXT | `FFF6E2` | primary text (warm cream) |
| DIM | `A898BC` | secondary text |
| MUTE | `6E6080` | disabled / tertiary text, dimmed clock |
| INK | `24121F` | text/glyphs on bright buttons |
| FOCUS | `FFE15C` | focus mode, coins, primary accent |
| BREAK | `5EF0D0` | short break, "go/confirm" buttons, hygiene stat |
| LONG | `6F9BFF` | long break |
| HUNGER | `F5A524` | hunger stat |
| HAPPY | `FF7BA0` | happiness stat |
| ENERGY | `8FB4FF` | energy stat |
| DANGER | `FF4D6D` | low stat (<25), sick, warnings, reset |
| XP | `C2E6FF` | XP bar, "+XP" text, evolved-species name |
| BATT_OK | `7BE08A` | battery fill (>20 %; DANGER below) |

Sprite colours live in `art/palette.txt` (40 entries, char → hex). Body ramp `1-4` = lantern blue (`CDEEFF 92CEF5 679FE3 4565B5`). Ink/outline is `24121F` (a dark plum, never pure black, so it reads on black).

### 2.3 Typography
| Role | Font | Notes |
|---|---|---|
| Headings, mode labels, button words (≤ 12 chars, UPPERCASE) | `lv_font_unscii_16` | 16 px per glyph, so budget the width: 10 chars = 160 px |
| Body copy, values, chips, list labels | `lv_font_montserrat_16` | |
| Big values in tiles, result lines | `lv_font_montserrat_20` | |
| Small captions, sub-labels | `lv_font_montserrat_14` / `_12` | 12 px is the minimum on device |
| Clock & timer digits | **pixel digit sprites** `spr_dg_0..9`, `spr_dg_colon` | recolour per mode; ×3 on Home, ×5 on Study |
| `lv_font_unscii_8` | not used for UI | too small on this panel |

The separator is the bullet `"\xE2\x80\xA2"` (U+2022, present in the built-in Montserrat). **Do not use "·" (U+00B7) or "›";
they are missing from the font.** Digit glyphs are 6×10 px (colon 2×10) with 1 px spacing at sprite scale. Total width of "25:00"
is `(4·6+2+4)·scale` (150 px at ×5).

### 2.4 Spacing, shapes, sizes
- 8 px grid. Chips: height 30, radius 15, horizontal padding 14. Tiles/rows: radius 14–16. Primary circular buttons: Ø 68–76; secondary Ø 60; radial menu items Ø 88. Every touch target is **≥ 56 px**; ± buttons are drawn at Ø 40 but use `lv_obj_set_ext_click_area(…, 10)`.
- Borders are 2 px (3 px for radial items). There are no drop shadows. "Glow" is a translucent circle (`opa 25–60`) behind the element.
- Page dots: 4 dots. Inactive ones are Ø 8 STROKE; the active one is a 20×8 pill in TEXT, with 8 px gaps between dots. Centre y = 444 (426 on Study).

### 2.5 Sprites in LVGL
```c
lv_obj_t *img = lv_img_create(parent);
lv_img_set_src(img, &spr_teen_idle_0);
lv_img_set_antialias(img, false);          // nearest neighbour
lv_img_set_zoom(img, 256 * 5);             // integer scales only: 1,2,3,4,5
lv_img_set_size_mode(img, LV_IMG_SIZE_MODE_REAL); // object size = zoomed size (correct hit area)
lv_obj_align(img, LV_ALIGN_CENTER, cx - 233, cy - 233);
```
- **Coordinates in this doc are element CENTRES in screen space** (0..465), unless a rect is given as x,y,w,h (top-left).
- White UI glyphs (`g_*`, `dg_*`) are recoloured with `img_recolor` + `img_recolor_opa = LV_OPA_COVER`.
- Lights-off dimming: pet `img_recolor = 0B0B2A`, `img_recolor_opa = 150`. Evolution silhouette: recolour `FFF6E2` at COVER.
- Pet scale: Home ×5 (160 px), Study ×4, Stats/Play/dialogs ×3. Icons are ×2 (32 px) in UI and ×3 (48 px) in menus. Foods are ×4 in the picker and ×3 in the eat animation.
- Animate only by swapping `src` (2–8 fps) and moving the object, which is cheap. Avoid per-frame zoom/rotation animations on the pet.

---------------------------------------------------------------------------------------------------
## 3. Navigation

```
          swipe ←/→ (lv_tileview, one row, no wrap)
 [0 STATS] ⇄ [1 HOME] ⇄ [2 STUDY] ⇄ [3 SETTINGS]        boot → HOME (or HATCH if egg)
                │
                ├─ tap CARE button ─► CARE radial overlay ─► FEED picker ─► eat anim ─► HOME
                │                                         ├► PLAY game ─► result ─► HOME
                │                                         ├► CLEAN anim / LIGHTS toggle / MEDS anim
                │                                         └► STUDY (jumps to tile 2)
                └─ tap pet = pet it (♥ pop, +2 happy, 30 s cooldown; while sleeping = nothing)
 Global overlays (any tile): EVOLVE, HATCH, ALERT (neglect/sick), SESSION DONE, RUN-AWAY farewell
```
- Overlays are full-screen children of `lv_layer_top()` with a black backdrop (opa 140–255). **Close** them by tapping the centre hub or the ✕, or by swiping down. While an overlay is open, tileview scrolling is disabled.
- When a timer phase ends on another tile, auto-scroll to STUDY (anim on) and show the overlay.
- The display sleeps after 60 s idle (brightness 0); a tap or shake wakes it. During FOCUS it dims to 20 % after 30 s instead and keeps refreshing at 1 fps.
- **Shake** (IMU, > 1.8 g for 3 samples): on Home it gives a "Wheee!" hop, +2 happy, with a 2 min cooldown. While sleeping it wakes the pet grumpy (−5 happy).

---------------------------------------------------------------------------------------------------
## 4. Screens

Mockups: `art/preview/screen_<name>.png`. Each sub-section lists the elements as `centre (x,y) · size · style`.

### 4.1 HOME (tile 1): `screen_home.png`, states in `states_home.png`
| Element | Spec |
|---|---|
| Clock | digit sprites ×3, TEXT, centre (233,58), 24 h "HH:MM", colon blinks 1 Hz |
| Coins | `ic_coin` ×1 at (172,92) + Montserrat16 value left-aligned at x=184 |
| Battery | 22×12 outline (2 px, radius 3) at x=252,y=86 + 3×6 nub; fill BATT_OK/DANGER proportional; "87%" Montserrat16 at x=282 |
| Timer chip (replaces coins+battery while a study phase runs) | pill 124×28 at (233,92), SURF + 2 px border in the mode colour, `ic_study` ×1 + "18:14" Montserrat16 in the mode colour; tap → STUDY |
| Stat arcs | 4 × `lv_arc`, Ø 436 (radius 218), width 10, rounded, track TRACK. hunger 200°→240°, happy 120°→160°, energy 300°→340°, clean 20°→60° (LVGL angles, 0 = 3 o'clock, clockwise). Indicator grows from the start angle. Colour = stat colour; DANGER when < 25 |
| Stat icons | ×2 at radius 184 on each arc mid-angle: hunger `ic_food` (95,117), happy `ic_heart` (95,349), energy `ic_bolt` (371,117), clean `ic_drop` (371,349). When < 25: red Ø 10 badge at icon +(13,−13) and the icon pulses opa 255↔120 at 1 Hz |
| Ground shadow | ellipse 110×14 SURF at (233,300) |
| Pet | ×5 (160×160) centred (233,222); idle animation per §5 |
| Poops | `ic_poop_0/1` ×3, alternate frames at 1 Hz; slots (104,282), (362,282), (66,236) |
| Status chip | pill h30 at (233,334), SURF, icon ×1 + Montserrat16 in the state colour; hidden when there is nothing to say |
| CARE button | Ø 68 at (233,392), SURF, 3 px STROKE border, `ic_heart` ×2; pressed → SURF_HI + scale 0.94 |
| Page dots | y 444, active = 1 |

**Status chip priority & copy** (first match wins; `{N}` = nickname):
| State | Condition | Icon | Colour | Text |
|---|---|---|---|---|
| asleep | lights off | — | `8F86B0` | `Sleeping • lights off` |
| sick | `sick` | `ic_sick` | DANGER | `{N} feels sick` |
| neglect | neglectHours ≥ 12 | `ic_warn` | DANGER | `{N} feels lonely...` |
| hungry | hunger < 25 | `ic_food` | HUNGER | `I'm hungry...` |
| dirty | poops ≥ 2 or hygiene < 30 | `ic_drop` | CLEAN | `It's getting messy!` |
| sleepy | energy < 20 or (22:00–07:00 and lights on) | `ic_sleep` | ENERGY | `{N} is sleepy` (CARE button pulses) |
| sad | happy < 25 | `ic_heart_empty` | HAPPY | `Play with me?` |
| studying | timer in FOCUS | `ic_study` | FOCUS | `Focusing with you` |
| feedback | 2.5 s after an action | action icon | action colour | e.g. `Yum! +40 food`, `Scrub scrub!`, `So fresh!`, `Feeling better!`, `Good night!` |

**Pet pose priority on Home**: asleep → `sleep_0/1`; action animation running; sick → `sick`; FOCUS running → `study_0/1`; hunger < 25 or happy < 25 → `sad`; otherwise idle.

**Lights off** (`screen_home_sleep.png`): arcs and stat icons at opa 70, clock + info row in MUTE, pet sleep frames recoloured (§2.5),
`ic_zzz` ×3 at (318,140) and ×2 at (352,102) float up 30 px and fade over 2 s, looping with a 1 s stagger. The CARE button shows `ic_light`.
Any tap on Home opens CARE.

### 4.2 CARE radial menu (overlay): `screen_care.png`
- Backdrop: black opa 150 over Home (pet visible at opa 60).
- 6 items, each Ø 88 on a radius-148 ring, SURF fill, 3 px ring in the item colour, icon ×3 at (cx, cy−8), label Montserrat12 at (cx, cy+28):

| Angle | Centre | Item | Icon | Ring | Action |
|---|---|---|---|---|---|
| −90° | (233,85) | FEED | `ic_feed` | HUNGER | open FEED picker |
| −30° | (361,159) | PLAY | `ic_play` | BREAK | start PLAY (disabled if asleep/sick/energy < 10) |
| 30° | (361,307) | CLEAN | `ic_clean` | `8FD0FF` | clean anim, removes poops, hygiene = 100 |
| 90° | (233,381) | LIGHTS | `ic_light` | FOCUS | toggle lights / sleep |
| 150° | (105,307) | MEDS | `ic_med` | DANGER | give medicine (disabled unless sick) |
| 210° | (105,159) | STUDY | `ic_study` | FOCUS | close menu, scroll to STUDY |

- Disabled items render at opa 90 with a MUTE label; tapping one shakes it (±6 px, 3×) and the hub shows the reason (`Too sleepy`, `Not sick`, `Asleep`).
- Centre hub: Ø 104 SURF_HI; "CARE" unscii16 at (233,217); `g_close` ×2 DIM at (233,251). Tap the hub to close.
- Open animation: backdrop fade 150 ms; items pop from zoom 0.6 → 1.0 (`lv_anim_path_overshoot`, 220 ms, 30 ms stagger clockwise from FEED).

### 4.3 FEED picker (overlay): `screen_feed.png`
4 food bubbles, each Ø 116 on a radius-138 ring: Sunberry −135° (135,135), Rice Bun −45° (331,135), Puff Cake 45° (331,331), Star Cookie 135° (135,331). Each has SURF fill, 3 px STROKE border (FOCUS when selected), food ×4 at (cx, cy−12) and a price at (cx, cy+34) ("FREE" in BREAK, or `ic_coin` + number in FOCUS).
The two-step flow is: tap a food to select it, and the hub (Ø 120, SURF_HI) shows the name (Montserrat14) at y 203 and the effect (Montserrat12 DIM) at y 223, plus an **EAT** pill
80×34 in FOCUS with "EAT" unscii16 INK at (233,260). With nothing selected, the hub shows "FEED" and the coin balance. Unaffordable foods are drawn at opa 90; tapping one shakes it and shows `Need {n} coins`.
Tapping EAT closes the overlays and plays the eat animation (§5).

### 4.4 PLAY: "Glowbug Catch" (overlay): `screen_play.png`, `screen_play_result.png`
- Full-ring countdown: `lv_arc` Ø 444, width 8, TRACK; the BREAK indicator shrinks from 270° clockwise over **20 s**.
- HUD: `ic_glowbug_0` ×2 at (203,64) + "x 7" unscii16 at (247,64); seconds left Montserrat14 DIM at (233,92).
- Pet ×3 at (233,370) cheering. It shows `happy` for 400 ms after every catch, otherwise idle.
- Glowbugs: ×4 sprites (64 px) with a Ø 70 halo (FOCUS opa 28), and wing frames 0/1 alternate every 150 ms. They spawn at random spots inside r ≤ 150 of (233,215), at least 80 px from other bugs and the HUD. One spawns every 700 ms, with at most 3 alive. Each lives 1600 ms, dropping to 900 ms by the end, and fades out over its last 300 ms. Hit radius 44 px. A catch shows a sparkle ×3 at the spot for 300 ms with a short "pip" sound.
- The result card is a circle Ø 380, SURF with a 3 px STROKE border. It shows pet `happy` ×4 at (233,128), the title at (233,210) (`GREAT CATCH!` for ≥ 10, `NICE!` for 5–9, `GOOD TRY!` below that) in FOCUS, and "`{n} glowbugs`" in Montserrat20 at (233,244).
Below that are the rewards at y 280 (`ic_heart` +happy, `ic_coin` +coins), then the buttons AGAIN (SURF_HI, 120×56 at x 103..223, y 318) and DONE (BREAK fill, INK text, x 243..363).

### 4.5 STUDY (tile 2), the headline feature: `screen_study_*.png`
| Element | Spec |
|---|---|
| Progress ring | `lv_arc` Ø 444 (r 222), width 14, track TRACK (full 360°), indicator from 270° clockwise = elapsed fraction of the current phase; colour by mode. No knob part. |
| Comet head | at the indicator end, radius 215: Ø 30 glow (mode colour, opa 60) + Ø 18 mode colour + Ø 8 TEXT core |
| Cycle pips | 4 × Ø 10 at y 46, x = 206 + 18·i. Done = FOCUS filled; current = FOCUS 2 px ring + opa 70 fill (pulses); upcoming = STROKE |
| Mode label | unscii16 at (233,72): `READY?` DIM · `FOCUS` FOCUS · `PAUSED` DIM (blinks 1 Hz) · `BREAK` BREAK · `LONG BREAK` LONG |
| Pet | ×4 at (233,154). READY = idle, FOCUS = `study_0/1` (800 ms each, bulb rays), PAUSED = `idle_1`, BREAK = `eat_0/1` slow (snack time), LONG BREAK = `sleep_0/1` |
| Time | digit sprites ×5 at centre (233,252), "MM:SS" remaining. TEXT; MUTE while paused (blinks with the label) |
| Sub-line (y 305) | READY: preset chip 140×30 SURF + 2 px STROKE, "25 / 5 • x4" Montserrat14 DIM, tap cycles presets. FOCUS/PAUSED: `Session 2 of 4`. BREAK: `Stretch & sip water` (rotate: `Look far away for 20 s`, `Roll your shoulders`). LONG: `4 sessions done!` |
| Controls (y 352) | Reset Ø 60 SURF + 2 px STROKE at x 145 (`g_reset` ×2 DIM). Primary Ø 76 at x 233, filled in the mode colour, with `g_play`/`g_pause` ×3 INK. Skip Ø 60 at x 321 (`g_skip` ×2 DIM) |
| Today line (y 400) | `ic_flame` ×1 at x 167 + streak Montserrat16 TEXT + "• 50 min today" Montserrat14 DIM |
| Page dots | y 426, active = 2 |

**Timer state machine** (`TimerState`: IDLE, FOCUS, PAUSED, BREAK, LONG_BREAK, DONE):
- IDLE → (▶) FOCUS. FOCUS ⇄ (❚❚/▶) PAUSED. Reset (↺) from FOCUS/PAUSED goes to IDLE. If ≥ 5 min had elapsed, the pet shows `sad` for 3 s, `Next time!` appears, and happy −3. There are no other penalties.
- FOCUS end → DONE overlay (4 s, or tap) → BREAK. Every `longEvery`-th session it goes to LONG_BREAK instead. Breaks auto-start when "Auto breaks" is on (default); otherwise it waits in IDLE showing the break preset.
- BREAK/LONG end → chime → IDLE with the next session index (focus never auto-starts). After a long break the cycle pips reset.
- Skip (⏭): in FOCUS it asks for confirmation ("Skip session? No rewards" with Skip/Keep). In BREAK it ends the break.
- Time base is RTC epoch seconds (`phaseEndEpoch`), so the timer survives page switches, screen sleep and reboot (resumes if not yet expired, otherwise completes on boot).
- **Presets** (tap chip): `25/5 x4` (default) → `50/10 x2` → `15/3 x4` → `Custom` (values from Settings). Long break = Settings value (default 15).

**SESSION DONE overlay** (`screen_study_done.png`): full ring in FOCUS, sparkles (`ic_sparkle` ×3/×2 at (92,190), (374,176), (84,276), (384,270), (128,120), (338,118)) twinkling at random 300 ms,
"SESSION DONE!" unscii16 FOCUS at (233,80), pet `happy` ×4 hopping at (233,170), the session length digits ×3 FOCUS at (233,266),
and a rewards pill 240×40 SURF at (233,322): "+25 XP" XP colour, `ic_coin` "+5" FOCUS, `ic_heart` "+10" HAPPY. Below it is the button "BREAK 5:00" (180×52, BREAK, unscii16 INK) at (233,382). Plays the "level" jingle.
When a set completes (session == longEvery) it also shows a `ic_trophy` toast: `Set complete! +20 XP +10 coins`.

### 4.6 STATS (tile 0): `screen_stats.png`
Vertical scroll container (clip to circle; content padding 36 top). The first screen:
- Pet ×3 (current pose) at (233,86); nickname unscii16 TEXT at (233,146); `Lumbit • Teen • Day 3` Montserrat14 DIM at (233,167).
- XP bar: 240×12 at x 113, y 182, radius 4, TRACK / XP fill; caption Montserrat12 DIM at (233,207): `230 / 400 XP • adult in ~1 day` (or `max level` as an adult).
- 6 tiles (2 cols × 3 rows), each 128×50 radius 14 SURF, at x ∈ {103, 237} and y ∈ {226, 282, 338}. Each has an icon ×2 at (x+22, y+25), a value in Montserrat20 TEXT at (x+42, y+18) and a label in Montserrat12 DIM at (x+42, y+37):
  `ic_timer` focus total "12h 30m" · `ic_flame` study streak "5 days" · `ic_heart` care score "86%" · `ic_trophy` sessions "42" · `ic_food` weight "14 g" · `ic_sick` times sick "0".
- Scroll down: "CARE LOG" unscii16, then the last 8 events as rows (Montserrat14), e.g. `14:02  Ate Rice Bun`, `13:30  Focus 25 min`, `09:10  Cleaned up`, `Yesterday  Got sick`. Then "TODAY": focus minutes, sessions, best streak, coins earned. Then "PAST PETS": name, form, days lived, and how it left ("evolved / wandered off / reset").
- Page dots y 444, active = 0 (dots stay fixed, they are not part of the scroll).

### 4.7 SETTINGS (tile 3): `screen_settings.png`, `screen_settings_reset.png`
Title "SETTINGS" unscii16 at (233,60). Scroll list x 83, w 300, from y 88; rows h 60, radius 16, SURF, 8 px gap, scroll snap to row starts, 30 px bottom fade (black gradient), scrollbar hidden.
Each row has an icon ×2 at (x+26, cy) and a label in Montserrat16 TEXT starting at x+50. The control types are:
- Slider (label above at y+18, track 230×8 at y+36, BREAK/FOCUS indicator, Ø 22 TEXT knob)
- Switch (60×30, BREAK on / TRACK off)
- Stepper (Ø 40 SURF_HI `g_minus` and `g_plus` ×1 at x 263 / 361, value Montserrat14 at x 312)

| # | Row | Icon | Control | Range / default |
|---|---|---|---|---|
| 1 | Brightness | `ic_sun` | slider | 1–5 → 20/40/60/80/100 %, default 3 |
| 2 | Sound | `ic_note` | switch | on |
| 3 | Focus | `ic_timer` | stepper | 5–90 min, step 5, 25 |
| 4 | Break | `ic_sleep` | stepper | 1–20 min, 5 |
| 5 | Long break | `ic_flame` | stepper | 5–40 min step 5, 15 |
| 6 | Long every | `ic_coin` | stepper | 2–6 sessions, 4 |
| 7 | Auto breaks | `ic_play` | switch | on |
| 8 | Name | `ic_heart` | tap = next name from the list | random |
| 9 | Reset pet | `ic_warn` | danger row (`3A1020` fill, 2 px DANGER border): **hold 3 s**, and a darker `6A1A30` bar fills left→right while holding; then a confirm dialog "Start over with a new egg?" with Cancel/Reset | — |
| — | footer | — | Montserrat12 MUTE `Lumbit v1.0 • ESP32-S3` | — |
Changing rows 3–6 updates the "Custom" preset (and the active preset if it is Custom).

### 4.8 HATCH (overlay, stage 0): `screen_hatch.png`
"GLOW EGG" unscii16 FOCUS at (233,92). A glow circle Ø 220 FOCUS opa 16 at (233,210) sits behind the egg ×5 at (233,210), with a shadow at (233,290).
The egg wobbles `egg_0` ↔ `egg_1` every 400 ms (faster when tapped). At ≥ 70 % progress it shows `egg_crack`. Copy: `Something's moving inside!` (Montserrat16) / `Tap to keep it warm` (14 DIM).
Progress bar 160×10 at y 384 (TRACK/FOCUS). Hatch sequence: `egg_hatch` for 600 ms, then a full-screen TEXT flash fading over 300 ms, then baby `happy` + sparkles + "IT'S A PIPLI!" + `Say hi to {N}` → Home.

### 4.9 EVOLVE (overlay): `screen_evolve_flash.png`, `screen_evolve.png`
16 ray wedges (8° wide, radius 230, white opa 22 during the flash and FOCUS opa 26 on reveal) rotate at 20°/s.
1) 0–3.5 s: the old form ×5 at (233,200) as a TEXT silhouette, swapping with the new form's silhouette at 300 → 150 → 80 ms intervals. Copy: "WHAT?!" unscii16 at (233,330) and `{N} is evolving!` Montserrat16 DIM at (233,358).
2) White flash for 200 ms.
3) The new form `happy` in full colour with sparkles, a glow circle and "CONGRATS!" FOCUS. Then `{N} grew into` (Montserrat16) and the species in XP colour (unscii16 at (233,384)). Tap continues.

### 4.10 ALERT dialog (overlay): `screen_alert.png`
Backdrop black opa 140. A circle panel Ø 372 SURF with a 3 px border in the alert colour holds: pet ×3 at (233,118) (sad/sick) with `ic_warn` ×2 at (307,96); title unscii16 (≤ 15 chars) at (233,182); body Montserrat14 TEXT with 4 lines max, centre y 214 + 20·i;
the primary pill 180×56 (radius 28) at y 310; and a caption Montserrat12 DIM at (233,386).
Uses:
- neglect 12 h / 36 h: `{N} NEEDS YOU` / `…may wander off to find a cozier home.` / `CARE NOW` → CARE
- runaway: border MUTE, egg ×3, `{N} WANDERED OFF` / `{N} went looking for a cozier home. It left a Glow Egg behind for you.` / `NEW EGG`
- reset confirm
- skip session confirm (two pills 120×56)

### 4.11 Care animations on Home (`screen_eat.png`, `screen_clean.png`)
- **Eat**: food ×3 at (325,262), beside the mouth. The pet alternates `eat_0`/`eat_1` every 250 ms for 6 chomps while the food goes `_0` → `_1` → `_2` → hidden every 2 chomps. Then `happy` for 800 ms, an `ic_heart` ×2 pops at (141,158) and floats up 40 px while fading, and the chip shows feedback.
- **Clean**: `ic_sponge` ×4 sweeps from x 60 → 406 at y 276 over 1.2 s, bobbing ±6 px. Poops it passes vanish with an `ic_sparkle` ×2 burst. Then the pet is `happy` and the chip reads `So fresh!`.
- **Medicine**: `ic_med` ×3 flies to the mouth (400 ms), followed by `eat_0` ×2, then `sick` → `happy` and `Feeling better!` (or `One more dose...`).
- **Lights**: a 300 ms fade to the lights-off look, chip `Good night!`. Lights on fades back, and the pet `blink`s twice.
- **Pet tap**: `happy` hop (y −12 px, 180 ms ease-out, back 180 ms) and a heart pop.
- **Refusal** (fed while full, or medicine while healthy): the pet shakes its head (x ±4 px, 3×), chip `No thanks!`.

---------------------------------------------------------------------------------------------------
## 5. Pet animation timing
| Pose set | Frames | Timing |
|---|---|---|
| idle | `idle_0` ↔ `idle_1` | 500 ms each; insert `blink` (120 ms) every 3–5 s (random) |
| happy | `happy` + hop | 2 hops × 360 ms |
| sad | `sad` | static; every 4 s show `idle_1` for 300 ms (sigh) |
| sleep | `sleep_0` ↔ `sleep_1` | 1000 ms each + floating zzz |
| eat | `eat_0` ↔ `eat_1` | 250 ms |
| study | `study_0` ↔ `study_1` | 800 ms (page flip) |
| sick | `sick` | static; shiver x ±2 px for 200 ms every 2 s |
| egg | `egg_0` ↔ `egg_1` | 400 ms (200 ms when tapped) |
Use one `lv_timer` (50 ms) as an animation clock, and only call `lv_img_set_src` when the frame changes.

---------------------------------------------------------------------------------------------------
## 6. Game rules

All stats are floats 0–100 unless noted. Decay runs on a 1-minute tick: `stat -= rate_per_hour/60 × FAST`.
Elapsed time comes from the RTC epoch. On boot, apply missed time **capped at 8 h** of decay (gentle) and simulate poops/sickness for that window.

| Stat | Start | Awake decay | Asleep | Notes |
|---|---|---|---|---|
| hunger (fullness) | 70 | −4 /h | −1.5 /h | 0 = starving |
| happy | 70 | −3 /h; −1 /h extra per poop on screen; ×2 when sick | −1 /h | |
| energy | 80 | −5 /h | **+15 /h** | at 0 with lights on: the pet dozes off on its own (lights stay on, happy −5) |
| hygiene | 100 | −1 /h; −2 /h per poop | same | −15 instantly when a poop appears |
| weight (g) | 5 baby / 12 teen / 22 adult | | | ≥ 1.5× base = chubby (energy decay ×1.25); ≤ 0.7× base = thin (happy decay ×1.25) |
| careScore | 50 | each hour moves 10 % toward avg(hunger,happy,energy,hygiene) | | −8 per care mistake |
| xp, coins | 0 | | | coins capped at 999 |

**Foods**
| Food | Sprite | Cost | Effect | Notes |
|---|---|---|---|---|
| Sunberry | `food_berry_*` | free | hunger +25, happy +2, weight +1 | |
| Rice Bun | `food_bun_*` | free | hunger +40, energy +5, weight +2 | 50 % chance of a poop 45 min later |
| Star Cookie | `food_cookie_*` | 5 coins | happy +20, hunger +10, weight +2 | treat |
| Puff Cake | `food_cake_*` | 12 coins | happy +35, hunger +15, weight +4 | treat |
- If hunger ≥ 95, meals are refused ("No thanks!"). 3 treats within 2 h → stomach ache (`sick`, reason "too many sweets").
- Feeding a meal gives +1 XP.

**Other care**
- Play (Glowbug Catch): happy +min(30, 3×caught), coins +caught/3, energy −10, hunger −5, weight −1, XP +3. Needs energy ≥ 10, awake and not sick.
- Clean: removes all poops, hygiene = 100, XP +2.
- Pet tap: happy +2, with a 30 s cooldown.
- Medicine: cures sickness. It takes 2 doses if sick for > 12 h. Each dose gives happy −3 (bitter!) and XP +2 when cured. Given while healthy, the pet refuses.
- Lights off: the pet sleeps. Night is 22:00–07:00; the pet is "sleepy" from 22:00. At 07:00, if the lights are still off, it wakes on its own (no penalty).
  If woken early with energy < 50, it is grumpy (happy −5). If the lights are left on at night for > 1 h, that counts as a care mistake.

**Poop**: one appears every 3–5 h awake (random), and none while asleep. Max 3 on screen. A 4th poop instead gives hygiene −15 and +1 "mess" counter.

**Sickness** (checked hourly, at most one roll per trigger):
- poops ≥ 3 for ≥ 2 h: 50 %
- hygiene < 20: 25 %
- hunger = 0 for ≥ 4 h: 30 %
- treats: see above
While sick, the pose is `sick`, play is disabled, treats are refused, and happy decay is ×2. `timesSick++`.

**Care mistakes** (each −8 careScore, logged): hunger or happy at 0 for 60 min; sick untreated 6 h; 3 poops for 6 h; lights on at night > 1 h. Each condition counts once per occurrence.

**Neglect / running away (gentle, never silent)**: `neglectHours` accumulates while (hunger = 0 and happy < 10) or (sick for > 24 h).
- At 12 h and 36 h: ALERT dialog + warning chime + status chip.
- At 48 h: the run-away farewell dialog. The pet record is saved to "past pets", and a new Glow Egg starts.
- `neglectHours` resets to 0 once hunger > 30 and happy > 30 and the pet is not sick.
- There is no death. Offline catch-up can never trigger run-away by itself (catch-up is capped at 8 h, and run-away also requires the device to have shown both warnings).

**Evolution**
| From → To | Condition |
|---|---|
| Egg → Pipli | 3 min after the egg appears; each tap on the egg = +3 s (max 1 tap/s) |
| Pipli → Lumbit | age ≥ 24 h **and** xp ≥ 60 |
| Lumbit → adult | age ≥ 72 h **and** xp ≥ 300. **Sagelume** if careScore ≥ 70 **and** focus minutes logged as a teen ≥ 150; otherwise **Dozelume** |
- Evolution never happens while asleep, sick, or during FOCUS. It waits until the next time Home is shown.
- XP: completed focus = +1 per minute; set bonus +20; meal +1; play +3; clean +2; cure +2.
- Adults keep earning xp (shown as "max level", used for the trophy count).

**Study rewards** (completed FOCUS of L minutes):
- XP +L
- coins +floor(L/5)
- happy +10, hunger −5, energy −5
- `todayFocusMin += L`, `todaySessions++`, `totalFocusMin += L`, `teenFocusMin += L` (if teen)
- Every `longEvery` sessions: +20 XP, +10 coins.
- A finished break gives energy +5.
- During FOCUS the pet's stats decay at 50 % (it's studying with you), and poops and sickness rolls are paused.
- **Streak**: a day counts if ≥ 1 focus session was completed. If yesterday had none, the streak resets to 0 at the first midnight rollover (`bestStreak` is kept).
- Today counters reset at local midnight (RTC).

**Persistence** (Preferences namespace `lumbit`): save all stats, stage/form, counters, settings, timer phase + `phaseEndEpoch`, care log (ring of 8), and past pets (max 5). Save every 60 s, on every action, and on phase change.

---------------------------------------------------------------------------------------------------
## 7. Sound (speaker, if available; all respect Sound on/off)
Each event is a short square-wave beep pattern:
- tap: 1 × 2 kHz, 15 ms
- eat: 3 rising chirps
- happy: 2 notes up
- poop: 1 low note
- sick: 2 notes down
- focus done: 5-note jingle C-E-G-C-E
- break done: 3 soft notes
- evolve: 8-note arpeggio
- warning: 3 × 880 Hz
- catch: 1 × 3 kHz, 20 ms

---------------------------------------------------------------------------------------------------
## 8. Dev / QA serial commands (handled by the app handler from `devhook.h`)
Reply `OK <detail>` or `ERR <reason>`. Commands are case-insensitive and must work on any screen.
| Command | Effect |
|---|---|
| `SCREEN <home\|stats\|study\|settings\|care\|feed\|play\|result\|hatch\|evolve\|alert\|runaway\|done\|reset>` | jump to a tile or open that overlay with representative data (`done` = SESSION DONE overlay) |
| `SET <hunger\|happy\|energy\|hygiene\|weight\|xp\|coins\|care\|age_h\|neglect_h\|streak\|today_min\|sessions> <v>` | set a stat (clamped) and refresh the UI |
| `STAGE <0-4>` | 0 egg, 1 Pipli, 2 Lumbit, 3 Sagelume, 4 Dozelume (instant, no cutscene) |
| `EVOLVE` | run the evolution cutscene to the next stage now (branch from current rules) |
| `HATCH` | finish the egg now (plays hatch) |
| `POSE <idle\|blink\|happy\|sad\|sleep\|eat\|study\|sick>` | force the pet pose for 10 s |
| `ANIM <eat\|clean\|med\|pet\|refuse>` | play that care animation |
| `POOP [n]` / `CLEAN` | add n poops (default 1, max 3) / clean |
| `SICK <0\|1>` | set sickness |
| `SLEEP <0\|1>` | lights off/on |
| `FEED <berry\|bun\|cookie\|cake>` | feed directly (ignores coins) |
| `FAST <n>` | time multiplier for decay/age/poop/timers (1–3600). `FAST 1` = normal |
| `TIMER <start\|pause\|resume\|reset\|skip\|done\|focus\|break\|long\|idle>` | drive the study state machine (`done` = finish the current phase now) |
| `TIMER SEC <n>` | set the remaining seconds of the current phase |
| `PRESET <25\|50\|15\|custom>` | choose a preset |
| `TIME <HH:MM>` | set the RTC wall clock (test night/sleepy/midnight rollover) |
| `ALERT <neglect\|runaway\|none>` | show the warning or run-away dialog |
| `GAME <start\|end> [score]` | start Glowbug Catch / end it now with a score |
| `NAME <text>` | set the nickname (≤ 8 chars, uppercase) |
| `BRIGHT <1-5>` / `SOUND <0\|1>` | settings |
| `STATE` | one-line JSON dump: `{"stage":2,"form":"teen","hunger":..,"happy":..,"energy":..,"hygiene":..,"weight":..,"xp":..,"coins":..,"care":..,"sick":0,"asleep":0,"poops":0,"age_h":..,"neglect_h":..,"timer":"FOCUS","remain":1094,"session":2,"today_min":50,"streak":3,"screen":"study"}` |
| `SAVE` / `LOAD` / `RESET` | persist now / reload / new egg (+ clear stats, keep settings) |
| `WIPE` | factory reset (all prefs) |

---------------------------------------------------------------------------------------------------
## 9. Assets (`tamagotchi/sprites.h`, generated)
Every sprite is a `const lv_img_dsc_t spr_<name>`. Helpers:
- `spr_pet[PET_FORM_BABY|TEEN|SAGE|DOZE][POSE_IDLE_0 … POSE_SICK]`
- `spr_digits[10]`

**Creatures (32×32)** come in 4 forms (`baby`, `teen`, `sage`, `doze`), each with these 12 poses:
`idle_0 idle_1 blink happy sad sleep_0 sleep_1 eat_0 eat_1 study_0 study_1 sick` (e.g. `spr_sage_study_1`).
The egg has 4 frames: `egg_0 egg_1 egg_crack egg_hatch`.

**Icons (16×16, full colour)**:
- `ic_feed ic_play ic_clean ic_light ic_med ic_study ic_timer ic_stats ic_settings ic_home`
- `ic_heart ic_heart_empty ic_coin ic_zzz ic_sparkle ic_flame ic_bolt ic_drop ic_food ic_sick ic_warn ic_trophy ic_note ic_sun`
- `ic_poop_0 ic_poop_1 ic_glowbug_0 ic_glowbug_1 ic_sponge`

**UI glyphs (16×16, white, recolour)**: `g_play g_pause g_reset g_skip g_close g_check g_plus g_minus g_back g_mute`.

**Foods (16×16)**: `food_berry_0..2 food_bun_0..2 food_cookie_0..2 food_cake_0..2` (`_0` whole, `_1` bitten, `_2` almost gone).

**Digits (6×10, colon 2×10, white)**: `dg_0 … dg_9 dg_colon`.

The pixel data totals 115 sprites and about 200 KB of flash (const). Keep `LV_IMG_CACHE_DEF_SIZE 0` (built-in images are not cached anyway).

## 10. Art pipeline
- `art/palette.txt`: char → hex. `art/{creature,icon,food,digit}/*.txt`: one char per pixel, `.` = transparent. **These files are the source of truth.**
- `tools/make_art.py`: the seed generator that produced the txt files (shaded primitives + face/prop stamps for creatures; hand-drawn icons, auto-outlined). Re-running it overwrites hand edits.
- `tools/gen_sprites.py` → `tamagotchi/sprites.{h,c}`. Run after any art change: `~/.venvs/esp/bin/python tools/gen_sprites.py`.
- `tools/preview_sprites.py [sheet|screens|all]` → `art/preview/sheet.png` + `screen_*.png` (uses `tools/artlib.py` and `tools/mockups.py`, rendering text with the real LVGL font bitmaps).
