# SIM'S STUDIO: design spec

Device: Waveshare ESP32-S3-Touch-AMOLED-1.75, round 466x466 AMOLED, capacitive touch, IMU, RTC, PMU, ES8311 audio.
Firmware: `tamagotchi/` (Arduino, LVGL 8.4, RGB565 without byte swap). A port for the 320x240 "Cheap Yellow Display"
lives in `cyd_tamagotchi/` (section 11).

This document describes the firmware as it is built today. The code is the source of truth: when a number or a
string here differs from the code, the code is right and this document must be corrected. On-screen strings are
quoted exactly as the code prints them. `{N}` stands for the nickname in Title case ("Sim").

---------------------------------------------------------------------------------------------------
## 1. Concept and persona

A virtual pet for the client character **Sim Chan**: a robot student (student no. 4 of Hojo Academy) who streams and
wants to "rule humanity" by winning fans. You look after her (food, polish, sleep, medicine), and you study next to
her. The focus timer (pomodoro) is her stream: every finished focus session is a finished stream that brings fans,
coins, fan mail and sometimes superchats and a raid.

Persona facts the game is built on (from her public channel page): a robot VTuber, clover motif, streams of karaoke,
shooters, puzzle games, gacha, cooking (including "fried beef") and free talk. She greets viewers with "nice to meet
you", teases, and jokes about a "day of ruling humanity" and "moe moe kyun".

| Area | How the game shows it |
|---|---|
| Name | Default name `SIM`, shown as "Sim". Rename in Settings cycles `SIM, SIMCHAN, CLOVER, PIXEL, ROBO, NO.4, HOJO, KYUN`. Pronoun in copy: "she". |
| Robot wording | Sleeping is "Recharging", tired is "low battery", sick is "glitching", medicine ends with "Bug patched!", the bath is a polish ("Shiny chrome!"), dirt is dust. |
| Two forms | "Robot v1.0" (little) and "Robot v2.0" (grown). Growing up is an upgrade: "Upgrade done. Next: rule humanity". |
| Leaving | A neglected Sim powers down and goes back to Hojo Academy. A freshly booted Sim takes over the channel. Earlier ones are listed as "Past versions". |
| Voice | Boot wave and going live: "Nice to meet you!". Pat: "Moe moe kyun~". Thanking a superchat: "Thanks, human! +N". |
| World domination | The Studio counts "Humans conquered: N". Fan goals answer "N fans! Rule day nears". With every goal reached the page says "Humanity is yours!". |
| Fried beef | Frying beef burns it half the time: "Yuck! I burnt it again!". The clip goes viral (+5 fans). |
| Clover | A lucky clover target in Aim, clovers for raiders, a clover neon sign in her stream room. |

Text is English only: the built-in Montserrat fonts have no Vietnamese diacritics.
Wording still to be confirmed with the client: the robot terms, the "rule humanity" lines, "Moe moe kyun~" and
cupcakes as the karaoke reward.

---------------------------------------------------------------------------------------------------
## 2. Visual system

### 2.1 Direction
- Every page is a round picture: a **scene disc** (396x396 at (35,35), radius 198, centre (233,233)) inside a
  **cream frame ring** (Ø408, 6 px, `FFF4DE`).
- Outside the frame is the **true-black rim** (AMOLED pixels off). It holds the thin stat arcs, the timer ring and the
  page dots.
- The character and her rooms are **pixel art**, kept at native resolution and scaled by whole pixels only.
- Icons, vector food items, UI glyphs and the clock digits are smooth storybook-style sprites with a dark ink
  outline. LVGL shapes (buttons, chips, pills) use a 2 or 3 px ink border so they match.
- Scenes are static pictures. Only small things move: the character, chips, hearts, coins, chat bubbles.

### 2.2 Palette (`ui.h`)
| Token | Hex | Use |
|---|---|---|
| BG | `000000` | rim outside the frame |
| INK | `2A1E1B` | outlines, borders, primary text on light surfaces |
| PAPER | `FFF4DE` | frame ring, chips, buttons, panels, the Timer / Stats / Settings / Kitchen discs |
| PAPER2 | `F3E3C3` | list rows, tiles, pressed buttons, the Shop and Feed disc |
| PAPER3 | `E6D2AC` | disabled fill, bar tracks, inactive dots on paper, open timer pips |
| DIM | `7A6A5E` | secondary text on paper |
| MUTE | `A89A8C` | disabled borders, paused digits, the OFFLINE dot |
| NAVY | `1B2452` | "inside her monitor" backdrop of the mini-games and the upgrade scene |
| NAVY2 | `26315F` | scan bands and floor of that backdrop |
| LILAC | `B58CC3` | her room's wall colour, used for the Shop header |
| RED | `E8473E` | Focus / ON AIR, primary action buttons, warnings, any stat below 25 |
| GREEN | `6CC24A` | Break, confirm buttons, XP bar, the lucky target |
| BLUE | `2F6FD6` | Long break, sleep and polish text, XP text |
| YELLOW | `FFD23F` | wheel hubs, energy arc, slider fill, banners |
| ORANGE | `F58A2A` | food arc and food text, the dusk wash over the living room |
| PINK | `FF5D7A` | joy arc, fans, hearts, fan-goal bar |
| SHINE | `7CCBF2` | shine (hygiene) arc |
| TRACK | `3A302B` | arc tracks in the black rim |
| DOT_OFF | `5A4E48` | inactive page dot on black |
| COIN_TXT | `9A6A08` | coin amounts |
| TABLECLOTH | `F4B9B2` | kitchen checks |
| SLEEPTXT | `5A5F86` | the "Recharging" chip text |

One-off colours in the code: current timer pip `F7B3AD`, reset row `FBD9D4` with fill `F6A79E`, result sunburst
`FFE27A`, monitor floor line `52CCFB`.

### 2.3 Typography
| Role | Font |
|---|---|
| Big headings ("Stream over!", result titles, the name on Stats) | `lv_font_montserrat_24` |
| Page titles, mode label, dialog titles, primary pills | `lv_font_montserrat_20` |
| Body, chips, buttons, list labels | `lv_font_montserrat_16` |
| Captions, sub-labels, badges | `lv_font_montserrat_14` / `_12` |
| Clock and timer | digit sprites `spr_dg_0..9` (36x54) and `spr_dg_colon` (12x54), white, tinted at run time. Clock = nominal 2 (24x36). Timer = nominal 3 (native). Advance = glyph width + 1 px. |

The separator in copy is the bullet "•" (`"\xE2\x80\xA2"`, macro `BULLET`).

### 2.4 Shapes, sizes, touch
- **Chip:** height 32, radius 16, PAPER + 2 px INK border, horizontal padding 15, optional icon at nominal 1
  (20 px), text Montserrat 16 (14 when the line is wider than 158 px), ellipsis at 168 px.
- **Round button:** PAPER + 3 px INK border, icon at nominal 2. Sizes: Ø68 Care, Ø60 toolbars, Ø88 Care wheel,
  Ø96 picker bubbles. Pressed = PAPER2 and scale 0.94.
- **Pill button:** fill colour, 3 px INK border, radius = half the height, Montserrat 20 unless stated. Pressed =
  fill darkened and scale 0.94.
- **Tiles and rows:** PAPER2, 2 px INK border, radius 14 to 16.
- **Disabled:** PAPER3 fill, MUTE border, washed-out icon, DIM label, and on wheel buttons a Ø26 lock badge. A tap
  shakes the button and the hub shows the reason for 1.5 s.
- **Touch targets:** small controls get an extended click area of 6 to 16 px (for example the Ø38 steppers +10 px,
  switches and the preset chip +12 px).
- **Page dots:** 5 dots on the screen layer. Active = 22x8 pill, others Ø8. On black (y 446): PAPER / DOT_OFF.
  On the Timer page (y 422, over paper): INK / PAPER3.
- **Coordinates:** element centres in screen space unless given as x, y, w, h.

### 2.5 Vector sprites (`sprites.h`, size contract)
Sprites are drawn at zoom 1. Each PNG is stored at its largest use and carries a native scale `ns`. Layout code
passes a nominal scale: `spr_get(src, s)` returns `src` itself when `s == ns`, otherwise a cached area-averaged
copy of `round(w*s/ns) x round(h*s/ns)` in PSRAM (up to 384 entries). `sx(src, s)` in `ui_common.cpp` is the
helper every page uses. It also keeps a TRUE_COLOR_ALPHA copy of each INDEXED sprite in PSRAM, because LVGL decodes
indexed images line by line.

| Group | Native px | ns | Other sizes in use |
|---|---|---|---|
| Vector items `it_strawberry it_apple it_jam it_salad it_pie` | 60x60 | 3 | x2 = 40, x1 = 20 |
| Pixel items (bakery treats, the three beef sprites, `it_clover`) | 24x24 | 1 | x2 = 48, x3 = 72 (whole pixels, stays crisp) |
| Icons `ic_*` | 40x40 | 2 | x1 = 20 (`ic_note` is also shown at x3 and x4 for Karaoke) |
| `ic_sleep`, `ic_dust` | 60x60 | 3 | x2 = 40, x1 = 20 |
| UI glyphs `g_*` (white) | 32x32 | 2 | x1 = 16 |
| `g_play`, `g_pause` (white) | 48x48 | 3 | |
| `gm_pot_big` | 96x96 | 3 | |
| Digits `dg_0..9` / `dg_colon` (white) | 36x54 / 12x54 | 3 | x2 = 24x36 / 8x36 |

- Never call `lv_img_set_zoom` or `lv_img_set_angle` on an indexed sprite. Use a `spr_get` copy, or object-level
  `transform_zoom` (as `anim_pop` and pressed buttons do).
- White `g_*` and `dg_*` sprites are tinted with `img_recolor` (usually INK).
- Sizes come from the `lv_img_dsc_t`, never from hard-coded numbers.

### 2.6 Pixel-art character (`pix.h`, `pixart.h`)
- One girl character on a 64x64 canvas with a day and a night colour set. 204 unique frames, 76 colours, stored as
  palette indices in flash and blitted into a per-object TRUE_COLOR_ALPHA buffer (PSRAM).
- Her feet are on canvas row 51 (`PIX_FEET_Y`) in every standing animation, so poses swap without re-positioning.
- **Size:** `pet_px(nominal, form)` = nominal + 1 art-pixel size for the grown form, nominal for the little one. The
  feet line stays where the grown sprite's feet would be.

