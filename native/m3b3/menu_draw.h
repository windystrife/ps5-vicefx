/* menu_draw.h - the in-game menu's look and its compositing, with no console dependencies: menu.inc runs it on the
 * console, menu_preview.cpp on a PC (the same code, so a preview shows what the TV will).
 *
 * The menu owns a 1024 x 1152 region at the right of the screen, 8 x 9 of the display buffers' 64KB_R_X tiles
 * (128 x 128 texels each, 64 KiB contiguous; a texel's byte offset in its tile is dx(x) ^ dy(y)).
 *   md_render:     draws the menu into a canvas (premultiplied RGBA, 16 bits a channel).
 *   md_convert:    the canvas -> the region in tile order, premultiplied, in the display format: RGBA8 (alpha in the
 *                  top byte) for SDR; packed 2:10:10:10 PQ BT.2020 (1.0 = 203 cd/m2) plus an alpha byte a texel for HDR.
 *   md_copy_frame: a whole frame copied into a display buffer (streaming stores), the region's tiles blended with the
 *                  menu on the way (dst = menu + frame * (1 - alpha)); the display buffer itself is never read.
 * The design follows the approved mock-up (a neon panel: magenta -> violet -> cyan border, glowing selection, pills).
 * Text: DejaVu Sans (menu_font.h, gen_menu_font.py; license third_party/dejavu-fonts/LICENSE). */
#pragma once
#include <immintrin.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "menu_font.h"
#include "menu_lang.h" /* the menu in Simplified Chinese (the Language row): the words and glyphs from a file; English without */
/* F4z2 part B: the Series S rows (seriess_rows.h) and the own-choices file's reader / writer, shared with the payload.
 * The same path as gfxset.inc's "../one/seriess_build.h" (one copy of the rows in a build); a flat copy beside this
 * file is the fallback */
#if __has_include("../one/gamegfx_file.h")
#include "../one/game_build.h" /* g_gb: the running game build */
#include "../one/gamegfx_file.h"
#else
#include "game_build.h"
#include "gamegfx_file.h"
#endif
/* F5f: the Fan row's values and switches, shared with the payload's rewrite loop (native/one/sensors.inc) */
#if __has_include("../one/fan_switch.h")
#include "../one/fan_switch.h"
#else
#include "fan_switch.h"
#endif
/* the Menu button row: its values, help and the pad logic (menu.inc runs it; tests/menu_key_test.cpp) */
#include "menu_key.h"
/* the VI-Patch page (pages 18 / 19): VI-Patch's entries table and the code room check, shared with the payload
 * (native/one/user_patches.inc); a flat copy beside this file is the fallback (setup.sh stages them, with cave_layout.h) */
#if __has_include("../one/vipatch_rows.h")
#include "../one/vipatch_rows.h"
#include "../one/vp_room.h"
#else
#include "vipatch_rows.h"
#include "vp_room.h"
#endif

#define MD_W 1024
#define MD_H 1152
#define MD_INSET 34
#define MD_RAD 46
#define MD_L (MD_INSET + 54)
#define MD_ROW_H 98
#define MD_Y0 (MD_INSET + 272)
#define MD_TX0 20u /* the region's first tile column (x 2560) */
#define MD_TY0 4u  /* its first tile row (y 512: the panel centred on the 2160 lines) */
#define MD_TW 8u
#define MD_TH 9u
#define MD_TILES (MD_TW * MD_TH)
#define MD_TILE_TEXELS 16384u
#define MD_BUF_TPR 30u /* tiles in a display-buffer row (3840 / 128) */
#ifndef MD_VERSION
#define MD_VERSION "V0.10 TEST 2"
#endif
#ifndef G6_FSR3
#define G6_FSR3 1 /* PC menu_preview.cpp builds without g6_build_config.h */
#endif

/* ---- the items: each one maps to /data/viceFx/ps5-fg-* switches (menu.inc). Four pages of them - the main page, Tuning,
 * Game patches and Upscaling, each showing only the rows that apply now (md_build_pages) - and one with the players'
 * own XML patches (built at run time, menu.inc). Circle goes back a page, or closes the menu on the main page. ---- */
enum
{
    IT_PRESET, /* the main page */
    IT_MODE,
    IT_GEN,
    IT_RCAS,
    IT_COLOR,
    IT_TUNING,  /* -> the tuning page */
    IT_PATCHES, /* -> the game patches page */
    IT_HUD,     /* tuning */
    IT_UIMASK,  /* the exact UI masks (mvfg.inc): /data/viceFx/ps5-fg-nouimask, /data/viceFx/ps5-fg-uimaskdebug */
    IT_SCENE,
    IT_GUARD,
    IT_FLOW,
    IT_LSFGHDR,
    IT_SAVE,    /* "Save as preset" */
    IT_OVERLAY, /* game patches */
    IT_BLUR,
    IT_SKIPINTRO,
    IT_WEATHER, /* "Dynamic weather" (HSgod's weather_fix, next launch) */
    IT_RES,     /* the game's launch render resolution: no row since 2026-12-04 (RENDER RESOLUTION, live) */
    IT_AUTO,    /* the auto-launcher arms the launches (native/auto, #124) */
    IT_XML,     /* -> the players' own XML patches */
    IT_OUTPUT,  /* upscaling: the output resolution (live, GAME TAA) */
    IT_RENDER,  /* upscaling: the render resolution, live */
    IT_UPSCALE, /* the main page: -> the upscaling page */
    IT_UPSCALER, /* upscaling: the upscaler the game uses (MD_UPS_*) */
    IT_ANTILAG,  /* tuning: Anti-Lag 2-style pre-input pacer (/data/viceFx/ps5-fg-antilag) */
    IT_F4JIT,    /* upscaling, F4 builds only: the sign of FSR4's jitter - both negated (default) / the game's / x / y
                  * (/data/viceFx/ps5-fg-fsr4-jit-game, -jit-x, -jit-y) */
    IT_F4EXP,    /* upscaling, F4 builds only (F4e; not on a page since v0.9): FSR4's exposure - SMOOTH (i6, default) /
                  * STEP with a history reset, as up to F4d / SMOOTH F7C / HOLD (/data/viceFx/ps5-fg-fsr4-exp-step, -exp-f7c,
                  * -exp-hold) */
    IT_F4TAA,    /* upscaling, F4 builds only (F4f, experimental): the game's TAA runs under FSR4 (default) / its
                  * dispatches are skipped on frames with FSR4's block (/data/viceFx/ps5-fg-fsr4-skip-taa; fsr4_f4.inc) */
    IT_F4LUP,    /* game patches, F4 builds only (F4g): the launch render (BALANCED / FAST / PERF 1116P) goes into the
                  * game's own 1440p post chain, so the game's TAA has an upscale step FSR4 can replace
                  * (/data/viceFx/ps5-fg-launch-upscale, next launch; native/one/patches.inc) */
    IT_F4FG,     /* the main page, F4 builds only (F4i), in the Generator row's place: MOTION frame generation x2 beside
                  * FSR4 (/data/viceFx/ps5-fg-f4-fg, next launch; fsr4/fsr4_f4.inc f4fg_build) */
    IT_F4K_CMP,  /* upscaling, F4 builds only (F4k): an action row - one shot per upscaler, the camera still
                  * (fsr4/fsr4_f4k.inc; /data/viceFx/ps5-fg-compare/) */
    IT_F4K_FG,   /* upscaling, F4 builds only (F4k): an action row - a real / generated / real set, Frame gen running */
    IT_F4R_KIT,  /* upscaling, F4 builds only (F4r): an action row - the render-switch test set (fsr4/fsr4_f4k.inc s8.85) */
    IT_TAAMODE,  /* game patches: PS5 Pro, PSSR at 35 % or the game's TAA (/data/viceFx/ps5-fg-patch-ps5-preset-taa, next launch) */
    IT_ULKEEP,   /* upscaling: the Upscaling picks kept across launches (/data/viceFx/ps5-fg-upscale-keep, upscale_live.inc) */
    IT_LODBIAS,  /* upscaling: the game's texture LOD bias (lod_bias.inc, /data/viceFx/ps5-fg-lodbias-auto) */
    IT_FOV,      /* game patches: Field of view (/data/viceFx/ps5-fg-patch-fov-70 .. -140, next launch; live while the view
                  * code is in: md_fov_live) */
    IT_WSTORY,   /* game patches: Story Mode Weather Fix (VI-Patch's Weather fix 3.3: the season follows the story
                  * chapter; /data/viceFx/ps5-fg-patch-weather-story, next launch; one weather patch at a time with
                  * IT_WEATHER) */
    IT_GFXTAB,   /* upscaling (F4z, from upstream V0.10 TEST 5V): the game's hidden Graphics page as the first tab of its
                  * Settings menu, Graphics Settings (/data/viceFx/ps5-fg-patch-gfxtab, gfxtab.inc, next launch) */
    IT_GAMEGFX,  /* upscaling (F4z2 part B): an action row -> the Game graphics page (page 5; md_build_gg_pages) */
    IT_FAN,      /* tuning (F5f): the custom fan threshold, AUTO / 70..50 C (/data/viceFx/ps5-fg-fan-<C>, fan_switch.h; the
                  * payload / auto-launcher writes it to the fan controller, sensors.inc) */
    IT_FGMULT,   /* main, F4 builds (F5g): the generated-frame count in UNLOCK FG 120HZ on the x3 / x4 layout, live -
                  * DYNAMIC (by the frame rate) / X2 (/data/viceFx/ps5-fg-f5-nodyn) / X3 (-f5-pin3) / X4 (-f5-pin4) */
    IT_LOOKWORLD, /* tuning (ViceTuner port V2): an action row -> the ORIGINAL GAME SETTINGS page (MD_LK, menu_lk.h) */
    IT_MENUKEY,   /* tuning (owner 12-13): the buttons that open the menu, menu_key.h's MK_* (/data/viceFx/ps5-fg-menukey-*,
                   * live); on Game patches in a build with LSFG while LSFG runs in HDR (md_build_pages) */
    IT_OVLPOS,    /* tuning (owner 12-16): where the stats bar sits - TOP (default) / BOTTOM / AUTO (bottom while OnionHEN
                   * Mod's bar is set to the top), live (/data/viceFx/ps5-fg-statbar-bottom, -statbar-auto; menu.inc
                   * menu_bar_kind); CORNER is shown only (/data/viceFx/ps5-fg-statbar-old set by hand). On Game patches,
                   * under Overlay, when Tuning has no room (md_build_pages) */
    IT_ORIGGAME,  /* upscaling (DESIGN-GAMEBLOOM-1219 commit 3): an action row -> ORIGINAL GAME SETTINGS (MD_LK), in the
                   * place of IT_GAMEGFX; Game graphics is back there instead with /data/viceFx/ps5-fg-menu-gamegfx */
    IT_LANG,      /* main, the last row: the menu's language, ENGLISH / CHINESE (/data/viceFx/ps5-fg-lang-zh, live; menu_lang.h) */
    IT_COUNT
};
/* IT_OVLPOS's values (the last one shown only) */
enum
{
    OVLPOS_TOP,
    OVLPOS_BOTTOM,
    OVLPOS_AUTO,
    OVLPOS_CORNER
};
/* the rows' values (a row's last name, past the ones a press steps through, is shown only: switches set by hand that
 * no value stands for - the menu leaves those switches alone until the row is changed) */
enum
{
    MODE_40_120,
    MODE_60_120,
    MODE_30_60,
    MODE_UNLOCKED,
    MODE_OFF,
    MODE_OTHER
};
enum
{
    GEN_MOTION,
    GEN_LSFG,
    GEN_FSR3
};
#define MD_GEN_RUN_PICK (-2) /* F4W S2: md_state.gen_run not given - the row's pick runs (no one-generator rule) */
/* F4s step 4: FSR3's state this session, for the F4 builds' Generator row (fsr4/fsr4_f4s.inc f4s_menu_state) */
enum
{
    F4S_MS_NONE,   /* the row is not FSR3 */
    F4S_MS_WAIT,   /* FSR3 picked: built in a moment (once a session) */
    F4S_MS_WAIT4K, /* FSR3 picked at Output 4K: no room in the kernel to build it */
    F4S_MS_LIVE,   /* FSR3 runs */
    F4S_MS_FAILED, /* the build failed this session */
    F4S_MS_OFF,    /* not this session: /data/viceFx/ps5-fg-f4s-off, the last build did not finish, no diet store */
    F4S_MS_COUNT
};
/* F4t (fsr4/fsr4_f4t.inc, G6_FSR4_LSFG=1): LSFG's state for the Generator row - F4S_MS_*, then two of its own */
enum
{
    MD_F4T_MS_4K = F4S_MS_COUNT, /* LSFG picked at Output 4K with /data/viceFx/ps5-fg-f4t-no4k: MOTION there */
    MD_F4T_MS_SDR,               /* 10-bit buffers and no usable 10-bit views: MOTION in HDR */
    MD_F4T_MS_COUNT
};
enum
{
    HUD_DETECT,
    HUD_ALWAYS,
    HUD_SOFT,
    HUD_OTHER
};
enum
{
    UIM_ON,
    UIM_OFF,
    UIM_SHOW
};
enum
{
    SCENE_REAL,
    SCENE_BLEND,
    SCENE_MIXED
};
enum
{
    GUARD_ON,
    GUARD_OFF
};
enum
{
    BLUR_ON,
    BLUR_OFF
};
enum
{
    OVL_OFF,
    OVL_STATS, /* bit 0: the stats overlay (at once) */
    OVL_GAME,  /* bit 1: the game's own FPS counter (next launch) */
    OVL_BOTH
};
enum
{
    OUT_1440,
    OUT_4K
};
/* the Upscaler row: the upscalers it can show. The first MD_UPS_PICK are the ones a press steps through (each with its
 * switches in menu.inc); the rest are shown only, when the game runs them. A new upscaler: its entry before UPS_PSSR,
 * MD_UPS_PICK + 1, and its switch in menu.inc. */
enum
{
    UPS_OFF,  /* the game's upscaler as shipped: no hook in it (the default) */
    UPS_TAA,  /* the game's own TAA upscaler, with the live render resolution (/data/viceFx/ps5-fg-upscaler-taa) */
    UPS_FSR4, /* FSR4 fork, F4: GAME TAA's machinery + the student chain over its output (/data/viceFx/ps5-fg-upscaler-fsr4,
               * fsr4/fsr4_f4.inc); a press reaches it only in a G6_FSR4_F4 build */
    UPS_FSR4FULL, /* F4c: the same with the teacher chain, FSR4-Lite FP16 (/data/viceFx/ps5-fg-upscaler-fsr4full) */
    UPS_QSSR, /* the base PS5's own library, the player's copy, in place of the game's TAA (/data/viceFx/ps5-fg-upscaler-qssr,
               * qssr.inc); a G6_FSR4_F4 build only */
    UPS_PSSR, /* PSSR, kept on a PS5 Pro (/data/viceFx/ps5-fg-keep-pssr): shown only */
    UPS_COUNT
};
#ifndef G6_FSR4_F4
#define G6_FSR4_F4 0 /* PC menu_preview.cpp, and every build but the F4 one */
#endif
#ifndef G6_FSR4_LSFG
#define G6_FSR4_LSFG 0 /* F4t: LSFG beside FSR4 - the owner's console only (setup.sh) */
#endif
#define MD_UPS_PICK (G6_FSR4_F4 ? 5 : 2)
/* the names shown (2026-12-05, the owner's): FSR4-SOLIZ is the student, FSR4 the teacher (2026-12-04: FSR4-SOLIZ
 * LITE / FSR 4.1.2; up to F4h they read FSR4 / FSR4 FULL). Display only: the switches (upscaler-fsr4,
 * upscaler-fsr4full), the status file's ups= values and the logs' chain names (S3_*, P5h_*) and wording are unchanged */
static const char *const MD_UPS_NAMES[UPS_COUNT] = {"OFF", "GAME TAA", "FSR4-SOLIZ", "FSR4", "QSSR", "PSSR"};
static const char *const MD_UPS_HELP[UPS_COUNT] = {
    "The game’s upscaler as shipped, nothing changed in it.\nEach launch starts here unless Keep after restart is ON.",
    "The game’s own TAA upscales from the render resolution\nbelow, until the game closes. OFF: native at once.",
    "FSR4-SOLIZ (the small network) over GAME TAA, for\nthe size pairs it has. Any other: GAME TAA shows.",
    "FSR4 (the full network, FP16): more GPU time. Same\npairs as FSR4-SOLIZ. Any other: GAME TAA shows.",
    "QSSR in place of GAME TAA (base PS5). Needs your own\nlibScePsmlMfsr2b.prx in /data/viceFx/qssr.",
    "PSSR, kept on this PS5 Pro (/data/viceFx/ps5-fg-keep-pssr).\nShown only: it cannot be changed here."};
/* a Pro's Upscaler row (IT_TAAMODE shown as "Upscaler"): PSSR 35% or GAME TAA, changed at the next launch */
static const char *const MD_UPS_PRO_NEXT_HELP[2] = {
    "PSSR 35% at the next launch: restart the game to apply.\nGAME TAA runs until then.",
    "GAME TAA at the next launch: restart the game to apply.\nPSSR 35% runs until then."};
/* the Render resolution row while a Pro runs PSSR */
static const char *const MD_RENDER_PSSR_PRO_HELP =
    "PSSR 35% renders at its own 1344x756. Pick GAME TAA\nabove (next launch) to change the render resolution.";
/* OFF picked while a lower render runs and the game's reset did not take the launch render back */
static const char *const MD_UPS_STUCK_HELP =
    "OFF at the next launch: the render could not go back\nwhile the game runs. Restart the game to apply.";
static const char *const MD_RENDER_OFF_HELP =
    "Upscaler OFF: the game renders as it launched. Pick\nGAME TAA above to change the render resolution.";
/* 0 main, 1 tuning, 2 game patches, 3 your XML patches, 4 upscaling; F4z2 part B: 5 Game graphics, 6 Shadows,
 * 7 Lighting, 8 Draw distance, 9 Effects and water (MD_GG, md_build_gg_pages); F4z3: 10 Textures, 11 Post and more
 * (the full list: reached only with /data/viceFx/ps5-fg-patch-gamegfx-full); ORIGINAL GAME SETTINGS: MD_LK (12); the Trainer: MD_TR (13)
 * and, round 2 (THIET-KE-TRAINER2.md 3.1), its four pages PLAYER, WEAPONS, VEHICLE, WORLD (14..17), opened from its
 * first four rows; the VI-Patch page: 18 its hub, 19 a group, the built-in entries or the new ones (MD_VP / MD_VPG,
 * md_vp_build; reached from page 3's first row) */
#define MD_LK 12  /* ORIGINAL GAME SETTINGS, was LOOK & WORLD (menu_lk.h, ViceTuner port): Tuning's last row */
#define MD_TR 13  /* the Trainer (menu_tr.h): Triangle from any page of the open menu but its own four */
#define MD_TRP 14 /* PLAYER  (menu_tr.h) */
#define MD_TRW 15 /* WEAPONS */
#define MD_TRV 16 /* VEHICLE */
#define MD_TRO 17 /* WORLD   */
#define MD_TR_IS_SUB(p) ((p) >= MD_TRP && (p) <= MD_TRO)
#define MD_VP 18  /* the VI-Patch page's hub */
#define MD_VPG 19 /* a group of it, its built-in entries or its new ones */
/* all39d (owner 12-20): the Upscaling page's Graphics menu row (IT_GFXTAB) is hidden with the tab itself until it is
 * shown to work (gfxtab.inc GT_SHOWN) */
#ifndef MD_GFXTAB_ROW
#define MD_GFXTAB_ROW 0
#endif
/* seriess-rt: Game graphics beside Original game on the Upscaling page (0: the DESIGN-GAMEBLOOM-1219 one-row choice) */
#ifndef MD_GAMEGFX_BESIDE
#define MD_GAMEGFX_BESIDE 1
#endif
#define MD_PAGES 25 /* + 20: WINDYLIGHTING (wf_menu.h MD_WF; Square from any page), 22: ADVANCED · FILM (MD_WA), 21:
                     * ADVANCED · LENS (MD_WL), 23: ADVANCED · EXTRA (MD_WX, LENSFX) and 24: ADVANCED · CARS (MD_WC,
                     * car gloss), Square round them */
#define MD_MAX_ITEMS 10 /* rows on a page, at most (F4r: the upscaling page's ninth, 72 px a row; the merge of v0.9: the game patches page's tenth in F4 builds, 64 px a row) */
#define MD_MAX_VALS 16
/* V1 (THIET-KE-VICETUNER-PORT.md 3.1): the Field of view row's values as percents, one switch each
 * (/data/viceFx/ps5-fg-patch-fov-<pct>, native/one/patches.inc); PCTAB P9 (THIET-KE-PCTAB-1217.md 1.3): the PC's eight, 100 %
 * in OFF's place - no switch, the view as shipped (MD_FOV_GAME). The view code (VI-Patch's view cave, our make_xml.py fov())
 * reads its percent from a live word in the game's data (VI-Patch's payload writes it; 0 without it), else from the
 * launch word the entry applied at launch wrote, else 100. So once the code is in, the row changes the view at once by
 * the live word; with no code in (launch word 0) a pick waits for the next launch. Game code is execute-only inside
 * the game, so the launch word (in the read-only segment's padding) is the one way to tell the code went in. */
#define MD_FOV_NVALS 8
#define MD_FOV_VA_LIVE 0xe7c7f80u   /* the live word (bss, the writable tail the layout keeps free) */
#define MD_FOV_VA_LAUNCH 0x9ec9f08u /* the launch word (XML 0x0a2c9f08) */
static const int MD_FOV_PCT[MD_FOV_NVALS] = {70, 80, 90, 100, 110, 120, 130, 140};
#define MD_FOV_GAME 3 /* 100 %: the game's own view (no switch file; was OFF, index 0, before P9) */
/* a pick with a switch file and view code: not 100 % (nor out of range) */
static inline bool md_fov_on(int pick)
{
    return pick >= 0 && pick < MD_FOV_NVALS && MD_FOV_PCT[pick] != 100;
}
/* the switches -> the pick (menu.inc menu_read_values): none = 100 %; more than one set by hand shows the widest, as
 * before. on(pct): /data/viceFx/ps5-fg-patch-fov-<pct> is there */
template <class F> static inline int md_fov_from_switches(F on)
{
    for (int k = MD_FOV_NVALS - 1; k >= 0; k--)
        if (md_fov_on(k) && on(MD_FOV_PCT[k]))
            return k;
    return MD_FOV_GAME;
}
/* a launch word written by a view-code entry: ours (70..140; 100 is fov-100, the lens's own view's, every angle as
 * shipped - native/one/patches.inc gp_fov100_wanted) or VI-Patch's own in the same range */
static inline bool md_fov_code_in(uint32_t launch_word)
{
    return launch_word >= 70u && launch_word <= 140u;
}
/* the row's pick -> the live word: true (and *word) when it is to be written - the view code went in at launch; 100 %
 * writes 100, the view as shipped (the code multiplies by percent / 100) */
static inline bool md_fov_live(int pick, uint32_t launch_word, uint32_t *word)
{
    if (!md_fov_code_in(launch_word))
        return false;
    *word = pick >= 0 && pick < MD_FOV_NVALS ? (uint32_t)MD_FOV_PCT[pick] : 100u;
    return true;
}
struct md_item
{
    const char *icon, *label;
    int nvals;                     /* the values a press steps through; 0: an action row */
    const char *vals[MD_MAX_VALS]; /* vals[nvals], when set: shown only (see above) */
    const char *help;              /* one or two lines ('\n') */
    bool info = false;             /* an action row that only tells something: no chevron */
    bool greyed = false;           /* shown, not changeable now (help says why) */
};
static const char *const MD_GEN_NAMES[3] = {"MOTION", "LSFG", "FSR3"};
static const md_item MD_IT[IT_COUNT] = {
    {"★", "Preset", 0, {}, ""}, /* values and help from md_state: the built-in presets and the players' own */
#if G6_FSR4_F4 /* F4d: no generated frames in FSR4 builds - the same modes and switches, named for the real frames */
    {"⚡", "Mode", 5, {"40 LOCK 120HZ", "UNLOCK 120HZ", "30 LOCK", "UNLOCK 60HZ", "OFF (30)", "OTHER"}, ""},
#else
    {"⚡", "Mode", 5, {"40→120", "60→120", "30→60", "UNLOCKED", "OFF", "OTHER"}, ""}, /* help: MD_MODE_HELP */
#endif
    {"✦", "Generator", G6_FSR3 ? 3 : 2, {"MOTION", "LSFG", "FSR3"}, ""},  /* help: MD_GEN_HELP */
    {"◈", "Sharpness", 4, {"OFF", "LOW", "MED", "HIGH"},
     "FidelityFX RCAS sharpening on real & generated frames.\nSkips HUD elements. Applies at once (SDR + HDR)."},
    {"☀", "Color & contrast", 4, {"OFF", "SUBTLE", "VIVID", "CINEMA"},
     "Vibrance & highlight-safe contrast in the RCAS pass.\nApplies at once (SDR + HDR; free when RCAS is on)."},
    {"☰", "Tuning", 0, {}, "The HUD, Anti-Lag, the menu button, scene changes,\ncharacter guard, LSFG settings, your own presets."},
    {"⚙", "Game patches", 0, {}, "Overlay, blur, intro, weather, view, auto-launch and\nyour own XML patches: no PS Patch System needed."},
    {"▣", "HUD", 3, {"DETECT", "ALWAYS", "SOFT", "OTHER"}, ""}, /* help: MD_HUD_HELP */
    {"▦", "UI masks", 3, {"ON", "OFF", "SHOW"},
     "ON: the game’s own UI layer keeps all HUD and subtitles\nsharp. OFF: the HUD setting above. SHOW tints it."},
    {"✂", "Scene changes", 2, {"REAL", "BLEND", "MIXED"},
     "Menus, pauses and camera cuts: REAL shows the real\nframe, BLEND generates frames across them anyway."},
    {"◉", "Character guard", 2, {"ON", "OFF"},
     "The player from the real frame inside their outline:\nno ghosting around them. MOTION (SDR) and LSFG."},
    {"≋", "LSFG flow scale", 4, {"AUTO", "50%", "75%", "100%"},
     "LSFG’s optical-flow resolution: lower is faster.\nApplies at the next launch."},
    {"☀", "LSFG in HDR", 2, {"OFF", "ON"}, "Lets LSFG run with HDR output.\nExperimental: tested on a base PS5 only."},
    {"✚", "Save as preset", 0, {}, ""}, /* help from md_state */
    {"▤", "Overlay", 4, {"OFF", "STATS", "GAME FPS", "BOTH"},
     "STATS: fps, temperatures, clocks, fan, APU watts (at once).\nGAME FPS: the game’s own counter (next launch)."},
    {"≈", "Motion blur", 2, {"ON", "OFF"}, "OFF (default): no blur smearing the generated frames.\nApplies at the next launch."},
    {"⇥", "Skip intro logos", 2, {"OFF", "ON"},
     "Skips the logo movie at startup (ZiZc3’s patch).\nApplies at the next launch."},
    {"☀", "Dynamic weather", 2, {"OFF", "ON"},
     "Rain, clouds & storms instead of always sunny.\nHSgod’s fix (experimental). At the next launch."},
#if G6_FSR4_F4 /* F4g: two more, render only - the output stays the game's 1440p (patches.inc, launch upscale).
                * The first four keep their places: the switches in /data are theirs */
    {"▦", "Launch resolution", 6,
     {"QUALITY 1440P", "BALANCED 1260P", "FAST 1188P", "PERF 1116P", "PERF 1080P", "PERF 720P"},
     "The game’s launch render: lower is faster. PERF 1080P /\n720P keep a 1440p output. At the next launch."},
#else
    {"▦", "Launch res.", 4, {"QUALITY 1440P", "BALANCED 1260P", "FAST 1188P", "PERF 1116P"},
     "The game’s launch render resolution, upscaled to 4K:\nlower is faster (GPU headroom). At the next launch."},
#endif
    {"⚡", "Auto-launch", 2, {"ON", "OFF"},
     "With the auto-launcher ELF. OFF: launches run without\nframe generation until it is started again."},
    /* the VI-Patch page (THIET-KE-VIPATCH-MENU.md 1.1): its way in is this row's page */
    {"◈", "VI-Patch & XML patches", 0, {},
     "VI-Patch's file and your own patches in the PS Patch\nSystem's XML format. Applied at the next launch."},
    {"▦", "Output", 2, {"1440P", "4K"}, ""}, /* help: MD_OUT_HELP */
    {"◷", "Render resolution", 3, {"1440P", "1080P", "720P"}, /* from the launch render down (md_page_set) */
     "Below the output, the game’s TAA upscales: more fps, a\nsofter picture. Applies at once (a short hitch)."},
    {"▦", "Upscaling", 0, {}, "The game’s upscaler, its output (1440p / 4K) and the\nresolution it renders at."},
    {"✦", "Upscaler", MD_UPS_PICK, {}, ""}, /* values and help: MD_UPS_NAMES / MD_UPS_HELP (md_page_set) */
    {"⚡", "Anti-Lag", 2, {"OFF", "ON"},
     "Paces controller input just before GPU/frame deadlines\n(-11 to -20 ms latency, no FPS drop). Applies at once."},
    {"≋", "FSR4 jitter", 4, {"BOTH FLIPPED", "GAME", "X FLIPPED", "Y FLIPPED"},
     "Test: the jitter’s sign given to both FSR4 upscalers.\nBOTH FLIPPED is the default. GAME: the game’s. At once."},
    {"☀", "FSR4 exposure", 4, {"SMOOTH", "STEP", "F7C", "HOLD"},
     "SMOOTH: follows the scene, held when steady. STEP: resets\nat each stop. F7C: as up to F7c. HOLD: test. At once."},
    {"⚡", "Game TAA under FSR4", 2, {"RUN", "SKIP"},
     "Test. SKIP: the game’s TAA is not computed under FSR4.\nAlpha stays old; TAA ghosts briefly after. At once."},
    {"▦", "Launch upscale", 2, {"OFF", "TO 1440P"},
     "TO 1440P: 1260P / 1188P / 1116P render into a 1440p\noutput, so FSR4 can run. At the next launch."},
    /* F4i; F5: ON X3; F5d: ON X4; help: MD_F4FG_HELP / MD_F5_X3_HELP / MD_F5_X4_HELP (md_page_set) */
    {"✦", "Frame gen", 4, {"OFF", "ON", "ON X3", "ON X4"}, ""},
    {"◉", "Capture comparison", 0, {}, /* F4k; help: the last run's result once there is one (md_page_set) */
     "Stand still. Shoots each upscaler in turn (~30 s),\nthen restores your pick. Files: /data/viceFx/ps5-fg-compare."},
    {"◉", "Capture frame gen set", 0, {},
     "Keep moving: after 3 s saves real, generated, real.\nNeeds Frame gen ON this session."},
    {"◉", "Capture render-switch test", 0, {}, /* F4r; help: the last run's result once there is one (md_page_set) */
     "Stand still ~3 min: switches Render and resets the game,\nthen restores your pick. Files: /data/viceFx/ps5-fg-compare."},
    {"✦", "Pro mode", 2, {"PSSR 35%", "GAME TAA"}, /* a Pro's Upscaler row (md_build_pages) */
     "PSSR 35%: sharpest; small dots can flicker on foliage\nagainst bright sky. GAME TAA: none, softer. Next launch."},
    {"↻", "Keep after restart", 2, {"OFF", "ON"},
     "ON: these picks come back each launch (one short hitch\nonce loaded)."},
    {"◈", "Texture detail", 2, {"OFF", "AUTO"},
     "The game’s own texture LOD bias. AUTO: textures as\nsharp as the render size allows. Applies at once."},
    /* V1 (THIET-KE-VICETUNER-PORT.md 3.1): 70 / 80 / 90 % beside the four wider ones; live while the view code is in
     * (menu.inc fov_live, md_fov_live below) */
    {"◉", "Field of view", MD_FOV_NVALS, {"70 %", "80 %", "90 %", "100 %", "110 %", "120 %", "130 %", "140 %"},
     "Third-person view, narrower or wider; 100 %: the game\u2019s.\nAt once while the view code is in; from 100 %: next launch."},
    {"☀", "Story Mode Weather Fix", 2, {"OFF", "ON"},
     "The season follows the story chapter, not winter all\ngame (VI-Patch’s fix). Next launch; Dynamic weather off."},
    {"☰", "Graphics menu", 2, {"OFF", "ON"},
     "The game’s hidden Graphics page as the first tab of its\nSettings menu. Experimental. Applies next launch."},
    {"▦", "Game graphics", 0, {}, /* F4z2 part B: help from md_build_gg_pages (the page's state) */
     "The game’s own graphics settings, each one lower than\nits own value if you like (kittygasm’s keys). Next launch."},
    /* F5f: values k_fan_names (fan_switch.h); AUTO writes nothing unless a threshold was held */
    {"≋", "Fan", FAN_NVALS, {"AUTO", "70°C", "65°C", "60°C", "55°C", "50°C"},
     "Lower: the fan spins up earlier - cooler and louder.\nAUTO: the console’s own, 77 C. Held by launcher/payload."},
    /* F5g: live; X3 / X4 need the x3 / x4 layout (Frame gen ON X3 / ON X4) - without it X4 is x3, and both are x2.
     * F6f: picking X3 / X4 with Frame gen ON (Generator FSR3) raises Frame gen to ON X3 / ON X4 (menu.inc) */
    {"✦", "Multiplier", 4, {"DYNAMIC (BETA)", "X2", "X3", "X4"},
     "UNLOCK FG 120HZ, FSR3. DYNAMIC (beta): by frame rate.\nX3: 40 real fps, X4: 30. X2 / X3 / X4: its layout next launch."},
    /* ViceTuner port V2 (THIET-KE-VICETUNER-PORT.md 3.2) */
    /* DESIGN-GAMEBLOOM-1219 D1: -> ORIGINAL GAME SETTINGS, both builds (an FSR4 build's Look is on WINDYLIGHTING) */
    {"◈", "Original game", 0, {}, "The game's own colour, bloom, grain and lens, and the\ntwo quality locks. From ViceTuner by HSgod."},
    {"◉", "Menu button", MK_COUNT, MK_PILLS, ""}, /* help: MK_HELP (menu_key.h, md_page_set) */
    /* owner 12-16: the stats bar went to the bottom because OnionHEN Mod's config.ini says its bar is on at the top,
     * while OnionHEN Mod was not running - the file says the setting, not that the bar shows. TOP is the default now */
    {"▤", "Overlay position", 3, {"TOP", "BOTTOM", "AUTO", "CORNER"},
     "Where the STATS bar sits (Overlay row). At once. AUTO:\nthe bottom while OnionHEN Mod’s bar is set to the top."},
    {"◈", "Original game", 0, {}, "The game's own colour, bloom, grain and lens, and the\ntwo quality locks. From ViceTuner by HSgod."},
    {"◈", "Language", 2, {"ENGLISH", "CHINESE"}, MD_LANG_HELP[0]},
};
static_assert(FAN_NVALS == 6, "the Fan row's values are k_fan_names");
/* the Render resolution row's values, the highest first: the row starts at the one the game launched with */
static const char *const MD_RENDER_VALS[3] = {"1440P", "1080P", "720P"};
/* the help of the rows whose values differ most: one a value */
#if G6_FSR4_F4 /* F4d: what each mode does with frame generation off (loop_label_inline.inc: gens forced 0) */
static const char *const MD_MODE_HELP[6] = {
    "FSR4 build: no generated frames. 40 real fps; the output\ngoes to 120 Hz at once where the screen offers it.",
    "FSR4 build: no generated frames. No cap, up to 120 fps:\nthe output goes to 120 Hz at once where offered.",
    "FSR4 build: no generated frames. 30 real fps. At once\non a 120 Hz output; else at the next launch.",
    "FSR4 build: no generated frames. No 30 fps cap, at once:\nup to the output’s rate. FPS: Overlay → GAME FPS.",
    "FSR4 build: no generated frames. The game’s own 30 fps.\nThe frame rate: at the next launch.",
    "Your /data switches make a mix no mode stands for.\nLeft / right picks a mode."};
