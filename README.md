<p align="right"><b>English</b> · <a href="README.vi.md">Tiếng Việt</a> · <a href="docs/guide/user-guide.pdf">PDF guide</a></p>

<p align="center">
  <img src="docs/readme/fsr4/banner.png" alt="ViceFX: FSR4 + frame generation for GTA VI on PS5. A neon sunset over the sea with palm trees, the ViceFX logo, 1080p to 1440p, 33 to 100 FPS; FSR4-SOLIZ LITE, FSR 4.1.2, FSR3 x2 / x3 / x4, Payload Manager" width="100%">
</p>
<p align="center"><sub>Formerly <code>ps5-mvfg-fsr4</code>: old links still work.</sub></p>

> **This fork is ViceFX, by [windystrife](https://github.com/windystrife): now at 1.1.2** (24 December 2026), for
> **GTA VI 01.003.001** (PPSA38500, PPSA01547) and **01.002.001** (PPSA38500) on a jailbroken PS5 or PS5 Pro. On top of ps5-mvfg it adds:
>
> - **FSR4 upscaling:** FSR4-SOLIZ and FSR4-SOLIZ LITE, trained by windystrife for the base PS5, and the full FSR 4.1.2,
>   from 720p, 1080p or 1440p up to 1440p or 4K ([FSR4 in this fork](#fsr4-in-this-fork));
> - **Frame generation:** MOTION, FSR3 x2 / x3 / x4 and LSFG (with your own `Lossless.dll`);
> - **WINDYFILM / WINDYLIGHTING as on the PC:** film LUTs, grain, halation, bloom, mist, lens flare and anamorphic
>   streaks, 112 lenses with their own bokeh, depth of field (CINEMATICS ONLY / WHOLE GAME), WINDY NATURAL lighting;
> - **Glossy cars**, a **Trainer**, **ViceTuner** and **VI-Patch** pages, and ViceFX's tabs in the game's own Settings.
>
> Get it: the **[1.1.2 release](https://github.com/windystrife/ps5-vicefx/releases/tag/v1.1.2)** (the ELF and the lens
> pack), or the Payload Manager source `https://raw.githubusercontent.com/windystrife/ps5-vicefx/main/repo.json`.
> What changed: [New in 1.1.2](#new-in-112-24-december-2026) · [CHANGELOG-1.1.2.md](CHANGELOG-1.1.2.md) ·
> [New in 1.1.1](#new-in-111-23-december-2026) · [CHANGELOG-1.1.1.md](CHANGELOG-1.1.1.md) ·
> [New in 1.1.0](#new-in-110-23-december-2026) · [CHANGELOG-1.1.0.md](CHANGELOG-1.1.0.md) ·
> [New in 1.0.0](#new-in-100-20-december-2026) · [CHANGELOG-1.0.0.md](CHANGELOG-1.0.0.md).
>
> It is built on **[ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg) by [Swordpdf](https://github.com/Swordpdf)** (GPL-3.0):
> the payload, the motion-vector frame generation, the in-game menu (its footer reads "MENU BY WINDYSTRIFE" at the
> owner's wish - the menu's design and code are Swordpdf's) and everything below, with its contributors' work.

<p align="center"><a href="https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=tungnt.rec%40gmail.com&item_name=Coffee%20for%20ViceFX&currency_code=USD"><img src="https://img.shields.io/badge/PayPal-buy%20me%20a%20coffee-00457C?style=for-the-badge&logo=paypal&logoColor=white" alt="Buy me a coffee with PayPal (tungnt.rec@gmail.com)"></a><br><sub>Like the FSR4 work? Buy windystrife a coffee: PayPal <b>tungnt.rec@gmail.com</b></sub></p>

<p align="center"><img src="docs/readme/fsr4/x3-sunset-soliz.jpg" alt="GTA VI grabbed on a base PS5 at sunset: an orange and yellow pickup with a side stripe parked by a road, palm trees and big trees against a pink and orange sky, the sea behind a concrete barrier, the game's minimap bottom left. The payload's stats bar on top reads FRAME 115.6, REAL 39.2, GEN 76.4, GPU 89 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT." width="100%"></p>
<p align="center"><sub>GTA VI on a base PS5 at sunset with <b>FSR4-SOLIZ LITE</b> 1080p → 1440p and FSR3 x3 frame
generation, HDR: 39.2 real fps + 76.4 generated = 115.6 on screen. A generated frame, grabbed remotely with the game's
minimap and the payload's stats bar as shown.</sub></p>

<p align="center">
  <a href="https://github.com/windystrife/ps5-vicefx/releases/latest"><img src="https://img.shields.io/github/v/release/windystrife/ps5-vicefx?style=flat-square&color=ff8a2f&label=ViceFX" alt="ViceFX latest release"></a>
  <a href="https://github.com/Swordpdf/ps5-mvfg/releases/latest"><img src="https://img.shields.io/github/v/release/Swordpdf/ps5-mvfg?style=flat-square&color=ff2fd6&label=release" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-965aff?style=flat-square" alt="License: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/PS5%20%C2%B7%20PS5%20Pro-jailbroken-2ee6ff?style=flat-square" alt="PS5 and PS5 Pro, jailbroken">
  <a href="https://github.com/Swordpdf/ps5-mvfg/actions/workflows/host-checks.yml"><img src="https://img.shields.io/github/actions/workflow/status/Swordpdf/ps5-mvfg/host-checks.yml?branch=main&style=flat-square&label=host%20tests" alt="Host tests"></a>
</p>

**ps5-mvfg** adds frame generation to a PS5 game on a jailbroken PS5 or PS5 Pro: **40 → 120 fps** on a 120 Hz screen,
**30 → 60** on a 60 Hz one. Its own generator, **MOTION**, builds the in-between frames from the game's own motion
vectors and depth, the same inputs FSR 3 and DLSS frame generation use. AMD's **FSR 3.1** frame interpolation is one
menu row away.

Everything is set from an in-game menu, nothing needs a PC after the first send, and the whole project is open source
under the GPL-3.0.

## Highlights

| Feature | What you get |
|---|---|
| ⚡ **Two generators, switched live** | **MOTION** (the game's motion vectors and depth) and **FSR3** (AMD FidelityFX FSR 3.1 optical flow + frame interpolation). |
| ✦ **A clean picture where it counts** | The HUD and menus come from the real frame through exact masks of the game's own UI layer. The character guard keeps the player free of ghosting, and menus, pauses and camera cuts show real frames. |
| ☰ **An in-game menu** | **L1 + R1 + touchpad**, or the buttons you pick in Tuning > Menu button. Presets, modes, sharpening and colour, upscaling and game patches, all while you play. |
| ▦ **Upscaling under your control** | On a Pro: PSSR at 35 % or the game's own TAA. Output 1440p or 4K, render 1440p / 1080p / 720p changed live, and texture detail that follows the render. |
| ⚙ **Game patches built in** | Frame rate and 120 Hz output, motion blur, vignette, dark screen edges, depth of field and lens flares off (on by default), lighter shadows on a base PS5 (more GPU time for frame generation), skip intro logos, the story-mode seasons or dynamic weather, field of view and the close-game fix, plus [VI-Patch](#vi-patch-from-the-menu)'s file and your own PS Patch System XML patches. No PS Patch System needed. |
| ★ **One file, any firmware** | One ELF for PS5 and PS5 Pro. A resident auto-launcher arms every launch, and a firmware without its own row runs the generic recipe. |
| ▤ **Stats overlay** | Real and total fps, CPU and GPU temperature, CPU use, GPU clock, fan and APU power. |
| ≋ **Fan control in the payload** | **Tuning → Fan**: the temperature the fan spins up at, `AUTO` (the console's own 77 °C) or 70 / 65 / 60 / 55 / 50 °C. No other tool needed. |

## FSR4 in this fork

The fork adds one thing, **FSR4 upscaling**, in place of the game's own TAA pass (the game's TAA dispatches are skipped
while it runs). Everything else ps5-mvfg has stays, and was fitted to run with it. Measured on a **base PS5** (GTA VI
01.002.001, HDR, render 1920x1080 → output 2560x1440 unless noted), December 2026.

<p align="center"><img src="docs/readme/fsr4/f7-x3-pickup.jpg" alt="Grabbed on a base PS5 with F7: an orange and yellow pickup with a side stripe parked on a road under palm trees and a blue sky with clouds. The payload's stats bar on top reads FRAME 99.9, REAL 33.3, GEN 66.6, GPU 100 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT. The picture is a frame FSR3 generated, the second of two after a real one" width="100%"></p>
<p align="center"><sub>F7 on a base PS5: FSR4-SOLIZ 1080p → 1440p with FSR3 x3 frame generation, 33.3 real fps + 66.6 generated
= 99.9 on screen. A generated frame, grabbed remotely with the payload's stats bar as shown.</sub></p>

### New in 1.1.2 (24 December 2026)

- **VI-Patch on 01.003.001**, on both title IDs, with VI-Patch's own file for 01.002.001 (1.9.5): ViceFX finds each
  entry's place in the running game by itself ([VI-Patch from the menu](#vi-patch-from-the-menu)).
- **Trainer:** Wanted level works on 01.003.001, and Wanted level 0 and Never wanted end a search that is already on.
- What was checked where, and what is known: **[CHANGELOG-1.1.2.md](CHANGELOG-1.1.2.md)**.

### New in 1.1.1 (23 December 2026)

- **LSFG in fast camera turns:** the player and the walls behind him no longer come apart; the check of LSFG's frames
  now runs with no HUD on screen too. About 2 ms more GPU a real frame at x3 while the camera turns fast.
- **Mode 40→120** gets the x3 it needs by itself when the game starts, and says so when it can make no generated frames.
- What was checked where, and what is known: **[CHANGELOG-1.1.1.md](CHANGELOG-1.1.1.md)**.

### New in 1.1.0 (23 December 2026)

**Supports:** GTA VI **01.003.001** (PPSA38500 and PPSA01547) and **01.002.001** (PPSA38500), one file for all of them, on
a jailbroken PS5 or PS5 Pro, any firmware (ELF loader on port 9021, kstuff running). Other game versions are not
supported: ViceFX tells the version by the game's own code and changes nothing it does not know. What was checked where,
in full: **[CHANGELOG-1.1.0.md](CHANGELOG-1.1.0.md)**.

- **Game version 01.003.001**, checked on a base PS5, FW 10.40. LSFG x2 / x3 / x4 ran there on
  both titles, Output 4K and about half of the Trainer's rows on PPSA01547 (its Wanted level row works there since 1.1.2).
  FSR3 x3 ran there with 1.1.2, FSR3 x4 not yet. On 01.002.001 this build was checked on PC only.
- **LSFG x3 / x4** beside FSR4, with the Character guard over its frames and no frame across a menu's end or a cut.
- **PS5 Pro:** FSR3 and FSR4 no longer close the game when they are built.
- **`module.img: open-failed`** where the game cannot see `/data`: the payload now puts `/data/viceFx` there itself
  (checked on PC only).
- **Language** row: the menu in English or Simplified Chinese.
- **VI-Patch** needed a file made for the game version that runs; since 1.1.2 its file for 01.002.001 (1.9.5) works on
  01.003.001 too.

### New in 1.0.0 (20 December 2026)

Everything since F7c, in full:
**[CHANGELOG-1.0.0.md](CHANGELOG-1.0.0.md)**.

<p align="center"><img src="docs/readme/fsr4/v100-night-dof-flare-1440-4k.jpg" alt="GTA VI at night on a base PS5 with ViceFX 1.0.0: Jason shirtless on a pavement, sharp, against a blurred street; the street lamps and car lights behind him are soft bokeh discs and thin blue lens-flare streaks cross the frame. The stats bar reads REAL 23.6, UPS FSR4-SOLIZ 1440p to 2160p, OUT HDR 10-BIT" width="100%"></p>
<p align="center"><sub>1.0.0 on a base PS5 at night: FSR4-SOLIZ 1440p → 4K, WINDYLIGHTING depth of field with the Petzval
lens's bokeh and WINDYFILM's lens-flare streaks. Grabbed on the console with the stats bar as shown.</sub></p>

<p align="center"><img src="docs/readme/fsr4/pc-lmb-windyfilm-4k-dlaa-5090.webp" alt="The PC version for comparison: Jason in a cap leaning on a wooden railing, sharp, against blurred trees and sky, with film grain and a warm film look" width="100%"></p>
<p align="center"><sub>For comparison, the PC mods ViceFX's menus follow (LMB + WindyFilm) at 4K DLAA on an RTX 5090, with the same
settings as the PS5 shot above except the film LUT (none on the PC shot).</sub></p>

- **WINDYFILM / WINDYLIGHTING as the PC mods** (VODKA 0.7.7 / LMB 0.6.3): the same choice lists and rows, 112 lenses
  with 17 looks, film stocks and LUTs, halation, film bloom, mist filters, lens-flare streaks and film grain.
- **Depth of field, as on the PC** (WINDYLIGHTING > Depth of field):
  - `CINEMATICS ONLY` (the default when on): blur only in cutscenes and the game's cinematic cameras; while you play
    the picture stays sharp and the blur costs nothing. `WHOLE GAME` blurs all the time, `OFF` never. No button: it
    comes on by itself when the game's cinematic camera takes over and goes off when you play; with Focus `AUTO` it
    holds what the cinematic shot puts in the middle, with `THE CHARACTER` it stays on your character.
  - Bokeh in the lens's own shape: each lens with a bokeh map (Helios 44-2, Petzval, ...) draws its out-of-focus lights
    in that lens's shape, turned along the field so they swirl toward the corners; the others draw round discs.
  - Focus `THE CHARACTER` (always yours, even off centre), `AUTO` (the middle) or a held distance; Aperture, Blur
    amount, Bokeh boost.
  - DOF quality `AUTO` / `QUARTER` / `HALF`: QUARTER makes the blur at a quarter of the output (960x540 at 4K), about
    +4.2 ms on a base PS5; HALF has finer edges for about +10 ms; AUTO is HALF on a PS5 Pro, QUARTER on a base PS5.
- **Glossy cars:** R3 + D-pad Up steps Off → Gloss → Very glossy → Mirror on the cars' own paint.
- **WINDY NATURAL 1.0 lighting** (WINDYLIGHTING > Lighting): the game's own time cycle retuned, based on the style of
  NaturalVision Enhanced (NVE) on PC.
- **Trainer** (Triangle in the menu), **ViceTuner** and **VI-Patch** merged in, and their pages in the game's own
  Settings menu as on the PC (below).
- **LSFG** (Lossless Scaling frame generation) as a third generator, with your own `Lossless.dll` (below).
- **Game TAA under FSR4 = SKIP:** the game's own TAA stops running under FSR4, about 3 ms back at 4K (experimental).
- **Fixed:** the grey flicker at night with FSR4, lens-flare streaks pumping, squares over trees below 1440p (issue #16),
  switching FSR4-SOLIZ ↔ FSR4 FULL live closing the game, Film LUT colours, purple / green specks in bright grain.
- The game's Graphics settings tab is hidden until it is shown to work.

**What each effect costs** (base PS5, render 1080p → output 4K, GPU timestamps, 15 s averages): FSR4 upscale 4.7 ms,
Film LUT +1.2, grain Even +0.3 / Fine +0.6 / Lab +0.5 to +0.8, Halation +0.9 to +1.1, Film bloom +1.1 to +1.2, Mist
+0.8, Lens flare +0.6, Anamorphic streak +0.7, Sharpness +0.5, depth of field QUARTER +4.2 / HALF about +10.

**At render 1440p → output 4K** (FSR4-SOLIZ, measured the same way in the photo studio): FSR4-SOLIZ + Film LUT 5.6 ms,
Halation WRAP +1.0, grain Even Strong +0.6, Anamorphic streak UDS FLARE +0.7, Film bloom +0.1 with Halation on, Mist
Black 1/4 +0.7: all of them together 8.6 ms; depth of field QUARTER (WHOLE GAME) +3.9, so 12.5 ms with everything on.

#### LSFG (Lossless Scaling)

LSFG 3.1 is the third generator (Main > Generator: `MOTION` / `FSR3` / `LSFG`), at Output 1440p and 4K, about 1.75 ms
of GPU a generated frame at 4K on a base PS5. No ViceFX file carries Lossless Scaling's DLL: bring your own.

1. Copy `Lossless.dll` (Lossless Scaling 3.2.2.0, from the app's Steam folder) over FTP to `/data/viceFx/ps5-lsfg/` on the PS5.
2. Pick `LSFG` on the Generator row and restart the game. One generator runs a session; the others are not loaded.

On the Tuning page: **LSFG flow scale** `AUTO` / `50%` / `75%` / `100%` (optical-flow resolution, lower is faster;
 next launch), **LSFG in HDR** (experimental, checked on a base PS5 only) and **Character guard**, which keeps the
 player from the real frame with LSFG too. `/data/viceFx/ps5-fg-f4t-no4k` holds an LSFG session at Output 1440p.

Without the DLL an LSFG session shows real frames only, and the Generator row's help asks for it. LSFG makes one to
three frames per real frame (x2; since 1.1.0 also x3 / x4, at Output 1440p), from the picture alone: the HUD and fast
edges may smear a little more than with MOTION or FSR3.

**Coming next** (planned, not in 1.1.2): FSR4-SOLIZ trained again, with less ghosting at fast speed; a new
FSR4-SOLIZ LITE for 1440p → 4K that keeps the film effects on at 30 fps; the cars' paint shader rewritten as ENB and
NVE did on PC, lighter and less noisy with the reflections kept; the game's settings down to Series S / Series S low,
checked on the console; the game's ray-tracing options, to tune or turn off.
R&D: depth of field that follows the game's own cutscene camera (its focus distance, as on the PC), and eye focus.

### New in F7c (13 December 2026)

**FSR4 FULL at 720p → 4K runs FSR4's own Ultra Performance model.** Up to F7b FSR4 FULL ran FSR4's Quality model at
every resolution pair. Quality is made for about 1.5x; at 720p → 4K (3.0x) it broke into blocks of 3x3 while the camera
moved and flickered, then settled when it stood still. FSR4 itself switches to its Ultra Performance model at 3.0x, and
F7c does the same for that pair (Native AA already ran FSR4's Native AA model). Every other pair and every FSR4-SOLIZ
network is F7b's.

| FSR4 FULL 720p → 4K, against PC FSR 4.1.2 on GTA VI frames | Error | Flicker |
|---|---|---|
| F7b (Quality model) | 2.24 | 2.36 |
| **F7c (Ultra Performance model)** | **0.89** | **0.51** |
| FSR4-SOLIZ 720p → 4K (unchanged) | 1.00 | 0.55 |
| FSR 4.1.2 itself | - | 0.59 |

Checked on a base PS5 with F7c: FSR4 FULL 720p → 4K while walking, 36.5 fps, palm leaves, wires and edges whole.

**FSR4-SOLIZ LITE picks its network by resolution pair** (first out in F7b, the same day). FSR4-SOLIZ was trained
again on GTA VI frames, per pair, and F7c keeps the new network only where it beats F7's: error against FSR 4.1.2 on GTA VI frames kept out of training (lower is
closer). Frame generation runs only from a render of 1080p or less.

| Render → Output | Network in F7c | Against F7's network | Frame generation |
|---|---|---|---|
| 1080p → 1440p (Quality) | F7's, unchanged | the new one was 4 % further from FSR 4.1.2 | x2 / x3 / x4 |
| 720p → 1440p (Performance) | F7's, unchanged | a tie | x2 / x3 / x4 |
| 1440p → 1440p (Native AA) | **new** | about **21 % closer** to FSR 4.1.2 | none (render above 1080p: real frames only) |
| 1080p → 4K | **new** | about **7 % closer** | x2 only |
| 1188p / 1116p → 4K (launch renders) | **new**, the 1080p → 4K one | - | none (render above 1080p) |
| 720p → 4K | **new** | about **29 % closer**: no more speckles on hair, hand edges and car paint | x2 only |
| 1440p → 4K | F7's, unchanged | the new one was 6-20 % further | none (render above 1080p) |

Checked on a base PS5 (F7b, the same networks): x3 at 1080p → 1440p (32.6 real + 66.2 generated = 98.8 fps),
Native AA at 1440p (33.3 fps, no frame generation), 1080p → 4K (37.2 fps) and 720p → 4K (41.0 fps), the 4K ones
with frame generation off.

**FSR3 frame generation is lighter** (first out in F7b). Its UI motion step skips the screen tiles whose UI did not move: **0.43 → 0.09 ms**
each real frame at x3 on a base PS5, the same result (its counters match the full search's). It is on by default;
`/data/viceFx/ps5-fg-uimo-full` (Settings, diagnostics row *uimo-full*, live) brings the full search back. The FSR4 log's
FSR3 steps line has two more GPU timestamps (pyramid, UI motion). Where an FSR3 block's time goes now, at x3:
the two resolves (one a generated frame) ~4.4 ms, the start (sharpening, motion vectors, optical flow, HUD) 0.47 ms,
the copy 0.19 ms, pyramid 0.10 ms, UI motion 0.09 ms.

**The fan, from the payload's own menu** (in the ELF since F7): **Tuning → Fan** sets the temperature the fan spins up
at, `AUTO` (the console's 77 °C) or 70 to 50 °C. At a 1440p or 4K output the GPU works flat out; 65 °C is a good start.

### 4K output compared with the game as shipped (13 December 2026)

**At a 4K output, FSR4-SOLIZ LITE from 1080p is sharper than the game as shipped, at about 10 fps more.** "As shipped"
is the game's own picture at Output 1440P: it renders 1440p with its TAA and scales that to 4K itself. Every picture
below is one frame with the camera still, captured on a base PS5 with F7c's *Capture comparison*, Sharpness OFF (no
RCAS) on all of them.

**[Open the full comparison sheet](https://windystrife.github.io/ps5-mvfg-fsr4-compare/)**: every frame of this set in full (lossless, 4K), an A|B split you drag, 1:1 and 2:1 zooms on ten places, and each source's fps and GPU time.

<p align="center"><img src="docs/readme/fsr4/vs-shipped-4k.jpg" alt="Four 400 by 225 windows at 1:1 of the same 4K frame: a billboard, a road sign, a truck logo and a face. Columns: the game as shipped (native 1440p, 28.5 fps), GAME TAA 1080p to 4K (39.7 fps), FSR4-SOLIZ LITE 1080p to 4K (38.2 fps), FSR 4.1.2 1080p to 4K (32.8 fps)" width="900"></p>

| Upscaler | Render → 4K | fps | Upscaler GPU time | Edge detail vs as shipped |
|---|---|---|---|---|
| The game as shipped (Output 1440P) | 1440p, scaled to 4K by the game | 28.5 | - | ×1.00 |
| GAME TAA | 1440p | 25.3 | part of the game's frame | ×1.22 |
| FSR4-SOLIZ LITE | 1440p | 31.1 | 4.61 ms | ×1.49 |
| FSR 4.1.2 | 1440p | 27.4 | 8.79 ms | ×1.59 |
| GAME TAA | 1080p | 39.7 | part of the game's frame | ×0.85 |
| **FSR4-SOLIZ LITE** | **1080p** | **38.2** | 4.41 ms | **×1.15**, sharper at 10 of 10 places (×1.05 to ×1.42) |
| FSR 4.1.2 | 1080p | 32.8 | 8.59 ms | ×1.40 |
| GAME TAA | 720p | 39.9 | part of the game's frame | ×0.56 |
| FSR4-SOLIZ LITE | 720p | 40.0 | 4.43 ms | ×0.74 |
| FSR 4.1.2 (Ultra Performance model, F7c) | 720p | 38.0 | 8.59 ms | ×1.14 |

- From 1440p, FSR4-SOLIZ LITE is also faster than the game's own TAA at the same render (31.1 against 25.3 fps): at a
  4K output it takes the place of a TAA pass that costs the game more than the network does.
- The 1080p and 720p rows sit near 40 fps because the console ran the 120 Hz output with a 40 fps lock. Frame generation
  adds on top of that (x2 at a 4K output, from a render of 1080p or less).
- Edge detail is the mean |Laplacian| of the luma over the frame; the "places" are ten 480×270 windows on signs, cars, an
  RV, a face and paving. It also rises with stair-steps and sharpening, so look at the pictures before trusting a
  number: here the pictures agree.

<p align="center"><img src="docs/readme/fsr4/split-4k-shipped-soliz.jpg" alt="GTA VI on a base PS5, the same still frame of a street corner at a 4K output, split down the middle: the game as shipped (native 1440p, scaled to 4K by the game, 28.5 fps) on the left, FSR4-SOLIZ LITE 1080p to 4K (4.41 ms, 38.2 fps) on the right, Sharpness off on both" width="100%"></p>

| Upscaler (Upscaling > Upscaler) | What it is | Cost on the GPU (base PS5) |
|---|---|---|
| ✦ **FSR4-SOLIZ LITE** | A lighter FSR4 model **trained by windystrife** for the base PS5's GPU time and memory: 1080p → 1440p (Quality), 720p → 1440p (Performance), native AA at 1440p, or 1440p / 1080p / 720p → 4K. | ~2.3 ms a frame (1080p → 1440p), ~4.4 ms (→ 4K) |
| ✦ **FSR 4.1.2** | The full-size FSR4 model, for the sharpest picture when there is GPU time to spare. Built when picked, inside the same memory. | ~4.2 ms a frame (1080p → 1440p), ~8.6 ms (→ 4K) |

**Sharper than the game's TAA from the same render.** Same still frame at a 4K output (F7c, 13 December 2026),
Sharpness off on every shot: from 1080p, FSR4-SOLIZ LITE keeps **×1.36** the edge detail of GAME TAA over the whole
picture and ×1.15 to ×1.48 at ten places on signs, vehicles and a face; FSR 4.1.2 ×1.66. From 1440p it is ×1.22 over
GAME TAA and 5.8 fps faster. The first column of each picture is the game as shipped (native 1440p).

<p align="center"><img src="docs/readme/fsr4/zoom-4k-1080.jpg" alt="Zoomed windows of a tree against the sky and gravel at a 4K output: the game as shipped (native 1440p, 28 fps), GAME TAA 1080p to 4K (40 fps), FSR4-SOLIZ LITE 1080p to 4K (4.41 ms, 38 fps) and FSR 4.1.2 1080p to 4K (8.59 ms, 33 fps), Sharpness off" width="100%"></p>

<p align="center"><img src="docs/readme/fsr4/zoom-4k-1440.jpg" alt="The same windows from 1440p to 4K: the game as shipped (28 fps), GAME TAA 1440p to 4K (25 fps), FSR4-SOLIZ LITE 1440p to 4K (4.61 ms, 31 fps) and FSR 4.1.2 1440p to 4K (8.79 ms, 27 fps), Sharpness off" width="100%"></p>

**Grabbed on the console while playing** (a real frame with the menu open, taken by the payload itself): FSR4-SOLIZ LITE
1080p → 1440p with FSR3 frame generation, 37 real / 52 total fps, Sharpness MED, Color CINEMA, HDR tonemapped to SDR for
this page.

<p align="center"><img src="docs/readme/fsr4/in-game-shot.jpg" alt="GTA VI on a base PS5: an orange pickup in front of two boats on trailers under big trees, with the in-game menu's Upscaling page open on the right: Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P, 37 real and 15 generated frames, HDR 10-bit" width="100%"></p>

**1440p and 4K output, about 30 fps, a louder fan.** FSR4 runs at both **Output 1440P** and **Output 4K**. At either
one the game itself makes about 30 fps on a base PS5 (33–39 real fps measured; frame generation lifts that to 52–69
shown), and the GPU works flat out. **Turn the fan up** before long sessions, right in this payload's menu:
**Tuning → Fan**, then pick a lower temperature (65 °C is a good start; 50 °C is the coolest and loudest). The pick is
kept for the next launch, and `AUTO` gives the console its own curve back. ([OnionHEN Mod](#recommended-onionhen-mod)'s
*Toolbox → System & Hardware → Fan control* does the same; use one of the two, not both.)

**More from the console**, grabbed the same way while playing (FSR4-SOLIZ LITE 1080p → 1440p, FSR3 frame generation,
Color CINEMA, HDR tonemapped to SDR). With the menu open and the stats bar on top - the bar is
[OnionHEN Mod](#recommended-onionhen-mod)'s overlay, which ShellUI draws above the game, so it is redrawn onto these
pictures from the texts and colours OnionHEN Mod showed at that moment:

<p align="center"><img src="docs/readme/fsr4/gallery/ui-main-page.jpg" alt="A causeway by the water at sunset with a row of cars, the in-game menu's Main page open: Mode UNLOCK FG 120HZ, Frame gen ON, Generator FSR3, Sharpness MED, Color CINEMA; OnionHEN Mod's stats bar on top" width="49%"> <img src="docs/readme/fsr4/gallery/ui-upscaling-page.jpg" alt="The driver at the wheel inside the car, the in-game menu's Upscaling page open: Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P; OnionHEN Mod's stats bar on top" width="49%"></p>

With the menu closed (OnionHEN Mod's bar stays on top, as on the TV). The last two are frames **generated by FSR3**, not
rendered by the game:

<p align="center"><img src="docs/readme/fsr4/gallery/clean-pickup-sunset.jpg" alt="An orange Vapid pickup beside a black truck at the roadside, trees and a city skyline under a sunset sky; OnionHEN Mod's stats bar on top" width="49%"> <img src="docs/readme/fsr4/gallery/clean-causeway.jpg" alt="A road along the water seen from above, cars heading to a bridge, a power plant and the city in the distance; OnionHEN Mod's stats bar on top" width="49%"></p>
<p align="center"><img src="docs/readme/fsr4/gallery/clean-sunset-generated.jpg" alt="A frame generated by FSR3: cars and a boat on a trailer along the shore, the sun setting behind trees and an overpass; OnionHEN Mod's stats bar on top" width="49%"> <img src="docs/readme/fsr4/gallery/clean-bridge-generated.jpg" alt="A frame generated by FSR3: a line of cars on a shore road by an overpass bridge, sunlight through the trees; OnionHEN Mod's stats bar on top" width="49%"></p>

### Fitted into what ps5-mvfg already has

- **Upscaling page:** FSR4-SOLIZ and FSR 4.1.2 sit in the Upscaler row; Output 1440P / 4K and Render 1440p / 1080p /
  720p change live, and the launch profiles PERF 1080P / PERF 720P start the game at that render.
- **Frame generation:** MOTION or FSR3 runs beside FSR4, one generated frame after each real one in **UNLOCK FG 120HZ**
  or **30→60** (FSR3 block ~1.9–2.4 ms). Mode **40→120** needs two (x3), and they do not fit beside FSR4's
  4K pairs in the base PS5's memory: a game started in that Mode with FSR3 or LSFG at Output 1440P gets x3 by itself.
  Picked during the game, the row says `40→120: RESTART`; with MOTION or Output 4K it says `40 LOCK, NO FG` (40 real
  frames, none generated). **ON X3** and **ON X4** make that room for every Mode, at Output 1440P
  ([below](#multi-frame-generation-on-x3--on-x4)).
- **Sharpness and Color & contrast** run as the last step of the FSR4 pass, before the game's post and tonemap, so the
  HUD keeps its colours: RCAS 0.30 ms, colour +0.05 ms on top.
- **Game TAA under FSR4** (Upscaling page, experimental): SKIP leaves the game's own TAA out on frames FSR4 upscales
  (about 1.4 ms of GPU). Its alpha stays old, and the TAA ghosts briefly when it runs again. Applies at once.
- **Capture rows** on the Upscaling page (*Capture comparison*, *frame gen set*) save the shown
  pictures to `/data/viceFx/ps5-fg-compare/` for comparisons like the ones on this page.

Memory on a base PS5 is the hard limit: FSR4 holds one 286 MiB reservation for both models, MOTION's pool is 178 MiB, and
the game keeps at least 80 MiB free. All of it is checked at launch; when something would not fit, the FSR4 log says why
and that feature stays off.

<p align="center"><img src="docs/readme/fsr4/menu-upscaling.jpg" alt="Grabbed on the console: the in-game menu's Upscaling page beside an orange Vapid pickup and a black 4x4 at sunset. Upscaler FSR4-SOLIZ, Output 1440P, Render resolution 1080P, Texture detail AUTO, the three capture rows; OnionHEN Mod's stats bar on top" width="88%"></p>

### Multi frame generation: ON X3 / ON X4

The main page's **Frame gen** row is **OFF / ON / ON X3 / ON X4**, read at the next launch. ON is x2 (one generated
frame after each real one); **ON X3** allows up to two, **ON X4** up to three. FSR3 makes the extra frames (Generator
FSR3); MOTION keeps one.

<p align="center"><img src="docs/readme/fsr4/in-game-x3.jpg" alt="Grabbed on a base PS5 with F7: a yellow muscle car and a dark coupe on a causeway over the sea, power lines and clouds. The payload's stats bar on top reads FRAME 101.7, REAL 34.5, GEN 67.2, GPU 100 %, UPS FSR4-SOLIZ 1080p to 1440p, OUT HDR 10-BIT. The picture is a frame FSR3 generated, the second of two after a real one" width="88%"></p>
<p align="center"><sub>ON X3, Multiplier X3, UNLOCK FG 120HZ, FSR3 beside FSR4-SOLIZ 1080p → 1440p on a base PS5: 34.5 real fps
+ 67.2 generated = 101.7 on screen. This is one of the generated frames, grabbed remotely with the stats bar as shown.</sub></p>

- **Output 1440P only.** ON X3 and ON X4 hold Output at 1440P for the whole session: FSR4 leaves its 4K pairs out,
  and that memory carries the extra generated frames. The Output row is greyed at 1440P and says so. **Output 4K is
  x2 only:** pick Frame gen ON and restart the game for 4K with frame generation.
- **UNLOCK FG 120HZ picks the count by the game's own frame rate**, so the screen gets all 120: x2 above 50 fps, x3
  below 46.1, and with ON X4, x4 below 33.3 (back to x3 above 35.3). The limiter follows (60 / 40 / 30 real fps). A
  step down that the game takes straight back (the GPU was the limit) waits 15 s before the next try, doubling up to
  4 min. With ON X4, while the limiter is holding the game (x4 holds it at 30 fps) its own rate cannot be measured, so
  a step down from there is a try made after 60 s at the count; one taken back waits 2 min, doubling up to 16 min.
  **Below x4:** when x4 cannot hold 30 real fps either (its real frames 1 % or more late for ~8 s), the count falls
  back to 30 real + 1 generated, each frame on screen 2 vblanks (an even 60), the limiter still at 30. A try back to
  x4 comes once 30 has held there for 60 s; one that misses 30 again within 20 s waits 2 min, doubling up to 16 min.
  A fixed X4 (Multiplier) stays x4.
  With ON X3 / ON X4 the Mode row's first slot is **40→120**: 40 real + 2 generated, fixed.
- **Multiplier** (main page, live): what UNLOCK FG 120HZ does with the count, with Generator FSR3. **DYNAMIC (BETA)**
  picks it by the frame rate as above (beta: being tested for stability). **X2**, **X3** and **X4** hold it: X3 is 40 real fps + 2 generated, X4 is 30 real + 3 generated, whatever
  the game's own rate (a game slower than that shows fewer than 120). X3 needs Frame gen ON X3 or ON X4, X4 needs ON X4;
  without the layout X4 runs as x3 and both as x2. Picking X3 / X4 with Frame gen ON sets the Frame gen row to
  ON X3 / ON X4 itself (the layout then comes at the next launch). With the Generator row on MOTION (picked,
  even before the relaunch) the row reads X2, greyed: MOTION is x2 only. The generated frames are not free on the GPU (measured on a base
  console at 1440p: about 4.3 ms for x2's one, 6.9 ms for x3's two, 10.1 ms for x4's three, each real frame; table
  below), so a fixed X3 can be the faster choice where DYNAMIC keeps falling to x4.
**Measured on a base PS5 with F7** (12 December 2026; GTA VI 01.002.001, HDR, FSR4-SOLIZ LITE 1080p → 1440p,
UNLOCK FG 120HZ, Generator FSR3, Multiplier fixed; the same spot in the world, the game's idle camera drifting, 270 s
each). GPU times are the payload's own timestamps: wall time on a GPU the game is using too, so they grow in busier
scenes (x3 measured 5.6 ms at a quieter spot).

| Multiplier | Real fps | On screen | FSR3 frame generation, each real frame | Field + optical flow (once) | Each generated frame | FSR4-SOLIZ LITE |
|---|---|---|---|---|---|---|
| X2 | 36.3 | 72.8 | 4.3 ms | 1.6 ms | 2.5 ms | 2.27 ms |
| X3 | 31.6 | 94.2 | 6.9 ms | 1.9 ms | 2.4 ms | 2.30 ms |
| X4 | 29.6 | 118.4 | 10.1 ms | 2.3 ms | 2.5 ms | 2.26 ms |

X2 keeps the most real frames (the game answers the pad fastest); X4 fills the 120 Hz screen evenly (30 real × 4) for
about 10 ms of GPU time each real frame; X3 sits between them, its real frames short of the 40 its limiter allows here.
FSR4 itself at the same spot, 1080p → 1440p: **FSR4-SOLIZ LITE 2.3 ms**, **FSR 4.1.2 4.2 ms** a frame (150 s with X4).

- **Memory:** FSR4's 1440p pairs take 168 MiB and the x3 pool 232 MiB; the game keeps ~148 MiB (measured). The x4 pool
  is ~254 MiB (three outputs, three motion pyramids sharing their full-size level), so the game would keep ~126 MiB
  (estimated from the console's own allocation sizes). Both are checked at launch against the 80 MiB the game must keep.
- **When it does not fit:** ON X4 falls back to x3, then to x2 (Frame gen ON's layout, Output open again). The FSR4
  log's `F5: x4 asked` / `F5: x3 asked` lines say how much was missing, and the Frame gen row's help says so in the
  game. Without FSR3's third generated frame, the x4 layout runs x3.

| Switch in `/data` | What it does |
|---|---|
| `ps5-fg-f4-x3` / `ps5-fg-f4-x4` | ON X3 / ON X4 (the menu writes them; each clears the other), next launch |
| `ps5-fg-x3cap` | live: x3 at the most on the x4 layout, without a relaunch |
| `ps5-fg-f5-pin3` / `ps5-fg-f5-pin4` | live: the Multiplier row's X3 / X4 (X2 is `ps5-fg-f5-nodyn`) |
| `ps5-fg-f5-nodyn` / `ps5-fg-x2` | live: x2 in UNLOCK FG 120HZ, no dynamic count (`ps5-fg-x2` also sets one generated frame at 120 Hz when the session starts) |
| `ps5-fg-f5-copyfirst-off` | live: the x4 layout's present (a block's images copied into free display buffers first, flipped after) back to one image copied and flipped at a time; `ps5-fg-f5-copyfirst` turns it on for x3. If the copier thread does not copy for 2 s, copy first turns itself off for the session (`F5d: copy first OFF for this session` in `ps5-worker.txt`) |

**Status:** x3 and x4 have both run on a base PS5: the table above was measured with F7 on 12 December 2026 (since then F7b only made
FSR3's UI motion step lighter). The capture rows do not take x4 blocks (four images is all they hold). The worker log
(`ps5-worker.txt`) has a line for each dynamic change, e.g. `F5c: dynamic: x3 -> x4 (...)`, and
`F5h: dynamic: x4 -> x2 at 30 (...)` for the fallback below x4.

**Coming next:**

- **A fixed 30 → 120 mode** for ON X4 (30 real + 3 generated), beside the dynamic count in UNLOCK FG 120HZ.

### Recommended: OnionHEN Mod

Run this fork with **[OnionHEN Mod](https://github.com/windystrife/onionhen-mod)**, windystrife's mod of OnionHEN (GPL-3.0,
built on upstream v1.0.0-beta3). Its in-game overlay (*Toolbox → Monitoring & Display → Overlay style*: Compact,
Detailed or FPS only) reads this payload's status file in GTA VI and shows **FG, UPSCALE, FRAME TOTAL / REAL / GEN,
OUTPUT, GPU TIME and PRIMS** next to its own DRAWS, frame pacing (1 % / 0.1 % lows, P99, stutters), temperatures, fan
duty and APU power. Its Toolbox also has a fan threshold (this payload's own **Tuning → Fan** row does the same; use
one of them). Get it from
the repository's latest release, or add its payload manager source:
`https://raw.githubusercontent.com/windystrife/onionhen-mod/main/pldmgr/payloads.json`.

## How it works

<p align="center"><img src="docs/readme/fsr4/how-it-works-fsr4.png" alt="How this fork works: the game renders 1080p at 40 frames a second; FSR4-SOLIZ LITE (or the full FSR 4.1.2) upscales each frame to 1440p or 4K in place of the game's TAA, then the game adds its post-processing, HUD and menus; FSR3 frame generation (x2, x3 or x4, or MOTION) builds frames in between from the motion vectors, depth and optical flow, keeping the HUD from the real frame; the TV shows 120 frames a second" width="100%"></p>

The payload hooks two places in the game: the call that hands each frame to the display, and the upscaler call that
already receives the frame's **motion vectors and depth**. In this fork **FSR4 runs at that upscaler call, in place of
the game's TAA**: it takes the low-resolution render (1080p, say) with its motion vectors and depth and writes the 1440p
or 4K frame, and the game then adds its own post-processing, HUD and menus on top as usual. Each time the game finishes
a frame, frame generation runs as part of the game's own GPU work and paces the real and generated frames out evenly at
120 Hz (or 60): one generated frame per real one at x2, two at x3, three at x4.

**MOTION** moves both real frames along the game's motion vectors to the in-between moment and uses depth to decide
what is in front. Background that a moving object uncovers comes from the one real frame that shows it. The HUD,
menus and the player's own outline are kept from the real frame, so text stays sharp and nothing trails behind the
player. **FSR3** does the same job with AMD's optical flow.

## The in-game menu

<p align="center"><img src="docs/readme/menu-pages.png" alt="The in-game menu's four pages in this fork's FSR4 build, drawn by the console's own menu code (native/tools/readme_pictures.py): Main with Mode UNLOCK FG 120HZ, Frame gen ON, Multiplier X2, Generator FSR3; Tuning; Upscaling with FSR4-SOLIZ from 1080p to 1440p; Game patches" width="88%"></p>

Hold **L1 + R1 and click the touchpad** to open it, or use the buttons picked in **Tuning > Menu button** (below).
Up / Down select, Left / Right / Cross change, Circle goes back. Every change is saved at once and kept for the next
launch.

| Page | Rows |
|---|---|
| **Main** | Preset (`AUTO` / `QUALITY` / `PERFORMANCE` / yours), Mode (`40 LOCK 120HZ`, `UNLOCK 120HZ` - `UNLOCK FG 120HZ` while frame generation runs -, `30 LOCK`, `UNLOCK 60HZ`, `OFF (30)`), Frame gen, Multiplier (`DYNAMIC (BETA)` / `X2` / `X3` / `X4`), Generator (`MOTION` / `FSR3`), Sharpness, Color & contrast, Language (`ENGLISH` / `CHINESE`) |
| **Tuning** | HUD, UI masks, Scene changes, Character guard, Anti-Lag, Menu button, Fan, Save as preset (a generator's own rows show only while it is picked), Original game (opens the ORIGINAL GAME SETTINGS page) |
| **Upscaling** | Upscaler (`OFF` / `GAME TAA` / `FSR4-SOLIZ` / `FSR4`), Output (1440p / 4K), Render resolution, Texture detail, Keep after restart, Graphics menu, Original game (Game graphics with `/data/viceFx/ps5-fg-menu-gamegfx`), Game TAA under FSR4, Capture comparison, Capture frame gen set |
| **Game patches** | Launch resolution, Launch upscale, Overlay, Motion blur, Skip intro logos, Dynamic weather, Story Mode Weather Fix, Field of view, Auto-launch, VI-Patch & XML patches ([VI-Patch](#vi-patch-from-the-menu)'s page first, then your own) |

A small banner in the top-right corner says when frame generation starts and when a resolution change is applied.

**Fan** (Tuning, F5f, run on a console): the temperature the console's fan spins up at - `AUTO` (the console's own
curve, 77 °C) or 70 / 65 / 60 / 55 / 50 °C. Lower is cooler and louder. The menu writes `/data/viceFx/ps5-fg-fan-<C>`; the
auto-launcher (or, without it, the payload while the game runs) writes the threshold to `/dev/icc_fan` every 2 s, as
[OnionHEN Mod](#recommended-onionhen-mod)'s fan control does, and the console's own 77 °C once when it goes back to
`AUTO`. Without such a switch nothing is written. Use one fan control at a time (not this and OnionHEN Mod's together).

**Menu button** (Tuning): the buttons that open and close the menu, for fewer accidental opens. `L1+R1+TOUCH` (hold
L1 + R1 and click the touchpad, the default), `HOLD 1 S` (hold L1 + R1 + touchpad for 1 second), `L3+R3` (click both
sticks together) or `L3+R3 HOLD` (hold both sticks in for 1 second). It applies at once: the next opening uses it.
While all of the picked buttons are down the game gets no input - for a HOLD value during the whole second, and letting
go early opens nothing - so with an L3 + R3 value the game no longer gets L3 + R3 pressed together. Each button on its
own still reaches the game. Circle still closes the menu from its main page. Switches: `/data/viceFx/ps5-fg-menukey-hold`,
`/data/viceFx/ps5-fg-menukey-l3r3`, `/data/viceFx/ps5-fg-menukey-l3r3-hold`; none, or more than one, is the default.

**Language** (Main, the last row): the menu and the stats bar in `ENGLISH` (the default) or in
Simplified Chinese (`CHINESE`). It applies at once and is kept (`/data/viceFx/ps5-fg-lang-zh`). Names - films, lenses,
cars, FSR3 - stay as they are. The words and their glyphs are one file, `/data/viceFx/ps5-fg-lang/zh-Hans.bin`, which the
payload writes itself; to correct a translation, edit `native/m3b3/lang/zh-Hans.json`.

**Stats bar** (Game patches > Overlay > `STATS`): [OnionHEN Mod](#recommended-onionhen-mod)'s game monitor bar, in its
colours and layout: FRAME / REAL / GEN fps, CPU temperature and use, GPU temperature, clock and busy share, fan duty, the render
size, draws and primitives a frame, the upscaler, APU power and the output format, centred at the top. Tuning > Overlay
position moves it at once: `TOP` (the default), `BOTTOM`, or `AUTO` - the bottom centre while OnionHEN Mod's own bar is set
to the top in its `config.ini`. `/data/viceFx/ps5-fg-statbar-old` brings back the small overlay in the top-left corner. A warm
reading turns amber, a hot one red.

The GPU's busy share (`GPU 61°C 2230MHz 63%`, FSR4 builds, F5f, not yet checked on a console) comes from the two GPU
timestamps the module already puts in each frame and the CPU's times around them: each frame counts
`min(span, label seen - submit) + FG block` against its whole period, over a second, so the time the GPU waits for the
game (the frame limiter, Anti-Lag, a CPU-bound scene) is left out. It can only read high, never low, for this game's
graphics work; other queues are not counted. No value until a second of frames has the timestamps.

### Trainer (test)

<p align="center"><img src="docs/readme/trainer-pages.png" alt="The trainer's five pages, drawn by the console's own menu code (native/tools/readme_pictures.py) from a sample state: TRAINER with its PLAYER, WEAPONS, VEHICLE and WORLD rows, then those four pages" width="88%"></p>

Story mode only, for game versions 01.002.001 and 01.003.001. Press **Triangle** while the menu is open: the TRAINER page (Circle goes
back). Its first four rows open the **PLAYER**, **WEAPONS**, **VEHICLE** and **WORLD** pages (Cross opens, Circle
returns); under them are **To map waypoint** and four **saved places** (Slot, Go to slot, Save here).

- **PLAYER**: God mode, Never wanted, Wanted level (0-5), Heal, Infinite stamina, Run speed (up to +15%, the most the
  game accepts), Invisible, Super jump (experimental).
- **WEAPONS**: Infinite ammo (the clip stays full, so no reload), Refill ammo and Weapon set (DEFAULT, MELEE or FIST &
  KNIFE: the game's own named sets).
- **VEHICLE**: Spawn (16 vehicles), Repair, Vehicle god mode, Flip upright.
- **WORLD**: Hour, Freeze time, Weather, Clear weather, Season, Slow motion, Traffic, Pedestrians.

Hour and Freeze time write the game's own clock and work without anything else. Everything else needs the script
tick, which goes in only with the switch `/data/viceFx/ps5-fg-trainer` (the State row's Cross makes it; it applies at the next
launch). Without that switch the game's code is not touched. The State row says READY, CLOCK ONLY, NOT STORY or OFF
and why. Nothing runs outside story mode, and every switch on these pages is OFF at every launch: nothing is
remembered except your weather, season, place and vehicle picks (the places in `/data/viceFx/ps5-fg-tr-slots.txt`, the
vehicle in `/data/viceFx/ps5-fg-tr-vehicle`).

What to expect: God mode does not stop scripted deaths. Never wanted and Vehicle god mode can block a mission that
needs the police or a wrecked car: switch them OFF for it. The game saves by itself, also after an arrest: set Wanted
level back to 0 when you are done with it. Refill ammo changes ammo counts, which your save keeps.
Spawn uses the game's own vehicle cheat, so the game may mark the save as having used cheats; on foot each new one
replaces the last, while you ride the earlier one stays. Weapon set **replaces** what you carry with that set, and your
save keeps the result.
Super jump pushes the first moments of a jump upward and does nothing to fall damage: use it with God mode. It is a
test, and it goes again if it does not clearly jump higher on a console. There is no armour, no money and no "give
all weapons": this game version has no safe way to set them. Log: `/data/viceFx/ps5-framegen-logs/ps5-trainer.txt`. Copy your
save before you try any of it.
**Season** (GAME / FOG / RAIN / SUNNY / STORM; Left / Right pick, Cross applies) asks the game for that season's
weather cycle, from [ViceTuner](https://github.com/HSgod/ViceTuner) (HSgod): it changes over a few minutes, not while
a mission or script owns the weather, and the game may set its own again; GAME stops our tries. The pick is kept in
`/data/viceFx/ps5-fg-tr-season`.
The rain rows rain at their own strength. In 01.002.001 the rain does not come from a weather type's own rain value:
every frame the game's time-cycle pass picks the rain modifier (one index for the whole game, 5 on the console) and
gives it an amount from the time cycle, and the rain level is that amount times a weight. The old DRIZZLE / RAIN /
THUNDERSTORM types give no amount, so the game drops the modifier (-1) and nothing falls; am_hurricane gives one. The
game has two words for this, used only while the world is frozen: an amount override and a forced modifier index
(both -1 when unused). So **DRIZZLE**, **RAIN**, **SHOWER** and **THUNDERSTORM** land on their own type and set those two
words: the index the game finds for the rain modifier, and the amount = the type's own rain value (DRIZZLE 0.40, RAIN
0.60, SHOWER 0.20, THUNDERSTORM 1.00). **THUNDER**'s own value is 0.00, so it uses THUNDERSTORM's type. **HURRICANE**
stays where the game sends it (am_hurricane, which rains by itself). The words are written only over the game's own
unused values and only when the world is not frozen; they go back on Clear weather, on the next Weather row, when a
mission or script takes the weather, and when the trainer turns off. If they cannot be written, the row goes to
am_hurricane_au / am_hurricane instead (heavy rain). If a row's own type is still dry 10 s later, the row is pressed
again on that hurricane type with the same amount. The log has `rain:` and `rain words` lines and, 10 s and 60 s
after each row, the rain level, the modifier and the time-cycle values.

Credits: GTA VI NativeDB from ScriptHook VI ([github.com/modpapi/scripthook-vi](https://github.com/modpapi/scripthook-vi)),
CC BY 4.0. Changed: reduced to the natives this mod calls. Native call forms and game-mode check after ScriptHook VI
(modpapi, GPL-3.0-or-later). Script tick point on PS5 after Chiev VI / ScriptHook VI PS5 (GPL-3.0-or-later).
Weather names and calls compared with other menus (facts only, no code of theirs): MandyMenu
([github.com/tsuremen2/MandyMenu](https://github.com/tsuremen2/MandyMenu), GPL-3.0), ViceHook
([github.com/0x000NULL/vicehook](https://github.com/0x000NULL/vicehook), MIT), basic-menu-src
([github.com/OnlyMoisties/basic-menu-src](https://github.com/OnlyMoisties/basic-menu-src)), GrandTheftMenu
([github.com/APOTHEKKER/GrandTheftMenu](https://github.com/APOTHEKKER/GrandTheftMenu)) and vice-mod-menu-ps5
([github.com/Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)).

Credits for the PLAYER, WEAPONS, VEHICLE and WORLD pages: native names, ids and signatures from the same NativeDB
(CC BY 4.0, reduced to the natives this mod calls). Chiev VI ([github.com/Lechefdev/chiev-vi](https://github.com/Lechefdev/chiev-vi))
and ScriptHook VI's trainer, GPL-3.0-or-later: the call forms, the hold timing, the ammo type list, the 64-bit model
keys and the notes on what each native does in game; this fork is GPL-3.0, so their terms are met by keeping the
notices. Vehicle model names: ragetools/vi-data (commit 83e3ab2), as named in ScriptHook VI's vehicle list. The game's
vehicle cheat function as a way to spawn: Z-ROX trainer (GPL-3.0-or-later), through Chiev VI's notes; its use from the
pad-read thread on PS5 01.002.001: vice-mod-menu-ps5 ([github.com/Kuroosh/vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)),
facts only, no code. The PS5 addresses in this mod were measured in our own copy of the game. Feature list
compared with Menyoo DX12 ([github.com/joeplenty/menyoo-dx12](https://github.com/joeplenty/menyoo-dx12)): its MIT
`docs/FEATURES.md` only, nothing of its core was read or used. Also read for comparison (MIT / Apache):
[github.com/nanoeray/ScriptHookVI](https://github.com/nanoeray/ScriptHookVI) and
[github.com/larpingvibecoder/gta-vi-scripthook](https://github.com/larpingvibecoder/gta-vi-scripthook).
ViceTuner (HSgod, GPL-3.0) is credited above for Season; nothing new was taken from it for these pages.

### Original game settings (test)

Tuning's last row and Upscaling's **Original game** open the ORIGINAL GAME SETTINGS page, ported from
[ViceTuner](https://github.com/HSgod/ViceTuner) v2.3.0 by HSgod (GPL-3.0). Game version 01.002.001.

| Row | Values | What it changes (the game's own timecycle, each frame) |
|---|---|---|
| Look (not in an FSR4 build: it is on WINDYLIGHTING there) | OFF, ViceTuner's 15 looks (VICE CITY NEON, FILMIC CINEMA, NEO-NOIR B&W, ...) | a look with its own values; holds the film and Windy Natural while ON |
| Saturation | 0 % .. 180 %, steps of 5, 100 % the game's own | the colour, times the look's |
| Exposure | -1.5 .. +1.5, steps of 0.1, 0.0 the game's own | the game's exposure target, added to the look's |
| Warmth | -100 .. +100, steps of 10, 0 the game's own | cooler / warmer white balance, added to the look's |
| Timecycle bloom | OFF, 10, 25, 50, 75, 100 (the game's own), 125, 150, 200 % | the game's own glow around lights, times the look's (OFF sends 2 %) |
| Film grain | GAME / OFF | the game's own grain (not WindyFilm's) |
| Lens effects | GAME / OFF | the game's colour fringes and lens distortion at the screen's edges |
| Quality lock, LOD lock | OFF / ON, next launch | game patches: the game stops cutting shadow quality in action, and draw distance at speed. Both cost GPU time; with LOD lock the game may slow for 1-2 s when driving |

- The six rows are your own adjustment, on top of a look or of the game with the Look OFF; picking a look keeps them.
  They do not turn the film or Windy Natural off. No GPU cost from us: the game's passes run with other numbers.
- They need the look tick, which goes in at a launch only with `/data/viceFx/ps5-fg-look`. The page writes that switch while
  a look is ON or any of the six rows is not at the game's own, and removes it when none is; the rows are kept in
  `/data/viceFx/ps5-fg-look.txt` (`gsat= gexp= gwarm= gbloom= ggrain= glens=`, each only when not at the game's own). The
  first change needs one restart of the game; after that each change is live. Without the switch the game's code is
  not touched. A row's help says READY (live), NEXT LAUNCH, waiting (no frame from the game for 5 s) or, where the
  game's code differs at the tick's place, the rows show UNAVAILABLE.
- Log: the `look:` lines of `ps5-fg-loader.txt` and `ps5-worker.txt` (the rows and Timecycle bloom's real multiplier).

Running ViceTuner beside this payload is not a supported pair (both hook the flip, the pad and the display
registration): turn its frame generation, 120 Hz, FOV and weather off, or use one of the two.

<p align="center"><img src="docs/readme/stats-bar.png" alt="The stats bar, drawn by the payload's own code over a game frame with sample readings: FRAME 49.5, REAL 34.6, GEN 14.9, CPU 66 °C 26 %, GPU 48 °C 2230 MHz, FAN 55 %, RENDER 1920x1080, DRAW 2572, PRIM 1.14M; second row UPS FSR4-SOLIZ 1080p to 1440p, APU 222 W, OUT SDR 8-BIT" width="100%"></p>

### VI-Patch and ViceTuner in the game's Settings menu (test, not yet checked on a console)

The game's own **Settings** menu gets two more tabs after WindyLighting's, drawn by the game: **VI-Patch** (titled
**VI-Patch (ViceFX)** where VI-Patch's own Settings tab is there too) and **ViceTuner**. They change the same values
as the ViceFX menu, in the same files.

- **VI-Patch**: the PC's six sections (Camera, Gyro aim, Gore, World, Picture, Character), then VI-Patch on PS5
  (Untested entries, Code room). A VI-Patch row picks the same `vp-<slot>` entry as
  [the menu's VI-Patch page](#vi-patch-from-the-menu), by the same rules (untested entries, the code room, one member
  of a family); Weather fix, Dark screen edges, Aim and speed vignette, Motion blur and No lens flare are the ViceFX
  menu's own switches for those game patches. A pick there applies at the next launch.
- A row that cannot change shows why as its one value: `No VI-Patch file`, `Not in the VI-Patch file`,
  `Untested (see last row)`, `Not in VI-Patch for PS5` (First-person FOV and the gyro's two sensitivities: VI-Patch
  for PS5 has no value for them) or `Not on PS5` (Vignette, and Game bloom after No bloom: on the PC it scales the
  bloom in the game's final picture; on PS5, Timecycle bloom on the ViceTuner tab sets the game's glow). Code room
  reads `Fits`, `No room` or `Not known`.
- **ViceTuner**: the PC's sections, rows and steps, then the PS5's own. **Exposure** (Exposure, Highlights),
  **Colour** (Desaturation, Vignette), **Bloom and lens** (Timecycle bloom, Lens flares), **Sky and light** (Stars,
  Moon, Sun light, Sky ambient), **Distance** (Shadow distance, Far clip, Detail at distance), then **Look** (State,
  Look: Off or one of ViceTuner's 15 looks) and **More on PS5** (Contrast, Warmth, Black level, Neon boost, Film
  grain, Lens effects). Every row is your own value on top of the look; its game's own value reads `The game's`.
- Exposure, Desaturation, Warmth, Timecycle bloom, Film grain and Lens effects are the ORIGINAL GAME SETTINGS page's
  Exposure, Saturation, Warmth, Timecycle bloom, Film grain and Lens effects. Exposure and Desaturation show the PC's
  steps (half stops; 0 / 50 / 75 / 125 / 150 %): a finer value set on the ViceFX page shows as the nearest step here
  and is kept until you pick one. The others are on this tab only and kept in the same `/data/viceFx/ps5-fg-look.txt`
  (`gcon= gneon= gblack= ghdrw= gshadow= glod= gfar= gvig= gstars= gsun=`, each only when not at the game's own).
- Lens flares, Moon and Sky ambient read `Not on PS5 yet`: ViceTuner's public source has no number for those game
  values. No lens flare on the VI-Patch tab switches the flares off.
- All rows are live once the look tick is in; **State** says `Live`, `Restart the game once`, `Waiting for the
  game`, `Off: the game's values` or `Not on this game version` (then every row shows that and nothing changes).
- Vignette 0 % is ViceTuner's switch (none); 25 .. 150 % scale the game's own. A look without a vignette keeps none.
  The aim and speed vignette is the VI-Patch tab's.
- Shadow distance, Detail at distance and Far clip over the game's cost GPU time (the last two CPU time too, Detail
  at distance also memory); under it they save it. Their tops stay at 120 / 120 / 130 % until measured. With Quality
  lock or LOD lock on, Shadow distance or Detail at distance may do less. Sun light is the direct light: the game's
  exposure adapts, so it mostly changes contrast. Stars goes up to 800 %; with Clear Night, which brightens the stars
  itself, the two together stop at 800 %.

## Getting started

**You need:**

- a jailbroken PS5 or PS5 Pro with an ELF loader on port 9021 (kstuff running);
- the game at version 01.003.001 (PPSA38500 or PPSA01547) or 01.002.001 (PPSA38500); other versions are not supported.
  Any firmware;
- if no logs show up in `/data/viceFx/ps5-framegen-logs/` after a launch, the game cannot reach `/data` on your setup: start
  ShadowMount+ first.

**Install:**

1. Download the latest **[release](https://github.com/Swordpdf/ps5-mvfg/releases/latest)**. Its notes say which file
   to send. For FSR4-SOLIZ / FSR 4.1.2 with x3 / x4 frame generation, take `ps5-vicefx-1.1.2.elf` (1.1.2) from
   **[this fork's releases](https://github.com/windystrife/ps5-vicefx/releases)** instead.
   For the lenses (WINDYLIGHTING > Lens, lens bokeh and the lens pictures), also take `ps5-vicefx-1.0.0-lenses.zip`
   from the same release, unzip it and copy its `ps5-fg-lens` folder over FTP to `/data/` on the PS5, so the files sit
   in `/data/viceFx/ps5-fg-lens/` (`list.tsv`, `windylens.wld`, `pictures.wlp`, ...). Without it the Lens row has no lenses.
2. Close the game, then send the `.elf` to port 9021. It stays in the background and catches every launch until the
   console restarts.
3. Start the game and load your save. Frame generation starts once you are in the world, and the banner says
   **FRAME GEN ON**.
4. Open the menu with **L1 + R1 + touchpad** (Tuning > Menu button can change that). A new install starts on the
   **AUTO** preset, which picks 40 → 120 on a Pro with a 120 Hz screen and 30 → 60 otherwise.

**Updating:** send the new file in place of the old one. Your settings, presets and XML patches are kept.

**PS5 Payload Manager:** add this fork as a source (**Settings → Manage Sources → Add Source**) to install the latest
release from the console and get its updates there:
`https://raw.githubusercontent.com/windystrife/ps5-vicefx/main/repo.json`. It lists the same file as the latest
release, with its SHA-256, so the manager checks each download. Start it with the game closed, as in step 2.

## Consoles and firmware

Any firmware runs: a firmware without its own row in `native/m2r/fw_profiles.h` gets the generic recipe, and the loader
log says it is untested. What decides whether a console has room is its free memory, not its firmware. On a base PS5
the payload makes the game's GPU block 1 GiB smaller by itself so frame generation fits.

| Console | Reported working |
|---|---|
| **PS5 Pro** | 11.60 · 13.00 · 13.40 · 13.60 |
| **PS5** (fat, slim) | 4.03 · 4.50 · 4.51 · 5.50 · 6.02 · 7.20 · 8.00 · 9.60 · 10.01 · 11.00 · 11.20 · 11.40 · 11.60 · 12.02 · 13.00 · 13.20 · 13.60 |

Our own test console is a PS5 Pro on 13.00. Patched copies of the game (backports, PSSR on or off) run too: every place
the payload writes is checked against the game's own bytes first and skipped if they differ.

## Settings, presets and problems

- **Presets:** `AUTO`, `QUALITY` and `PERFORMANCE` are built in and worked out for your console and screen. Save your
  own from the Tuning page, or write them as text files in `/data/viceFx/ps5-fg-presets/`:
  ```
  name=Night drive
  mode=40-120          # 40-120 | 60-120 | 30-60 | unlocked | off
  generator=fsr3       # motion | fsr3
  sharpness=med        # off | low | med | high
  color=cinema         # off | subtle | vivid | cinema
  ```
- **All settings in one file:** `/data/viceFx/ps5-fg/settings.txt` lists every switch, grouped, with a few words on each.
  Edit it over FTP if you prefer that to the menu.
- **Your own XML patches:** PS Patch System XML files in `/data/viceFx/ps5-fg-patches/` (and the PS Patch System's own
  file) show up on the menu's **VI-Patch & XML patches** page, under its VI-Patch row (VI-Patch's file gets its own
  page: [VI-Patch from the menu](#vi-patch-from-the-menu)). An entry is applied whole or not at all, and never over the
  mod's own code.
- **With the PS Patch System running:** it writes the entries switched on in its own settings after frame
  generation's code goes into the game's code padding. The payload reads those settings
  (`/data/user/patches/xml_prospero/!_settings.xml`) and keeps its code clear of them. When they leave no room, it
  writes nothing at that launch, so the game plays without frame generation, and the loader log names the entries to
  switch off. If something still writes over the launch hook before the game uses it, the game's own function is put
  back and the game starts without frame generation instead of crashing (issue #2).
- **Game graphics settings:** Upscaling > **Graphics menu** `ON` (next launch) adds the game's own hidden Graphics page
  as the first tab, `Graphics Settings`, of its Settings menu. With `/data/viceFx/ps5-fg-patch-gfxprobe` (next launch) the payload notes
  the settings as the game runs them in `/data/viceFx/ps5-framegen-logs/ps5-gfxset.txt`, and each change you make there gets
  a before / after record: real fps, GPU time, draws (`/data/viceFx/ps5-fg-gfxset-shots`: a screenshot after each). It only
  reads; stand still while changing a row and wait about 10 s.
- **Game graphics (base PS5):** Upscaling > **Game graphics** `ON` (next launch) opens its own pages: a **Graphics
  preset** (`GAME`, `SERIES X`, `SERIES S`, `SERIES S LOW`: the game's own values for those consoles wherever this
  console's are higher) and a value per setting, saved in `/data/viceFx/ps5-fg-game-graphics.txt` with the same keys as
  kittygasm's `settings.ini`. Every row only goes cheaper than the game’s own value. `SERIES X` also raises two rows
  (tinted shadows, grass distance) once one launch has noted the free memory, and stops raising them by itself
  after two early ends in a row or when memory runs short (`/data/viceFx/ps5-fg-gfx-up-tripped.txt`; picking `SERIES X` again
  clears it). Since 12-19 the menu shows this row only with `/data/viceFx/ps5-fg-menu-gamegfx` (made by hand; at the launch):
  without it Upscaling has **Original game** in its place (the page has no room for both). The switches and files
  above keep working either way.
  `/data/viceFx/ps5-fg-patch-gamegfx-full` adds the full list: 99 settings, with the Textures and Post and more pages.
- **Something wrong?** Close the game and send `/data/viceFx/ps5-fg/report.zip` with your console, firmware and mode. It holds
  the session's logs and your settings, nothing else.

## Built-in game patches

| Patch | What it does | Thanks to |
|---|---|---|
| Frame rate, 120 Hz output | The game's frame step for 40, 60 or unlocked, and 120 Hz output (the Mode row) | illusionyy (the 120 Hz call) |
| Motion blur off | No blur smearing what frame generation interpolates: the setting and the blur's strength. On by default (Motion blur `ON` turns it back on) | leomars32012-cyber, Lilpez, ZiZc3 |
| No vignette, no dark edges | No dark corners at speed or when aiming, no darkening at the screen's edges: frame generation warps that darkening with the world. On by default, no menu row (`/data/viceFx/ps5-fg-patch-novignette-off`, `-nodarkedges-off`) | ZiZc3, OverkillLabs3 |
| No depth of field, no lens flare | A sharp background and no lens flares from the sun and lights, and GPU time back on a base PS5. On by default, no menu row (`/data/viceFx/ps5-fg-patch-nodof-off`, `-nolensflare-off`; VI-Patch's No Bloom shares the lens flare's first line, the same bytes: both apply) | ZiZc3 |
| Skip intro logos | Straight to the title screen | ZiZc3 |
| Dynamic weather | Rain, clouds and storms again: the weather picks from all 181 of the game's cycles (experimental) | HSgod, arctco |
| Story Mode Weather Fix | The season follows the story chapter (winter, spring, summer, autumn) instead of winter all game; one weather patch at a time | ZiZc3, TaPiOn-, idarius |
| Field of view | A narrower (70-90 %) or 10-40 % wider third-person view; live once its code is in (70-140 %); first person as shipped | ZiZc3, Kemerd, HSgod (the narrow values) |
| Close game fix | No hang (CE-108255-1) closing the game after a save; on by default | Eizovoid |
| Lighter shadows | Simpler shadows and fog (volumetrics): GPU time for frame generation. On by itself on a base PS5, off on a Pro; no menu row (`/data/viceFx/ps5-fg-patch-lightgfx-off` leaves it out, `/data/viceFx/ps5-fg-patch-lightgfx` puts it on a Pro); next launch. While it is on, the Graphics menu's sun shadow and volumetrics rows change nothing | Lilpez (LPZ Framegen), Roospi22 |
| Graphics menu | The game's own hidden Graphics page as the first tab, `Graphics Settings`, of its Settings menu: its video, advanced graphics and graphics settings, named. Off by default, experimental; next launch | OverkillLabs3 (the settings' names), ZiZc3 |
| Quality lock, LOD lock | The game stops cutting shadow quality in action / draw distance at speed (the ORIGINAL GAME SETTINGS page). Off by default; next launch | OverkillLabs3, HSgod |
| GPU memory -1 GiB | Room for frame generation on a base PS5, or beside PSSR on a Pro (automatic) | Lilpez (the approach), artjsalina5 |
| PSSR at 35 % | PSSR's own settings tuned for frame generation on a Pro | bsk193 |

## VI-Patch from the menu

[VI-Patch](https://github.com/ZiZc3/VI-Patch) is a PS Patch System XML file of GTA VI patches by ZiZc3 and its
contributors. The menu runs VI-Patch's own file, on its own page; nothing of VI-Patch ships with this mod.

- **Get it:** VI-Patch's `PPSA38500.xml` from [github.com/ZiZc3/VI-Patch](https://github.com/ZiZc3/VI-Patch) (a
  release or `src/`). Put it at `/data/viceFx/ps5-fg-patches/VI-Patch.xml` (FTP), launch the game, then open Game patches >
  **VI-Patch & XML patches** > **VI-Patch**. The file for 01.002.001 (1.9.5) works on 01.003.001 too:
  ViceFX finds each entry's place there by itself and leaves the file as it is. Weather fix, No clothing and Uncensored
  stay off there, and so does an entry that differs from 1.9.5's. A file made for 01.003.001 goes first.
- **Picks apply at the next launch** and stay when you replace the file with a newer VI-Patch. A changed pick is tried
  for one launch first: if the game does not get to the world with it, the next launch leaves it off (`Held`) and
  applies the rest.
- The page: **Camera & controls**, **Characters**, **Gore** and **Picture** (below), **Built in (11)**, **New in this
  file** (only when the file has entries the menu does not know yet: plain `OFF` / `ON` rows), **Untested entries**
  (`HIDE` / `SHOW`) and **Code room** (`FITS` / `NO ROOM`).

| Group | Row | Values | What it does, its buttons in game |
|---|---|---|---|
| Camera & controls | First person | `OFF` / `ON` | R3 + D-pad Right switches between first and third person |
| | Freecam | `OFF` / `ON` | R3 + D-pad Left; then the sticks move and look, R1 / L1 up / down, R2 / L2 faster / slower, D-pad Up / Down the speed |
| | Gyro aim | `OFF` / `ON` | Hold L2 and turn the controller to aim |
| | No camera shake | `OFF` / `ON` | No shake from shots, explosions and speed |
| Characters | Play as | `LUCIA` / `MANDY` / `VICKY` | Mandy or Vicky in Lucia's place (a model swap) |
| | No clothing | `OFF` / `ON` | Hold D-pad Down and press R3 |
| | Uncensored | `OFF` / `ON` | AU / NZ copies: the uncut game. Story mode only |
| | No criminal profile | `OFF` / `ON` | Crimes no longer lower your criminal profile |
| Gore | Gore dead bodies | `OFF` / `ON` | Dead bodies can still lose limbs |
| | Dismemberment | `OFF` / `25%` / `50%` / `100%` | The chance a hit cuts a limb off |
| | Blast dismemberment | `OFF` / `ON` | Explosions blow limbs off |
| Picture | Ultrawide | `OFF` / `21:9` / `32:9` | For ultrawide monitors set to stretch 16:9 |
| | No Bloom | `OFF` / `ON` | No glow around bright lights, the sun and the sky |

These buttons do nothing while the frame generation menu (L1 + R1 + touchpad) is open: the game then reads a
controller with nothing pressed. None of them is part of the menu's own shortcut.

**Not offered:**

- VI-Patch's frame-rate and resolution entries (Unlock FPS, 60 FPS, 40 FPS, 1080p, 720p) are left out of the menu:
  the Mode and Upscaling rows set those.
- 11 entries are already in this mod; **Built in (11)** lists them with the row to use: No Motion Blur (Game patches >
  Motion blur), Skip intro logos (Game patches > Skip intro logos), Weather fix (Game patches > Story Mode Weather Fix),
  Weather fix Classic (Game patches > Dynamic weather), the two PS5 Pro presets (set by the mod on a Pro: Upscaling >
  Pro mode), and No Vignette, No Dark Edges, No depth of field, No lens flare and Close game fix (on by default).

**Limits:**

- **Code room:** First person, Freecam, Gyro aim, No clothing, Play as, Dismemberment, No criminal profile, Ultrawide
  and No Bloom add code in the game's code padding, where frame generation's own code goes too. Each fits alone; these
  pairs do not fit yet: No clothing with Play as, Freecam, Gyro aim, Dismemberment or No criminal profile; Play as with
  Freecam or Gyro aim; Ultrawide with Freecam; Freecam with Gyro aim. Story Mode Weather Fix, Field of view and the
  FPS counter take room there too: with Story Mode Weather Fix on, No clothing and Play as do not fit even alone. The menu refuses a pick that does not fit and names the pick to switch off; at launch
  an entry with no room is skipped, so frame generation always starts.
- **Freecam and Gyro aim** use memory words the Game graphics / Series S settings use: while one of them is on, those
  settings are skipped at that launch (the row says so).
- **Untested entries:** the entries that add code are not yet tested with frame generation. They show `UNTESTED` and
  are not applied until the page's **Untested entries** is `SHOW` (`/data/viceFx/ps5-fg-vp-untested`).

**Do not:**

- Switch the same entries on in the PS Patch System as well: pick VI-Patch's entries in this menu only.
- Load VI-Patch's own payload (`vipatch.elf`) beside frame generation. By VI-Patch's own cave map its payload-only
  features use 0x8f69380.. and 0x8f69400.. in the code padding and 0xe7c5500, 0xe7c6000.. and 0xe7c7020.. in the data
  page, where frame generation keeps its published inputs, `reg_shared` and `alloc_shared`. Those payload-only features
  (custom radio, hidden settings, 120 Hz, colour filter) are not in the XML and not available here.

VI-Patch by ZiZc3 and its contributors: Criminal, HSgod, OverkillLabs3, Eizovoid, TaPiOn-, idarius, Kemerd (VIctory),
SoftCastleCode (Freecam), Raul. Their patches, their file; this mod only runs it.

## Building

See **[BUILD.md](BUILD.md)**. In short: a Linux or WSL shell (macOS works too), a PS5 payload SDK with its LLVM
toolchain and the Vulkan headers. The FSR4 build (`toolchain/fsr4/build-f1-wsl.sh`) needs no `Lossless.dll` and puts
none in the payload; at run time the LSFG generator reads the player's own copy from `/data/viceFx/ps5-lsfg/`.

| Folder | What is in it |
|---|---|
| `native/one/` | the one-file payload: launch, game patches, settings |
| `native/auto/` | the auto-launcher that stays resident and arms every launch |
| `native/m3b3/` | the in-game module: frame generation (`mvfg.comp`), FSR3, LSFG, the menu |
| `native/m2r/`, `native/m3b2/` | the launch-time injector, firmware rows, and the loader's shared parts |
| `driver/` | the PS5 Vulkan driver the module links (GPL-3.0, Mihawk-99) |
| `native/m3b3/qssr.h`, `qssr.inc` | QSSR in place of the game's TAA (after VI.QSSR by Clippy95, GPL-3.0; Sony's library is not included) |
| `third_party/lsfg-vk/` | the Lossless Scaling frame-generation backend (GPL-3.0, lsfg-vk + Eden Emulator Project) |
| `third_party/vkd3d-shader/` | vkd3d 1.19's DXBC -> SPIR-V translator (LGPL-2.1-or-later, the Wine project): Lossless Scaling 3.3's shaders, translated on the console (`native/dxbc2spv/`) |
| `patches/` | the game patches as a PS Patch System XML file, and the script that builds them in |

**How it works in detail**, what is tied to the game and the firmware, and every switch behind the menu:
**[docs/technical.md](docs/technical.md)**. FSR3: [docs/fsr3.md](docs/fsr3.md).

Not included: `Lossless.dll` (a paid app: no release of this fork carries it), builds, frame captures.

## Contributors

This project is built on its contributors' work. Thank you:

- **[@bsk193](https://github.com/bsk193)**: 11.60 support, the per-firmware profiles, the "PSSR off" patch and the
  firmware probe (#4); the 11.60 Pro pacing fix (#92); PSSR at 35 % with frame generation (#164); the Pro's TAA mode
  with a clean L3 + R3, the status banner, `settings.txt` and `report.zip` (#188).
- **[@hadobedo](https://github.com/hadobedo)**: one ELF for every console and the Auto-launch row (#124), frame-rate
  modes that apply at once (#167, #168), the refresh-rate fix (#166), the HDR format veto (#42), FSR3 priming (#158),
  Keep after restart, sharpening once in HDR (#185), Mode OFF without a copy (#186), no `/data` I/O on the worker
  (#93), and showing that packed HDR output is the correct one.
- **[@arctco](https://github.com/arctco)**: AMD FidelityFX FSR 3.1 frame generation with HUD protection and the
  HUD-safe sharpening and colour pass (#128); exact UI masks, the LSFG head fix, the optical-flow fallback and HDR HUD
  fixes (#153); Anti-Lag and the weather 181-cycle fix (#178); FSR3 quality work and a PC replay of its shaders (#182).
- **[@ljk1291](https://github.com/ljk1291)**: LSFG with 10-bit (HDR) buffers (#29); the live render resolution and
  4K output (#157); the heat-haze fix after a live change (#194) and texture detail that follows the render (#195).
- **[@VibePorter](https://github.com/VibePorter)**: exact UI masks from the game's own UI layer (#138) and UI motion
  for prompts and markers (#163).
- **[@emoose](https://github.com/emoose)**: payloads that name themselves (#110); thin objects in front of the sky
  (#107); the character's double on camera turns (#123); UI masks after a resolution change (#183).
- **[@idarius](https://github.com/idarius)**: the 13.60 Pro row (#21) and its test sessions, frame generation with
  PSSR left on (#36), MOTION's shader optimised (#141), and the stock 13.60 work (#196).
- **[@dr00tb](https://github.com/dr00tb)**: HDR output (#8), the reproducible toolchain (#9), launch diagnostics
  (#10), probe labels (#11), the scrub check (#12), and the PSSR-check research (#7).
- **[@thenayr](https://github.com/thenayr)**: following the game's display buffers across re-registrations (#25),
  HUD boxes only while the minimap or compass is on screen (#27), and 13.60 with the stock game (#26).
- **[@holdmysocks](https://github.com/holdmysocks)**: the runtime PSSR + fallback upscaler hooks (#73), and the
  occlusion and edge rules for motion vectors (#75).
- **[@dilalej](https://github.com/dilalej)**: the host tests and CI (#55, #57-#61), isolated shader builds (#54), the
  test report form (#52), and the auto-launcher judging an OFF session correctly (#71).
- **[@illusionyy](https://github.com/illusionyy)** ([PS Patch System](https://github.com/illusionyy/ps-patch-system)):
  the 120 Hz output call the Mode row makes, and writing into the game one page at a time on 13.60 (#196).
- **[@matteobakalli](https://github.com/matteobakalli)**: the base PS5 12.02 row and the macOS build fixes (#187).
- **[@syedshaazam6-dev](https://github.com/syedshaazam6-dev)**: keeping clear of the PS Patch System's padding
  lines (#161).
- **[@XarquiZ](https://github.com/XarquiZ)**: the macOS toolchain (#51), and base PS5 / 13.60 MOTION-only work and the
  early patcher (#24).
- **[@artjsalina5](https://github.com/artjsalina5)**: the base PS5 11.40 results and docs (#6), the base PS5 row,
  GPU memory -1 GiB and the built-in FPS counter (from #15).
- **[@newHeath](https://github.com/newHeath)**: disocclusion and shadow tuning, the live near plane and render size,
  and the Zen 2 copy (#22).
- **[@unsuns06](https://github.com/unsuns06)**: base PS5 on 5.50 and the vblank fit (#100).
- **[@iliyanpetevpetrov](https://github.com/iliyanpetevpetrov)**: firmware 13.40 and waiting for the hook's result
  (#130).
- **[@JMUtechnologies](https://github.com/JMUtechnologies)** (4.50, #53), **[@Alez36](https://github.com/Alez36)**
  (base PS5 13.60 report, #56), **[@Dreh42](https://github.com/Dreh42)** (base PS5 13.60 memory findings, #5),
  **[@emrankha97](https://github.com/emrankha97)** (13.60 Pro with PSSR, #33) and
  **[@Aznracer](https://github.com/Aznracer)** (13.60 Pro tuning and packed HDR on 13.60, #34; FSR3: subtitles held over warped road, `still_ui`, #145).
- **[@Lilpez](https://github.com/Lilpez)** ([LPZ Framegen](https://github.com/Lilpez/LPZ-Framegen), GPL-3.0): the
  motion-blur-off patch as applied there, the "Lighter shadows" patch sites (its GFX_FIX), the launch-time GPU-memory cut and its base PS5 13.60 results, the Guard
  method behind the character guard, and ideas this project adopted (launcher, crash fallback, in-game menu).
- **[@ZiZc3](https://github.com/ZiZc3)** ([VI-Patch](https://github.com/ZiZc3/VI-Patch), GPL-3.0): the "Skip intro
  logos" patch, the "Field of view" code (VI-Patch's view cave) and the "Story Mode Weather Fix" (VI-Patch's Weather
  fix 3.3 with TaPiOn-'s chapter findings and idarius), "No Vignette", "No Motion Blur" (the blur's strength), "No
  depth of field" and "No lens flare", their bytes as VI-Patch publishes them (ported from Swordpdf/ps5-mvfg TEST 5X,
  4b66bf7 / 50e9470).
- VI-Patch by ZiZc3 and its contributors: Criminal, HSgod, OverkillLabs3, Eizovoid, TaPiOn-, idarius, Kemerd
  (VIctory), SoftCastleCode (Freecam), Raul. Their patches, their file; this mod only runs it
  ([VI-Patch from the menu](#vi-patch-from-the-menu)).
- **[@Roospi22](https://github.com/Roospi22)**: the "Lighter shadows and volumetrics" game patch (ps5-mvfg #170, from
  LPZ Framegen's GFX_FIX).
- **OverkillLabs3** (issue 20 of HSgod's unlocker): the names, offsets and defaults of the game's 108 graphics
  settings and of its video settings, which the "Graphics menu" rows and the settings log are named from. The Graphics
  menu itself is ps5-mvfg's (Swordpdf/ps5-mvfg, TEST 5V), ported here; VI-Patch's "Unlock hidden settings" showed which
  function gives the game its text and where the Settings tabs are added (no code included). Also the research and
  patch behind "No dark edges", as VI-Patch publishes it, and the research behind "Quality lock" and "LOD lock" (issue
  20 of HSgod's unlocker).
- **[@Kemerd](https://github.com/Kemerd)** ([Broadside-RT](https://github.com/Kemerd/Broadside-RT), GPL-3.0): the
  projection filter and widen rule the "Field of view" code is built on.
- **[@HSgod](https://github.com/HSgod)** ([ViceTuner](https://github.com/HSgod/ViceTuner), GPL-3.0): the "Dynamic
  weather" patch sites (its weather fix and 181-cycle fix); the Original game settings page - the timecycle hook site, the
  override table, the 16 looks with their names and values and the slider rules (ported from its `vt_timecycle.c`),
  the Quality lock and LOD lock patch tables (`vt_antidowngrade.c`), the season cycles of the Trainer's Season row
  (`heap_patch.c`), the narrow Field of view values, and how the console's model is read for the loader log.
- **[@tsuremen2](https://github.com/tsuremen2)** ([MandyMenu](https://github.com/tsuremen2/MandyMenu), GPL-3.0) and
  **[@0x000NULL](https://github.com/0x000NULL)** ([ViceHook](https://github.com/0x000NULL/vicehook), MIT, Copyright (c)
  2026 Ethan Aldrich): the am_* weather names their weather rows hold (am_rain, am_heavyrain, am_thunder_storm,
  am_tropical_storm, am_hurricane, ...), which the Trainer's rain rows try; ViceHook's SET_RAIN, which showed us that on
  PS5 that native writes a word the game never reads (no code included).
- **[@OnlyMoisties](https://github.com/OnlyMoisties)** ([basic-menu-src](https://github.com/OnlyMoisties/basic-menu-src)),
  **[@APOTHEKKER](https://github.com/APOTHEKKER)** ([GrandTheftMenu](https://github.com/APOTHEKKER/GrandTheftMenu)) and
  **[@Kuroosh](https://github.com/Kuroosh)** ([vice-mod-menu-ps5](https://github.com/Kuroosh/vice-mod-menu-ps5)): how they
  set the weather on PS5 (by type index over all 168 types, their weather lists, the game's own next-weather cheat and
  the rain-level word), and the PS5 address of the SET_RAIN handler; facts only, no code included.
- **[@Eizovoid](https://github.com/Eizovoid)**: the "Close game fix" patch.
- **[@leomars32012-cyber](https://github.com/leomars32012-cyber)**: the game-patch sites for motion blur (no code
  included).
- **[@X1NONs](https://github.com/X1NONs)** ([PrefBar](https://github.com/X1NONs/PrefBar), GPL-3.0): how the stats
  overlay reads the console's sensors (no code included).
- **[OnionHEN Mod](https://github.com/windystrife/onionhen-mod)** (GPL-3.0): the stats bar's fields, group colours,
  value formats and row packing, ported from its game monitor bar.
- **[@lzq960605](https://github.com/lzq960605)** (pull request 25): the menu's Simplified Chinese translation.
- **Tombons** (Discord): the base PS5 L3 + R3 findings behind the automatic fix there.
- Everyone testing in the Discord: your logs and captures made every release better.

## Support this fork

The FSR4 networks are trained and tested on windystrife's own machines and console. If they help you, you can
[buy me a coffee with PayPal](https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&business=tungnt.rec%40gmail.com&item_name=Coffee%20for%20ViceFX&currency_code=USD) (**tungnt.rec@gmail.com**; you type the amount on the PayPal page). Thank you!

## License

**GPL-3.0-or-later** (see [LICENSE](LICENSE)). The payload links the GPL-3.0 PS5 Vulkan driver in `driver/`
(Copyright (C) 2026 Mihawk-99), so the whole work is GPL-3.0. Menu text: DejaVu Sans
([license](third_party/dejavu-fonts/LICENSE)); its Chinese characters: Droid Sans Fallback, Apache License 2.0
([license](third_party/droid-sans-fallback/LICENSE)). The Trainer: GTA VI NativeDB from ScriptHook VI
(github.com/modpapi/scripthook-vi), CC BY 4.0. Changed: reduced to the natives this mod calls. Native call forms and
game-mode check after ScriptHook VI (modpapi, GPL-3.0-or-later). Script tick point on PS5 after Chiev VI / ScriptHook VI
PS5 (GPL-3.0-or-later).