| Nominal | Used on | Grown (v2.0) | Little (v1.0) |
|---|---|---|---|
| 3 | Home, Studio, stream-over card, cooking result, Karaoke, upgrade, welcome | x4 (256 px canvas) | x3 (192 px) |
| 2 | Timer, Stats, game result | x3 (192 px) | x2 (128 px) |
| 1 | dialogs, Aim (both always drawn as grown) | x2 (128 px) | |

- **Colours:** Home uses the night set when the sky is night. The Studio uses the night set
  while on air. Timer, Stats and overlays use the day set.

Animations (`PA_*`) and where they come from:

| Animation | Source | Used for |
|---|---|---|
| idle, hi, love, angry, tired, sulk, rude | artist | mood and reactions |
| eat | artist | feeding: she eyes the food, throws her arms up, chews |
| sleep | artist (night). The day version is the night frames recoloured. | lights off, dozing, long break |
| chew, cheer | cut from eat | break snack. Prizes, cooking, wins, the upgrade. |
| study, sing, game, talk | idle plus a prop: book, hand mic, headset and gamepad, speech bubble | the four stream types |
| sick | tired with a pale green face | glitching |

Pose sets (`PS_*` in `ui.h`) map onto these: HAPPY and LOVE play love, SAD and SULK play sulk, PRIZE, COOK and
CHEER play cheer, EAT_SLOW plays chew. `stream_pose()` gives STUDY, SING, GAME or TALK for the stream type.

### 2.7 Rooms and scenes (`ui_scene.cpp`)
Each scene is built once into a 412x412 RGB565 image (disc plus frame ring) placed at (27,27). Pages and swipes only
blit pixels. Room pictures are 112x84 art pixels drawn x4 with the top row on the disc's top edge. The strip below
the picture repeats the last floor row. An art pixel (ax, ay) sits at screen (9 + 4*ax, 35 + 4*ay).

| Scene | Content | Used by |
|---|---|---|
| `SC_ROOM_DAY` | living room | Home by day |
| `SC_ROOM_DUSK` | living room with an ORANGE wash (opacity 56) | Home 17:00 to 19:59 |
| `SC_ROOM_NIGHT` | bedroom | Home 20:00 to 05:59 and whenever the lights are off, good-night card |
| `SC_STUDIO` | stream room, offline: room lights on, screens asleep, signs off | Studio, stream-over card |
| `SC_STUDIO_LIVE` | stream room, on air: room dimmed to navy, screens, ON AIR sign, ring light, neon and LED strip lit | Studio while she is on air (never Home) |
| `SC_PAPER` | PAPER fill | Timer, Stats, Settings |
| `SC_KITCHEN` | PAPER, TABLECLOTH checks 30x30 from y 300, 4 px INK line at y 298 | Kitchen, cooking result |
| `SC_SHOP` | PAPER2, LILAC header band down to y 112 with scallops and an INK line | Shop, Feed |
| `SC_SCREEN` | NAVY with faint NAVY2 scan bands every 40 px, a floor from y 372 and a `52CCFB` floor line | Aim, Karaoke, Gacha, upgrade |
| `SC_SCREEN_FLAT` | the same without the floor | Blob Pop |
| `SC_RESULT` | YELLOW with 12 light wedges | game result |

The welcome card uses whichever of the three Home rooms fits the time of day.

The stream room is drawn in code (`tools/gen_stream_room.py`) in the style of the artist's two rooms. Left flank:
clover neon, shelf with a frog plush, a gacha capsule and an oil can, ring light, frog beanbag. Right flank: ON AIR
sign, desk with the stream monitor, webcam, chat monitor, keyboard, boom mic, PC tower and the fan-mail crate. The
firmware draws on three rectangles exported to `pixart.h`: `STUDIO_SCREEN_RECT`, `STUDIO_CHAT_RECT` and
`STUDIO_CRATE_RECT`.

---------------------------------------------------------------------------------------------------
## 3. Navigation

```
 swipe left / right (lv_tileview, one row, no wrap)        boot -> HOME (WELCOME on first run)
 [0 STATS] <-> [1 HOME] <-> [2 STUDIO] <-> [3 TIMER] <-> [4 SETTINGS]

 HOME:    tap her = pat. CARE button -> CARE wheel:
            FEED -> pantry wheel | GAMES -> picker -> Aim / Karaoke / Gacha / Blob Pop -> result
            POLISH | SLEEP (lights) | MEDS | COOK -> KITCHEN -> cooking result
 STUDIO:  Go live -> stream type wheel -> 3-2-1 -> the focus timer starts
          Fan mail (open one) | Shop | tap her = read chat, thank a superchat, welcome a raid
 TIMER:   play / pause, reset, skip, preset chip. When a focus phase ends -> STREAM OVER card on the Studio.
 Global:  UPGRADE, ALERT (neglect), LEAVES, WELCOME, STREAM OVER, POWER, GOOD NIGHT
```
- Overlays live on `lv_layer_top()`. Wheels use a black backdrop (opacity 165), dialogs 150, everything else is a
  full-screen scene. While an overlay is open the tileview does not scroll.
- Closing: the wheels (Care, Games, Go live) and the Feed wheel close on a tap on the hub or the backdrop or a swipe
  down. Shop, Kitchen, the game result and all dialogs except LEAVES also close on a swipe down. Shop and Kitchen
  have a Ø40 close button.
- Presses that start within 450 ms of a wheel opening (250 ms for other overlays) are ignored.
- The tile enum in code is `TILE_STATS, TILE_HOME, TILE_STUDIO, TILE_STUDY, TILE_SETTINGS`. The Timer tile is called
  "study" in code and in dev commands.
- **Shake** (IMU above 1.8 g for 3 samples, at most one every 350 ms): in Gacha it cranks the machine. On the Studio
  it welcomes waiting raiders. On Home it makes her wave "Wheee!" (+2 joy, 2 min cooldown) or, if she is asleep,
  wakes her up grumpy.
- **Screen:** the panel turns off after the "Screen off" time without input (default 1 min). During a focus phase
  it dims to brightness level 1 after 30 s and turns off after twice the "Screen off" time. The first touch on a dark or dimmed
  screen only wakes it.
- **PWR key:** short press toggles the screen. A long press (1.5 s) opens the Power dialog (not during a mini-game).
- **Deep sleep:** from Settings, from the Power dialog, or automatically once the screen has been off for the "Auto
  sleep" time (not during a mini-game, the stream-over card, the upgrade or the cooking result). A running timer
  phase wakes the board at its end. Touch and the BOOT key wake it too.

---------------------------------------------------------------------------------------------------
## 4. Screens

### 4.1 HOME (tile 1)
| Element | Spec |
|---|---|
| Scene | Living room by day, dusk-tinted from 17:00, bedroom from 20:00 to 05:59 or with the lights off. Home keeps these rooms while she is on air too: the stream room belongs to the Studio only. |
| Clock | digits at nominal 2, centre (233,62). INK by day and dusk, PAPER at night. The colon blinks at 1 Hz. |
| Info pill | 164x28 at (233,101), PAPER + 2 px INK: `ic_coin` + coins (M16), battery outline 22x12 with a GREEN fill (RED below 20 %) and "87%" or "USB". |
| Timer pill | Replaces the info pill while a timer phase is active: 128x28, 3 px border, `ic_live` + "MM:SS". Colour RED for focus, GREEN for break, BLUE for long break, MUTE when paused. Tap opens the Timer. |
| Stat arcs (rim) | `lv_arc` radius 219, width 9, rounded, track TRACK. Food 200 to 240° ORANGE, joy 120 to 160° PINK, energy 300 to 340° YELLOW, shine 20 to 60° SHINE. RED below 25. |
| Stat badges | Ø40 PAPER circles, 3 px border (INK, RED below 25): (101,123) `ic_cake`, (101,343) `ic_heart`, (365,123) `ic_bolt`, (365,343) `ic_sparkle`. |
| Floor shadow | 112x14, radius 7, INK at opacity 46, centre (233,310) |
| Character | nominal 3, centre (233,234), feet on y 310 |
| Dust | up to three `ic_dust` at nominal 3: (148,322), (322,326), (110,296) |
| Zzz | while asleep: `ic_zzz` x2 at (300,150) and x1 at (326,128), rising 30 px and fading |
| Status chip | y 346, see the priority table |
| CARE button | Ø68 at (233,398), `ic_heart`. Shows `ic_sleep` while the lights are off. |
| Dots | y 446, active = 1 |

While she is asleep a tap anywhere on Home (or on her) opens the Care wheel.

**Status chip priority** (first match wins):
| State | Condition | Icon | Text colour | Copy |
|---|---|---|---|---|
| lights off | lights off | none | SLEEPTXT | `Recharging • lights off` |
| feedback | for 1.5 to 3.6 s after an action | action icon | action colour | see below |
| dozed off | energy ran out | `ic_sleep` | BLUE | `{N} dozed off...` |
| sick | sick | `ic_sick` | RED | `{N} is glitching...` |
| neglect | neglect ≥ 12 h | `ic_warn` | RED | `{N} feels lonely...` |
| hungry | food < 25 | `ic_cake` | ORANGE | `Fuel low... feed me!` |
| dusty | dust ≥ 2 or shine < 30 | `ic_sparkle` | BLUE | `Need a polish!` |
| on air | focus running | `ic_live` | RED | `On air! {stream type}`, or `Low battery... lagging` when energy < 20 |
| fan mail | unopened mail | `ic_mail` | PINK | `Fan mail arrived!` |
| sleepy | awake and (energy < 20 or 22:00 to 06:59) | `ic_sleep` | BLUE | `{N}: low battery...` |
| sad | joy < 25 | `ic_heart_empty` | PINK | `Play with me, human?` |

**Pose priority:** asleep -> sleep. A running action animation. Sick -> sick. Focus running -> her stream pose, or
tired when energy < 20. Food < 25 -> angry. Joy < 25 or neglect ≥ 12 h -> sulk. Energy < 20 or 22:00 to 06:59 ->
tired. Otherwise idle.

**Idle variety:** every 20 to 40 s, when she is idle and nothing else is happening, she waves. She also waves once
after boot with the chip "Nice to meet you!".

**Taps on her:**
| Tap | Result |
|---|---|
| pat (at most once every 30 s) | +2 joy, love pose 1.5 s, one hop, "Moe moe kyun~" |
| 1st and 2nd tap during the cooldown | one hop, "Hehe, sensors tickle!" |
| 3rd and 4th | angry pose, "Stop poking me!" |
| 5th | rude pose, "Hmph!", the count starts over |

The poke count also starts over after 8 s without a tap.