#else
static const char *const MD_MODE_HELP[6] = {
    "40 real fps, 2 generated after each: 120 Hz output.\nA 120 Hz screen. Applies at once.",
    "60 real fps, 1 generated after each: 120 Hz output. A\n120 Hz screen; dips in busy places. Applies at once.",
    "30 real fps, 1 generated after each: 60 on screen.\nAt once on a 120 Hz output; else at the next launch.",
    "No 30 fps cap and no frame generation: real frames\nonly, as fast as the game runs. Applies at once.",
    "No frame generation: the game’s own 30 fps, real\nframes only. The frame rate: at the next launch.",
    "Your /data switches make a mix no mode stands for.\nLeft / right picks a mode."};
#endif
#if G6_FSR4_F4
/* F4l: the Sharpness row in FSR4 builds drives FSR4's own RCAS, the chain's last dispatch (fsr4_f4.inc); the display
 * RCAS (post_rcas.inc) is not built there. Greyed while the upscaler is not FSR4 (md_state.rcas_f4, menu.inc) */
static const char *const MD_RCAS_F4_HELP =
    "FSR4’s own RCAS, as in AMD’s SDK: sharpens the upscaled\npicture before the game’s post and tonemap. At once.";
static const char *const MD_RCAS_F4_OFF_HELP =
    "Sharpens the FSR4 chains’ output only: pick FSR4-SOLIZ\nor FSR4 (Upscaling). GAME TAA is not sharpened here.";
#endif
/* F4i: the Frame gen row's help - [its value][MOTION runs beside FSR4 this session] - and, while it runs, the Mode
 * row's names and help (one generated frame a real frame; none in 40 -> 120: two do not fit beside FSR4) */
/* F6g (owner 12-12): the row reads OFF / ON - its value keeps the layout (1 ON, 2 ON X3, 3 ON X4: the switches, the
 * help below; the Multiplier row raises it for FSR3, menu.inc) and every ON value shows what runs now: [f4fg_mult];
 * 5: MOTION / FSR3 refuse the render (above what pass 0 takes down - 2560x1440 beside FSR4 - or any render above
 * 1080P with /data/viceFx/ps5-fg-nodown; mvfg.inc fg_render_size, fg_down.h): no generated frames */
static const char *const MD_F4FG_ON_NAMES[6] = {"ON", "ON", "ON X2", "ON X3", "ON X4", "ON: NEEDS 1080P"};
/* a press: OFF from any ON; from OFF, ON at the layout it had (last_on 1..3), else 1 */
static inline int md_f4fg_press(int cur, int last_on)
{
    return cur >= 1 ? 0 : last_on >= 1 && last_on <= 3 ? last_on : 1;
}
/* the layout the Multiplier row asks for (menu.inc menu_write_switches, the next launch): with Frame gen ON (f4fg 1..3)
 * and Generator FSR3 (issue 29: or LSFG) - X4 (mult 3) ON X4; X3 (2) at least ON X3 (ON X4 can run x3); F6g: X2 (1) plain ON (the x2
 * layout: Output 4K's pairs back) unless Mode 40->120, which runs on the x3 layout; DYNAMIC (0) leaves it. MOTION
 * (the row greyed at X2) and OFF leave it too */
static inline int md_f4fg_layout(int f4fg, bool mult_gen, int mult, bool mode_40_120)
{
    if (f4fg < 1 || f4fg > 3 || !mult_gen)
        return f4fg;
    if (mult == 3)
        return 3;
    if (mult == 2)
        return f4fg < 2 ? 2 : f4fg;
    if (mult == 1 && !mode_40_120)
        return 1;
    return f4fg;
}
static const char *const MD_F4FG_HELP[2][2] = {
    {"Frame generation beside FSR4 (the Generator row picks\nMOTION, FSR3 or LSFG). ON: at the next launch.",
     "OFF at the next launch: no MOTION, FSR3 or LSFG, real\nframes only. It runs this session until the game closes."},
    {"ON at the next launch, at any render up to 1440P.\nIf it cannot fit beside FSR4, the log says why.",
     "MOTION beside FSR4: one generated frame after each\nreal one (Mode 30→60 or UNLOCK FG). OFF: next launch."}};
/* the row at ON: NEEDS 1080P (MD_F4FG_ON_NAMES[5]) - [0] the Render row can switch, [1] it is greyed (Upscaler OFF),
 * [2] no Render row this launch */
static const char *const MD_F4FG_SIZE_HELP[3] = {
    "No generated frames: the render is above 1080P.\nUpscaling: set Render resolution to 1080P or 720P.",
    "No generated frames: the render is above 1080P.\nUpscaling: pick GAME TAA or FSR4, then Render 1080P.",
    "No generated frames: the render is above 1080P.\nLaunch resolution: PERF 1080P or PERF 720P, next launch."};
/* F4j: slot 1 (MODE_60_120) is UNLOCK FG 120HZ - no cap, 1 generated after each real frame, its phase following the
 * real frame rate (loop_label_inline.inc f4j_sample, mvfg.inc pc.t0) */
static const char *const MD_MODE_FG_NAMES[6] = {"40 LOCK, NO FG", "UNLOCK FG 120HZ", "30→60", "UNLOCK 60HZ", "OFF (30)",
                                                "OTHER"};
static const char *const MD_MODE_FG_HELP[6] = {
    "No generated frames: 40→120 needs Frame gen ON with\nGenerator FSR3 or LSFG. Or pick Mode UNLOCK FG 120HZ.",
    "No cap, up to 60 real fps, 1 generated after each.\nThe generated frame is timed to the real frame rate.",
    "30 real fps, 1 generated after each: 60 on screen.\nThe pair for FSR4. Applies at once.",
    "No generated frames at a 60 Hz output. With Frame gen:\nMode UNLOCK FG 120HZ. No 30 fps cap, at once.",
    "No generated frames. The game’s own 30 fps.\nThe frame rate: at the next launch.",
    "Your /data switches make a mix no mode stands for.\nLeft / right picks a mode."};
/* F5 (THIET-KE-F5-X3-FSR3.md S6): the Frame gen row at ON X3 (/data/viceFx/ps5-fg-f4-x3, next launch) - [the x3 layout runs
 * this session] - and, while it runs, the Mode row's first slot: upstream's 40→120 (40 real + 2 generated), by FSR3.
 * Without x3 the slot says what it does (owner 12-23: "40 LOCK 120HZ" and a banner to wait for frames that never came
 * misled): FSR3 or LSFG picked - 40→120: RESTART, for the launch in that Mode takes the x3 layout itself (f5_pick.h
 * f5_mode_asks_x3); Output 4K picked, no room for x3 at this launch, or MOTION - 40 LOCK, NO FG: the lock at 40, no
 * generated frames */
static const char *const MD_F5_MODE_NEXT_NAME = "40→120: RESTART";
static const char *const MD_F5_MODE_NEXT_HELP[3] = {
    "At the next launch: 40 real fps, 2 generated after each\n(x3). Until then 40 real fps, none generated.",
    "No generated frames: Output 4K is x2 only. For 40→120\npick Output 1440P and restart; or UNLOCK FG 120HZ.",
    "No generated frames: x3 did not fit in memory this\nlaunch. Pick Mode UNLOCK FG 120HZ, or try a restart."};
/* what the slot says there: 0 MOTION (or Frame gen OFF), 1 x3 at the next launch, 2 Output 4K keeps it out, 3 it did not
 * fit at this launch. two_gens: the Generator row's pick has two generated frames (FSR3, LSFG) */
static inline int md_mode40_next(bool fg_on, bool two_gens, bool out_4k, bool x3_short)
{
    return !fg_on || !two_gens ? 0 : out_4k ? 2 : x3_short ? 3 : 1;
}
/* the banner at a session's start: 0 none, 1 FRAME GEN STARTING / PLEASE WAIT, 2 this Mode has no generated frames.
 * fg_on: Frame gen is ON at launch; x3: two frames a real one - 1 yes, 0 no, -1 not known yet (Frame gen not built) */
static inline int md_start_note(bool fg_on, int mode, int x3)
{
    if (!fg_on || mode == MODE_UNLOCKED || mode == MODE_OFF)
        return 0;
    return mode == MODE_40_120 && x3 == 0 ? 2 : 1;
}
static const char *const MD_NOTE_NOFG[2] = {"NO FRAME GEN IN THIS MODE", "PICK UNLOCK FG 120HZ"};
static const char *const MD_F5_X3_HELP[2] = {
    "x3 at the next launch: UNLOCK 120HZ picks x2 or x3 by the\nframe rate (FSR3, LSFG), 40→120 is x3. Output is 1440P.",
    "x3 runs: UNLOCK 120HZ picks x2 or x3 by the frame rate,\n40→120 is x3. Output stays 1440P."};
static const char *const MD_F5_MODE_NAME = "40→120";
static const char *const MD_F5_MODE_HELP =
    "40 real fps, 2 generated after each (FSR3, LSFG): 120 Hz\noutput. With MOTION: 40 real fps, none generated.";
/* F5d (THIET-KE-F5D-X4.md S7): the Frame gen row at ON X4 (/data/viceFx/ps5-fg-f4-x4, next launch; it clears ON X3's switch
 * and ON X3 clears it) - [0] at the next launch; [1] the x4 layout runs this session; [2] ON X4 was there at this
 * launch and did not fit in memory (x3, else x2 runs: the FSR4 log's "F5: x4 asked" line says how much was missing);
 * [3] Output 4K runs now - x2 only there (the owner's rule, 12-11): ON X4 holds Output at 1440P from the next launch.
 * While x4 runs, the Mode row's UNLOCK slot: x2, x3 or x4 by the frame rate (f5_dyn_step with n_max 4, FSR3); its
 * 40→120 slot stays x3 */
static const char *const MD_F5_X4_HELP[4] = {
    "x4 at the next launch: UNLOCK 120HZ picks x2, x3 or\nx4 by the frame rate (FSR3, LSFG). Output stays 1440P.",
    "x4 runs: UNLOCK 120HZ picks x2, x3 or x4 by the frame\nrate, 40→120 is x3. Output stays 1440P.",
    "x4 did not fit in memory this launch: x3 or x2 runs\n(the FSR4 log says why). It tries again next launch.",
    "Output 4K is x2 only. ON X4 holds Output at 1440P\nfrom the next launch: then x2, x3 or x4 (UNLOCK 120HZ)."};
static const char *const MD_F5_X4_UNLOCK_HELP =
    "x2, x3 or x4 by the frame rate (FSR3, LSFG): 60, 40\nor 30 real fps + 1, 2 or 3; 30 + 1 if x4 is late.";
static const char *const MD_GEN_HELP[3] = {
    "The game’s own motion vectors: the sharpest picture.\nThe character guard (Tuning) keeps the player clean.",
    "Lossless Scaling’s frame generation: the cleanest HUD\nand menus. Its flow scale (Tuning) sets its cost.",
    "AMD FidelityFX FSR 3.1 frame generation: sharp, and\nnative in HDR."};
#if G6_FSR4_F4
/* F4s step 4: the Generator row in FSR4 builds - MOTION / FSR3 beside FSR4 (no LSFG there yet), live. [F4S_MS_*] for
 * FSR3 picked; MOTION's own; LSFG set by hand; Frame gen not running (greyed) */
static const char *const MD_GEN_F4_FSR3_HELP[F4S_MS_COUNT] = {
    "AMD FidelityFX FSR 3.1: optical flow + interpolation,\nthe lighter generator beside FSR4. Live.",
    "FSR3 starts in a moment: built once a session, Frame\ngen pauses ~2 s for it. MOTION until then.",
    "FSR3: pick it at Output 1440P once, or restart (no\nroom to build it at 4K). MOTION until then.",
    "AMD FidelityFX FSR 3.1: optical flow + interpolation,\nthe lighter generator beside FSR4. Live.",
    "FSR3 could not start this session (the FSR4 log says\nwhy). MOTION runs; it tries at the next launch.",
    "FSR3 is off this session (/data/viceFx/ps5-fg-f4s-off, or\nits last build did not finish). MOTION runs."};
static const char *const MD_GEN_F4_MOTION_HELP =
    "MOTION: the game’s motion vectors. FSR3: AMD FSR 3.1\noptical flow + interpolation, lighter. Live.";
static const char *const MD_GEN_F4_LSFG_HELP =
    "LSFG is not in the FSR4 build: MOTION runs.\nLeft / right picks MOTION or FSR3.";
#if G6_FSR4_LSFG
/* F4t: LSFG offered in the Generator row (F8: always, unless /data/viceFx/ps5-fg-f4t-off) - [F4S_MS_*, MD_F4T_MS_*] while it is picked */
static const char *const MD_GEN_F4T_HELP[MD_F4T_MS_COUNT] = {
    "Lossless Scaling’s LSFG 3.1: from the picture alone,\nno motion vectors. The HUD may smear. Live.",
    "LSFG is being built: a few seconds without\ngenerated frames. MOTION runs until then.",
    "LSFG: no room to build it now. Leave it picked\nand restart the game. MOTION runs meanwhile.",
    "Lossless Scaling’s LSFG 3.1: from the picture alone,\nno motion vectors. The HUD may smear. Live.",
    "LSFG could not start: is Lossless.dll in\n/data/viceFx/ps5-lsfg? MOTION runs (the log says why).",
    "LSFG cannot run this session (the FSR4 log says\nwhy). MOTION runs.",
    "LSFG held at 1440P (/data/viceFx/ps5-fg-f4t-no4k):\nMOTION runs at 4K, LSFG at 1440P.",
    "LSFG needs SDR on this console: its 10-bit path\nfailed. MOTION runs in HDR."};
/* F4W S3: the same states in an LSFG session without MOTION (md_state.gen_lean): real frames where MOTION ran */
static const char *const MD_GEN_F4T_LEAN_HELP[MD_F4T_MS_COUNT] = {
    "Lossless Scaling’s LSFG 3.1: from the picture alone,\nno motion vectors. The HUD may smear. Live.",
    "LSFG is being built: a few seconds without\ngenerated frames. Real frames only until then.",
    "LSFG: no room to build it this session. Restart\nthe game. Real frames only meanwhile.",
    "Lossless Scaling’s LSFG 3.1: from the picture alone,\nno motion vectors. The HUD may smear. Live.",
    "LSFG could not start: is Lossless.dll in\n/data/viceFx/ps5-lsfg? Real frames only this session.",
    "LSFG cannot run this session (the FSR4 log says\nwhy). Real frames only: no MOTION this session.",
    "LSFG held at 1440P (/data/viceFx/ps5-fg-f4t-no4k):\nreal frames only at 4K, LSFG at 1440P.",
    "LSFG needs SDR on this console: real frames only\nin HDR. Pick FSR3 or MOTION and restart."};
#endif
static const char *const MD_GEN_F4_OFF_HELP =
    "Frame gen does not run this session (Frame gen row).\nThe generator is picked while it runs.";
/* F4W S2 (THIET-KE-F4W-ONE-GEN.md 4.1): one generator a session - the row shows the pick, which applies at the next
 * launch. [pick][run]: the pick differs from the generator this session runs (GEN_*; the diagonal is never shown) */
static const char *const MD_GEN_NEXT_HELP[3][3] = {
    {nullptr, "MOTION at the next launch: restart the game to apply.\nLSFG runs until then.",
     "MOTION at the next launch: restart the game to apply.\nFSR3 runs until then."},
    {"LSFG at the next launch: restart the game to apply.\nMOTION runs until then.", nullptr,
     "LSFG at the next launch: restart the game to apply.\nFSR3 runs until then."},
    {"FSR3 at the next launch: restart the game to apply.\nMOTION runs until then.",
     "FSR3 at the next launch: restart the game to apply.\nLSFG runs until then.", nullptr}};
/* ... and no frame gen this session (Frame gen ON at the next launch, nothing built now): [pick] */
static const char *const MD_GEN_NONE_HELP[3] = {
    "MOTION at the next launch: restart the game to apply.\nNo frame gen this session (the FSR4 log says why).",
    "LSFG at the next launch: restart the game to apply.\nNo frame gen this session (the FSR4 log says why).",
    "FSR3 at the next launch: restart the game to apply.\nNo frame gen this session (the FSR4 log says why)."};
/* F6f: the Multiplier row while the Generator row is on MOTION (x2 only) */
static const char *const MD_FGMULT_X2_HELP =
    "MOTION is x2 only: 1 generated after each real frame.\nPick Generator FSR3 for DYNAMIC / X3 / X4.";
/* issue 29: the same while LSFG has its x3 / x4 (md_state.f4t_mult) */
static const char *const MD_FGMULT_X2_LSFG_HELP =
    "MOTION is x2 only: 1 generated after each real frame.\nPick Generator FSR3 or LSFG for DYNAMIC / X3 / X4.";
/* ... and the row's own help on LSFG (MD_IT's names FSR3) */
static const char *const MD_FGMULT_LSFG_HELP =
    "UNLOCK FG 120HZ, LSFG. DYNAMIC (beta): by frame rate.\nX3: 40 real fps, X4: 30. X2 / X3 / X4: its layout next launch.";
#endif
static const char *const MD_HUD_HELP[4] = {
    "The minimap and HUD from the real frame while they\nare seen, their rectangles kept sharp.",
    "The minimap and HUD boxes always from the real frame.\nBest in HDR, where seeing them is harder.",
    "As DETECT, but the HUD rectangles are generated with\nthe rest instead of taken from the real frame.",
    "ALWAYS with generated HUD rectangles (set in /data).\nLeft / right picks one of the three."};

/* the Output row's help: [the value][the output the game runs at now: as chosen, or the other one]; live, through the
 * game's reset (upscale_live.inc) */
static const char *const MD_OUT_HELP[2][2] = {
    {"The game’s own 2560x1440, at the render size below.\nApplies at once (the game resets: a short hitch).",
     "Back to 1440p at the game’s next reset (a moment).\nStays at 4K if the game cannot reset now."},
#if G6_FSR4_F4 /* F4: 1440 into 4K too (upscale_live.inc, UL_4K_KEEP_IS_1080) */
    {"The game’s TAA upscales to 3840x2160 from the render\nbelow. 1440P in: the most memory, may crash.",
     "4K at the game’s next reset (a moment), from the\nrender below. 1440P in: the most memory."}};
#else
    {"The game’s TAA upscales to 3840x2160 from 1080p or\n720p below. Applies at once. Costs GPU time.",
     "4K at the game’s next reset (a moment). The render\ngoes to 1080p. Costs GPU time."}};
#endif
/* the Output row greyed: Upscaler OFF */
static const char *const MD_OUT_OFF_HELP =
    "The game’s own 1440p, no upscaling.\nPick GAME TAA for 4K.";
/* ... the game did not launch at its own 1440p (a launch size set by hand), or its upscaler is not hooked */
#if G6_FSR4_F4 /* F4j: the output is live at every launch profile, except with Frame gen asked at launch */
static const char *const MD_OUT_NOLIVE_HELP =
    "Frame gen is ON this launch: the output stays 1440p.\n4K: Frame gen OFF (main page), then restart the game.";
#else
static const char *const MD_OUT_NOLIVE_HELP =
    "4K output needs the game’s own 1440p launch:\nrestart the game (the menu set it back to 1440p).";
#endif
/* F5 / F5d (THIET-KE-F5D-X4.md 2): the x3 or x4 layout runs (Frame gen ON X3 / ON X4; FSR4 builds only - md_state.f5_x3
 * is never set elsewhere) - FSR4 holds its 1440p pairs only, the Output row is greyed at 1440P this session. Output 4K
 * is x2 only: Frame gen ON (x2) opens it again at the next launch, OFF is not needed (MD_OUT_NOLIVE_HELP's way) */
static const char *const MD_OUT_X34_HELP =
    "Frame gen x3 / x4 runs: Output stays 1440P. 4K is\nx2 only: Frame gen ON (main page), then restart.";
/* ... with Frame gen ON it is Mode 40→120 that has the x3 layout: a restart alone would bring it back */
static const char *const MD_OUT_X3_MODE_HELP =
    "40→120 runs x3: Output stays 1440P. 4K is x2 only:\npick another Mode (main page), then restart.";
/* ... PSSR runs */
static const char *const MD_OUT_PSSR_HELP = "PSSR upscales to the game’s own output.\nShown only.";
/* F4n (THIET-KE-F4N-4K-FG.md): the Output row while Frame gen asked at launch can give way to 4K - [0] at 1440P (MOTION
 * runs, 4K not picked), [1] 4K picked (MOTION stopping); F4q (THIET-KE-F4Q-4K-FG-KIT.md 4.7): [2] 4K waits for the
 * kernel (the gate's WAITK, or the store given and the kernel short), [3] the staged route of a launch with no upscale
 * step, [4] its render step did not come */
static const char *const MD_OUT_YIELD_HELP[5] = {
    "4K here stops Frame gen until the next launch: its\nmemory goes to FSR4’s 4K. 1440P keeps Frame gen.",
    "Stopping Frame gen for 4K (a few seconds), then the\ngame resets to 3840x2160. Frame gen: next launch.",
    "4K waits for free memory (64 MiB for the game’s\nreset). It opens by itself; 1440P cancels.",
    "4K in 3 steps: Render 1080P, Output 4K, then\nRender back to 1440P. About 15 s.",
    "The render step for 4K did not come. Output stays\n1440P; pick 4K again to retry."};
/* ... and the Frame gen row once Output 4K took its memory */
static const char *const MD_F4FG_YIELD_HELP =
    "Stopped this session: Output 4K took its memory.\nStill ON: it runs again at the next launch.";

/* what the pages are built from */
struct md_state
{
    int v[IT_COUNT]; /* the values; v[IT_PRESET] indexes preset_names */
    bool hdr;
    int npresets;                          /* the presets a press steps through */
    const char *preset_names[MD_MAX_VALS]; /* [npresets]: the shown-only name (CUSTOM / STOCK) */
    const char *preset_help, *save_help;
    int out_now; /* the output the game runs at (OUT_*), -1: not known */
    int render_top; /* the Render resolution row: its first value (MD_RENDER_VALS), the launch render; -1 no row */
    bool render_off; /* the Render resolution row greyed: Upscaler OFF */
    bool out_off;    /* the Output row greyed: Upscaler OFF, or no live output */
    bool ups_stuck;  /* Upscaler OFF picked, but the hook stays in until the next launch (upscale_live.inc) */
    bool ups_greyed; /* the Upscaler row can change nothing (no live upscaler, or another launch render) */
    bool pro;        /* a PS5 Pro: its Upscaler row is PSSR 35% / GAME TAA (next launch) while one of them runs */
    bool pro_taa;    /* this launch runs the Pro's TAA mode: live control of the game's TAA is on by itself */
    /* when set (menu.inc, with what runs now): the Upscaler and Render rows' help, the greyed Output row's help */
    const char *ups_help = nullptr, *render_help = nullptr, *out_off_help = nullptr;
    bool f4fg_now = false; /* F4i: MOTION runs beside FSR4 this session (menu.inc: g_f4fg_on) */
    int mode40_next = 0;   /* 40→120 without the x3 layout: md_mode40_next */
    bool f5_x3 = false;    /* F5: and on the x3 layout (menu.inc: g_f5_x3) - the Mode row's first slot is 40→120 */
    bool f5_x4 = false;    /* F5d: and on the x4 layout (menu.inc: g_f5_x4; f5_x3 is true with it) */
    bool f5_x4_short = false; /* F5d: ON X4 was there at this launch and did not fit (menu.inc: g_f5_x4_asked) */
    int f4fg_mult = 0; /* F6g: the frames on screen a real one makes now - 2, 3 or 4 (menu.inc, as the status line's
                        * gens + 1); 0: no generated frames now */
    int out_yield = 0;       /* F4n: g_f4n_yield (0 none, 1 can give way to 4K, 2 stopping, 3 done, 4 waits: F4q) */
    int out_gate = 0;        /* F4q: g_f4q_gate (0 idle, 1 the render step, 2 waits for the kernel, 3 open) */
    bool out_step_fail = false; /* F4q: the render step did not come (Output went back to 1440P) */
    bool f4fg_yield = false; /* F4n: Frame gen stopped this session for Output 4K (its row still ON) */
    const char *f4k_help = nullptr, *f4k_fg_help = nullptr; /* F4k: the rows' last result (menu.inc g_f4k_last) */
    const char *f4r_help = nullptr;                        /* F4r: the render-switch test's last result */
    bool rcas_f4 = false; /* F4l: the upscaler is FSR4 (either): the Sharpness row drives the chain's RCAS */
    int f4s_gen = 0;      /* F4s step 4: FSR3's state for the Generator row (F4S_MS_*, fsr4/fsr4_f4s.inc) */
    int f4t_gen = -1;     /* F4t: LSFG's state for the row (F4S_MS_* / MD_F4T_MS_*); -1: LSFG not offered */
    /* F4W S2: the generator this session runs (GEN_*), -1: none this session; MD_GEN_RUN_PICK: the row's pick (no
     * one-generator rule - the help and the Multiplier row as before F4W) */
    int gen_run = MD_GEN_RUN_PICK;
    /* issue 29: LSFG is offered and carries DYNAMIC / X3 / X4 as FSR3 does - with one generator a session only (the
     * legacy layout, where the Generator row switches live, sizes LSFG at x2) */
    bool f4t_mult = false;
    bool gen_lean = false; /* F4W S3: an LSFG session without MOTION - LSFG's helps say real frames, not MOTION */
    bool f4t_guard = false; /* issue 29: that session has the character Guard (menu.inc: g_fg_lguard) - its row shows */
    /* the VI-Patch page's cross-check (md_vp_builtin_set): the Game patches row (IT_FOV, IT_WSTORY, IT_OVERLAY) whose
     * change switched a VI-Patch pick off, and that row's help saying so; -1 none */
    int vp_note_item = -1;
    const char *vp_note_help = nullptr;
    /* DESIGN-GAMEBLOOM-1219 commit 3: /data/viceFx/ps5-fg-menu-gamegfx at this launch - Upscaling shows Game graphics (MD_GG)
     * again instead of Original game (the page has no room for both) */
    bool gamegfx_row = false;
};
/* F4W S2: the generator the Multiplier row follows - the one this session runs; with none (or no rule), the pick */
static inline int md_gen_mult(const md_state &s)
{
    return s.gen_run >= 0 ? s.gen_run : s.v[IT_GEN];
}
/* the Generator row's press in an FSR4 build (menu.inc): MOTION <-> FSR3, LSFG stepped over (it is not beside FSR4);
 * F4t, LSFG offered (/data/viceFx/ps5-fg-f4t-on): MOTION -> FSR3 -> LSFG and back - FSR3 before LSFG, for passing over LSFG
 * would start its build. n: the row's values (3 with FSR3, 2 without); cur outside them: an end */
