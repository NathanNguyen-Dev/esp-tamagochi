# TUFFET'S GARDEN: design spec v2 (single source of truth for the build)

Device: Waveshare ESP32-S3-Touch-AMOLED-1.75, round 466×466 AMOLED, LVGL 8.4, RGB565 (no swap).
Mockups: `art/preview/screen_*.png` (real sprites and real LVGL font bitmaps). Contact sheets are `states_home.png`, `states_farm.png` and `states_more.png`. The sprite sheet is `sheet.png`.
When this doc and a mockup disagree, **this doc wins**. v1 (Lumbit) assets are gone from the generated output; they remain only in git history.

---------------------------------------------------------------------------------------------------
## 1. Concept

**Tuffet** is a little garden bunny in a flat, bold-outline storybook style. You raise her by caring for her, growing a vegetable patch, cooking for her and studying beside her: every finished focus session rains on the garden.

Her look is ORIGINAL, and differs deliberately from Miffy, Peter Rabbit, Molang and Cinnamoroll:
- **Fur:** warm biscuit colour (not white).
- **Ears (exactly two, different):** ONE long upright ear on her left (viewer's left) with a pink inner, and ONE **lop ear** that flops over the crown and hangs down past her right cheek (pink inner stripe). Never two upright ears.
- **Proportions:** chibi. The wide mochi head is about 60 % of her height (excluding the ear), on a small pear body that is mostly the overalls, with stubby oval arms and feet.
- **Face (v4 deadpan):** two tiny solid ink dot eyes set very wide apart (no catch-lights, no blush), a tiny pink nose and a tiny mouth: a short flat line by default, or a little "o", a wobble or a tongue-out (**never an X mouth, never an "ω" mouth**), low on a wide "mochi" head. The comedy is earnest seriousness about trivial tasks.
- **Clothes:** small **tomato-red (`E8574A`) gardener overalls**: shorts with a bib and a leg notch, never a dress. There are no buttons, pocket, leaf patch or flower.
- **Hat:** a small **straw hat (`F7D47C`) with a GREEN band (`7CC461`)**. It has no blue band and no red flower, and is tilted toward the lop ear; the upright ear pokes through a slit in the brim. Grown form only. Gags take it off: it flies off in happy, slips in sad, lies on the ground while she sleeps, and is replaced by an ice pack when sick.

| Form | Name | Look | Sprite prefix |
|---|---|---|---|
| 0 | **Kit** | 90 % of the grown size, slightly bigger head, a two-leaf green sprout instead of the hat | `kit_` |
| 1 | **Tuffet** (grown) | full size with the straw hat | `bun_` |

Growing up (kit → grown) is the only evolution, so the asset count stays sane. The nickname defaults to "Tuffet" and can be renamed in Settings (`TUFFET, CLOVER, BISCUIT, PEBBLE, MAPLE, JUNIPER, SORREL, BRAMBLE`). Pronoun in copy: "she".

---------------------------------------------------------------------------------------------------
## 2. Visual system

### 2.1 Direction
- Every page is a **round storybook picture**: a flat-colour **scene disc** (radius 198, centre 233,233) inside a **cream frame ring** (radii 198–204, `FFF4DE`, 6 px).
- Outside the frame is the **true-black rim** (pixels off), which holds the thin stat or timer arcs and the page dots.
- **v4 (current): sprites are anti-aliased, naive hand-inked picture-book art (wobbly brush line, §2.7) rendered at final display resolution** (no pixel art, no integer up-scaling). Flat colours, uniform round-capped **ink outlines** (≈4.4 px on the Home bunny, 3–3.4 px on items/crops/decor, 2.8 px on 40 px icons) and at most one flat tone. See §2.7.
- LVGL vector shapes use a **3 px ink (`2A1E1B`) border** so they match the sprites.
- There are no gradients. Scenes are a handful of big flat LVGL circles.

### 2.2 Palette
| Token | Hex | Use |
|---|---|---|
| BG | `000000` | rim outside the frame |
| INK | `2A1E1B` | all outlines/borders, primary text on light surfaces |
| PAPER | `FFF4DE` | frame ring, chips, buttons, panels, Study/Stats/Settings/Kitchen discs |
| PAPER2 | `F3E3C3` | list rows, tiles, Feed/Market disc |
| PAPER3 | `E6D2AC` | disabled fill, bar tracks on paper, inactive dots on paper |
| TXT_DIM | `7A6A5E` | secondary text on paper |
| MUTE | `A89A8C` | disabled text, paused digits |
| SKY | `A9DEF9` | day sky |
| SKY_DUSK | `F9C59A` | 17:00–19:59 |
| SKY_NIGHT | `26315F` | 20:00–05:59 (and lights off) |
| HILL | `62B544` | front hill / field (v4: bolder picture-book green) |
| HILL_BACK | `3F9440` | back hill |
| HILL_SHADOW | `357F37` | pet ground shadow |
| NIGHT hills | `4F7F45` / `3F6B3A` | hills at night |
| SOIL / SOIL_DARK | `9A6440` / `6E4428` | plots, furrows |
| RED | `E8473E` | Focus, primary action buttons, warnings |
| GREEN | `6CC24A` | Break, confirm buttons, "Plant", XP bar |
| BLUE | `2F6FD6` | Long break, water text |
| YELLOW | `FFD23F` | selected tab, hub, energy arc |
| ORANGE | `F58A2A` | hunger arc, catch-game timer |
| PINK | `FF5D7A` | happy arc |
| WATER | `7CCBF2` | clean arc |
| TRACK | `3A302B` | arc tracks in the black rim |
| DOT_OFF | `5A4E48` | inactive page dot on black |
| COIN_TXT | `C9961A` | "+5" coin text |
| TABLECLOTH | `F4B9B2` | kitchen checks |

Sprite colours live in `art/palette.txt` (35 chars → hex).

### 2.3 Typography
| Role | Font |
|---|---|
| Page titles, big headings ("Garden", "Session done!") | `lv_font_montserrat_24` or `_20`, INK, Title case |
| Body, chips, buttons, list labels | `lv_font_montserrat_16` |
| Captions, sub-labels, badges | `lv_font_montserrat_14` / `_12` |
| Clock & timer | **digit sprites** `spr_dg_0..9` (36×54 native, ns 3) + `spr_dg_colon` (12×54), rounded bold strokes, white, recoloured (INK on sky/paper, PAPER at night). Clock = `spr_get(d, 2)` (24×36), timer = native (zoom 1). Advance = glyph width + 1 px |

`unscii` is no longer used, because pixel text clashes with storybook. The separator is "•" (`"\xE2\x80\xA2"`); never use "·" or "›".

### 2.4 Shapes, sizes, touch
- **Chip:** h 32, radius 16, PAPER + 2 px INK border, padding 15, optional icon ×1 (20 px).
- **Round button:** PAPER + 3 px INK border, icon ×2. Sizes: Ø68 care, Ø60 toolbar, Ø88 radial. Pressed state = PAPER2 + scale 0.94.
- **Primary pill:** fill RED/GREEN/YELLOW, 3 px INK border, Montserrat 20; text PAPER on RED, INK on others.
- **Tiles/rows:** PAPER2, 2 px INK border, radius 14–16.
- **Targets:** ≥ 56 px (use `ext_click_area` on Ø38 steppers).
- **Page dots:** 5 dots. On black (y 446): active 22×8 PAPER pill, others Ø8 DOT_OFF. On paper pages where the rim is busy (Study, y 422): active INK, others PAPER3.
- **Coordinates:** all are **element centres** in screen space unless given as x,y,w,h.

### 2.5 Sprites in LVGL (v3 size / zoom contract)
**Sprites are drawn at zoom 1. There is no pre-scaling any more.** Every PNG is rendered at its *largest* use and
carries a native scale `ns` = the old nominal integer scale it already includes (listed in `sprites.h` after each
name and in `spr_ns[]`). Layout code keeps passing the old nominal scales:

```c
const lv_img_dsc_t *sx(const lv_img_dsc_t *src, int scale) { return spr_get(src, scale); }  // the whole function
```
`spr_get(src, s)` returns `src` itself when `s == ns` (zoom 1, the normal case). For other scales it returns a
cached **area-averaged** TRUE_COLOR_ALPHA copy of `round(w·s/ns) × round(h·s/ns)` in PSRAM (≤ 384 cache entries).
`sprites.h` defines `SPR_NATIVE 1` and `SPRITES_NATIVE_RES 1` (the latter already makes `art_scale()` return 1).
Remove `lv_img_set_antialias(false)` (harmless either way). `art_scale()` must stay 1 (it is also the 1 px digit gap).

| Group | Native px (zoom 1) | ns | Other uses via `spr_get` |
|---|---|---|---|
| Bunny `kit_*` / `bun_*` (one shared 180×192 canvas, feet baseline y 184; the bun fills ≈ 180 px of height, the kit ≈ 165) | 180×192 | 3 | ×2 → 120×128 (Study, Stats, games, dialogs). **Home must use nominal 3 (zoom 1); Pull/Shake/Catch may use 3 too, since the scenes have room** |
| Crops (plant ≈ 55–65 px; soil mound 72 px wide fits the 92 px plots) | 84×84 | 3 | – |
| Items (produce, dishes, seed packets) | 60×60 | 3 | ×2 → 40, ×1 → 20 |
| Icons `ic_*` | 40×40 | 2 | ×1 → 20 (chips/rows) |
| `ic_sleep`, `ic_mud` | 60×60 | 3 | ×2 → 40, ×1 → 20 |
| UI glyphs `g_*` (white) | 32×32 | 2 | ×1 → 16 |
| `g_play`, `g_pause` (white) | 48×48 | 3 | ×2 → 32 |
| Decor `dc_*` | 64×64 | 2 | ×1 → 32 |
| `gm_basket` | 120×72 | 3 | ×2 → 80×48 |
| `gm_tree`, `gm_tree_shake` | 192×192 | 3 | – |
| `gm_turnip_pull_0/1` | 128×128 | 4 | ×2 → 64 (games picker) |
| `gm_pot_big` | 96×96 | 3 | – |
| `gm_sun_big` | 64×64 | 2 | – |
| `gm_cloud_big` | 80×40 | 2 | ×1 → 40×20 |
| `gm_raindrop` | 16×24 | 2 | ×1 → 8×12 |
| `gm_bug` | 32×32 | 2 | – |
| Digits `dg_0..9` / `dg_colon` (white) | 36×54 / 12×54 | 3 | ×2 → 24×36 / 8×36 (clock) |

- **Formats:** 127 of 128 sprites are `LV_IMG_CF_INDEXED_8BIT` (256-entry palette with per-entry alpha + 1 byte/px,
  quantised in premultiplied space; visually lossless), `gm_raindrop` is `TRUE_COLOR_ALPHA`. LVGL's built-in decoder
  draws INDEXED images line by line at zoom 1: **never call `lv_img_set_zoom/angle` on an indexed sprite** (use the
  `spr_get` copy, or obj-level `style_transform_zoom`, which renders through a layer and is fine, e.g. `anim_pop`).
- `img_recolor` works on both formats: white `g_*`/`dg_*` are tinted (usually INK); sleep dim = recolor `1A2350` opa 110.
- Positions in this doc are element **centres**, so they still hold; sizes come from `lv_img_dsc_t`, never hard-coded.
- **Memory:** flash 1.53 MB of const pixel data (was 0.53 MB in v2). PSRAM: only the `spr_get` copies (a full ×2 pose set
  for one form ≈ 15 × 46 KB = 0.7 MB; build lazily as poses are shown).
- **Sick** frames are already tinted (pale sage fur).

### 2.6 Scene recipes (LVGL objects, static; build once per page)
The scene disc is `lv_obj` 396×396 at (35,35), `radius LV_RADIUS_CIRCLE`, `clip_corner true`, no scroll. Its children are big circles (`radius CIRCLE`, 3 px INK border). On top of it is the frame ring: a Ø408 `lv_obj` at (29,29), transparent bg, 6 px PAPER border.

| Scene | Children (screen coords; circle = centre/radius) |
|---|---|
| **Meadow** (Home) | sky fill = time-of-day sky; back hill circle (110,642) r 360 HILL_BACK; front hill (330,760) r 470 HILL |
| **Field** (Garden) | SKY fill; field circle (233,610) r 460 HILL (top edge at y 150) |
| **Paper** (Study, Stats, Settings, Kitchen) | PAPER fill (Kitchen also: tablecloth checks 30×30 TABLECLOTH from y 300, plus a 4 px INK line at y 300) |
| **Shop** (Market, Feed) | PAPER2 fill (Market: striped awning above y 112: 27 px stripes RED/PAPER, BLUE/PAPER on the Buy tab; scallop circles Ø32 at y 112) |
| **Game hills** | SKY + one hill circle (233, 740–800) r 440 |

- **Meadow flowers (v3 cuteness pass, Home/Meadow only):** 7 static Ø7 circles, no border, on the front hill:
  (76,330) PAPER, (150,352) PINK, (300,338) PAPER, (352,318) YELLOW, (404,352) PINK, (118,300) YELLOW, (262,378) PAPER.
  At night they are all `C9D9E8`. Clouds (`gm_cloud_big`) now have a tiny sleepy face; the sun has a smile.

Keep it static: animated things are small sprites only (pet, crops, clouds drift ±20 px every 10 s, raindrops). Never animate the hills or the disc.

### 2.7 Art direction v4: deadpan picture-book silliness (supersedes v3 polish)
Study sheet: `art/preview/tuffet_study_v4.png` (`tuffet_study.png` is the stale v3 study, kept for history only). Original character, no
copying: no X/ω mouth, not white, no plain twin ears or solid dress; only the genre principles of bold, naive picture books.

1. **Deadpan.** Eyes are tiny solid dots (6×7 px on the Home bunny) 56 px apart, with no catch-lights and no blush. The
   mouth is tiny. The default face is a flat line, i.e. serious concentration. Feelings come from body, ears and props.
2. **Hand-inked line.** Every stroke is a brush of round dabs (`tufflib.brush_path`). Its centre wanders by ±13 % of the
   width and its width breathes ±16 %, with low-frequency noise and slightly heavier ends. Base ink is 5.0 px at the
   180 canvas (×0.96 body scale, so ≈ 4.8 px). Crops, items, icons, glyphs, digits and game art all use the same brush.
3. **Oversized props, awkward bodies.** The bun is drawn at 0.96 of the canvas and the kit at 0.90 of that. Poses
   that would clip (happy jump, sleep sprawl, water) are auto-shrunk to fit (factor 0.90–0.93). Arms are stubby ovals and feet are planted apart.
4. **Physical comedy per pose:**

| Pose | Gag |
|---|---|
| idle_0 / idle_1 | stands perfectly still, deadpan; frame 1 = 4 % squash, ears settle |
| blink | flat line eyes |
| happy | stiff little jump (16 px): rigid body, feet dangling, arms straight out, lop ear flying, hat popped off above her head, "boing" ticks; ∩ eyes + "o" |
| sad | full-body droop: squashed 12 %, head sunk + tilted, upright ear fallen flat sideways, hat slipping, wobbly mouth |
| sleep_0 / sleep_1 | slumped "loaf" sprawl, feet splayed, head lolled, the upright ear flopped right across her face, hat on the ground; frame 1 breathes |
| eat_0 / eat_1 | **empty paws** at the chin, mouth open; frame 1 = cheeks stuffed huge, crumbs, chewing. **The real food is a separate overlay** (§9 `spr_pet_eat_hold`) |
| study_0 / study_1 | squinting with furrowed brows into a giant book held far too close (there is an upside-down carrot on its back cover); frame 1 tilts the book and head |
| sick | sage fur, woozy eyes (one spiral, one low dot), a lumpy blue **ice pack** flopped on her head with frosty ticks, sweat drop, wobbly mouth, ear flat, leaning. Nothing at the mouth |
| water | a watering can bigger than her torso, leaning back to hold it, tongue out |
| harvest | proud deadpan presentation with paws held out front. **The crop is a separate overlay** (see §9 `spr_pet_hold`) |
| cook | stirring a huge pot with a spoon taller than she is, tongue out |

5. **Flat bold colour.** No gradients or soft shading; one flat tone at most. Props use primary blue (`5A9BEA`), tomato red
   and carrot orange. Scenes are bolder and earthier: hills `62B544` / `3F9440` (§2.2), soil `A86E47`.
Character palette is unchanged from v3 (fur `F4D7AE`, overalls `E8574A`, straw `F7D47C`, band/leaf `7CC461`, ear inner
`F7AFAE`, nose `E86F72`, ink `2A1E1B`; full list in `tools/tufflib.py` `PAL`). Blush is no longer used. Tiny faces
on ripe crops, the sun, clouds, sunflower, scarecrow and the pull-game turnip are deadpan too: dot eyes, flat mouth.

---------------------------------------------------------------------------------------------------
## 3. Navigation

```
 swipe ←/→ (lv_tileview, 1 row, no wrap)          boot → HOME (or WELCOME on first run)
 [0 STATS] ⇄ [1 HOME] ⇄ [2 GARDEN] ⇄ [3 STUDY] ⇄ [4 SETTINGS]

 HOME:   tap pet = pat (heart pop, +2 happy, 30 s cooldown)
         CARE button → CARE radial: FEED → pantry picker │ GAMES → game picker → Catch / Pull / Shake → result
                                     BATH │ SLEEP (lights) │ MEDS │ COOK → KITCHEN
 GARDEN: tap plot → empty: SEED picker │ growing+dry: water │ ripe: harvest │ wilted: revive (water)
         toolbar: WATER ALL │ HARVEST ALL │ MARKET (Sell / Buy tabs)
 STUDY:  timer; on focus end → SESSION DONE overlay → garden rain (shown on GARDEN next visit)
 Global overlays: GROW UP, ALERT (neglect / sick), LEAVES (gentle run-away), WELCOME, SESSION DONE
```
- Overlays live on `lv_layer_top()` over a black backdrop (opa 150–165), or are full-screen scenes. Close them by tapping the centre hub, by **swiping down**, or with the ✕/Done button. While an overlay is open, tileview scrolling is off.
- **Games picker:** a 3-item mini radial (Ø96 bubbles at radius 120, angles −90/30/150) showing `gm_basket` ×2 "Catch", `gm_turnip_pull_0` ×2 "Pull" and `gm_tree` ×1 "Shake", with a yellow "Games" hub in the centre. A game is locked (`ic_lock`) if energy < 10 or the pet is asleep or sick.
- **Screen sleep:** after 60 s idle. During FOCUS the screen dims to 20 % after 30 s and refreshes at 1 fps.
- **Shake:** on Home → hop "Wheee!" (+2 happy, 2 min cooldown). Shake is the input in the **Shake** game.

---------------------------------------------------------------------------------------------------
## 4. Screens (see mockups)

### 4.1 HOME (tile 1): `screen_home*.png`, `states_home.png`
| Element | Spec |
|---|---|
| Scene | Meadow. Sky by RTC: day/dusk/night; lights off forces night |
| Clouds | `gm_cloud_big` ×2 at (116,196), ×1 at (350,186); drift ±20 px |
| Decor slots | L (98,262) and R (372,262), ×2. Defaults: `dc_fence` L, `dc_sunflower` R. Bought decor can be assigned to a slot (tap a slot in Stats ▸ Decor, or Market ▸ Buy auto-places in the first free slot) |
| Clock | digits ×2 INK at centre (233,62) (PAPER at night); colon blinks 1 Hz |
| Info pill | 164×28 at (233,101), PAPER + 2 px INK. Left: `ic_coin` ×1 at (171,101) + coins (M16) at x 185. Right: battery 22×12 outline (2 px INK) at x 245 + GREEN fill (RED < 20 %) + "87%" at x 275. **While a study phase runs** this becomes a timer pill 128×28 with a 3 px RED border: `ic_study` ×1 + "18:14" in RED (tap → STUDY) |
| Stat arcs (rim) | `lv_arc` radius 219, width 9, track TRACK. hunger 200→240° ORANGE, happy 120→160° PINK, energy 300→340° YELLOW, clean 20→60° WATER. Fill from the start angle; RED when < 25 |
| Stat badges | Ø40 PAPER circles, 3 px border (INK, RED when < 25), at radius 172 on each arc's mid-angle: (101,123) `ic_food`, (101,343) `ic_heart`, (365,123) `ic_bolt`, (365,343) `ic_drop`; icons ×1 |
| Ground shadow | Ø-ish 120×16: use a 120×16 `lv_obj` radius 8, HILL_SHADOW, centre (233,314) |
| Pet | ×3, centre (233,222) |
| Mess slots | `ic_mud` ×3 at (148,322), (322,326), (110,296) |
| Status chip | y 346 (see priority table) |
| CARE button | Ø68 at (233,398), `ic_heart` ×2. Shows `ic_sleep` when lights are off |
| Dots | y 446, active = 1 |

**Status chip priority** (first match wins; `{N}` = nickname):
| State | Condition | Icon | Text colour | Copy |
|---|---|---|---|---|
| asleep | lights off | — | `5A5F86` | `Sleeping • lights off` |
| sick | sick | `ic_sick` | RED | `{N} feels sick` |
| neglect | neglectH ≥ 12 | `ic_warn` | RED | `{N} feels lonely...` |
| hungry | hunger < 25 | `ic_food` | ORANGE | `I'm hungry...` |
| muddy | messes ≥ 2 or hygiene < 30 | `ic_drop` | BLUE | `All muddy!` |
| harvest | any plot ripe | `ic_sparkle` | GREEN | `Veggies are ready!` |
| thirsty | any plot dry ≥ 1 h | `ic_water` | BLUE | `The garden is thirsty` |
| sleepy | energy < 20 or (22:00–07:00 and lights on) | `ic_sleep` | BLUE | `{N} is sleepy` |
| sad | happy < 25 | `ic_heart_empty` | PINK | `Play with me?` |
| studying | FOCUS | `ic_study` | RED | `Studying with you` |
| feedback | 2.5 s after an action | action icon | action colour | `Yum!`, `So fresh!`, `Feeling better!`, `Good night!`, `Watered!` |

**Pose priority:** asleep → `sleep_0/1`; running action anim; sick → `sick`; FOCUS → `study_0/1`; hunger < 25 or happy < 25 → `sad`; otherwise idle.
**Idle variety:** every 20–40 s, if nothing else is happening and a plot is dry or ripe, play `water` or `harvest` for 2 s.

### 4.2 CARE radial (overlay): `screen_care.png`
Backdrop black opa 165 over Home. Six Ø88 buttons at radius 148: icon ×2 at (cx, cy−8), label M12 at cy+26.

| Angle | Centre | Label | Icon | Action |
|---|---|---|---|---|
| −90° | (233,85) | FEED | `ic_feed` | pantry picker |
| −30° | (361,159) | GAMES | `ic_play` | games picker |
| 30° | (361,307) | BATH | `ic_bath` | bath anim, removes mud, hygiene 100 |
| 90° | (233,381) | SLEEP | `ic_sleep` | lights toggle |
| 150° | (105,307) | MEDS | `ic_med` | give medicine (disabled unless sick) |
| 210° | (105,159) | COOK | `ic_kitchen` | KITCHEN |

- **Disabled** buttons are drawn at opa 110 with MUTE labels; a tap shakes them and the hub shows the reason.
- **Hub:** Ø104 YELLOW + 3 px INK, "Care" M20 at (233,219) and `g_close` ×2 INK at (233,251).
- **Open animation:** items pop 0.6 → 1.0 (overshoot, 220 ms, 30 ms stagger).

### 4.3 FEED pantry (overlay): `screen_feed.png`
- Shop disc. Six Ø92 slots at radius 142, angles −90, −30, 30, 90, 150, 210 (centres (233,91), (356,162), (356,304), (233,375), (110,304), (110,162)). Each slot holds an item ×3 at (cx, cy−4) and a count badge (34×22 INK pill, "x5" M14 PAPER) at (cx+31, cy+33).
- Empty slots use PAPER3 fill, item at opa 90 and "x0".
- **Order:** best-owned first, by dishes (soup, pie, salad, jam) then raw (carrot, strawberry, apple, turnip, pumpkin). Show the first 6 with count > 0, then fill the rest with zero-count staples.
- The selected slot gets a 4 px RED border.
- **Hub:** Ø150 PAPER. Name M16 at (233,189), effect M12 TXT_DIM at (233,211), an **Eat** pill 96×40 RED at (233,247), and "tap a dish" M12 at (233,285).
- Eat → close → eat animation (§5).

### 4.4 GARDEN (tile 2): `screen_garden.png`, `screen_plant.png`, `screen_garden_rain.png`
- **Scene:** Field. Title "Garden" M20 at (233,62). Weather icon `ic_sun`/`ic_cloud`/`ic_rain` ×2 at (151,64). Coin pill 100×26 at (233,95).
- **6 plots** at (130,204), (233,204), (336,204), (130,296), (233,296), (336,296). Each plot:
  - a 92×40 SOIL rounded rect (radius 14, 3 px INK) with 3 SOIL_DARK furrow dashes 16×4;
  - a crop sprite ×3 with centre (px, py−24), so the soil line of the sprite (row 21) sits on the plot;
  - an empty plot shows a Ø36 PAPER "+" button at (px, py−26).
- **Badge** (Ø30 PAPER, 2 px border) at (px+38, py−50) with an icon ×1:
  - `ic_drop` (BLUE border) = needs water
  - `ic_sparkle` (YELLOW border) = ripe
  - `ic_warn` = wilting
- **Plot tap:**
  - empty → seed picker
  - growing → water it (`bun_water` plays on Home next time; here a raindrop burst over the plot)
  - ripe → harvest (+crop to the pantry, sparkle, item flies to the coin pill)
  - wilted → revive (water)
- **Toolbar** (Ø60 buttons, icons ×2): WATER ALL at (165,364), HARVEST ALL `ic_play` (basket) at (233,370), MARKET at (301,364).
- **Seed picker** (overlay): four Ø112 bubbles at radius 140, angles −135 carrot, −45 turnip, 45 pumpkin, 135 strawberry. Each bubble has the packet ×2 at (cx, cy−16), `ic_coin` + price M14 at y cy+28, and grow time M12 at cy+44. The selected one gets a RED border.
  The hub (Ø128 PAPER) shows "Carrot seeds" M16 at y 199, "ready in 30 min" M12 at y 219, and a **Plant** pill 96×40 GREEN at y 255. Unaffordable seeds are drawn at opa 110 with the shake response.
- **Study rain** (`screen_garden_rain.png`): shown on the Garden after a focus session (or live when the user is on this tile).
  - 2 `gm_cloud_big` ×2 at (150,140) and (316,128);
  - about 20 `gm_raindrop` ×2 falling 60 px/s for 3 s;
  - the chip "Study rain! +1 growth" (`ic_rain`, BLUE) at y 360.

### 4.5 MARKET (overlay): `screen_market.png`, `screen_market_buy.png`
- **Header:** awning, plus a title pill "Market" 140×44 PAPER at (233,70).
- **Tabs:** Sell / Buy, 108×36 pills at (179,150) and (289,150); active YELLOW, inactive PAPER with TXT_DIM text.
- **Grid:** 2×3 cards, 122×58, radius 14, at x ∈ {107, 237}, y ∈ {180, 246, 312}; scroll vertically if there are more.
  - **Sell card:** item ×2 at (x+28, cy), "x8" M14 TXT_DIM at (x+56, y+19), coin + price M16 at (x+64.., y+40). Tap = sell 1; long-press = sell all of that item.
  - **Buy card:** seed packet ×2 or decor ×1 at (x+30, cy), coin + price at x+70. Locked items show `ic_lock` + "Lv 5".
- **Footer:** Sell tab = "Sell all +94" pill 150×40 GREEN at (233,396). Buy tab = coin balance pill at (233,395).
- **Buy list:** seeds ×4, then decor `dc_sunflower 40`, `dc_birdhouse 60`, `dc_scarecrow 90`, `dc_gnome_pot 50` (flower pot), `dc_lamp 120` (Lv 5), `dc_fence 30`.

### 4.6 KITCHEN (overlay): `screen_kitchen.png`, `screen_cooking.png`
- **Scene:** Paper with tablecloth. Title "Kitchen" M20 at (233,146). `gm_pot_big` ×3 at (233,222). **Cook** pill 110×42 RED at (233,300).
- **Recipe bubbles:** four Ø96 bubbles at radius 138, angles −135 soup, −45 salad, 45 pie, 135 jam. Each bubble has the dish ×2 at (cx, cy−14) and an ingredient row (item ×1 + count M12, which turns RED when lacking) at y cy+24. Missing recipes are drawn at opa 110.
- **Cook flow:** the pot steams (3 white wisps bob) for 2 s. Then a full-screen `bun_cook` ×3 at (233,200) with 4 sparkles and the chip "{Dish} is ready!", then back to Kitchen.

| Recipe | Needs | Dish | Effect when eaten |
|---|---|---|---|
| Carrot Soup | 2 carrot | `it_soup` | hunger +45, happy +10 |
| Garden Salad | 1 carrot + 1 turnip | `it_salad` | hunger +30, energy +15, health (cures "weak") |
| Pumpkin Pie | 1 pumpkin + 1 apple | `it_pie` | hunger +40, happy +35, weight +3 |
| Jam Toast | 3 strawberry | `it_jam` | hunger +20, happy +30 |

Raw foods:
| Food | Effect |
|---|---|
| carrot | hunger +15 |
| turnip | hunger +18 |
| strawberry | hunger +8, happy +8 |
| apple | hunger +12, happy +4 |
| pumpkin | hunger +25 |

Eating raw food twice in a row gives "Again?" (happy −2). Cooked food never does. The design intent is that dishes are clearly better.

### 4.7 Mini-games (overlays; one small moving sprite set each). Timer ring = rim arc radius 219, width 9.
**A. Carrot Catch** (`screen_game_catch.png`), 30 s:
- Scene: game hills (233,800) r 440. Score pill 120×32 at (233,62): `it_carrot` ×1 + "x 12".
- The `gm_basket` ×3 (120×72) sits at y 356 and follows the finger's x (drag), clamped to x 120–346.
- Up to 3 `it_carrot` ×2 fall from y 70 at 120–220 px/s (speeding up), spawning every 700 ms. A `gm_bug` ×2 spawns 1 in 5.
- Catching a carrot = +1 with a "catch" sound and a sparkle; catching a bug = −2 with a shake.
- Timer ring ORANGE.

**B. Turnip Pull** (`screen_game_pull.png`), 5 rounds:
- Scene: game hills (233,740) r 440, plus a soil mound circle (233,520) r 150.
- Meter: an arc at radius 173, width 12, from 202° to 338°, PAPER3. A green zone of 20° (which shrinks by 3° per round) sits at a random spot.
- The needle (Ø28 RED + 3 px INK) sweeps back and forth at 90°/s, getting faster each round. Tap anywhere to stop it.
- Hit: the turnip pops (`gm_turnip_pull_0` → `_1`, hop 20 px) and the round pip goes GREEN. Miss: the turnip shakes.
- Turnip ×4 at (290,310); `bun_happy` ×2 at (150,300) during play, `bun_harvest` on a hit.
- "Pull!" M20 at (233,120). Five Ø12 pips at y 148.

**C. Apple Shake** (`screen_game_shake.png`), 15 s:
- Scene: game hills (233,790) r 440. `gm_tree` ×3 at (233,196); it swaps to `gm_tree_shake` for 120 ms on each shake.
- Banner pill 216×34 YELLOW "Shake the board!" at (233,57). Tapping the tree also counts, at half strength.
- 5 apples (`it_apple` ×2) hang in the crown. Each shake detected by the IMU (> 1.8 g) drops 1–2 of them, and new ones regrow every 1 s. They fall at 300 px/s into `gm_basket` ×2 at (233,356), with the counter pill at (233,410).
- Timer ring RED.

**Result card** (`screen_game_result.png`):
- YELLOW disc with sunburst wedges (FFE27A).
- A Ø340 PAPER card holding `bun_harvest` ×2 at (233,140), a title M24 at (233,222), a sub-line M16 at (233,252), and a rewards row at y 286 (crop / heart / coin).
- Buttons: Again (PAPER) and Done (GREEN), 112×48 at (171,340) and (295,340).
- Titles: `Great haul!` for ≥ 10, `Nice picking!` for 5–9, `Good try!` below that.
- Rewards: crops = count caught (Catch → carrots, Pull → turnips (hits), Shake → apples); happy + min(30, 3×n); coins + n/3; energy −10.

### 4.8 STUDY (tile 3): `screen_study_*.png`
| Element | Spec |
|---|---|
| Scene | Paper disc |
| Ring (rim) | `lv_arc` radius 219, width 12, TRACK full circle; indicator from 270° clockwise = elapsed fraction. Colours: **FOCUS = RED** (tomato), **BREAK = GREEN**, **LONG = BLUE**; paused = mode colour at opa 120 |
| Knob | Ø22 mode colour + 4 px PAPER border at radius 213 on the indicator end |
| Pips | 4 × Ø12 at y 52, x = 206 + 18·i, 2 px INK. done = RED fill, current = `F7B3AD`, todo = PAPER3 |
| Label | M20 at (233,80): `Ready to focus?` (TXT_DIM), `Focus` RED, `Paused` (blinks), `Break` GREEN, `Long break` BLUE |
| Pet | ×2 at (233,160): idle / `study_0/1` (800 ms) / `idle_1` paused / `eat_0/1` break / `sleep_0/1` long |
| Time | digits ×3 INK at (233,252), "MM:SS"; MUTE when paused |
| Sub-line (y 300) | idle: preset chip 148×32 PAPER2 "25 / 5 • x4" (tap cycles 25/5×4 → 50/10×2 → 15/3×4 → Custom). focus: `ic_garden` ×1 + "Session 2 of 4 • growing". break: tips. long: "4 sessions done!" |
| Controls (y 346) | reset Ø60 (147) `g_reset` INK; primary Ø76 (233) in the mode colour + 3 px INK, `g_play`/`g_pause` ×3 PAPER; skip Ø60 (319) `g_skip` INK |
| Today (y 394) | `ic_flame` ×1 + streak M16 + "• 50 min today" M14 TXT_DIM |
| Dots | y 422, on-paper style, active = 3 |

The timer state machine is unchanged from v1 (IDLE / FOCUS / PAUSED / BREAK / LONG_BREAK / DONE; RTC `phaseEndEpoch`; auto breaks; focus never auto-starts; skip asks to confirm).

**SESSION DONE overlay** (`screen_study_done.png`):
- Sky disc with hill circle (233,765) r 440 and the full RED ring.
- `gm_sun_big` ×2 at (330,116); `gm_cloud_big` ×2 at (140,110) with 4 raindrops falling.
- "Session done!" M24 at (233,64). `bun_harvest` ×3 hopping at (233,198).
- Rewards pill 264×40 at (233,320): "+25 XP" BLUE, coin "+5", `ic_rain` "watered".
- **Break 5:00** pill 176×48 GREEN at (233,374). Plays `SND_FOCUS_DONE`.

### 4.9 STATS (tile 0): `screen_stats.png`
Paper disc, vertically scrollable (dots fixed).
- **Top:** pet ×2 (`happy` when stats are good) at (233,106); name M24 at (233,178); "Grown bunny • Day 12 • Lv 6" M14 TXT_DIM at (233,200).
- **XP bar:** 240×12 at (113,212), PAPER3 + 2 px INK, GREEN fill; caption M12 at (233,236).
- **Tiles:** 2×3, 120×42, radius 14, PAPER2 + 2 px INK, at x ∈ {111, 235}, y ∈ {252, 298, 344}. Each has an icon ×1 at (x+20, cy), a value M16 at (x+36, y+14) and a label M12 at (x+36, y+30).
  Tiles: focused (`ic_timer`), streak (`ic_flame`), harvested (`it_carrot`), dishes (`ic_kitchen`), care score (`ic_heart`), sessions (`ic_trophy`).
- **Scroll sections** below:
  - "Garden log": the last 8 events, e.g. `14:02 Harvested 3 carrots`, `13:30 Focus 25 min`.
  - "Pantry": item ×1 + counts in a 4-col grid.
  - "Decor": owned decor ×1 with "Place L/R" buttons.
  - "Past bunnies".
- Dots y 446, active = 0.

### 4.10 SETTINGS (tile 4): `screen_settings.png`, `screen_settings_reset.png`
- Paper disc. "Settings" M20 at (233,64).
- **Rows:** 300×58 at x 83, from y 90, step 66; PAPER2 + 2 px INK, radius 16; icon ×1 at x 109; label M16 at x 133.
- **Bottom fade:** 34 px PAPER gradient above y 422 (the only gradient: small and static).
- **Controls:**
  - slider: 226×10 track (PAPER3 + INK), YELLOW fill, Ø22 PAPER knob with 3 px INK;
  - switch: 60×30, GREEN on / PAPER3 off, Ø22 knob;
  - stepper: Ø38 PAPER `g_minus`/`g_plus` INK at x 263/361, value M14 at x 312.

| # | Row | Icon | Control | Range / default |
|---|---|---|---|---|
| 1 | Brightness | `ic_sun` | slider | 1–5, 3 |
| 2 | Sound | `ic_note` | switch | on |
| 3 | Focus | `ic_timer` | stepper | 5–90 step 5, 25 |
| 4 | Break | `ic_sleep` | stepper | 1–20, 5 |
| 5 | Long break | `ic_flame` | stepper | 5–40 step 5, 15 |
| 6 | Long every | `ic_coin` | stepper | 2–6, 4 |
| 7 | Auto breaks | `ic_play` | switch | on |
| 8 | Name | `ic_heart` | tap = next name | Tuffet |
| 9 | Reset | `ic_warn` | **hold 3 s**: `FBD9D4` row, 3 px RED border, `F6A79E` fill grows L→R; then a confirm dialog | — |
| — | footer | — | M12 TXT_DIM `Tuffet's Garden v2.0 • ESP32-S3` | |

### 4.11 Dialogs & moments
- **ALERT** (`screen_alert.png`):
  - Backdrop opa 150; Ø372 PAPER circle with a 4 px RED border.
  - Pet ×2 at (233,116); title M20 RED at (233,190); body M14 INK in ≤ 4 lines from y 220 (step 20).
  - Primary pill 180×52 at (233,322); caption M12 at (233,370).
  - Uses: neglect 12 h/36 h ("{N} needs you"), the leaves dialog, reset confirm, skip-session confirm (two pills 120×52).
- **LEAVES** (gentle run-away at 48 h): border MUTE, `kit_idle_0` ×2.
  - Copy: "{N} went to stay at Grandma's farm for a while. A new kit has arrived to look after your garden!" Button "Meet the kit".
  - The garden, pantry, coins and decor are **kept**.
- **GROW UP** (`screen_growup.png`):
  - Sky disc with 12 light wedges (`C9ECFC`) and a hill. `bun_happy` ×3 at (233,196) with sparkles.
  - Card 280×76 at (233,356): "Tuffet grew up!" M24 / "She earned a gardener's straw hat" M14.
  - Sequence first: 3 s of `kit_idle_0` ↔ `bun_idle_0` silhouettes (recolour PAPER) at accelerating intervals, then a flash, then the reveal. Plays `SND_GROW`.
- **WELCOME** (first boot, `screen_welcome.png`): Meadow, `kit_happy` ×3, card 300×84 at (233,370): "Meet Tuffet!" / "A little garden bunny kit." / "Tap to say hi" (RED). Then Home.

---------------------------------------------------------------------------------------------------
## 5. Animation timing
| Set | Frames | Timing |
|---|---|---|
| idle | `idle_0` ↔ `idle_1` | 500 ms each; `blink` 120 ms every 3–5 s |
| happy | `happy` + hop 12 px | 2 × 360 ms |
| sad | `sad` | static; every 4 s a 300 ms `idle_1` |
| sleep | `sleep_0` ↔ `sleep_1` | 1000 ms + `ic_zzz` floats (×2 at (316,132), ×1 at (346,100); rise 30 px and fade over 2 s) |
| eat | `eat_0` ↔ `eat_1` | 250 ms × 6 chomps; the item ×2 sits at (300,250) and shrinks in steps (hide after the 6th) |
| study | `study_0` ↔ `study_1` | 800 ms |
| sick | `sick` | static; shiver ±2 px every 2 s |
| water | `water` | 2 s; 3 `gm_raindrop` ×1 drip from the spout at (+90,+40) relative to the pet centre |
| harvest | `harvest` + hop | 1.2 s |
| cook | `cook` | 2 s (steam wisps are in the sprite) |
| bath | `happy` while `ic_bath` ×2 bubbles rise around the pet | 1.5 s; mud splats fade out |
Use the single 50 ms animation clock and swap `src` only when the frame changes.

---------------------------------------------------------------------------------------------------
## 6. Game rules

Stats are floats 0–100 on a 1-minute tick (`× FAST`). Elapsed time comes from the RTC; catch-up on boot is **capped at 8 h** of pet decay. Crops use real time with **no cap** (they just stop at ripe and wilt gently, see below).

| Stat | Start | Awake | Asleep | Notes |
|---|---|---|---|---|
| hunger | 70 | −4/h | −1.5/h | |
| happy | 70 | −3/h (−1/h extra per mud splat; ×2 sick) | −1/h | |
| energy | 80 | −5/h | +15/h | 0 while awake → dozes off, happy −5 |
| hygiene | 100 | −1/h; −2/h per splat | same | gardening (each harvest or water-all) −3 |
| weight (g) | kit 300, grown 900 | | | treats/dishes raise it; games lower it; displayed only |
| care | 50 | hourly 10 % toward avg(hunger,happy,energy,hygiene) | | −8 per care mistake |

- **Mud:** a splat appears every 3–5 h awake, plus 30 % after each harvest-all. Max 3; a 4th → hygiene −15.
- **Sickness** (hourly rolls): 3 splats for ≥ 2 h → 50 %; hygiene < 20 → 25 %; hunger = 0 for ≥ 4 h → 30 %; eating 4+ jam/pie in 2 h → tummy ache. While sick: play is locked and happy decay is ×2. **Meds** cure it (2 doses after 12 h).
- **Care mistakes / neglect / leaving:** as v1 (warnings at 12 h and 36 h, she leaves at 48 h with the gentle copy in §4.11). There is no death; the farm is kept.

**Garden** (6 plots; 4 start unlocked, plots 5 and 6 unlock at Lv 3 and Lv 6):
| Crop | Seed cost | Grow time (planted → ripe) | Sell | Stages |
|---|---|---|---|---|
| Carrot | 2 | 30 min | 3 | seeded → `_1` at 15 % → `_2` at 50 % → `_3` at 100 % |
| Turnip | 3 | 1 h | 6 | same |
| Strawberry | 6 | 2 h | 9 (yields 2) | same |
| Pumpkin | 10 | 4 h | 25 | same |

Apples have no plot; they come from Apple Shake and sell for 4. Dishes sell at 2× the value of their ingredients.

- **Water:** a plot needs water when planted and again every 50 % of its grow time. Growth only advances while the plot is "watered" (each water lasts 1/2 grow time).
- **Wilting:** a dry plot for longer than 2 × grow time shows `crop_wilt` and pauses growth. Watering revives it with progress kept (gentle).
- **Rotting:** a ripe crop left unharvested for 24 h wilts and yields half.
- **Harvest:** +crop to the pantry, XP +2, happy +3, a "harvest" sound and the `harvest` pose next time Home shows.
- **Study boosts the garden:** each completed FOCUS session **waters all plots** and **advances every growing crop by `L` minutes × 2** (so a 25-min session = +50 min of growth). A full set (every `longEvery`) also revives all wilted plots. The study rain is shown on the Garden.
- **Coins:**
  - selling crops/dishes;
  - focus: +floor(L/5);
  - games: +n/3.
  Coins are capped at 9999.
- **XP / level:** XP from focus (+1 per minute), harvest +2, cooking +3, games +3, care actions +1. Level n needs 100 × n XP; the level is shown in Stats.
- **Grow up:** kit → grown at age ≥ 48 h **and** level ≥ 3 (not while asleep, sick or in FOCUS).
- **Study rewards per session** (L minutes): XP +L, coins +L/5, happy +10, hunger −5, energy −5, garden watered + boosted. Streak/today rules are the same as v1. During FOCUS the pet's stats decay at 50 % and mud/sickness rolls pause; crops keep growing.

**Persistence (NVS):**
- pet stats;
- plots[6] {crop, plantedEpoch, growMs, wateredUntil, stage, wilted};
- pantry counts[9] (carrot, turnip, strawberry, pumpkin, apple, soup, salad, pie, jam);
- seeds[4];
- decor owned bitmask + slot L/R;
- coins, xp, level;
- settings, timer, logs, past bunnies.

---------------------------------------------------------------------------------------------------
## 7. Sound events (square-wave note patterns; respect Sound)
| Event | Pattern |
|---|---|
| tap | 2 kHz 15 ms |
| eat | 3 rising chirps (C6 E6 G6, 60 ms) |
| happy | 2 notes up |
| mud | 1 low "plop" (G3 80 ms) |
| sick | 2 notes down |
| focus done | C5 E5 G5 C6 E6 jingle |
| break done | 3 soft notes |
| grow up | 8-note arpeggio |
| warn | 3 × 880 Hz |
| catch | 3 kHz 20 ms |
| **plant** | 2 low notes (E4 G4, 70 ms) |
| **water** | 4 quick descending "drips" (C7 A6 F6 D6, 30 ms) |
| **harvest** | "pop" + rising 3 notes (G5 B5 D6) |
| **sell / coin** | 2 high notes (B6 E7, 50 ms) |
| **cook done** | 2-note "ding-dong" (E6 C6, 150 ms) |
| **rain** (study done, on Garden) | 6 random high drips over 1.2 s |
| **miss / bug** | buzz (110 Hz, 120 ms) |
| **shake** | short noise burst (alternating 300/600 Hz, 60 ms) |
| **game end** | 4-note fanfare |

New enum values: `SND_PLANT, SND_WATER, SND_HARVEST, SND_COIN, SND_COOK, SND_RAIN, SND_MISS, SND_SHAKE, SND_GAME_END, SND_GROW` (`SND_EVOLVE` → `SND_GROW`; `SND_POOP` → `SND_MUD`).

---------------------------------------------------------------------------------------------------
## 8. Dev / QA serial commands
All v1 commands stay, with these changes:
- `SCREEN` names: `home stats garden study settings care feed plant market buy kitchen cooking games catch pull shake result done growup alert leaves welcome reset rain`
- `STAGE 0|1` = kit / grown
- `EVOLVE` = run the grow-up cutscene
- `POOP` → `MUD [n]`, `CLEAN` → `BATH`
- `POSE` accepts `water harvest cook`
- `FEED <item>` with item ∈ carrot turnip strawberry pumpkin apple soup salad pie jam (consumes nothing)

New farm commands:
| Command | Effect |
|---|---|
| `PLANT <plot 0-5> <carrot\|turnip\|strawberry\|pumpkin>` | plant (free) |
| `GROW <plot\|all> <stage 0-3\|wilt\|ripe>` | set a plot's stage directly |
| `GROWMIN <plot\|all> <minutes>` | advance growth |
| `WATER <plot\|all>` / `DRY <plot\|all>` | set watered / dry |
| `HARVEST <plot\|all>` | harvest now |
| `CLEARPLOT <plot\|all>` | empty plots |
| `UNLOCK <plots n>` | number of unlocked plots (4–6) |
| `PANTRY <item> <n>` / `SEEDS <crop> <n>` | set counts |
| `COINS <n>` / `XP <n>` / `LEVEL <n>` | set |
| `DECOR <name> <L\|R\|own\|none>` | give/place decor (names: sunflower fence scarecrow birdhouse gnome_pot lamp) |
| `COOK <soup\|salad\|pie\|jam>` | cook (ignores ingredients) and play the anim |
| `SELL <item> <n>` | sell |
| `GAME <catch\|pull\|shake> [start\|end <score>]` | run / finish a mini-game |
| `RAIN` | play the study-rain effect on the Garden |
| `SKY <day\|dusk\|night\|auto>` | force the sky |
| `STATE` | JSON also includes `"form":"kit/bun","level":..,"plots":[{"c":"carrot","s":2,"w":1,"p":0.42},...],"pantry":{..},"coins":..` |

---------------------------------------------------------------------------------------------------
## 9. Assets (`tamagotchi/sprites.h`, generated: 128 sprites, ≈ 1.53 MB const flash)
Every sprite is a `const lv_img_dsc_t spr_<name>` (**names unchanged since v2**). Helpers: `spr_pet[PET_FORM_KIT|PET_FORM_BUN][POSE_*]`,
`spr_digits[10]`, `spr_all[]`/`spr_ns[]`, `spr_native_scale()`, `spr_get(src, nominal)`, `spr_resample(src, w, h)`.
Sizes below are native (zoom 1); see §2.5 for `ns` and the derived sizes.

**Item overlays (v4, symbols, no new sprites).** `POSE_HARVEST`, `POSE_EAT_0` and `POSE_EAT_1` show **empty paws** in
both forms. Draw the real `it_*` sprite (the harvested crop, or the food being eaten) as a separate `lv_img` on top of
the pet, centred at the anchor. Anchors are native px from the pet sprite's top-left:

| Symbol | kit | bun | Item scale |
|---|---|---|---|
| `spr_pet_hold[form][2]` (harvest) | `{90,150}` | `{90,140}` | same nominal as the pet (pet ×3 → item ×3 = 60 px) |
| `spr_pet_eat_hold[form][2]` (eat_0/1) | `{90,142}` | `{90,130}` | pet nominal − 1 (pet ×3 → item ×2 = 40 px; pet ×2 → item ×1 = 20 px) |

At another pet nominal `s`, scale the offset by `s/3`: `cx = pet_cx + (ax − 90)·s/3`, `cy = pet_cy + (ay − 96)·s/3`.
Without an overlay, harvest still reads as a proud "ta-da" and eat as an eager nibble.

**Bunny (180×192, ns 3):** `kit_*` and `bun_*`, each with the 15 poses
`idle_0 idle_1 blink happy sad sleep_0 sleep_1 eat_0 eat_1 study_0 study_1 sick water harvest cook` (`POSE_IDLE_0 … POSE_COOK`).
All poses share the canvas and feet baseline, so frames swap without re-positioning.

**Crops (84×84, ns 3):** `crop_{carrot,turnip,strawberry,pumpkin}_{1,2,3}`, `crop_seeded`, `crop_wilt`.

**Items (60×60, ns 3):** `it_carrot it_turnip it_strawberry it_pumpkin it_apple it_soup it_salad it_pie it_jam it_seed_carrot it_seed_turnip it_seed_strawberry it_seed_pumpkin`.

**Icons (40×40, ns 2; `ic_sleep`, `ic_mud` 60×60, ns 3):**
- care/actions: `ic_feed ic_play ic_bath ic_sleep ic_med ic_kitchen ic_market ic_garden ic_water ic_seeds ic_study ic_timer ic_stats ic_settings`
- stats & status: `ic_heart ic_heart_empty ic_coin ic_food ic_bolt ic_drop ic_sick ic_warn ic_mud ic_lock`
- weather & sparkle: `ic_sun ic_cloud ic_rain ic_sparkle ic_star ic_zzz`
- misc: `ic_flame ic_trophy ic_note ic_hat`

**UI glyphs (32×32, ns 2; `g_play`/`g_pause` 48×48, ns 3; white → recolour):** `g_play g_pause g_reset g_skip g_close g_check g_plus g_minus g_back g_mute`.

**Decor (64×64, ns 2):** `dc_sunflower dc_fence dc_scarecrow dc_birdhouse dc_gnome_pot dc_lamp`.

**Game/scene:**
- `gm_basket` (120×72, ns 3), `gm_bug` (32, ns 2)
- `gm_tree`, `gm_tree_shake` (192, ns 3)
- `gm_turnip_pull_0`, `gm_turnip_pull_1` (128, ns 4)
- `gm_sun_big` (64, ns 2), `gm_cloud_big` (80×40, ns 2), `gm_raindrop` (16×24, ns 2)
- `gm_pot_big` (96, ns 3)

**Digits (36×54, colon 12×54, ns 3, white):** `dg_0..dg_9 dg_colon`.

## 10. Art pipeline
- **Source of truth (v3):** `tools/draw_tuffet.py` (character + study sheet) and `tools/draw_assets.py` (everything
  else), both on `tools/tufflib.py` (skia-python vector kit: fill + uniform round ink stroke; `pip install skia-python numpy`
  into `~/.venvs/esp`). `~/.venvs/esp/bin/python tools/draw_tuffet.py all` writes `art/png/<group>/<name>.png` +
  `art/png/manifest.txt` (name, group, ns), `art/png/anchors.txt` (overlay anchors) and `art/preview/tuffet_study_v4.png`.
- `tools/gen_sprites.py` → `tamagotchi/sprites.{h,c}` (indexed-8 / true-colour-alpha, `spr_get` runtime).
- `tools/preview_sprites.py [sheet|screens|all]` → `art/preview/` (uses `artlib.py`, whose `sprite(name, scale)`
  reproduces `spr_get` exactly, and `mockups.py`).
- The v2 ASCII pixel art (`art/<group>/*.txt`, `art/palette.txt`, `tools/make_art.py`, `make_glyphs.py`) is legacy
  and no longer feeds the build.

## 11. v5: pixel-art character, rooms and bakery (supersedes the bunny art in sections 2.7, 4.1 and 9)

Source art: `art/pixel/` (copied from the artist's Drive pack). One girl character on a 64x64 canvas with day and
night colour sets, two 112x84 rooms, seven 24x24 foods. `tools/gen_pixel.py` turns it into `pixart.[ch]` (both
firmwares), `cyd_tamagotchi/pixroom.[ch]`, `art/png/item/it_*.png` and the sheet `art/preview/pixel_anims.png`.
Run `gen_pixel.py`, then `gen_sprites.py` and `gen_sprites_cyd.py`. The bunny sprites are no longer generated.

**Rendering.** Frames stay palette-indexed at native size in flash (156 frames, 217 KB) and are scaled by whole
pixels only. AMOLED: `pix.cpp` blits into a per-object buffer in PSRAM. CYD (no PSRAM): the object paints runs of
pixels directly; rooms are pre-scaled x3 in flash. Feet are canvas row 51 in every standing animation.

**Forms.** The art has one character, so "little" (form 0) is drawn one art-pixel size smaller than "grown"
(AMOLED Home x3 / x4, CYD Home x2 / x3) with the feet line fixed. Names: "Little one" / "All grown up".

**Home.** Living room by day, the same room with a warm wash at dusk, bedroom at night (night art). Garden decor
moved to the Garden page horizon.

| Animation | From | Used for |
|---|---|---|
| idle, hi, love, angry, tired, sulk, rude | artist | mood and reactions below |
| eat (2.8 s) | artist | feeding: looks at the food, arms up, chews |
| sleep | artist (night); day set recoloured | lights off, dozing, long break |
| chew, cheer | cut from eat | snack break; harvest, cooking, wins, grow-up |
| study, water | idle + added book / watering can | focus session; garden watering |
| sick | tired with a pale green face | sick |

Mood on Home, first match: asleep, sick, studying, hunger < 25 angry, happy < 25 or neglected sulk,
energy < 20 or night tired, else idle (with an occasional wave).

Interactions: pat = love. Taps during the pat cooldown: 1-2 tickle, 3-4 angry "Stop poking me!", 5th rude "Hmph!".
Shake = wave "Wheee!"; shaken awake = rude "Grumpy wake-up!". Wake with energy < 50 = "Five more minutes!",
otherwise a wave "Good morning!". Refused food = angry. After eating: hearts, sulk for the same snack again,
angry "Yuck! Overcooked!" for burnt beef. She waves once after boot.

**Bakery** (Market, Buy tab; items 9-15, stored in `Pet::pantryMore`):

| Item | Food | Joy | Buy | Sell |
|---|---|---|---|---|
| Cupcake | 12 | 12 | 8 | 4 |
| Berry Cupcake | 14 | 16 | 10 | 5 |
| Cream Roll | 18 | 10 | 10 | 5 |
| Choc Cake | 16 | 18 | 12 | 6 |
| Blueberry Cake | 20 | 20 | 16 | 8 |
| Tiramisu | 22 | 25 (+5 energy) | 20 | 10 |
| Burnt Beef | 35 | -8 | 6 | 2 |

Authoritative numbers are the `ITEMS` table in `pet.cpp`. Sweets count toward the existing treat / tummy-ache rule.
"Sell all" skips bought foods. The feed wheel pages ("More 1/2") when more than six foods are owned. A new game and
an upgraded save both start with 2 cupcakes.

**Saves.** `pantryMore` is appended to `Pet`; a v2 save (320 bytes) is loaded and extended, nothing is reset.
`SAVE v2` then `LOAD` exercises that path.

Dev commands added: `POSE hi|angry|love|tired|sulk|rude|cheer|chew`, `ANIM hi|angry|rude|sad`,
`SCREEN goodnight`, `SAVE v2`; `SHAKE` now runs the real shake handler.

### 11.1 Persona: Sim Chan (client)

The character is the client, Sim Chan (YouTube `@simchan_hojo`). Facts taken from her public channel page
(banner, description, video and stream titles; no streams were watched), 2026-12-24:

- "A Robot VTuber from HOJO Studio", student no. 4 of Hojo Academy. Motif: four-leaf clover.
- Streams: karaoke and song covers, Valorant, Puyo Puyo, cozy planting / life sims, gacha, handcam cooking
  (including "fried beef"), free talk. Greets viewers with "nice to meet you"; playful, teasing tone.
- Running jokes in titles: a "day of ruling humanity" announcement, "moe moe kyun".

How the game reflects it:

| Area | Choice |
|---|---|
| Name | Default name SIM; a save still named TUFFET (the old default) is renamed on load. App name "Sim's Garden". |
| Robot | Sleep is "Recharging", tired is "low battery", sick is "glitching", medicine "Bug patched!". Forms are "Robot v1.0 / v2.0"; growing up is an upgrade ("Upgrade done. Next: rule humanity"). |
| Leaving | Neglect no longer sends her to "Grandma's farm": she powers down and goes back to Hojo Academy, and a freshly booted Sim arrives. Past list is "Past versions". |
| Voice | Boot wave "Nice to meet you!", pat "Moe moe kyun~". Study page keeps "Studying with you" (she is a student). |
| Fried beef | The burnt beef is her own cooking: "Fried beef... burnt?", then "Yuck! I burnt it again!". |
| Karaoke | The timing game (was Turnip Pull) is Karaoke: the needle is her pitch, the green zone is the note. Hit = she cheers and notes float up; miss = off-key sulk. Reward: cupcakes from fans. Results "Encore! Encore!" / "Nice voice!" / "A bit off-key...". |
| Catch | Lucky four-leaf clovers fall among the carrots (1 in 7, worth 3). |
| Shake | Unchanged (apple tree). |

Text stays English: the built-in fonts have no Vietnamese diacritics. Her own language (tớ / cậu) needs a font with
Vietnamese glyphs first.

To confirm with the client: the robot wording, the "rule humanity" line, "Moe moe kyun~", cupcakes as the karaoke
reward, and whether Catch / Shake should become games of hers (aim trainer, puzzle drop, gacha) with art from her artist.

### 11.2 Stream studio and stream games (replaces the garden)

Planting did not fit the client, so the garden is gone. The middle page is now her **Studio**, and the three
garden games are replaced by games that match what she streams.

**Studio page**

- A focus session on the Study page is a stream. "Go live" on the Studio starts the focus timer.
- Finishing a session gives fans (2 per focused minute, +50 for a finished set) and one piece of fan mail
  (two for a finished set, at most 9 waiting).
- Fan mail is opened on the Studio page: a bakery treat (50% common, 20% rare, 10% tiramisu) or 5 to 12 coins.
- Fan goals (50, 100, 250, 500, 1,000 ... 1,000,000) pay coins when reached; the bar shows progress to the next.
- While she is live the page shows ON AIR, a viewer count, the time left, and chat reactions floating up.
- Home shows "On air! Studying live" during a session and "Fan mail arrived!" when mail is waiting.

**Food without a garden**

- Carrot, turnip, strawberry, pumpkin and apple are now bought at the Market as kitchen ingredients.
- Seeds and garden decor are no longer sold. Decor already owned stays in the save but is not shown.
- Sell prices were lowered so buying ingredients and reselling dishes is not a money loop.

**Games (Care > Games)**

| Game | Fits | How it plays | Reward |
|---|---|---|---|
| Aim | shooter streams | 20 s, tap targets before they vanish; a clover target is worth 3 | coins (hits / 2) |
| Karaoke | singing streams | unchanged: 5 notes, tap when the needle is on green | cupcakes |
| Gacha | gacha streams | shake the board (or tap the machine) 6 times for a capsule: 60% common, 30% rare, 10% super rare | one treat, +10 coins on super rare |
| Blob Pop | puzzle streams | 12 taps; tap a group of 3+ same-colour blobs to pop it, bigger groups score extra | berry cupcakes and coins |

Blob Pop is an original tap-to-pop puzzle, not a copy of any game she plays.

**Save compatibility.** The save layout is unchanged. The old "harvested" counter holds the fan count and the old
"pending rain" flag holds the fan-mail count. Planted plots in an older save are cleared on load.