**Action feedback on Home:**
| Action | What plays | Chip |
|---|---|---|
| Eat | eat animation 2.8 s with the food at nominal 2 held at her chest, then at her mouth (hidden after 1.4 s), then a 1.5 s reaction: love and a hop | `Yum! +12 food` (the first effect of the item) |
| Eat a raw fruit twice in a row | same, reaction is a sulk | `Again? Cook for me!` |
| Eat Burnt Beef | same, reaction is anger | `Fried beef... burnt?` then `Yuck! I burnt it again!` |
| Refuses food (already full) | angry pose, she shakes for 0.6 s | `Request denied!` |
| Polish | six sparkles (two sizes) float up, dust fades over 1.2 s, love pose 1.5 s | `Polish, polish!` then `Shiny chrome!` |
| Medicine | `ic_med` flies to her in 0.4 s | `Bug patched!` (cured, one hop) or `One more dose...` |
| Lights off | sleep pose | `Good night! Charging...` |
| Lights on, energy ≥ 50 | wave 1.9 s | `Fully charged! Morning!` |
| Lights on, energy < 50 | rude pose 2.4 s | `5 more min... charging` |
| Shaken awake | rude pose | `Grumpy wake-up!` |
| Shake while awake | wave | `Wheee!` |
| Back from a won game | cheer for 2.4 s holding the prize over her head, two hops. Without a prize item: cheer 1.2 s, two hops. | none |
| Nothing won in a game | sulk 3 s | none |
| Level up | | `Level up! Now Lv N` |
| Superchat while Home is showing | | `Superchat! +N coins` |
| Fan goal while Home is showing | | `{goal} fans! Rule day nears` |

### 4.2 CARE wheel (overlay)
Backdrop opacity 165 over Home. Six Ø88 buttons at radius 148, icon at nominal 2 (8 px above centre), label M12
(26 px below centre).

| Angle | Centre | Label | Icon | Action | Disabled when (hub text) |
|---|---|---|---|---|---|
| -90° | (233,85) | FEED | `ic_feed` | Feed wheel | asleep ("Asleep") |
| -30° | (361,159) | GAMES | `ic_pad` | Games picker | "Asleep", "Too sick", "Low battery" (energy < 10) |
| 30° | (361,307) | POLISH | `ic_sparkle` | polish animation, dust 0, shine 100 | never |
| 90° | (233,381) | SLEEP, or WAKE while the lights are off | `ic_sleep` | lights toggle | never |
| 150° | (105,307) | MEDS | `ic_med` | give medicine | not sick ("Not sick") |
| 210° | (105,159) | COOK | `ic_kitchen` | Kitchen | asleep ("Asleep") |

- **Hub:** Ø104 YELLOW + 3 px INK, "Care" M20 and a `g_close` glyph. A tap closes the wheel.
- **Open animation:** buttons pop from 0.6 to 1.0 with overshoot, 220 ms, 30 ms stagger.

### 4.3 FEED wheel (overlay)
- Shop scene. Six Ø92 slots at radius 142, angles -90, -30, 30, 90, 150, 210 (centres (233,91), (356,162),
  (356,304), (233,375), (110,304), (110,162)). Each slot holds the item at nominal 3 and a count badge (34x22 pill,
  "x5" M14 PAPER on INK, capped at x99) at (cx+31, cy+33).
- **Order of owned foods:** Juicy Steak, Apple Pie, Fruit Salad, Jam Toast, Tiramisu, Blueberry Cake, Choc Cake,
  Berry Cupcake, Cupcake, Cream Roll, Strawberry, Apple, Burnt Beef. Raw Beef never appears here.
- With more than six owned foods the wheel has pages: a "More 1/2" pill (92x26, PAPER2) in the hub turns the page.
- Free slots are filled with foods she has none of (Cupcake, Strawberry, Apple, Jam Toast, Fruit Salad, Apple Pie,
  Juicy Steak, Cream Roll first): PAPER3 fill, item at opacity 90, MUTE badge "x0".
- The first owned slot is selected when the wheel opens. The selected slot has a 4 px RED border.
- **Hub:** Ø150 PAPER. Name M16 (M14 for names longer than 11 characters), effect line M12 DIM, an **Eat** pill
  96x40 RED, and "tap a dish" M12 below it. With nothing selected the hub reads "Pantry" / "buy or cook food" and
  the Eat pill is PAPER3.
- A tap on an empty slot shakes it and the hub reads "None left" with "buy it at the shop", "cook it in the kitchen"
  or (Burnt Beef) "burn some beef first".
- Eat closes the wheel and plays the eat action on Home. She refuses ("Request denied!") when food is 95 or more.

### 4.4 STUDIO (tile 2)
Her stream room. Offline it shows `SC_STUDIO`, on air (focus running or paused) `SC_STUDIO_LIVE`.

| Element | Spec |
|---|---|
| Status pill | 152x30 at (233,60), PAPER + 2 px INK, a Ø12 dot on the left and M14 text. States below. |
| Fans pill | 152x30 at (233,98): `ic_heart` + "1,234 fans" M16 ("1 fan" for one) |
| Sub-line | M12 PAPER on a dark plate (INK at opacity 150) at (233,128). Offline: `Humans conquered: 1,234`. Live: `38 watching • Karaoke` (thousands separated, like the fans). Paused: `Be right back!`. |
| Chat monitor | four 4 px lines (white, pale yellow, mint, white) crawl up inside `STUDIO_CHAT_RECT` every 450 ms while live. They stand still while paused and are hidden offline. |
| Fan-mail crate | up to three 16x14 envelopes with a PINK seal stick out of the crate (`STUDIO_CRATE_RECT`), one per unopened mail |
| Character | nominal 3 at (233,222). Tappable. |
| Fan-goal bar | PAPER frame 206x16 at (233,304) with a PINK fill up to 200 px wide (never under 10). Label M12 at (233,324): `Next goal: 1,000 fans`, or `Humanity is yours!` when every goal is reached. |
| Buttons | Ø60 with a label M12 on a dark plate: **Go live** `ic_live` at (165,364), **Fan mail** `ic_mail` at (233,370), **Shop** `ic_shop` at (301,364) |
| Mail badge | Ø24 RED at (256,348) with the number of unopened mails |
| Message chip | y 314 (over the goal bar), text up to 232 px wide |
| Banner chip | y 160, YELLOW, tappable: superchats and raids |
| Dots | y 446, active = 2 |

**Status pill:**
| State | Text | Pill | Dot | Text colour |
|---|---|---|---|---|
| no timer phase | `OFFLINE` | PAPER | MUTE | INK |
| go-live countdown | `LIVE IN 3`, `LIVE IN 2`, `LIVE IN 1` | YELLOW | RED | INK |
| focus running | `ON AIR 24:59` (time left) | RED | PAPER | PAPER |
| focus paused | `BRB • paused` | PAPER | RED | INK |
| break or long break | `BREAK 4:59` | PAPER | GREEN | INK |
| break paused | `BREAK • paused` | PAPER | GREEN | INK |

While live, the sub-line swaps every 4 s between the viewer count and one status line: `Low battery... lagging`
(energy < 20) or `Glitching on stream...` (sick), else `Tummy noises on mic` (food < 25), else `Great stream!` (every stat above 60).

**Her pose:** asleep she sleeps and sick she shows the sick pose, on air too. Otherwise she idles offline (day
colours). On air she is in night colours: her stream pose (book, mic, gamepad or speech bubble), the tired pose
when energy < 20, idle while paused.

**Buttons:**
- **Go live** opens the stream type wheel (4.5). While a timer phase is active, or a finished stream waits for its
  card, the label reads "Timer" and the button jumps to the Timer page, which controls a running session.
- **Fan mail** opens one piece of mail (rules in 5.10): the gift floats up with hearts, she cheers, chip
  `Got Cupcake!` or `Fan letter: +8 coins`. With no mail the button shakes and the chip reads
  `No fan mail. Go live!`.
- **Shop** opens the Shop (4.8).

**Tap on her:**
| Situation | Result |
|---|---|
| raid banner showing | welcomes the raiders (4.6) |
| a superchat arrived less than 8 s ago | thanks it: it doubles (4.6) |
| during the countdown | nothing |
| asleep | `Zzz... sleep stream` while live, otherwise `Zzz...` |
| paused | wave, `BRB! Stream paused` |
| break (running or paused) | wave, `Break time~ back soon` |
| offline | wave, `Offline. Tap Go live!` |
| live | love pose 1.5 s, `Reading chat~ +1 fan` and a heart (first 10 taps of a stream), then `Reading chat~` |

### 4.5 GO LIVE wheel (overlay)
Backdrop opacity 165 over the Studio. Four Ø96 bubbles at radius 128 with an icon at nominal 2 and a label M12, and
a YELLOW hub "Go live" that closes the wheel.

| Angle | Label | Icon | Stream type (name in copy) | Her pose |
|---|---|---|---|---|
| -135° | Study | `ic_study` | `Study w/ me` | book |
| -45° | Karaoke | `ic_mic` | `Karaoke` | hand mic |
| 45° | Gaming | `ic_pad` | `Gaming` | headset and gamepad |
| 135° | Free talk | `ic_chat` | `Free talk` | speech bubble |

While she is asleep all four are locked (hub text "Asleep"). A pick closes the wheel and starts the countdown on
the Studio. If a session is started on the Timer page during the countdown, the countdown does not restart it. The focus timer can also be started on the Timer
page: a new set then starts as "Study w/ me", and a later session of a running set keeps the set's type.

### 4.6 Live stream moments (Studio)
- **Countdown:** chip `Starting: Karaoke` (3.2 s), she picks up her prop, the status pill counts `LIVE IN 3 / 2 / 1`
  with a tick each second. After 3 s the focus timer starts.
- **Going live:** the room switches to the lit version, she waves, chip `Nice to meet you!` (2.6 s), go-live jingle.
- **Viewers** trickle in over the first 10 s (rules in 5.8).
- **Chat bubbles:** from 2.5 s after going live, then every 6 to 10 s, a PAPER bubble (height 24, M12) appears left
  or right of her (centre x about 120 or 346, top edge at y 183 to 232), floats up 40 px and fades over 2.8 s. Lines:

| Pool | Lines |
|---|---|
| any stream | `hi Sim!`, `first!`, `moe moe kyun!`, `robot noises`, `cute!`, `lol`, `nice to meet u`, `clover gang` |
| Study w/ me | `studying too!`, `focus time`, `good luck!`, `so cozy` |
| Karaoke | `encore!`, `sing more!`, `8888888`, `angel voice` |
| Gaming | `nice aim`, `GG`, `clutch!`, `one more game` |
| Free talk | `tell us more`, `lol what`, `rule us pls`, `so true` |
| her state | `sleep stream lol` (asleep, 6 in 10 bubbles), `she's buffering` (energy < 20, half of the bubbles), `tummy noises?` (food < 25, half), `burnt again?!` (one in ten while the last dish or prize was Burnt Beef) |

  Otherwise half of the bubbles come from the stream type's pool and half from the general pool.
- **Superchat:** YELLOW banner `Superchat! +8 coins` for 8 s, a yellow ring flashes over the room (14 px, fades in
  0.7 s), she shows the love pose and a coin floats up. A tap on the banner or on her within the 8 s doubles it:
  banner `Thanks, human! +8`, she waves, three coins float up, coin sound.
- **Pause:** the pill reads `BRB • paused`, chat stops, she idles.
- **End of stream:** the stream-over card (4.7) opens on the Studio, from whatever page was showing. An open wheel,
  Feed, Shop or Kitchen is closed for it. A mini-game, a dialog or another full-screen moment finishes first.
- **Thanks party** (after the card closes, or the next time the Studio is opened): chip `Thanks for watching!` (3 s),
  six hearts, a 2.6 s wave.
- **Raid** (after the party, if raiders are waiting): banner `RAID! +42 viewers` (a random 30 to 59), chip
  `Shake or tap to welcome!`, eight clovers float up, raid alarm. Shake the board, tap her or tap the banner within
  5 s: chip `Welcome, raiders! +15 fans` (on top of the 10 already paid), she waves, five hearts. Otherwise: `Raiders stayed: +10 fans`.
- **Fan goal reached:** chip `1,000 fans! Rule day nears` (3.6 s), she cheers, four hearts, the 8-note arpeggio. It waits until
  no other chip, pose, raid or overlay is in the way, and shows on the Studio or on Home.

### 4.7 STREAM OVER card (overlay, a focus phase finished)
- Offline stream room (`SC_STUDIO`) with a full RED ring (width 12) around it. Four hearts drift down at (98,150),
  (142,116), (326,120), (370,156).
- Title pill 210x44 at (233,66), M24: `Stream over!`, or `Set complete!` after the last session of a set.
- Peak pill (height 26, M14) at (233,106): `Great stream! Peak 57` on GREEN, `Laggy stream... Peak 19` on PAPER3,
  otherwise `Peak 38 viewers` on YELLOW.
- She cheers and hops at (233,222), nominal 3.
- Reward pill (264x40 or wider) at (233,324). With more than one pill they take turns every 1.8 s:
  1. `+25 XP` (BLUE; a "Study w/ me" stream shows its extra L/5 too: `+30 XP`), `ic_coin` `+5`, `ic_heart`
     `+50 fans` (PINK)
  2. `Superchats: +16 coins` (only if the stream had superchats)
  3. `ic_trophy` `Set bonus: +20 XP  +10 coins` (only after a full set)
- Button pill at (233,378): `Break 5:00` (GREEN, 176x48) or `Long break 15:00` (BLUE, 196x48).
- The card closes on the button, on a tap outside it (after 0.4 s) or by itself after 4.5 s plus 1.8 s for each
  extra pill. The break starts when the button was tapped or Auto breaks is on. Otherwise the Timer waits with
  "Break time?".
- The focus-done jingle plays when the phase ends.
- The fans and quality of the last finished stream are saved (`lastFans`, `lastQuality`), so the card is right
  when the board slept through the end of the stream and woke up for it.

### 4.8 SHOP (overlay, from the Studio)
Buy only. Nothing can be sold.
- Shop scene. Title pill "Shop" 120x44 at (233,70), M24. Close button Ø40 at (324,70).
  Caption "Ingredients and treats" M14 DIM at (233,142).
- Scrolling grid at x 107, y 164, 252x196: cards 122x58 (radius 14, PAPER + 2 px INK) in two columns, step 130x66.
  A card shows the item at nominal 2, `ic_coin` + price M16 and "own 3" M12 DIM.
- A tap buys one (coin sound). Without enough coins, or with 99 already owned, the card shakes.
- Footer: coin balance pill 112x30 at (233,395).
- Stock and prices are in the items table (5.6): three ingredients and six bakery treats.

### 4.9 KITCHEN and cooking result (overlays, from Care > COOK)
- Kitchen scene. Close button Ø40 at (233,82). Title "Kitchen" M20 at (233,146). `gm_pot_big` at (233,210).
- **Recipe bubbles:** four Ø96 bubbles at radius 138: -135° Jam Toast, -45° Fruit Salad, 45° Apple Pie, 135° Fried
  Beef (shown with the Juicy Steak sprite). Each has the dish at nominal 2 and an ingredient row (item at nominal 1
  and the count M12, RED when she has too few). A recipe she cannot cook is PAPER3 with a washed-out dish.
- The first cookable recipe is selected (4 px RED border).
- **Cook** pill 110x42 RED at (233,280). When ingredients are missing it turns PAPER3, 136 wide, and reads
  `Need 2 apples`, `Need 1 strawberry` or `Need 1 raw beef` (M14).
- **Cooking:** three white wisps rise from the pot and the pot wobbles for 2 s. Then the result screen: she cheers
  at (233,196) with three hops and four sparkles, chip `Jam Toast is ready!` at y 346, a two-note ding. It returns
  to the Kitchen after 3.5 s or on a tap.
- **Burnt beef:** angry pose, no sparkles, chip `Yuck! I burnt it again!` (RED) and a second chip at y 388
  `Clip went viral +5 fans`, buzz sound, 4.5 s.

### 4.10 Mini-games (overlays, from Care > GAMES)
The games play "inside her monitor" on the navy backdrop. The picker is a wheel like 4.5: four Ø96 bubbles at radius
128 (-135° Aim `ic_target`, -45° Karaoke `ic_note` at nominal 3, 45° Gacha `ic_capsule`, 135° Blob Pop `ic_blob`)
and a YELLOW hub "Games". All four are locked when she is asleep, sick or below 10 energy. Rewards are in 5.11.

**A. Aim** (20 s, her shooter streams)
- Timer ring: rim arc radius 219, width 9, RED, running down. Score pill 120x32 at (233,62): `ic_target` + "x 12".
- Up to three targets (Ø68 RED with a PAPER and a RED ring) pop up at random spots (x 104 to 362, y 128 to 277, at
  least 84 px apart). A new one appears every 560 ms at the start and every 340 ms at the end. A target lasts 1.5 s
  at the start and 0.85 s at the end.
- One target in eight is a lucky clover (GREEN with `it_clover`), worth 3. A normal hit is worth 1.
- A small Sim at (233,362) cheers for 0.6 s after each hit.

**B. Karaoke** (5 notes, her singing streams)
- Meter: an arc at radius 170, width 12, PAPER3 on a PAPER track, from 202° to 338°. The green zone is the note:
  20° wide, 3° narrower each round (never under 8°), at a random spot.
- The needle (Ø28 RED + 3 px INK) is her pitch. It sweeps between 204° and 336° at 90°/s, 22 % faster each round.
  A tap anywhere stops it. Within the zone (plus 2° either side) is a hit.
- Hit: the round pip turns GREEN, the note hops, she cheers, three notes float up. Miss: RED pip, the note shakes,
  she sulks. 0.9 s pause, then the next round.
- "Hit the note!" M20 PAPER at (233,120). Five Ø12 pips at y 148. `ic_note` at nominal 4 at (312,262). Sim at
  nominal 3 at (180,286).

**C. Gacha** (her gacha streams)
- A capsule machine: red body, glass dome Ø176 at (233,184) with nine capsules, a knob, a chute, six pips at y 420.
  YELLOW banner 192x32 at (233,70): `Shake to crank!`. Timer ring PINK, 20 s.
- Every shake of the board, or a tap on the machine, is one crank. Six cranks release a capsule: 60 % common
  (`A capsule!`, BLUE), 30 % rare (`Rare capsule!`, PINK), 10 % super rare (`SUPER RARE!!`, YELLOW).
- Without six cranks in 20 s the result is `Out of time...` / `The capsule got stuck` with no prize, joy, coins or
  fans.

**D. Blob Pop** (12 taps, her puzzle streams. An original tap-to-pop puzzle.)
- A 6x6 grid of Ø40 blobs with two dot eyes in PINK, BLUE, YELLOW and GREEN, 46 px apart, top-left blob at
  (118,141). Score pill at (233,68) with `ic_blob`. "12 taps left" M12 PAPER at (233,100).
- A tap on a group of 3 or more touching blobs of one colour pops it: n + (n - 3) points for n blobs. The blobs
  above fall down and new ones drop in. A tap on a smaller group shakes the blob and costs nothing.
- If no group of 3 is left the grid is reshuffled. The game ends after the 12th pop.

**Result card**
- YELLOW sunburst disc with a Ø340 PAPER card. Sim at nominal 2 at (233,146): cheering and holding the prize over
  her head, or sulking when nothing was won. Title M24 at (233,222), sub-line M16 DIM at (233,252).
- Rewards row at y 286: the prize item with `+2` (ORANGE), `ic_heart` `+3 fans` (PINK), `ic_coin` `+4`.
- Buttons 112x48, M16: **Again** (PAPER) at (171,340), **Done** (GREEN) at (295,340). Again restarts the same game
  if she can still play. Done returns to Home, where she holds up the prize.

| Game | Great | Nice | Otherwise | Sub-line |
|---|---|---|---|---|
| Aim | `Headshot queen!` | `Nice aim!` | `Whiffed...` | `12 targets hit` |
| Karaoke | `Encore! Encore!` | `Nice voice!` | `A bit off-key...` | `3 of 5 notes hit` |
| Gacha | `SUPER RARE!!` | `Rare pull!` | `Got a capsule!` | `You pulled a Cupcake` |
| Blob Pop | `Big combo!` | `Nice popping!` | `Good try!` | `34 points from popped blobs` |