static inline int md_f4_gen_next(int cur, int d, int n, bool lsfg_offered)
{
    if (!lsfg_offered)
    {
        int next = cur < 0 || cur >= n ? (d > 0 ? 0 : n - 1) : (cur + n + d) % n;
        if (next == GEN_LSFG)
            next = (next + n + d) % n;
        return next;
    }
    int order[3], k = 0;
    order[k++] = GEN_MOTION;
    if (n > GEN_FSR3)
        order[k++] = GEN_FSR3;
    order[k++] = GEN_LSFG;
    int i = -1;
    for (int j = 0; j < k; j++)
        if (order[j] == cur)
            i = j;
    return order[i < 0 ? (d > 0 ? 0 : k - 1) : (i + k + d) % k];
}
/* all4 (owner 12-14: LSFG picked after the Frame gen row was turned OFF - its help named MOTION alone - so nothing was
 * built at the next launch): the Frame gen row is every generator's switch at the next launch. Picking FSR3 or LSFG on
 * the Generator row while it is OFF turns it back ON at the layout it had (md_f4fg_press); MOTION, and a row already
 * ON, leave it */
static inline int md_f4fg_for_gen(int f4fg, int gen, int last_on)
{
    if (f4fg >= 1 || (gen != GEN_FSR3 && gen != GEN_LSFG))
        return f4fg;
    return md_f4fg_press(0, last_on);
}
/* pages 0-2 and 4: the rows that apply now (md_build_pages), with the item each one is (page 3 is built in menu.inc) */
static md_item g_md_rows[MD_PAGES][MD_MAX_ITEMS];
static int g_md_rowid[MD_PAGES][MD_MAX_ITEMS];
static volatile int g_md_rcount[MD_PAGES] = {};
/* page 3, the players' own XML patches: rows built at run time from the list the payload writes at launch (menu.inc
 * mx_build_rows; menu_preview.cpp fills samples). Every vals[] slot always points at a string. Pages 12 and 13 (the
 * VI-Patch page, md_vp_build) are built into the same rows: one of the three is shown at a time. */
static md_item g_md_xitems[MD_MAX_ITEMS];
static volatile int g_md_xcount = 0;
static char g_md_vp_title[2][48] = {"VI-PATCH", "VI-PATCH"}; /* page MD_VPG's title (md_vp_build), two sets */
static volatile int g_md_vp_tset = 0;

static void md_page_set(int page, const int *ids, int n, const md_state &s)
{
    for (int i = 0; i < n && i < MD_MAX_ITEMS; i++)
    {
        const int id = ids[i];
        md_item it = MD_IT[id];
        const int v = s.v[id];
        if (id == IT_PRESET)
        {
            it.nvals = s.npresets;
            for (int j = 0; j < MD_MAX_VALS; j++)
                it.vals[j] = j <= s.npresets && s.preset_names[j] ? s.preset_names[j] : "";
            it.help = s.preset_help ? s.preset_help : "";
        }
        else if (id == IT_MODE)
        {
            it.help = MD_MODE_HELP[v >= 0 && v <= MODE_OTHER ? v : 0];
            if (s.f4fg_now) /* F4i */
            {
                it.help = MD_MODE_FG_HELP[v >= 0 && v <= MODE_OTHER ? v : 0];
                for (int j = 0; j < 6; j++)
                    it.vals[j] = MD_MODE_FG_NAMES[j];
                if (s.f5_x3) /* F5: two generated frames fit - the slot is upstream's 40→120 again */
                {
                    it.vals[MODE_40_120] = MD_F5_MODE_NAME;
                    if (v == MODE_40_120)
                        it.help = MD_F5_MODE_HELP;
                }
                else if (s.mode40_next)
                {
                    if (s.mode40_next == 1)
                        it.vals[MODE_40_120] = MD_F5_MODE_NEXT_NAME;
                    if (v == MODE_40_120)
                        it.help = MD_F5_MODE_NEXT_HELP[s.mode40_next - 1];
                }
                if (s.f5_x4 && v == MODE_60_120) /* F5d: UNLOCK picks x2 / x3 / x4 */
                    it.help = MD_F5_X4_UNLOCK_HELP;
            }
        }
        else if (id == IT_F4FG)
        {
            /* F6g: ON, ON X3 and ON X4 all read as what runs now (OFF stays OFF); 5: ON: NEEDS 1080P */
            for (int j = 1; j < it.nvals && j < MD_MAX_VALS; j++)
                it.vals[j] = MD_F4FG_ON_NAMES[s.f4fg_mult >= 0 && s.f4fg_mult <= 5 ? s.f4fg_mult : 0];
            it.help = s.f4fg_yield            ? MD_F4FG_YIELD_HELP
                      : v >= 1 && s.f4fg_mult == 5 ? MD_F4FG_SIZE_HELP[s.render_top < 0 ? 2 : s.render_off ? 1 : 0]
                      : v == 3    ? MD_F5_X4_HELP[s.f5_x4                ? 1 /* F5d: ON X4 runs */
                                                   : s.f5_x4_short        ? 2 /* ...did not fit this launch */
                                                   : s.out_now == OUT_4K ? 3 /* ...Output 4K: x2 only */
                                                                          : 0]
                      : v == 2 ? MD_F5_X3_HELP[s.f5_x3 && !s.f5_x4 ? 1 : 0] /* F5: ON X3 (x4 runs: the next launch's) */
                      : v == 1 && s.f5_x3 && !s.f5_x4 && s.v[IT_MODE] == MODE_40_120 ? MD_F5_X3_HELP[1] /* by the Mode */
                               : MD_F4FG_HELP[v == 1 ? 1 : 0][s.f4fg_now ? 1 : 0];
        }
        else if (id == IT_F4K_CMP && s.f4k_help)
            it.help = s.f4k_help;
        else if (id == IT_F4R_KIT) /* F4r */
        {
            it.greyed = s.render_top < 0; /* no Render row this launch: nothing to switch */
            if (s.f4r_help)
                it.help = s.f4r_help;
        }
        else if (id == IT_F4K_FG)
        {
            it.greyed = !s.f4fg_now; /* MOTION does not run this session */
            if (s.f4k_fg_help)
                it.help = s.f4k_fg_help;
        }
#if G6_FSR4_F4
        else if (id == IT_RCAS) /* F4l */
        {
            it.help = s.rcas_f4 ? MD_RCAS_F4_HELP : MD_RCAS_F4_OFF_HELP;
            it.greyed = !s.rcas_f4;
        }
#endif
#if G6_FSR4_F4
        else if (id == IT_GEN) /* F4s step 4: MOTION / FSR3 beside FSR4 (menu.inc steps over LSFG) */
        {
            /* F4W S2: one generator a session - the pick applies at the next launch. Greyed only while nothing runs and
             * the Frame gen row is OFF (with it ON, the pick is the next launch's generator) */
            const bool rule = s.gen_run != MD_GEN_RUN_PICK;
            const int pk = v >= GEN_MOTION && v <= GEN_FSR3 ? v : GEN_MOTION;
            const int run = !rule ? (s.f4fg_now ? pk : -1) : s.gen_run >= GEN_MOTION && s.gen_run <= GEN_FSR3 ? s.gen_run
                            : s.gen_run < 0                                                                ? -1
                                                                                                           : pk;
            it.greyed = !s.f4fg_now && (!rule || s.v[IT_F4FG] < 1);
            it.help = it.greyed       ? MD_GEN_F4_OFF_HELP
                      : run < 0       ? MD_GEN_NONE_HELP[pk]
                      : run != pk     ? MD_GEN_NEXT_HELP[pk][run]
                      : v == GEN_FSR3 ? MD_GEN_F4_FSR3_HELP[s.f4s_gen >= 0 && s.f4s_gen < F4S_MS_COUNT ? s.f4s_gen : 0]
#if G6_FSR4_LSFG
                      : v == GEN_LSFG && s.f4t_gen >= 0 /* F4t: offered (/data/viceFx/ps5-fg-f4t-on) */
                          ? (s.gen_lean ? MD_GEN_F4T_LEAN_HELP : MD_GEN_F4T_HELP)[s.f4t_gen < MD_F4T_MS_COUNT ? s.f4t_gen : 0]
#endif
                      : v == GEN_LSFG ? MD_GEN_F4_LSFG_HELP
                                      : MD_GEN_F4_MOTION_HELP;
        }
        /* F6f (owner 12-12): DYNAMIC / X3 / X4 are FSR3's, so every value reads X2, greyed, while the Generator row is
         * on MOTION - a pick for the next launch too. F4W S2: while the generator this session runs is not FSR3 (with
         * none running, the pick's). Issue 29: LSFG's too (md_state.f4t_mult) */
        else if (id == IT_FGMULT && md_gen_mult(s) == GEN_LSFG && s.f4t_mult)
            it.help = MD_FGMULT_LSFG_HELP;
        else if (id == IT_FGMULT && md_gen_mult(s) != GEN_FSR3)
        {
            it.greyed = true;
            for (int j = 0; j < it.nvals && j < MD_MAX_VALS; j++)
                it.vals[j] = "X2";
            it.help = s.f4t_mult ? MD_FGMULT_X2_LSFG_HELP : MD_FGMULT_X2_HELP;
        }
#else
        else if (id == IT_GEN)
            it.help = MD_GEN_HELP[v >= 0 && v <= GEN_FSR3 ? v : 0];
#endif
        else if (id == IT_HUD)
            it.help = MD_HUD_HELP[v >= 0 && v <= HUD_OTHER ? v : 0];
        else if (id == IT_MENUKEY) /* what the pick does and how to open the menu with it */
            it.help = MK_HELP[mk_valid(v)];
        else if (id == IT_LANG)
            it.help = MD_LANG_HELP[v == 1 && g_lang_bad ? 1 : 0];
        else if (id == IT_SAVE)
            it.help = s.save_help ? s.save_help : "";
        else if (id == IT_OUTPUT)
        {
            const int o = v == OUT_4K ? OUT_4K : OUT_1440;
            it.help = MD_OUT_HELP[o][s.out_now >= 0 && s.out_now != o];
            if (s.f5_x3 && s.out_off_help != MD_OUT_PSSR_HELP) /* F5 / F5d: x3 / x4 run with Output 1440P only */
                it.greyed = true, it.help = s.v[IT_F4FG] == 1 && s.v[IT_MODE] == MODE_40_120 ? MD_OUT_X3_MODE_HELP : MD_OUT_X34_HELP;
            else if (s.out_off)
                it.greyed = true, it.help = s.out_off_help ? s.out_off_help : MD_OUT_OFF_HELP;
            else if (o == OUT_4K && (s.out_gate == 2 || s.out_yield == 4)) /* F4q: waits for the kernel */
                it.help = MD_OUT_YIELD_HELP[2];
            else if (o == OUT_4K && s.out_gate == 1) /* F4q: the staged route's render step */
                it.help = MD_OUT_YIELD_HELP[3];
            else if (o == OUT_1440 && s.out_step_fail)
                it.help = MD_OUT_YIELD_HELP[4];
            else if (s.out_yield == 1 && o == OUT_1440) /* F4n: MOTION runs and would give way */
                it.help = MD_OUT_YIELD_HELP[0];
            else if ((s.out_yield == 1 || s.out_yield == 2) && o == OUT_4K)
                it.help = MD_OUT_YIELD_HELP[1];
        }
        else if (id == IT_RENDER)
        {
            const int top = s.render_top > 0 && s.render_top < 3 ? s.render_top : 0;
            it.nvals = 3 - top;
            for (int j = 0; j < MD_MAX_VALS; j++)
                it.vals[j] = j < it.nvals ? MD_RENDER_VALS[top + j] : nullptr;
            if (s.render_off)
                it.greyed = true, it.help = s.pro && s.v[IT_UPSCALER] == UPS_PSSR ? MD_RENDER_PSSR_PRO_HELP : MD_RENDER_OFF_HELP;
            else if (s.render_help)
                it.help = s.render_help;
        }
        else if (id == IT_UPSCALER) /* the ones past MD_UPS_PICK: shown only */
        {
            for (int j = 0; j < MD_MAX_VALS; j++)
                it.vals[j] = j < UPS_COUNT ? MD_UPS_NAMES[j] : nullptr;
            it.help = s.ups_help                  ? s.ups_help
                      : v == UPS_OFF && s.ups_stuck ? MD_UPS_STUCK_HELP
                                                    : MD_UPS_HELP[v >= 0 && v < UPS_COUNT ? v : UPS_OFF];
            if (s.ups_greyed)
                it.greyed = true;
            if (v == UPS_PSSR) /* PSSR kept by hand: shown, not changeable here */
                it.greyed = true;
        }
        else if (id == IT_TAAMODE) /* a Pro's Upscaler row: what runs now, or what the next launch runs */
        {
            const int now = s.pro_taa ? 1 : 0, pick = v == 1 ? 1 : 0;
            if (pick != now)
                it.help = MD_UPS_PRO_NEXT_HELP[pick];
            else if (pick == 1 && s.ups_help)
                it.help = s.ups_help; /* GAME TAA: the sizes it runs at now */
        }
        if (id == s.vp_note_item && s.vp_note_help) /* a VI-Patch pick went OFF with this row's change */
            it.help = s.vp_note_help;
        g_md_rows[page][i] = it;
        g_md_rowid[page][i] = id;
    }
    g_md_rcount[page] = n < MD_MAX_ITEMS ? n : MD_MAX_ITEMS;
}
/* the four pages from the values: rows that do not apply now are left out (the character guard runs with MOTION and
 * LSFG in SDR, LSFG's rows show with LSFG, "LSFG in HDR" in HDR only) */
static void md_build_pages(const md_state &s)
{
#if G6_FSR4_F4
    /* F4i: an FSR4 build's Frame gen row (MOTION beside FSR4, next launch); F4s step 4: the Generator row under it -
     * MOTION / FSR3, live */
    /* F5g: the Multiplier row under Frame gen - ten rows (MD_MAX_ITEMS) */
    /* WMENU3 L1 (owner 12-17: two colour rows confused players): no Color & contrast row - the
     * WindyFilm pages (Square) do the colour now. IT_COLOR stays an id (g_ival), on no page, its switches cleared */
    static const int MAIN[] = {IT_PRESET, IT_MODE, IT_F4FG, IT_FGMULT, IT_GEN, IT_RCAS, IT_TUNING, IT_UPSCALE, IT_PATCHES, IT_LANG};
    /* F4 builds keep the Launch resolution row and its launch upscale (F4g) under it - v0.9's main dropped the row
     * (below); FSR4's launch pairs need it until a live render switch is known clean (F4r). Ten rows (MD_MAX_ITEMS) */
    static const int PATCHES[] = {IT_RES,     IT_F4LUP,  IT_OVERLAY, IT_BLUR, IT_SKIPINTRO,
                                  IT_WEATHER, IT_WSTORY, IT_FOV,     IT_AUTO, IT_XML};
#else
    static const int MAIN[] = {IT_PRESET, IT_MODE, IT_GEN, IT_RCAS, IT_TUNING, IT_UPSCALE, IT_PATCHES, IT_LANG}; /* WMENU3 L1 */
    /* no Launch resolution row (2026-12-04): the game launches at its own size and RENDER RESOLUTION (Upscaling)
     * picks the render live - live changes only go down from the launch size, so a lower launch only took sizes
     * away. /data/viceFx/ps5-fg-profile-balanced / -fast / -perf set by hand still work (patches.inc); the menu clears them
     * when it writes the settings. */
    static const int PATCHES[] = {IT_OVERLAY, IT_BLUR, IT_SKIPINTRO, IT_WEATHER, IT_WSTORY, IT_FOV, IT_AUTO, IT_XML};
#endif
    const int npatches = (int)(sizeof(PATCHES) / sizeof(PATCHES[0]));
    /* F4s step 4: an FSR4 build has no LSFG - LSFG set by hand runs MOTION there, and its rows stay away */
    const int gen = G6_FSR4_F4 && s.v[IT_GEN] == GEN_LSFG ? GEN_MOTION : s.v[IT_GEN];
    int tuning[MD_MAX_ITEMS], n = 0;
    tuning[n++] = IT_HUD;
    if (gen != GEN_LSFG || s.hdr) /* MOTION, FSR3 and LSFG in HDR read the exact UI masks */
        tuning[n++] = IT_UIMASK;
    tuning[n++] = IT_SCENE;
    if (gen == GEN_LSFG || (gen == GEN_MOTION && !s.hdr) || s.f4t_guard)
        tuning[n++] = IT_GUARD; /* issue 29: beside FSR4 too, in SDR and HDR, while LSFG runs with it */
    if (gen == GEN_LSFG)
        tuning[n++] = IT_FLOW;
    if (gen == GEN_LSFG && s.hdr)
        tuning[n++] = IT_LSFGHDR;
    /* Overlay position (owner 12-16), before Anti-Lag when Tuning keeps room for it, Anti-Lag, Fan, Save as preset and
     * Look & world (an FSR4 build always: 10 rows at most then); else under Overlay on Game patches (a build with
     * LSFG while LSFG runs in HDR: 8 rows there, 10 with it and the Menu button) */
    const bool ovl_tuning = n + 5 <= MD_MAX_ITEMS;
    if (ovl_tuning)
        tuning[n++] = IT_OVLPOS;
    tuning[n++] = IT_ANTILAG;
    /* the Menu button (menu_key.h), beside Anti-Lag: Tuning has 9 rows at most with it in an FSR4 build (no LSFG
     * there). In a build with LSFG, LSFG in HDR already fills the page's 10: there it goes on Game patches (8 rows in
     * such a build), before Your XML patches */
    const bool mk_tuning = n + 4 <= MD_MAX_ITEMS; /* it, Fan, Save as preset, Look & world */
    if (mk_tuning)
        tuning[n++] = IT_MENUKEY;
    tuning[n++] = IT_FAN; /* F5f */
    tuning[n++] = IT_SAVE;
    tuning[n++] = IT_LOOKWORLD; /* ViceTuner port V2: -> LOOK & WORLD (10 rows at most here) */
    int patches[MD_MAX_ITEMS], np = 0;
    for (int i = 0; i < npatches && np < MD_MAX_ITEMS; i++)
    {
        if (PATCHES[i] == IT_XML && !mk_tuning && np < MD_MAX_ITEMS - 1)
            patches[np++] = IT_MENUKEY;
        patches[np++] = PATCHES[i];
        if (PATCHES[i] == IT_OVERLAY && !ovl_tuning && np < MD_MAX_ITEMS - 1)
            patches[np++] = IT_OVLPOS;
    }
    md_page_set(0, MAIN, (int)(sizeof(MAIN) / sizeof(MAIN[0])), s);
    md_page_set(1, tuning, n, s);
    md_page_set(2, patches, np, s);
    /* no Render resolution row without the live render resolution in this session (another upscaler, or the hook
     * could not go in) */
    /* the Upscaling page: a Pro running PSSR 35% gets Pro mode (PSSR 35% / GAME TAA, next launch); in the TAA mode
     * it also gets the live Upscaler row, so FSR4 can be picked. Every row is shown; one that cannot change now is
     * greyed with the reason (md_page_set) */
    int up[MD_MAX_ITEMS], m = 0;
    if (s.pro && (s.pro_taa || s.v[IT_UPSCALER] == UPS_PSSR))
        up[m++] = IT_TAAMODE;
    if (!s.pro || s.pro_taa || s.v[IT_UPSCALER] != UPS_PSSR)
        up[m++] = IT_UPSCALER;
    up[m++] = IT_OUTPUT;
    if (s.render_top >= 0)
        up[m++] = IT_RENDER, up[m++] = IT_LODBIAS; /* #195: texture detail, with the live render only */
    up[m++] = IT_ULKEEP;
    if (MD_GFXTAB_ROW)
        up[m++] = IT_GFXTAB; /* F4z: the game's Graphics page in its Settings menu (next launch); all39d: hidden */
    /* DESIGN-GAMEBLOOM-1219 commit 3 (owner 12-19): Original game -> ORIGINAL GAME SETTINGS in the place of F4z2 part
     * B's Game graphics (pages 5-11, their switches and files untouched); /data/viceFx/ps5-fg-menu-gamegfx brings it back */
    /* seriess-rt: with the Graphics menu row hidden, Game graphics (Series S / Series S low presets, the RT rows) is
     * back in its place, before Original game - the same row count as before all39d. /data/viceFx/ps5-fg-menu-gamegfx (or
     * the Graphics menu row shown) keeps the one-row choice of DESIGN-GAMEBLOOM-1219 */
    if (MD_GAMEGFX_BESIDE && !MD_GFXTAB_ROW && !s.gamegfx_row)
        up[m++] = IT_GAMEGFX, up[m++] = IT_ORIGGAME;
    else
        up[m++] = s.gamegfx_row ? IT_GAMEGFX : IT_ORIGGAME; /* 7 + 3 = 10 rows at most here */
    /* F4k: the comparison capture's action rows. The F4c / F4e test rows (FSR4 jitter, FSR4 exposure) left the page at
     * the merge of v0.9 to make room for Texture detail and Keep after restart: their defaults stay, and their switches
     * (/data/viceFx/ps5-fg-fsr4-jit-*, -exp-step) work. F5e (owner, 2026-12-11): Game TAA under FSR4 (F4f, RUN / SKIP,
     * /data/viceFx/ps5-fg-fsr4-skip-taa) is back on the page so its state shows; it takes the place of F4r's render-switch
     * test row (IT_F4R_KIT, a three-minute developer capture: the page holds MD_MAX_ITEMS rows) */
    /* as many as fit: a Pro in TAA mode has one row more */
    static const int f4rows[3] = {IT_F4TAA, IT_F4K_CMP, IT_F4K_FG};
    for (int k = 0; G6_FSR4_F4 && k < 3 && m < MD_MAX_ITEMS; k++)
        up[m++] = f4rows[k];
    md_page_set(4, up, m, s);
}
/* the row an item is on (-1: not on that page now) */
static inline int md_row_of(int page, int id)
{
    for (int i = 0; page >= 0 && page < MD_PAGES && page != 3 && page < MD_VP && i < g_md_rcount[page]; i++)
        if (g_md_rowid[page][i] == id)
            return i;
    return -1;
}

/* ---- F4z2 part B: the Game graphics pages (ps5-fsr4-lite THIET-KE-F4Z2-SERIES-S.md v2 B5; critique 2 M1, M5, M6,
 * n8-n12). Page 5: Game graphics OFF / ON (/data/viceFx/ps5-fg-patch-gamegfx), Graphics preset GAME / SERIES S / SERIES S LOW
 * (patch-seriess / patch-seriess-low), the four pages, Reset own choices. Pages 6-9: a row for each member of
 * seriess_rows.h on that page; its choices are PRESET (no own line: the preset's value, or the game's with no preset),
 * GAME (an own line at the game's own value: kept whatever the preset) and the row's values below the game's - lower
 * only (owner decision 6; the sun shadow's one choice is MEDIUM, the cheapest: C1). Nothing here reads the console:
 * menu.inc fills md_gg (the switches, the piece's words, the game's values from gfxset.inc's ss_game, the current values
 * from the settings manager) and keeps the own choices; menu_test.cpp drives every state. Help: two lines, each within
 * MD_W - 2 * MD_L = 848 px of MF_HELP (the help draws two). ---- */
static float md_text_w(int font, const char *s, float sp); /* below */
#define MD_GG 5
#define MD_GG_NPAGES 7 /* F4z3 (THIET-KE-F4Z3 7.1): page 5 and its six pages (10, 11: the full list) */
#define MD_GG_NSUB 6
#define MD_GG_NSUB_V2 4 /* the pages without the full list */
static const char *const MD_GG_TITLES[MD_GG_NPAGES] = {"GAME GRAPHICS", "SHADOWS",  "LIGHTING",     "DRAW DISTANCE",
                                                       "EFFECTS AND WATER", "TEXTURES", "POST AND MORE"};
static const char *const MD_GG_SUBS[MD_GG_NSUB] = {"Shadows", "Lighting", "Draw distance", "Effects and water",
                                                   "Textures", "Post and more"};
static const char *const MD_GG_ICONS[MD_GG_NPAGES] = {"▦", "☀", "✦", "⇥", "≈", "▦", "≈"};
#define MD_GG_NPRESETS 4
static const char *const MD_GG_PRESETS[MD_GG_NPRESETS] = {"GAME", "SERIES X", "SERIES S", "SERIES S LOW"};
/* the preset row's index -> seriess.inc's level and SERIES X (the files: patch-seriesx / -seriess / -seriess-low) */
static inline int md_gg_level(int preset)
{
    return preset == 2 ? 1 : preset == 3 ? 2 : 0;
}
enum
{
    MD_GG_ID_ON = 1000, /* page 5's rows in g_md_rowid */
    MD_GG_ID_PRESET,
    MD_GG_ID_SUB, /* + 0..5: opens page 6 + k */
    MD_GG_ID_RESET = MD_GG_ID_SUB + MD_GG_NSUB, /* 1008 (F4z3: SUB + 4 would be the Textures row) */
    MD_GG_ID_BIT = 1100, /* + bit: a member's row on pages 6-11 */
};
/* what the page knows, by priority (md_gg_state) */
enum
{
    MD_GG_S_OFF,     /* /data/viceFx/ps5-fg-patch-seriess-off */
    MD_GG_S_GGOFF,   /* Game graphics OFF */
    MD_GG_S_PRO,     /* a PS5 Pro (or a console not known) without patch-seriess-pro: nothing is written */
    MD_GG_S_BIG,     /* the file is over GG_MAX_BYTES: not used, not written */
    MD_GG_S_SKIPPED, /* a switch was on as this launch started, but the piece is not in (critique 2 M6.3) */
    MD_GG_S_NEXT,    /* turned on in this session: the piece goes in at the next launch */
    MD_GG_S_RUNS0,   /* in, but the game's start-up has not passed it: nothing read */
    MD_GG_S_NORMAL,
};
/* read twice a second by the worker (menu.inc mgg_poll), compared whole: zero it before filling */
struct md_gg_live
{
    bool off;   /* /data/viceFx/ps5-fg-patch-seriess-off */
    bool allow; /* a base PS5, or /data/viceFx/ps5-fg-patch-seriess-pro (seriess.inc ss_wanted) */
    bool installed; /* [SS_SLOT_ROWS] == SS_ROWS_MAGIC or SS3_ROWS_MAGIC */
    int ver;        /* F4z3: 2 the 45-row piece, 3 the 99-row one (the full list) */
    bool tab_ok;    /* [SS_SLOT_TAB] in the data padding and readable (M11): tab_kind / tab_val are this launch's */
    uint32_t runs;  /* [SS_SLOT_RUNS] */
    ss_bits mask;   /* [SS_SLOT_MASK] / F4z3 [SS3_MASK]: the bits written */
    ss_bits game_known, now_known;
    uint8_t tab_kind[SS3_NROWS]; /* by bit: this launch's row (kind = op * 2 + bool) */
    uint32_t tab_val[SS3_NROWS];
    uint32_t game[SS3_NROWS]; /* the game's own value (ss_game: the first pass's OLD; M1) */
    uint32_t now[SS3_NROWS];  /* [SS_SLOT_MGR] + gfx_off: what runs now (L13) */
};
struct md_gg
{
    bool on;    /* the menu's Game graphics row (patch-gamegfx) */
    int preset; /* the menu's Graphics preset row: 0 GAME, 1 SERIES X, 2 SERIES S, 3 SERIES S LOW */
    ss_bits pick_set; /* the own choices, as the menu writes the file */
    uint32_t pick[SS3_NROWS];
    /* F4z3, as this launch started: the full list (patch-gamegfx + patch-gamegfx-full), its tier B rows
     * (test-gamegfx-untested), the fuse's leave (no tripped file, a baseline), Motion blur / lens flares off */
    bool full, untested, up_ok, noblur, nolensflare;
    /* as this launch started (menu.inc, before the menu writes anything) */
    bool on_start;  /* gamegfx */
    bool any_start; /* gamegfx, seriess or seriess-low, without -off: the piece should be in */
    bool lightgfx;  /* Lighter shadows at this launch (patches.inc's rule): two rows held */
    bool gfxtab;    /* the game's Graphics Settings tab at this launch (patch-gfxtab) */
    bool keytest;   /* /data/viceFx/ps5-fg-test-preset-key-s: every row only notes (seriess.inc n4) */
    ss_bits skip;   /* /data/viceFx/ps5-fg-seriess-skip.txt's bits */
    bool file_big;  /* /data/viceFx/ps5-fg-game-graphics.txt over GG_MAX_BYTES */
    md_gg_live live;
    /* the VI-Patch page's rule R7: a picked VI-Patch entry whose code uses the Series S words (its row's label) - the
     * Game graphics row says these settings are skipped while it is on (seriess.inc ss_words_taken); nullptr none */
    const char *vp_s_label;
};
/* what the pad needs of a row of pages 5-9 (menu.inc gg_pad) */
struct md_gg_row
{
    int bit;                   /* pages 6-9: the member's bit; -1 on page 5 */
    int nopt;                  /* the choices a press steps through */
    uint32_t opt[MD_MAX_VALS]; /* choice k's value; k = 0 is PRESET (no own line) */
};
static md_gg_row g_md_ggr[MD_GG_NPAGES][MD_MAX_ITEMS];
static int g_md_gg_val[MD_PAGES][MD_MAX_ITEMS]; /* the value each row of pages 5-11 shows (menu.inc's md_view.vals) */
static char g_md_gg_vtxt[SS3_NROWS][SS_MAX_CHOICES][16]; /* the choices in capitals ("LOW", "0.5") */
static char g_md_gg_help[2][MD_GG_NPAGES * MD_MAX_ITEMS][224]; /* two sets: the menu thread may still draw the last one */
static int g_md_gg_hset = 0;

static const char *const MD_GG_OFF_HELP = "OFF (/data/viceFx/ps5-fg-patch-seriess-off).\nRemove that file to use this page (next launch).";
static const char *const MD_GG_GGOFF_HELP = "Turn Game graphics ON and start the game again:\nthe game’s values are read as it starts.";
static const char *const MD_GG_RUNS0_HELP =
    "The game’s start-up did not pass the hook this launch:\nnothing read, nothing changed (ps5-gfxset.txt).";
static const char *const MD_GG_PRO_LINE = "A Pro keeps the game’s values (patch-seriess-pro).";
static const char *const MD_GG_BIG_LINE = "Over 32 KiB: /data/viceFx/ps5-fg-game-graphics.txt not used.";
static const char *const MD_GG_SKIPPED_LINE = "Not installed at this launch: see ps5-fg-loader.txt";
static const char *const MD_GG_NEXT_LINE = "ON from the next launch.";
static const char *const MD_GG_ON_HELP[8] = {
    "", /* MD_GG_S_OFF: MD_GG_OFF_HELP */
    "OFF: the game keeps its own values. ON: they are read\nas it starts; the four pages below lower them. Next launch.",
    "ON, but a PS5 Pro keeps the game’s values:\n/data/viceFx/ps5-fg-patch-seriess-pro allows changes.",
    "ON, but /data/viceFx/ps5-fg-game-graphics.txt is over\n32 KiB: not used, not written. Make it shorter.",
    "Not installed at this launch: see ps5-fg-loader.txt\n(/data/viceFx/ps5-framegen-logs). Tried again next launch.",
    "ON from the next launch: the game’s values are read\nas it starts; the four pages below lower them.",
    "", /* MD_GG_S_RUNS0: MD_GG_RUNS0_HELP */
    "ON: the game’s values were read as it started (Game: on\neach row). Choices: /data/viceFx/ps5-fg-game-graphics.txt."};
/* F4z3 (6): with the full list the two "four pages" sentences say "the pages" */
static const char *const MD_GG_ON_HELP_FULL1 =
    "OFF: the game keeps its own values. ON: they are read\nas it starts; the pages below lower them. Next launch.";
static const char *const MD_GG_ON_HELP_FULL5 =
    "ON from the next launch: the game’s values are read\nas it starts; the pages below lower them.";