### 4.11 TIMER (tile 3, "study" in code)
| Element | Spec |
|---|---|
| Scene | paper disc |
| Ring (rim) | `lv_arc` radius 219, width 12, TRACK full circle. The indicator runs clockwise from the top = elapsed fraction. **Focus RED, Break GREEN, Long break BLUE.** Paused = the mode colour at opacity 120. |
| Knob | Ø22 in the mode colour + 4 px PAPER border at radius 213 on the indicator end |
| Pips | one per session of the set (2 to 6), Ø12 at y 52, 18 px apart, centred. Done = RED fill. Current = `F7B3AD` with a RED border, blinking during focus. Open = PAPER3. |
| Label | M20 at (233,80): `Ready to go live?` (DIM), `Focus` (RED), `Paused` (DIM, blinks), `Break` (GREEN), `Long break` (BLUE), `Done!` (RED). With a break waiting: `Break time?` (GREEN) or `Long break?` (BLUE). |
| Character | nominal 2 at (233,160), day colours: idle, her stream pose during focus, a frozen idle frame when paused, chewing during a break, asleep during a long break, cheering with a cupcake when done. When she is asleep and no focus is running she sleeps here too. |
| Time | digits at nominal 3, INK, at (233,252), "MM:SS". MUTE when paused. |
| Sub-line (y 300) | idle: preset chip (at least 148x32, PAPER2, M14) `25 / 5  •  x4`. A tap cycles 25/5 x4 -> 50/10 x2 -> 15/3 x4 -> `Custom  25 / 5  •  x4`. Focus: `ic_live` + `Karaoke • 2 of 4`. Break: a tip. Long break (also while it is paused): `4 streams done!`. Break waiting: `Break ready • tap play` or `Long break ready • tap play`. |
| Controls (y 346) | reset Ø60 at x 147 (`g_reset`), primary Ø76 at x 233 in the mode colour + 3 px INK (`g_play` / `g_pause`, PAPER), skip Ø60 at x 319 (`g_skip`) |
| Today (y 394) | `ic_flame` + streak (M16) + `•  50 min today` (M14 DIM) |
| Dots | y 422, on-paper colours, active = 3 |

Break tips rotate every 20 s: `Stretch & sip water`, `Look far away for 20 s`, `Roll your shoulders`.

**State machine** (`study.cpp`): IDLE, FOCUS, PAUSED, BREAK, LONG_BREAK, DONE. Phase ends are stored as game-clock
times in the save, so a running phase survives a reboot or deep sleep.
- Primary button: starts the waiting phase (a focus, or the break that is waiting), pauses a running phase, resumes
  a paused one. A focus never starts by itself.
- When a focus ends the state is DONE and the stream-over card opens. Then the break starts (4.7). After
  "Long every" sessions the break is a long break, and the set starts over after it.
- **Reset** during a focus asks `End the stream?` (Keep / Stop). Stopping gives nothing. If 5 minutes or more had
  passed she is a little sad (joy -3) and the page shows `Next time!` with a sulk for 3 s. Reset during a break goes
  back to idle. Reset while idle clears the waiting break and the set progress.
- **Skip** during a focus asks `Skip this stream?` (Keep / Skip). A skipped stream gives no rewards and does not
  count toward the set. A short break follows (it waits for play if Auto breaks is off). Skip during a break ends
  the break. Skip while a break is waiting drops that break.
- When a break ends: break-done sound, energy +5, and the UI jumps to the Timer page unless the Studio or an overlay
  is showing.
- Presets: 25/5 x4, 50/10 x2, 15/3 x4, Custom (the Settings values). The long break length always comes from
  Settings. Changing a timer value in Settings selects Custom.

### 4.12 STATS (tile 0)
Paper disc, scrolls vertically (the dots stay fixed at y 446, active = 0).
- **Top:** Sim at nominal 2 at (233,114): cheering when food and joy are above 50 and she is awake and well,
  otherwise her Home pose. Name M24 at y 186. `Robot v1.0 • Day 12 • Lv 6` M14 DIM at y 207.
- **XP bar:** 240x12 at (113,218), PAPER3 + 2 px INK, GREEN fill. Caption M12 at y 240: `40 / 300 XP to Lv 4`.
- **Tiles:** 2x3, 120x42, radius 14, PAPER2 + 2 px INK, at x 111 and 235, y 252, 298 and 344. Each has an icon at
  nominal 1, a value M16 and a label M12:

| Tile | Icon | Value |
|---|---|---|
| focused | `ic_timer` | total focus time, `45m` or `3h 05m` |
| streak | `ic_flame` | `3 days` |
| fans | `ic_heart` | fan count |
| superchats | `ic_coin` | lifetime number of superchats |
| care score | `ic_star` | `72%` |
| streams | `ic_live` | finished focus sessions |

- **Below the fold:**
  - "Stream log": the last 8 log lines, e.g. `14:02  Karaoke 25m +50 fans`. Older lines show `Yday` or `3d ago`.
    Empty: `Nothing yet`.
  - "Pantry": all 14 items at nominal 1 with their counts, four per row.
  - "Past versions": up to five earlier Sims, name and one line each: `v1.0 • 6 days • back at Hojo Academy` for one
    that left, `v1.0 • 6 days • reset` for one that was reset.
    Empty: `None yet`.

### 4.13 SETTINGS (tile 4)
Paper disc. "Settings" M20 at (233,64). A scrolling list at x 83, y 88, 300x292: rows 300x58, radius 16, PAPER2 +
2 px INK, 8 px apart, icon at nominal 1, label M16. A paper fade covers the bottom, with the hint
`swipe up for more` until the list is at its end. Dots y 446, active = 4.

Controls: slider 226x10 (PAPER3 track, YELLOW fill, PAPER knob), switch 60x30 (GREEN when on), stepper = two Ø38
PAPER buttons (`g_minus`, `g_plus`) with the value M14 between them. A stepper at its limit shakes.

| # | Row | Icon | Control | Range / default |
|---|---|---|---|---|
| 1 | Brightness | `ic_sun` | slider | 1 to 5, default 3 |
| 2 | Sound | `ic_note` | switch | on |
| 3 | Focus | `ic_timer` | stepper | 5 to 90 min, step 5, default 25 |
| 4 | Break | `ic_sleep` | stepper | 1 to 20 min, default 5 |
| 5 | Long break | `ic_flame` | stepper | 5 to 40 min, step 5, default 15 |
| 6 | Long every | `ic_coin` | stepper | 2 to 6 sessions, default 4 |
| 7 | Auto breaks | `ic_timer` | switch | on |
| | caption "Power" | | | |
| 8 | Screen off | `ic_sun` | stepper | `30 s`, `1 min`, `2 min`, `5 min`, default 1 min |
| 9 | Auto sleep | `ic_sleep` | stepper | `5 min`, `15 min`, `30 min`, `Never`, default 5 min |
| 10 | Sleep now | `ic_sleep` | tap | good-night card, then deep sleep |
| 11 | Turn off | `ic_bolt` | tap | asks `Turn off?` |
| 12 | `Name: Sim` with "Rename" | `ic_heart` | tap = next name | Sim |
| 13 | `Hold to reset` | `ic_warn` | hold 3 s: the `FBD9D4` row (3 px RED border) fills with `F6A79E` from the left, then the `Start over?` dialog | |
| | footer | | M12 DIM `Sim's Studio v4.0  •  ESP32-S3` | |

### 4.14 Dialogs and moments
**Dialog** (`ov_open_alert`): backdrop opacity 150, a Ø372 PAPER circle with a 4 px border. Sim (x2 art pixels) at
(233,122), title M20 at (233,192), body M14 in a 286 px column from y 214 with 20 px line steps, buttons at y 322,
caption M12 DIM at (233,370). One button is a 180x52 pill. Two buttons are 120x52 pills at x 171 and 295.

| Dialog | Border | Title | Body | Buttons | Caption |
|---|---|---|---|---|---|
| Neglect (12 h and 36 h) | RED | `{N} needs you` | `{N} has been running on empty for a long time. Care for her soon or she will power down and go back to Hojo Academy.` | `Care now` (RED, opens Care) | `Leaves in 12 h` |
| Leaves (48 h) | MUTE | `See you soon, {N}` | `{N} powered down and went back to Hojo Academy for repairs. A freshly booted Sim is here to take over the channel!` | `Say hello` (GREEN) | `Your fans, pantry and coins are kept` |
| Reset | RED | `Start over?` | `Factory reset and start a fresh channel? This {N} moves to Past versions.` | `Cancel` / `Reset` | |
| Stop | RED | `End the stream?` | `The timer resets and this stream won't count. {N} will be a little sad.` | `Keep` / `Stop` | |
| Skip | RED | `Skip this stream?` | `A skipped stream gives no rewards, no new fans and no fan mail.` | `Keep` / `Skip` | |
| Power (long PWR press) | BLUE | `Power` | `Sleep rests the screen and chip; a running timer still wakes {N}. Turn off saves and powers down.` | `Sleep` (BLUE) / `Turn off` (RED) | `Tap the screen to wake` |
| Turn off | RED | `Turn off?` | `{N} saves her day and the board powers down. Press PWR to turn it on again.` | `Cancel` / `Turn off` | |

Titles are RED except Leaves and Power (INK). Her pose: Neglect shows the sick pose when she is sick, otherwise a
sulk. Reset shows a sulk, Leaves a wave, the two power dialogs show her asleep, Stop and Skip show her stream pose.
The neglect dialog plays the warning beeps. The Power dialog also closes on a tap outside the circle.

**UPGRADE** (v1.0 -> v2.0): opens by itself on Home when she is v1.0, at least 48 h old and level 3 or higher, and
is not asleep, sick or on air.
- Monitor backdrop. Her silhouette (tinted PAPER) at (233,208) flips between the little and the grown size every
  300 ms, every 150 ms after 1.3 s and every 80 ms after 2.4 s. At 3.0 s a PAPER flash, at 3.2 s the reveal: grown,
  cheering, two hops, five twinkling sparkles, the 8-note arpeggio.
- Card 280x76 at (233,356): `{N} is upgrading!` M24 / `Installing update v2.0...` M14, then `{N} v2.0!` /
  `Upgrade done. Next: rule humanity`.
- A tap closes it after 4.5 s. It closes by itself after 12 s.

**WELCOME** (first run and after a reset): the room for the time of day, Sim waving at (233,222), card 300x84 at
(233,370): `Meet {N}!` M20 / `Robot student no. 4, Hojo Academy` M14 DIM / `Tap to say hi` M14 RED. A tap goes to
Home, where she cheers.

**GOOD NIGHT** (before deep sleep or power off): bedroom, Sim asleep at (233,234), a Zzz, card 280x70 at (233,365):
`Good night, {N}` / `Recharging... tap to wake` or `Turning off... press PWR to wake`. Deep sleep follows after
1.4 s, power off after 1.8 s.

---------------------------------------------------------------------------------------------------
## 5. Game rules (`pet.cpp`)