static const char *const MD_GG_PRESET_HELP[MD_GG_NPRESETS] = {
    "GAME: the game’s own PS5 values. SERIES X / S: its Xbox\nvalues where this console’s are higher. Next launch.",
    "The game’s own Xbox Series X values: 10 rows lower,\n2 raised (with the fuse). Applies at the next launch.",
    "The game’s own Xbox Series S values wherever this\nconsole’s are higher. Applies at the next launch.",
    "One step under Series S: shorter draw distance, simpler\nshadows and effects. Applies at the next launch."};
static const char *const MD_GG_PRESET_X_OFF_HELP =
    "SERIES X: its 2 raised rows are off (the fuse tripped\nor no baseline yet): only its 10 lower rows apply.";
static const char *const MD_GG_PRESET_PRO_HELP = "A PS5 Pro keeps the game’s values:\n/data/viceFx/ps5-fg-patch-seriess-pro allows changes.";
/* a row's second line */
static const char *const MD_GG_L2_NEXT = "Applies at the next launch.";
static const char *const MD_GG_L2_CHILD = "Applies at the next launch. Not proven on this console.";
static const char *const MD_GG_L2_TAB = "Next launch here; at once in the game’s Graphics tab.";
static const char *const MD_GG_L2_SUN = "MEDIUM is the cheapest (1280); LOW is 1536.";
static const char *const MD_GG_L2_KEPT = "Kept: the game’s own value is already lower.";
static const char *const MD_GG_L2_BACK = "The game changed it back; again at the next launch.";
static const char *const MD_GG_L2_LOWEST = "The game’s own value is already the lowest.";
static const char *const MD_GG_L2_NOTYET = "Not offered yet: not measured on a PS5.";
static const char *const MD_GG_L2_HELD = "/data/viceFx/ps5-fg-patch-lightgfx-off lets this row work.";
/* F4z3 (7.2 / 7.3) */
static const char *const MD_GG_L2_LOWER = "Lower only. From the next launch.";
static const char *const MD_GG_L2_LENS = "A higher number is a smaller lens flare buffer.";
static const char *const MD_GG_L2_UNTESTED = "Untested: no reader of this setting found in the PS5 game.";
static const char *const MD_GG_L2_LOWEST_UP = "The game’s own value is already the cheapest.";
static const char *const MD_GG_L2_KEPT_UP = "Kept: the game’s own value is already cheaper.";
static const char *const MD_GG_L2_V2 = "The full list starts at the next launch.";
static const char *const MD_GG_L2_NOBLUR = "Motion blur is OFF (its patch): this row does nothing.";
static const char *const MD_GG_L2_NOLENS = "Lens flares are OFF (their patch): this row does nothing.";
/* the flags of the next launch's plan (seriess.inc: the same files) */
static inline unsigned md_gg_flags(const md_gg &g)
{
    return (g.full ? SS_F_FULL : 0u) | (g.full && g.untested ? SS_F_UNTESTED : 0u) | (g.up_ok ? SS_F_UP_OK : 0u);
}
/* a row the pages show and the menu writes: manual, its tier on (the full list's pages only with it) */
static inline bool md_gg_row_shown(const md_gg &g, const ss_row *r)
{
    return r->page >= 1 && r->page <= MD_GG_NSUB && (r->page <= MD_GG_NSUB_V2 || g.full) &&
           (r->bit < SS_NROWS ? true : ss_row_offered(r, md_gg_flags(g) & (SS_F_FULL | SS_F_UNTESTED)) != 0);
}

static int md_gg_state(const md_gg &g)
{
    if (g.live.off)
        return MD_GG_S_OFF;
    if (!g.on)
        return MD_GG_S_GGOFF;
    if (!g.live.allow)
        return MD_GG_S_PRO;
    if (g.file_big)
        return MD_GG_S_BIG;
    if (!g.live.installed)
        return g.any_start ? MD_GG_S_SKIPPED : MD_GG_S_NEXT;
    if (!g.live.runs)
        return MD_GG_S_RUNS0;
    return MD_GG_S_NORMAL;
}
static int md_gg_bit_of(const char *name)
{
    for (int i = 0; i < SS3_NROWS; i++)
        if (strcmp(k_ss_rows[i].name, name) == 0)
            return k_ss_rows[i].bit;
    return -1;
}
/* the rows the game's Graphics Settings tab does not have (gfxtab.inc: gfxrows.json's titled rows are every page row but these) */
static bool md_gg_in_tab(int bit) /* F4z3: the full list's rows are not in the tab either */
{
    if (bit < 0 || bit >= SS_NROWS)
        return false;
    return bit != md_gg_bit_of("SsroSampleCount") && bit != md_gg_bit_of("SmallCullThreshold") &&
           bit != md_gg_bit_of("ImposterQuality");
}
static bool md_gg_known(const ss_bits &known, int bit)
{
    return bit >= 0 && bit < 128 && ss_bit_get(&known, (unsigned)bit);
}
/* a value as the help says it: LOW..ULTRA, OFF / ON, a choice of the row, else the number */
static void md_gg_vname(char *b, size_t n, const ss_row *r, uint32_t v)
{
    static const char *const Q[4] = {"LOW", "MEDIUM", "HIGH", "ULTRA"};
    const char *c = gg_choice_text(r, v);
    if (r->type == SS_T_QUALITY && v <= 3)
        snprintf(b, n, "%s", Q[v]);
    else if (r->type == SS_T_BOOL && v <= 1)
        snprintf(b, n, "%s", v ? "ON" : "OFF");
    else if (c)
    {
        size_t k = 0;
        for (; c[k] && k + 1 < n; k++)
            b[k] = c[k] >= 'a' && c[k] <= 'z' ? (char)(c[k] - 32) : c[k];
        b[k] = 0;
    }
    else if (r->type == SS_T_FLOAT)
    {
        float f;
        memcpy(&f, &v, 4);
        snprintf(b, n, "%g", (double)f);
    }
    else
        snprintf(b, n, "%u", v);
}
/* the choices a row offers (names[] / vals[], [0] = PRESET): GAME when the game's value is one of the row's, then
 * each value below it (lower only; non-negative floats compare as their bits); the sun shadow: MEDIUM unless the
 * game's is MEDIUM. The game's value not known: every choice (M1); outside the row's range: none. *lower: a value
 * below the game's is offered. */
static int md_gg_options(const md_gg &g, const ss_row *r, const char **names, uint32_t *vals, bool *lower)
{
    int n = 0;
    names[n] = "PRESET", vals[n++] = 0;
    *lower = false;
    if (!r->manual)
        return n;
    const bool gk = md_gg_known(g.live.game_known, r->bit);
    const uint32_t gv = gk ? g.live.game[r->bit] : 0;
    if (gk && gv > r->max)
        return n;
    const bool sun = (r->kind >> 1) == SS_OP_SET; /* its own line sets MEDIUM: GAME cannot be written (C1) */
    if (gk && !sun && gg_choice_text(r, gv))
        names[n] = "GAME", vals[n++] = gv;
    for (int c = 0; c < r->nchoices && c < SS_MAX_CHOICES && n < MD_MAX_VALS - 1; c++)
    {
        const uint32_t cv = r->choice_val[c];
        /* F4z3 (7.2): a "dir up" row (a higher number is cheaper) offers the values above the game's */
        const bool take = !gk ? true : sun ? cv != gv : r->dir_up ? cv > gv : cv < gv;
        if (!take)
            continue;
        names[n] = g_md_gg_vtxt[r->bit][c], vals[n++] = cv;
        *lower = *lower || gk;
    }
    return n;
}
/* the plan of the next launch for a row (the switches and own choices as the menu has them now) */
static uint8_t md_gg_plan(const md_gg &g, const ss_row *r, uint32_t *v)
{
    ss_own own[SS3_NROWS];
    int n = 0;
    for (int b = 0; g.on && b < SS3_NROWS; b++)
        if (ss_bit_get(&g.pick_set, (unsigned)b))
            own[n].bit = (uint8_t)b, own[n].value = g.pick[b], n++;
    return ss_row_plan_ex(r, md_gg_level(g.preset), g.preset == 1, md_gg_flags(g), own, n, &g.skip,
                          g.live.allow && !g.keytest, v);
}
/* a member's row: its item, the pad's data, the value shown, and its help into h */
static void md_gg_member(const md_gg &g, int state, const ss_row *r, md_item &it, md_gg_row &gr, int &val, char *h,
                         size_t hn)
{
    const char *names[MD_MAX_VALS];
    uint32_t vals[MD_MAX_VALS];
    bool lower = false;
    const int n = md_gg_options(g, r, names, vals, &lower);
    it = md_item{};
    it.icon = MD_GG_ICONS[r->page];
    it.label = r->label;
    it.nvals = n;
    for (int j = 0; j < MD_MAX_VALS; j++)
        it.vals[j] = j < n ? names[j] : "";
    gr.bit = r->bit, gr.nopt = n;
    for (int j = 0; j < MD_MAX_VALS; j++)
        gr.opt[j] = j < n ? vals[j] : 0;
    val = 0;
    if (ss_bit_get(&g.pick_set, r->bit))
    {
        val = n; /* shown only: a value the row does not offer now (the file's, at or above the game's) */
        for (int j = 1; j < n; j++)
            if (vals[j] == g.pick[r->bit])
                val = j;
        if (val == n)
        {
            const char *c = nullptr;
            for (int k = 0; k < r->nchoices && k < SS_MAX_CHOICES; k++)
                if (r->choice_val[k] == g.pick[r->bit])
                    c = g_md_gg_vtxt[r->bit][k];
            it.vals[n] = c ? c : "?";
        }
    }
    /* line 1: the game's value and the current one - the first form that fits 848 px (a value far outside its
     * range prints as a long number) */
    const bool gk = md_gg_known(g.live.game_known, r->bit), nk = md_gg_known(g.live.now_known, r->bit);
    char gv[24] = "", nv[24] = "", l1[112] = "", held[48] = "";
    if (gk)
        md_gg_vname(gv, sizeof(gv), r, g.live.game[r->bit]);
    if (nk)
        md_gg_vname(nv, sizeof(nv), r, g.live.now[r->bit]);
    const int held_medium = md_gg_bit_of("DirectionalShadowQuality"), held_low = md_gg_bit_of("VolumetricsLightingQuality");
    const bool is_held = g.lightgfx && (r->bit == held_medium || r->bit == held_low); /* L11 */
    if (is_held)
        snprintf(held, sizeof(held), " Held at %s by Lighter shadows.", r->bit == held_medium ? "MEDIUM" : "LOW");
    for (int form = 0; form < 3; form++)
    {
        if (form == 0 && nk)
            snprintf(l1, sizeof(l1), "Game: %s. Now: %s.%s", gk ? gv : "not known yet", nv, held);
        else if (form <= 1)
            snprintf(l1, sizeof(l1), "Game: %s.%s", gk ? gv : "not known yet", held);
        else
            snprintf(l1, sizeof(l1), "%s", is_held ? held + 1 : "Game: ?");
        if (md_text_w(MF_HELP, l1, 0.f) <= (float)(MD_W - 2 * MD_L))
            break;
    }
    const char *full = nullptr, *l2 = nullptr;
    char l2b[96];
    if (state == MD_GG_S_OFF)
        it.greyed = true, full = MD_GG_OFF_HELP;
    else if (state == MD_GG_S_GGOFF)
        it.greyed = true, full = MD_GG_GGOFF_HELP;
    else if (state == MD_GG_S_PRO)
        it.greyed = true, l2 = MD_GG_PRO_LINE;
    else if (state == MD_GG_S_BIG)
        it.greyed = true, l2 = MD_GG_BIG_LINE;
    else if (!r->manual) /* small_cull_threshold (N12) */
        it.greyed = true, l2 = MD_GG_L2_NOTYET;
    else if (r->bit >= SS_NROWS && g.live.installed && g.live.ver == 2) /* F4z3 (7.2): the 45-row piece runs */
        it.greyed = true, l2 = MD_GG_L2_V2;
    else if (g.noblur && (r->bit == (uint8_t)md_gg_bit_of("MotionBlurLimit") || r->bit == (uint8_t)md_gg_bit_of("MotionBlurScale")))
        it.greyed = true, l2 = MD_GG_L2_NOBLUR;
    else if (g.nolensflare && r->bit == (uint8_t)md_gg_bit_of("LensFlaresScreenResDivExponent"))
        it.greyed = true, l2 = MD_GG_L2_NOLENS;
    else if (is_held) /* L11: the renderer reads the constants */
        it.greyed = true, l2 = MD_GG_L2_HELD;
    else if (state == MD_GG_S_SKIPPED)
        l2 = MD_GG_SKIPPED_LINE;
    else if (state == MD_GG_S_NEXT)
        l2 = MD_GG_NEXT_LINE;
    else if (state == MD_GG_S_RUNS0)
        full = MD_GG_RUNS0_HELP;
    else if (gk && g.live.game[r->bit] > r->max) /* n10: the piece leaves it alone */
    {
        it.greyed = true;
        snprintf(l2b, sizeof(l2b), "The game’s value %u is outside %s: left alone.", g.live.game[r->bit],
                 r->type == SS_T_QUALITY ? "0..3" : r->type == SS_T_BOOL ? "0..1" : "its range");
        l2 = l2b;
    }
    else if (gk && !lower)
        it.greyed = true, l2 = r->dir_up ? MD_GG_L2_LOWEST_UP : MD_GG_L2_LOWEST;
    else
    {
        /* M6.2: this launch's row against the next launch's; then what the piece did with it */
        uint32_t wv;
        const uint8_t wk = md_gg_plan(g, r, &wv), wop = (uint8_t)(wk >> 1);
        const uint8_t lop = (uint8_t)(g.live.tab_kind[r->bit] >> 1);
        const uint32_t lv = g.live.tab_val[r->bit];
        const bool written = ss_bit_get(&g.live.mask, r->bit);
        const bool lrow = !g.live.tab_ok || r->bit < (g.live.ver == 3 ? SS3_NROWS : SS_NROWS); /* in this launch's table */
        if (g.live.tab_ok && lrow && (lop != (wop ? wop : SS_OP_NOTE) || (wop > SS_OP_NOTE && lv != wv)))
            l2 = MD_GG_L2_NEXT;
        else if (wop == SS_OP_RAISE && !written && gk && wv < g.live.game[r->bit])
            l2 = MD_GG_L2_KEPT_UP; /* a "dir up" choice at or below the game's own: nothing to raise */
        else if (wop > SS_OP_NOTE && wop != SS_OP_RAISE && !written && gk && wv > g.live.game[r->bit])
            l2 = MD_GG_L2_KEPT; /* a choice at or above the game's own: nothing to lower */
        else if (wop > SS_OP_NOTE && written && nk &&
                 !(wop == SS_OP_LOWER ? g.live.now[r->bit] <= wv : wop == SS_OP_RAISE ? g.live.now[r->bit] >= wv
                   : wop == SS_OP_SET ? g.live.now[r->bit] == wv : true))
            l2 = MD_GG_L2_BACK;
    }
    if (!full && !l2) /* nothing to say about this row: what a change does */
    {
        const ss_row *pr = r->parent != SS_NO_BIT ? ss_row_by_bit(r->parent) : nullptr;
        if ((r->kind >> 1) == SS_OP_SET)
            l2 = MD_GG_L2_SUN;
        else if (r->tier == SS_TIER_B) /* F4z3 (7.3) */
            l2 = MD_GG_L2_UNTESTED;
        else if (r->bit == (uint8_t)md_gg_bit_of("LensFlaresScreenResDivExponent"))
            l2 = MD_GG_L2_LENS;
        else if (r->page > MD_GG_NSUB_V2)
            l2 = MD_GG_L2_LOWER;
        else if (g.gfxtab && md_gg_in_tab(r->bit))
            l2 = MD_GG_L2_TAB;
        else if (pr && md_gg_known(g.live.game_known, pr->bit) && g.live.game[pr->bit] != 4u) /* M5 */
            l2 = MD_GG_L2_CHILD;
        else
            l2 = MD_GG_L2_NEXT;
    }
    if (full)
        snprintf(h, hn, "%s", full);
    else
        snprintf(h, hn, "%s\n%s", l1, l2);
}
/* pages 5-9 from what the page knows (menu.inc: under the pad lock, like md_build_pages) */
static void md_build_gg_pages(const md_gg &g)
{
    static bool texts = false;
    if (!texts) /* the choices in capitals, once */
    {
        for (int i = 0; i < SS3_NROWS; i++)
            for (int c = 0; c < k_ss_rows[i].nchoices && c < SS_MAX_CHOICES; c++)
            {
                const char *s = k_ss_rows[i].choice[c];
                char *d = g_md_gg_vtxt[k_ss_rows[i].bit][c];
                size_t k = 0;
                for (; s && s[k] && k + 1 < sizeof(g_md_gg_vtxt[0][0]); k++)
                    d[k] = s[k] >= 'a' && s[k] <= 'z' ? (char)(s[k] - 32) : s[k];
                d[k] = 0;
            }
        texts = true;
    }
    g_md_gg_hset ^= 1;
    char(*const hb)[224] = g_md_gg_help[g_md_gg_hset];
    const int state = md_gg_state(g);
    const size_t HN = sizeof(g_md_gg_help[0][0]);
    /* pages 6-11 first: page 5's rows count their own choices */
    int own_on[MD_GG_NSUB] = {}, rows_on[MD_GG_NSUB] = {}, written_on[MD_GG_NSUB] = {};
    for (int sp = 1; sp <= MD_GG_NSUB; sp++)
    {
        const int page = MD_GG + sp;
        int n = 0;
        for (int i = 0; i < SS3_NROWS && n < MD_MAX_ITEMS; i++)
        {
            const ss_row *r = &k_ss_rows[i];
            if (r->page != sp || !md_gg_row_shown(g, r))
                continue;
            md_gg_member(g, state, r, g_md_rows[page][n], g_md_ggr[sp][n], g_md_gg_val[page][n],
                         hb[sp * MD_MAX_ITEMS + n], HN);
            g_md_rows[page][n].help = hb[sp * MD_MAX_ITEMS + n];
            g_md_rowid[page][n] = MD_GG_ID_BIT + r->bit;
            own_on[sp - 1] += ss_bit_get(&g.pick_set, r->bit);
            written_on[sp - 1] += ss_bit_get(&g.live.mask, r->bit);
            rows_on[sp - 1]++;
            n++;
        }
        g_md_rcount[page] = n;
    }
    /* page 5 */
    int n = 0, nown = 0;
    for (int i = 0; i < SS3_NROWS; i++) /* the rows shown (Reset takes only theirs) */
        nown += md_gg_row_shown(g, &k_ss_rows[i]) && ss_bit_get(&g.pick_set, k_ss_rows[i].bit);
    auto add = [&](int id, const char *icon, const char *label, int nv, const char *const *vals, int val) -> md_item & {
        md_item &it = g_md_rows[MD_GG][n];
        it = md_item{};
        it.icon = icon, it.label = label, it.nvals = nv;
        for (int j = 0; j < MD_MAX_VALS; j++)
            it.vals[j] = j < nv ? vals[j] : "";
        it.help = hb[n];
        g_md_ggr[0][n].bit = -1, g_md_ggr[0][n].nopt = nv;
        g_md_gg_val[MD_GG][n] = val;
        g_md_rowid[MD_GG][n] = id;
        n++;
        return it;
    };
    static const char *const ONOFF[2] = {"OFF", "ON"};
    {
        md_item &it = add(MD_GG_ID_ON, MD_GG_ICONS[0], "Game graphics", 2, ONOFF, g.on ? 1 : 0);
        it.greyed = state == MD_GG_S_OFF;
        snprintf(hb[n - 1], HN, "%s",
                 state == MD_GG_S_OFF     ? MD_GG_OFF_HELP
                 : state == MD_GG_S_RUNS0 ? MD_GG_RUNS0_HELP
                 : g.full && state == 1   ? MD_GG_ON_HELP_FULL1
                 : g.full && state == 5   ? MD_GG_ON_HELP_FULL5
                                          : MD_GG_ON_HELP[state]);
        if (g.vp_s_label) /* the VI-Patch page's R7: the entry wins, its line 2 */
        {
            char l1[128];
            const char *nl = strchr(hb[n - 1], '\n');
            snprintf(l1, sizeof(l1), "%.*s", nl ? (int)(nl - hb[n - 1]) : (int)strlen(hb[n - 1]), hb[n - 1]);
            snprintf(hb[n - 1], HN, "%s\nSkipped while VI-Patch's %s is on.", l1, g.vp_s_label);
        }
    }
    {
        const int p = g.preset >= 0 && g.preset < MD_GG_NPRESETS ? g.preset : 0;
        md_item &it = add(MD_GG_ID_PRESET, "★", "Graphics preset", MD_GG_NPRESETS, MD_GG_PRESETS, p);
        it.greyed = g.live.off || !g.live.allow; /* n10: not greyed with Game graphics OFF - the preset is its own */
        snprintf(hb[n - 1], HN, "%s",
                 g.live.off      ? MD_GG_OFF_HELP
                 : !g.live.allow ? MD_GG_PRESET_PRO_HELP
                 : p == 1 && !g.up_ok ? MD_GG_PRESET_X_OFF_HELP
                                      : MD_GG_PRESET_HELP[p]);
    }
    static const char *const SHORT[8] = {
        "OFF (/data/viceFx/ps5-fg-patch-seriess-off).", "Game graphics is OFF: every row greyed.", MD_GG_PRO_LINE,
        MD_GG_BIG_LINE, MD_GG_SKIPPED_LINE, MD_GG_NEXT_LINE, "The game’s start-up did not pass the hook this launch.",
        ""};
    for (int k = 0; k < (g.full ? MD_GG_NSUB : MD_GG_NSUB_V2); k++)
    {
        md_item &it = add(MD_GG_ID_SUB + k, MD_GG_ICONS[1 + k], MD_GG_SUBS[k], 0, nullptr, 0);
        if (k >= MD_GG_NSUB_V2) /* F4z3 (7.3): the full list's two pages */
        {
            it.greyed = g.live.installed && g.live.ver == 2;
            snprintf(hb[n - 1], HN, "%s\n%s",
                     k == MD_GG_NSUB_V2 ? "Texture limits and streaming." : "Motion blur shape, lens flares and test rows.",
                     it.greyed ? MD_GG_L2_V2 : MD_GG_L2_LOWER);
            continue;
        }
        char l2[96];
        if (state == MD_GG_S_NORMAL)
            snprintf(l2, sizeof(l2), "Written at this launch: %d of %d rows.", written_on[k], rows_on[k]);
        else
            snprintf(l2, sizeof(l2), "%s", SHORT[state]);
        snprintf(hb[n - 1], HN, "Own choices here: %d of %d rows.\n%s", own_on[k], rows_on[k], l2);
    }
    {
        md_item &it = add(MD_GG_ID_RESET, "↻", "Reset own choices", 0, nullptr, 0);
        it.greyed = g.live.off || g.file_big || !nown;
        if (g.live.off)
            snprintf(hb[n - 1], HN, "%s", MD_GG_OFF_HELP);
        else if (g.file_big)
            snprintf(hb[n - 1], HN, "/data/viceFx/ps5-fg-game-graphics.txt is over 32 KiB:\nnot used, not written. Make it shorter.");
        else if (!nown)
            snprintf(hb[n - 1], HN, "%s", g.full ? "No own choices in /data/viceFx/ps5-fg-game-graphics.txt.\nPick values on the pages above."
                                                 : "No own choices in /data/viceFx/ps5-fg-game-graphics.txt.\nPick values on the four pages above.");
        else
            snprintf(hb[n - 1], HN, "Takes the %d own choice%s out of the file; its other\nlines stay. Applies at the next launch.",
                     nown, nown == 1 ? "" : "s");
    }
    g_md_rcount[MD_GG] = n;
}
/* Circle on pages 5-9: the page it goes back to, and the row there (*row; -1: the first). Page 5 -> Upscaling's Game
 * graphics row, 6-9 -> the page 5 row that opened them. -1: not a Game graphics page. */
static int md_gg_back(int page, int *row)
{
    if (page == MD_GG)
        return *row = md_row_of(4, IT_GAMEGFX), 4;
    if (page > MD_GG && page < MD_GG + MD_GG_NPAGES)
        return *row = md_row_of(MD_GG, MD_GG_ID_SUB + page - MD_GG - 1), MD_GG;
    return -1;
}
/* left / right (d -1 / +1) on a value row of pages 5-9, in memory (menu.inc's pad; the worker writes the switches, the
 * menu thread the file): 0 nothing, 1 a switch row changed (Game graphics, Graphics preset), 2 an own choice changed.
 * A greyed row or one with a single value changes nothing; from a value shown only, an end of the list. */
static int md_gg_pick(md_gg &g, int page, int row, int d)
{
    if (page < MD_GG || page >= MD_GG + MD_GG_NPAGES || row < 0 || row >= g_md_rcount[page] || !d)
        return 0;
    const md_item &it = g_md_rows[page][row];
    const int n = it.nvals, cur = g_md_gg_val[page][row], id = g_md_rowid[page][row];
    if (n < 2 || it.greyed)
        return 0;
    const int next = cur < 0 || cur >= n ? (d > 0 ? 0 : n - 1) : (cur + n + d) % n;
    if (id == MD_GG_ID_ON)
        return g.on = next == 1, 1;
    if (id == MD_GG_ID_PRESET)
        return g.preset = next, 1;
    const int bit = id - MD_GG_ID_BIT;
    if (bit < 0 || bit >= SS3_NROWS)
        return 0;
    if (next == 0) /* PRESET: no own line */
        ss_bit_clr(&g.pick_set, (unsigned)bit);
    else
        ss_bit_set(&g.pick_set, (unsigned)bit), g.pick[bit] = g_md_ggr[page - MD_GG][row].opt[next];
    return 2;
}
/* Cross (or right) on an action row of page 5: 2 Reset own choices done (in memory), 3 go to page *to (a page row);
 * 0 nothing */
static int md_gg_action(md_gg &g, int page, int row, bool cross, int *to)
{
    if (page != MD_GG || row < 0 || row >= g_md_rcount[page] || g_md_rows[page][row].nvals)
        return 0;
    const int id = g_md_rowid[page][row];
    if (id >= MD_GG_ID_SUB && id < MD_GG_ID_SUB + MD_GG_NSUB)
        return *to = MD_GG + 1 + id - MD_GG_ID_SUB, 3;
    if (id == MD_GG_ID_RESET && cross && !g_md_rows[page][row].greyed)
    {
        ss_bits keep = {}; /* the rows shown lose their choices (B5; F4z3 6: a tier switched off keeps its own) */
        for (int b = 0; b < SS3_NROWS; b++)
            if (!md_gg_row_shown(g, &k_ss_rows[b]) && ss_bit_get(&g.pick_set, k_ss_rows[b].bit))
                ss_bit_set(&keep, k_ss_rows[b].bit);
        g.pick_set = keep;
        return 2;
    }
    return 0;
}
struct md_view
{
    int page; /* 0 the main page, 1 tuning, 2 game patches, 3 your XML patches, 4 upscaling, 5..11 Game graphics, 12 LOOK & WORLD,
               * 13 TRAINER, 14..17 its PLAYER, WEAPONS, VEHICLE, WORLD, 18 / 19 the VI-Patch page */
    int sel;
    int vals[MD_MAX_ITEMS]; /* the page's values, a row each */
    int real_fps, gen_fps;  /* < 0: still measuring */
    bool hdr;
};
#include "menu_tr.h" /* the Trainer page's rows (THIET-KE-TRAINER.md M4) */
#include "menu_lk.h" /* the ORIGINAL GAME SETTINGS page's rows (THIET-KE-VICETUNER-PORT.md 3.2-3.4) */
#include "wf_menu.h" /* the WINDYFILM page's rows (WindyFilm step 4) */
static inline const md_item *md_page_items(int page, int *count)
{
    if (wf_pg_of(page) >= 0)
    {
        /* the WindyFilm pages (wf_menu.h): built by md_build_wf_page (menu.inc wf_load, every press, wf_light_poll) */
        const wf_pg_rows &P = g_wf_pg[wf_pg_of(page)];
        *count = g_wf_built ? P.n : 0;
        return P.it;
    }
    if (page == MD_TR)
    {
        *count = g_tr_items[0].label ? g_tr_count : 0; /* built by md_build_tr_page (trainer.inc at the start) */
        return g_tr_items;
    }
    if (MD_TR_IS_SUB(page)) /* its four pages, built with it */
    {
        *count = g_tr_items[0].label ? TR_SUB_NROWS[page - MD_TRP] + (page == MD_TRO && g_tr_light_shown ? 1 : 0) : 0;
        return g_tr_sub_items[page - MD_TRP];
    }
    if (page == MD_LK)
    {
        *count = g_lk_items[0].label ? g_lk_count : 0; /* built by md_build_lk_page (menu_lk.inc at the start) */
        return g_lk_items;
    }
    if (page == 3 || page == MD_VP || page == MD_VPG) /* built at run time (mx_build_rows, md_vp_build) */
    {
        *count = g_md_xcount;
        return g_md_xitems;
    }
    const int p = page >= 0 && page < MD_PAGES ? page : 0;
    *count = g_md_rcount[p];
    return g_md_rows[p];
}

/* ---- small maths without libm ---- */
struct md_rgb
{
    float r, g, b;
};
/* the "Vice City" look (ps5-fsr4-lite THIET-KE-VICEUI.md, after the ViceFX logo): a dusk sky and a sea in the panel's
 * body, a striped setting sun and two palms in the header, hot pink and cyan neon, the title VICEFX. The fork's builds
 * only: with 0 (every build but the F4 one, PC menu_preview.cpp included) the menu is upstream's, texel for texel.
 * Layout, rows, fonts and hit areas are the same in both. */
#ifndef MD_VICE
#define MD_VICE G6_FSR4_F4
#endif
#if MD_VICE
static const md_rgb MD_MAG = {255, 63, 164}, MD_CYAN = {95, 240, 255}, MD_VIOLET = {255, 46, 136};
static const md_rgb MD_SUN0 = {255, 228, 107}, MD_SUN1 = {255, 138, 61}, MD_SUN2 = {255, 46, 136}; /* top to bottom */
static const md_rgb MD_PALM = {13, 5, 24};
#define MD_HZ (MD_INSET + 252) /* the horizon (canvas y 286): the header's hairline; the sky above, the sea below */
#else
static const md_rgb MD_MAG = {255, 47, 214}, MD_CYAN = {46, 230, 255}, MD_VIOLET = {150, 90, 255};
#endif
static const md_rgb MD_WHITE = {255, 255, 255};

static inline float md_clip01(float v)
{
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
static inline float md_abs(float v)
{
    return v < 0.f ? -v : v;
}
static inline float md_max(float a, float b)
{
    return a > b ? a : b;
}
static inline float md_min(float a, float b)
{
    return a < b ? a : b;
}
static inline float md_sqrt(float v)
{
    return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(v)));
}
/* e^x for x <= 0 (0 below -30): 2^(x log2 e), a degree-5 polynomial for the fraction */
static inline float md_exp(float x)
{
    if (x < -30.f)
        return 0.f;
    const float t = x * 1.44269504f;
    int i = (int)t;
    if ((float)i > t)
        i--;
    const float f = t - (float)i;
    const float p =
        1.f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * (0.00961813f + f * 0.00133336f))));
    union
    {
        uint32_t u;
        float v;
    } s;
    s.u = (uint32_t)(i + 127) << 23;
    return p * s.v;
}
static inline md_rgb md_mix(md_rgb a, md_rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
/* the canvas being drawn: the menu's (MD_W x MD_H) or the stats overlay's (MS_W x MS_H); one drawing thread */
static int g_md_cw = MD_W, g_md_ch = MD_H;
/* signed distance to a rounded rectangle (centre, half extents, corner radius) */
static inline float md_sd_rrect(float px, float py, float cx, float cy, float hw, float hh, float r)
{
    const float qx = md_abs(px - cx) - (hw - r), qy = md_abs(py - cy) - (hh - r);
    const float ox = md_max(qx, 0.f), oy = md_max(qy, 0.f);
    return md_sqrt(ox * ox + oy * oy) + md_min(md_max(qx, qy), 0.f) - r;
}
/* the border gradient: magenta top-left -> violet -> cyan bottom-right (MD_VICE: the sun's orange -> hot pink -> cyan) */
static inline md_rgb md_grad(float px, float py)
{
    const float t = md_clip01(px / (float)g_md_cw * 0.55f + py / (float)g_md_ch * 0.45f);
#if MD_VICE
    return t < 0.5f ? md_mix(MD_SUN1, MD_VIOLET, t / 0.5f) : md_mix(MD_VIOLET, MD_CYAN, (t - 0.5f) / 0.5f);
#else
    return t < 0.5f ? md_mix(MD_MAG, MD_VIOLET, t / 0.5f) : md_mix(MD_VIOLET, MD_CYAN, (t - 0.5f) / 0.5f);
#endif
}
/* the panel body's colour on a canvas row (one colour a row: md_render fills a row's inside in one run). MD_VICE: the
 * dusk sky above the horizon (#120624 -> #3d1158 at 55 % -> {138, 28, 104}, 3/4 of the way to #a3206f, so the chips
 * keep a dark ground), the sea below it (#2a0c3f -> #07061a at the panel's foot); the step is under the hairline */
static inline md_rgb md_body(float py)
{
#if MD_VICE
    if (py < (float)MD_HZ)
    {
        const float t = md_clip01((py - MD_INSET) / (float)(MD_HZ - MD_INSET));
        return t < 0.55f ? md_mix(md_rgb{18, 6, 36}, md_rgb{61, 17, 88}, t / 0.55f)
                         : md_mix(md_rgb{61, 17, 88}, md_rgb{138, 28, 104}, (t - 0.55f) / 0.45f);
    }
    return md_mix(md_rgb{42, 12, 63}, md_rgb{7, 6, 26}, md_clip01((py - MD_HZ) / (float)(MD_H - MD_INSET - MD_HZ)));
#else
    return md_mix(md_rgb{27, 15, 51}, md_rgb{10, 18, 34}, py / MD_H);
#endif
}

/* ---- the canvas: MD_W x MD_H, premultiplied RGBA, 0..65535 = 0..1 ---- */
static inline void md_over(uint16_t *c, md_rgb k, float a)
{
    if (!(a > 0.0004f))
        return;
    if (a > 1.f)
        a = 1.f;
    const float s = a * (65535.f / 255.f), t = 1.f - a;
    c[0] = (uint16_t)(k.r * s + (float)c[0] * t + 0.5f);
    c[1] = (uint16_t)(k.g * s + (float)c[1] * t + 0.5f);
    c[2] = (uint16_t)(k.b * s + (float)c[2] * t + 0.5f);
    c[3] = (uint16_t)(a * 65535.f + (float)c[3] * t + 0.5f);
}
static inline uint16_t *md_px(uint16_t *cv, int x, int y)
{
    return cv + ((size_t)y * (size_t)g_md_cw + (size_t)x) * 4u;
}
static inline void md_box(int &x0, int &y0, int &x1, int &y1)
{
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > g_md_cw)
        x1 = g_md_cw;
    if (y1 > g_md_ch)
        y1 = g_md_ch;
}

/* ---- text ---- */
static uint32_t md_utf8(const char *&s)
{
    const uint8_t c = (uint8_t)*s++;
    if (c < 0x80)
        return c;
    int more = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
    uint32_t cp = more == 1 ? (c & 0x1Fu) : more == 2 ? (c & 0x0Fu) : (c & 0x07u);
    while (more-- > 0 && (*s & 0xC0) == 0x80)
        cp = (cp << 6) | ((uint8_t)*s++ & 0x3Fu);
    return cp;
}
static const mf_glyph *md_glyph(int font, uint32_t cp)
{
    const mf_font &f = g_mf_fonts[font];
    for (uint32_t i = f.first; i < (uint32_t)f.first + f.count; i++)
        if (g_mf_glyphs[i].cp == cp)
            return &g_mf_glyphs[i];
    return nullptr;
}
/* a character of a line: the menu's own glyph, or the language pack's (menu_lang.h), whose size may be another one: *dy
 * puts it on the font's baseline (DejaVu's ascender, 0.928 of its size) */
static const mf_glyph *md_glyph_any(int font, uint32_t cp, float *dy)
{
    *dy = 0.f;
    const mf_glyph *g = md_glyph(font, cp);
    int px = 0;
    if (!g && (g = lang_glyph(g_mf_fonts[font].px, cp, &px)) != nullptr)
        *dy = 0.928f * (float)(g_mf_fonts[font].px - px);
    return g;
}
/* a line's width as it is written: advances plus the letter spacing between them */
static float md_line_w(int font, const char *s, float sp)
{
    float w = 0.f, dy;
    int n = 0;
    while (*s && *s != '\n')
    {
        const mf_glyph *g = md_glyph_any(font, md_utf8(s), &dy);
        if (g)
            w += g->adv, n++;
    }
    return w + (n > 1 ? sp * (float)(n - 1) : 0.f);
}
/* a string's width in the menu's language (one line) */
static float md_text_w(int font, const char *s, float sp)
{
    char line[LANG_LINE];
    return md_line_w(font, md_tr(s, line, sizeof(line)), sp);
}
/* s in the menu's language if it fits w px (one line, no letter spacing), else its start with "..." in out (cut between
 * characters) */
static const char *md_fit(int font, const char *s, float w, char *out, size_t cap)
{
    char line[LANG_LINE];
    if (md_text_w(font, s, 0.f) <= w)
        return s; /* md_text puts it in the language again */
    s = md_tr(s, line, sizeof(line));
    size_t n = strlen(s);
    while (n > 0)
    {
        do /* back to a character's first byte */
            n--;
        while (n > 0 && ((unsigned char)s[n] & 0xc0) == 0x80);
        if (n + 4 > cap)
            continue;
        memcpy(out, s, n);
        memcpy(out + n, "...", 4);
        if (md_line_w(font, out, 0.f) <= w)
            return out;
    }
    return "...";
}
/* a row's label in capitals, as the values and titles are (2026-12-03: every text of the menu but the two help lines
 * is in capitals). ASCII letters only: the bytes of a longer UTF-8 character are left as they are. Rows built at run
 * time (presets, the players' XML patches) come through here too. */
static const char *md_caps(const char *s, char *out, size_t cap)
{
    size_t i = 0;
    for (; s[i] && i + 1 < cap; i++)
        out[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
    out[i] = 0;
    return out;
}
enum
{
    MD_PLAIN,
    MD_TITLE_GRAD /* white -> pink downwards (the title; MD_VICE: a paler pink, the logo's word) */
};
static float g_md_text_a = 1.f; /* text opacity (md_stext's shadow) */
static void md_glyph_blit(uint16_t *cv, const mf_glyph *g, int ox, int oy, md_rgb k, int style)
{
    const uint8_t *const bits = lang_bits(g, g_mf_bits);
    for (int j = 0; j < g->h; j++)
    {
        const int y = oy + g->yoff + j;
        if (y < 0 || y >= g_md_ch)
            continue;
        md_rgb kk = k;
        if (style == MD_TITLE_GRAD)
            kk = md_mix(MD_WHITE, MD_VICE ? md_rgb{255, 194, 230} : md_rgb{255, 170, 235},
                        md_clip01(((float)y + 0.5f - (MD_INSET + 50)) / 80.f));
        for (int i = 0; i < g->w; i++)
        {
            const int x = ox + g->xoff + i;
            if (x < 0 || x >= g_md_cw)
                continue;
            const uint32_t n = (uint32_t)(j * g->w + i);
            const uint32_t v = (bits[n >> 1] >> ((n & 1u) * 4u)) & 15u;
            if (v)
                md_over(md_px(cv, x, y), kk, (float)v * (g_md_text_a / 15.f));
        }
    }
}
/* one line of text, in the menu's language, with its pen at (x, y) (left, ascender); returns the pen's end */
static float md_text(uint16_t *cv, int font, float x, float y, const char *s, md_rgb k, float sp, int style = MD_PLAIN)
{
    char line[LANG_LINE];
    const char *const from = s;
    s = md_tr(s, line, sizeof(line));
    LANG_DRAWN(from, s);
    (void)from;
    float pen = x, dy;
    while (*s && *s != '\n')
    {
        const mf_glyph *g = md_glyph_any(font, md_utf8(s), &dy);
        if (!g)
            continue;
        if (g->w)
            md_glyph_blit(cv, g, (int)(pen + 0.5f), (int)(y + dy + 0.5f), k, style);
        pen += g->adv + sp;
    }
    return pen;
}
static void md_image(uint16_t *cv, const mf_image &im, int x, int y, md_rgb k, float amul)
{
    for (int j = 0; j < im.h; j++)
    {
        const int py = y + im.yoff + j;
        if (py < 0 || py >= g_md_ch)
            continue;
        for (int i = 0; i < im.w; i++)
        {
            const int px = x + im.xoff + i;
            const uint8_t v = im.a[j * im.w + i];
            if (v && px >= 0 && px < g_md_cw)
                md_over(md_px(cv, px, py), k, (float)v * (amul / 255.f));
        }
    }
}

/* ---- shapes ---- */
static void md_dot(uint16_t *cv, float cx, float cy, md_rgb k, float r)
{
    int x0 = (int)(cx - r - 2), y0 = (int)(cy - r - 2), x1 = (int)(cx + r + 3), y1 = (int)(cy + r + 3);
    md_box(x0, y0, x1, y1);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
        {
            const float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
            md_over(md_px(cv, x, y), k, md_clip01(r + 0.5f - md_sqrt(dx * dx + dy * dy)));
        }
}
/* a horizontal hairline at y (anti-aliased over w px), between x0 and x1 (exclusive, pixel centres) */
static void md_hline(uint16_t *cv, float yl, float w, float xa, float xb, md_rgb k, float amul, bool grad)
{
    int x0 = (int)xa, y0 = (int)(yl - w - 1), x1 = (int)xb + 1, y1 = (int)(yl + w + 2);
    md_box(x0, y0, x1, y1);
    for (int y = y0; y < y1; y++)
    {
        const float a = md_clip01(1.f - md_abs((float)y + 0.5f - yl) / w) * amul;
        if (a <= 0.f)
            continue;
        for (int x = x0; x < x1; x++)
        {
            const float px = (float)x + 0.5f;
            if (px > xa && px < xb)
                md_over(md_px(cv, x, y), grad ? md_grad(px, (float)y + 0.5f) : k, a);
        }
    }
}
/* a rounded "pill" shape: outer glow (glow_a * e^(-d / glow_r)), fill, stroke - each optional (0) */
static void md_capsule(uint16_t *cv, float cx, float cy, float hw, float hh, float r, md_rgb k, float glow_a,
                       float glow_r, float fill_a, float stroke_a, float stroke_w)
{
    const float m = glow_a > 0.f ? glow_r * 7.f : 3.f;
    int x0 = (int)(cx - hw - m), y0 = (int)(cy - hh - m), x1 = (int)(cx + hw + m + 1), y1 = (int)(cy + hh + m + 1);
    md_box(x0, y0, x1, y1);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
        {
            const float d = md_sd_rrect((float)x + 0.5f, (float)y + 0.5f, cx, cy, hw, hh, r);
            uint16_t *c = md_px(cv, x, y);
            if (glow_a > 0.f && d > 0.f)
                md_over(c, k, glow_a * md_exp(-d / glow_r));
            if (fill_a > 0.f)
                md_over(c, k, md_clip01(0.5f - d) * fill_a);
            if (stroke_a > 0.f)
                md_over(c, k, md_clip01(1.f - md_abs(d + stroke_w) / stroke_w) * stroke_a);
        }
}

#if MD_VICE
/* ---- the Vice City header (MD_VICE): stars, the setting sun, two palms - drawn procedurally, no bitmap ---- */
/* the setting sun: a disc of radius r centred (cx, cy), cut at the horizon yh (nothing at or below it), yellow ->
 * orange -> pink downwards, four stripes cut out of its lower part (wider towards the horizon), a pink glow around it
 * up to 64 px out, never right of the panel's border */
static void md_vice_sun(uint16_t *cv, float cx, float cy, float r, float yh)
{
    static const float k_stripe[4][2] = {{-0.50f, -0.46f}, {-0.36f, -0.30f}, {-0.21f, -0.13f}, {-0.04f, 0.06f}};
    const md_rgb GLOW = {255, 79, 139};
    const float m = 64.f;
    int x0 = (int)(cx - r - m), y0 = (int)(cy - r - m), x1 = (int)(cx + r + m + 1), y1 = (int)yh;
    md_box(x0, y0, x1, y1);
    if (x1 > MD_W - MD_INSET - 4)
        x1 = MD_W - MD_INSET - 4;
    for (int y = y0; y < y1; y++)
    {
        /* the fill by the row's height in the visible part; v: the row from the centre, in radii */
        const float py = (float)y + 0.5f, v = (py - cy) / r, g = md_clip01((py - (cy - r)) / (yh - (cy - r)));
        const md_rgb k = g < 0.5f ? md_mix(MD_SUN0, MD_SUN1, g / 0.5f) : md_mix(MD_SUN1, MD_SUN2, (g - 0.5f) / 0.5f);
        bool cut = false;
        for (int i = 0; i < 4; i++)
            cut = cut || (v >= k_stripe[i][0] && v < k_stripe[i][1]);
        for (int x = x0; x < x1; x++)
        {
            const float dx = (float)x + 0.5f - cx, dy = py - cy;
            const float d = md_sqrt(dx * dx + dy * dy) - r; /* < 0 inside the disc */
            if (d > m)
                continue;
            uint16_t *c = md_px(cv, x, y);
            if (d > 0.f)
                md_over(c, GLOW, 0.50f * md_exp(-d / 16.f));
            else if (cut) /* a stripe: the glow's colour, the sky through it */
                md_over(c, GLOW, 0.42f);
            if (!cut)
                md_over(c, k, md_clip01(0.5f - d));
        }
    }
}
/* a blade - a frond or a trunk: the area between two parabolas along its main axis (x, or y if vert), from the origin
 * to (ex, ey). Edge A: the chord + ha 4t(1-t); edge B: the chord + wa (1-t) + wb t + hb 4t(1-t). In palm units. */
struct md_blade
{
    uint8_t vert;
    float ex, ey, wa, wb, ha, hb;
};
/* blade b from (ox, oy), s px a palm unit, mirrored when mx is -1, in colour k, opaque, cut at the horizon yh;
 * anti-aliased across the blade only */
static void md_vice_blade(uint16_t *cv, float ox, float oy, float s, float mx, const md_blade &b, md_rgb k, float yh)
{
    const float eu = (b.vert ? b.ey : b.ex * mx) * s, ev = (b.vert ? b.ex * mx : b.ey) * s, sg = b.vert ? mx : 1.f;
    const float u0 = b.vert ? oy : ox, v0 = b.vert ? ox : oy;
    const float wa = b.wa * s * sg, wb = b.wb * s * sg, ha = b.ha * s * sg, hb = b.hb * s * sg;
    const int ulim = b.vert ? (int)md_min((float)g_md_ch, yh) : g_md_cw;
    const int vlim = b.vert ? g_md_cw : (int)md_min((float)g_md_ch, yh);
    int i0 = (int)md_min(u0, u0 + eu), i1 = (int)md_max(u0, u0 + eu) + 1;
    if (i0 < 0)
        i0 = 0;
    if (i1 > ulim)
        i1 = ulim;
    for (int i = i0; i < i1; i++)
    {
        const float t = md_clip01(((float)i + 0.5f - u0) / eu), q = 4.f * t * (1.f - t);
        const float a = v0 + ev * t + ha * q, bb = v0 + ev * t + wa * (1.f - t) + wb * t + hb * q;
        const float lo = md_min(a, bb), hi = md_max(a, bb);
        for (int j = (int)lo; j <= (int)hi; j++)
        {
            if (j < 0 || j >= vlim)
                continue;
            const float cov = md_min((float)j + 1.f, hi) - md_max((float)j, lo);
            md_over(b.vert ? md_px(cv, j, i) : md_px(cv, i, j), k, cov);
        }
    }
}
/* a palm with its crown at (ox, oy): six fronds and a trunk down to the horizon yh, its foot lean * mx px beside the
 * crown; s px a palm unit, mx -1 mirrors it. The fronds are the ViceFX logo's left palm (native/tools/vicefx/logo.svg)
 * measured from its paths, in logo pixels from the crown: tip (ex, ey), width at the crown wa, the edges' sags ha, hb
 * (negative: arched upwards). The trunk: 7 units wide at the crown, 13 at the foot, bowed by 35 % of its lean. */
static void md_vice_palm(uint16_t *cv, float ox, float oy, float s, float mx, float lean, float yh)
{
    static const md_blade k_frond[6] = {
        {0, -106, -16, 8, 0, -22, -13}, {1, 4, -102, 6, 0, -21, -10}, {0, 110, -24, 8, 0, -24, -11},
        {0, -96, 44, 8, 0, -18, -11},   {0, 86, 42, 8, 0, -15, -8},   {0, 88, -72, 8, 0, -13.5f, -7}};
    const md_blade trunk = {1, lean / s, (yh - oy) / s, 7, 13, -lean * 0.35f / s, -lean * 0.35f / s};
    md_vice_blade(cv, ox - 3.5f * s * mx, oy, s, mx, trunk, MD_PALM, yh);
    for (int i = 0; i < 6; i++)
        md_vice_blade(cv, ox, oy, s, mx, k_frond[i], MD_PALM, yh);
}
/* the header's scene, right of the title (it ends at x 448) and above the horizon, behind the header's texts: seven
 * stars, the sun (x 720..944, its top at y 162: right of the subtitle, which ends by x 699, and of the chips, by x 713;
 * under the sparkle, whose ink ends at y 148), a large palm right of it and a small mirrored one left of it */
static void md_vice_scene(uint16_t *cv)
{
    static const short k_star[7][3] = {{520, 66, 50}, {606, 104, 38}, {668, 58, 55}, {744, 96, 34},
                                       {800, 62, 45}, {948, 132, 42}, {566, 150, 30}}; /* x, y, alpha % */
    for (int i = 0; i < 7; i++) /* a texel, and half as much right of it and under it */
    {
        const int x = k_star[i][0], y = k_star[i][1];
        md_over(md_px(cv, x, y), MD_WHITE, (float)k_star[i][2] / 100.f);
        md_over(md_px(cv, x + 1, y), MD_WHITE, (float)k_star[i][2] / 200.f);
        md_over(md_px(cv, x, y + 1), MD_WHITE, (float)k_star[i][2] / 200.f);
    }
    const float sx = MD_W - MD_INSET - 158, hz = (float)MD_HZ;
    md_vice_sun(cv, sx, hz - 12.f, 112.f, hz);
    md_vice_palm(cv, sx + 80.f, hz - 88.f, 0.54f, 1.f, 30.f, hz);
    md_vice_palm(cv, sx - 62.f, hz - 48.f, 0.34f, -1.f, -14.f, hz);
}
#endif

/* a pill that says "nothing" is drawn grey: OFF, UNAVAILABLE, and the Lens row's "NONE, ROUND BOKEH" (PCTAB P10,
 * wf_menu.h WFL_NONE_NAMES: the PC's words for no lens) */
static inline bool md_pill_off(const char *s)
{
    return strcmp(s, "OFF") == 0 || strcmp(s, "UNAVAILABLE") == 0 || strcmp(s, "NONE, ROUND BOKEH") == 0;
}
/* ---- the menu ---- */
static void md_render(uint16_t *cv, const md_view &v)
{
    /* the panel, in one pass from transparent: outer glow, translucent body, top sheen, gradient border */
    g_md_cw = MD_W, g_md_ch = MD_H;
    const float cx = MD_W / 2.f, cy = MD_H / 2.f, hw = MD_W / 2.f - MD_INSET, hh = MD_H / 2.f - MD_INSET;
    for (int y = 0; y < MD_H; y++)
    {
        const float py = (float)y + 0.5f;
        const md_rgb body = md_body(py);
        const float sheen = md_clip01(1.f - (py - MD_INSET) / 220.f) * 0.05f;
        /* well inside the border (d < -3.5: no glow, no stroke) a row is one colour: worked out once */
        uint16_t in[4] = {0, 0, 0, 0};
        md_over(in, body, 0.88f);
        md_over(in, MD_WHITE, sheen);
        uint16_t *const row = md_px(cv, 0, y);
        /* the pixel at x, unless it is well inside the border (d < -3.5): then false and nothing written */
        auto edge = [&](int x) {
            const float px = (float)x + 0.5f;
            const float d = md_sd_rrect(px, py, cx, cy, hw, hh, MD_RAD);
            if (d < -3.5f)
                return false;
            uint16_t *c = row + 4 * x;
            c[0] = c[1] = c[2] = c[3] = 0;
            if (d > 100.f)
                return true;
            const md_rgb gr = md_grad(px, py);
            if (d > 0.f)
                md_over(c, gr, 0.55f * md_exp(-d / 11.f));
            const float inside = md_clip01(0.5f - d);
            if (inside > 0.f)
            {
                md_over(c, body, inside * 0.88f);
                md_over(c, MD_WHITE, inside * sheen);
            }
            md_over(c, gr, md_clip01(1.f - md_abs(d + 1.5f) / 1.5f));
            return true;
        };
        /* the panel is convex, so a row's inside is one run: the edge pixels from the left and from the right up to it,
         * then the run in one colour (V0.9 TEST 10: the distance was worked out for all 1.2 M pixels on every redraw,
         * about half of the menu's drawing time - the picture is the same) */
        int x0 = 0;
        while (x0 < MD_W && edge(x0))
            x0++;
        if (x0 == MD_W)
            continue;
        int x1 = MD_W - 1;
        while (x1 > x0 && edge(x1))
            x1--;
        for (int x = x0; x <= x1; x++)
            memcpy(row + 4 * x, in, 8);
    }

    /* header: title, subtitle, sparkle */
    const float L = MD_L;
#if MD_VICE /* the scene behind the texts; the fork's name over a hot pink shadow 3 px down right */
    md_vice_scene(cv);
    md_text(cv, MF_TITLE, L + 3, MD_INSET + 37, "VICEFX", md_rgb{255, 46, 136}, 3.f);
    md_text(cv, MF_TITLE, L, MD_INSET + 34, "VICEFX", MD_WHITE, 3.f, MD_TITLE_GRAD);
#else
    md_text(cv, MF_TITLE, L, MD_INSET + 34, "FRAME GEN", MD_WHITE, 3.f, MD_TITLE_GRAD);
#endif
    md_text(cv, MF_SUB, L + 2, MD_INSET + 136,
            v.page == MD_TR ? "TRAINER"
            : MD_TR_IS_SUB(v.page) ? TR_SUB_TITLES[v.page - MD_TRP]
            : v.page == MD_LK ? "ORIGINAL GAME SETTINGS" /* DESIGN-GAMEBLOOM-1219 D1, both builds */
            : v.page == MD_WF ? "WINDYLIGHTING" /* owner 12-17: the film and the lighting (wf_menu.h WF_R_LIGHT) */
            : v.page == MD_WA ? "ADVANCED · FILM" /* the PC's Advanced page, its film half (wf_menu.h) */
            : v.page == MD_WL ? "ADVANCED · LENS" /* ... its lens half */
            : v.page == MD_WX ? "ADVANCED · EXTRA" /* LENSFX: the PC's Extra effects */
            : v.page == MD_WC ? "ADVANCED · CARS"  /* car gloss: the PC's section Cars */
            : v.page >= MD_GG && v.page < MD_GG + MD_GG_NPAGES ? MD_GG_TITLES[v.page - MD_GG]
            : v.page == MD_VP                      ? "VI-PATCH"
            : v.page == MD_VPG                     ? g_md_vp_title[g_md_vp_tset & 1]
            : v.page == 4                          ? "UPSCALING"
            : v.page == 3 ? "XML PATCHES" /* VI-Patch above the generic list (THIET-KE-VIPATCH-MENU.md 1.1) */
            : v.page == 2 ? "GAME PATCHES"
            : v.page == 1 ? "TUNING"
                          : G6_FSR4_F4 ? "GITHUB.COM/WINDYSTRIFE" /* F4 builds (the owner's, 2026-12-04) */
                                       : "PS5-MVFG  ·  " MD_VERSION,
            MD_VICE ? md_rgb{111, 243, 255} : MD_MAG, 7.f); /* Vice: the logo's cyan (hot pink: 4.7:1 on the sky) */
    const int sx = MD_W - MD_INSET - 150, sy = MD_INSET + 26;
    md_image(cv, g_mf_glow, sx, sy, MD_MAG, 0.9f);
    md_text(cv, MF_SPARK, (float)sx, (float)sy, "✦", MD_VICE ? md_rgb{111, 243, 255} : md_rgb{255, 120, 230}, 0.f);

    /* status chips: real fps, generated fps, the output format */
    {
        const float y = MD_INSET + 196;
        char s[32];
        float x = L;
        md_dot(cv, x + 8, y + 15, MD_CYAN, 7);
        if (v.real_fps >= 0)
            snprintf(s, sizeof(s), "%d REAL", v.real_fps);
        else
            snprintf(s, sizeof(s), "-- REAL");
        x = md_text(cv, MF_STAT, x + 26, y, s, md_rgb{200, 230, 245}, 2.f) + 44.f;
        md_dot(cv, x + 8, y + 15, MD_MAG, 7);
        if (v.gen_fps >= 0)
            snprintf(s, sizeof(s), "%d GEN", v.gen_fps);
        else
            snprintf(s, sizeof(s), "-- GEN");
        x = md_text(cv, MF_STAT, x + 26, y, s, md_rgb{245, 205, 235}, 2.f) + 56.f;
        md_text(cv, MF_STAT, x, y, v.hdr ? "HDR 10-BIT" : "SDR 8-BIT",
                MD_VICE ? md_rgb{196, 190, 222} : md_rgb{150, 158, 190}, 2.f); /* Vice: lighter, on the brighter sky */
    }
#if MD_VICE /* the horizon: one pink-white line almost edge to edge */
    md_hline(cv, MD_HZ, 1.4f, MD_INSET + 14, MD_W - MD_INSET - 14, md_rgb{255, 154, 208}, 0.8f, false);
#else
    md_hline(cv, MD_INSET + 252, 1.2f, L - 10, MD_W - L + 10, MD_WHITE, 0.7f, true);
#endif

    /* the rows (nine fit at 72 px a row, eight at 80, seven at 90, six at the mock-up's 98) */
    int count = 0;
    const md_item *items = md_page_items(v.page, &count);
    if (count > MD_MAX_ITEMS)
        count = MD_MAX_ITEMS;
    const float row_h = count > 9 ? 64.f : count > 8 ? 72.f : count > 7 ? 80.f : count > 6 ? 90.f : (float)MD_ROW_H;
    for (int i = 0; i < count; i++)
    {
        const md_item &it = items[i];
        const float ry = MD_Y0 + (float)i * row_h, rc = ry + row_h / 2.f;
        const bool sel = i == v.sel;
        if (sel) /* a glowing magenta capsule */
        {
            const float chw = MD_W / 2.f - MD_INSET - 22, chh = row_h / 2.f - 8, cr = (row_h - 16) / 2.f;
            md_capsule(cv, MD_W / 2.f, rc, chw, chh, cr, MD_MAG, 0.45f, 8.f, 0.f, 0.f, 1.f);
            md_capsule(cv, MD_W / 2.f, rc, chw, chh, cr, MD_MAG, 0.f, 1.f, 0.16f, 1.f, 1.f);
        }
        else if (i < count - 1) /* separators */
            md_hline(cv, ry + row_h, 0.8f, L, MD_W - L, MD_WHITE, 0.07f, false);
#if MD_VICE /* the selected row's icon yellow, as the sun: one more mark of it */
        const md_rgb ic = sel ? MD_SUN0 : (i % 2 == 0 ? md_rgb{111, 243, 255} : md_rgb{255, 140, 200});
#else
        const md_rgb ic = sel ? MD_MAG : (i % 2 == 0 ? md_rgb{120, 200, 255} : md_rgb{200, 140, 255});
#endif
        md_text(cv, MF_ICON, L + 4, rc - 30, it.icon, ic, 0.f);
        const int lf = sel ? MF_ROWB : MF_ROW;
        const md_rgb lc = it.greyed ? md_rgb{120, 126, 150} : sel ? MD_WHITE : md_rgb{226, 230, 242};
        const float rx_end = MD_W - L + 6, lx = L + 82;
        char cut[128], caps[128];
        const char *const label = md_caps(it.label, caps, sizeof(caps));
        if (!it.nvals)
        {
            const bool chev = !it.info && strcmp(it.icon, "←") != 0; /* "Back" and information rows have none */
            md_text(cv, lf, lx, rc - 26, md_fit(lf, label, rx_end - (chev ? 48.f : 0.f) - lx, cut, sizeof(cut)), lc,
                    0.f);
            if (chev)
                md_text(cv, MF_CHEV, rx_end - 28, rc - 34, "›", md_rgb{220, 226, 240}, 0.f);
            continue;
        }
        int vi = v.vals[i];
        const bool shown_only = vi == it.nvals && vi < MD_MAX_VALS && it.vals[vi] && it.vals[vi][0];
        if (vi < 0 || (vi >= it.nvals && !shown_only))
            vi = 0;
        const char *s = it.vals[vi] ? it.vals[vi] : "";
        const bool on = !shown_only && !it.greyed && !md_pill_off(s);
        const md_rgb col = on ? MD_CYAN : md_rgb{138, 144, 168};
        const float tw = md_text_w(MF_PILL, s, 2.f);
        float pw = (float)(int)(tw + 70.f + (sel ? 36.f : 0.f));
        if (pw < 150.f)
            pw = 150.f;
        /* a long name stays whole on its selected row (V0.10 TEST 2: "Story Mode Weather Fix"): the regular face in place
         * of the bold one, and the selected pill only as wide as its knob and value need. Rows that fit are as before. */
        int lfw = lf;
        if (sel && md_text_w(lf, label, 0.f) > rx_end - pw - 20.f - lx)
        {
            lfw = MF_ROW;
            const float need = md_text_w(MF_ROW, label, 0.f);
            if (need > rx_end - pw - 20.f - lx)
                pw = (float)(int)md_max(tw + 82.f, rx_end - 20.f - lx - need);
        }
        const float pcx = rx_end - pw / 2.f;
        md_text(cv, lfw, lx, rc - 26, md_fit(lfw, label, rx_end - pw - 20.f - lx, cut, sizeof(cut)), lc, 0.f);
        md_capsule(cv, pcx, rc, pw / 2.f, 30.f, 30.f, col, on ? 0.35f : 0.f, 7.f, on ? 0.14f : 0.06f, 1.f, 1.f);
        float tx;
        if (sel) /* the knob */
        {
            md_capsule(cv, pcx, rc, pw / 2.f, 30.f, 30.f, MD_MAG, 0.f, 1.f, 0.22f, 0.f, 1.f);
            md_dot(cv, pcx - pw / 2.f + 30.f, rc, MD_MAG, 13.f);
            tx = pcx - pw / 2.f + 56.f;
        }
        else
            tx = pcx - tw / 2.f;
        md_text(cv, MF_PILL, tx, rc - 19, s, on ? md_rgb{235, 252, 255} : col, 2.f);
    }

    /* help (up to two lines), footer: credit with the X logo, what Circle does */
    {
        const char *h = md_tr_help((v.sel >= 0 && v.sel < count && items[v.sel].help) ? items[v.sel].help : "");
        float y = MD_Y0 + (float)count * row_h + (count > 8 ? 14.f : 26.f); /* F4r: nine rows - clear of the footer */
        for (int line = 0; line < 2 && *h; line++, y += 36.f)
        {
            md_text(cv, MF_HELP, L, y, h, md_rgb{154, 163, 192}, 0.f);
            while (*h && *h != '\n')
                h++;
            if (*h == '\n')
                h++;
        }
    }
    const float yf = MD_H - MD_INSET - 62;
    const md_rgb FOOT = {125, 132, 163};
    const float xl = L + md_text_w(MF_FOOT, "MENU BY", 4.f) + 18.f;
    md_text(cv, MF_FOOT, L, yf, "MENU BY", FOOT, 4.f);
#if G6_FSR4_F4 /* the owner's, 2026-12-05: only windystrife in the F4 builds' footer, as the GitHub address (every
                * page); ps5-mvfg's author (Swordpdf), who made this menu, is credited in README.md */
    md_text(cv, MF_FOOT, xl, yf, "GITHUB.COM/WINDYSTRIFE", md_rgb{190, 196, 220}, 3.f);
#else
    md_image(cv, g_mf_xlogo, (int)(xl + 0.5f), (int)yf + 3, md_rgb{200, 206, 225}, 1.f);
    md_text(cv, MF_FOOT, xl + MF_XLOGO_BOX + 14, yf, "@SWORD_PDF", md_rgb{190, 196, 220}, 3.f);
#endif
    const char *hint = v.page ? "○  BACK" : "○  CLOSE";
    const float hw_ = md_text_w(MF_FOOT, hint, 2.f) + 36.f;
    md_capsule(cv, MD_W - L - hw_ / 2.f + 6.f, yf + 14.f, hw_ / 2.f, 22.f, 22.f, FOOT, 0.f, 1.f, 0.f, 0.8f, 0.8f);
    md_text(cv, MF_FOOT, MD_W - L - hw_ + 24.f, yf, hint, md_rgb{160, 168, 196}, 2.f);
}