### 5.1 Stats
Stats are floats from 0 to 100, updated on a 1-minute tick of the game clock (RTC time). After a power-off the
catch-up is capped at 8 h. While a focus phase runs, every rate below is halved.

| Stat (code name) | Start | Awake | Asleep | Notes |
|---|---|---|---|---|
| food (`hunger`) | 70 | -4/h | -1.5/h | she refuses food at 95 or more |
| joy (`happy`) | 70 | -3/h, -1/h more per dust level, x2 when sick | -1/h (x2 when sick) | |
| energy | 80 | -5/h | +15/h | at 0 while awake she dozes off (joy -5) and wakes at 80 |
| shine (`hygiene`) | 100 | -1/h, -2/h more per dust level | same | |
| care | 50 | every hour it moves 10 % toward the average of the four stats | | -8 per care mistake |
| weight | 300 (v1.0), 900 after the upgrade | | | food adds weight, a game removes 5 (never under 150). Only visible in the dev `STATE` output. |

- **Sleep:** the SLEEP button turns the lights off. They turn on by themselves at 07:00. Waking her with less than
  50 energy costs 5 joy. Shaking her awake costs 5 joy.
- **Pat:** +2 joy, at most once every 30 s. **Shake:** +2 joy, at most once every 2 min.
- **Break finished:** energy +5.

### 5.2 Dust
- One dust level is added every 3 to 5 h while she is awake and not on air. Each new level costs 8 shine.
- At most 3 levels. When a fourth would arrive, shine drops by 15 instead.
- **Polish** removes all dust and sets shine to 100 (+1 XP).

### 5.3 Sickness ("glitching")
Rolled once an hour, never during a focus phase. Each condition rolls once and can roll again after it has cleared.

| Condition | Chance | Log reason |
|---|---|---|
| dust level 3 for 2 h or more | 50 % | `dusty` |
| shine below 20 | 25 % | `rusty` |
| food at 0 for 4 h or more | 30 % | `starving` |
| a 4th sweet within 2 h | always, at once | `tummy ache` |

While sick: games are locked and joy drops twice as fast. **Meds** cure her at once (+1 XP). If she has been sick
for more than 12 h the first dose only reads `One more dose...` and the second one cures. Each dose costs 3 joy.

### 5.4 Care mistakes and neglect
A care mistake costs 8 care score and is logged as `Missed: ...`:

| Mistake | Condition |
|---|---|
| `starving` | food at 0 for 60 min |
| `very sad` | joy at 0 for 60 min |
| `sick untreated` | sick for 6 h |
| `dusty` | dust level 3 for 6 h |
| `up too late` | lights on for 60 min between 22:00 and 06:59 |

**Neglect** hours add up while food is 0 and joy is under 10, or while she has been sick for more than 24 h. They
reset when food and joy are above 30 and she is not sick. Dialogs at 12 h and 36 h. At 48 h she leaves: the stats
start fresh as a v1.0, and fans, pantry, coins and XP are kept. Nobody dies.

A **factory reset** (Settings) starts a new game: 20 coins, the starting pantry, no fans. The focus totals, the
streak and today's numbers are kept. Both ways put the old Sim on the "Past versions" list (5 entries).

### 5.5 XP, levels, upgrade, coins
- Level n needs 100 x n XP to reach level n + 1.
- XP: +1 per focused minute, +20 for a finished set, +L/5 more for a "Study w/ me" stream of L minutes, +3 per
  cooked dish, +3 per mini-game, +1 for eating, a polish, a cure and a lights toggle.
- **Upgrade** to v2.0: age 48 h or more and level 3 or higher (4.14).
- **Coins** are capped at 9999. Sources: streams, superchats, fan goals, fan letters, mini-games. A new game starts
  with 20 coins, 3 strawberries, 2 apples, 2 cupcakes and 1 raw beef.
- **Streak:** the first finished session of a day adds one day. A day without a session resets it to 0.

### 5.6 Items (`ITEMS`)
| Key | Name | Food | Joy | Energy | Shop price | From | Sweet | Effect line |
|---|---|---|---|---|---|---|---|---|
| `strawberry` | Strawberry | +8 | +8 | | 8 | shop | | `+8 food  +8 joy` |
| `apple` | Apple | +12 | +4 | | 5 | shop | | `+12 food  +4 joy` |
| `rawbeef` | Raw Beef | not edible | | | 6 | shop | | `for frying` |
| `jam` | Jam Toast | +20 | +30 | | | kitchen | yes | `+20 food  +30 joy` |
| `salad` | Fruit Salad | +30 | | +15 | | kitchen | | `+30 food  +15 energy` |
| `pie` | Apple Pie | +40 | +35 | | | kitchen | yes | `+40 food  +35 joy` |
| `steak` | Juicy Steak | +45 | +10 | | | kitchen | | `+45 food  +10 joy` |
| `beef` | Burnt Beef | +35 | -8 | | | kitchen (a failed fry) | | `+35 food  -8 joy` |
| `cupcake` | Cupcake | +12 | +12 | | 8 | shop, fan mail, Karaoke, Gacha | yes | `+12 food  +12 joy` |
| `berrycup` | Berry Cupcake | +14 | +16 | | 10 | shop, fan mail, Blob Pop, Gacha | yes | `+14 food  +16 joy` |
| `roll` | Cream Roll | +18 | +10 | | 10 | shop, fan mail, Gacha | yes | `+18 food  +10 joy` |
| `choccake` | Choc Cake | +16 | +18 | | 12 | shop, fan mail, Gacha | yes | `+16 food  +18 joy` |
| `bluecake` | Blueberry Cake | +20 | +20 | | 16 | shop, fan mail, Gacha | yes | `+20 food  +20 joy` |
| `tiramisu` | Tiramisu | +22 | +25 | +5 | 20 | shop, fan mail, Gacha | yes | `+22 food  +25 joy` |

- Eating gives +1 XP and writes `Ate {name}` to the log.
- Strawberry and Apple are raw: eating a raw food right after another raw food costs 2 joy ("Again? Cook for me!").
  Dishes and treats never do.
- Sweets count toward the tummy-ache rule (5.3).
- The shop stops selling an item at 99 owned. Prizes and cooking stop at 999.

### 5.7 Recipes (`RECIPES`)
| Recipe | Needs | Result |
|---|---|---|
| Jam Toast | 3 strawberries | Jam Toast |
| Fruit Salad | 1 strawberry + 1 apple | Fruit Salad |
| Apple Pie | 2 apples | Apple Pie |
| Fried Beef | 1 raw beef | Juicy Steak, or half the time Burnt Beef and +5 fans (log `Burnt the beef! +5 fans`) |

Every cooked dish gives +3 XP.

### 5.8 Stream rules
A focus phase of L minutes (the phase length rounded to minutes, at least 1) is one stream.

**Start.** The type is the one picked on the Go live wheel. The stream's counters start at zero and the log gets
`Live: {type}`.

**Quality** (`studio_quality`) is read from her stats: **lagging** when energy is below 20 or she is sick, **great** when food,
joy, energy and shine are all above 60, otherwise fine. The quality at the moment the stream ends decides the fans.

**Viewers** (display only, plus the peak on the card): base = 12 + fans / 8 (the fans part capped at 9000),
x1.5 when great, x0.5 when lagging, plus 0 to 4 people who come and go. They ramp up from 0 over the first 10 s.
While paused the count is not shown.

**Reading chat.** A tap on her while live gives +1 fan, for the first 10 taps of a stream.

**Superchats.** A stream gets 1 superchat when its focus is shorter than 10 min, 1 or 2 below 25 min, and
1 to 3 from 25 min on (so short streams cannot be farmed for coins). A superchat can only be thanked while its
stream is on air: its banner goes away when the stream is stopped or skipped. They are spread
evenly over the stream, each shifted by up to 5 % of its length. Number, times and amounts are fixed when the
stream starts and survive a reboot.

| Amount | Chance |
|---|---|
| 20 coins | 5 %, only with 250 fans or more |
| 8 coins | 35 % (40 % under 250 fans) |
| 3 coins | 60 % |

A superchat that arrives while the board is awake pays its coins, gives +2 joy, logs `Superchat +N coins` and shows
the banner on the Studio (or the chip on Home). Answering within 8 s pays the same amount again. Superchats that had
not arrived when the stream ended (for example the board was asleep) are paid at the end without a banner.

**End of a stream:**
| Reward | Amount |
|---|---|
| XP | +L, +20 after a full set, +L/5 for Study w/ me |
| Coins | +L/5, +10 after a full set |
| Her stats | joy +10, food -5, energy -5 |
| Fans | 2 x L, +50 after a full set. Then x1.5 for a great stream or x0.5 for a lagging one. Then +10 % for Free talk. At least 1. |
| Fan mail | +1, or +2 after a full set (at most 9 unopened) |
| Raid | always after a full set, otherwise 1 stream in 10: +10 fans at once, +15 more (and +5 joy) if the raiders are welcomed |
| Log | `Karaoke 25m +50 fans` |

**Type bonuses:**
| Type | Bonus |
|---|---|
| Study w/ me | +L/5 XP |
| Karaoke | fans send more treats (5.10) |
| Gaming | fans send more coin letters (5.10) |
| Free talk | +10 % fans |

A stopped or skipped stream gives none of this. Its superchats that had already arrived stay paid.

### 5.9 Fan goals
Goals at 50, 100, 250, 500, 1,000, 2,500, 5,000, 10,000, 25,000, 50,000, 100,000, 250,000, 500,000 and 1,000,000
fans. Reaching goal number i (starting at 0) pays 10 + 5 x i coins: 10 coins for 50 fans up to 75 coins for a
million. The log gets `1000 fans! +30 coins`. The Studio bar shows the progress from the previous goal to the next.

### 5.10 Fan mail
Opening a piece of mail gives +4 joy and one gift. What fans send depends on the type of the last stream:

| Gift | Default | After Karaoke | After Gaming |
|---|---|---|---|
| common treat (Cupcake, Cream Roll or Berry Cupcake) | 50 % | 58 % | 32 % |
| rare treat (Choc Cake or Blueberry Cake) | 20 % | 22 % | 14 % |
| Tiramisu | 10 % | 12 % | 6 % |
| "Fan letter" with 5 to 12 coins | 20 % | 8 % | 48 % |

Log: `Fan mail: Cupcake` or `Fan letter +8 coins`.