/* ---- the VI-Patch page (ps5-fsr4-lite THIET-KE-VIPATCH-MENU.md, step 1). VI-Patch (github.com/ZiZc3/VI-Patch, by ZiZc3
 * and its contributors) is the player's own file: the payload runs it at launch (native/one/user_patches.inc) and
 * nothing of it is in this repository. The payload lists its entries in /data/viceFx/ps5-framegen-logs/ps5-fg-vp-list.txt
 * (up_write_vp_list); menu.inc reads that list (md_vp_parse) and the picks (md_vp_read_picks: /data/viceFx/ps5-fg-vp-<slot>,
 * an old /data/viceFx/ps5-fg-xml-<id>, a new entry's xml-<id>) and writes them back (md_vp_switches). The rest is here, with
 * no console code, so menu_test.cpp drives every rule:
 *   page 12, the hub: a row per group with a usable entry (Camera & controls, Characters, Gore, Picture), Built in (the
 *            entries that are byte for byte one of this mod's patches), New in this file (entries vipatch_rows.h does
 *            not know: plain ON / OFF), Untested entries HIDE / SHOW, Code room (FITS / NO ROOM) and the credit; with
 *            no VI-Patch file, one row saying where to put it;
 *   page 13: one group (a row an entry, one selector row a family), or the built-in / new entries, a screen at a time.
 * The five frame-rate / resolution entries (vipatch_rows.h VP_F_X) are shown nowhere and counted nowhere (owner,
 * 2026-12-13): Mode and Upscaling set those, and the payload refuses them.
 * Rules (1.5): R1 the built-in entries are BUILT IN rows naming our row; R2 Ultrawide against Field of view - the last
 * pick wins; R5 the Pro presets on a Pro only; R7 an entry using the Series S words says Game graphics is skipped; R8
 * a family is one selector row; R9 a pick that leaves frame generation's code no room in the padding is refused,
 * naming what to switch off (vp_room.h, the payload's own check); untested entries (U) greyed until the hub's SHOW;
 * a held pick (H) says so; R10's blocked entries (X) are BLOCKED rows with the payload's reason. ---- */
#define MD_VP_MAX 64     /* the list's entries kept (VI-Patch v1.9.5: 33) */
#define MD_VP_RANGES 16  /* an entry's lines in the padding (v1.9.5: at most 5) */
#define MD_VP_FIT 7      /* a list's entries on one screen; more: MD_VP_PER a screen and "More entries" */
#define MD_VP_PER 6
enum
{
    MD_VPS_NA, /* the list's states, as ps5-fg-xml-list.txt's */
    MD_VPS_OFF,
    MD_VPS_ON,
    MD_VPS_APPLIED,
    MD_VPS_ALREADY,
    MD_VPS_SKIPPED
};
#define MD_VPF_X 1u  /* not usable here (the detail says why) */
#define MD_VPF_U 2u  /* not tested with frame generation yet */
#define MD_VPF_S 4u  /* its code uses the Series S words: Game graphics steps aside while it is on */
#define MD_VPF_N 8u  /* the entry changed since it was picked (a newer file): applied, on trial */
#define MD_VPF_H 16u /* held: the game did not reach its world with it on trial; its pick was taken away */
#define MD_VPF_B 32u /* byte for byte the built-in patch md_vp_ent.builtin */
/* the built-in rows with code in the padding (vp_room.h VP_BUILTIN_CODE), on now */
#define MD_VPB_WSTORY 1u /* Story Mode Weather Fix */
#define MD_VPB_FOV 2u    /* Field of view */
#define MD_VPB_FPS 4u    /* the Overlay row's GAME FPS (the game's own counter) */
struct md_vp_ent
{
    char slot[VP_SLOT_MAX]; /* "" (the list's "-"): not in vipatch_rows.h - New in this file, picked by xml-<id> */
    char id[9];
    char name[72];    /* VI-Patch's, as the list has it */
    char detail[128]; /* why it was skipped or cannot be used */
    char builtin[24]; /* MD_VPF_B: the built-in patch's id */
    int state;        /* MD_VPS_* at the last launch */
    unsigned flags;   /* MD_VPF_* */
    cl_range cave[MD_VP_RANGES]; /* its lines in the padding */
    int ncave;
    uint32_t cave_bytes;
    vp_hit hit;       /* vipatch_rows.h: group, family, label, help (zero for a new entry) */
    char vlabel[48];  /* how a rule names it: its label, a family member's "Play as MANDY" */
    bool hidden;      /* a frame-rate / resolution entry: shown nowhere */
    bool sw;          /* its switch (vp-<slot>; a new entry's xml-<id>) as read or last written */
    bool xml;         /* a known entry still picked by its old xml-<id>: moved to vp-<slot> at the next write */
    bool pick0, pick; /* picked as this launch started / now */
};
enum
{
    MD_VPV_HUB,
    MD_VPV_GROUP,
    MD_VPV_BUILTIN,
    MD_VPV_NEW
};
struct md_vp
{
    bool found; /* the list names VI-Patch's file */
    char file[96];
    int entries, known;
    uint32_t pieces[VP_NPIECES]; /* frame generation's pieces at the last launch's mode (#pieces; an older list's seven:
                                  * no first stage) */
    bool pieces_ok;              /* #pieces and #taken read: the room can be worked out */
    int codemem;                 /* code memory's mode at the last launch (#codemem, vp_room.h VP_CM_*; none: OFF) */
    char codemem_why[96];        /* its reason, "" = none */
    cl_range taken[CL_MAX_EXTRA]; /* the padding in use besides the picks and the built-in rows (#taken) */
    int ntaken;
    md_vp_ent e[MD_VP_MAX];
    int n;
    bool untested, untested0, untested_sw; /* the hub's Untested entries SHOW: now, at launch, its switch */
    int model;      /* 0 not known, 1 base PS5, 2 PS5 Pro (R5) */
    unsigned bmask; /* MD_VPB_*: the built-in rows with code in the padding that are on now (menu.inc) */
    int view, group, off; /* page MD_VPG: MD_VPV_*, the group (VP_G_*), the first entry of a list screen */
    int refused;          /* R9: the row (md_vp_key) a pick was refused on, -1 */
    char refused_why[96];
    bool fov_off;  /* R2: an Ultrawide pick switched Field of view to 100 % in this session */
    int note_item; /* the Game patches row whose change switched a pick off (IT_*), -1; note_ent: that entry */
    int note_ent;
    char note[2][224];
    int note_set;
};
/* page 12 / 13's rows: what each one is */
enum
{
    MD_VPR_INFO, /* no VI-Patch file: where to put it */
    MD_VPR_GROUP,
    MD_VPR_BUILTIN,
    MD_VPR_NEW,
    MD_VPR_UNTESTED,
    MD_VPR_ROOM,
    MD_VPR_ABOUT,
    MD_VPR_ENT, /* arg: the entry */
    MD_VPR_FAM, /* arg: the family */
    MD_VPR_MORE
};
struct md_vp_row
{
    int kind, arg, val; /* val: the value shown (menu.inc's md_view.vals) */
};
static md_vp_row g_md_vprow[MD_MAX_ITEMS];
static char g_md_vp_help[2][MD_MAX_ITEMS][224]; /* two sets: the menu thread may still draw the last one */
static char g_md_vp_lbl[2][MD_MAX_ITEMS][48];
static const char *g_md_vp_fvals[2][MD_MAX_ITEMS][MD_MAX_VALS];
static int g_md_vp_hset = 0;
static const char *const MD_VP_ONOFF[2] = {"OFF", "ON"};
static const char *const MD_VP_HIDESHOW[2] = {"HIDE", "SHOW"};
static const char *const MD_VP_GROUP_ICON[VP_G_N] = {"◈", "◉", "✂", "▣", "☀", "★", "⚙"}; /* all39e: the PC's sections */
/* the help texts (each line within MD_W - 2 * MD_L = 848 px of MF_HELP: menu_test.cpp checks them) */
static const char *const MD_VP_NOTFOUND_HELP =
    "Put VI-Patch's PPSA38500.xml in /data/viceFx/ps5-fg-patches/\nand launch the game again. github.com/ZiZc3/VI-Patch";
/* on another game build its file for that version is needed (its entries are for one version each) */
static const char *const MD_VP_NOTFOUND_HELP_0103 =
    "Put VI-Patch's file for game version 01.003.001 in\n/data/viceFx/ps5-fg-patches/ and launch the game again.";
static const char *md_vp_notfound_help(void)
{
    return g_gb == GB_0102 ? MD_VP_NOTFOUND_HELP : MD_VP_NOTFOUND_HELP_0103;
}
static const char *const MD_VP_ABOUT_HELP = /* the README has the whole credit line (THIET-KE-VIPATCH-MENU.md 5) */
    "With Criminal, HSgod, OverkillLabs3, Eizovoid, TaPiOn-,\nidarius, Kemerd, SoftCastleCode, Raul. This mod runs it.";
static const char *const MD_VP_UNTESTED_HELP =
    "SHOW lets you pick the entries not tested with frame\ngeneration yet (UNTESTED). Read at the next launch.";
static const char *const MD_VP_BUILTIN_HELP =
    "VI-Patch entries this mod already has: each one is\nswitched on its own row (Game patches, Upscaling).";
static const char *const MD_VP_NEW_HELP =
    "Entries this menu does not know yet: plain ON / OFF,\neach applied at the next launch. Not tested with it.";
static const char *const MD_VP_MORE_HELP = "The next entries in the list.\nCircle goes back.";
static const char *const MD_VP_L2_UNTESTED = "Not tested with frame generation yet (hub: SHOW).";
static const char *const MD_VP_L2_U_PICKED = "Not applied while the hub's Untested entries is HIDE.";
static const char *const MD_VP_L2_HELD = "Held: the game did not start with it. Pick to retry.";
static const char *const MD_VP_L2_SS_ON = "Game graphics settings are skipped while this is on.";
static const char *const MD_VP_L2_SS_NEXT = "On at the next launch; Game graphics then skipped.";
static const char *const MD_VP_L2_FOV = "Field of view goes to 100 % (the same game code).";
static const char *const MD_VP_L2_FAM_NONE = "As the game ships. A value applies at the next launch.";

static inline bool md_vp_slot_ok(const char *s)
{
    size_t n = 0;
    for (; s[n]; n++)
        if (!((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '-'))
            return false;
    /* never a switch the payload keeps for itself (/data/viceFx/ps5-fg-vp-trying) or the hub's own (vp-untested) */
    return n > 0 && n < VP_SLOT_MAX && strcmp(s, "trying") != 0 && strcmp(s, "untested") != 0;
}
/* an entry the menu picks and writes: not hidden, not built in, not blocked */
static inline bool md_vp_owned(const md_vp_ent &e)
{
    return !e.hidden && !(e.flags & (MD_VPF_X | MD_VPF_B));
}
/* in one of the four groups (page 13's group rows) */
static inline bool md_vp_in_group(const md_vp_ent &e)
{
    return e.slot[0] && md_vp_owned(e) && e.hit.group >= VP_G_CAMERA && e.hit.group <= VP_G_LAST;
}
/* listed under New in this file: not in a group, not built in, not hidden (a new entry, or a known one this table
 * cannot place) */
static inline bool md_vp_is_new(const md_vp_ent &e)
{
    return !e.hidden && !(e.flags & MD_VPF_B) && !md_vp_in_group(e);
}
/* not tested with frame generation, and the hub's Untested entries is HIDE: the payload skips it (UP_UNTESTED_WHY) */
static inline bool md_vp_u_held(const md_vp &vp, const md_vp_ent &e)
{
    return (e.flags & MD_VPF_U) && !vp.untested;
}
/* greyed UNTESTED: as md_vp_u_held and not picked (a pick stays changeable: it can always be switched off) */
static inline bool md_vp_untested_grey(const md_vp &vp, const md_vp_ent &e)
{
    return md_vp_u_held(vp, e) && !e.pick;
}
/* with this pick, is the entry written at the next launch (its code counts in the room)? */
static inline bool md_vp_writes(const md_vp &vp, int i, bool pick)
{
    const md_vp_ent &e = vp.e[i];
    return pick && md_vp_owned(e) && !md_vp_u_held(vp, e);
}
/* the Pro presets (R5): left out on a base PS5 */
static inline bool md_vp_builtin_shown(const md_vp &vp, const md_vp_ent &e)
{
    return (e.flags & MD_VPF_B) && !e.hidden &&
           !(vp.model == 1 && (strcmp(e.builtin, "ps5-preset") == 0 || strcmp(e.builtin, "ps5-preset-taa") == 0));
}

/* the payload's list (its text, cut up in place) -> vp. The picks are md_vp_read_picks'; the console model and the
 * built-in rows' code stay as they were. */
static void md_vp_parse(md_vp &vp, char *buf)
{
    const int model = vp.model;
    const unsigned bmask = vp.bmask;
    memset(&vp, 0, sizeof(vp));
    vp.model = model, vp.bmask = bmask;
    vp.refused = vp.note_item = vp.note_ent = -1;
    bool pieces = false, taken = false;
    char *next = nullptr;
    for (char *line = buf; line && *line; line = next)
    {
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        char *cr = strchr(line, '\r');
        if (cr)
            *cr = 0;
        const char *f[10] = {"", "", "", "", "", "", "", "", "", ""};
        int nf = 0;
        for (char *p = line; p && nf < 10;)
        {
            f[nf++] = p;
            p = strchr(p, '\t');
            if (p)
                *p++ = 0;
        }
        if (line[0] == '#')
        {
            if (strcmp(f[0], "#file") == 0 && nf >= 4)
            {
                vp.found = f[1][0] && strcmp(f[1], "-") != 0;
                snprintf(vp.file, sizeof(vp.file), "%s", f[1]);
                vp.entries = atoi(f[2]), vp.known = atoi(f[3]);
            }
            else if (strcmp(f[0], "#pieces") == 0 && nf >= VP_NPIECES)
            {
                /* VI-Patch step 2's eighth number, the first stage, 0 when missing (an older payload: step 1). A piece
                 * of length 0 is not in the padding at that mode (vp_room.h vp_mode_sizes): the launch hook and the
                 * module loader both there (OFF, TRIAL) or both not (PROVEN, with a first stage); the counters always */
                for (int k = 0; k < VP_NPIECES; k++)
                    vp.pieces[k] = (uint32_t)strtoul(f[1 + k], nullptr, 10);
                const uint32_t *s = vp.pieces;
                pieces = s[VP_P_COUNTERS] > 0 && ((s[VP_P_HOOK] > 0 && s[VP_P_LOADER] > 0) ||
                                                  (!s[VP_P_HOOK] && !s[VP_P_LOADER] && s[VP_P_STAGE] > 0));
            }
            else if (strcmp(f[0], "#codemem") == 0 && nf >= 2)
            {
                for (int k = 0; k < VP_CM_N; k++)
                    if (strcmp(f[1], VP_CM_NAME[k]) == 0)
                        vp.codemem = k;
                snprintf(vp.codemem_why, sizeof(vp.codemem_why), "%s", strcmp(f[2], "-") != 0 ? f[2] : "");
            }
            else if (strcmp(f[0], "#taken") == 0 && nf >= 2)
            {
                const int k = vp_parse_ranges(f[1], vp.taken, 0, CL_MAX_EXTRA);
                taken = k >= 0;
                vp.ntaken = k > 0 ? k : 0;
            }
            continue;
        }
        static const char *const ST[6] = {"na", "off", "on", "applied", "already", "skipped"};
        int st = -1;
        for (int k = 0; k < 6; k++)
            if (strcmp(f[1], ST[k]) == 0)
                st = k;
        if (nf < 6 || st < 0 || strlen(f[2]) != 8 || vp.n >= MD_VP_MAX)
            continue;
        const bool known = strcmp(f[0], "-") != 0;
        if (known && !md_vp_slot_ok(f[0]))
            continue; /* never a switch name that is not a slot */
        md_vp_ent &e = vp.e[vp.n];
        memset(&e, 0, sizeof(e));
        if (known)
            snprintf(e.slot, sizeof(e.slot), "%s", f[0]);
        memcpy(e.id, f[2], 9);
        e.state = st;
        for (const char *p = f[3]; *p && strcmp(f[3], "-") != 0;)
        {
            const char *c = strchr(p, ',');
            const size_t l = c ? (size_t)(c - p) : strlen(p);
            if (l > 2 && p[0] == 'B' && p[1] == ':')
                e.flags |= MD_VPF_B, snprintf(e.builtin, sizeof(e.builtin), "%.*s", (int)(l - 2), p + 2);
            else if (l == 1)
                e.flags |= p[0] == 'X' ? MD_VPF_X : p[0] == 'U' ? MD_VPF_U : p[0] == 'S' ? MD_VPF_S
                           : p[0] == 'N' ? MD_VPF_N : p[0] == 'H' ? MD_VPF_H : 0u;
            p += l + (c ? 1 : 0);
        }
        const int nc = vp_parse_ranges(f[4], e.cave, 0, MD_VP_RANGES);
        e.ncave = nc > 0 ? nc : 0;
        if (nc < 0) /* not readable: room for it is not known - counted as the whole padding, so it is never let in */
            e.cave[0].va = CL_LO, e.cave[0].len = CL_HI - CL_LO, e.ncave = 1;
        for (int k = 0; k < e.ncave; k++)
            e.cave_bytes += e.cave[k].len;
        snprintf(e.name, sizeof(e.name), "%s", f[5]);
        snprintf(e.detail, sizeof(e.detail), "%s", nf > 6 ? f[6] : "");
        if (known)
        {
            /* the payload's slot, as vipatch_rows.h knows it (the same header: the name gives the same slot) */
            if (!vp_lookup(e.name, &e.hit) || strcmp(e.hit.slot, e.slot) != 0)
            {
                const vp_row *r = vp_row_by_slot(e.slot);
                memset(&e.hit, 0, sizeof(e.hit));
                e.hit.family = VP_FAM_NONE;
                if (r)
                {
                    e.hit.row = r, e.hit.family = r->family, e.hit.group = r->group, e.hit.help = r->help;
                    e.hit.builtin = r->builtin, e.hit.flags = r->flags;
                    snprintf(e.hit.label, sizeof(e.hit.label), "%s", r->label);
                }
                snprintf(e.hit.slot, sizeof(e.hit.slot), "%s", e.slot);
            }
            e.hidden = (e.hit.row && (e.hit.row->flags & VP_F_X)) || (e.hit.flags & VP_F_X);
        }
        else
            e.hit.family = VP_FAM_NONE;
        char t[sizeof(e.vlabel)]; /* through a copy: the fields are one struct (-Wrestrict) */
        if (!e.hit.label[0])
        {
            snprintf(t, sizeof(t), "%.20s", e.name);
            memcpy(e.hit.label, t, sizeof(e.hit.label) - 1);
            e.hit.label[sizeof(e.hit.label) - 1] = 0;
        }
        if (e.hit.family != VP_FAM_NONE && e.hit.family < VP_FAM_N)
            snprintf(t, sizeof(t), "%s %s", VP_FAMILIES[e.hit.family].label, e.hit.label);
        else
            snprintf(t, sizeof(t), "%s", known ? e.hit.label : e.name);
        memcpy(e.vlabel, t, sizeof(t));
        vp.n++;
    }
    vp.pieces_ok = pieces && taken;
}
/* the picks from the switches (menu.inc: flag_on), once a launch: a known entry by its slot switch or its old
 * xml-<id> (1.4), a new one by its xml-<id>; the hub's Untested entries */
static void md_vp_read_picks(md_vp &vp, bool (*on)(const char *name, void *ctx), void *ctx)
{
    char nm[48];
    for (int i = 0; i < vp.n; i++)
    {
        md_vp_ent &e = vp.e[i];
        e.sw = e.xml = e.pick0 = e.pick = false;
        if (!md_vp_owned(e))
            continue; /* built in, blocked, hidden: never switched here */
        snprintf(nm, sizeof(nm), "xml-%s", e.id);
        if (e.slot[0])
        {
            e.xml = on(nm, ctx);
            snprintf(nm, sizeof(nm), "vp-%s", e.slot);
            e.sw = on(nm, ctx);
        }
        else
            e.sw = on(nm, ctx);
        e.pick0 = e.pick = e.sw || e.xml;
    }
    vp.untested_sw = vp.untested0 = vp.untested = on("vp-untested", ctx);
}
/* the switches the picks need now (menu.inc menu_write_switches: fn = flag_set): every entry whose pick is not its
 * switch any more (vp-<slot>; a new entry's xml-<id>), an old xml-<id> pick of a known entry moved to its slot switch
 * (1.4), the hub's Untested entries (vp-untested). Nothing else: never vp-trying or vp-ids.txt (the payload's).
 * Returns how many were written. */
static int md_vp_switches(md_vp &vp, void (*fn)(const char *name, bool on, void *ctx), void *ctx)
{
    int k = 0;
    char nm[48];
    for (int i = 0; i < vp.n; i++)
    {
        md_vp_ent &e = vp.e[i];
        if (!md_vp_owned(e))
            continue;
        if (e.slot[0])
        {
            if (e.pick != e.sw || e.xml)
            {
                snprintf(nm, sizeof(nm), "vp-%s", e.slot);
                fn(nm, e.pick, ctx), e.sw = e.pick, k++;
            }
            if (e.xml)
            {
                snprintf(nm, sizeof(nm), "xml-%s", e.id);
                fn(nm, false, ctx), e.xml = false, k++;
            }
        }
        else if (e.pick != e.sw)
        {
            snprintf(nm, sizeof(nm), "xml-%s", e.id);
            fn(nm, e.pick, ctx), e.sw = e.pick, k++;
        }
    }
    if (vp.untested != vp.untested_sw)
        fn("vp-untested", vp.untested, ctx), vp.untested_sw = vp.untested, k++;
    return k;
}
/* the built-in rows' code that is on (MD_VPB_*) from the rows' values (IT_*); view_code: The lens's own view is not OFF
 * (lensview #17: its fov-100 brings the Field of view's code at launch, native/one/patches.inc gp_fov100_wanted) */
static inline unsigned md_vp_bmask_of(int wstory, int fov, int overlay, bool view_code)
{
    return (wstory == 1 ? MD_VPB_WSTORY : 0u) | (md_fov_on(fov) || view_code ? MD_VPB_FOV : 0u) |
           ((overlay & OVL_GAME) ? MD_VPB_FPS : 0u);
}
static const char *md_vp_bname(unsigned b)
{
    return b == MD_VPB_WSTORY ? "Story Mode Weather Fix" : b == MD_VPB_FOV ? "Field of view" : "the game's FPS counter";
}
/* the room for frame generation's needed pieces with these picks and built-in rows (vp_room.h, as the payload's gate;
 * the pieces of the last launch's mode, #pieces): -1 fits, >= 0 the piece (VP_P_*) that has no place, -2 not known
 * (no #pieces / #taken) */
static int md_vp_room(const md_vp &vp, const bool *pick, unsigned bmask)
{
    if (!vp.pieces_ok)
        return -2;
    static cl_range r[CL_MAX_EXTRA + 8 + MD_VP_MAX * MD_VP_RANGES];
    int n = 0;
    for (int k = 0; k < vp.ntaken; k++)
        r[n++] = vp.taken[k];
    for (int k = 0; k < VP_NBUILTIN_CODE; k++)
        if (((bmask & MD_VPB_WSTORY) && vp_builtin_code_of("weather-story", k)) ||
            ((bmask & MD_VPB_FOV) && vp_builtin_code_of("fov-110", k)) ||
            ((bmask & MD_VPB_FPS) && vp_builtin_code_of("fpscounter", k)))
            r[n].va = VP_BUILTIN_CODE[k].va, r[n].len = VP_BUILTIN_CODE[k].len, n++;
    for (int i = 0; i < vp.n; i++)
        for (int c = 0; md_vp_writes(vp, i, pick[i]) && c < vp.e[i].ncave; c++)
            r[n++] = vp.e[i].cave[c];
    return vp_room_place(nullptr, r, n, vp.pieces, nullptr);
}
static inline void md_vp_picks(const md_vp &vp, bool *p)
{
    for (int i = 0; i < MD_VP_MAX; i++)
        p[i] = i < vp.n && vp.e[i].pick;
}
/* R9: these picks leave no room - the picked entry whose removal makes room, the largest first (never `except`, the
 * one being picked); none: *bi = the built-in row (MD_VPB_*) whose code's removal makes room, else 0 */
static int md_vp_culprit(const md_vp &vp, bool *pick, unsigned bmask, int except, unsigned *bi)
{
    *bi = 0;
    bool tried[MD_VP_MAX] = {};
    for (;;)
    {
        int best = -1;
        for (int i = 0; i < vp.n; i++)
            if (!tried[i] && i != except && md_vp_writes(vp, i, pick[i]) && vp.e[i].cave_bytes &&
                (best < 0 || vp.e[i].cave_bytes > vp.e[best].cave_bytes))
                best = i;
        if (best < 0)
            break;
        tried[best] = true;
        pick[best] = false;
        const bool fits = md_vp_room(vp, pick, bmask) == -1;
        pick[best] = true;
        if (fits)
            return best;
    }
    for (unsigned b = MD_VPB_WSTORY; b <= MD_VPB_FPS; b <<= 1)
        if ((bmask & b) && md_vp_room(vp, pick, bmask & ~b) == -1)
            return *bi = b, -1;
    return -1;
}
/* R9's line: what to switch off for room */
static void md_vp_noroom(const md_vp &vp, bool *pick, unsigned bmask, int except, char *s, size_t n)
{
    unsigned bi = 0;
    const int c = md_vp_culprit(vp, pick, bmask, except, &bi);
    if (c >= 0)
        snprintf(s, n, "No room: switch off %s first.", vp.e[c].vlabel);
    else if (bi)
        snprintf(s, n, "No room: switch off %s first.", md_vp_bname(bi));
    else
        snprintf(s, n, "No room beside frame generation's code.");
}
/* the members of family f in the file, in the table's order, then the new ones joined by their name (file order) */
static int md_vp_members(const md_vp &vp, int f, int *m, int cap)
{
    int n = 0;
    for (int r = 0; r < VP_NROWS; r++)
        for (int i = 0; VP_ROWS[r].family == f && i < vp.n && n < cap; i++)
            if (md_vp_in_group(vp.e[i]) && vp.e[i].hit.row == &VP_ROWS[r])
                m[n++] = i;
    for (int i = 0; i < vp.n && n < cap; i++)
        if (md_vp_in_group(vp.e[i]) && vp.e[i].hit.family == f && !vp.e[i].hit.row)
            m[n++] = i;
    return n;
}
/* a group's rows: an entry (kind MD_VPR_ENT, arg the entry) or a family's selector (MD_VPR_FAM, arg the family), in
 * the table's order (the design's 1.3) */
static int md_vp_units(const md_vp &vp, int g, md_vp_row *u, int cap)
{
    int n = 0;
    bool fam[VP_FAM_N] = {};
    int m[MD_MAX_VALS];
    for (int r = 0; r < VP_NROWS && n < cap; r++)
    {
        if (VP_ROWS[r].group != g)
            continue;
        const int f = VP_ROWS[r].family;
        if (f != VP_FAM_NONE)
        {
            if (!fam[f] && md_vp_members(vp, f, m, MD_MAX_VALS - 2))
                u[n].kind = MD_VPR_FAM, u[n].arg = f, u[n].val = 0, n++;
            fam[f] = true;
            continue;
        }
        for (int i = 0; i < vp.n && n < cap; i++)
            if (md_vp_in_group(vp.e[i]) && vp.e[i].hit.row == &VP_ROWS[r])
            {
                u[n].kind = MD_VPR_ENT, u[n].arg = i, u[n].val = 0, n++;
                break;
            }
    }
    for (int f = 0; f < VP_FAM_N && n < cap; f++) /* a family whose table members are all missing: its new ones */
        if (!fam[f] && VP_FAMILIES[f].group == g && md_vp_members(vp, f, m, MD_MAX_VALS - 2))
            u[n].kind = MD_VPR_FAM, u[n].arg = f, u[n].val = 0, n++;
    return n;
}
/* a family's values: the members a pick can reach (not blocked, not greyed untested; a picked one always); *cur the
 * one picked now (index into m), -1 none */
static int md_vp_fam_vals(const md_vp &vp, int f, int *m, int *cur)
{
    int all[MD_MAX_VALS], n = 0;
    const int na = md_vp_members(vp, f, all, MD_MAX_VALS - 2);
    *cur = -1;
    for (int k = 0; k < na; k++)
    {
        const md_vp_ent &e = vp.e[all[k]];
        if (md_vp_untested_grey(vp, e))
            continue;
        if (e.pick && *cur < 0)
            *cur = n;
        m[n++] = all[k];
    }
    return n;
}
/* a row's key for R9's note (an entry: its index; a family: MD_VP_MAX + the family) */
static inline int md_vp_key(const md_vp_row &r)
{
    return r.kind == MD_VPR_FAM ? MD_VP_MAX + r.arg : r.arg;
}
/* line 2 of an entry's help (1.5), with this pick */
static void md_vp_line2(const md_vp &vp, int i, bool pick, char *s, size_t n)
{
    const md_vp_ent &e = vp.e[i];
    const bool was = e.state == MD_VPS_APPLIED || e.state == MD_VPS_ALREADY;
    const char *why = e.detail[0] ? e.detail : "see ps5-fg-loader.txt";
    if (e.flags & MD_VPF_X)
        snprintf(s, n, "Cannot be used: %s", why);
    else if (md_vp_u_held(vp, e) && !pick)
        snprintf(s, n, "%s", MD_VP_L2_UNTESTED);
    else if (md_vp_u_held(vp, e))
        snprintf(s, n, "%s", MD_VP_L2_U_PICKED);
    else if ((e.flags & MD_VPF_H) && !pick)
        snprintf(s, n, "%s", MD_VP_L2_HELD);
    else if (pick && (e.flags & MD_VPF_S) && e.state != MD_VPS_SKIPPED) /* R7 */
        snprintf(s, n, "%s", was ? MD_VP_L2_SS_ON : MD_VP_L2_SS_NEXT);
    else if (pick && e.hit.family == VP_FAM_UW && vp.fov_off) /* R2 */
        snprintf(s, n, "%s", MD_VP_L2_FOV);
    else if (was)
        snprintf(s, n, "%s", !pick ? "Switched off: gone at the next launch."
                             : (e.flags & MD_VPF_N) ? "Applied at this launch: updated since you picked it."
                                                    : "Applied at this launch.");
    else if (e.state == MD_VPS_SKIPPED)
        snprintf(s, n, pick ? "Not applied at this launch: %s" : "Switched off (it was not applied: %s)", why);
    else
        snprintf(s, n, "%s", pick ? "Switched on: applies at the next launch." : "Off. ON applies it at the next launch.");
}
/* two lines into h, each cut to 848 px */
static void md_vp_help2(char *h, size_t hn, const char *l1, const char *l2)
{
    char c1[256], c2[256];
    const float w = (float)(MD_W - 2 * MD_L);
    snprintf(h, hn, "%s\n%s", md_fit(MF_HELP, l1, w, c1, sizeof(c1)), md_fit(MF_HELP, l2, w, c2, sizeof(c2)));
}
/* the picks counted for the hub and page 3's VI-Patch row: owned entries picked now */
static int md_vp_picked(const md_vp &vp)
{
    int k = 0;
    for (int i = 0; i < vp.n; i++)
        k += md_vp_owned(vp.e[i]) && vp.e[i].pick;
    return k;
}
/* the changes that wait for the next launch: picks changed since it started, and the Untested switch */
static int md_vp_changes(const md_vp &vp)
{
    int k = vp.untested != vp.untested0;
    for (int i = 0; i < vp.n; i++)
        k += md_vp_owned(vp.e[i]) && vp.e[i].pick != vp.e[i].pick0;
    return k;
}
/* page 3's first row, VI-Patch ›: its help (found: the file's entries - the hidden ones not counted - and the picks) */
static const char *md_vp_entry_help(const md_vp &vp)
{
    static char h[2][224];
    static int set = 0;
    if (!vp.found)
        return md_vp_notfound_help();
    int shown = 0;
    for (int i = 0; i < vp.n; i++)
        shown += !vp.e[i].hidden;
    char l1[96];
    snprintf(l1, sizeof(l1), "VI-Patch file found: %d patches, %d switched on.", shown, md_vp_picked(vp));
    set ^= 1;
    md_vp_help2(h[set], sizeof(h[set]), l1, "By ZiZc3 and contributors - github.com/ZiZc3/VI-Patch");
    return h[set];
}
/* the built-in entries' line 2 (R1, R4, R5): the row that switches it, or that it is on anyway */
static const char *md_vp_builtin_where(const char *id)
{
    static const struct
    {
        const char *id, *where;
    } W[] = {
        {"noblur", "Same patch as Game patches > Motion blur OFF."},
        {"skipintro", "Same patch as Game patches > Skip intro logos."},
        {"weather-story", "Same patch as Game patches > Story Mode Weather Fix."},
        {"weather", "Same patch as Game patches > Dynamic weather."},
        {"ps5-preset", "Built in: the mod sets it on a Pro (Upscaling > Pro mode)."},
        {"ps5-preset-taa", "Built in: the mod sets it on a Pro (Upscaling > Pro mode)."},
    };
    for (size_t k = 0; k < sizeof(W) / sizeof(W[0]); k++)
        if (strcmp(W[k].id, id) == 0)
            return W[k].where;
    return "Already on in this mod."; /* no vignette, no dark edges, no depth of field, no lens flare, close fix */
}

/* page MD_VP or MD_VPG (vp.view) into g_md_xitems / g_md_vprow (menu.inc: under the pad lock, on every change) */
static void md_vp_build(md_vp &vp, int page)
{
    g_md_vp_hset ^= 1;
    const int hs = g_md_vp_hset;
    char(*const hb)[224] = g_md_vp_help[hs];
    const size_t HN = sizeof(g_md_vp_help[0][0]);
    bool pick[MD_VP_MAX];
    md_vp_picks(vp, pick);
    if (vp.note_ent >= 0 && vp.note_ent < vp.n && vp.e[vp.note_ent].pick)
        vp.note_item = -1; /* the entry a Game patches row switched off is back on */
    int n = 0;
    auto row = [&](int kind, int arg, const char *icon, const char *label, int nv, const char *const *vals, int val,
                   bool greyed) -> md_item & {
        md_item &it = g_md_xitems[n];
        it = md_item{};
        it.icon = icon, it.label = label, it.nvals = nv, it.greyed = greyed;
        for (int j = 0; j < MD_MAX_VALS; j++)
            it.vals[j] = j < nv && vals ? vals[j] : "";
        it.help = hb[n];
        hb[n][0] = 0;
        g_md_vprow[n].kind = kind, g_md_vprow[n].arg = arg, g_md_vprow[n].val = val;
        n++;
        return it;
    };
    if (page == MD_VP || vp.view == MD_VPV_HUB)
    {
        vp.view = MD_VPV_HUB;
        if (!vp.found)
        {
            md_item &it = row(MD_VPR_INFO, 0, "◈", "VI-Patch not found", 0, nullptr, 0, false);
            it.info = true, it.help = md_vp_notfound_help();
            g_md_xcount = n;
            return;
        }
        bool any_u = false;
        int nb = 0, nn = 0;
        for (int i = 0; i < vp.n; i++)
        {
            any_u = any_u || (md_vp_owned(vp.e[i]) && (vp.e[i].flags & MD_VPF_U));
            nb += md_vp_builtin_shown(vp, vp.e[i]);
            nn += md_vp_is_new(vp.e[i]);
        }
        md_vp_row u[MD_MAX_ITEMS];
        for (int g = VP_G_CAMERA; g <= VP_G_LAST; g++)
        {
            const int nu = md_vp_units(vp, g, u, MD_MAX_ITEMS);
            if (!nu)
                continue; /* a group with no usable entry in this file is left out */
            char l1[256] = "";
            int on = 0;
            for (int k = 0; k < nu; k++)
            {
                const size_t l = strlen(l1);
                /* a family by its name; Play as (a value that replaces, not OFF) by its members */
                const char *lab = u[k].kind != MD_VPR_FAM ? vp.e[u[k].arg].hit.label
                                  : u[k].arg == VP_FAM_CHAR ? "Mandy or Vicky"
                                                            : VP_FAMILIES[u[k].arg].label;
                snprintf(l1 + l, sizeof(l1) - l, "%s%s%s", k ? ", " : "", lab, k == nu - 1 ? "." : "");
                if (u[k].kind == MD_VPR_FAM)
                {
                    int m[MD_MAX_VALS];
                    const int nm = md_vp_members(vp, u[k].arg, m, MD_MAX_VALS - 2);
                    bool p = false;
                    for (int j = 0; j < nm; j++)
                        p = p || vp.e[m[j]].pick;
                    on += p;
                }
                else
                    on += vp.e[u[k].arg].pick;
            }
            char l2[64];
            snprintf(l2, sizeof(l2), "%d of %d switched on.", on, nu);
            row(MD_VPR_GROUP, g, MD_VP_GROUP_ICON[g], VP_GROUPS[g].row, 0, nullptr, 0, false);
            md_vp_help2(hb[n - 1], HN, l1, l2);
        }
        if (nb)
        {
            snprintf(g_md_vp_lbl[hs][n], sizeof(g_md_vp_lbl[0][0]), "Built in (%d)", nb);
            md_item &it = row(MD_VPR_BUILTIN, 0, "⚙", g_md_vp_lbl[hs][n], 0, nullptr, 0, false);
            it.help = MD_VP_BUILTIN_HELP;
        }
        if (nn)
        {
            snprintf(g_md_vp_lbl[hs][n], sizeof(g_md_vp_lbl[0][0]), "New in this file (%d)", nn);
            if (strlen(g_md_vp_lbl[hs][n]) > VP_LABEL_MAX - 1) /* at most 20 characters */
                snprintf(g_md_vp_lbl[hs][n], sizeof(g_md_vp_lbl[0][0]), "New entries (%d)", nn);
            md_item &it = row(MD_VPR_NEW, 0, "✚", g_md_vp_lbl[hs][n], 0, nullptr, 0, false);
            it.help = MD_VP_NEW_HELP;
        }
        if (any_u)
        {
            md_item &it = row(MD_VPR_UNTESTED, 0, "◈", "Untested entries", 2, MD_VP_HIDESHOW, vp.untested ? 1 : 0, false);
            it.help = MD_VP_UNTESTED_HELP;
        }
        {
            /* Code room: FITS / NO ROOM, greyed (computed, not changeable) */
            static const char *const FITS[1] = {"FITS"}, *const NOROOM[1] = {"NO ROOM"}, *const UNKNOWN[1] = {"UNKNOWN"};
            const int r = md_vp_room(vp, pick, vp.bmask);
            row(MD_VPR_ROOM, 0, "▦", "Code room", 1, r == -1 ? FITS : r == -2 ? UNKNOWN : NOROOM, 0, true);
            static cl_range pr[MD_VP_MAX * MD_VP_RANGES];
            int np = 0;
            for (int i = 0; i < vp.n; i++)
                for (int c = 0; md_vp_writes(vp, i, pick[i]) && c < vp.e[i].ncave; c++)
                    pr[np++] = vp.e[i].cave[c];
            const uint32_t used = (vp_room_used(pr, np) + 50u) / 100u, all = (CL_HI - CL_LO + 50u) / 100u;
            char l1[96], l2[96];
            if (vp.codemem == VP_CM_TRIAL) /* VI-Patch step 2: code memory on trial, more room once it passed */
                snprintf(l1, sizeof(l1), "%u.%u of %u.%u KB used. More room after one good launch.", used / 10u,
                         used % 10u, all / 10u, all % 10u);
            else
                snprintf(l1, sizeof(l1), "Your picks use %u.%u of %u.%u KB beside frame generation.", used / 10u,
                         used % 10u, all / 10u, all % 10u);
            const int ch = md_vp_changes(vp);
            if (r == -2)
                snprintf(l2, sizeof(l2), "Not known: no list of the padding from the last launch.");
            else if (r >= 0)
                md_vp_noroom(vp, pick, vp.bmask, -1, l2, sizeof(l2));
            else if (ch)
                snprintf(l2, sizeof(l2), "%d change%s wait%s for the next launch.", ch, ch == 1 ? "" : "s",
                         ch == 1 ? "s" : "");
            else
                snprintf(l2, sizeof(l2), "No change waits for the next launch.");
            md_vp_help2(hb[n - 1], HN, l1, l2);
        }
        {
            md_item &it = row(MD_VPR_ABOUT, 0, "✦", "VI-Patch by ZiZc3", 0, nullptr, 0, false);
            it.info = true, it.help = MD_VP_ABOUT_HELP;
        }
        g_md_xcount = n;
        return;
    }
    /* page 13 */
    const int t = g_md_vp_tset ^ 1;
    if (vp.view == MD_VPV_GROUP)
    {
        const int g = vp.group >= VP_G_CAMERA && vp.group <= VP_G_LAST ? vp.group : VP_G_CAMERA;
        snprintf(g_md_vp_title[t], sizeof(g_md_vp_title[0]), "VI-PATCH · %s", VP_GROUPS[g].title);
        md_vp_row u[MD_MAX_ITEMS];
        const int nu = md_vp_units(vp, g, u, MD_MAX_ITEMS);
        for (int k = 0; k < nu; k++)
        {
            char l2[200];
            const bool refused = vp.refused == md_vp_key(u[k]);
            if (u[k].kind == MD_VPR_ENT)
            {
                const int i = u[k].arg;
                const md_vp_ent &e = vp.e[i];
                static const char *const UNTESTED[1] = {"UNTESTED"};
                const bool grey = md_vp_untested_grey(vp, e);
                md_item &it = row(MD_VPR_ENT, i, MD_VP_GROUP_ICON[g], e.hit.label, grey ? 1 : 2,
                                  grey ? UNTESTED : MD_VP_ONOFF, grey ? 0 : e.pick ? 1 : 0, grey);
                (void)it;
                md_vp_line2(vp, i, e.pick, l2, sizeof(l2));
                md_vp_help2(hb[n - 1], HN, e.hit.help ? e.hit.help : e.name, refused ? vp.refused_why : l2);
                continue;
            }
            const int f = u[k].arg;
            int m[MD_MAX_VALS], cur = -1;
            const int nm = md_vp_fam_vals(vp, f, m, &cur);
            const char **vals = g_md_vp_fvals[hs][n];
            vals[0] = VP_FAMILIES[f].none;
            for (int j = 0; j < nm; j++)
                vals[1 + j] = vp.e[m[j]].hit.label;
            for (int j = nm + 1; j < MD_MAX_VALS; j++)
                vals[j] = "";
            static const char *const UNTESTED[1] = {"UNTESTED"};
            const bool grey = nm == 0;
            row(MD_VPR_FAM, f, MD_VP_GROUP_ICON[g], VP_FAMILIES[f].label, grey ? 1 : nm + 1, grey ? UNTESTED : vals,
                grey ? 0 : cur + 1, grey);
            /* line 2: the member picked now; none - the one the last launch applied, or held */
            int all[MD_MAX_VALS], was = -1, held = -1;
            const int na = md_vp_members(vp, f, all, MD_MAX_VALS - 2);
            for (int j = 0; j < na; j++)
            {
                const md_vp_ent &e = vp.e[all[j]];
                if (e.state == MD_VPS_APPLIED || e.state == MD_VPS_ALREADY)
                    was = all[j];
                if (e.flags & MD_VPF_H)
                    held = all[j];
            }
            if (grey)
                snprintf(l2, sizeof(l2), "%s", MD_VP_L2_UNTESTED);
            else if (cur >= 0)
                md_vp_line2(vp, m[cur], true, l2, sizeof(l2));
            else if (was >= 0)
                snprintf(l2, sizeof(l2), "Switched off: gone at the next launch.");
            else if (held >= 0)
                snprintf(l2, sizeof(l2), "%s", MD_VP_L2_HELD);
            else
                snprintf(l2, sizeof(l2), "%s", MD_VP_L2_FAM_NONE);
            md_vp_help2(hb[n - 1], HN, VP_FAMILIES[f].help, refused ? vp.refused_why : l2);
        }
    }
    else
    {
        /* Built in / New in this file: a screen at a time */
        const bool bi = vp.view == MD_VPV_BUILTIN;
        snprintf(g_md_vp_title[t], sizeof(g_md_vp_title[0]), bi ? "VI-PATCH · BUILT IN" : "VI-PATCH · NEW");
        int list[MD_VP_MAX], nl = 0;
        if (bi) /* in the table's order */
        {
            for (int r = 0; r < VP_NROWS; r++)
                for (int i = 0; i < vp.n; i++)
                    if (md_vp_builtin_shown(vp, vp.e[i]) && vp.e[i].hit.row == &VP_ROWS[r])
                        list[nl++] = i;
            for (int i = 0; i < vp.n; i++) /* a built-in entry the table places nowhere (not expected) */
                if (md_vp_builtin_shown(vp, vp.e[i]) && !vp.e[i].hit.row)
                    list[nl++] = i;
        }
        else
            for (int i = 0; i < vp.n; i++)
                if (md_vp_is_new(vp.e[i]))
                    list[nl++] = i;
        if (vp.off < 0 || vp.off >= nl)
            vp.off = 0;
        const int shown = nl <= MD_VP_FIT ? nl : (nl - vp.off < MD_VP_PER ? nl - vp.off : MD_VP_PER);
        for (int k = 0; k < shown; k++)
        {
            const int i = list[vp.off + k];
            const md_vp_ent &e = vp.e[i];
            char l1[160], l2[200];
            if (bi)
            {
                static const char *const BUILTIN[1] = {"BUILT IN"};
                row(MD_VPR_ENT, i, "⚙", e.hit.label, 1, BUILTIN, 0, true);
                snprintf(l1, sizeof(l1), "VI-Patch's \"%s\" is built into this mod.", e.name);
                md_vp_help2(hb[n - 1], HN, l1, md_vp_builtin_where(e.builtin));
                continue;
            }
            static const char *const BLOCKED[1] = {"BLOCKED"}, *const UNTESTED[1] = {"UNTESTED"};
            const bool x = (e.flags & MD_VPF_X) != 0, grey = md_vp_untested_grey(vp, e);
            row(MD_VPR_ENT, i, "◈", e.slot[0] ? e.hit.label : e.name, x || grey ? 1 : 2,
                x ? BLOCKED : grey ? UNTESTED : MD_VP_ONOFF, x || grey ? 0 : e.pick ? 1 : 0, x || grey);
            snprintf(l1, sizeof(l1), "New in this file (not known to this menu): \"%s\"", e.name);
            md_vp_line2(vp, i, e.pick, l2, sizeof(l2));
            md_vp_help2(hb[n - 1], HN, l1, vp.refused == i ? vp.refused_why : l2);
        }
        if (nl > MD_VP_FIT)
        {
            md_item &it = row(MD_VPR_MORE, 0, "↻", "More entries", 0, nullptr, 0, false);
            it.help = MD_VP_MORE_HELP;
        }
    }
    g_md_vp_tset = t;
    g_md_xcount = n;
}

/* R9 for a candidate set of picks (pick[], the built-in code bmask): 1 = it fits, or adds no code, or the room is not
 * known (the payload's gate still holds); 0 = refused, vp.refused_why says what to switch off */
static int md_vp_admit(md_vp &vp, bool *pick, unsigned bmask, int except, bool adds)
{
    const int r = adds ? md_vp_room(vp, pick, bmask) : -1;
    if (r < 0)
        return 1;
    md_vp_noroom(vp, pick, bmask, except, vp.refused_why, sizeof(vp.refused_why));
    return 0;
}
enum
{
    MD_VPP_NONE, /* nothing changed */
    MD_VPP_PICK, /* a pick changed: the switches are written (menu.inc: g_menu_values) */
    MD_VPP_VIEW, /* the page changed: *page, *sel */
    MD_VPP_DRAW  /* drawn again only (a refused pick, a list's next screen) */
};
/* entry ent picked on or off - a press's rule, shared with the game's Settings tab (stab.inc; notes-2
 * FABLE-VPVT-DESIGN-1219.md 3.1): only an entry the menu owns and that is not greyed untested (a picked one always: it
 * can be switched off); R9 (md_vp_admit). MD_VPP_PICK; MD_VPP_DRAW refused (vp.refused, vp.refused_why say why);
 * MD_VPP_NONE nothing to do. The page is not built here */
static int md_vp_set_entry(md_vp &vp, int ent, bool on)
{
    if (ent < 0 || ent >= vp.n)
        return MD_VPP_NONE;
    md_vp_ent &e = vp.e[ent];
    if (!md_vp_owned(e) || md_vp_untested_grey(vp, e) || e.pick == on)
        return MD_VPP_NONE;
    bool pick[MD_VP_MAX];
    md_vp_picks(vp, pick);
    pick[ent] = on;
    if (!md_vp_admit(vp, pick, vp.bmask, ent, on && e.ncave > 0))
    {
        vp.refused = ent;
        return MD_VPP_DRAW;
    }
    e.pick = on;
    vp.refused = -1;
    return MD_VPP_PICK;
}
/* family f's value: to = one of its members a pick can reach (md_vp_fam_vals), or -1 none - a press's rule, shared with
 * the Settings tab: the members exclusive, R9, R2 (an Ultrawide value takes Field of view's place, the same 8 bytes at
 * 0x196c03c: *fov, the Field of view row's pick, goes to MD_FOV_GAME, 100 %). Returns as md_vp_set_entry; the page is not
 * built here */
static int md_vp_set_family(md_vp &vp, int f, int to, int *fov)
{
    if (f < 0 || f >= VP_FAM_N)
        return MD_VPP_NONE;
    int m[MD_MAX_VALS], cur = -1;
    const int nm = md_vp_fam_vals(vp, f, m, &cur);
    bool reach = to < 0;
    for (int j = 0; j < nm; j++)
        reach |= m[j] == to;
    if (nm == 0 || !reach || (cur >= 0 ? m[cur] : -1) == to)
        return MD_VPP_NONE;
    int all[MD_MAX_VALS];
    const int na = md_vp_members(vp, f, all, MD_MAX_VALS - 2);
    bool pick[MD_VP_MAX];
    md_vp_picks(vp, pick);
    for (int j = 0; j < na; j++)
        pick[all[j]] = false;
    if (to >= 0)
        pick[to] = true;
    const bool r2 = f == VP_FAM_UW && to >= 0 && md_fov_on(*fov);
    const unsigned bmask = r2 ? vp.bmask & ~MD_VPB_FOV : vp.bmask;
    if (!md_vp_admit(vp, pick, bmask, to, to >= 0 && vp.e[to].ncave > 0))
    {
        vp.refused = MD_VP_MAX + f;
        return MD_VPP_DRAW;
    }
    for (int j = 0; j < na; j++)
        vp.e[all[j]].pick = all[j] == to;
    if (r2)
        *fov = MD_FOV_GAME, vp.bmask = bmask, vp.fov_off = true;
    if (f == VP_FAM_UW && to < 0)
        vp.fov_off = false;
    vp.refused = -1;
    return MD_VPP_PICK;
}
/* a press on row `row` of page 12 / 13 (d: -1 left, +1 right or Cross). *fov: the Field of view row's value (R2 sets
 * it to MD_FOV_GAME, 100 %). On MD_VPP_VIEW *page / *sel are where the menu goes. The page is built again on every change. */
static int md_vp_press(md_vp &vp, int page, int row, int d, int *fov, int *to_page, int *to_sel)
{
    if (row < 0 || row >= g_md_xcount || !d)
        return MD_VPP_NONE;
    const md_vp_row r = g_md_vprow[row];
    const md_item &it = g_md_xitems[row];
    *to_page = page, *to_sel = row;
    switch (r.kind)
    {
    case MD_VPR_GROUP:
    case MD_VPR_BUILTIN:
    case MD_VPR_NEW:
        if (d < 0)
            return MD_VPP_NONE;
        vp.view = r.kind == MD_VPR_GROUP ? MD_VPV_GROUP : r.kind == MD_VPR_BUILTIN ? MD_VPV_BUILTIN : MD_VPV_NEW;
        vp.group = r.arg, vp.off = 0, vp.refused = -1;
        md_vp_build(vp, MD_VPG);
        *to_page = MD_VPG, *to_sel = 0;
        return MD_VPP_VIEW;
    case MD_VPR_MORE:
        if (d < 0)
            return MD_VPP_NONE;
        vp.off += MD_VP_PER, vp.refused = -1;
        md_vp_build(vp, MD_VPG); /* past the end: back to the first screen */
        *to_sel = g_md_xcount - 1; /* still on "More entries" */
        return MD_VPP_DRAW;
    case MD_VPR_UNTESTED:
        vp.untested = !vp.untested;
        vp.refused = -1;
        md_vp_build(vp, page);
        return MD_VPP_PICK;
    case MD_VPR_ENT:
    {
        if (it.greyed || it.nvals < 2)
            return MD_VPP_NONE;
        const int a = md_vp_set_entry(vp, r.arg, !vp.e[r.arg].pick);
        if (a != MD_VPP_NONE)
            md_vp_build(vp, page);
        return a;
    }
    case MD_VPR_FAM:
    {
        if (it.greyed || it.nvals < 2)
            return MD_VPP_NONE;
        int m[MD_MAX_VALS], cur = -1;
        const int nm = md_vp_fam_vals(vp, r.arg, m, &cur);
        const int nv = nm + 1, next = (cur + 1 + nv + d) % nv;
        const int a = md_vp_set_family(vp, r.arg, next > 0 ? m[next - 1] : -1, fov);
        if (a != MD_VPP_NONE)
            md_vp_build(vp, page);
        return a;
    }
    default:
        return MD_VPP_NONE;
    }
}
/* Circle on page MD_VP / MD_VPG: where it goes back to (MD_VPG -> MD_VP at the row it came from, MD_VP -> 3 at its VI-Patch row, the
 * first); -1: not a VI-Patch page */
static int md_vp_back(md_vp &vp, int page, int *row)
{
    if (page == MD_VPG)
    {
        const int from = vp.view, g = vp.group;
        vp.view = MD_VPV_HUB, vp.refused = -1;
        md_vp_build(vp, MD_VP);
        *row = 0;
        for (int i = 0; i < g_md_xcount; i++)
            if ((from == MD_VPV_GROUP && g_md_vprow[i].kind == MD_VPR_GROUP && g_md_vprow[i].arg == g) ||
                (from == MD_VPV_BUILTIN && g_md_vprow[i].kind == MD_VPR_BUILTIN) ||
                (from == MD_VPV_NEW && g_md_vprow[i].kind == MD_VPR_NEW))
                *row = i;
        return MD_VP;
    }
    if (page == MD_VP)
        return *row = 0, 3;
    return -1;
}
/* a Game patches row with code in the padding changed (menu.inc, after its new value: item IT_WSTORY, IT_FOV or
 * IT_OVERLAY; bmask: the built-in code on now). R2: Field of view picked - VI-Patch's Ultrawide goes OFF. The room:
 * while frame generation's code has no place, the largest pick whose removal makes room goes OFF (the last pick wins,
 * as R2). The row's help says so (md_state.vp_note_*). Returns the picks switched off. */
static int md_vp_builtin_set(md_vp &vp, int item, unsigned bmask)
{
    vp.bmask = bmask;
    vp.note_item = vp.note_ent = -1;
    int off = 0, first = -1;
    char l2[160] = "";
    if (item == IT_FOV && (bmask & MD_VPB_FOV))
    {
        for (int i = 0; i < vp.n; i++)
            if (vp.e[i].pick && vp.e[i].hit.family == VP_FAM_UW && md_vp_owned(vp.e[i]))
                vp.e[i].pick = false, off++, first = first < 0 ? i : first;
        if (off)
            snprintf(l2, sizeof(l2), "VI-Patch's Ultrawide goes OFF (the same game code).");
        vp.fov_off = false;
    }
    bool pick[MD_VP_MAX];
    md_vp_picks(vp, pick);
    int dropped = 0, firstd = -1;
    while (md_vp_room(vp, pick, bmask) >= 0)
    {
        unsigned bi = 0;
        int c = md_vp_culprit(vp, pick, bmask, -1, &bi);
        if (c < 0) /* no one pick makes room: the largest goes, then look again */
            for (int i = 0; i < vp.n; i++)
                if (md_vp_writes(vp, i, pick[i]) && vp.e[i].cave_bytes && (c < 0 || vp.e[i].cave_bytes > vp.e[c].cave_bytes))
                    c = i;
        if (c < 0)
            break; /* nothing of VI-Patch's in the way: the payload's gate decides */
        pick[c] = false, vp.e[c].pick = false;
        dropped++, firstd = firstd < 0 ? c : firstd;
    }
    if (dropped == 1)
        snprintf(l2, sizeof(l2), "No room with VI-Patch's %s: it goes OFF.", vp.e[firstd].vlabel);
    else if (dropped > 1)
        snprintf(l2, sizeof(l2), "No room with VI-Patch's picks: %d of them go OFF.", dropped);
    off += dropped;
    if (!off)
        return 0;
    const char *h = MD_IT[item].help, *nl = strchr(h, '\n');
    char l1[160];
    snprintf(l1, sizeof(l1), "%.*s", nl ? (int)(nl - h) : (int)strlen(h), h);
    vp.note_set ^= 1;
    md_vp_help2(vp.note[vp.note_set], sizeof(vp.note[0]), l1, l2);
    vp.note_item = item, vp.note_ent = firstd >= 0 ? firstd : first;
    return off;
}
/* R7 (menu.inc, for the Game graphics page's first row): the label of a picked entry whose code uses the Series S
 * words, nullptr none */
static const char *md_vp_series_s(const md_vp &vp)
{
    for (int i = 0; i < vp.n; i++)
        if (md_vp_owned(vp.e[i]) && vp.e[i].pick && (vp.e[i].flags & MD_VPF_S))
            return vp.e[i].vlabel;
    return nullptr;
}

/* ---- the stats overlay (top left): small text only - real and total fps, CPU temperature and use, GPU temperature
 * and clock, fan, APU power. The sensors are read the way PrefBar (X1NONs/PrefBar, GPL-3.0) reads them (menu.inc);
 * the fps are our own counts: real = the game's frames shown, total = everything shown (real + generated). ---- */
#define MS_W 384
#define MS_H 256
#define MS_TX0 0u /* the region's first tile: the top-left corner */
#define MS_TY0 0u
#define MS_TW (MS_W / 128u)
#define MS_TH (MS_H / 128u)
#define MS_BTX0 (MD_BUF_TPR - MS_TW) /* the status banner's first tile: the top-right corner (owner, 2026-12-04: where
                                       * the console's own notifications show) */
struct md_stats_view
{
    int real_fps, total_fps; /* < 0: measuring */
    int cpu_c, gpu_c;        /* temperatures (C); < 0: not available */
    int cpu_pct;             /* CPU use over all 8 cores; < 0: not available */
    int gpu_mhz;             /* GPU clock; < 0: not available */
    int fan_pct;             /* fan duty; < 0: not available */
    int power_w;             /* APU (SoC) power, watts; < 0: not available */
    /* the status banner (2026-12-03): one or two lines above the readings, in capitals (MF_STAT has no small
     * letters) - "FRAME GEN STARTING", "APPLYING RESOLUTION"... nullptr: none. rows: the readings are drawn too. */
    const char *note1 = nullptr, *note2 = nullptr;
    bool rows = true;
    bool right = false; /* the banner's lines against the picture's right edge (the banner alone, top right) */
    /* F4z: the OnionHEN-look bar (md_render_bar) - the numbers F4's status thread writes to /data/viceFx/ps5-fg-status.txt
     * (menu.inc menu_bar_f4), so this bar and OnionHEN Mod's say the same */
    bool f4 = false;                        /* the fields below are fresh (written in the last 3 s) */
    unsigned frame_x100 = 0, real_x100 = 0; /* fps x 100 as total= / real= (base= / out= without them); 0: unknown */
    bool fg_on = false;
    int ups = -1;                           /* 0 off, 1 TAA, 2 FSR4-SOLIZ (the small network), 3 FSR4 (full); -1 unknown */
    int ul = 0;                             /* 1 applying a resolution change, 2 not applied */
    unsigned rin_w = 0, rin_h = 0, rout_w = 0, rout_h = 0;
    int draws = -1, dapx = -1;              /* draw packets a frame; dapx: % of multi-draw packets (a floor then) */
    long long prims = -1;                   /* primitives sent a frame (prims=, before culling); -1: unknown */
    int papx = -1;                          /* % of the draws whose primitives were guessed (papx=) */
    int gpu_pct = -1;                       /* F5f: GPU busy % over ~1 s (rstat_gpu.h, an upper bound); < 0: unknown */
    bool f5h = false;                       /* F5h: x4's fallback runs - GEN reads "(X2/30)" after its number */
    int fg_eng = 0;       /* FG: the generator of the frames shown - 1 MOTION, 2 FSR3, 3 LSFG; 0 not known */
    unsigned fg_gens = 0; /* FG: generated frames a real one (X2 = 1) */
    int hdr = -1;                           /* OUT: 1 HDR 10-bit, 0 SDR 8-bit */
    bool bottom = false;                    /* the rows against the screen's bottom edge */
};
/* white, amber when warm, red when hot */
static md_rgb md_level_col(int v, int warn, int hot)
{
    return v >= hot ? md_rgb{255, 92, 110} : v >= warn ? md_rgb{255, 196, 96} : md_rgb{242, 244, 250};
}
static void md_num(char *s, size_t n, int v, const char *unit)
{
    if (v < 0)
        snprintf(s, n, "--");
    else
        snprintf(s, n, "%d%s", v, unit);
}
/* text with a soft dark shadow (readable over bright scenes); returns the pen's end */
static float md_stext(uint16_t *cv, float x, float y, const char *s, md_rgb k)
{
    g_md_text_a = 0.55f;
    md_text(cv, MF_STAT, x + 2.f, y + 2.f, s, md_rgb{0, 0, 0}, 1.f);
    g_md_text_a = 1.f;
    return md_text(cv, MF_STAT, x, y, s, k, 1.f);
}
static void md_render_stats(uint16_t *cv, const md_stats_view &v)
{
    g_md_cw = MS_W, g_md_ch = MS_H;
    memset(cv, 0, (size_t)MS_W * MS_H * 8u);
    const md_rgb LABEL = {176, 182, 204}, VAL = {242, 244, 250};
    const float x0 = 24.f, gap = 9.f, line = 34.f; /* a small margin from the screen's corner */
    char s[32];
    float y = 18.f;
    /* a banner line's pen: the margin from the left, or as far from the right edge (its shadow inside the picture) */
    const auto bx = [&](const char *s) { return v.right ? (float)MS_W - x0 - 2.f - md_text_w(MF_STAT, s, 1.f) : x0; };
    if (v.note1 && v.note1[0]) /* the status banner: pink like the menu's title line, its second line in the label grey */
    {
        md_stext(cv, bx(v.note1), y, v.note1, md_rgb{255, 120, 230});
        y += line;
        if (v.note2 && v.note2[0])
        {
            md_stext(cv, bx(v.note2), y, v.note2, LABEL);
            y += line;
        }
        y += 6.f;
    }
    if (!v.rows)
        return;
    /* 40 REAL   120 TOTAL */
    md_num(s, sizeof(s), v.real_fps, "");
    float x = md_stext(cv, x0, y, s, VAL) + gap;
    x = md_stext(cv, x, y, "REAL", LABEL) + 3.f * gap;
    md_num(s, sizeof(s), v.total_fps, "");
    x = md_stext(cv, x, y, s, VAL) + gap;
    md_stext(cv, x, y, "TOTAL", LABEL);
    /* the rows in three columns: label, temperature / duty, use / clock */
    const float c1 = x0 + 80.f, c2 = c1 + 96.f;
    /* CPU 63°C 47% */
    y += line;
    md_stext(cv, x0, y, "CPU", LABEL);
    md_num(s, sizeof(s), v.cpu_c, "°C");
    md_stext(cv, c1, y, s, v.cpu_c < 0 ? LABEL : md_level_col(v.cpu_c, 70, 85));
    md_num(s, sizeof(s), v.cpu_pct, "%");
    md_stext(cv, c2, y, s, VAL);
    /* GPU 71°C 2230 MHZ */
    y += line;
    md_stext(cv, x0, y, "GPU", LABEL);
    md_num(s, sizeof(s), v.gpu_c, "°C");
    md_stext(cv, c1, y, s, v.gpu_c < 0 ? LABEL : md_level_col(v.gpu_c, 70, 85));
    md_num(s, sizeof(s), v.gpu_mhz, " MHZ");
    md_stext(cv, c2, y, s, VAL);
    /* FAN 38% */
    y += line;
    md_stext(cv, x0, y, "FAN", LABEL);
    md_num(s, sizeof(s), v.fan_pct, "%");
    md_stext(cv, c1, y, s, v.fan_pct < 0 ? LABEL : md_level_col(v.fan_pct, 70, 90));
    /* APU 212 W (sceKernelGetSocPowerConsumption: its 8 lanes in mW, summed as PrefBar does, which calls it the SoC /
     * APU power) */
    y += line;
    md_stext(cv, x0, y, "APU", LABEL);
    md_num(s, sizeof(s), v.power_w, " W");
    md_stext(cv, c1, y, s, v.power_w < 0 ? LABEL : VAL);
}

/* ---- F4z: the stats bar in OnionHEN Mod's look (owner, 2026-12-09: the same bar, coloured, "lấy code từ onionhen cho
 * vào"). Ported from onionHEN-b3: the fields' labels, groups and cont flags from
 * libonion_settings/include/onion/overlay_fields.hpp (kFields, kGroupColors), the packing from
 * shellui/src/overlay_mod.cpp layout_bar(), the values as include/onion/fg_status.hpp and format_value() write them.
 * Three differences, the module not being the shell: the module's bitmap font (MF_STAT, DejaVu Sans Bold 26 px), a band
 * as wide as the longest row (the picture is 18 tiles, not the screen), the fields of the owner's bar in a fixed order.
 * Drawn top centre; bottom centre while OnionHEN Mod's own bar is on at the top (menu.inc menu_bar_kind). ---- */
#define MB_W 2304 /* 18 tiles: x 768..3071 */
#define MB_H 128  /* one tile row: up to three rows of 42 px */
#define MB_TW (MB_W / 128u)
#define MB_TX0 ((MD_BUF_TPR - MB_TW) / 2u)
#define MB_TY_TOP 0u
#define MB_TY_BOTTOM 16u    /* y 2048..2175 of the display buffer */
#define MB_VIS_BOTTOM 112.f /* ... whose last shown line is 2159 */
enum
{
    MB_PERF,
    MB_CPU,
    MB_GPU,
    MB_MEM,
    MB_PWR
};
static const md_rgb k_mb_group[5] = {{255, 230, 0}, {102, 255, 102}, {179, 102, 255}, {255, 179, 77}, {51, 224, 255}};
struct mb_field
{
    const char *label; /* kFields' bar_label */
    uint8_t group;
    bool cont; /* a second value under the label before it (CPU 66°C 26%) */
};
enum
{
    MBF_FRAME,
    MBF_REAL,
    MBF_GEN,
    MBF_FG, /* the generator running: "LSFG X2", "MOTION X2", "FSR3 X3", "OFF" */
    MBF_CPU_C,
    MBF_CPU_PCT,
    MBF_GPU_C,
    MBF_GPU_MHZ,
    MBF_GPU_PCT, /* F5f: GPU busy %, a second cont value under GPU (CPU 66°C 26% | GPU 61°C 2230MHz 63%) */
    MBF_FAN,
    MBF_RENDER,
    MBF_DRAW,
    MBF_PRIM,
    MBF_UPS,
    MBF_APU,
    MBF_OUT,
    MBF_COUNT
};
static const mb_field k_mb_fields[MBF_COUNT] = {
    {"FRAME", MB_PERF, false}, {"REAL", MB_PERF, false},  {"GEN", MB_PERF, false},    {"FG", MB_PERF, false},
    {"CPU", MB_CPU, false},
    {"CPU", MB_CPU, true},     {"GPU", MB_GPU, false},    {"GPU", MB_GPU, true},      {"GPU", MB_GPU, true},
    {"FAN", MB_PWR, false},
    {"RENDER", MB_PERF, false}, {"DRAW", MB_GPU, false},  {"PRIM", MB_GPU, false},    {"UPS", MB_PERF, false},
    {"APU", MB_PWR, false},    {"OUT", MB_PERF, false}};
#define MB_ARROW "\xE2\x86\x92"
/* fg_status.hpp detail::fps_tenths / fmt_tenths / fmt_size */
static unsigned mb_tenths(unsigned x100)
{
    return (x100 + 5u) / 10u;
}
static int mb_size(char *b, size_t n, unsigned w, unsigned h)
{
    const unsigned wide = h * 16u / 9u;
    if (w + 2u >= wide && w <= wide + 2u)
        return snprintf(b, n, "%up", h);
    return snprintf(b, n, "%ux%u", w, h);
}
/* fg_status.hpp format_ups: "FSR4-SOLIZ 1080p → 1440p", "TAA 1440p", "OFF", + " (APPLYING)" / " (NOT APPLIED)" */
static bool mb_ups(char *b, size_t n, const md_stats_view &v)
{
    static const char *const names[4] = {"OFF", "TAA", "FSR4-SOLIZ", "FSR4"};
    b[0] = 0;
    const char *name = v.ups >= 0 && v.ups < 4 ? names[v.ups] : nullptr;
    const bool have_in = v.rin_w && v.rin_h, have_out = v.rout_w && v.rout_h;
    if (!name && !have_in && !have_out)
        return false;
    const char *ul = v.ul == 1 ? " (APPLYING)" : v.ul == 2 ? " (NOT APPLIED)" : "";
    if (v.ups == 0 && !have_in)
    {
        snprintf(b, n, "OFF%s", ul);
        return true;
    }
    size_t len = 0;
    auto put = [&](int k) {
        if (k > 0)
            len = len + (size_t)k >= n ? n - 1 : len + (size_t)k;
    };
    if (name)
        put(snprintf(b, n, "%s", name));
    char a[24] = "", c[24] = "";
    if (have_in)
        mb_size(a, sizeof(a), v.rin_w, v.rin_h);
    if (have_out)
        mb_size(c, sizeof(c), v.rout_w, v.rout_h);
    const char *sep = len ? " " : "";
    if (have_in && have_out && (v.rin_w != v.rout_w || v.rin_h != v.rout_h))
        put(snprintf(b + len, n - len, "%s%s " MB_ARROW " %s", sep, a, c));
    else if (have_out)
        put(snprintf(b + len, n - len, "%s%s", sep, c));
    else if (have_in)
        put(snprintf(b + len, n - len, "%s%s", sep, a));
    if (len > 0 && ul[0])
        put(snprintf(b + len, n - len, "%s", ul));
    return len > 0;
}
#define MB_BG_A (96.f / 255.f) /* the band's black: 38 % (it was 180/255 = 71 % until F5e) */
/* a piece of the bar's text over the lighter band: a soft black shadow 2 px down and right, then the text */
static void mb_text(uint16_t *cv, float x, float y, const char *s, md_rgb k)
{
    g_md_text_a = 0.6f;
    md_text(cv, MF_STAT, x + 2.f, y + 2.f, s, md_rgb{0, 0, 0}, 0.f);
    g_md_text_a = 1.f;
    md_text(cv, MF_STAT, x, y, s, k, 0.f);
}
/* the rows it took (0: nothing to show) */
static int md_render_bar(uint16_t *cv, const md_stats_view &v)
{
    g_md_cw = MB_W, g_md_ch = MB_H;
    memset(cv, 0, (size_t)MB_W * MB_H * 8u);
    /* 1. the values (a field without one is left out, as format_value returning false) */
    const md_rgb WHITE = {255, 255, 255};
    char val[MBF_COUNT][64];
    md_rgb vrgb[MBF_COUNT];
    bool have[MBF_COUNT] = {};
    auto put = [&](int f, md_rgb k) -> char * {
        have[f] = true, vrgb[f] = k;
        return val[f];
    };
    const unsigned rt = v.real_x100 ? mb_tenths(v.real_x100) : 0u, tt = v.frame_x100 ? mb_tenths(v.frame_x100) : 0u;
    if (tt)
        snprintf(put(MBF_FRAME, WHITE), 64, "%u.%u", tt / 10u, tt % 10u);
    else if (v.total_fps >= 0)
        snprintf(put(MBF_FRAME, WHITE), 64, "%d", v.total_fps);
    if (rt)
        snprintf(put(MBF_REAL, WHITE), 64, "%u.%u", rt / 10u, rt % 10u);
    else if (v.real_fps >= 0)
        snprintf(put(MBF_REAL, WHITE), 64, "%d", v.real_fps);
    /* GEN: FRAME - REAL as the two round (format_gen), "0.0" while frame generation is off */
    const unsigned gt = tt > rt ? tt - rt : 0u;
    /* F5h: the dynamic count's x4 fallback (30 real + 1 generated, 2 vblanks each) - MF_STAT has no '+' */
    const char *const gx = v.f5h && v.fg_on ? " (X2/30)" : "";
    if (v.f4 && !v.fg_on)
        snprintf(put(MBF_GEN, WHITE), 64, "0.0");
    else if (rt && tt)
        snprintf(put(MBF_GEN, WHITE), 64, "%u.%u%s", gt / 10u, gt % 10u, gx);
    else if (v.total_fps >= 0 && v.real_fps >= 0)
        snprintf(put(MBF_GEN, WHITE), 64, "%d%s", v.total_fps - v.real_fps, gx);
    /* FG: which generator makes the frames shown (the status line's eng=), with its count; only from F4's fresh numbers */
    if (v.f4)
    {
        static const char *const engs[3] = {"MOTION", "FSR3", "LSFG"};
        if (!v.fg_on)
            snprintf(put(MBF_FG, WHITE), 64, "OFF");
        else if (v.fg_eng >= 1 && v.fg_eng <= 3) /* a generator not known yet: left out (GEN has the numbers) */
        {
            const char *const e = engs[v.fg_eng - 1];
            if (v.fg_gens >= 1u && v.fg_gens <= 9u)
                snprintf(put(MBF_FG, WHITE), 64, "%s X%u", e, 1u + v.fg_gens);
            else
                snprintf(put(MBF_FG, WHITE), 64, "%s", e);
        }
    }
    if (v.cpu_c >= 0)
        snprintf(put(MBF_CPU_C, md_level_col(v.cpu_c, 70, 85)), 64, "%d°C", v.cpu_c);
    if (v.cpu_pct >= 0)
        snprintf(put(MBF_CPU_PCT, WHITE), 64, "%d%%", v.cpu_pct);
    if (v.gpu_c >= 0)
        snprintf(put(MBF_GPU_C, md_level_col(v.gpu_c, 70, 85)), 64, "%d°C", v.gpu_c);
    if (v.gpu_mhz > 0)
        snprintf(put(MBF_GPU_MHZ, WHITE), 64, "%dMHz", v.gpu_mhz);
    if (v.gpu_pct >= 0 && v.gpu_pct <= 100) /* F5f */
        snprintf(put(MBF_GPU_PCT, WHITE), 64, "%d%%", v.gpu_pct);
    if (v.fan_pct >= 0)
        snprintf(put(MBF_FAN, md_level_col(v.fan_pct, 70, 90)), 64, "%d%%", v.fan_pct);
    if (v.rin_w && v.rin_h)
        snprintf(put(MBF_RENDER, WHITE), 64, "%ux%u", v.rin_w, v.rin_h);
    if (v.draws >= 0)
        snprintf(put(MBF_DRAW, WHITE), 64, "%s%d", v.dapx >= 5 ? "~" : "", v.draws);
    if (v.prims > 0) /* fg_status.hpp format_prims: "845", "845K", "2.35M"; ~ when 5 % or more were guessed */
    {
        const char *apx = v.papx >= 5 ? "~" : "";
        const unsigned long long p = (unsigned long long)v.prims;
        if (p < 1000u)
            snprintf(put(MBF_PRIM, WHITE), 64, "%s%llu", apx, p);
        else if (p < 999500u)
            snprintf(put(MBF_PRIM, WHITE), 64, "%s%lluK", apx, (p + 500u) / 1000u);
        else
        {
            const unsigned long long h = (p + 5000u) / 10000u; /* hundredths of a million */
            snprintf(put(MBF_PRIM, WHITE), 64, "%s%llu.%02lluM", apx, h / 100u, h % 100u);
        }
    }
    {
        char u[64];
        if (mb_ups(u, sizeof(u), v))
            memcpy(put(MBF_UPS, WHITE), u, sizeof(u));
    }
    if (v.power_w > 0)
        snprintf(put(MBF_APU, WHITE), 64, "%dW", v.power_w);
    if (v.hdr == 0 || v.hdr == 1)
        snprintf(put(MBF_OUT, WHITE), 64, "%s", v.hdr ? "HDR 10-BIT" : "SDR 8-BIT");

    /* 2. layout_bar: cells by group, a cont field under the same label merged, OnionHEN's gaps x (26 px / kRefFontSize
     * 18) */
    const float scale = 26.f / 18.f;
    const float pair_gap = 8.f * scale, val_gap = 10.f * scale, sep_gap = 10.f * scale, after_sep = 16.f * scale;
    const float inset = 24.f; /* overlay_layout.hpp kEdgeInset */
    const float max_w = (float)MB_W - 2.f * inset, row_h = 42.f, margin_top = 7.f;
    struct piece
    {
        const char *text;
        float w;
        md_rgb k;
    };
    /* A field puts one or two pieces in its cell (label + value), and a field without a value is left out, so the fields
     * of one group around it join one cell: up to every field in one cell. 8 was too few: with no sensor readings
     * and no DRAW / PRIM yet (the bar's first second), FRAME REAL GEN RENDER UPS OUT made 12 pieces and the 10th wrote
     * over n (2026-12-10, F4z: SIGSEGV in menu_thread the moment STATS went on; tests/statbar_test.cpp). */
    struct cell
    {
        piece p[2 * MBF_COUNT];
        float gap[2 * MBF_COUNT];
        int n;
        float w;
    };
    cell cells[MBF_COUNT];
    int nc = 0, last_group = -1;
    const char *last_label = nullptr;
    for (int f = 0; f < MBF_COUNT; f++)
    {
        if (!have[f])
            continue;
        const mb_field &info = k_mb_fields[f];
        if (info.group != last_group)
        {
            cells[nc++] = cell{};
            last_group = info.group;
            last_label = nullptr;
        }
        cell &c = cells[nc - 1];
        const bool merge = info.cont && last_label && strcmp(last_label, info.label) == 0;
        if (!merge)
        {
            if (c.n)
                c.gap[c.n - 1] = val_gap;
            c.p[c.n] = piece{info.label, md_text_w(MF_STAT, info.label, 0.f), k_mb_group[info.group]};
            c.gap[c.n++] = pair_gap;
        }
        else if (c.n)
            c.gap[c.n - 1] = val_gap;
        c.p[c.n] = piece{val[f], md_text_w(MF_STAT, val[f], 0.f), vrgb[f]};
        c.gap[c.n++] = 0.f;
        last_label = info.label;
    }
    if (!nc)
        return 0;
    for (int i = 0; i < nc; i++)
    {
        cells[i].w = 0.f;
        for (int k = 0; k < cells[i].n; k++)
            cells[i].w += cells[i].p[k].w + cells[i].gap[k];
    }
    /* 3. greedy rows */
    const float sep_w = md_text_w(MF_STAT, "|", 0.f), sep_span = sep_gap + sep_w + after_sep;
    int row_first[MBF_COUNT + 1], nrows = 0;
    float row_w[MBF_COUNT];
    for (int i = 0; i < nc; i++)
        if (nrows == 0 || row_w[nrows - 1] + sep_span + cells[i].w > max_w) /* a new row (never an empty one) */
            row_first[nrows] = i, row_w[nrows++] = cells[i].w;
        else
            row_w[nrows - 1] += sep_span + cells[i].w;
    row_first[nrows] = nc;
    /* 4. the band behind the rows, as wide as the longest row: black at MB_BG_A (F5e, owner 2026-12-11: lighter than
     * overlay_mod.cpp's kBgAlpha 180/255, so the game shows through; the text gets md_stext's shadow in step 5 to stay
     * readable over a bright picture) */
    float wmax = 0.f;
    for (int r = 0; r < nrows; r++)
        wmax = md_max(wmax, row_w[r]);
    float top = v.bottom ? MB_VIS_BOTTOM - (float)nrows * row_h : 0.f;
    if (top < 0.f)
        top = 0.f;
    {
        int x0 = (int)(((float)MB_W - wmax) / 2.f - inset), x1 = (int)(((float)MB_W + wmax) / 2.f + inset + 1.f);
        int y0 = (int)top, y1 = (int)(top + (float)nrows * row_h);
        md_box(x0, y0, x1, y1);
        uint16_t bg[4] = {0, 0, 0, 0};
        md_over(bg, md_rgb{0, 0, 0}, MB_BG_A);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
                memcpy(md_px(cv, x, y), bg, 8);
    }
    /* 5. the text: labels in their group's colour, values white (temperatures and fan amber / red as OnionHEN's
     * level_rgb), the separators light grey (0xBFBFBF), each row centred */
    for (int r = 0; r < nrows; r++)
    {
        float x = ((float)MB_W - row_w[r]) / 2.f;
        if (x < inset)
            x = inset;
        const float y = top + (float)r * row_h + margin_top;
        for (int i = row_first[r]; i < row_first[r + 1]; i++)
        {
            if (i > row_first[r])
            {
                x += sep_gap;
                mb_text(cv, x, y, "|", md_rgb{191, 191, 191});
                x += sep_w + after_sep;
            }
            const cell &c = cells[i];
            for (int k = 0; k < c.n; k++)
            {
                mb_text(cv, x, y, c.p[k].text, c.p[k].k);
                x += c.p[k].w + c.gap[k];
            }
        }
    }
    return nrows;
}

/* ---- the display layout ---- */
static uint32_t g_md_dx[128], g_md_dy[128];
static void md_init_tiling(void)
{
    for (uint32_t i = 0; i < 128; i++)
    {
        g_md_dx[i] = ((i << 2) & 0x0Cu) ^ ((i << 5) & 0x380u) ^ ((i << 4) & 0x400u) ^ ((i << 6) & 0x800u) ^
                     ((i << 9) & 0xA000u);
        g_md_dy[i] = ((i << 4) & 0x70u) ^ ((i << 5) & 0xF00u) ^ ((i << 9) & 0x1000u) ^ ((i << 8) & 0x4000u);
    }
}
/* a region texel's index in tile-ordered picture arrays (tw tiles a row, MD_TILE_TEXELS each) */
static inline uint32_t md_tile_index(uint32_t x, uint32_t y, uint32_t tw)
{
    return ((y >> 7) * tw + (x >> 7)) * MD_TILE_TEXELS + ((g_md_dx[x & 127] ^ g_md_dy[y & 127]) >> 2);
}
/* a picture blended into the display buffers: its tiles, and its arrays in the display format (md_convert) */
struct md_layer
{
    uint32_t tx0, ty0, tw, th; /* its first tile and tile counts in the display buffer (30 tiles a row) */
    const uint32_t *col;
    const uint8_t *alpha;
    bool hdr;
};

/* the canvas -> the menu arrays in the display format. col: MD_TILES * MD_TILE_TEXELS texels; alpha: as many bytes
 * (HDR only; SDR keeps alpha in the texel's top byte) */
static void md_convert(const uint16_t *cv, uint32_t *col, uint8_t *alpha, bool hdr, uint32_t w = MD_W,
                       uint32_t h = MD_H)
{
    const uint32_t tw = w / 128u;
    for (uint32_t y = 0; y < h; y++)
    {
        const uint16_t *c = cv + (size_t)y * w * 4u;
        uint64_t last_key = ~0ull; /* the previous texel of the row: most of the panel repeats along a row */
        uint32_t last_col = 0;
        uint8_t last_a = 0;
        for (uint32_t x = 0; x < w; x++, c += 4)
        {
            const uint32_t idx = md_tile_index(x, y, tw);
            if (hdr)
            {
                uint64_t key;
                memcpy(&key, c, 8);
                if (key == last_key)
                {
                    col[idx] = last_col;
                    alpha[idx] = last_a;
                    continue;
                }
                last_key = key;
            }
            const uint32_t a8 = ((uint32_t)c[3] * 255u + 32767u) / 65535u;
            if (!hdr)
            {
                uint32_t r = ((uint32_t)c[0] * 255u + 32767u) / 65535u, g = ((uint32_t)c[1] * 255u + 32767u) / 65535u,
                         b = ((uint32_t)c[2] * 255u + 32767u) / 65535u;
                col[idx] = r | (g << 8) | (b << 16) | (a8 << 24);
                continue;
            }
            if (!a8)
            {
                col[idx] = last_col = 0;
                alpha[idx] = last_a = 0;
                continue;
            }
            /* unpremultiply -> sRGB code -> linear -> BT.2020 -> PQ code, premultiplied again */
            const float inv = 255.f / (float)c[3];
            float lin[3];
            for (int k = 0; k < 3; k++)
            {
                int code = (int)((float)c[k] * inv + 0.5f);
                lin[k] = g_mf_srgb_lin[code < 0 ? 0 : code > 255 ? 255 : code];
            }
            const float l2020[3] = {0.6274f * lin[0] + 0.3293f * lin[1] + 0.0433f * lin[2],
                                    0.0691f * lin[0] + 0.9195f * lin[1] + 0.0114f * lin[2],
                                    0.0164f * lin[0] + 0.0880f * lin[1] + 0.8956f * lin[2]};
            uint32_t pq[3];
            for (int k = 0; k < 3; k++)
            {
                const int i = (int)(md_sqrt(md_clip01(l2020[k])) * 4095.f + 0.5f);
                pq[k] = (uint32_t)g_mf_pq[i > 4095 ? 4095 : i] * a8 / 255u;
            }
            col[idx] = last_col = pq[0] | (pq[1] << 10) | (pq[2] << 20);
            alpha[idx] = last_a = (uint8_t)a8;
        }
    }
}

/* one tile: dst = menu + src * (1 - alpha), 8 texels at a time, streaming stores */
__attribute__((target("avx2"))) static void md_blend_tile_sdr(uint8_t *dst, const uint8_t *src, const uint32_t *col)
{
    const __m256i z = _mm256_setzero_si256(), k256 = _mm256_set1_epi16(256);
    for (uint32_t i = 0; i < MD_TILE_TEXELS; i += 8)
    {
        const __m256i d = _mm256_load_si256((const __m256i *)(src + i * 4u));
        const __m256i s = _mm256_load_si256((const __m256i *)(col + i));
        if (_mm256_testz_si256(s, s)) /* nothing of the menu here */
        {
            _mm256_stream_si256((__m256i *)(dst + i * 4u), d);
            continue;
        }
        const __m256i slo = _mm256_unpacklo_epi8(s, z), shi = _mm256_unpackhi_epi8(s, z);
        __m256i alo = _mm256_shufflehi_epi16(_mm256_shufflelo_epi16(slo, 0xFF), 0xFF);
        __m256i ahi = _mm256_shufflehi_epi16(_mm256_shufflelo_epi16(shi, 0xFF), 0xFF);
        alo = _mm256_sub_epi16(_mm256_sub_epi16(k256, alo), _mm256_srli_epi16(alo, 7)); /* 256 - a - a/128 */
        ahi = _mm256_sub_epi16(_mm256_sub_epi16(k256, ahi), _mm256_srli_epi16(ahi, 7));
        const __m256i dlo = _mm256_srli_epi16(_mm256_mullo_epi16(_mm256_unpacklo_epi8(d, z), alo), 8);
        const __m256i dhi = _mm256_srli_epi16(_mm256_mullo_epi16(_mm256_unpackhi_epi8(d, z), ahi), 8);
        _mm256_stream_si256((__m256i *)(dst + i * 4u), _mm256_adds_epu8(_mm256_packus_epi16(dlo, dhi), s));
    }
}
__attribute__((target("avx2"))) static void md_blend_tile_hdr(uint8_t *dst, const uint8_t *src, const uint32_t *col,
                                                               const uint8_t *alpha)
{
    const __m256i m10 = _mm256_set1_epi32(0x3ff), k256 = _mm256_set1_epi32(256),
                  top = _mm256_set1_epi32((int)0xC0000000u);
    for (uint32_t i = 0; i < MD_TILE_TEXELS; i += 8)
    {
        const __m256i d = _mm256_load_si256((const __m256i *)(src + i * 4u));
        const __m256i a = _mm256_cvtepu8_epi32(_mm_loadl_epi64((const __m128i *)(alpha + i)));
        if (_mm256_testz_si256(a, a))
        {
            _mm256_stream_si256((__m256i *)(dst + i * 4u), d);
            continue;
        }
        const __m256i s = _mm256_load_si256((const __m256i *)(col + i));
        const __m256i ia = _mm256_sub_epi32(_mm256_sub_epi32(k256, a), _mm256_srli_epi32(a, 7));
        __m256i out = _mm256_and_si256(d, top);
        for (int sh = 0; sh < 30; sh += 10)
        {
            const __m256i dc = _mm256_and_si256(_mm256_srli_epi32(d, sh), m10);
            const __m256i sc = _mm256_and_si256(_mm256_srli_epi32(s, sh), m10);
            const __m256i c =
                _mm256_min_epu32(_mm256_add_epi32(_mm256_srli_epi32(_mm256_mullo_epi32(dc, ia), 8), sc), m10);
            out = _mm256_or_si256(out, _mm256_slli_epi32(c, sh));
        }
        _mm256_stream_si256((__m256i *)(dst + i * 4u), out);
    }
}
__attribute__((target("avx2"))) static void md_copy_tile(uint8_t *dst, const uint8_t *src)
{
    for (uint32_t o = 0; o < 65536u; o += 128)
    {
        const __m256i a = _mm256_load_si256((const __m256i *)(src + o));
        const __m256i b = _mm256_load_si256((const __m256i *)(src + o + 32));
        const __m256i c = _mm256_load_si256((const __m256i *)(src + o + 64));
        const __m256i e = _mm256_load_si256((const __m256i *)(src + o + 96));
        _mm256_stream_si256((__m256i *)(dst + o), a);
        _mm256_stream_si256((__m256i *)(dst + o + 32), b);
        _mm256_stream_si256((__m256i *)(dst + o + 64), c);
        _mm256_stream_si256((__m256i *)(dst + o + 96), e);
    }
}
/* a whole frame (bytes: whole tiles, 30 to a row) into a display buffer, each layer blended into its tiles on the way
 * (layers do not overlap) */
static void md_copy_frame(void *dst, const void *src, size_t bytes, const md_layer *ly, int nly)
{
    const size_t tiles = bytes / 65536u;
    for (size_t t = 0; t < tiles; t++)
    {
        uint8_t *d = (uint8_t *)dst + t * 65536u;
        const uint8_t *s = (const uint8_t *)src + t * 65536u;
        const uint32_t tx = (uint32_t)(t % MD_BUF_TPR), ty = (uint32_t)(t / MD_BUF_TPR);
        const md_layer *l = nullptr;
        for (int i = 0; i < nly && !l; i++)
            if (ly[i].col && tx >= ly[i].tx0 && tx < ly[i].tx0 + ly[i].tw && ty >= ly[i].ty0 &&
                ty < ly[i].ty0 + ly[i].th)
                l = &ly[i];
        if (l)
        {
            const size_t k = (size_t)(ty - l->ty0) * l->tw + (tx - l->tx0);
            if (l->hdr)
                md_blend_tile_hdr(d, s, l->col + k * MD_TILE_TEXELS, l->alpha + k * MD_TILE_TEXELS);
            else
                md_blend_tile_sdr(d, s, l->col + k * MD_TILE_TEXELS);
        }
        else
            md_copy_tile(d, s);
    }
    if (tiles * 65536u < bytes)
        memcpy((uint8_t *)dst + tiles * 65536u, (const uint8_t *)src + tiles * 65536u, bytes - tiles * 65536u);
    _mm_sfence();
}