### 5.11 Mini-game rewards
Every finished game costs 10 energy and 5 food, gives +3 XP and logs `{Game}: {score}`. A good game is a clip that
brings fans: +5 for a "great" result, +3 for "nice", +1 otherwise, and 0 when nothing was scored.

| Game | Score n | Prize | Joy | Coins | Great | Nice |
|---|---|---|---|---|---|---|
| Aim | targets hit (clover = 3) | none | min(30, 2n) | n / 2 | n ≥ 18 | n ≥ 9 |
| Karaoke | notes hit, 0 to 5 | n Cupcakes | min(30, 3n) | n / 3 | n ≥ 4 | n ≥ 2 |
| Gacha | capsule tier 0 to 2 | 1 treat: common = Cupcake, Cream Roll or Berry Cupcake. Rare = Choc Cake or Blueberry Cake. Super rare = Tiramisu. | 8 + 6 x tier | 10 for a super rare | super rare | rare |
| Blob Pop | points | n / 15 Berry Cupcakes | min(30, n / 2) | n / 8 | n ≥ 50 | n ≥ 30 |

---------------------------------------------------------------------------------------------------
## 6. Animation timing

The UI runs on one 50 ms LVGL timer (`ui_tick`). Mini-games run on their own 20 ms timer. Character images advance
by elapsed time, so a pose always starts at its first frame.

**Character animations** (same timing for the day and the night set unless noted). An animation plays once and then
loops from its loop point.

| Animation | Steps | Step | Full pass | Loops from |
|---|---|---|---|---|
| idle, tired, sing, game | 6 | 120 ms | 0.72 s | start |
| study, sick | 6 | 160 ms | 0.96 s | start |
| talk | 18 | 120 ms | 2.16 s | start |
| hi | 7 | 100 ms | 0.7 s | 0.2 s |
| love | 14 | 100 ms | 1.4 s | 0.2 s |
| angry | 14 | 100 ms | 1.4 s | 0.5 s |
| sulk | 16 | 100 ms | 1.6 s | 0.8 s |
| rude | 13 | 120 ms by day, 100 ms at night | 1.56 s / 1.3 s | 1.2 s / 1.0 s |
| eat | 28 | 100 ms | 2.8 s | 1.4 s |
| chew | 14 | 100 ms | 1.4 s | start |
| cheer | 5 | 100 ms | 0.5 s | start |
| sleep | 18 | 100 ms | 1.8 s | start |

**Reactions and moments:**
| Moment | Timing |
|---|---|
| hop | 12 px up and back, 180 ms each way |
| sick shiver | ±2 px for 200 ms every 2 s |
| Zzz | rises 30 px and fades over 2 s, repeats after 1 s, the second one 1 s behind |
| wheel buttons | pop from 0.6 to 1.0 with overshoot, 220 ms, 25 to 40 ms stagger |
| shake (refusal, disabled button) | 360 ms, 3 swings, ±6 px |
| floating heart, coin, clover on the Studio | up 46 px and fade, 0.8 s |
| chat bubble | up 40 px and fade, 2.8 s |
| superchat flash | 0.7 s |
| superchat answer window | 8 s |
| raid answer window | 5 s |
| go-live countdown | 3 s |
| feedback chips | 1.5 to 3.6 s, default 2.5 s on Home and 2.2 s on the Studio |
| eat action | 2.8 s animation + 1.5 s reaction |
| cooking | 2 s steam, then the result for 3.5 s (4.5 s when burnt) |
| stream-over card | closes after 4.5 s + 1.8 s per extra reward pill |
| upgrade | 3.0 s flicker, flash, reveal at 3.2 s, closes at 12 s |
| good-night card | 1.4 s before deep sleep, 1.8 s before power off |

---------------------------------------------------------------------------------------------------
## 7. Sound events (`sound.cpp`)

Square-wave note patterns through the ES8311 codec (16 kHz). The Sound switch mutes all of them. `BEEP n` plays
pattern n.

| n | Enum | Pattern | Used for |
|---|---|---|---|
| 0 | `SND_TAP` | 2 kHz, 15 ms | buttons, countdown ticks, reading chat |
| 1 | `SND_EAT` | C6 E6 G6, 60 ms each | eating |
| 2 | `SND_HAPPY` | C6 90 ms, G6 130 ms | pat, happy reactions, fan mail, party, raid welcome, capsule reveal, lucky target, a pop of 6 or more blobs |
| 3 | `SND_DUST` | G3, 80 ms | new dust |
| 4 | `SND_SICK` | 660 Hz 140 ms, 440 Hz 220 ms | she got sick, the Leaves dialog |
| 5 | `SND_FOCUS_DONE` | C5 E5 G5 C6 E6 | a focus phase (stream) finished |
| 6 | `SND_BREAK_DONE` | G5 E5 C5 | a break finished, good-night card |
| 7 | `SND_GROW` | 8-note arpeggio C5 to E7 | upgrade reveal, level up, fan goal |
| 8 | `SND_WARN` | 3 x 880 Hz, 120 ms | neglect dialog, reset hold complete |
| 9 | `SND_CATCH` | 3 kHz, 20 ms | target hit, blobs popped |
| 10 | `SND_GO_LIVE` | C5 E5 G5 C6 | the stream starts |
| 11 | `SND_SUPERCHAT` | E6 70 ms, B6 160 ms | a superchat arrives |
| 12 | `SND_PRIZE` | 900 Hz click, then G5 B5 D6 | a Karaoke note hit |
| 13 | `SND_COIN` | B6 50 ms, E7 90 ms | a purchase, a superchat thanked |
| 14 | `SND_COOK` | E6 150 ms, C6 220 ms | a dish is ready |
| 15 | `SND_RAID` | G5 C6 G5 C6 G5 C6 | raiders arrive |
| 16 | `SND_MISS` | 110 Hz, 120 ms | misses, refusals, burnt beef, things she cannot do |
| 17 | `SND_SHAKE` | 300 / 600 Hz alternating, 60 ms | a Gacha crank |
| 18 | `SND_GAME_END` | G5 C6 E6 G6 | game result card |

---------------------------------------------------------------------------------------------------
## 8. Dev / QA serial commands

USB CDC serial at 115200 baud, one command per line. App commands (`devcmd.cpp`) are case-insensitive and answer
`OK ...` or `ERR ...`. Any app command except `POWER` wakes the screen. The transport commands below must be upper
case.

**Transport and input** (`devhook.cpp`), also wrapped by `tools/devctl.py`:
| Command | Effect |
|---|---|
| `PING` | answers `PONG` |
| `SHOT` | `SHOT <w> <h> <nbytes>`, the raw RGB565 screen (overlays blended in), then `END` |
| `TAP <x> <y>` | a 120 ms press |
| `HOLD <x> <y> <ms>` | a long press |
| `DRAG <x1> <y1> <x2> <y2> <ms>` | a press that moves in a straight line |

`tools/devctl.py` (run with `~/.venvs/esp/bin/python`): `build`, `flash`, `shot out.png` (round mask applied),
`tap X Y`, `hold X Y MS`, `drag X1 Y1 X2 Y2 MS`, `cmd "TEXT" [seconds]`, `log [seconds]`, `wait SECONDS`. Steps are
chained with `--`. The port comes from `TAMA_PORT` (default `/dev/cu.usbmodem1101`).

**State and navigation:**
| Command | Effect |
|---|---|
| `STATE` | one JSON line, see below |
| `SCREEN <name>` | tiles: `stats home studio study settings`. Overlays: `care feed games golive shop kitchen cooking burnt aim karaoke gacha puzzle result done growup alert leaves welcome goodnight reset skip`. `party` plays the thanks party. |
| `SWIPE l\|r` | next / previous tile |
| `SCROLL <dy>\|top` | scroll Stats or Settings |
| `HELP` | lists the main commands |

**Sim:**
| Command | Effect |
|---|---|
| `SET <stat> <value>` | `hunger happy energy hygiene weight xp coins care age_h neglect_h streak today_min sessions dust fans mail` |
| `STAGE 0\|1` | v1.0 / v2.0 |
| `EVOLVE` | run the upgrade scene (applies it if she is v1.0) |
| `POSE <name>` | force a pose for 10 s on Home, Timer and Stats: `idle blink happy sad sleep eat study sick sing prize cook hi angry love tired sulk rude cheer chew game talk`, or `none` |
| `ANIM <name>` | play a Home action: `eat bath med pet refuse happy hi angry rude sad prize cook` |
| `DUST [n]` | add 1 to 3 dust levels |
| `POLISH` | polish her (with the animation) |
| `SICK 0\|1` | cure / make sick |
| `SLEEP 0\|1` | lights on / off |
| `FEED <item>` | eat an item without using one up |
| `NAME <name>` | set the name (A-Z, 0-9, `-`, 8 characters) |
| `COINS <n>`, `XP <n>`, `LEVEL <n>` | set |
| `PANTRY <item> <n>` | set a pantry count (item keys from 5.6) |
| `ALERT neglect\|leaves\|none` | open or close a dialog |

**Studio, kitchen, shop, games:**
| Command | Effect |
|---|---|
| `STREAM <study\|karaoke\|gaming\|talk> [now]` | go live from the Studio with the 3-2-1 countdown, or at once with `now` |
| `SUPERCHAT` | one superchat now (only while live) |
| `THANKS` | answer the newest superchat as a tap would: `doubled` or `too late` |
| `RAID` | raiders arrive (+10 fans) and the Studio opens. `RAID welcome` welcomes them, `RAID miss` sends them away. |
| `CHAT` | read chat as a tap on her would |
| `PARTY` | play the "Thanks for watching!" party |
| `BURN 0\|1\|auto` | the fried beef never / always burns, or back to chance |
| `COOK <jam\|salad\|pie\|beef>` | cook for free and show the result |
| `BUY <item>` | buy one item at the shop price |
| `GAME <aim\|karaoke\|gacha\|puzzle>` | start a game. `GAME <game> end [score]` ends it with that score (for Gacha the tier 0 to 2). |
| `SHAKE` | a shake, exactly as the IMU would report it |

**Time, timer, settings:**
| Command | Effect |
|---|---|
| `FAST <n>` | run the game clock n times faster (1 to 3600) |
| `TIME HH:MM` | set the clock |
| `SKY day\|dusk\|night\|auto` | force the Home room |
| `TIMER <verb>` | `start pause resume reset skip done focus break long idle`, or `sec <n>` to set the seconds left |
| `PRESET 25\|50\|15\|custom` | pick a timer preset |
| `BRIGHT 1-5`, `SOUND 0\|1`, `BEEP 0-18` | brightness, sound, play a sound |

**Storage, power, diagnostics:**
| Command | Effect |
|---|---|
| `SAVE` | save now. Two variants that write an old save layout are in section 10. |
| `LOAD` | load the save again (runs the same upgrade steps as a boot) |
| `RESET` | factory reset as in Settings |
| `WIPE` | erase everything, settings included |
| `POWER screenoff\|wake\|sleep\|off\|menu` | screen off, wake, deep sleep, power off, open the Power dialog |
| `POWERINFO` | battery, wake cause, reset reason, the two power settings, seconds to the next wake |
| `DIAG` | reset reason, crash count, last assert, free heap and PSRAM |
| `PERF`, `BENCH` | render statistics, full redraw time per tile |
| `TOUCHLOG 0\|1` | print raw touch transitions |
| `HOMEHIDE <mask>`, `HIDESCENE 0\|1` | hide parts of Home (1 or 2 stats, 4 character, 16 clock and pill, 32 Care and chip, 64 scene, 128 shadow) or the scene pictures, for redraw timing |
| `FLUSH`, `FLUSH dma`, `FLUSH default dma\|gfx` | show or switch the display flush path |
| `HANG` | busy-loop on purpose: the watchdog must reboot the board |

**`STATE` fields:** `stage form name hunger happy energy hygiene weight xp level coins care sick asleep lights_off
dust age_h neglect_h`, `pantry` (an object with the 14 item keys), `live stream viewers peak quality superchats
sc_coins sc_stream sc_done chat_fans raid`, `timer remain session done_in_set preset today_min sessions
today_sessions streak best_streak fans mail dishes times_sick fast clock sky bright sound sound_hw screen tile
last_reset crashes heap psram uptime_s`.
- `form` is `v1` or `v2`. `stream` is `study`, `karaoke`, `gaming` or `talk`. `quality` is 0 lagging, 1 fine,
  2 great. `sc_stream` is the superchat coins of the running or last stream, `sc_done` the superchats already paid
  in it.
- `timer` is `IDLE`, `FOCUS`, `PAUSED`, `BREAK`, `LONG_BREAK` or `DONE`.
- `screen` is the tile name, or the open overlay: `care feed games golive shop kitchen cooking aim karaoke gacha
  puzzle result done growup alert welcome goodnight`.

---------------------------------------------------------------------------------------------------
## 9. Assets and art pipeline

**Compiled into the firmware:**
| Data | Files | Content |
|---|---|---|
| Character and rooms | `pixart.h`, `pixart.c` | 204 character frames (about 301 KB of palette indices), 366 animation steps, 76 colours, and four 112x84 RGB565 rooms: living room, bedroom, stream room offline, stream room on air |
| Sprites | `sprites.h`, `sprites.c` | 72 sprites, about 200 KB: 15 items, 35 icons, 10 UI glyphs, `gm_pot_big`, 11 digits. Each is `const lv_img_dsc_t spr_<name>`, stored as `LV_IMG_CF_INDEXED_8BIT` or `LV_IMG_CF_TRUE_COLOR_ALPHA`, whichever is smaller. |

Sprite names:
- **Items:** `it_strawberry it_apple it_salad it_pie it_jam` (vector, 60 px), `it_cupcake it_berrycup it_roll
  it_choccake it_bluecake it_tiramisu it_beef it_rawbeef it_steak it_clover` (pixel art, 24 px).
- **Icons:** `ic_feed ic_bath ic_sleep ic_med ic_kitchen ic_study ic_timer ic_stats ic_settings ic_heart
  ic_heart_empty ic_coin ic_bolt ic_drop ic_sick ic_warn ic_lock ic_sun ic_sparkle ic_star ic_zzz ic_flame ic_trophy
  ic_note ic_target ic_capsule ic_blob ic_mail ic_live ic_cake ic_shop ic_pad ic_chat ic_mic ic_dust`.
- **UI glyphs (white):** `g_back g_check g_close g_minus g_plus g_mute g_pause g_play g_reset g_skip`.
- **Other:** `gm_pot_big`, `dg_0` to `dg_9`, `dg_colon`.
- Helpers: `spr_digits[10]`, `spr_all[]` / `spr_ns[]`, `spr_native_scale()`, `spr_get(src, nominal)`,
  `spr_resample(src, w, h)`.

**Source art:**
- `art/pixel/day/*.gif`, `art/pixel/night/*.gif`: the artist's 64x64 character animations (idle, hi, eat, angry,
  love, tired, sulk, rude, and sleep at night).
- `art/pixel/bg/living_room.png`, `bedroom.png`: the artist's 112x84 rooms.
- `art/pixel/bg/stream_room.png`, `stream_room_live.png`: generated.
- `art/pixel/food/*.png`: the artist's 24x24 foods (six bakery treats and the fried beef).
- `art/png/<group>/<name>.png` with `art/png/manifest.txt` (name, group, native scale): every sprite as a PNG. The
  compiled groups are `item`, `icon` (icons and UI glyphs), `game` and `digit`.

**Pipeline** (run with `~/.venvs/esp/bin/python`):
1. `tools/gen_stream_room.py` draws the two stream-room pictures in code: the same room with the lights on, and
   dimmed to navy with every screen, sign and light lit.
2. `tools/gen_pixel.py` runs step 1, then:
   - builds the derived animations: chew and cheer cut from eat, study / sing / game / talk as idle plus a prop,
     sick as tired with a pale green face, the day sleep as the night sleep recoloured,
   - writes `pixart.h` and `pixart.c` into `tamagotchi/` and `cyd_tamagotchi/`, and the pre-scaled room backdrops
     `cyd_tamagotchi/pixroom.[ch]`,
   - copies the foods to `art/png/item/`, recolours the fried beef into `it_rawbeef` and `it_steak`, draws
     `it_clover` and the eleven studio and game icons (`ic_target ic_capsule ic_blob ic_mail ic_live ic_cake
     ic_shop ic_pad ic_chat ic_mic ic_dust`),
   - updates `art/png/manifest.txt`, the list of sprites to compile (it drops sprites that are no longer used),
   - writes the contact sheet `art/preview/pixel_anims.png` (every animation, day and night).
3. `tools/gen_sprites.py` turns the manifest's PNGs into `tamagotchi/sprites.[ch]`. It skips the one retired
   character group that the manifest still lists.
   `tools/gen_sprites_cyd.py` does the same for the CYD at its smaller sizes.

The other vector sprites (five food items, 24 icons, the glyphs, the pot and the digits) are checked-in PNGs. The
pixel pipeline above does not redraw them.

`tools/devctl.py build` compiles with arduino-cli (`esp32:esp32:esp32s3`, 16 MB flash, OPI PSRAM, `-O2`), and
`flash` uploads.

---------------------------------------------------------------------------------------------------
## 10. Save compatibility

Everything is stored in the NVS namespace **`tuffet`**. The name is part of the save format: renaming it would wipe
every existing pet. The same goes for `PET_MAGIC` (`0x54554602`). Neither may ever be renamed.

| Key | Content |
|---|---|
| `pet` | the `Pet` struct |
| `tmr` | the timer state |
| `log`, `logh`, `logc` | the 8-line log |
| `past`, `pastc` | up to 5 past versions |
| `set` | settings (`SET_MAGIC 0x53455402`) |
| `pwr` | the two power settings |
| `flushdma` | the display flush mode |

The game saves 2 s after any stat change and at least every 30 s, and before sleep or power off.

**The `Pet` layout is frozen at 336 bytes.** A `static_assert` in `pet.h` pins `fans` at offset 116, `studioMagic`
at 140, `pantryBase` at 284, `mail` at 315, `pantryMore` at 318 and the total size. New fields must come out of the
reserved bytes (`rsvStudio`, `rsvA` to `rsvD`). Pantry counts live in fixed slots (`SLOT` in `pet.cpp`):

| Slot | Item | Slot | Item |
|---|---|---|---|
| 0 | Raw Beef | 9 | Cupcake |
| 1 | unused | 10 | Berry Cupcake |
| 2 | Strawberry | 11 | Cream Roll |
| 3 | unused | 12 | Choc Cake |
| 4 | Apple | 13 | Blueberry Cake |
| 5 | Juicy Steak | 14 | Tiramisu |
| 6 | Fruit Salad | 15 | Burnt Beef |
| 7 | Apple Pie | 16 | unused |
| 8 | Jam Toast | | |

**What `store_init()` accepts:**
1. A 336-byte `pet` with the right magic: loaded as it is.
2. A 320-byte `pet` (the layout before `pantryMore` existed): loaded and extended with zeros, plus 2 cupcakes and the
   log line `Bakery opened! +2 cupcakes`.
3. Anything else: a fresh game.

**One-time migration of a garden-era save.** Before the studio existed the game was a vegetable garden, and the 144
bytes that are now the studio block held its six plots. A save whose `studioMagic` is not `STUDIO_MAGIC`
(`0x314D4953`, "SIM1") is such a save and is migrated on load:
- The produce she can no longer use is paid out in coins at the old sell prices and its slots are cleared: carrot
  (slot 0) 2 coins each, turnip (slot 1) 3, pumpkin (slot 3) 8, carrot soup (slot 5) 12. The log gets
  `Veggies sold +N coins`.
- The studio block and the reserved bytes that held seed counts, decor and other garden bookkeeping are zeroed, and
  the block is stamped with `STUDIO_MAGIC`. The save is written back at once, so this runs only once.
- Kept as they are: stats, XP, coins, strawberries, apples, dishes, treats, focus totals and the streak. The fan
  count is the field that used to count harvested vegetables, and the fan-mail count is the byte of the old
  "rain pending" flag (limited to 9), so both keep their old values.
- A pet still named `TUFFET` (the old default) is renamed `SIM`.

Test hooks: `SAVE v2` writes the 320-byte layout, and `SAVE garden` writes a garden-era save with 5 carrots,
2 turnips, 1 pumpkin and 1 soup (36 coins of produce) and no studio stamp. `LOAD` after either runs the path above.

---------------------------------------------------------------------------------------------------
## 11. CYD port

`cyd_tamagotchi/` is a port of the same game for the ESP32 "Cheap Yellow Display" (320x240 LCD, no PSRAM), with a
rectangular layout and its own UI files. It uses the same pixel art (`tools/gen_pixel.py` writes `pixart.[ch]` and
the pre-scaled room backdrops for it) and gets its sprites from `tools/gen_sprites_cyd.py`. Its board notes and build steps
are in `cyd_tamagotchi/README_CYD.md`. Everything above describes the round AMOLED firmware.
