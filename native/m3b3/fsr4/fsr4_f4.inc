/* fsr4_f4.inc - F4 of the FSR4 fork (THIET-KE-FSR4-MVFG.md): the student chain on screen, in place of the game's TAA
 * output, switched live from the menu (Upscaling > Upscaler > FSR4, /data/viceFx/ps5-fg-upscaler-fsr4).
 *
 * Built only with G6_FSR4_F4=1 (toolchain/fsr4/build-f1-wsl.sh), in the FULL module (menu, live upscaler switch);
 * frame generation is forced off in this build (loop_label_inline.inc: gens 0).
 *
 * FSR4 rides on GAME TAA's machinery (upscale_live.inc): the game renders small and its TAA upscales to the output,
 * as with GAME TAA. Then, each frame, right after the game's upscaler recorded its commands (mv_apply_hook), a block
 * built ahead by the frame worker is copied into the game's own command buffer: the exposure (1 small kernel), then
 * the kernels of the chain (13: the student; 14: the teacher), reading the game's colour / depth / motion through the game's own descriptors and
 * storing the result over the TAA's output, through its descriptor too. What the game does after its upscaler
 * (post-processing, UI) then runs on FSR4's picture. A frame without a block shows the TAA's picture: never a hole.
 * F4e: only rgb is replaced - the last kernel loads each texel's alpha and stores it back (up to F4d it stored 0; the
 * game's TAA writes real data there, F2b's dumps: mean ~4.7k, correlated with luminance, so something may read it).
 *
 * F4c: a second family, the TEACHER - FSR4-Lite FP16, chain fp16P5h, 14 kernels (Upscaler > FSR4 FULL,
 * /data/viceFx/ps5-fg-upscaler-fsr4full) - for the same three pairs (P5h_q, P5h_4, P5h_4q), through the same insertion, the
 * same exposure kernel and the same 112-byte UBO (the two generators write the same struct). Only the chain picked
 * holds memory; FSR4 <-> FSR4 FULL frees one and builds the other (GAME TAA shows for those seconds). And a test
 * switch, /data/viceFx/ps5-fg-fsr4-jitflip (menu: FSR4 jitter FLIPPED): the jitter negated in the UBO, for both families.
 *
 * F4d: both families also for the game's LAUNCH render profiles (Game patches > Launch resolution: BALANCED 2240x1260,
 * FAST 2112x1188, PERF 1984x1116, each into 2560x1440; the game then renders that size from boot and no live render
 * switch - no reset of the game's - is needed). They are the 1080p -> 1440p kernels as they are: the render size
 * reaches a chain through its UBO and the game's descriptors only, so all pairs of a family with the same output
 * share kernels, images and scratch. The negated jitter is now the default (the owner's eye on the console: clearly
 * less ghosting and flicker); the test row has four values (F4_FLAG_JIT_*).
 *
 * Three chains a family, by the live (render, output) pair: 1920x1080 -> 2560x1440 (S3_stuq), 1920x1080 -> 3840x2160
 * (S3_stu4) and 2560x1440 -> 3840x2160 (S3_stu4q; today's live upscaler switch renders 1080p or 720p at a 4K output,
 * upscale_live.inc's ul_switch_mode, so this pair only shows up once that offers 1440p). Any other pair: nothing is
 * inserted (the TAA shows). Only the pair in use holds memory; a change of pair frees the old chain (after the GPU ran
 * its last block) and builds the other (~2 s, the TAA shows meanwhile). The two 4K chains are the same kernels and
 * the same output-size images: going from one to the other keeps everything (f4_tick).
 *
 * Threads:
 *   frame worker (f4_poll twice a second, f4_tick every loop): every Vulkan call - compiles (one kernel a tick),
 *     allocations, and each frame's block: recorded into one of F4_RING command buffers and turned into words
 *     (ps5vk_ps5_build_inline), at most 2 blocks ahead of the game.
 *   the game's render thread (f4_apply_before / f4_apply_after, from mv_apply_hook): memory only - it compares the
 *     live descriptors with the ones the next block was built for, writes the frame's constants into the block's own
 *     UBO, and copies the words (sceAgcCbNop + memcpy). It never waits, allocates, logs or calls Vulkan.
 *   status thread: /data/viceFx/ps5-fg-status.txt once a second (the OnionHEN Mod overlay), the counters every 15 s.
 *
 * In-stream order: every dispatch ps5vk records ends with a barrier (a RELEASE_MEM writing a fence value at the end of
 * the pipe + a wait for it). In a block replayed from the game's stream those must not use the device's fence: the
 * module's own queue (the menu's blend) writes it too, in another order, and a wait could then never pass. So the
 * block's barriers are rewritten to a fence of our own (a qword in the frame-label page) with values that rise in
 * build order = run order, and one more barrier opens the block: everything the game recorded before it (its TAA) has
 * finished and is in memory before the chain reads and overwrites it.
 *
 * Exposure: F2b measured it on the CPU from a readback (mean luminance; 1 inside 0.02..2.0, else 0.18 / mean). Here
 * the same formula runs on the GPU inside the block - no readback, nothing waits. F4f: ONE kernel, one dispatch of one
 * workgroup (f4_exp.comp); up to F4e it was two (f4_exp_a.comp, f4_exp_b.comp), each with its barrier in front of the
 * chain's first kernel. A block is now the chain's kernels + 1 dispatch, with as many in-stream barriers.
 * F4e: it follows the scene smoothly (1/16 of the way a frame, in the log domain) and the chain's history is never
 * reset for it, as FSR4 runs in a game whose auto-exposure drifts. Up to F4d it was held and moved in steps: only
 * when the scene changed by a stop, and the kernel then reset the chain's history itself - with GTA's mean of ~13 that
 * was a full reset at every stop (panning sky <-> street), on the GPU, counted nowhere. That is still there as
 * /data/viceFx/ps5-fg-fsr4-exp-step (menu: FSR4 exposure STEP), to compare. Resets the GPU raised are now counted: the
 * render thread reads a block's reset word back when it takes that block's UBO again, 8 blocks later (f4_apply_after).
 * The game's own exposure is not used: where it lives in the upscaler's inputs was never identified.
 * i6 (issue #6, HDR flicker): the default follows K / the GEOMETRIC mean (log luminance, dark samples weighted out)
 * and only moves when it is 1/4 stop off, then stops within 1/32 stop: bit-identical in a steady scene, and F2b's
 * x11 cliff at a mean of 2.0 is gone. UBO word 27 is now a mode: 0 that, 1 STEP, 2 SMOOTH F7C (F4e..F7c's default,
 * /data/viceFx/ps5-fg-fsr4-exp-f7c), 3 HOLD (a diagnostic: the exposure never moves, /data/viceFx/ps5-fg-fsr4-exp-hold). The
 * state image is 8 x 1 (4 x 1 up to F7c). i6b: mode 0 also holds once the target is within 1/8 stop or has crossed
 * to the other side (i6 chased a still scene's wandering target by a hair a frame: still trees flickered in i6, not
 * in HOLD); 4 SMOOTH i6a keeps i6's rule (/data/viceFx/ps5-fg-fsr4-exp-i6a), and the kernel writes back into word 27 what
 * it did, counted on the 15 s exposure line. All in f4_exp.comp's header. The UBO's preExposure / previous preExposure
 * stay {1, 1}: FSR4's kernels divide pre and post alike by preExposure and none reads the previous one, so they cannot
 * carry an exposure change into the history. */

#define F4_LOG "/data/viceFx/ps5-framegen-logs/ps5-fsr4-f4.txt"
#define F4_STATUS "/data/viceFx/ps5-fg-status.txt"
#define F4_FLAG "/data/viceFx/ps5-fg-upscaler-fsr4" /* the menu's Upscaler row: FSR4 (with /data/viceFx/ps5-fg-upscaler-taa) */
#define F4_FLAG_FULL "/data/viceFx/ps5-fg-upscaler-fsr4full" /* F4c: FSR4 FULL, the teacher chain (with ...-upscaler-taa) */
/* FILM-TAA 8.5: the kill switch - no film over the game's TAA (a TAA variant is drained and freed; FSR4 untouched) */
#define F4_FLAG_FILM_TAA_OFF "/data/viceFx/ps5-fg-film-taa-off"
/* F4d: the jitter's sign in the UBO. No switch: BOTH components negated (the default since F4d). The three switches,
 * the first one found: as the game holds it / only x negated / only y negated. F4c's /data/viceFx/ps5-fg-fsr4-jitflip may
 * still be on a console: it is not read any more and changes nothing. */
#define F4_FLAG_JIT_GAME "/data/viceFx/ps5-fg-fsr4-jit-game"
#define F4_FLAG_JIT_X "/data/viceFx/ps5-fg-fsr4-jit-x"
#define F4_FLAG_JIT_Y "/data/viceFx/ps5-fg-fsr4-jit-y"
/* F4e: the exposure moves in steps of a stop and resets the chain's history (F4c / F4d); no switch: smoothly. i6: the
 * first of the three found; none: the i6 exposure (f4_exp.comp mode 0) */
#define F4_FLAG_EXP_STEP "/data/viceFx/ps5-fg-fsr4-exp-step"
#define F4_FLAG_EXP_F7C "/data/viceFx/ps5-fg-fsr4-exp-f7c"   /* i6: F4e..F7c's smooth exposure (F2b's formula), as it was */
#define F4_FLAG_EXP_HOLD "/data/viceFx/ps5-fg-fsr4-exp-hold" /* i6, a diagnostic: the exposure never moves */
#define F4_FLAG_EXP_I6A "/data/viceFx/ps5-fg-fsr4-exp-i6a"   /* i6b, a diagnostic: i6's mode 0 (stops within 1/32 stop) */
#define F4_FLAG_GAP_RESET "/data/viceFx/ps5-fg-fsr4-gap-reset" /* 2d, a diagnostic: any gap starts the history over (F7c) */
#define F4_FLAG_RCAS_HDR_OFF "/data/viceFx/ps5-fg-fsr4-rcas-hdr-off" /* 2c, a diagnostic: RCAS sharpens HDR highlights (F4l) */
#define F4_FLAG_RCAS_DARK_OFF "/data/viceFx/ps5-fg-fsr4-rcas-dark-off" /* 2e: RCAS sharpens low light as before (night grain) */
#define F4_FLAG_HIST_OFF "/data/viceFx/ps5-fg-fsr4-hist-off" /* 2b, a diagnostic: the history keeps its exposure (F7c) */
#define F4_GAP_BRIDGE 3u /* 2d: a block this many applies after the last one (two frames with none) keeps the history */
#define F4_FLAG_NOTS "/data/viceFx/ps5-fsr4-nots"   /* no GPU timestamps around the block */
/* F4f, EXPERIMENTAL, off unless the switch is there (menu: Game TAA under FSR4 = SKIP): the game's TAA is recorded
 * by the game as always, but on a frame where OUR block went into the stream its DISPATCH packets are turned into NOP
 * packets of the same length, so its compute does not run - the chain overwrites its output anyway. See the insertion
 * in f4_apply_after for when it patches and when it does not. Known side effects:
 *   - the output image's alpha is no longer written by the game: the chain's last kernel keeps the alpha it finds
 *     (F4e), which is then whatever an earlier frame left there;
 *   - the TAA's own history is not updated while frames are skipped (skip_hist.h: except where the game shows it - pause,
 *     map, effects, Focus; 01.003.001 only): after SKIP -> RUN, after FSR4 -> GAME TAA, and on
 *     any single frame our block misses (not ready, other images, no room), the TAA runs on a stale history and its
 *     picture may ghost for a few frames;
 *   - anything else the upscaler's compute passes write besides the output image is not written either. */
#define F4_FLAG_SKIP_TAA "/data/viceFx/ps5-fg-fsr4-skip-taa"
/* the flicker diagnostic (12-17, FABLE-FLICKER-1217 section 3 item 0): while the first is there f4_exp.comp writes each
 * frame's raw means (input, the game's TAA output, our last output, the exposure) into a 512-frame ring and the render
 * thread keeps the game's exposure texel and A beside it; the second (a file) dumps both rings to F4_FLK_OUT once,
 * then is renamed .done. No picture change */
#define F4_FLAG_FLK "/data/viceFx/ps5-fg-fsr4-flk"
#define F4_FLAG_FLK_DUMP "/data/viceFx/ps5-fg-fsr4-flk-dump"
#define F4_FLK_OUT "/data/viceFx/ps5-framegen-logs/ps5-fsr4-flk.txt"
/* fix 1 (12-17, FABLE-PREEXP-1217; f4_exp.comp's header): the game's per-frame pre-exposure, estimated on the GPU
 * against our history. Default: estimated and logged only (word 27 bit 10). PRE_OFF: not estimated (the kernel as
 * before). PRE_LOCK: fix 3, the gain lock on the input's own log mean instead (bit 12) */
#define F4_FLAG_PRE_OFF "/data/viceFx/ps5-fg-fsr4-pre-off"
/* fix 1b: applied by default (bit 11: the UBO's preExposure, state texel 7 for RCAS / halation / the film's k);
 * PRE_MEASURE keeps 1a's behaviour (estimated and logged only) */
#define F4_FLAG_PRE_MEASURE "/data/viceFx/ps5-fg-fsr4-pre-measure"
#define F4_FLAG_PRE_LOCK "/data/viceFx/ps5-fg-fsr4-pre-lock"
/* fx3 (12-18, FABLE-FLARE-1217): the streak's energy steadied on a node grid (f4_hal.comp modes 11, 12), on by default;
 * FLARE_OFF: not planned (fx2's passes, bit for bit); FLARE_MEASURE: the grid's mean kept (mode 11), not applied */
#define F4_FLAG_FLARE_OFF "/data/viceFx/ps5-fg-film-flare-off"
#define F4_FLAG_FLARE_MEASURE "/data/viceFx/ps5-fg-film-flare-measure"
/* flareskip (perf 12-20): the flare's copies (f4_hal.comp mode 10) skip a copy whose taps would read only texels of 0,
 * by fx3's grid (so only with fx3 on or measured), on by default; FLARE_NOSKIP: every copy summed, as before */
#define F4_FLAG_FLARE_NOSKIP "/data/viceFx/ps5-fg-film-flare-noskip"
/* labtile (perf 12-20): Lab grain's lattice noise baked into the template once a frame (f4_grain.comp) where its
 * period divides the tile (wf_grain.h wf_glab_period), on by default; LABTILE_OFF: per pixel in the last dispatch, as
 * before (the same blocks, word for word) */
#define F4_FLAG_LABTILE_OFF "/data/viceFx/ps5-fg-film-labtile-off"
#define F4L(...) flog(F4_LOG, __VA_ARGS__)
#define F4_RING 8u
#define F4_MAX_WORDS 16384u
#define F4_HEAD 25u /* a timestamp (8) + the opening barrier (17) */
#define F4_TAIL 8u  /* a timestamp */
#define F4_KMAX 14 /* a chain's kernels at the most: the student has 13, the teacher 14 (pre, 12 passes, post) */
#define F4_NPIPE (F4_KMAX + 10) /* + the exposure kernel (F4f) + the RCAS kernel (F4l) + the history's rescale (2b)
                                 * + WindyFilm's grain template (step 5a) + its halation / bloom passes (step 5b)
                                 * + the depth of field's four (Step B) + FILM-TAA's copy */
#define F4_PIPE_EXP F4_KMAX
#define F4_PIPE_RCAS (F4_KMAX + 1) /* F4l: FSR4's own sharpening + F4u's colour grade: the last dispatch while either row is on */
#define F4_PIPE_HIST (F4_KMAX + 2) /* 2b (issue #6): f4_hist.comp, the history follows the exposure: right after f4_exp */
#define F4_PIPE_GRAIN (F4_KMAX + 3) /* WindyFilm 5a: f4_grain.comp, the grain template, right before the last dispatch */
#define F4_PIPE_HAL (F4_KMAX + 4) /* WindyFilm 5b: f4_hal.comp, halation and bloom, the passes before the grain's */
#define F4_PIPE_DOFA (F4_KMAX + 5) /* Step B: f4_dofa.comp - the focus, the circles, the tiles (D0-D2) */
#define F4_PIPE_DOFP (F4_KMAX + 6) /* ... f4_dofp.comp, the spread (D3) */
#define F4_PIPE_DOFG (F4_KMAX + 7) /* ... f4_dofg.comp, the gather (D4) */
#define F4_PIPE_DOFZ (F4_KMAX + 8) /* ... f4_dofz.comp, back to full size (D5) */
#define F4_PIPE_PASS (F4_KMAX + 9) /* FILM-TAA: f4_pass.comp, the game's TAA output into the mu-law copy RCAS reads; made at
                                    * the first TAA-film use, kept for the session (f4_variant_destroy frees < F4_KMAX) */
#define WD_FLAG_TEST "/data/viceFx/ps5-fg-dof-test" /* Step B: the depth of field is made this session without WF_CAP_DOF */
#define F4_HIST_GX 64u /* f4_hist.comp's fixed grid (its GRID): it walks the history in strides */
#define F4_HIST_GY 36u
#define F4_NOP1 0xffff1000u /* a one-word type-3 NOP */
/* F4f: the game's own TAA is timed too - one more timestamp packet (the block's own, 8 words) goes into the game's
 * command buffer BEFORE its upscaler records (f4_apply_before), only while a chain is live and the insertion is proven
 * (g_f4_layout == 1), and only with this much room left in the buffer (words), so that it is never these 8 words that
 * fill it */
#define F4_TAA_TS_ROOM 8192u

enum { F4K_SSBO, F4K_UBO, F4K_SIMG, F4K_TEX, F4K_SAMP };
enum
{
    F4R_HIST,
    F4R_VEL,
    F4R_DEPTH,
    F4R_COLOR,
    F4R_RECUR,
    F4R_EXP,
    F4R_REPROJ,
    F4R_SCRATCH,
    F4R_UBO,
    F4R_SAMP,
    F4R_OUT,
    F4R_FILM, /* WindyFilm: the two film tables (g_f4.film) */
    F4R_GRAIN, /* WindyFilm 5a: the grain template (g_f4.grain) */
    F4R_HAL,   /* WindyFilm 5b: the halation / bloom levels (g_f4.hal) */
    F4R_HALP,  /* WindyFilm 5b: a halation pass's UBO slice (g_f4.halp: the block's, f4_set's g_f4_set_pass) */
    F4R_METER, /* WindyFilm PROMPT-5: the k meter's samples (g_f4.meter; f4_exp.comp binding 3) */
    F4R_LENS,  /* lens Step A: the two halves of the lens's curves (g_f4.lens; f4_rcas.comp binding 7) */
    F4R_DOFK,  /* Step B: a DOF dispatch's constants (g_f4.dofp: the block's slice, f4_set's g_f4_set_pass) */
    F4R_DOFS,  /* Step B: the focus state (g_f4.dofs, 64 bytes) */
    F4R_UBO2,  /* Step B: the first RCAS pass's copy of the block's UBO (g_f4.dofp, the block's slice 6) */
    F4R_DOFM,  /* dofmap 2: the bokeh maps' two halves (g_f4.dofm; f4_dofg.comp binding 7) */
    F4R_W /* + the weight buffer's index */
};
struct f4_blob
{
    const char *name;
    const uint8_t *data;
    uint32_t bytes;
};
struct f4_bind
{
    uint16_t n;
    uint8_t kind, role;
};
struct f4_kern
{
    const char *name;
    const uint32_t *spv;
    uint32_t words, gx, gy, nb;
    f4_bind b[12];
};
struct f4_variant
{
    const char *name, *what;
    int family; /* 0: the student (menu FSR4), 1: the teacher (menu FSR4 FULL) */
    uint32_t ow, oh, lw, lh, scratch;
    int nk;
    f4_kern k[F4_KMAX];
};
#include "fsr4_f4_data.h"
/* FILM-TAA (FABLE-FILM-TAA-DESIGN.md 8.1): g_f4.var of the TAA-film variant - no kernels; one copy image at the
 * output, the UBOs and the sets, built when no FSR4 chain is there for the film to ride on (Upscaler OFF, GAME TAA at a
 * pair FSR4 never built). Not a table entry: f4_V() gives every reader of the current chain a variant to name */
#define F4_VAR_TAA F4_NVAR
static const f4_variant k_f4_taav = {"taa-film", "film after the game's TAA", -1, 0u, 0u, 0u, 0u, 0u, 0, {}};
static const f4_variant &f4_V(int v)
{
    return v == F4_VAR_TAA ? k_f4_taav : f4_var_tab[v];
}
#include "wf_film.h" /* WindyFilm: the .f33 table, the film word, films.json (host-tested: tests/run_wf_film_test.sh) */
#include "wf_grain.h" /* WindyFilm 5a: the grain template's constants, the grain word (host-tested there too) */
#include "wf_hal.h"   /* WindyFilm 5b: halation and bloom - the passes' plan (host-tested there too) */
#include "wf_a.h"     /* WindyFilm PROMPT-4: k = A x r x 0.70, A found at run time (host-tested in wf_film_test) */
#include "wl_lens.h"  /* lens Step A: the measured lens's curves (wl_glass.h; host-tested: tests/run_wl_lens_test.sh) */
#include "wd_dof.h"   /* Step B: the block's dispatch order as a list, the depth of field (tests/run_wd_dof_test.sh) */
#include "wd_cine.h"  /* #21 D2: Depth of field CINEMATICS ONLY's test, the rule v1 (tests/run_wd_cine_test.sh) */
#include "wx_fx.h"    /* LENSFX: the vignettes, aberration, barrel, radial blur - the rows and the floats (run_wx_fx_test.sh) */
#include "wl_view.h"  /* lensview #17: the lens's own view as a percent of the game's (tests/run_wl_view_test.sh) */
#include "wd_fov.h"   /* G6: the live field of view for the DOF and natural vignetting (tests/run_wd_fov_test.sh) */
#include "ftaa_pick.h" /* FILM-TAA: the worker's decisions for the film over the game's TAA (run_ftaa_test.sh) */
#include "f4_chunkw.h" /* fx-crash 3: the flicker dump in 4 KiB chunks on the worker's stack (tests/run_f4_chunkw_test.sh) */
#if __has_include("wl_subject.h") /* Step B (B7): THE CHARACTER's source, PRIVATE (setup.sh stages it for our builds) */
#include "wl_subject.h"
static_assert(WLS_NWHY == 9, "the 15 s line's names (f4_subj_names) follow wl_subject.h's");
#endif
/* the block's UBO: the chain's 112 bytes (FSR4's constants, F4l/F4u's words at 92..100, the exposure's at 104..108)
 * + WindyFilm's film word (112) and k (116), the grain word (120) and the block's frame (124), the grain template's
 * constants (128..191, wf_gtemplate) + LENSFX's eight floats (192..223, wx_fx.h wx_ubo; f4_rcas.comp alone reads them;
 * 204 softlens's lens softness)
 * + hdrsdr's HDR-only trim (224..239, F4_HM_AT, wf_film.h wf_hm_vec: four floats of its own, all 0 in every SDR block)
 * + O17's live exposure (240..255, F4_EV_AT, THIET-KE-EV-1218.md: 2^EV as one float, 0 = none; 244..255 zero). The
 * block UBO is then the depth of field's whole slice (WD_SLICE 256) */
#define F4_UBO_BYTES 256u
#define F4_HM_AT 224u
#define F4_EV_AT 240u
static_assert(F4_UBO_BYTES == WD_UBO_BYTES, "the depth of field's first pass copies the whole block UBO");
static_assert(F4_HM_AT + 16u <= F4_UBO_BYTES && F4_HM_AT + 16u <= WD_UBO_BYTES && F4_UBO_BYTES % 16u == 0u,
              "hdrsdr's trim sits inside the block UBO and the depth of field's copy of it");
static_assert(F4_EV_AT == F4_HM_AT + 16u && F4_EV_AT + 16u == F4_UBO_BYTES, "O17's exposure: the block UBO's last 16 bytes");
static_assert(F4_MAXK <= F4_KMAX, "fsr4_f4_data.h: a chain with more kernels than F4_KMAX");
/* F4g: the student (FSR4) was trained for 1.333x-2.0x; a chain of it above 2.0x (720p into 4K, 3.0x) or at 1.0x (F4m,
 * native AA) runs, outside that range - the logs and the menu's pairs line say so. FSR4 FULL is FSR4's own model: 3.0x is its Ultra Performance,
 * and since F7c (make_teacher_chain.py --ultra-4u, gen_f4_h.py F4_TEACHER_ULTRA_4U) FULL runs that model there - up to F7b it
 * ran the quality model at 3.0x too, which breaks into blocks of 3x3 while the camera moves */
/* F4m: render = output - FSR4 as native AA (the game's TAA does not upscale there; QUALITY 1440P + Render 1440P) */
static inline bool f4_native(const f4_variant &V)
{
    return V.lw == V.ow && V.lh == V.oh;
}
/* F4m: also 1.0x (native AA) is outside the student's trained range - unless its checkpoint was trained at 1.0 too
 * (t10n, 12-05: gen_f4_h.py F4_STU_NATIVE from the checkpoint's "trained scales") */
static inline bool f4_untrained(const f4_variant &V)
{
    return V.family == 0 && (V.oh > 2u * V.lh || (f4_native(V) && !F4_STU_NATIVE));
}

/* the four game images a block is built for, and the sizes the upscaler runs at */
struct f4_key
{
    uint32_t w[4][8]; /* colour, depth, motion, the TAA's output */
    uint32_t lw, lh, ow, oh;
};
enum { F4S_NONE = 0, F4S_READY = 1, F4S_CALLED = 2, F4S_MISSED = 3 };
struct f4_slot
{
    volatile int state;
    uint64_t seq;
    uint32_t words;
    int var;
    uint32_t build;
    void *ubo; /* this block's own UBO (F4_UBO_BYTES), mapped */
    bool rcas; /* F4l: the block ends with the RCAS dispatch (F4u: RCAS and / or the colour grade) */
    bool grain; /* WindyFilm 5a: the grain template's dispatch is in front of it (the grain word may be set) */
    uint32_t gword; /* WindyFilm 5a: its grain word, as the template's constants were written for (at the build) */
    uint32_t hal;   /* WindyFilm 5b / 5c: which passes it has in front of the grain's (wf_hplan ran: 1 the halation /
                     * bloom, 2 the streak, 4 Lab's glow, 8 Lab's halo; 0 none - the composite reads only what ran) */
    uint32_t lab;   /* WindyFilm 5e: the grain word's Lab bits for it (12 the glow ran, 13 the halo; 16..23 the bloom's
                     * ease x 1000), 0 without Lab */
    uint32_t mist;  /* FILM3: the grain word's mist bits for it (14 ran, 24..30 K x 100, 31 Black), 0 without */
    bool soft;      /* softlens: its passes made lens softness's Gaussian (wf_hplan ran bit 128): fxa.w may be set */
    uint32_t wrap;  /* Halation Wrap (LENSFX 7.2): the grain word's Wrap bits (7 ran, 15 the mask in level 1, 16..23 its
                     * strength x 32; wf_hal.h wf_hwrap_word), 0 without it - never with lab */
    bool meter;     /* WindyFilm PROMPT-5: the render thread armed the k meter in this slot's last block */
    uint32_t dof;   /* Step B: its plan word (wd_dof.h wd_plan: WD_IN, WD_RC1, WD_RC2), 0 without the depth of field */
    bool lens;      /* lens 12-18: the Depth of field row said now at its build (wd_now): the lens's word and LENSFX's
                     * floats go into its UBO; else 0 (wd_dof.h wd_lens_gate) */
    float dof_e2, dof_ty; /* G6 livefov: the circles' scale (COCS) its DOF slices were built with and the tan it was
                           * built at (0: the hidden file gave it) - the render thread writes COCS at the camera's
                           * live tan into the slices at each insert (wd_fov.h wfv_cocs). 8 bytes a slot */
    bool taa;       /* FILM-TAA: a TAA-film block (no FSR4 chain: the film over the game's TAA output) */
    bool pass;      /* FILM-TAA: ... with the copy (f4_pass.comp): its bent reads (lens, barrel / CA / radial) may run */
    /* F4e, the render thread's own (the worker never touches them): the block it last inserted from this slot (0:
     * none), the reset word it wrote into the UBO for it, and which UBO that was */
    uint64_t rt_seq;
    uint32_t rt_w18, rt_build;
    void *rt_ubo;
    f4_key key;
    uint32_t buf[F4_MAX_WORDS];
};
enum { F4P_NONE = 0, F4P_BUILDING, F4P_READY, F4P_DRAINING };

static struct
{
    VkDevice dev;
    VmaAllocator va;
    uint32_t qf;
    bool deferred, dead;
    int base, base_step; /* base: 0 not made, 1 made, -1 failed */
    VkCommandPool cpool;
    VkCommandBuffer cmd[F4_RING];
    VkDescriptorPool dpool;
    VkSampler samp;
    VkImage dimg[4]; /* 8x8 images whose views carry the game's descriptors: motion, depth, colour, TAA output */
    VmaAllocation dimg_a[4];
    VkImageView dview[4];
    VkImage ximg; /* the exposure: the 16x1 state (8x1 up to flk0, 4x1 up to F7c; f4_exp.comp) */
    VmaAllocation ximg_a;
    VkImageView xview;
    VkPipeline pipe[F4_NPIPE];
    VkPipelineLayout pl[F4_NPIPE];
    VkDescriptorSetLayout dsl[F4_NPIPE];
    VkShaderModule sm[F4_NPIPE];
    /* the chain in use */
    int var, phase, step;
    bool failed[F4_NVAR];
    bool left_out[F4_NVAR]; /* F4c: a teacher pair the reservation has no room for (f4_defer) */
    VkImage vimg[3]; /* history, reprojected, recurrent */
    VmaAllocation vimg_a[3];
    VkImageView vview[3];
    VkBuffer scratch, wbuf[F4_NW], ubo[F4_RING];
    VmaAllocation scratch_a, wbuf_a[F4_NW], ubo_a[F4_RING];
    void *ubo_map[F4_RING];
    VkDescriptorSet set_mid[F4_KMAX], set_slot[F4_RING][5]; /* per block: pre, head, the exposure, RCAS (F4l), the
                                                              * grain template (WindyFilm 5a) */
    VkDescriptorSet set_hal[F4_RING][WF_HMAXPASS]; /* WindyFilm 5b: per block, a set per halation pass (its UBO slice) */
    uint64_t bytes, drain_t0, drain_calls;
    uint32_t build_id, fence_val;
    uint64_t next_call;
    /* the last descriptors seen, by apply call (the worker's prediction of the next frame's) */
    f4_key hk[4];
    uint64_t hk_call[4];
    bool said_key, said_barriers, said_first, said_profile, said_inflight;
    bool said_native; /* F4m: the native AA key line (render = output), again after each game reset */
    bool rcas_ok, said_rcas; /* F4l: the RCAS pipeline (and this chain's sets for it) are there; its first block said */
    bool hist_ok;              /* 2b: f4_hist.comp compiled */
    VkDescriptorSet set_hist; /* 2b: its set for this chain (history + exposure state, no per-block part); 0 = none */
    VkDescriptorSet set_pass; /* FILM-TAA: f4_pass.comp's set for this chain (TAA output, exposure state, the history as
                               * the copy); 0 = none: TAA-film blocks then have no bent reads */
    uint32_t taa_ow, taa_oh;  /* FILM-TAA: the TAA variant's output (its copy image's size) */
    bool taa_failed;          /* FILM-TAA: its build failed - tried again at the next FSR4 pick or kill switch toggle */
    bool taa_go;              /* FILM-TAA 8.4: the launch was settled when its build began (not asked again until done) */
    uint64_t taa_t0;          /* FILM-TAA 8.3: since when TAA-film has been wanted with no chain (the 2 s hysteresis) */
    VkBuffer film;            /* WindyFilm: two tables of WF_NODES rgba16f (or 16 bytes: no film this session); RCAS's
                               * binding 4; made with the shared part, kept for the session */
    VmaAllocation film_a;
    void *film_map;
    bool film_ok; /* the two tables' room is there */
    VkBuffer grain; /* WindyFilm 5a: the grain template, 512 x 512 x 8 bytes (16: none this session); made beside film */
    VmaAllocation grain_a;
    void *grain_map;
    bool grain_ok; /* the template's room is there and f4_grain.comp compiled */
    VkBuffer hal;  /* WindyFilm 5b: the halation / bloom levels and temporaries, R11G11B10 (wf_hal.h; 16 bytes: none) */
    VmaAllocation hal_a;
    void *hal_map;
    bool hal_ok;    /* its room is there (FSR4's reservation only) and f4_hal.comp compiled */
    VkBuffer halp;  /* the passes' UBO slices: F4_RING blocks x WF_HMAXPASS x WF_HPSTRIDE, mapped */
    VmaAllocation halp_a;
    void *halp_map;
    VkBuffer meter; /* WindyFilm PROMPT-5: the k meter's 128 x 128 samples + 8 words (WF_M_BYTES), mapped; null: none */
    VmaAllocation meter_a;
    void *meter_map;
    VkBuffer lens; /* lens Step A: two halves of a lens's rows 128-130 (2 x WL_HALF_BYTES; 16 bytes: none this session);
                    * RCAS's binding 7, made with the shared part, kept for the session */
    VmaAllocation lens_a;
    void *lens_map;
    bool lens_ok; /* the two halves' room is there */
    /* Step B, the depth of field (THIET-KE-DOF-B-1217.md): made only when f4_dof_wanted() */
    bool hal_room; /* the levels' room (g_f4.hal) is there: with a film, or for the depth of field without one */
    bool dof_ok;   /* the four kernels compiled, the slices and the focus state are there */
    VkBuffer dofp; /* the blocks' slices: F4_RING x WD_NSLICE x WD_SLICE (0-5 the dispatches' wd_k, 6 the first RCAS
                    * pass's UBO copy), mapped */
    VmaAllocation dofp_a;
    void *dofp_map;
    VkBuffer dofs; /* the focus state: (dioptres, valid, target, 0), 64 bytes, zeroed once */
    VmaAllocation dofs_a;
    void *dofs_map;
    VkBuffer dofm; /* dofmap 2: the bokeh maps, two halves as the curves' (wl_lens.h WM_BYTES; 16 bytes: round bokeh this
                    * session), made with the depth of field's shared part from FSR4's reservation, kept for the session */
    VmaAllocation dofm_a;
    void *dofm_map;
    bool dofm_ok; /* the two halves' room is there */
    VkDescriptorSet set_dof[F4_RING][WD_NDOF], set_rc1[F4_RING]; /* this chain's, per block; set_rc1: the first pass's */
    bool dof_sets; /* this chain's DOF sets are made */
    /* dofhalf (FABLE-DOFHALF-DESIGN.md 3): Half's own scratch (A, B, M, T at a half of the output), made by the worker
     * at first use (f4_dofh_make), never static; refused: Quarter runs */
    VkBuffer dofh;
    VmaAllocation dofh_a;
    uint32_t dofh_words; /* its room in words */
    bool dofh_out;       /* taken outside FSR4's reservation */
    VkDescriptorSet set_dofh[F4_RING][WD_NDOF]; /* the six DOF sets again, binding 1 on dofh */
    bool dofh_sets;
    int dofh_state; /* 0 not tried, 1 ready, -1 refused (tried again with a new chain, or the row leaving Half) */
    /* F4b: the memory reserved at module start (one block, every chain's images and buffers are cut from it) */
    VmaPool pool;
    uint64_t pool_bytes, last_want;
    int mode_prev;
    /* handoff 6.3 (swfull): a live FSR4 <-> FSR4 FULL switch the compile arena had no room for keeps the old chain
     * until the pick changes again (sw_keep); a switch build stops at its first request sent to the game's heap
     * (sw_build, full0: the arena's "requests without room" when it began) */
    bool sw_keep, sw_build;
    unsigned long long full0;
} g_f4;

static f4_slot g_f4_slots[F4_RING];
static volatile int g_f4_flag = 0;      /* the worker's poll: 0 no FSR4, 1 FSR4 (the student), 2 FSR4 FULL (the teacher) */
/* F4r (THIET-KE-F4R P3): a test factor on the motion's scale in the UBO (floats 8-9, 1/LW and 1/LH), per mille:
 * 1000 as before (the default, bit for bit); /data/viceFx/ps5-fg-fsr4-mvk holds a number, clamped to -2000..2000. The kit's
 * render-switch set forces its own (g_f4r_mvk_force, F4R_MVK_NONE: not forced) */
#define F4R_MVK_FILE "/data/viceFx/ps5-fg-fsr4-mvk"
#define F4R_MVK_NONE (-100000)
static volatile int g_f4r_mvk = 1000, g_f4r_mvk_force = F4R_MVK_NONE;
static inline int f4r_mvk_now(void)
{
    const int f = __atomic_load_n(&g_f4r_mvk_force, __ATOMIC_ACQUIRE);
    return f != F4R_MVK_NONE ? f : __atomic_load_n(&g_f4r_mvk, __ATOMIC_ACQUIRE);
}
/* a small number in a file (def: no file, or nothing readable in it) */
static int f4r_read_int(const char *path, int def)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return def;
    char t[24];
    const ssize_t n = read(fd, t, sizeof(t) - 1u);
    close(fd);
    if (n <= 0)
        return def;
    t[n] = 0;
    char *e = nullptr;
    const long v = strtol(t, &e, 10);
    return e == t ? def : v < -2000 ? -2000 : v > 2000 ? 2000 : (int)v;
}
static volatile int g_f4_jitmode = 0;   /* F4d: 0 both negated (default), 1 as the game holds it, 2 x negated, 3 y negated */
static const char *const k_f4_jitname[4] = {"BOTH FLIPPED (the default)", "GAME: as the game holds it", "X FLIPPED",
                                            "Y FLIPPED"};
static volatile uint32_t g_f4_jit[2] = {0u, 0u}; /* the jitter last written into a UBO (float bits), for the log */
static volatile int g_f4_expmode = 0; /* UBO word 27 (i6): 0 SMOOTH (default), 1 STEP (F4d), 2 SMOOTH F7C, 3 HOLD,
                                       * 4 SMOOTH i6a (i6b) */
static const char *const k_f4_expname[5] = {"SMOOTH (the default since i6b: the geometric mean, held within 1/4 stop, "
                                            "stops within 1/8 or when the target crosses)",
                                            "STEP (a reset at each stop, as F4d)",
                                            "SMOOTH F7C (F4e..F7c's: F2b's formula, 1/16 of the way a frame)",
                                            "HOLD (a diagnostic: the exposure never moves)",
                                            "SMOOTH i6a (a diagnostic: i6's rule, stops within 1/32 stop only)"};
static volatile int g_f4_live_var = -1; /* the chain whose blocks the render thread may insert */
/* FILM-TAA (8.1): >= 0 = TAA-film blocks may go in (g_f4.var: a READY FSR4 chain lent for them, or F4_VAR_TAA). The
 * worker never holds both this and g_f4_live_var >= 0; every reader of g_f4_live_var keeps meaning "FSR4 is live" */
static volatile int g_f4_taa_live = -1;
static volatile int g_f4_layout = 0;    /* the game's command buffer: 0 not checked yet, 1 as expected, -1 not: off */
static volatile int g_f4_nots = 0;
static volatile int g_f4_gapreset = 0; /* 2d: F4_FLAG_GAP_RESET */
static volatile int g_f4_rcashdr_off = 0; /* 2c: F4_FLAG_RCAS_HDR_OFF */
static volatile int g_f4_rcasdark_off = 0; /* 2e: F4_FLAG_RCAS_DARK_OFF */
static volatile int g_f4_hist_off = 0; /* 2b: F4_FLAG_HIST_OFF */
static volatile int g_f4_taa_off = 0;  /* FILM-TAA 8.5: F4_FLAG_FILM_TAA_OFF, the kill switch */
/* F4l: the menu's Sharpness row (the /data/viceFx/ps5-fg-rcas-low|med|high switches, f4_poll) drives FSR4's own RCAS, the
 * block's last dispatch: OFF / LOW / MED / HIGH = s 0 / 0.35 / 0.70 / 0.95 on AMD's 0..1 scale, the strength
 * exp2(-(2 - 2 s)) = 0 / 0.406 / 0.660 / 0.933 (the display RCAS of the plain mvfg builds used 0 / 0.40 / 0.68 / 0.92).
 * g_f4_sharp_force (F4k): -1 follows the menu, 0 forces OFF for the comparison's upscaler shots. */
static volatile int g_f4_sharp = 0;
static volatile int g_f4_sharp_force = -1;
static const float k_f4_sharp_s[4] = {0.0f, 0.35f, 0.70f, 0.95f};
static const float k_f4_sharp_con[4] = {0.0f, 0.40613f, 0.65975f, 0.93303f}; /* exp2(2 s - 2), as logged */
static const char *const k_f4_sharp_name[4] = {"OFF", "LOW", "MED", "HIGH"};
static inline int f4_sharp_now(void)
{
    const int f = __atomic_load_n(&g_f4_sharp_force, __ATOMIC_ACQUIRE);
    const int v = f >= 0 ? f : __atomic_load_n(&g_f4_sharp, __ATOMIC_ACQUIRE);
    return v < 0 ? 0 : v > 3 ? 3 : v;
}
/* F4u: the menu's Color & contrast row (the /data/viceFx/ps5-fg-color-subtle|vivid|cinema switches, f4_poll) grades the
 * colour in the same last dispatch, after RCAS, on the game's TAA output while it is still scene-linear (before the
 * game's post, tonemap and HUD). OFF / SUBTLE / VIVID / CINEMA = contrast 0 / 0.16 / 0.26 / 0.42 (an S-curve in stops
 * around the exposure state's smoothed mean luminance, texel 1), vibrance 0 / 0.45 / 1.00 / 0.30 (design
 * THIET-KE-F4U-COLOR.md). The levels go to the kernel in UBO byte 100 (f4_grade_word): bits 0..9 contrast x 1000,
 * bits 10..20 vibrance x 1000, bit 31 the test split (/data/viceFx/ps5-fg-color-split: the left half graded only).
 * g_f4_color_force (F4k): -1 follows the menu, 0..3 forces that level for the comparison's shots. */
static volatile int g_f4_color = 0;
static volatile int g_f4_color_force = -1;
static volatile int g_f4_color_split = 0;
static const float k_f4_color_con[4] = {0.0f, 0.16f, 0.26f, 0.42f};
static const float k_f4_color_vib[4] = {0.0f, 0.45f, 1.00f, 0.30f};
static const char *const k_f4_color_name[4] = {"OFF", "SUBTLE", "VIVID", "CINEMA"};
static inline int f4_color_now(void)
{
    const int f = __atomic_load_n(&g_f4_color_force, __ATOMIC_ACQUIRE);
    const int v = f >= 0 ? f : __atomic_load_n(&g_f4_color, __ATOMIC_ACQUIRE);
    return v < 0 ? 0 : v > 3 ? 3 : v;
}
/* the level's word without the split bit (also for the log) */
static inline uint32_t f4_grade_level_word(int lv)
{
    if (lv <= 0 || lv > 3)
        return 0u;
    const uint32_t con = (uint32_t)(k_f4_color_con[lv] * 1000.0f + 0.5f);
    const uint32_t vib = (uint32_t)(k_f4_color_vib[lv] * 1000.0f + 0.5f);
    return (con > 1023u ? 1023u : con) | (vib > 2047u ? 2047u : vib) << 10;
}
/* the render thread's read: atomics and constants only (no wait, no log, no Vulkan) */
static inline uint32_t f4_grade_word(void)
{
    const uint32_t w = f4_grade_level_word(f4_color_now());
    if (w == 0u)
        return 0u;
    return w | (__atomic_load_n(&g_f4_color_split, __ATOMIC_ACQUIRE) ? 0x80000000u : 0u);
}
/* WindyFilm (the lighting handoff's WINDYFILM-PS5.md, step 2): the film colour in the same last dispatch, after RCAS
 * and the grade (f4_rcas.comp, wf_film.glsl). The row's state is three files, read by f4_poll: /data/viceFx/ps5-fg-film-id
 * (the film's id in /data/viceFx/ps5-fg-film/films.json; not there or 0: no film), -str (strength %, default 100), -ei (the
 * LUT EI in thirds of a stop, -3..+6, default 0; the film's own "ei" in films.json is added to it), -con (the film's share of
 * its own contrast %, 0..100, default 50; the rest of the luminance is the game's own light), -hdr (the HDR contrast of
 * the result %, 50..100, default 85: Y -> Y^h around the display's white). The table (/data/viceFx/ps5-fg-film/<films.json's file>, never in the
 * payload) is read by the worker straight into the half of g_f4.film not in use; then g_f4_film_half flips and the
 * blocks from then on read it (f4_film_word, UBO byte 112). k (byte 116) is 0 in step 2: the kernel takes the chain's
 * own exposure for it (a first picture only); step 3 gives the game's. */
#define WF_DIR "/data/viceFx/ps5-fg-film"
#define WF_FLAG_ID "/data/viceFx/ps5-fg-film-id"
#define WF_FLAG_STR "/data/viceFx/ps5-fg-film-str"
#define WF_FLAG_EI "/data/viceFx/ps5-fg-film-ei"
#define WF_FLAG_CON "/data/viceFx/ps5-fg-film-con" /* the film's contrast share %, default 50 (the PC's, 12-17) */
#define WF_FLAG_HDR "/data/viceFx/ps5-fg-film-hdr" /* the HDR contrast %, default 100 (the PC's since f0cfd878, 12-20) */
#define WF_FLAG_VER WF_FILE_VER             /* wf_film.h: under WF_FILES_VER the rows' files are step 4c's: not read */
#define WF_FLAG_KMAX "/data/viceFx/ps5-fg-film-kmax" /* k's night cap, hundredths (wf_k.h wf_kbyte); absent: 240 */
#define WF_FLAG_GRAIN "/data/viceFx/ps5-fg-film-grain"   /* step 5a: the grain 0 OFF .. 3 Strong, 5d: 4..6 Even Fine .. Strong,
                                                   * 7 Lab (wf_menu.h), default OFF */
/* WindyFilm 5d: Even grain's tables behind the two film tables in their room (f4_rcas.comp WF_EVEN_BASE: in uvec2) */
#define WF_EVEN_AT (2u * WF_NODES * 8u)
#define WF_FILM_ROOM (WF_EVEN_AT + WF_EVEN_BYTES)
static_assert(WF_EVEN_AT / 8u == 71874u, "f4_rcas.comp's WF_EVEN_BASE");
static_assert(WF_NGRAIN - 1 == WF_GROW_MAX, "the Grain row's picks are wf_gword's levels");
#define WF_FLAG_GAUGE "/data/viceFx/ps5-fg-film-gauge"   /* its gauge 0..3, default 2 (35 mm) */
#define WF_FLAG_HAL "/data/viceFx/ps5-fg-film-hal"       /* step 5b: the halation 0 OFF, 1 Wide, 2 Tight, default OFF */
#define WF_FLAG_BLOOM "/data/viceFx/ps5-fg-film-bloom"   /* the bloom 0 OFF, 1 Low, 2 Normal, 3 Strong, default OFF */
#define WF_FLAG_STREAK "/data/viceFx/ps5-fg-film-streak" /* step 5c: the streak 0 OFF, 1 Short, 2 Normal, 3 Long, default OFF;
                                                   * 4 the UDS-style flare (THIET-KE-FLARE-1217.md) */
#define WF_FLAG_SCOL "/data/viceFx/ps5-fg-film-scol"     /* its colour 0 blue, 1 own, 2 amber, default 0 */
#define WF_FLAG_SSTR "/data/viceFx/ps5-fg-film-sstr"     /* its strength 0..5 (0.25 0.5 1 1.5 2 3), default 2 */
#define WF_FLAG_HALSTR WFX_HSTR_FILE /* FILM3: the halation's strength x 100, 25 .. 300 (the nearest of WF_HSTR_PCT; out of
                                     * range: 100), default 100 (wf_menu.h's row writes it) */
static_assert(WFX_NHSTR == WF_NHSTR && WFX_HSTR_DEF == WF_HSTR_DEF, "the Halation strength row's values are wf_hal.h's");
#define WF_FLAG_MIST WFX_MIST_FILE /* FILM3: the mist filter 0 OFF, 1..4 White 1/8 .. 1, 5..8 Black, default 0 (wf_menu.h's
                                   * row writes it) */
#define WF_FLIP_NS 500000000ull /* a half left this long ago is read by no block in flight */
static volatile int g_f4_film_id = 0;   /* the film whose table is in the half in use (0: none) */
static volatile int g_f4_film_half = 0; /* that half */
#define WF_FLAG_INPUT WFX_INPUT_FILE /* FILM3 3: the film's colour input 0 sRGB, 1 Neutral (a .n33 beside the .f33, films
                                     * 1..WF_ID_FILMS only), default 0 (wf_menu.h's row writes it) */
static volatile int g_f4_film_input = 0; /* the table in the half in use is a Neutral-input one (word bit 26) */
static volatile int g_f4_film_str = 100;
static volatile int g_f4_film_ei = 0;
static volatile int g_f4_film_con = WF_CON_PCT_DEF; /* the film's contrast share % (WINDYFILM's Film contrast row) */
static volatile int g_f4_film_hdr = WF_HDR_PCT_DEF; /* the HDR contrast % (WINDYFILM's HDR contrast row) */
static volatile int g_f4_film_kmax = WF_KMAX_DEF; /* /data/viceFx/ps5-fg-film-kmax: byte 116 = wf_kbyte of it (wf_k.h) */
/* UBO byte 116 (and the halation passes' k): Fable 12-16, the first look's auto k with a night cap by default */
static inline float f4_film_kbyte(void)
{
    return wf_kbyte(__atomic_load_n(&g_f4_film_kmax, __ATOMIC_ACQUIRE));
}
/* PROMPT-5 steps 5-6 (12-17): k from the game's r by the curve measured with no film (wf_k.h wf_k_curve), by default;
 * this file brings back the auto k above (the chain's own metering, night cap). /data/viceFx/ps5-fg-film-kmax below 0 (a
 * fixed k by hand) still wins; A x r x 0.70 (Fable 12-17, below) is eased in over the curve once found and trusted. */
#define WF_FLAG_KOLD "/data/viceFx/ps5-fg-film-kold"
static volatile int g_f4_film_kold = 0;  /* f4_poll: WF_FLAG_KOLD is there */
static volatile float g_f4_film_kr = 0;  /* the last block's curve k (0: the block did not take it) */
static volatile float g_f4_film_krr = 0; /* ... and the r it came from */
static volatile int g_f4_film_bias = 0;  /* the film in use's own EI (films.json "ei", thirds of a stop) */
/* hdrsdr (Fable's FABLE-HDRSDR-DESIGN-1217.md, D2-lite; the owner 12-17 "HDR đẹp như SDR, lấy SDR làm chuẩn"): the
 * HDR-only trim of the film's result (wf_film.glsl WF_HDRMATCH), in UBO bytes of its own (224..239, F4_HM_AT). Files
 * (live, the worker's poll): -g the gain in hundredths of a stop (-400 .. +396), -gam and -sat in % (100 = none), -off
 * the kill switch. Absent = neutral = word 0. The render thread puts the word in a block only while the output is HDR
 * and settled (f4_hm_word_now); every SDR block gets 0: SDR byte-identical. */
#define WF_FLAG_HM_OFF "/data/viceFx/ps5-fg-hdrmatch-off"
#define WF_FLAG_HM_G "/data/viceFx/ps5-fg-hdrmatch-g"
#define WF_FLAG_HM_GAM "/data/viceFx/ps5-fg-hdrmatch-gam"
#define WF_FLAG_HM_SAT "/data/viceFx/ps5-fg-hdrmatch-sat"
static volatile uint32_t g_f4_hm_word = 0u; /* the trim asked (the worker: wf_hm_word of the files; 0 = none) */
static volatile uint32_t g_f4_hm_last = 0u; /* the trim word the last block carried (as floats at 224; F4v pre= hm=) */
/* the render thread: the trim word for a block now - 0 unless the output is HDR and settled (the game's buffers
 * registered 10-bit, the detector agrees, no change pending: post_rcas.inc's hdr_settled rule) */
static inline uint32_t f4_hm_word_now(void)
{
    const uint32_t w = __atomic_load_n(&g_f4_hm_word, __ATOMIC_ACQUIRE);
    if (w == 0u)
        return 0u;
    const bool hdr = g_fg_hdr && __atomic_load_n(&g_fg_reg_fmt, __ATOMIC_ACQUIRE) == 1 && !g_fg_fmt_block &&
                     !g_fg_veto_clash && __atomic_load_n(&g_fg_hdr_votes, __ATOMIC_ACQUIRE) == 0;
    return hdr ? w : 0u;
}
/* the render thread's read: atomics only */
static inline uint32_t f4_film_word(void)
{
    if (__atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE) <= 0)
        return 0u;
    return wf_word(__atomic_load_n(&g_f4_film_str, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_film_half, __ATOMIC_ACQUIRE),
                   __atomic_load_n(&g_f4_film_ei, __ATOMIC_ACQUIRE) + __atomic_load_n(&g_f4_film_bias, __ATOMIC_ACQUIRE),
                   __atomic_load_n(&g_f4_color_split, __ATOMIC_ACQUIRE) != 0,
                   __atomic_load_n(&g_f4_film_con, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_film_hdr, __ATOMIC_ACQUIRE),
                   __atomic_load_n(&g_f4_film_input, __ATOMIC_ACQUIRE),
                   __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE) > WF_ID_FILMS); /* lutfix: a Film LUT can */
}
/* WindyFilm 5a: the grain rows (the worker writes them from the menu / the files; the render thread reads) */
static volatile int g_f4_grain_lvl = 0;   /* the row: 0 OFF (the default), 1..3 Fine / Normal / Strong, 4..6 Even Fine /
                                           * Normal / Strong, 7 Lab (wf_grain.h wf_gword) */
static volatile int g_f4_grain_stock = 0; /* 0 Neg 400, 1 800T, 2 Slide 50, 3 B&W 400: the loaded film's
                                           * (wf_film.h wf_film_stock, set where a film is loaded; no row) */
static volatile int g_f4_grain_gauge = 2; /* 0 8 mm, 1 16 mm, 2 35 mm (the PC's default), 3 65 mm */
static volatile int g_f4_grain_hl = 0;    /* film_grain_highlights 0 Kept .. 4 100 % (wf_grain.h WF_NGHL): Even only */
static volatile int g_f4_film_mono = 0;   /* the film in use is black and white: one luma grain */
/* WindyFilm 5b: the halation and bloom rows (0 OFF until measured on the console) */
static volatile int g_f4_hal_lvl = 0;   /* the PC's numbers: 0 OFF, 1 Wide, 2 Tight, 3 Wrap, 4 Lab (5e; LENSFX 7.3) */
static volatile int g_f4_bloom_lvl = 0; /* 0 OFF, 1 Low, 2 Normal, 3 Strong, 4 Lab (5e) */
static_assert(WF_NHAL == 5 && WF_NBLOOM == 5, "the Halation / Bloom rows' picks are wf_hword's (5e: LAB last; WRAP 3)");
/* the Bloom pick a setting word holds (wf_hal.h wf_hword: Lab is bit 11) */
static inline int f4_bloom_of(uint32_t hw)
{
    return (hw >> 11 & 1u) ? 4 : (int)(hw >> 2 & 3u);
}
static volatile int g_f4_streak_lvl = 0, g_f4_scol = 0, g_f4_sstr = WF_SSTR_DEF; /* 5c: the WINDYLENS page's streak */
static volatile int g_f4_halstr = WF_HSTR_DEF; /* FILM3: the halation's strength, index in WF_HSTR_PCT */
static volatile int g_f4_mist = 0;             /* FILM3: the mist filter 0..8 (wf_hal.h WF_MIST_K) */
/* the mist pick as the log says it */
static inline const char *f4_mist_name(int m)
{
    static const char *const N[WF_NMIST] = {"OFF",       "WHITE 1/8", "WHITE 1/4", "WHITE 1/2", "WHITE 1",
                                            "BLACK 1/8", "BLACK 1/4", "BLACK 1/2", "BLACK 1"}; /* the menu's pills (P4) */
    return N[m > 0 && m < WF_NMIST ? m : 0];
}
/* a strength file's value (x 100) as its index: out of 25 .. 300 the default, else the nearest */
static inline int f4_halstr_idx(int pct)
{
    return pct < WF_HSTR_PCT[0] || pct > WF_HSTR_PCT[WF_NHSTR - 1] ? WF_HSTR_DEF : wf_nearest(WF_HSTR_PCT, WF_NHSTR, pct);
}
static uint32_t g_f4_set_pass = 0;      /* f4_set's F4R_HALP: which pass's slice (the worker's, at the chain's sets) */
static bool g_f4_set_half = false;      /* dofhalf: f4_set's F4R_HAL is Half's scratch (the worker's, at Half's sets) */
static_assert(WL_NSSTR == WF_NSSTR && WL_SSTR_DEF == WF_SSTR_DEF && WL_NSTREAK == 5 && WL_NSCOL == 3,
              "the WINDYLENS rows (wf_menu.h) are the streak's settings (wf_hal.h)");
/* G1 (THIET-KE-FILMOFF-1218.md 2): the grain's and the halation's stock and black and white - the loaded film's while a
 * film is ON, else Neg 400 in colour (the PC's plan); the globals keep the loaded film's */
static inline int f4_fx_stock(void)
{
    return wf_fx_stock(f4_film_word(), __atomic_load_n(&g_f4_grain_stock, __ATOMIC_ACQUIRE));
}
static inline bool f4_fx_mono(void)
{
    return wf_fx_mono(f4_film_word(), __atomic_load_n(&g_f4_film_mono, __ATOMIC_ACQUIRE) != 0);
}
/* the setting word (wf_hal.h wf_hword): G1, with the film colour ON or OFF (the PC runs the halation, bloom, mist and
 * streak without a film) */
static inline uint32_t f4_hal_word(void)
{
    return wf_hword(__atomic_load_n(&g_f4_hal_lvl, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_bloom_lvl, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_streak_lvl, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_scol, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_sstr, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_halstr, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_mist, __ATOMIC_ACQUIRE));
}
/* the grain word (wf_grain.h wf_gword): G1, with the film colour ON or OFF (OFF: Neg 400 in colour) */
static inline uint32_t f4_grain_word(void)
{
    return wf_gword(__atomic_load_n(&g_f4_grain_lvl, __ATOMIC_ACQUIRE), f4_fx_stock(), f4_fx_mono(),
                    __atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_grain_hl, __ATOMIC_ACQUIRE));
}
/* G1: one of the film's effects is asked for and this session can run it (its room and kernel made: grain_ok, hal_ok) -
 * the block then has the RCAS dispatch with the film OFF too (rc_one, wd_plan's film) */
static inline bool f4_wfx_on(void)
{
    return (g_f4.grain_ok && f4_grain_word() != 0u) || (g_f4.hal_ok && f4_hal_word() != 0u);
}
/* lens Step A (the lighting handoff 1217, section 3): the measured lens without blur in the last pass - the distortion
 * (the corners kept), the lateral colour, the light falling off with its tint. The worker (f4_lens_poll) bakes the lens's
 * curves (wl_lens.h) into the half of g_f4.lens not in use and flips g_f4_lens_half; the render thread puts the word
 * into UBO byte 100 bits 21-22 (wl_word). Independent of the film: a lens works with WindyFilm OFF */
static volatile int g_f4_lens_on = 0;   /* the lens whose curves are in the half in use (0: OFF) */
static volatile int g_f4_lens_half = 0; /* that half */
/* dofmap 2: bit h - the bokeh map's half h (g_f4.dofm) holds the lens's map; the worker clears it before it writes half h
 * and sets it after the flush, before the flip; a block reads the bit of the half it took */
static volatile int g_f4_lens_mapbits = 0;
/* trioplan 4 (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.5): bit h - the curves in half h change no pixel
 * (wl_lens.h wl_curves_flat); kept per half as g_f4_lens_mapbits (cleared before half h is written, set before the flip) */
static volatile int g_f4_lens_flatbits = 0;
static inline uint32_t f4_lens_word(void)
{
    return wl_word(__atomic_load_n(&g_f4_lens_on, __ATOMIC_ACQUIRE) > 0, __atomic_load_n(&g_f4_lens_half, __ATOMIC_ACQUIRE));
}
/* trioplan 4: the lens's word for the last pass (RCAS's bend and light, the PASS copy, the TAA blocks' want) - 0 while
 * the curves in use are flat: that work would change no pixel (about 0.4-0.7 ms at 4K). The depth of field keeps
 * f4_lens_word() (its map, As the lens) */
static inline uint32_t f4_lens_bend_word(void)
{
    const uint32_t w = f4_lens_word();
    const int h = (w & WL_WORD_HALF) ? 1 : 0;
    return w != 0u && ((__atomic_load_n(&g_f4_lens_flatbits, __ATOMIC_ACQUIRE) >> h) & 1) != 0 ? 0u : w;
}
/* LENSFX (THIET-KE-LENSFX-1217.md, wx_fx.h): the eight floats of UBO bytes 192..223 as bit patterns, written by the
 * worker (f4_fx_poll), copied by the render thread into a block with the RCAS dispatch. All 0: nothing */
static volatile uint32_t g_f4_fx[8] = {};
static volatile int g_f4_fx_tyfile = 0; /* G6: 1 when WX_FILE_TANY gave float 6's tan (it wins over the live one) */
static inline void f4_fx_now(float f[8])
{
    for (int i = 0; i < 8; i++)
    {
        const uint32_t b = __atomic_load_n(&g_f4_fx[i], __ATOMIC_ACQUIRE);
        memcpy(&f[i], &b, 4);
    }
}
static inline bool f4_fx_on(void)
{
    float f[8];
    f4_fx_now(f);
    return wx_geo(f) || wx_vigs(f) || wx_soft(f);
}
/* O17 (THIET-KE-EV-1218.md): the live exposure in hundredths of a stop (-200 .. +200, 0 = none), written by the worker
 * (f4_ev_poll); the render thread puts 2^EV (wx_fx.h wx_ev_bits) at UBO byte 240 of a block with the RCAS dispatch */
static volatile int g_f4_ev = 0;
static volatile int g_f4_ev_last = 0; /* what the last block written carried (F4v ev=) */
static inline bool f4_ev_on(void)
{
    return __atomic_load_n(&g_f4_ev, __ATOMIC_ACQUIRE) != 0;
}
static volatile int g_f4_lens_own = 500; /* Step B: that lens's own widest stop x 1000 (its record's, at least 0.5) */
/* trioplan 3: that lens's own Bokeh boost x 100 (extra.wld's +84, wl_lens.h wl_x_boost; 0 for every lens of the owner's
 * file): the block's boost is the row's, at least this (wd_dof.h wd_boost_pct) */
static volatile int g_f4_lens_boost = 0;
static volatile int g_f4_lens_amt = WL_AMT_DEF, g_f4_lens_ana = WL_ANA_DEF; /* the lens in use's (for the log; Step B) */
/* Step B, the depth of field (THIET-KE-DOF-B-1217.md 5, 8, 9): the rows, read by the worker (f4_dof_poll) from the files
 * until the menu has them (B8), and the hidden switches beside them. The worker builds the blocks with them; the
 * render thread writes the live words (the focus's easing and restart; the character's distance: B7) */
#define WD_FLAG_ROW WFD_DOF_FILE         /* 0 OFF, 1 CINEMATICS ONLY (wd_cine.h's test), 2 WHOLE GAME (wf_menu.h) */
#define WD_FLAG_SCALE WFD_SCALE_FILE     /* Amount of blur x 100: 50 .. 600, 0 the lens's edge blur only */
#define WD_FLAG_STOP WFD_STOP_FILE       /* Aperture x 100: 0 as the lens, 70 .. 1600 */
#define WD_FLAG_FOCUS WFD_FOCUS_FILE     /* 0 AUTO, -1 THE CHARACTER, else centimetres 100 .. 5000 */
#define WD_FLAG_BOOST WFD_BOOST_FILE     /* Bokeh boost x 100: 0, 100 .. 600 */
#define WD_FLAG_BOOSTAT WFD_BOOSTAT_FILE /* Boost threshold x 100: 10 .. 200 */
#define WD_FLAG_READS "/data/viceFx/ps5-fg-dof-reads"      /* the gather's reads at the largest circle: 32 .. 160 */
#define WD_FLAG_Z "/data/viceFx/ps5-fg-dof-z"              /* the depth's planes, "near far inverted", e.g. "0.05 10000 1" */
#define WD_FLAG_TANY "/data/viceFx/ps5-fg-dof-tany"        /* the field of view's tan (half, vertical) x 1000 */
#define WD_FLAG_TINT "/data/viceFx/ps5-fg-dof-tint"        /* the debug tint: green in focus, red in front, blue behind */
#define WD_FLAG_QUAL WFD_QUAL_FILE                  /* dofhalf: DOF quality, 0 AUTO, 1 QUARTER (absent), 2 HALF */
#define WD_FLAG_MAP "/data/viceFx/ps5-fg-dof-map"          /* dofmap: the lens's bokeh map, absent or not 0 on, 0 round */
static_assert(WD_Q_AUTO == 0 && WD_Q_QUARTER == WFD_QUAL_DEF && WD_Q_HALF == 2 && WFD_NQUAL == 3,
              "the DOF quality row's index is the file's value and wd_dof.h's WD_Q_*");
struct wd_rows
{
    int row, scale, stop, focus, boost, boostat, reads, tany; /* tany: x 1000, 0 the default */
    float zn, zf;                                              /* the planes, 0: the defaults */
    int inv, tint;
    int qual; /* dofhalf: DOF quality (WD_Q_*) */
    int map;  /* dofmap: 1 the lens's bokeh map when it has one, 0 round (WD_FLAG_MAP) */
};
static wd_rows g_wd_rows = {0, 100, 0, 0, 0, 30, 64, 0, 0.0f, 0.0f, 1, 0, WD_Q_QUARTER, 1}; /* the worker's own (Aperture: AS
                                                                                            * THE LENS) */
static int g_wd_model = -1;          /* dofhalf: the console (wd_model_of), read once by the worker */
/* dofhalf: g_wd_half_now (wf_menu.h, the menu's help reads it): 1 the last block's DOF at Half, 0 Quarter, -1 refused */
static volatile int g_wd_row = 0, g_wd_focus = 0; /* the same two for the render thread and the status line */
/* #21 D2 (THIET-KE-PCTAB-1217.md 3.3): CINEMATICS ONLY's test (wd_cine.h), stepped by the render thread alone at each
 * insert (f4_apply_after: wd_cine_insert, then the two words stored); the worker reads `on` for each block's plan
 * (f4_build_slot: wd_now), the 15 s line too */
static wd_cine g_wd_cine = {0, 0};
/* g_wd_live_ok (the depth of field made this session) and g_wd_subj_ok (THE CHARACTER's source): wf_menu.h, the menu
 * greys by them */
static volatile int g_wd_frate = 0;    /* the last DOF block's easing x 10000 (the render thread's, for the 15 s line) */
static uint64_t g_wd_last_tsc = 0;     /* the render thread's: when the last DOF block went in */
#define WD_FLAG_PROBE "/data/viceFx/ps5-fg-dof-probe"         /* B7: one block of "dof probe:" lines, then renamed .done */
#define WD_FLAG_SUBJOFF "/data/viceFx/ps5-fg-dof-subject-off" /* B7: THE CHARACTER's read off (AUTO) */
#define WD_FLAG_CINE "/data/viceFx/ps5-fg-cine-probe" /* D0: while it is there, one sample a second (wl_subject.h
                                              * wls_cine_sample) to WD_CINE_LOG; WD_CINE_MAX samples, then .done */
#define WD_CINE_LOG "/data/viceFx/ps5-framegen-logs/cine-probe.txt"
#define WD_CINE_MAX 900 /* 15 min: the owner's scene list with room; ~4.4 KB a sample, ~4 MB at most */
static volatile int g_wd_subj_off = 0;  /* B7: WD_FLAG_SUBJOFF */
static volatile int g_wd_zfix = 0;      /* WD_FLAG_Z is set: its planes, not the camera's */
static volatile int g_wd_znear_um = 0;  /* the camera's near plane at the last insert, micrometres (0: not read) */
static volatile int g_wd_subj_mm = 0;   /* B7: the last distance read, millimetres (0 none) */
#define WD_SUBJ_NOSRC 10 /* the 15 s line's last count: no source (not this game build, switched off, or not built in) */
static const char *const f4_subj_names[WD_SUBJ_NOSRC + 1] = {
    "on", "no camera slot", "no camera frame", "no player", "not a ped", "not a number", "front not a unit vector",
    "behind or closer than 0.3 m", "200 m or more", "", "no source"};
/* G6 livefov (PC parity 12-18, wd_fov.h): the camera's live field of view, as the PC's record() takes it - the game's
 * upscaler inputs +0x40 near, +0x44 far, +0x48 the vertical angle (radians), which mvview.inc copied into g_mv_in on
 * the render thread in the call that runs f4_apply_after. Read only; no game address that is not read already. The
 * render thread takes the tan at each insert; the status thread says each flip (f4_fov_say) */
#define WFV_FLAG_OFF "/data/viceFx/ps5-fg-livefov-off" /* the kill switch: today's 0.577 / the Field of view row's tan */
static volatile int g_wfv_off = 0;      /* WFV_FLAG_OFF as the status thread read it last (once a second) */
static volatile int g_wfv_tan_u6 = 0;   /* the last insert's: the live tan x 1e6; 0 refused; -1 switched off */
static volatile uint32_t g_wfv_bad = 0; /* inserts whose words were refused (wfv_tan_up 0) */
/* the render thread, at each insert: the live tan, or 0 (switched off, or the words are not a camera's) */
static inline float f4_fov_live(void)
{
    if (__atomic_load_n(&g_wfv_off, __ATOMIC_ACQUIRE) != 0)
    {
        __atomic_store_n(&g_wfv_tan_u6, -1, __ATOMIC_RELEASE);
        return 0.0f;
    }
    const uint64_t pl = g_mv_in[8], fv = g_mv_in[9]; /* +0x40 near | +0x44 far, +0x48 the angle */
    const float t = wfv_tan_up(wfv_f((uint32_t)pl), wfv_f((uint32_t)(pl >> 32)), wfv_f((uint32_t)fv));
    if (!(t > 0.0f))
        __atomic_add_fetch(&g_wfv_bad, 1u, __ATOMIC_RELAXED);
    __atomic_store_n(&g_wfv_tan_u6, t > 0.0f ? (int)(t * 1e6f + 0.5f) : 0, __ATOMIC_RELEASE);
    return t > 0.0f ? t : 0.0f;
}
/* the 15 s lines' words for it */
static void f4_fov_str(char *o, size_t n)
{
    const int u6 = __atomic_load_n(&g_wfv_tan_u6, __ATOMIC_ACQUIRE);
    const unsigned bad = __atomic_load_n(&g_wfv_bad, __ATOMIC_ACQUIRE);
    const double t = (double)u6 * 1e-6;
    if (u6 > 0)
        snprintf(o, n, "live %.2f deg (tan %.4f; %u refused)", 2.0 * atan(t) * 57.29578, t, bad);
    else
        snprintf(o, n, "%s (%u refused)", u6 < 0 ? "off" : "NOT live", bad);
}
/* the status thread, once a second: the kill switch, and one line at each flip of the live value (live / not / off) */
static void f4_fov_say(void)
{
    __atomic_store_n(&g_wfv_off, sw_on(WFV_FLAG_OFF) ? 1 : 0, __ATOMIC_RELEASE);
    static int said = 0; /* 0 nothing yet, 1 live, 2 refused, 3 off */
    const int u6 = __atomic_load_n(&g_wfv_tan_u6, __ATOMIC_ACQUIRE);
    if (u6 == 0 && __atomic_load_n(&g_wfv_bad, __ATOMIC_ACQUIRE) == 0u)
        return; /* no insert yet */
    const int now = u6 > 0 ? 1 : u6 == 0 ? 2 : 3;
    static int lines = 0; /* a value that flips all the time says 40 lines, not one a second all session */
    if (now == said || lines > 40)
        return;
    said = now;
    if (++lines > 40)
    {
        F4L("fov: 40 flips said - no more fov: lines this session (the 15 s lines still say it)\n");
        return;
    }
    const double t = (double)u6 * 1e-6;
    if (now == 1)
        F4L("fov: live, %.2f deg (tan %.4f) from the upscaler's inputs - the depth of field's circles and natural "
            "vignetting follow it at each insert (the hidden tan files still win)\n", 2.0 * atan(t) * 57.29578, t);
    else if (now == 2)
    {
        const uint64_t pl = __atomic_load_n(&g_mv_in[8], __ATOMIC_RELAXED);
        const uint64_t fv = __atomic_load_n(&g_mv_in[9], __ATOMIC_RELAXED);
        F4L("fov: NOT live (near %g far %g fov %g rad; %u inserts refused) - tan %.3f / the Field of view row's\n",
            (double)wfv_f((uint32_t)pl), (double)wfv_f((uint32_t)(pl >> 32)), (double)wfv_f((uint32_t)fv),
            __atomic_load_n(&g_wfv_bad, __ATOMIC_ACQUIRE), (double)WD_TAN_Y);
    }
    else
        F4L("fov: off (%s) - tan %.3f / the Field of view row's, as before G6\n", WFV_FLAG_OFF, (double)WD_TAN_Y);
}
static volatile int g_f4_skiptaa = 0;  /* F4f: 1 the game's TAA dispatches are skipped under our block (the switch) */
static volatile uint64_t g_f4_use = 1;  /* the next block the render thread takes (it alone writes this) */
/* F4e: render threads between "may I insert" and "inserted" (f4_apply_after). The worker frees a chain only while
 * this is 0, read after it took g_f4_live_var away: a thread held up for longer than the drain's 200 ms between taking
 * a block and noting it (last_seq) could else have its chain freed under it. The render thread only counts (one locked
 * add each way): it never waits. Both sides use the strongest ordering - the count goes up BEFORE g_f4_live_var is
 * read, g_f4_live_var goes to -1 BEFORE the count is read - so one of the two always sees the other. */
static volatile int g_f4_inflight = 0;
struct f4_inflight_scope
{
    f4_inflight_scope() { __atomic_add_fetch(&g_f4_inflight, 1, __ATOMIC_SEQ_CST); }
    ~f4_inflight_scope() { __atomic_sub_fetch(&g_f4_inflight, 1, __ATOMIC_SEQ_CST); }
    f4_inflight_scope(const f4_inflight_scope &) = delete;
    f4_inflight_scope &operator=(const f4_inflight_scope &) = delete;
};
static volatile uint64_t g_f4_built = 0; /* the last block built (the worker alone writes this) */
static struct
{
    volatile uint64_t calls, inserted, notready, keymiss, noroom, nocb, layout_bad, resets, words;
    volatile uint64_t last_seq; /* the last block inserted */
    volatile uint64_t builds, build_fails, key_bad, rebuilds;
    volatile uint64_t gpu_resets; /* F4e: resets f4_exp.comp raised (read back from the UBO), not the CPU's */
    /* i6b: f4_exp.comp's word 27 read back the same way: the frames read, those after which the exposure was moving,
     * those in which it changed */
    volatile uint64_t exp_frames, exp_moving, exp_changed;
    /* 2d (issue #6): blocks that went in after a gap of one or two frames with no block and kept the history */
    volatile uint64_t bridged;
    volatile uint64_t taa_ts;     /* F4f: timestamps put in front of the game's upscaler */
    /* F4f, SKIP: frames whose TAA dispatches were turned into NOPs, how many packets that was, and frames on which
     * the block went in but the TAA's words did not pass the list (nothing patched, the TAA ran) */
    volatile uint64_t skip_frames, skip_disp, skip_refused;
    volatile uint64_t rcas_blocks; /* F4l: blocks with the RCAS dispatch that went into the game's stream */
    volatile uint64_t color_blocks; /* F4u: of those, blocks whose UBO carried a colour grade (byte 100 != 0) */
    volatile uint64_t film_blocks;  /* WindyFilm: of those, blocks whose UBO carried a film (byte 112 != 0) */
    volatile uint64_t lens_blocks;  /* lens Step A: of those, blocks whose UBO carried a lens (byte 100 bit 21) */
    volatile uint64_t fx_blocks;    /* LENSFX: of those, blocks whose UBO carried a float at 192..223 */
    volatile uint64_t dof_blocks, dof_restarts; /* Step B: blocks with the depth of field; of those, the focus started over */
    volatile uint64_t subj[WD_SUBJ_NOSRC + 1];  /* B7: THE CHARACTER's reads at the insert: 0 a distance, else why none */
    /* FILM-TAA: TAA-film blocks that went in (not in `inserted`, which stays FSR4's for every reader); of those, with
     * the copy (f4_pass.comp) */
    volatile uint64_t taa_inserted, taa_pass;
} g_f4c;
/* FSR4 or the film puts blocks behind the game's TAA: QSSR waits */
static bool f4_blocks_live(void)
{
    return __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0 || __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE) >= 0;
}
static uint64_t f4_skipped_frames(void) { return __atomic_load_n(&g_f4c.skip_frames, __ATOMIC_ACQUIRE); }
/* i6b: the window's log2 of the exposure / the geometric mean / the arithmetic mean, from the same read-back. The log
 * thread asks for a new window (req); the render thread starts it over when it sees the request. A figure caught
 * mid-change is one window's line at the most */
static struct
{
    volatile double s[3];
    volatile float mn[3], mx[3];
    volatile uint32_t n, seen;
} g_f4_expw;
static volatile uint32_t g_f4_expw_req = 0;
/* WindyFilm step 3: the game's own exposure, where its tonemap takes it from. The upscaler's inputs +0x30 is a 1 x 1
 * RGBA32F image (GFX10 format 77, linear, 2D: the F4u run's loader report, ps5-fsr4-lite results/mvfg-f4u-1207; its
 * descriptor via obj +0x28 -> +0x18, the image's address also at obj +0x18). The render thread reads its one texel
 * at each block it inserts - every pointer and the texel itself only where sceKernelQueryMemoryProtection says the
 * bytes are mapped and CPU-readable (dcbprobe.inc's dcbp_readable), the texel after the CPU's lines are dropped (the
 * GPU writes it) - and the 15 s line sets it beside the chain's own exposure (the same read-back) to tell what it is:
 * an exposure (log2 r minus the chain's exposure stays put from scene to scene) or a luminance (log2 r plus the
 * geometric mean does). Read only: nothing of the game's is written, and the film's k is still the chain's here. */
static struct
{
    volatile uint64_t reads, bad_desc, unreadable, moved, base;
    volatile uint32_t d[8]; /* the last descriptor taken */
    volatile float last[4];
    volatile double s[4], sd[2];
    volatile float mn[4], mx[4], dmn[2], dmx[2];
    volatile uint32_t n, nd, seen;
} g_f4_gx;
/* log2 of a normal positive float without libm: the exponent + 2 atanh((m - 1) / (m + 1)) / ln 2 (error < 3e-5) */
static float f4_log2(float a)
{
    uint32_t u;
    memcpy(&u, &a, 4);
    const int e = (int)((u >> 23) & 255u) - 127;
    u = (u & 0x7fffffu) | 0x3f800000u;
    float m;
    memcpy(&m, &u, 4);
    const float t = (m - 1.0f) / (m + 1.0f), t2 = t * t;
    return (float)e + 2.8853900817779268f * t * (1.0f + t2 * (1.0f / 3.0f + t2 * (0.2f + t2 * (1.0f / 7.0f))));
}
static void f4_game_exposure(const float *chain_v /* the chain's log2 exposure, geometric mean; null: none */)
{
    const uint64_t obj = g_mv_in[6]; /* +0x30 */
    const uint64_t a1 = obj + 0x28u;
    if (!dcbp_readable(obj, 0x30u))
    {
        g_f4_gx.unreadable++;
        return;
    }
    const uint64_t o28 = *(const volatile uint64_t *)(uintptr_t)a1;
    if (!dcbp_readable(o28 + 0x18u, 8u))
    {
        g_f4_gx.unreadable++;
        return;
    }
    const uint64_t dp = *(const volatile uint64_t *)(uintptr_t)(o28 + 0x18u);
    if (!dcbp_readable(dp, 32u))
    {
        g_f4_gx.unreadable++;
        return;
    }
    uint32_t d[8];
    memcpy(d, (const void *)(uintptr_t)dp, 32);
    uint32_t w = 0, h = 0;
    mv_desc_size(d[1], d[2], &w, &h);
    const uint64_t base = ((uint64_t)d[0] << 8) | ((uint64_t)(d[1] & 0xffu) << 40);
    if (((d[1] >> 20) & 0x1ffu) != 77u || w != 1u || h != 1u || ((d[3] >> 20) & 0x1fu) != 0u || (d[3] >> 28) != 9u ||
        base == 0u)
    {
        g_f4_gx.bad_desc++;
        memcpy((void *)g_f4_gx.d, d, 32);
        return;
    }
    if (!dcbp_readable(base, 16u))
    {
        g_f4_gx.unreadable++;
        return;
    }
    if (g_f4_gx.base != base)
    {
        g_f4_gx.moved += g_f4_gx.base != 0u;
        g_f4_gx.base = base;
        memcpy((void *)g_f4_gx.d, d, 32);
    }
    ps5vk_flush_cpu_cache((const void *)(uintptr_t)base, 16);
    float t[4];
    memcpy(t, (const void *)(uintptr_t)base, 16);
    g_f4_gx.reads++;
    memcpy((void *)g_f4_gx.last, t, 16);
    const uint32_t rq = __atomic_load_n(&g_f4_expw_req, __ATOMIC_ACQUIRE);
    if (g_f4_gx.seen != rq)
    {
        g_f4_gx.seen = rq;
        g_f4_gx.n = g_f4_gx.nd = 0u;
        for (int i = 0; i < 4; i++)
            g_f4_gx.s[i] = 0.0, g_f4_gx.mn[i] = 1e9f, g_f4_gx.mx[i] = -1e9f;
        for (int i = 0; i < 2; i++)
            g_f4_gx.sd[i] = 0.0, g_f4_gx.dmn[i] = 1e9f, g_f4_gx.dmx[i] = -1e9f;
    }
    float l[4];
    for (int i = 0; i < 4; i++)
    {
        const float a = t[i] < 0.0f ? -t[i] : t[i];
        l[i] = a > 1e-30f && a < 1e30f ? f4_log2(a) : -99.0f; /* 0 or not finite: -99 (seen as such in min) */
    }
    g_f4_gx.n++;
    for (int i = 0; i < 4; i++)
    {
        g_f4_gx.s[i] += l[i];
        g_f4_gx.mn[i] = l[i] < g_f4_gx.mn[i] ? l[i] : g_f4_gx.mn[i];
        g_f4_gx.mx[i] = l[i] > g_f4_gx.mx[i] ? l[i] : g_f4_gx.mx[i];
    }
    if (chain_v && l[0] > -90.0f)
    {
        const float dd[2] = {l[0] - chain_v[0], l[0] + chain_v[1]};
        g_f4_gx.nd++;
        for (int i = 0; i < 2; i++)
        {
            g_f4_gx.sd[i] += dd[i];
            g_f4_gx.dmn[i] = dd[i] < g_f4_gx.dmn[i] ? dd[i] : g_f4_gx.dmn[i];
            g_f4_gx.dmx[i] = dd[i] > g_f4_gx.dmx[i] ? dd[i] : g_f4_gx.dmx[i];
        }
    }
}
/* WindyFilm PROMPT-4 (12-16): k = A x r x 0.6 from the game's own tonemap (wf_a.h has the why). The status thread
 * scans the memory around the texel for A's buffer (WF_A_TICK a second, each 64 KiB only where
 * sceKernelQueryMemoryProtection says it is CPU-readable, at most WF_A_SWEEPS sweeps; its own query, not dcbprobe's
 * cache, which is the render thread's). The render thread, at each block of an FSR4 chain, reads WF_A_PERBLK
 * candidates again (16 bytes each, the CPU's lines dropped first); once one holds, A x r x 0.6 is worked out at each
 * block. Read only: nothing of the game's is written. The status thread logs A, r and k every 5 s.
 * PROMPT-5 (12-16, the order the PC side learned): measure first, fix after. The search and its log run with the film
 * OFF too (step 3: the candidates at noon and at night, with no film). Fable 12-17: the PS5's constant is 0.70 (four
 * console shots), and the film takes A's k once it is found and within WF_A_TRUST stops of the r-curve's. */
#define WF_FLAG_AOFF "/data/viceFx/ps5-fg-film-aoff" /* A by hand: bytes from the texel (decimal or 0x hex, signed); 0: A off */
/* Fable 12-17 (FABLE-WINDYFILM-K-INDOOR-1217.md): once found, A's k is used by default while it is within
 * WF_A_TRUST stops of the r-curve's, eased in and out over WF_A_MIXBLK blocks; the r-curve otherwise (and with
 * /data/viceFx/ps5-fg-film-anouse: the search, the lock and the log go on). /data/viceFx/ps5-fg-film-ak: the constant in hundredths
 * (30..150, default 70) */
#define WF_FLAG_ANOUSE "/data/viceFx/ps5-fg-film-anouse"
#define WF_FLAG_AK "/data/viceFx/ps5-fg-film-ak"
#define WF_A_RESCAN_S 600u                    /* seconds after the last sweep before the near scan sweeps again */
static volatile int g_wfa_ao_on = 0;          /* f4_film_poll: the file is there */
static volatile int64_t g_wfa_ao = 0;         /* its value */
static volatile int g_wfa_nouse_on = 0;       /* f4_film_poll: WF_FLAG_ANOUSE is there */
static volatile float g_wfa_ak = WF_A_K_PS5;  /* f4_film_poll: WF_FLAG_AK / 100 */
static struct
{
    uint64_t bases[4]; /* the texel's places (the render thread's) */
    uint32_t nb, rr;   /* how many; the next candidate read */
    /* the status thread's: the scan, one cursor per texel place (Fable 12-17: each place's window in full) */
    int64_t cur[4];
    uint32_t sw[4], rest, gen_seen, inited;
    volatile uint32_t sweeps, mib, unread, dropped, rescans;
    volatile uint32_t gen; /* the render thread's: +1 at each lost lock (the scan starts again) */
    wf_acand c[WF_A_NCAND];
    volatile uint32_t nc;
    volatile int lock; /* 0 searching, 1 by offset, 2 at its address, 3 by hand (/data/viceFx/ps5-fg-film-aoff) */
    volatile int64_t loff;
    volatile uint64_t labs;
    volatile float A, q[4], r, k; /* the last good read */
    volatile uint32_t ngood, bad, badrun, unlocks, locks;
    volatile uint64_t kblocks; /* blocks whose read of A was good (film ON or OFF) */
    volatile int using_a;      /* the last block's k had some of A's in it (w > 0) */
    /* the render thread's, each block (film ON or OFF): the r-curve's k, A's (held at the last good A while easing
     * out), the weight, the k the film took, A's trust */
    volatile float kr, ka, w, kf;
    volatile int trusted;
    volatile uint32_t untrusted, untrun, untrust_drops;
} g_wfa;
static int64_t wfa_read_i64(const char *path)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    char t[40];
    const ssize_t n = read(fd, t, sizeof(t) - 1u);
    close(fd);
    if (n <= 0)
        return 0;
    t[n] = 0;
    char *e = nullptr;
    const long long v = strtoll(t, &e, 0);
    return e == t ? 0 : (int64_t)v;
}
/* the render thread's read of 16 bytes (dcbprobe's cache: the render thread's own) */
static bool wfa_read(uint64_t p, float q[4])
{
    if (!dcbp_readable(p, 16u))
        return false;
    ps5vk_flush_cpu_cache((const void *)(uintptr_t)p, 16);
    memcpy(q, (const void *)(uintptr_t)p, 16);
    return true;
}
/* the status thread's: [p, p + n) mapped and CPU-readable now (no cache) */
static bool wfa_mapped(uint64_t p, uint64_t n)
{
    if (!sceKernelQueryMemoryProtection || p < 0x10000ull || p + n >= 0x0000800000000000ull)
        return false;
    void *start = nullptr, *end = nullptr;
    uint32_t prot = 0;
    if (sceKernelQueryMemoryProtection((void *)(uintptr_t)p, &start, &end, &prot) != 0)
        return false;
    return (prot & 1u) != 0 && (uint64_t)(uintptr_t)start <= p && p + n <= (uint64_t)(uintptr_t)end;
}
/* Step B (B7): THE CHARACTER's distance, read on the render thread at the insert of a DOF block (wl_subject.h: the
 * camera frame the game published for its render side, the local player's place). The game's own globals are read as
 * they are (its writable segment: always mapped); the ped's page is asked of the kernel only when its pointer changes
 * and once a second. Any guard that fails: 0, the focus is AUTO for that block */
#ifdef WLS_VA_FRAMES
static uint64_t g_wd_ped_seen = 0, g_wd_ped_t = 0;
static bool g_wd_ped_ok = false;
static bool f4_subject_rd(uint64_t a, void *d, size_t n)
{
    if (a >= GAME_BASE + GB(WLS_VA_DATA_LO) && a + n <= GAME_BASE + GB(WLS_VA_DATA_HI))
    {
        memcpy(d, (const void *)(uintptr_t)a, n);
        return true;
    }
    const uint64_t now = tsc();
    if (a != g_wd_ped_seen || g_wd_ped_t == 0 || TSC_NS(g_wd_ped_t, now) > 1000000000ull)
        g_wd_ped_ok = wfa_mapped(a, n), g_wd_ped_seen = a, g_wd_ped_t = now;
    if (!g_wd_ped_ok)
        return false;
    memcpy(d, (const void *)(uintptr_t)a, n);
    return true;
}
#endif
static float f4_subject_now(void)
{
    int why = WD_SUBJ_NOSRC;
    float m = 0.0f;
#ifdef WLS_VA_FRAMES
    if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1 && !__atomic_load_n(&g_wd_subj_off, __ATOMIC_ACQUIRE))
    {
        wls_seen s;
        m = wls_metres(GAME_BASE, f4_subject_rd, &s, &why);
    }
#endif
    if (why < 0 || why > WD_SUBJ_NOSRC)
        why = WD_SUBJ_NOSRC;
    __atomic_store_n(&g_f4c.subj[why], g_f4c.subj[why] + 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wd_subj_mm, m > 0.0f ? (int)(m * 1000.0f + 0.5f) : 0, __ATOMIC_RELEASE);
    return m > 0.0f ? m : 0.0f;
}
/* the depth's planes the camera published for this frame (wl_subject.h wls_planes) as ZA / ZB of wd_k_make: the game's
 * near plane follows its camera (the console run 12-17: 0.05 playing, 0.15 the idle camera), so a fixed one puts every
 * distance off by that ratio. false: none read (the build test failed, WD_FLAG_Z set, a check failed) - the plan's stay.
 * zn: the near plane in metres (0 when none read; #21 D2: CINEMATICS ONLY's test takes it) */
static bool f4_planes_now(float *za, float *zb, float *zn)
{
    *zn = 0.0f;
#ifdef WLS_VA_FRAMES
    float p[2];
    if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1 && __atomic_load_n(&g_wd_zfix, __ATOMIC_ACQUIRE) == 0 &&
        wls_planes(GAME_BASE, f4_subject_rd, p))
    {
        *za = p[0] / (p[1] - p[0]);
        *zb = p[0] * p[1] / (p[1] - p[0]);
        *zn = p[0];
        __atomic_store_n(&g_wd_znear_um, (int)(p[0] * 1e6f + 0.5f), __ATOMIC_RELEASE);
        return true;
    }
#endif
    (void)za, (void)zb;
    __atomic_store_n(&g_wd_znear_um, 0, __ATOMIC_RELEASE);
    return false;
}
/* the status thread, a second with a film ON while A is not found: WF_A_TICK more of the window around the texel as
 * it is now (one of its two places; the render thread's reads then try both). Fable 12-17: a cursor per place, so each
 * place's window is swept in full; after WF_A_SWEEPS sweeps of every place, one more every WF_A_RESCAN_S seconds while
 * A is not found (the game may make its buffer later) */
static void wfa_scan(void)
{
    if (__atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE) != 0)
        return;
    const uint32_t gen = __atomic_load_n(&g_wfa.gen, __ATOMIC_ACQUIRE);
    if (gen != g_wfa.gen_seen)
    {
        g_wfa.gen_seen = gen, g_wfa.rest = 0u, g_wfa.inited = 0u;
        for (int i = 0; i < 4; i++)
            g_wfa.sw[i] = 0u;
    }
    if (!g_wfa.inited)
    {
        g_wfa.inited = 1u;
        for (int i = 0; i < 4; i++)
            g_wfa.cur[i] = -WF_A_HALF;
    }
    const uint64_t base = g_f4_gx.base;
    if (base == 0u)
        return;
    const uint32_t nb = g_wfa.nb < 4u ? g_wfa.nb : 4u;
    uint32_t sl = 4u, mn = ~0u;
    for (uint32_t i = 0; i < nb; i++)
    {
        if (g_wfa.bases[i] == base)
            sl = i;
        mn = g_wfa.sw[i] < mn ? g_wfa.sw[i] : mn;
    }
    g_wfa.sweeps = nb != 0u ? mn : 0u;
    if (sl == 4u)
        return; /* the render thread has not seen this place yet */
    if (mn >= WF_A_SWEEPS)
    {
        if (++g_wfa.rest < WF_A_RESCAN_S)
            return;
        g_wfa.rest = 0u, g_wfa.rescans++;
        for (uint32_t i = 0; i < nb; i++)
            g_wfa.sw[i] = WF_A_SWEEPS - 1u, g_wfa.cur[i] = -WF_A_HALF;
    }
    if (g_wfa.sw[sl] >= WF_A_SWEEPS)
        return; /* this place is done: the other one's turn comes at a later second */
    for (uint32_t ch = 0; ch < WF_A_TICK / WF_A_CHUNK; ch++)
    {
        const int64_t o = g_wfa.cur[sl];
        g_wfa.cur[sl] += WF_A_CHUNK;
        if (g_wfa.cur[sl] >= WF_A_HALF)
            g_wfa.cur[sl] = -WF_A_HALF, g_wfa.sw[sl]++;
        if ((int64_t)base + o <= 0x10000ll || !wfa_mapped(base + (uint64_t)o, WF_A_CHUNK))
        {
            g_wfa.unread++;
            continue;
        }
        const uint64_t p = base + (uint64_t)o;
        ps5vk_flush_cpu_cache((const void *)(uintptr_t)p, WF_A_CHUNK);
        for (uint32_t j = 0; j < WF_A_CHUNK / 16u; j++)
        {
            float q[4];
            memcpy(q, (const void *)(uintptr_t)(p + 16ull * j), 16);
            if (!wf_a_quad(q))
                continue;
            const int64_t off = o + 16ll * j;
            const uint64_t ab = p + 16ull * j;
            const uint32_t n = __atomic_load_n(&g_wfa.nc, __ATOMIC_ACQUIRE);
            bool seen = false;
            for (uint32_t i = 0; i < n && !seen; i++)
                seen = g_wfa.c[i].off == off || g_wfa.c[i].abs == ab;
            if (seen)
                continue;
            if (n >= (uint32_t)WF_A_NCAND)
            {
                g_wfa.dropped++;
                continue;
            }
            g_wfa.c[n] = wf_acand{off, ab, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {q[0], q[1], q[2], q[3]}};
            __atomic_store_n(&g_wfa.nc, n + 1u, __ATOMIC_RELEASE); /* the render thread reads it from now on */
        }
        if (ch + 1u == WF_A_TICK / WF_A_CHUNK || g_wfa.sw[sl] >= WF_A_SWEEPS)
            break;
    }
    g_wfa.mib += WF_A_TICK >> 20;
}
/* one way's read of a candidate: kept the pattern? (and its A then) */
static bool wfa_try(wf_acand &c, uint64_t p, uint32_t bit, bool by_off)
{
    float q[4];
    const bool ok = wfa_read(p, q) && wf_a_quad(q);
    if (by_off && ok)
        c.ho++, c.bo |= bit;
    else if (by_off)
        c.mo++;
    else if (ok)
        c.ha++, c.ba |= bit;
    else
        c.ma++;
    if (ok)
    {
        c.vary += c.q[0] != q[0];
        for (int j = 0; j < 4; j++)
            c.q[j] = q[j];
    }
    return ok;
}
/* the render thread: a found A is dropped (bad reads or untrusted in a row) - the candidates' counts and the scan start
 * again */
static void wfa_drop(void)
{
    const uint32_t n = __atomic_load_n(&g_wfa.nc, __ATOMIC_ACQUIRE);
    for (uint32_t i = 0; i < n; i++)
        g_wfa.c[i].ho = g_wfa.c[i].mo = g_wfa.c[i].ha = g_wfa.c[i].ma = g_wfa.c[i].bo = g_wfa.c[i].ba = 0u;
    g_wfa.unlocks++;
    g_wfa.untrun = 0u;
    __atomic_add_fetch(&g_wfa.gen, 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wfa.lock, 0, __ATOMIC_RELEASE);
}
/* the render thread, once a block of an FSR4 chain (film ON or OFF: PROMPT-5 step 3): A x r x the PS5's constant for
 * this block, 0 while A is not found (the caller decides whether the film takes it) */
static float wfa_block(void)
{
    const bool ao_on = __atomic_load_n(&g_wfa_ao_on, __ATOMIC_ACQUIRE) != 0;
    const int64_t ao = __atomic_load_n(&g_wfa_ao, __ATOMIC_ACQUIRE);
    if (ao_on && ao == 0)
        return 0.0f; /* A off by hand */
    const uint64_t base = g_f4_gx.base;
    const float r = g_f4_gx.last[0];
    if (base == 0u || !(r > 0.0f) || isinf(r))
        return 0.0f;
    const uint32_t bit = 1u << wf_a_base(g_wfa.bases, &g_wfa.nb, base);
    if (ao_on && (g_wfa.lock != 3 || g_wfa.loff != ao))
        g_wfa.loff = ao, g_wfa.badrun = 0, __atomic_store_n(&g_wfa.lock, 3, __ATOMIC_RELEASE);
    else if (!ao_on && g_wfa.lock == 3)
        __atomic_store_n(&g_wfa.lock, 0, __ATOMIC_RELEASE); /* the file went: back to the search */
    if (g_wfa.lock != 0)
    {
        float q[4];
        const uint64_t p = g_wfa.lock == 2 ? g_wfa.labs : base + (uint64_t)g_wfa.loff;
        if (wfa_read(p, q) && wf_a_quad(q))
        {
            /* fix 1b: the read A jumps per frame with the game's pre-exposure (and arrives a block late); pre carries
             * that part now, so the film's k takes A_base, the median of the last 31 new reads */
            static float abuf[31];
            static uint32_t an = 0;
            static float alast = 0.0f;
            if (q[0] != alast && q[0] > 0.0f && !isinf(q[0]))
                abuf[an++ % 31u] = alast = q[0];
            float abase = q[0];
            if (an != 0u)
            {
                const uint32_t m = an < 31u ? an : 31u;
                float t[31];
                memcpy(t, abuf, m * sizeof(float));
                for (uint32_t i = 1; i < m; i++)
                    for (uint32_t j = i; j > 0 && t[j - 1] > t[j]; j--)
                    {
                        const float x = t[j];
                        t[j] = t[j - 1], t[j - 1] = x;
                    }
                abase = t[m / 2u];
            }
            const float k = wf_a_k(abase, r, g_wfa_ak);
            if (k > 0.0f)
            {
                g_wfa.A = q[0];
                for (int i = 0; i < 4; i++)
                    g_wfa.q[i] = q[i];
                g_wfa.r = r, g_wfa.k = k, g_wfa.badrun = 0;
                __atomic_add_fetch(&g_wfa.kblocks, 1u, __ATOMIC_RELEASE);
                return k;
            }
        }
        g_wfa.bad++;
        if (++g_wfa.badrun >= WF_A_BADRUN && g_wfa.lock != 3)
            wfa_drop(); /* lost (a new frame layout?) */
        return 0.0f;
    }
    const uint32_t n = __atomic_load_n(&g_wfa.nc, __ATOMIC_ACQUIRE);
    for (uint32_t t = 0; t < WF_A_PERBLK && t < n; t++)
    {
        wf_acand &c = g_wfa.c[g_wfa.rr++ % n];
        if (!wf_a_pruned(c.ho, c.mo))
            wfa_try(c, base + (uint64_t)c.off, bit, true);
        if (!wf_a_pruned(c.ha, c.ma))
            wfa_try(c, c.abs, bit, false);
    }
    int mode = 0, ng = 0;
    const int pick = wf_a_pick(g_wfa.c, (int)n, r, &mode, &ng, g_wfa_ak);
    g_wfa.ngood = (uint32_t)ng;
    if (pick >= 0)
    {
        g_wfa.loff = g_wfa.c[pick].off, g_wfa.labs = g_wfa.c[pick].abs, g_wfa.badrun = 0, g_wfa.locks++;
        __atomic_store_n(&g_wfa.lock, mode, __ATOMIC_RELEASE);
    }
    return 0.0f;
}
/* the status thread, every 5 s while an FSR4 chain runs, film ON or OFF (list: the candidates too, while A is not
 * found) */
static void wfa_log(bool list)
{
    const int lk = __atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE);
    const float r = g_f4_gx.last[0];
    if (lk != 0 && g_wfa.badrun == 0u && g_wfa.A > 0.0f)
    {
        const float A = g_wfa.A, rr = g_wfa.r, ak = g_wfa_ak;
        const float w = g_wfa.w, kr = g_wfa.kr, ka = A * rr * ak;
        const bool nouse = __atomic_load_n(&g_wfa_nouse_on, __ATOMIC_ACQUIRE) != 0;
        const char *st = f4_film_word() == 0u && !f4_wfx_on() ? "found (film OFF), w"
                         : nouse              ? "found, NOT used (" WF_FLAG_ANOUSE "), w"
                         : !g_wfa.trusted     ? "found, NOT trusted (the r-curve's k), w"
                         : w >= 1.0f          ? "the film takes it, w"
                                              : "easing in, w";
        F4L("WindyFilm A: %s %.2f | k = A x r x %.2f = %.4f, the r-curve's %.4f, log2(A's / curve's) %+.2f, untrusted %u "
            "(run %u, dropped %u x) | A %.5g (1/A %.5g, B %.5g, 1/B %.5g) %s %+lld (%#llx), r %.5g (log2 %.2f) | blocks "
            "%llu, bad reads %u, found %u x, lost %u x\n",
            st, (double)w, (double)ak, (double)ka, (double)kr,
            (double)(ka > 0.0f && kr > 0.0f ? f4_log2(ka / kr) : 0.0f), g_wfa.untrusted, g_wfa.untrun,
            g_wfa.untrust_drops, (double)A, (double)g_wfa.q[1], (double)g_wfa.q[2], (double)g_wfa.q[3],
            lk == 3 ? "by hand (" WF_FLAG_AOFF ") at the texel" : lk == 2 ? "at its own address, texel" : "at the texel",
            (long long)g_wfa.loff, (unsigned long long)(lk == 2 ? g_wfa.labs : g_f4_gx.base + (uint64_t)g_wfa.loff),
            (double)rr, (double)(rr > 0.0f ? f4_log2(rr) : -99.0f), (unsigned long long)g_wfa.kblocks, g_wfa.bad,
            g_wfa.locks, g_wfa.unlocks);
        return;
    }
    F4L("WindyFilm A: %s - scanned %u MiB, sweep %u of %u (again %u x), the texel's places %u, candidates %u (holding "
        "%u, dropped %u), unreadable 64 KiB %u | r %.5g, w %.2f | the film takes the r-curve's k\n",
        lk != 0 ? "found, but its read is bad now"
                : __atomic_load_n(&g_wfa_ao_on, __ATOMIC_ACQUIRE) ? "off by hand" : "searching",
        g_wfa.mib, g_wfa.sweeps, WF_A_SWEEPS, g_wfa.rescans, g_wfa.nb, g_wfa.nc, g_wfa.ngood, g_wfa.dropped,
        g_wfa.unread, (double)r, (double)g_wfa.w);
    if (!list || lk != 0)
        return;
    const uint32_t n = __atomic_load_n(&g_wfa.nc, __ATOMIC_ACQUIRE);
    for (uint32_t i = 0; i < n && i < 12u; i++)
    {
        const wf_acand &c = g_wfa.c[i];
        F4L("  A candidate %u: texel %+lld (%#llx): %.6g %.6g %.6g %.6g | by offset %u kept / %u not, places %x | at "
            "its address %u / %u, places %x | A moved %u x | k at this r %.4f\n",
            i, (long long)c.off, (unsigned long long)c.abs, (double)c.q[0], (double)c.q[1], (double)c.q[2],
            (double)c.q[3], c.ho, c.mo, c.bo, c.ha, c.ma, c.ba, c.vary,
            (double)wf_a_k(c.q[0], r, g_wfa_ak));
    }
}
/* WindyFilm PROMPT-5 step 1 (12-16): the k meter. The PC side's order: before any fix, find at each hour the value c of
 * the game's picture (before its tonemap) that the screen shows at 18 % of white - the right k for that hour is
 * 0.18 / c - and judge every way of making k by those answers. The PS5 had no picture from before the tonemap; this
 * is it. A remote shot (F4v, fsr4_f4v.inc) asks for it: the render thread sets bit 8 of word 27 for ONE block of the
 * chain, f4_exp.comp writes that frame's 128 x 128 samples of the game's colour (their luminance) into g_f4.meter, the
 * render thread copies them back when the slot comes round again (the block has run: the same check as word 18's),
 * and the worker writes them beside the shot (pre.f32 + "pre=" / "acand" lines in its manifest) with what this
 * block had: the game's exposure texel r, the chain's exposure, the film's k, A's lock and every A candidate read
 * at that block. ps5-fsr4-lite p2/ps5/wf_kmeter.py pairs them with the frame shown. The meter's block is one or two
 * frames after the one shown: stand still. With no FSR4 chain running (GAME TAA / OFF) there is no meter. */
#define WF_M_SIDE 128u
#define WF_M_N (WF_M_SIDE * WF_M_SIDE)
#define WF_M_HDR 8u /* after the samples: f4_exp.comp's [0] 1 (written) [1] [2] the colour's size [3] the exposure [4] the
                     * arithmetic mean [5] log2 of the geometric mean (-99: too little lit) */
#define WF_M_BYTES ((WF_M_N + WF_M_HDR) * 4u)
#define WF_M_WAIT_NS 1500000000ull /* the shot waits this long for the meter, at most */
/* the flicker diagnostic's GPU ring, behind the meter's samples in the same buffer (f4_exp.comp FLK_*) */
#define F4_FLK_N 512u
#define F4_FLK_STRIDE 16u
#define F4_FLK_BASE (WF_M_N + WF_M_HDR)
#define F4_FLK_BYTES (WF_M_BYTES + F4_FLK_N * F4_FLK_STRIDE * 4u)
static volatile int g_f4_flk = 0; /* f4_poll: F4_FLAG_FLK is there */
static volatile int g_f4_pre_off = 0, g_f4_pre_lock = 0, g_f4_pre_measure = 0; /* f4_poll: fix 1's switches */
static uint64_t g_f4_pre_n = 0, g_f4_pre_used = 0; /* blocks read back, and of them with pre off 1 by > 1 % */
static volatile int g_f4_flare_off = 0, g_f4_flare_measure = 0; /* f4_poll: fx3's switches */
static volatile int g_f4_labtile_off = 0; /* f4_poll: labtile's switch */
static volatile int g_f4_flare_noskip = 0; /* f4_poll: flareskip's switch */
static volatile uint32_t g_f4_fe_grid = 0; /* fx3: the worker's last plan - its grid (gw | gh << 16) | mode << 30, 0 none */
/* the render thread's half, at each block it inserts, by the block's frame number: the game's exposure texel as read
 * at this block (it may lag the GPU's frame: the GPU writes it), A's last good read and its lock, the reset */
static struct
{
    uint32_t seq, reads, lock, flags; /* flags: 1 reset, 2 bridged, 4 the texel read at this block */
    uint64_t call, tsc;
    float r[4], A;
    float fs[3]; /* fx3: the grid as read at this block (an earlier block's): sum of E, sum of clamp(g) E, the share of E
                  * released (a > A0) */
} g_f4_flkc[F4_FLK_N];
enum { WFM_IDLE = 0, WFM_ASKED, WFM_ARMED, WFM_READY, WFM_LOST };
struct wfm_cand
{
    int64_t off;
    uint64_t abs;
    float qo[4], qa[4]; /* read at the meter's block: by offset from the texel, at its own address */
    uint8_t oko, oka;
    uint32_t ho, mo, ha, ma, vary;
};
static struct
{
    volatile uint32_t req; /* the worker's asks (one a shot) */
    uint32_t seen;         /* the render thread's: the last ask it took */
    volatile int st;       /* WFM_*: the worker sets ASKED, the render thread ARMED then READY / LOST */
    uint64_t t_ask;
    const char *why;       /* LOST: why */
    float l[WF_M_N + WF_M_HDR];
    /* the render thread's, at the meter's block */
    uint64_t seq, base;
    float r4[4], cv[3];
    bool have_cv;
    uint32_t fw, nc;
    float fkb, fka, fkf;
    int lock, use;
    float A;
    int64_t loff;
    wfm_cand c[WF_A_NCAND];
} g_wfm;
/* the worker (F4v, a shot armed): ask for the meter at the next block */
static void wfm_ask(void)
{
    g_wfm.t_ask = tsc();
    g_wfm.why = nullptr;
    if (!g_f4.meter_map)
    {
        g_wfm.why = "no meter this session (its 64 KiB were not there)";
        __atomic_store_n(&g_wfm.st, WFM_LOST, __ATOMIC_RELEASE);
        return;
    }
    if (__atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) < 0 && __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE) < 0)
    {
        g_wfm.why = "no block running (no FSR4 chain, no film over the TAA): the meter is the blocks' exposure kernel";
        __atomic_store_n(&g_wfm.st, WFM_LOST, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&g_wfm.st, WFM_ASKED, __ATOMIC_RELEASE);
    __atomic_add_fetch(&g_wfm.req, 1u, __ATOMIC_RELEASE);
}
/* the worker: the meter is in (READY), gone (LOST / IDLE) or waited for long enough */
static bool wfm_settled(uint64_t now)
{
    const int st = __atomic_load_n(&g_wfm.st, __ATOMIC_ACQUIRE);
    return st == WFM_READY || st == WFM_LOST || st == WFM_IDLE || TSC_NS(g_wfm.t_ask, now) > WF_M_WAIT_NS;
}
/* the render thread, at a block's UBO: arm the meter in it? (then its mode word takes bit 8) */
static bool wfm_arm(f4_slot *s, const float *cv, uint32_t fw, float fkb, float fka, float fkf)
{
    if (!g_f4.meter_map || __atomic_load_n(&g_wfm.st, __ATOMIC_ACQUIRE) != WFM_ASKED)
        return false;
    const uint32_t rq = __atomic_load_n(&g_wfm.req, __ATOMIC_ACQUIRE);
    if (rq == g_wfm.seen)
        return false;
    g_wfm.seen = rq;
    float *const m = (float *)g_f4.meter_map;
    m[WF_M_N] = 0.0f; /* f4_exp.comp writes 1 there after the samples */
    ps5vk_flush_cpu_cache(&m[WF_M_N], 4);
    g_wfm.seq = s->seq;
    g_wfm.base = g_f4_gx.base;
    for (int i = 0; i < 4; i++)
        g_wfm.r4[i] = g_f4_gx.last[i];
    g_wfm.have_cv = cv != nullptr;
    for (int i = 0; i < 3; i++)
        g_wfm.cv[i] = cv ? cv[i] : -99.0f;
    g_wfm.fw = fw, g_wfm.fkb = fkb, g_wfm.fka = fka, g_wfm.fkf = fkf;
    g_wfm.lock = __atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE);
    g_wfm.use = __atomic_load_n(&g_wfa.using_a, __ATOMIC_ACQUIRE);
    g_wfm.A = g_wfa.A, g_wfm.loff = g_wfa.loff;
    /* every candidate read now, both ways (16 bytes each; up to WF_A_NCAND x 2 reads, once a shot) */
    const uint32_t n = __atomic_load_n(&g_wfa.nc, __ATOMIC_ACQUIRE);
    g_wfm.nc = n;
    for (uint32_t i = 0; i < n && i < WF_A_NCAND; i++)
    {
        const wf_acand &c = g_wfa.c[i];
        wfm_cand &d = g_wfm.c[i];
        d.off = c.off, d.abs = c.abs;
        d.ho = c.ho, d.mo = c.mo, d.ha = c.ha, d.ma = c.ma, d.vary = c.vary;
        d.oko = g_wfm.base && wfa_read(g_wfm.base + (uint64_t)c.off, d.qo) ? 1 : 0;
        d.oka = wfa_read(c.abs, d.qa) ? 1 : 0;
        if (!d.oko)
            d.qo[0] = d.qo[1] = d.qo[2] = d.qo[3] = 0.0f;
        if (!d.oka)
            d.qa[0] = d.qa[1] = d.qa[2] = d.qa[3] = 0.0f;
    }
    s->meter = true;
    __atomic_store_n(&g_wfm.st, WFM_ARMED, __ATOMIC_RELEASE);
    return true;
}
/* the render thread, when the slot of the meter's block comes round: ran = the block ran to its end and its exposure
 * kernel wrote word 27 back */
static void wfm_collect(bool ran)
{
    if (__atomic_load_n(&g_wfm.st, __ATOMIC_ACQUIRE) != WFM_ARMED)
        return;
    const float *const m = (const float *)g_f4.meter_map;
    if (ran && m)
    {
        ps5vk_flush_cpu_cache(m, WF_M_BYTES);
        memcpy(g_wfm.l, m, WF_M_BYTES);
    }
    if (!ran || !m || g_wfm.l[WF_M_N] != 1.0f)
    {
        g_wfm.why = !ran ? "its block had not run when its slot came round" : "the kernel did not write it";
        __atomic_store_n(&g_wfm.st, WFM_LOST, __ATOMIC_RELEASE);
        return;
    }
    __atomic_store_n(&g_wfm.st, WFM_READY, __ATOMIC_RELEASE);
}
static float f4_half14(uint32_t h14) /* a half float's top 14 bits (f4_exp.comp) */
{
    const uint32_t h = h14 << 2, e = (h >> 10) & 31u, m = h & 1023u;
    float v;
    if (e == 0u)
        v = (float)m * (1.0f / 16777216.0f);
    else if (e == 31u)
        v = 65504.0f;
    else
    {
        const uint32_t b = ((e + 112u) << 23) | (m << 13);
        memcpy(&v, &b, 4);
    }
    return (h & 0x8000u) ? -v : v;
}
/* F4f: why SKIP did not patch, the first time (the render thread writes the fields, then `set`; said once) */
static struct
{
    volatile uint32_t set;
    uint32_t verdict, why_h, why_at, words, flags;
    uint64_t call;
    uint32_t nwait; /* F4h: the range's waits and their verdicts */
    struct
    {
        uint32_t at, ctl, ref, mask, why, wr_at, wr_op, wr_val;
        uint64_t addr;
    } wait[4];
} g_f4_skip_why;
/* the live sizes and descriptors, for the worker and the status file (a sequence lock: odd while written) */
static struct
{
    volatile uint64_t seq;
    f4_key key;
    uint64_t call, tsc;
} g_f4_pub;
/* the render thread's own */
static uint64_t g_f4_cb = 0, g_f4_up0 = 0, g_f4_fs_ok = 0, g_f4_ctx_ok = 0, g_f4_last_call = 0;
/* FILM-TAA 8.7, the render thread's own: the last TAA-film block's call (its reset word), and whether one went in since
 * the last FSR4 block (then FSR4's next block starts its history over: the history image was the copy) */
static uint64_t g_f4_taa_last_call = 0;
static bool g_f4_taa_since = false;
static int g_f4_taa_ts_bad = 0; /* F4f: sceAgcCbNop(8) did not move the pointer by 8 or 9: no more TAA timestamps */
/* F4e: the jitter's phase, a log only. f4_apply_after takes the jitter from the upscaler (+0xf8, +0xfc) AFTER the
 * game's apply; if the apply moves it on (its frame counter is +0x1c8, modulo +0x1c0; the jitter comes from the table
 * at +0x190 - fsr4_f2.inc, F3), that would be the next frame's. For the 12 apply calls after a chain became READY,
 * and after each change of the FSR4 jitter row, the render thread notes those words before and after the apply into
 * a ring (memory only, the upscaler object's own fields, which F3 read every frame); the status thread writes them. */
struct f4_jrec
{
    uint64_t call;
    uint32_t cnt[2], mod[2], jit[2][2]; /* [0] before the apply, [1] after it */
    uint32_t tab[4];                    /* +0x190..+0x19f after the apply, as they are */
    uint32_t ubo[2];                    /* the jitter written into the block's UBO (float bits) */
    uint32_t inserted;
};
#define F4_JLOG 32u
#define F4_JLOG_CALLS 12u
static f4_jrec g_f4_jlog[F4_JLOG];
static volatile uint64_t g_f4_jlog_w = 0;   /* records in the ring so far (the render thread alone writes) */
static volatile uint32_t g_f4_jlog_req = 0; /* the worker: a new value asks for F4_JLOG_CALLS more */
static f4_jrec g_f4_jpend;                  /* the render thread's: the call being noted */
static uint32_t g_f4_jlog_seen = 0, g_f4_jlog_left = 0;
static int g_f4_jopen = 0; /* 0 nothing, 1 the "before" half is in g_f4_jpend, 2 complete: goes out at the next call */

/* our part of the frame-label page (GPU-visible direct memory, lsfg_test.cpp): the fence, the marker, timestamps */
static inline volatile uint64_t *f4_fence(void)
{
    return (volatile uint64_t *)((volatile uint8_t *)g_label + 0x1000);
}
static inline volatile uint32_t *f4_marker(void)
{
    return (volatile uint32_t *)((volatile uint8_t *)g_label + 0x1040);
}
static inline volatile uint64_t *f4_ts(uint32_t slot, uint32_t which)
{
    return (volatile uint64_t *)((volatile uint8_t *)g_label + 0x1100 + slot * 16u + which * 8u);
}
/* F4f: where the timestamp in front of the game's upscaler goes, for the call that takes the block of `slot` (right
 * after f4_ts's F4_RING pairs: one flush covers both) */
static inline volatile uint64_t *f4_ts_taa(uint32_t slot)
{
    return (volatile uint64_t *)((volatile uint8_t *)g_label + 0x1100 + F4_RING * 16u + slot * 8u);
}
/* F4l: the timestamp between the chain's last kernel and the RCAS dispatch of the block in `slot` (0x11C0..0x1200 of
 * the label page; nothing else uses 0x1000 and up but this module). The three kinds: one flush of F4_RING * 32 bytes. */
static inline volatile uint64_t *f4_ts_rcas(uint32_t slot)
{
    return (volatile uint64_t *)((volatile uint8_t *)g_label + 0x1100 + F4_RING * 24u + slot * 8u);
}
/* Step B (9.3): the depth of field's two stamps of the block in `slot`: d0 after the first RCAS pass (or the chain's last
 * kernel without one), d1 after D5 - 0x1200..0x127F (free since F7a moved F4s's to 0x1800; fsr4_rstat.inc is 0x1400) */
static inline volatile uint64_t *f4_ts_dof(uint32_t slot, uint32_t which)
{
    return (volatile uint64_t *)((volatile uint8_t *)g_label + 0x1100 + F4_RING * 32u + slot * 16u + which * 8u);
}
static_assert(0x1100u + F4_RING * 48u <= 0x1400u, "the DOF stamps end before fsr4_rstat.inc's");

static inline void f4_desc(uint64_t obj, uint32_t w[8])
{
    const uint64_t desc = mv_ld(mv_ld(mv_ld(obj, 8), 0x28), 0x18);
    for (int j = 0; j < 4; j++)
    {
        const uint64_t q = mv_ld(desc, (uint64_t)j * 8u);
        w[2 * j] = (uint32_t)q;
        w[2 * j + 1] = (uint32_t)(q >> 32);
    }
}
static bool f4_pub_read(f4_key *k, uint64_t *call, uint64_t *t)
{
    for (int tries = 0; tries < 8; tries++)
    {
        const uint64_t s0 = __atomic_load_n(&g_f4_pub.seq, __ATOMIC_ACQUIRE);
        if (s0 & 1u)
            continue;
        *k = g_f4_pub.key;
        *call = g_f4_pub.call;
        *t = g_f4_pub.tsc;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&g_f4_pub.seq, __ATOMIC_ACQUIRE) == s0)
            return *call != 0;
    }
    return false;
}

static const uint32_t k_f4_ts_packet[3] = {0xc0064900u, 0x0030c528u, 0x63000000u}; /* ps5vk_encode_trace_timestamp */

/* ================================================================ F4f / F4h: what the game's upscaler recorded
 * fsr4_f4_pm4.h: the words between the command buffer's write pointer before the game's apply (g_f4_up0) and the
 * point our block is inserted at, read as PM4 packets - f4_taa_walk, the list of packets SKIP lives with, the rule a
 * WAIT_REG_MEM has to pass (F4h), and the census' text. Plain C++ over the words, so a host test runs it
 * (fsr4/tests/pm4_walk_test.cpp).
 * The census (a log only): for the first F4_CEN_FRAMES inserted frames after a chain became READY the render thread
 * keeps the walk's result in a ring, the status thread writes it; F4h: the first of those frames' words are kept
 * whole too (g_f4_dump) and written in hex with every packet decoded. Memory only on the render thread: it reads the
 * words it has just recorded itself. */
#include "fsr4_f4_pm4.h"
#define F4_CEN 16u       /* the ring: two requests' worth, so the status thread (once a second) is never lapped */
#define F4_CEN_FRAMES 8u /* inserted frames noted after each READY */
static f4_taa_rec g_f4_cen[F4_CEN];
static volatile uint64_t g_f4_cen_w = 0;   /* records in the ring so far (the render thread alone writes) */
static volatile uint32_t g_f4_cen_req = 0; /* the worker: a new value asks for F4_CEN_FRAMES more */
static f4_taa_rec g_f4_walk;               /* the render thread's: this call's walk */
/* F4h: the whole range of the first census frame after a READY, as the game recorded it (before any patch). The
 * render thread writes the fields, then seq (odd while it writes); the status thread copies and checks seq */
#define F4_DUMP_WORDS 512u
static struct
{
    volatile uint32_t seq;
    uint32_t n, total;
    uint64_t call;
    uint32_t w[F4_DUMP_WORDS];
} g_f4_dump;
/* F4r (THIET-KE-F4R P4): at one jitter phase (the counter after the apply, modulo its cycle, = 3), the first time a
 * chain is live and at the first such apply after each reset of the game's: the upscaler object +0x40..+0x1ff, the
 * apply's 22 inputs, the TAA's 208-byte constants (the source of the range's first DMA_DATA, when readable). The
 * render thread fills it between two moves of g_f4r_seq (odd while written); the status thread writes it out, and
 * the words that differ from the first one when the sizes are the same (the clean state against a broken one) */
#define F4R_OBJ_WORDS 112u
#define F4R_CB_WORDS 52u
struct f4r_dump
{
    uint64_t gen, call, cb_src; /* gen: the slot-10 calls inside resets at the capture */
    uint32_t lw, lh, ow, oh, cnt, cyc, cb_ok, cb_ctl, cb_bytes, ndma;
    uint32_t obj[F4R_OBJ_WORDS];
    uint64_t in[22];
    uint32_t cb[F4R_CB_WORDS];
};
static volatile uint32_t g_f4r_seq = 0;
static f4r_dump g_f4r_dump;
static uint64_t g_f4r_gen_done = ~0ull; /* the render thread's: the reset generation last dumped */
static void f4r_capture(uint64_t b, uint64_t gen, uint64_t call, const f4_key &K, bool walked, uint32_t cnt, uint32_t cyc)
{
    const uint32_t sq = g_f4r_seq;
    __atomic_store_n(&g_f4r_seq, sq + 1u, __ATOMIC_RELEASE);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    f4r_dump &d = g_f4r_dump;
    d.gen = gen;
    d.call = call;
    d.lw = K.lw, d.lh = K.lh, d.ow = K.ow, d.oh = K.oh, d.cnt = cnt, d.cyc = cyc;
    for (uint32_t i = 0; i < F4R_OBJ_WORDS; i++)
        d.obj[i] = ul_ld32(b, 0x40u + 4u * (uint64_t)i);
    memcpy(d.in, g_mv_in, sizeof(d.in));
    d.cb_src = 0, d.cb_ok = 0, d.cb_ctl = 0, d.cb_bytes = 0, d.ndma = walked ? g_f4_walk.ndma : 0u;
    memset(d.cb, 0, sizeof(d.cb));
    if (walked && g_f4_walk.ndma != 0u)
    {
        d.cb_ctl = g_f4_walk.dma_ctl;
        d.cb_src = g_f4_walk.dma_src;
        d.cb_bytes = g_f4_walk.dma_bytes;
        const uint32_t sm = f4pm_dma_src(d.cb_ctl); /* 0 an address, 3 an address via L2; 1 GDS, 2 immediate data */
        if ((sm == 0u || sm == 3u) && mv_plausible(d.cb_src) && dcbp_readable(d.cb_src, F4R_CB_WORDS * 4u))
        {
            memcpy(d.cb, (const void *)(uintptr_t)d.cb_src, F4R_CB_WORDS * 4u);
            d.cb_ok = 1u;
        }
    }
    __atomic_thread_fence(__ATOMIC_RELEASE);
    __atomic_store_n(&g_f4r_seq, sq + 2u, __ATOMIC_RELEASE);
}
/* F4h: the first frame SKIP patched - its waits, for the log (the render thread writes, then `set`) */
static struct
{
    volatile uint32_t set;
    uint32_t nwait, ndisp, words;
    uint64_t call;
    f4_taa_wait wait[F4_TAA_MAX_WAIT];
} g_f4_skip_ok;
static uint32_t g_f4_cen_seen = 0, g_f4_cen_left = 0;
/* F4q (THIET-KE-F4Q 6.4-6.5): the upscaler range's shape, apply by apply (the render thread writes; the worker logs) */
#define F4Q_SH_EV 8u
struct f4q_sh_ev
{
    uint64_t call;
    uint32_t ok, nd, words, pnd, pwords, verdict;
    uint32_t mid;     /* 6.6: the range has the place right behind the second pass and focus-mid is on */
    uint32_t d[3][3]; /* the first three dispatches: x groups, y groups, initiator */
};
static struct
{
    volatile uint64_t known, other, held, back_resets; /* applies walked with the plain shape / another; blocks held
                                                        * for it; history resets on the first block back */
    volatile uint64_t first_other;                     /* the apply the last odd run began at */
    volatile uint32_t last_nd, ex_w, ex_h;             /* the last odd range: its dispatches, the extra pass's grid */
    volatile uint64_t ev_w;                            /* change events written */
    volatile uint64_t mid, mid_bad;                    /* 6.6: blocks put before the extra pass; frames where the
                                                        * reserved words were not right behind the range (none) */
    volatile uint64_t mid_ud;                          /* 6.7: blocks held: the game's USER_DATA_0/1 not found */
    f4q_sh_ev ev[F4Q_SH_EV];
} g_f4q_sh;
/* 6.7: what the user data looked like at the first focus-mid frame of each odd run (the render thread writes it, the
 * worker logs it) */
static struct
{
    volatile uint64_t seq; /* odd: being written */
    uint64_t call;
    uint32_t ours_ok, game_ok, ours, known, ud0, ud1;
    int rst;
} g_f4q_udn;
static bool g_f4q_udn_run = false; /* the render thread's: noted in this odd run */
static void f4q_ud_note(uint64_t call, bool ours_ok, bool game_ok, uint32_t ours, const f4q_ud &g, int rst)
{
    if (g_f4q_udn_run)
        return;
    g_f4q_udn_run = true;
    const uint64_t q = g_f4q_udn.seq;
    __atomic_store_n(&g_f4q_udn.seq, q + 1u, __ATOMIC_RELEASE);
    g_f4q_udn.call = call;
    g_f4q_udn.ours_ok = ours_ok ? 1u : 0u;
    g_f4q_udn.game_ok = game_ok ? 1u : 0u;
    g_f4q_udn.ours = ours;
    g_f4q_udn.known = g.known;
    g_f4q_udn.ud0 = g.v[0];
    g_f4q_udn.ud1 = g.v[1];
    g_f4q_udn.rst = rst;
    __atomic_store_n(&g_f4q_udn.seq, q + 2u, __ATOMIC_RELEASE);
}
static int g_f4q_sh_pok = -1; /* the render thread's: the previous range plain (1) / odd (0) / none yet (-1) */
static uint32_t g_f4q_sh_pnd = 0, g_f4q_sh_pwords = 0;
static bool g_f4q_sh_heldrun = false; /* a block was held since the last one went in */
static void f4q_shape_note(bool ok, bool mid, uint64_t call)
{
    const f4_taa_rec &r = g_f4_walk;
    __atomic_store_n(&g_f4q_shape_now, ok ? 0u : 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4q_shape_nd, r.ndisp, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4q_shape_tsc, tsc(), __ATOMIC_RELEASE);
    if (ok)
    {
        __atomic_store_n(&g_f4q_sh.known, g_f4q_sh.known + 1u, __ATOMIC_RELEASE);
        g_f4q_udn_run = false; /* 6.7: the next odd run notes its user data again */
    }
    else
    {
        __atomic_store_n(&g_f4q_sh.other, g_f4q_sh.other + 1u, __ATOMIC_RELEASE);
        g_f4q_sh.last_nd = r.ndisp;
        g_f4q_sh.ex_w = r.ndisp > 2u ? r.disp_w[2][0] : 0u;
        g_f4q_sh.ex_h = r.ndisp > 2u ? r.disp_w[2][1] : 0u;
        if (g_f4q_sh_pok != 0)
            g_f4q_sh.first_other = call;
    }
    if (g_f4q_sh_pok == (ok ? 1 : 0) && g_f4q_sh_pnd == r.ndisp)
        return;
    /* a change (or an odd first range): one event for the log, and the census once more - its first frame's words
     * whole (the dump below, this same apply) */
    if (g_f4q_sh_pok >= 0 || !ok)
    {
        const uint64_t w = g_f4q_sh.ev_w;
        f4q_sh_ev &e = g_f4q_sh.ev[w % F4Q_SH_EV];
        e.call = call;
        e.ok = ok ? 1u : 0u;
        e.nd = r.ndisp;
        e.words = r.words;
        e.pnd = g_f4q_sh_pnd;
        e.pwords = g_f4q_sh_pwords;
        e.verdict = r.verdict;
        e.mid = mid ? 1u : 0u;
        for (uint32_t d = 0; d < 3u; d++)
        {
            const bool have = d < r.ndisp && d < F4_TAA_MAX_DISP;
            e.d[d][0] = have ? r.disp_w[d][0] : 0u;
            e.d[d][1] = have ? r.disp_w[d][1] : 0u;
            e.d[d][2] = have ? r.disp_w[d][3] : 0u;
        }
        __atomic_store_n(&g_f4q_sh.ev_w, w + 1u, __ATOMIC_RELEASE);
        g_f4_cen_left = F4_CEN_FRAMES;
    }
    g_f4q_sh_pok = ok ? 1 : 0;
    g_f4q_sh_pnd = r.ndisp;
    g_f4q_sh_pwords = r.words;
}
/* the last walked range was odd, and lately (a stale value - FSR4 off, nothing walked - says nothing) */
static inline bool f4q_shape_odd_now(void)
{
    return __atomic_load_n(&g_f4q_shape_now, __ATOMIC_ACQUIRE) != 0u &&
           TSC_NS(__atomic_load_n(&g_f4q_shape_tsc, __ATOMIC_ACQUIRE), tsc()) < 1000000000ull;
}

/* ================================================================ the game's render thread: memory only */
static void f4_apply_before(uint64_t b)
{
    g_f4_cb = 0;
    /* F4e, the jitter's phase: the note of the call before this one goes into the ring, complete; then this call's
     * "before" half, while notes are asked for */
    if (g_f4_jopen == 2)
    {
        const uint64_t w = g_f4_jlog_w;
        g_f4_jlog[w % F4_JLOG] = g_f4_jpend;
        __atomic_store_n(&g_f4_jlog_w, w + 1u, __ATOMIC_RELEASE);
    }
    g_f4_jopen = 0;
    {
        const uint32_t rq = __atomic_load_n(&g_f4_jlog_req, __ATOMIC_ACQUIRE);
        if (rq != g_f4_jlog_seen)
        {
            g_f4_jlog_seen = rq;
            g_f4_jlog_left = F4_JLOG_CALLS;
        }
    }
    {
        const uint32_t rq = __atomic_load_n(&g_f4_cen_req, __ATOMIC_ACQUIRE); /* F4f: the census, as the phase note */
        if (rq != g_f4_cen_seen)
        {
            g_f4_cen_seen = rq;
            g_f4_cen_left = F4_CEN_FRAMES;
        }
    }
    if (g_f4_jlog_left != 0 && b == MV_OBJ_FALLBACK && mv_plausible(b))
    {
        memset(&g_f4_jpend, 0, sizeof(g_f4_jpend));
        g_f4_jpend.cnt[0] = ul_ld32(b, 0x1c8);
        g_f4_jpend.mod[0] = ul_ld32(b, 0x1c0);
        g_f4_jpend.jit[0][0] = ul_ld32(b, 0xf8);
        g_f4_jpend.jit[0][1] = ul_ld32(b, 0xfc);
        g_f4_jopen = 1;
    }
    if (__atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) < 0 && __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE) < 0)
        return; /* FILM-TAA: a TAA-film block needs the command buffer as an FSR4 block does */
    const uint64_t fs = dcbp_fs();
    uint64_t ctx = 0;
    if (fs == g_f4_fs_ok && fs != 0)
    {
        ctx = *(const volatile uint64_t *)(uintptr_t)(fs - 0x28);
        if (ctx != g_f4_ctx_ok)
            ctx = dcbp_readable(ctx + 0x12610, 0x30) ? ctx : 0;
    }
    else if (dcbp_readable(fs - 0x28, 8))
    {
        ctx = *(const volatile uint64_t *)(uintptr_t)(fs - 0x28);
        if (!dcbp_readable(ctx + 0x12610, 0x30))
            ctx = 0;
    }
    if (ctx == 0)
        return;
    g_f4_fs_ok = fs;
    g_f4_ctx_ok = ctx;
    g_f4_cb = ctx + 0x12610;
    /* F4f: a GPU timestamp in front of the upscaler's own commands, to time the game's TAA: with the block's head
     * timestamp (right after the TAA) it brackets what the upscaler records. Memory only, as the block's insertion:
     * sceAgcCbNop for 8 words, the packet written over them. Only once a block went in the same way (g_f4_layout == 1:
     * the buffer and sceAgcCbNop are what this code knows), with timestamps on, and with room to spare. It lands in
     * the slot of the block this call takes if it takes one (g_f4_use: this thread alone moves it); a call that takes
     * none leaves a timestamp no block pairs with (the status thread only pairs a head that follows it closely).
     * Only for the upscaler object f4_apply_after inserts for. g_f4_up0 is read AFTER it: "the upscaler's own words"
     * (f4_apply_after) never counts these 8. */
    {
        agc_cb_head *const c = (agc_cb_head *)(uintptr_t)g_f4_cb;
        if (b == MV_OBJ_FALLBACK && mv_plausible(b) && !g_f4_taa_ts_bad &&
            __atomic_load_n(&g_f4_layout, __ATOMIC_ACQUIRE) == 1 &&
            !__atomic_load_n(&g_f4_nots, __ATOMIC_ACQUIRE) && sceAgcCbNop != nullptr && g_label != nullptr &&
            c->bottom <= c->up && c->up <= c->down && (uint64_t)(c->down - c->up) >= F4_TAA_TS_ROOM)
        {
            uint32_t *const p = sceAgcCbNop((void *)c, 8u);
            const int64_t delta = p ? (int64_t)(c->up - p) : -1;
            if (p && (delta == 8 || delta == 9))
            {
                const uint64_t at = (uint64_t)(uintptr_t)f4_ts_taa((uint32_t)(g_f4_use % F4_RING));
                p[0] = k_f4_ts_packet[0];
                p[1] = k_f4_ts_packet[1];
                p[2] = k_f4_ts_packet[2];
                p[3] = (uint32_t)at;
                p[4] = (uint32_t)(at >> 32);
                p[5] = p[6] = p[7] = 0u;
                if (delta == 9)
                    p[8] = F4_NOP1;
                g_f4c.taa_ts++;
            }
            else
                g_f4_taa_ts_bad = 1; /* its NOP stays (harmless); the block's own insertion judges the layout */
        }
    }
    g_f4_up0 = (uint64_t)(uintptr_t)((const agc_cb_head *)(uintptr_t)g_f4_cb)->up;
}
/* after the game's upscaler recorded its commands. inputs_ok: mv_apply_hook read this call's descriptors;
 * cut: the game's own history reset, a field-of-view jump or a resize */
static void f4_apply_after(uint64_t a, uint64_t b, bool inputs_ok, bool cut)
{
    if (b != MV_OBJ_FALLBACK || !mv_plausible(b) || !inputs_ok)
        return;
    const uint64_t call = g_f4c.calls + 1u;
    const float ty_live = f4_fov_live(); /* G6: the camera's live tan (this call's inputs), 0 not live */
    if (g_f4_jopen == 1) /* F4e, the jitter's phase: the "after" half (b is the upscaler object, checked above) */
    {
        g_f4_jpend.call = call;
        g_f4_jpend.cnt[1] = ul_ld32(b, 0x1c8);
        g_f4_jpend.mod[1] = ul_ld32(b, 0x1c0);
        g_f4_jpend.jit[1][0] = ul_ld32(b, 0xf8);
        g_f4_jpend.jit[1][1] = ul_ld32(b, 0xfc);
        for (int j = 0; j < 4; j++)
            g_f4_jpend.tab[j] = ul_ld32(b, 0x190 + 4u * (uint64_t)j);
        g_f4_jopen = 2;
        g_f4_jlog_left--;
    }
    f4_key K;
    for (int j = 0; j < 8; j++)
    {
        K.w[0][j] = g_mv_words[2][j]; /* colour */
        K.w[1][j] = g_mv_words[1][j]; /* depth */
        K.w[2][j] = g_mv_words[0][j]; /* motion */
    }
    f4_desc(mv_ld(a, 0), K.w[3]);
    K.lw = ul_ld32(b, 0x44);
    K.lh = ul_ld32(b, 0x48);
    K.ow = ul_ld32(b, 0x4c);
    K.oh = ul_ld32(b, 0x50);
    {
        const uint64_t ps = g_f4_pub.seq;
        __atomic_store_n(&g_f4_pub.seq, ps | 1u, __ATOMIC_RELEASE);
        __atomic_thread_fence(__ATOMIC_RELEASE);
        g_f4_pub.key = K;
        g_f4_pub.call = call;
        g_f4_pub.tsc = tsc();
        __atomic_thread_fence(__ATOMIC_RELEASE);
        __atomic_store_n(&g_f4_pub.seq, (ps | 1u) + 1u, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&g_f4c.calls, call, __ATOMIC_RELEASE);
    const f4_inflight_scope inflight; /* F4e: from here to every way out of this function (see g_f4_inflight) */
    int var = __atomic_load_n(&g_f4_live_var, __ATOMIC_SEQ_CST);
    bool taa = false; /* FILM-TAA: a TAA-film block (FSR4's live word first; the worker never holds both) */
    if (var < 0)
    {
        var = __atomic_load_n(&g_f4_taa_live, __ATOMIC_SEQ_CST);
        taa = var >= 0;
    }
    if (var < 0 || __atomic_load_n(&g_f4_layout, __ATOMIC_ACQUIRE) < 0)
        return;
    if (g_f4_cb == 0)
    {
        /* f4_apply_before did not see the render thread's command buffer (FSR4 came on between the two, or the
         * context is not readable): no block is taken, nothing is judged */
        g_f4c.nocb++;
        return;
    }
    agc_cb_head *const c = (agc_cb_head *)(uintptr_t)g_f4_cb;
    const uint64_t up = c ? (uint64_t)(uintptr_t)c->up : 0;
    /* the upscaler's own words went into this buffer, just now (else this is not where its commands are) */
    const bool here = c != nullptr && sceAgcCbNop != nullptr && c->bottom <= c->up && c->up <= c->down &&
                      (uint64_t)(uintptr_t)c->bottom <= g_f4_up0 && g_f4_up0 < up && up - g_f4_up0 < (64u << 20);
    /* F4q (THIET-KE-F4Q 6.4): the TAA's own words, [g_f4_up0, up) - in this buffer, before where a block goes, written
     * by this thread during this call - walked on EVERY apply (97-143 words), before a block is taken: a range whose
     * shape is not the plain one (two direct dispatches, the render's grid of 8x8 then the output's; the game's Focus,
     * L3+R3, adds a third pass at half the render) gets no block, and the game's TAA picture is shown. After the third
     * pass the images the key names are not what it says any more (06/12: our block there made 64 KB tiles of garbage,
     * at RUN); the game's own picture in Focus was clean.
     * 6.6 (focus-mid, the default since 6.8): such a range that starts with the plain two passes gets the block right
     * behind the second one - where a plain frame has it - and the game's tail (its barrier and extra pass) after it
     * (fsr4_f4_pm4.h) */
    bool shape_ok = true;
    uint32_t mid_split = 0;
    if (here)
    {
        f4_taa_walk((const uint32_t *)(uintptr_t)g_f4_up0, (up - g_f4_up0) / 4u, &g_f4_walk);
        g_f4_walk.call = call;
        shape_ok = f4q_shape_ok(&g_f4_walk, K.lw, K.lh, K.ow, K.oh);
        if (!shape_ok && __atomic_load_n(&g_f4q_focus_mid, __ATOMIC_ACQUIRE))
            mid_split = f4q_mid_split(&g_f4_walk, K.lw, K.lh, K.ow, K.oh);
        f4q_shape_note(shape_ok, mid_split != 0u, call);
        if (g_f4_cen_left != 0) /* as the game recorded it: before anything is patched */
        {
            if (g_f4_cen_left == F4_CEN_FRAMES) /* F4h: the first one's words, whole */
            {
                const uint32_t total = g_f4_walk.words;
                const uint32_t nd = total < F4_DUMP_WORDS ? total : F4_DUMP_WORDS;
                const uint32_t sq = g_f4_dump.seq;
                __atomic_store_n(&g_f4_dump.seq, sq + 1u, __ATOMIC_RELEASE);
                memcpy(g_f4_dump.w, (const void *)(uintptr_t)g_f4_up0, (size_t)nd * 4u);
                g_f4_dump.n = nd;
                g_f4_dump.total = total;
                g_f4_dump.call = call;
                __atomic_store_n(&g_f4_dump.seq, sq + 2u, __ATOMIC_RELEASE);
            }
            const uint64_t cw = g_f4_cen_w;
            g_f4_cen[cw % F4_CEN] = g_f4_walk;
            __atomic_store_n(&g_f4_cen_w, cw + 1u, __ATOMIC_RELEASE);
            g_f4_cen_left--;
        }
    }
    {
        /* F4r (P4): the dump, at the phase where the jitter is (0, 0), once a chain is live and after each reset */
        const uint64_t gen = __atomic_load_n(&g_ul_s10_reset_calls, __ATOMIC_ACQUIRE);
        const uint32_t cyc = ul_ld32(b, 0x1c0), cnt = ul_ld32(b, 0x1c8);
        if (gen != g_f4r_gen_done && cyc != 0u && cyc <= 64u && cnt % cyc == 3u % cyc)
        {
            g_f4r_gen_done = gen;
            f4r_capture(b, gen, call, K, here, cnt, cyc);
        }
    }
    /* the next block, if it was built for exactly these images and sizes; one built for others is dropped */
    f4_slot *s = nullptr;
    uint64_t use = 0;
    for (int tries = 0; tries < 3; tries++)
    {
        use = g_f4_use;
        f4_slot &cs = g_f4_slots[use % F4_RING];
        if (__atomic_load_n(&cs.state, __ATOMIC_ACQUIRE) != F4S_READY || cs.seq != use)
            break;
        int ready = F4S_READY;
        if (cs.var == var && cs.taa == taa && memcmp(&cs.key, &K, sizeof(K)) == 0)
        {
            if (__atomic_compare_exchange_n(&cs.state, &ready, F4S_CALLED, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
                s = &cs;
            break;
        }
        if (!__atomic_compare_exchange_n(&cs.state, &ready, F4S_MISSED, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            break;
        g_f4c.keymiss++;
        __atomic_store_n(&g_f4_use, use + 1u, __ATOMIC_RELEASE);
    }
    if (s == nullptr)
    {
        g_f4c.notready++;
        return;
    }
    /* from here the block is ours: whatever happens, the next call looks at the next one */
    bool done = false;
    /* 6.7: the game's third pass keeps the USER_DATA_0/1 its group's first dispatch set, from before the range; our
     * block's kernels write them. What the game's words leave there at the block's place is looked up, and put back
     * behind the block (fsr4_f4_pm4.h); not found, the block is held - the game's TAA picture, as (a) shows it */
    uint32_t rst[F4Q_RST_MAX];
    uint32_t rst_n = 0;
    bool mid_ud_hold = false;
    if (here && mid_split != 0u)
    {
        f4q_ud ours = {}, game = {};
        const bool ours_ok = f4q_ud_walk(s->buf, s->words, &ours);
        const bool game_ok =
            ours_ok && f4q_ud_at(c->bottom, (const uint32_t *)(uintptr_t)g_f4_up0 + mid_split, F4Q_UD_NEED, &game);
        const int r = game_ok ? f4q_ud_restore(&game, ours.wrote, F4Q_UD_NEED, rst) : -1;
        if (r < 0 || (uint32_t)r > F4Q_RST_MAX)
            mid_ud_hold = true;
        else
            rst_n = (uint32_t)r;
        f4q_ud_note(call, ours_ok, game_ok, ours.wrote, game, r);
    }
    if (!here)
    {
        g_f4c.nocb++;
        if (__atomic_load_n(&g_f4_layout, __ATOMIC_ACQUIRE) == 0) /* the first look: not the layout this code knows */
        {
            g_f4c.layout_bad++;
            __atomic_store_n(&g_f4_layout, -1, __ATOMIC_RELEASE);
        }
    }
    else if ((!shape_ok && mid_split == 0u && !__atomic_load_n(&g_f4q_focus_insert, __ATOMIC_ACQUIRE)) || mid_ud_hold)
    {
        if (mid_ud_hold)
            __atomic_store_n(&g_f4q_sh.mid_ud, g_f4q_sh.mid_ud + 1u, __ATOMIC_RELEASE);
        /* F4q: not the plain shape - no block this frame, the game's TAA picture is shown (`done` stays false: the
         * block is MISSED). Nothing to reset: g_f4_last_call moves only when a block goes in, so the first block back
         * resets the history by itself after a longer hold (see 2d below; one or two frames are bridged) */
        __atomic_store_n(&g_f4q_sh.held, g_f4q_sh.held + 1u, __ATOMIC_RELEASE);
        g_f4q_sh_heldrun = true;
    }
    else if ((uint64_t)(c->down - c->up) < (uint64_t)s->words + rst_n + 64u)
        g_f4c.noroom++; /* never past the end: no call into the game's out-of-space handler from here */
    else
    {
        /* the frame's constants (fsr4_f2.inc's layout, make_student_chain.py's ue_frame): motion in render pixels,
         * the jitter in render pixels as the upscaler holds it after its apply (b + 0xf8), only when it looks like
         * one; the exposure comes from the block's own kernels (the texture), so both pre-exposures are 1 */
        /* 2d (issue #6): F4e..i6 started the history over after ANY frame with no block (not ready, no room, a frame of
         * another shape): one frame of the game's TAA, then a frame of FSR4 with no history - a flash in HDR. A gap of
         * one or two frames now keeps it: the history is the last block's output, one or two frames older than the
         * motion vectors expect, which the network takes as a little disocclusion where things moved, far less than a
         * cut. A camera cut, a longer gap (Focus' extra pass holds the block for as long as it lasts) or the
         * diagnostic switch still start it over. f4_exp.comp starts it over too for a state of another build. */
        /* FILM-TAA 8.7: an FSR4 block after TAA-film blocks starts its history over (not bridged); a TAA-film block's
         * reset word (read by f4_exp.comp alone) is a cut or a gap */
        const uint64_t gap = call - g_f4_last_call;
        const bool bridge = !s->taa && !cut && g_f4_last_call != 0u && gap >= 2u && gap <= F4_GAP_BRIDGE &&
                            !__atomic_load_n(&g_f4_gapreset, __ATOMIC_ACQUIRE) && !g_f4_taa_since;
        const bool reset = s->taa ? cut || call - g_f4_taa_last_call != 1u : cut || g_f4_taa_since || (gap != 1u && !bridge);
        const uint32_t jb[2] = {ul_ld32(b, 0xf8), ul_ld32(b, 0xfc)};
        float jx, jy;
        memcpy(&jx, &jb[0], 4);
        memcpy(&jy, &jb[1], 4);
        /* F4d: both components negated by default (F4c's test on the console: clearly less ghosting and flicker than
         * the game's own sign); the menu's FSR4 jitter row picks the game's sign or one axis, to confirm each */
        const int jmode = __atomic_load_n(&g_f4_jitmode, __ATOMIC_ACQUIRE);
        const float jsx = (jmode == 0 || jmode == 2) ? -1.0f : 1.0f, jsy = (jmode == 0 || jmode == 3) ? -1.0f : 1.0f;
        const float jxu = (jx == jx && jx > -1.0f && jx < 1.0f) ? jsx * jx : 0.0f;
        const float jyu = (jy == jy && jy > -1.0f && jy < 1.0f) ? jsy * jy : 0.0f;
        {
            uint32_t jb2[2];
            memcpy(&jb2[0], &jxu, 4);
            memcpy(&jb2[1], &jyu, 4);
            g_f4_jit[0] = jb2[0];
            g_f4_jit[1] = jb2[1];
            if (g_f4_jopen == 2)
                g_f4_jpend.ubo[0] = jb2[0], g_f4_jpend.ubo[1] = jb2[1];
        }
        const float OW = (float)K.ow, OH = (float)K.oh, LW = (float)K.lw, LH = (float)K.lh;
        const float sx = OW / LW, sy = OH / LH;
        const float mk = (float)f4r_mvk_now() / 1000.0f; /* F4r P3: 1 unless the test asks (x 1.0f: the same bits) */
        const float u16[16] = {1.0f / OW, 1.0f / OH, sx, sy, 1.0f / sx, 1.0f / sy, jxu, jyu,
                               (1.0f / LW) * mk, (1.0f / LH) * mk, OW, OH, LW, LH, 0.0f, 0.0f};
        uint8_t *const u = (uint8_t *)s->ubo;
        /* F4e: did the GPU raise the reset of the block that used this UBO before (f4_exp.comp writes word 18)?
         * Only when that block has run to its end - the marker, written by the last packet of a block, is at it or
         * past it - and only for a word the CPU wrote as 0. Both are GPU-written memory: the CPU's lines are dropped
         * first, then read (as the status thread reads the marker, the fence and the timestamps); this thread flushed
         * the UBO's lines after its own write, so the read comes from memory. */
        bool have_v = false; /* WindyFilm step 3: the chain's exposure read back here, for the game's beside it */
        float cv[3] = {0.0f, 0.0f, 0.0f};
        const bool m_prev = s->meter; /* WindyFilm PROMPT-5: this slot's last block had the k meter */
        bool m_ran = false;
        s->meter = false;
        if (s->rt_seq != 0 && s->rt_ubo == s->ubo && s->rt_build == s->build)
        {
            ps5vk_flush_cpu_cache((const void *)f4_marker(), 4);
            if ((int32_t)(*f4_marker() - (uint32_t)s->rt_seq) >= 0)
            {
                ps5vk_flush_cpu_cache(u + 72, 4);
                const uint32_t w18 = *(const volatile uint32_t *)(u + 72);
                if (s->rt_w18 == 0u && w18 != 0u)
                    g_f4c.gpu_resets++;
                ps5vk_flush_cpu_cache(u + 88, 4);
                ps5vk_flush_cpu_cache(u + 108, 4);
                const uint32_t w27 = *(const volatile uint32_t *)(u + 108);
                if (w27 & 0x80000000u) /* i6b: the exposure kernel wrote it (the CPU writes the mode alone) */
                {
                    m_ran = true;
                    g_f4c.exp_frames++;
                    g_f4c.exp_moving += (w27 >> 30) & 1u;
                    g_f4c.exp_changed += (w27 >> 29) & 1u;
                    g_f4_pre_n++;
                    g_f4_pre_used += (w27 >> 28) & 1u; /* fix 1: the estimate differed from 1 by more than 1 % */
                    float v[3];
                    memcpy(&v[0], (const void *)(u + 88), 4); /* log2 of the exposure (word 22) */
                    v[1] = f4_half14(w27 & 0x3fffu);         /* log2 of the geometric mean, smoothed */
                    v[2] = f4_half14((w27 >> 14) & 0x3fffu); /* log2 of the arithmetic mean, smoothed */
                    const uint32_t rq = __atomic_load_n(&g_f4_expw_req, __ATOMIC_ACQUIRE);
                    if (g_f4_expw.seen != rq)
                    {
                        g_f4_expw.seen = rq;
                        g_f4_expw.n = 0u;
                        for (int i = 0; i < 3; i++)
                            g_f4_expw.s[i] = 0.0, g_f4_expw.mn[i] = 1e9f, g_f4_expw.mx[i] = -1e9f;
                    }
                    if (v[0] > -90.0f && v[0] < 90.0f)
                    {
                        have_v = true;
                        memcpy(cv, v, sizeof(cv));
                        g_f4_expw.n++;
                        for (int i = 0; i < 3; i++)
                        {
                            g_f4_expw.s[i] += v[i];
                            g_f4_expw.mn[i] = v[i] < g_f4_expw.mn[i] ? v[i] : g_f4_expw.mn[i];
                            g_f4_expw.mx[i] = v[i] > g_f4_expw.mx[i] ? v[i] : g_f4_expw.mx[i];
                        }
                    }
                }
            }
        }
        if (m_prev)
            wfm_collect(m_ran); /* WindyFilm PROMPT-5: the k meter's samples back (they ran with that block) */
        f4_game_exposure(have_v ? cv : nullptr); /* WindyFilm step 3: read only, logged on the 15 s line */
        s->rt_seq = 0; /* until this block is in the game's stream */
        memcpy(u, u16, 64);
        const uint32_t ui[5] = {K.ow, K.oh, reset ? 1u : 0u, K.lw, K.lh};
        memcpy(u + 64, ui, 20);
        const float pe[2] = {WF_PRE_EXPOSURE, WF_PRE_EXPOSURE}; /* wf_k.h: f4_hal.comp takes the same 1.0 */
        memcpy(u + 84, pe, 8);
        /* F4l: byte 92 (rcas_enabled) stays 0 - the post kernel reads it and would store mu-law colour into the
         * game's image; byte 96 (rcas_sharpness) = s of the level now, read by f4_rcas.comp only (0: it stores
         * nothing, for a block built with RCAS just before the row went OFF) */
        const float rs[2] = {0.0f, s->taa ? 0.0f : k_f4_sharp_s[f4_sharp_now()]}; /* FILM-TAA 2.4: no sharpness over the TAA */
        memcpy(u + 92, rs, 8);
        /* F4u: byte 100 (the chain's kernels declare it pad and never read it) = the colour grade's word, read by
         * f4_rcas.comp only; 0 (Color OFF) is the 4 bytes F4l wrote here */
        /* 2c: bit 30 (above the grade's bits, which f4_rcas.comp masks with 0x1fffff) = the diagnostic switch that
         * turns the HDR highlight guard off; 2e: bit 29 the low-light guard */
        /* lens Step A: bits 21-22, the lens's word (wl_lens.h wl_word: on, its half) - only in a block that has the
         * RCAS dispatch (s->rcas: it reads binding 7); lens 12-18: and only while the Depth of field row said now at its
         * build (s->lens) */
        const uint32_t gw = f4_grade_word() | (__atomic_load_n(&g_f4_rcashdr_off, __ATOMIC_ACQUIRE) ? 0x40000000u : 0u) |
                            (__atomic_load_n(&g_f4_rcasdark_off, __ATOMIC_ACQUIRE) ? 0x20000000u : 0u) |
                            (s->rcas && s->lens && (!s->taa || s->pass) ? f4_lens_bend_word() : 0u); /* FILM-TAA: no copy, no bend */
        memcpy(u + 100, &gw, 4);
        /* WindyFilm: byte 112 the film word (wf_film.h wf_word; 0 = no film), 116 film_k (wf_k.h, Fable 12-16): its
         * sign the mode - the default -2.4, the first look's auto k (every frame metered to middle grey) capped at 2.4
         * for the night; /data/viceFx/ps5-fg-film-kmax moves the cap, 0 lifts it, a negative value fixes k */
        const uint32_t fw = f4_film_word();
        /* WindyFilm 5a: byte 120 the grain word (0 unless this block has the template's dispatch), 124 the frame (the
         * template's seed and offset), 128..191 the template's constants for this stock and the gauge's pitch at this
         * output width */
        /* WindyFilm 5b / 5c: bit 8, this block's halation / bloom passes ran (the composite reads their level 0); bit 9,
         * its streak's (temp A); 5e: bits 12 / 13 Lab's glow / halo ran, 16..23 the bloom's ease (s->lab). G1
         * (THIET-KE-FILMOFF-1218.md 1, 3e): with the film colour OFF too, as on the PC - a block built without an
         * effect has its fields 0 */
        const uint32_t gw5 = (s->grain ? s->gword : 0u) | (s->hal & 3u) << 8 | s->lab | s->mist | s->wrap; /* Wrap: bits 7, 15, 16..23 */
        /* LENSFX: bytes 192..223, the eight floats (wx_fx.h wx_ubo) - only in a block that has the RCAS dispatch, and
         * (lens 12-18) only while its Depth of field row said now at its build. softlens: lens softness (fxa.w) only
         * where this block's passes made its Gaussian (s->soft) */
        float fx[8] = {};
        if (s->rcas && s->lens)
        {
            f4_fx_now(fx);
            /* G6: natural vignetting at the camera's live tan (wd_fov.h; the worker's when not live, the row OFF or
             * the hidden file) */
            fx[6] = wfv_natvig(fx[6], __atomic_load_n(&g_f4_fx_tyfile, __ATOMIC_ACQUIRE) != 0, ty_live);
        }
        if (!s->soft)
            fx[3] = 0.0f;
        /* G1: k for a block with a film or with one of its effects (the same k the film would get: its effects' levels
         * are set on L = c x k); softlens: lens softness takes it too; none: byte 116 0 as before */
        const bool kon = wf_fx_kon(fw, gw5) || fx[3] > 0.0f;
        const float fkb = kon ? f4_film_kbyte() : 0.0f;
        /* PROMPT-5 steps 5-6 (12-17): k from the game's r by the measured curve (> 0 = fixed for this block), unless
         * /data/viceFx/ps5-fg-film-kmax fixes k by hand or /data/viceFx/ps5-fg-film-kold asks for the old auto k; no r read yet
         * (base 0) or a bad one: the old k. Fable 12-17 (indoors the curve is 0.75 stop low): A x r x 0.70 once A's
         * buffer is found (wf_a.h) and trusted (within WF_A_TRUST stops of the curve), eased in and out over
         * WF_A_MIXBLK blocks (w); /data/viceFx/ps5-fg-film-anouse keeps the curve. The search, w and the log run film ON or
         * OFF; WF_A_UNTRUSTRUN untrusted blocks in a row drop A and the search starts again */
        const float fka = wfa_block();
        const float rr = g_f4_gx.last[0];
        const float kcur = g_f4_gx.base != 0u ? wf_k_curve(rr) : 0.0f;
        const float fkr = kon && !(fkb > 0.0f) && !__atomic_load_n(&g_f4_film_kold, __ATOMIC_ACQUIRE) ? kcur : 0.0f;
        const bool atr = fka > 0.0f && kcur > 0.0f && wf_a_trust(fka, kcur);
        if (fka > 0.0f && kcur > 0.0f && !atr)
        {
            g_wfa.untrusted++;
            if (++g_wfa.untrun >= WF_A_UNTRUSTRUN && __atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE) != 3)
                g_wfa.untrust_drops++, wfa_drop();
        }
        else if (atr)
            g_wfa.untrun = 0u;
        const float wa = wf_a_mix(g_wfa.w, atr && !__atomic_load_n(&g_wfa_nouse_on, __ATOMIC_ACQUIRE));
        /* while easing out after a bad read or a drop: the last good A at this r */
        const float kah =
            fka > 0.0f ? fka
            : g_wfa.A > 0.0f ? wf_a_k(g_wfa.A, rr, g_wfa_ak)
                             : 0.0f;
        g_f4_film_kr = fkr, g_f4_film_krr = rr;
        const float fkf = fkr > 0.0f ? wf_a_kmix(fkr, kah > 0.0f ? kah : fkr, wa) : fkb;
        g_wfa.w = wa, g_wfa.kr = kcur, g_wfa.ka = kah, g_wfa.kf = fkf, g_wfa.trusted = atr ? 1 : 0;
        __atomic_store_n(&g_wfa.using_a, fkr > 0.0f && wa > 0.0f && kah > 0.0f ? 1 : 0, __ATOMIC_RELEASE);
        /* the halation / bloom / streak passes take the same k (wf_hpass.k, f4_hal.comp's ps.z): this block's records
         * (G1: with the film OFF too - the composite divides by byte 116; softlens's passes are among them) */
        if (s->hal != 0u && g_f4.halp_map)
        {
            uint8_t *const hb = (uint8_t *)g_f4.halp_map + (size_t)(s - g_f4_slots) * WF_HMAXPASS * WF_HPSTRIDE;
            for (uint32_t q = 0; q < WF_HMAXPASS; q++)
                memcpy(hb + (size_t)q * WF_HPSTRIDE + offsetof(wf_hpass, k), &fkf, 4);
            ps5vk_flush_cpu_cache(hb, WF_HMAXPASS * WF_HPSTRIDE);
        }
        /* hdrsdr: bytes 224..239 (F4_HM_AT), the HDR-only trim's own four floats (wf_film.h wf_hm_vec of the word),
         * shared with nothing - only with the film on (the trim runs inside the film's branch) and only while the output
         * is HDR: all 0 in every SDR block */
        const uint32_t hm = fw != 0u ? f4_hm_word_now() : 0u;
        __atomic_store_n(&g_f4_hm_last, hm, __ATOMIC_RELEASE);
        float hmv[4];
        wf_hm_vec(hm, hmv);
        memcpy(u + F4_HM_AT, hmv, 16);
        uint32_t fk[2] = {fw, 0u};
        memcpy(&fk[1], &fkf, 4);
        memcpy(u + 112, fk, 8);
        /* bytes 120, 124: gw5 above, the frame */
        const uint32_t gf[2] = {gw5, (uint32_t)s->seq};
        memcpy(u + 120, gf, 8);
        if (s->taa && !s->pass) /* FILM-TAA: a TAA-film block built without the copy reads no stale one (barrel, CA, radial) */
            fx[0] = fx[1] = fx[2] = 0.0f;
        memcpy(u + 192, fx, 32); /* LENSFX's eight floats, read above (G6's natural vignetting, softlens's softness) */
        /* O17: bytes 240..255 (F4_EV_AT), the live exposure's own - 2^EV at 240 (0.0 = none), zeros after; in a block
         * that has the RCAS dispatch, film ON or OFF, whatever the Depth of field row says (LENSFX follows it, EV not) */
        const int evx = s->rcas ? __atomic_load_n(&g_f4_ev, __ATOMIC_ACQUIRE) : 0;
        const uint32_t ev4[4] = {wx_ev_bits(evx), 0u, 0u, 0u};
        memcpy(u + F4_EV_AT, ev4, 16);
        __atomic_store_n(&g_f4_ev_last, evx, __ATOMIC_RELEASE);
        /* word 26: the exposure state's tag; word 27: the exposure's mode (i6: 0 SMOOTH, 1 STEP, 2 SMOOTH F7C, 3 HOLD;
         * i6b: 4 SMOOTH i6a; f4_exp.comp, which writes its status back into word 27; both are past what the chain's
         * kernels read) */
        const int em = __atomic_load_n(&g_f4_expmode, __ATOMIC_ACQUIRE);
        uint32_t tail[2] = {s->build, (uint32_t)(em >= 0 && em <= 4 ? em : 0)};
        /* WindyFilm PROMPT-5: a shot asked for the k meter - this block's exposure kernel writes its samples (bit 8 of
         * the mode word; the kernel masks the mode with 255) */
        if (wfm_arm(s, have_v ? cv : nullptr, fw, fw != 0u ? fkb : 0.0f, fka, fw != 0u ? fkf : 0.0f))
            tail[1] |= 0x100u;
        /* fix 1: the pre-exposure estimate (bit 10), fix 3's gain lock instead (bit 12) */
        /* fx2: the estimate keeps the last frame's input samples in the meter's buffer - none (no room): no estimate */
        if (!__atomic_load_n(&g_f4_pre_off, __ATOMIC_ACQUIRE) && g_f4.meter_map)
            tail[1] |= 0x400u | (__atomic_load_n(&g_f4_pre_lock, __ATOMIC_ACQUIRE) ? 0x1000u : 0u) |
                       (__atomic_load_n(&g_f4_pre_measure, __ATOMIC_ACQUIRE) ? 0u : 0x800u);
        if (__atomic_load_n(&g_f4_flk, __ATOMIC_ACQUIRE) && g_f4.meter_map) /* the flicker diagnostic */
        {
            tail[1] |= 0x200u;
            static uint64_t flk_reads = 0;
            auto &fe = g_f4_flkc[(uint32_t)s->seq % F4_FLK_N];
            fe.seq = (uint32_t)s->seq;
            fe.call = call;
            fe.tsc = tsc();
            fe.reads = (uint32_t)g_f4_gx.reads;
            fe.flags = (reset ? 1u : 0u) | (bridge ? 2u : 0u) | (g_f4_gx.reads != flk_reads ? 4u : 0u);
            flk_reads = g_f4_gx.reads;
            memcpy(fe.r, (const void *)g_f4_gx.last, 16);
            fe.A = g_wfa.A;
            fe.lock = (uint32_t)__atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE);
            fe.fs[0] = fe.fs[1] = fe.fs[2] = -1.0f;
            const uint32_t fg = __atomic_load_n(&g_f4_fe_grid, __ATOMIC_ACQUIRE);
            const uint32_t gw = fg & 0x7fffu, gh = fg >> 15 & 0x7fffu;
            if (fg && g_f4.hal_room && g_f4.hal_map && gw * gh * WF_FE_STRIDE <= WF_FE_WORDS)
            {
                const float *const fg_m = (const float *)g_f4.hal_map + wf_fe_off();
                ps5vk_flush_cpu_cache((void *)fg_m, gw * gh * WF_FE_STRIDE * 4u);
                double raw = 0.0, out = 0.0, rel = 0.0;
                for (uint32_t j = 0; j < gw * gh; j++)
                {
                    const float b = fg_m[j * WF_FE_STRIDE], e = fg_m[j * WF_FE_STRIDE + 1u], a = fg_m[j * WF_FE_STRIDE + 2u];
                    if (!(e >= 0.0f) || isinf(e) || !(b >= 0.0f) || isinf(b))
                        continue;
                    float g = (b + WF_FE_EPS) / (e + WF_FE_EPS);
                    g = g < WF_FE_GMIN ? WF_FE_GMIN : g > WF_FE_GMAX ? WF_FE_GMAX : g;
                    raw += e, out += (double)g * e, rel += a > WF_FE_A0 + 1e-3f ? e : 0.0;
                }
                fe.fs[0] = (float)raw, fe.fs[1] = (float)out, fe.fs[2] = raw > 0.0 ? (float)(rel / raw) : 0.0f;
            }
        }
        memcpy(u + 104, tail, 8);
        /* Step B (5.4): a block with the depth of field - the first RCAS pass's copy of this UBO into slice 6 (no film,
         * no grain, no light), this UBO for the last pass (no sharpness; the lens's bits with FLAT); the focus's live
         * words in slice 0 (its easing at this frame time, its restart) and the film's k in slice 1 (the boost) */
        uint64_t dof_t = 0;
        bool dof_restart = false;
        /* #21 D2 (THIET-KE-PCTAB-1217.md 3.3): the camera's planes - read for a block with the depth of field (its ZA,
         * ZB below) and, while the row is CINEMATICS ONLY, for every block: the cinematic test (wd_cine.h) takes one
         * read an insert. A block's plan is the worker's (wd_now at the build, up to 2 blocks ahead), so while the test
         * says no the blocks have no depth of field and the planes are read here for the test alone. Any other row, or
         * the depth of field not made, starts the test over (off) */
        const int dof_row = g_f4.dof_ok ? __atomic_load_n(&g_wd_row, __ATOMIC_ACQUIRE) : 0;
        /* lensview (#17, THIET-KE-LENSVIEW-1218.md 5.2): The lens's own view at CINEMATICS ONLY asks for the same test
         * (the depth of field made or not); the menu's worker reads its state (g_wf_cine_now) */
        int lview = 0;
#ifdef WF_CAP_LENS
        if ((g_wf_caps & WF_CAP_LENS) != 0u)
            lview = __atomic_load_n(&g_wf_live_lview, __ATOMIC_ACQUIRE);
#endif
        const bool cine_asked = dof_row == 1 || lview == 1;
        float za = 0.0f, zb = 0.0f, zn = 0.0f;
        const bool planes = ((s->dof != 0u && g_f4.dofp_map) || cine_asked) && f4_planes_now(&za, &zb, &zn);
        {
            wd_cine cine = g_wd_cine; /* this thread alone writes it */
            wd_cine_insert(cine, cine_asked, planes, __atomic_load_n(&g_wd_zfix, __ATOMIC_ACQUIRE) != 0, zn);
            __atomic_store_n(&g_wd_cine.run, cine.run, __ATOMIC_RELAXED);
            __atomic_store_n(&g_wd_cine.on, cine.on, __ATOMIC_RELEASE);
#ifdef WF_CAP_LENS
            __atomic_store_n(&g_wf_cine_now, cine.on != 0 ? 1 : 0, __ATOMIC_RELEASE);
#endif
        }
        if (s->dof != 0u && g_f4.dofp_map)
        {
            uint8_t *const sl = (uint8_t *)g_f4.dofp_map + (size_t)(s - g_f4_slots) * WD_NSLICE * WD_SLICE;
            wd_split_ubo(u, (s->dof & WD_RC1) ? sl + (size_t)WD_SLICE_RC1 * WD_SLICE : nullptr, u);
            dof_t = tsc();
            const float fr = wd_frate(g_wd_last_tsc ? (double)TSC_NS(g_wd_last_tsc, dof_t) * 1e-9 : 0.0, &dof_restart);
            uint32_t c1;
            memcpy(&c1, sl + offsetof(wd_k, c) + 4, 4);
            c1 = (c1 & ~WD_F_RESTART) | (dof_restart ? WD_F_RESTART : 0u);
            /* B7: THE CHARACTER's distance, metres (0: none - the focus pass is AUTO for this block) */
            const float subj = __atomic_load_n(&g_wd_focus, __ATOMIC_ACQUIRE) == -1 ? f4_subject_now() : 0.0f;
            memcpy(sl + offsetof(wd_k, c) + 4, &c1, 4);
            memcpy(sl + offsetof(wd_k, f) + 4, &fr, 4);
            memcpy(sl + offsetof(wd_k, g) + 8, &subj, 4);
            if (planes) /* the camera's planes (read above) into every pass's slice (its ZA, ZB) */
                for (uint32_t q = 0; q < WD_NDOF; q++)
                {
                    memcpy(sl + (size_t)q * WD_SLICE + offsetof(wd_k, e), &za, 4);
                    memcpy(sl + (size_t)q * WD_SLICE + offsetof(wd_k, e) + 4, &zb, 4);
                }
            if (s->dof_e2 >= 0.0f) /* G6: the circles' scale at the live tan (as built when not live) into every pass */
            {
                const float e2 = wfv_cocs(s->dof_e2, s->dof_ty, ty_live);
                for (uint32_t q = 0; q < WD_NDOF; q++)
                    memcpy(sl + (size_t)q * WD_SLICE + offsetof(wd_k, e) + 8, &e2, 4);
            }
            memcpy(sl + WD_SLICE + offsetof(wd_k, g) + 12, &fkf, 4);
            ps5vk_flush_cpu_cache(sl, WD_NSLICE * WD_SLICE);
            __atomic_store_n(&g_wd_frate, (int)(fr * 10000.0f + 0.5f), __ATOMIC_RELEASE);
        }
        ps5vk_flush_cpu_cache(u, F4_UBO_BYTES);
        const uint32_t total = s->words + rst_n; /* 6.7: the user data put back rides behind the block */
        uint32_t *const p = sceAgcCbNop((void *)c, total);
        const int64_t delta = p ? (int64_t)(c->up - p) : -1;
        uint32_t *const w0 = (uint32_t *)(uintptr_t)g_f4_up0;
        if (!p || (delta != (int64_t)total && delta != (int64_t)total + 1))
        {
            /* not what this code expects of sceAgcCbNop: its NOP stays (harmless), FSR4 is off for the session */
            g_f4c.layout_bad++;
            __atomic_store_n(&g_f4_layout, -1, __ATOMIC_RELEASE);
        }
        else if (mid_split != 0u && p != w0 + g_f4_walk.words)
        {
            /* 6.6: the reserved words are not right behind the walked range, so the tail cannot move down into them:
             * the NOP stays (harmless) and no block goes in this frame (the game's TAA picture, as (a) shows it) */
            __atomic_store_n(&g_f4q_sh.mid_bad, g_f4q_sh.mid_bad + 1u, __ATOMIC_RELEASE);
            __atomic_store_n(&g_f4q_sh.held, g_f4q_sh.held + 1u, __ATOMIC_RELEASE);
            g_f4q_sh_heldrun = true;
        }
        else
        {
            if (mid_split != 0u) /* 6.6: the block behind the second pass, the game's tail behind it */
            {
                f4q_mid_place(w0, g_f4_walk.words, mid_split, s->buf, s->words, rst, rst_n);
                __atomic_store_n(&g_f4q_sh.mid, g_f4q_sh.mid + 1u, __ATOMIC_RELEASE);
            }
            else
                memcpy(p, s->buf, (size_t)s->words * sizeof(uint32_t));
            if (delta == (int64_t)total + 1)
                p[total] = F4_NOP1;
            if (__atomic_load_n(&g_f4_layout, __ATOMIC_ACQUIRE) == 0)
                __atomic_store_n(&g_f4_layout, 1, __ATOMIC_RELEASE);
            if (s->taa) /* FILM-TAA: FSR4's history, jitter log and counts are not this block's */
            {
                g_f4_taa_last_call = call;
                g_f4_taa_since = true;
            }
            else
            {
                g_f4_last_call = call;
                g_f4_taa_since = false;
                if (g_f4_jopen == 2)
                    g_f4_jpend.inserted = 1u;
                g_f4c.resets += reset;
                g_f4c.bridged += bridge;
                g_f4c.words = s->words;
            }
            s->rt_seq = use;
            s->rt_w18 = reset ? 1u : 0u;
            s->rt_build = s->build;
            s->rt_ubo = s->ubo;
            if (g_f4q_sh_heldrun)
            {
                g_f4q_sh_heldrun = false;
                if (reset)
                    __atomic_store_n(&g_f4q_sh.back_resets, g_f4q_sh.back_resets + 1u, __ATOMIC_RELEASE);
            }
            __atomic_store_n(&g_f4c.last_seq, use, __ATOMIC_RELEASE); /* both kinds: the drain waits for it */
            if (s->taa)
            {
                __atomic_store_n(&g_f4c.taa_inserted, g_f4c.taa_inserted + 1u, __ATOMIC_RELEASE);
                if (s->pass)
                    __atomic_store_n(&g_f4c.taa_pass, g_f4c.taa_pass + 1u, __ATOMIC_RELEASE);
            }
            else
                __atomic_store_n(&g_f4c.inserted, g_f4c.inserted + 1u, __ATOMIC_RELEASE);
            if (s->rcas)
                __atomic_store_n(&g_f4c.rcas_blocks, g_f4c.rcas_blocks + 1u, __ATOMIC_RELEASE);
            if (s->rcas && (gw & ~(WL_WORD_ON | WL_WORD_HALF)) != 0u) /* as before the lens's bits */
                __atomic_store_n(&g_f4c.color_blocks, g_f4c.color_blocks + 1u, __ATOMIC_RELEASE);
            if (s->rcas && fw != 0u)
                __atomic_store_n(&g_f4c.film_blocks, g_f4c.film_blocks + 1u, __ATOMIC_RELEASE);
            if (s->rcas && (gw & WL_WORD_ON) != 0u)
                __atomic_store_n(&g_f4c.lens_blocks, g_f4c.lens_blocks + 1u, __ATOMIC_RELEASE);
            if (s->rcas && (wx_geo(fx) || wx_vigs(fx) || wx_soft(fx)))
                __atomic_store_n(&g_f4c.fx_blocks, g_f4c.fx_blocks + 1u, __ATOMIC_RELEASE);
            if (s->dof != 0u && dof_t != 0u) /* Step B */
            {
                g_wd_last_tsc = dof_t;
                __atomic_store_n(&g_f4c.dof_blocks, g_f4c.dof_blocks + 1u, __ATOMIC_RELEASE);
                if (dof_restart)
                    __atomic_store_n(&g_f4c.dof_restarts, g_f4c.dof_restarts + 1u, __ATOMIC_RELEASE);
            }
            done = true;
            /* F4f: the TAA's own words were walked above (F4q: on every apply, before the block was taken) */
            /* FILM-TAA 8.8: never under a TAA-film block - the TAA's output IS the picture */
            const bool skip = !s->taa && __atomic_load_n(&g_f4_skiptaa, __ATOMIC_ACQUIRE) != 0;
            if (skip)
            {
                /* SKIP (F4_FLAG_SKIP_TAA). Reached only here: our block is in the stream, right behind these words
                 * (the memcpy above), so this frame's picture is the chain's whether the TAA runs or not; on every
                 * way out before this point nothing is patched and the TAA runs as recorded. Nothing can run these
                 * words yet: they are in the buffer this thread is still recording into (`here`: g_f4_up0 and `up`
                 * lie in the buffer whose head we hold, and the upscaler's words landed between them) - the same
                 * ground the block's own insertion stands on. Only when the whole range passed the list (F4W_OK:
                 * every packet known, no call into other words, no wait, no CPU-visible write, no draw, 1..16
                 * dispatches of the known lengths; F4h: a DMA_DATA stays as it is, and a WAIT_REG_MEM only when a
                 * kept packet before it in this range writes a value that satisfies it - fsr4_f4_pm4.h; each frame
                 * is judged on its own words). The patch is ONE word a packet: the header becomes a type-3 NOP
                 * with the same count, so the packet keeps its length and its body is skipped as a NOP's payload;
                 * every other packet (state, events, releases) stays as the game wrote it. Memory writes only.
                 * F4q: the plain shape only - in the game's Focus the third pass would be NOPed with the rest, and its
                 * image never written (the 06/12 second fault); an odd range is left as the game recorded it */
                if (g_f4_walk.verdict == F4W_OK && shape_ok)
                {
                    uint32_t *const w0 = (uint32_t *)(uintptr_t)g_f4_up0;
                    for (uint32_t d = 0; d < g_f4_walk.ndisp; d++)
                        w0[g_f4_walk.disp_at[d]] = (g_f4_walk.disp_h[d] & 0x3fff0000u) | 0xc0001000u;
                    __atomic_store_n(&g_f4c.skip_disp, g_f4c.skip_disp + g_f4_walk.ndisp, __ATOMIC_RELEASE);
                    __atomic_store_n(&g_f4c.skip_frames, g_f4c.skip_frames + 1u, __ATOMIC_RELEASE);
                    if (!g_f4_skip_ok.set) /* F4h: what the first patched frame stood on, for the log */
                    {
                        g_f4_skip_ok.nwait = g_f4_walk.nwait;
                        g_f4_skip_ok.ndisp = g_f4_walk.ndisp;
                        g_f4_skip_ok.words = g_f4_walk.words;
                        g_f4_skip_ok.call = call;
                        for (uint32_t k = 0; k < F4_TAA_MAX_WAIT; k++)
                            g_f4_skip_ok.wait[k] = g_f4_walk.wait[k];
                        __atomic_store_n(&g_f4_skip_ok.set, 1u, __ATOMIC_RELEASE);
                    }
                }
                else if (g_f4_walk.verdict != F4W_OK)
                {
                    __atomic_store_n(&g_f4c.skip_refused, g_f4c.skip_refused + 1u, __ATOMIC_RELEASE);
                    if (!g_f4_skip_why.set)
                    {
                        g_f4_skip_why.verdict = g_f4_walk.verdict;
                        g_f4_skip_why.why_h = g_f4_walk.why_h;
                        g_f4_skip_why.why_at = g_f4_walk.why_at;
                        g_f4_skip_why.words = g_f4_walk.words;
                        g_f4_skip_why.flags = g_f4_walk.flags;
                        g_f4_skip_why.call = call;
                        g_f4_skip_why.nwait = g_f4_walk.nwait;
                        for (uint32_t k = 0; k < 4u && k < F4_TAA_MAX_WAIT; k++)
                        {
                            const f4_taa_wait &q = g_f4_walk.wait[k];
                            g_f4_skip_why.wait[k].at = q.at, g_f4_skip_why.wait[k].ctl = q.ctl;
                            g_f4_skip_why.wait[k].ref = q.ref, g_f4_skip_why.wait[k].mask = q.mask;
                            g_f4_skip_why.wait[k].why = q.why, g_f4_skip_why.wait[k].wr_at = q.wr_at;
                            g_f4_skip_why.wait[k].wr_op = q.wr_op, g_f4_skip_why.wait[k].wr_val = q.wr_val;
                            g_f4_skip_why.wait[k].addr = q.addr;
                        }
                        __atomic_store_n(&g_f4_skip_why.set, 1u, __ATOMIC_RELEASE);
                    }
                }
            }
        }
    }
    if (!done)
        __atomic_store_n(&s->state, F4S_MISSED, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_use, use + 1u, __ATOMIC_RELEASE);
}

/* ================================================================ F4b: where the memory stands
 * The driver turns every failure of vkAllocateMemory into VK_ERROR_OUT_OF_DEVICE_MEMORY (-2): the kernel's own refusal
 * (sceKernelAllocateDirectMemory), a refused mapping, or an address outside what the GPU takes. This tells them apart,
 * from the module's side: what the kernel still has (the largest free block, and the free blocks walking up), a probe
 * allocation of the size that failed (taken and given straight back, never mapped), and what this module's Vulkan
 * allocator holds. One line in the F4 log; `worker` also puts it in the worker's log. */
extern "C" int64_t sceKernelGetDirectMemorySize(void);
extern "C" int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
extern "C" int32_t sceKernelAvailableDirectMemorySize(int64_t start, int64_t end, size_t alignment, int64_t *at, size_t *size)
    __attribute__((weak));
extern "C" int32_t sceKernelReleaseDirectMemory(int64_t start, size_t len) __attribute__((weak));
/* 2026-12-14 (a PS5 Pro, 13.40): with a device-memory pool (lsfg_test.cpp g_drv_pool_bytes: the launch hook's or the
 * flip hook's, a Pro only) every allocation of this module's Vulkan memory is a bump-take from that pool
 * (patch_driver_pool.py), and the kernel keeps only what the game left - 20 MiB on that console. Measured by the
 * kernel, FSR4's reservation and Frame gen were refused there with ~1 GiB of pool unused. The pool's room is its size
 * less the driver's bump pointer (g_ps5_pool_used, made global in build-lsfg.sh's copy of the driver); memory given
 * back is never taken again, so the room only shrinks. False on a base PS5 (no pool): the kernel's, as before. */
extern "C" __attribute__((visibility("hidden"))) uint64_t g_ps5_pool_used;
static bool f4_pool_room(uint64_t *room)
{
    if (!g_drv_pool_bytes)
        return false;
    const uint64_t used = __atomic_load_n(&g_ps5_pool_used, __ATOMIC_RELAXED);
    *room = used < g_drv_pool_bytes ? g_drv_pool_bytes - used : 0;
    return true;
}
/* F4W S0 (THIET-KE-F4W-ONE-GEN.md 0.1): heap.cpp's chunks - a new 64 MiB chunk is the kernel's "E64" */
extern "C" size_t lsfg_heap_room(size_t *tail, int *chunks);
extern "C" int lsfg_heap_stack_ready(void);     /* hotfix 3 (THIET-KE-HOTFIX3-E64.md) */
extern "C" size_t lsfg_heap_spared(int *chunks); /* hotfix 3 */
static void f4_mem_report(const char *when, uint64_t want, bool worker)
{
    const int64_t total = sceKernelGetDirectMemorySize();
    char s[1400]; /* F4W S0: + the module heap (a Pro with a probe line came near 900) */
    int n = snprintf(s, sizeof(s), "memory (%s): direct memory %lld MiB in all", when, (long long)(total >> 20));
    if (sceKernelAvailableDirectMemorySize)
    {
        int64_t at = 0;
        size_t big = 0;
        const int32_t rc = sceKernelAvailableDirectMemorySize(0, total, 0x200000, &at, &big);
        n += snprintf(s + n, sizeof(s) - (size_t)n, "; kernel: largest free block (2 MiB aligned) %.1f MiB at %#llx (rc 0x%08x)",
                      rc == 0 ? (double)big / 1048576.0 : 0.0, (unsigned long long)(rc == 0 ? at : 0), (unsigned)rc);
        /* the free blocks, walking up from 0 (a lower bound if the kernel names the largest block first, not the lowest) */
        uint64_t sum = 0;
        int blocks = 0;
        int64_t from = 0;
        while (blocks < 128 && from < total)
        {
            int64_t a2 = 0;
            size_t z2 = 0;
            if (sceKernelAvailableDirectMemorySize(from, total, 0x4000, &a2, &z2) != 0 || z2 == 0 || a2 < from)
                break;
            sum += z2;
            blocks++;
            from = a2 + (int64_t)z2;
        }
        n += snprintf(s + n, sizeof(s) - (size_t)n, ", %.1f MiB free in %d block(s) walking up", (double)sum / 1048576.0, blocks);
    }
    else
        n += snprintf(s + n, sizeof(s) - (size_t)n, "; kernel: sceKernelAvailableDirectMemorySize did not resolve");
    {
        uint64_t room = 0;
        if (f4_pool_room(&room))
            n += snprintf(s + n, sizeof(s) - (size_t)n,
                          "; device-memory pool (a Pro): %.1f MiB free of %.1f - this module's Vulkan memory comes from "
                          "there, so FSR4 and Frame gen are sized against it, not the kernel's",
                          (double)room / 1048576.0, (double)g_drv_pool_bytes / 1048576.0);
    }
    if (want != 0)
    {
        const size_t len = (size_t)((want + 0x1fffffull) & ~0x1fffffull);
        if (sceKernelReleaseDirectMemory)
        {
            /* the driver's own call: type 0, 2 MiB alignment (driver/ps5vk_direct_memory.c) */
            int64_t phys = -1;
            const int32_t arc = sceKernelAllocateDirectMemory(0, total, len, 0x200000, 0, &phys);
            int32_t rrc = 0;
            if (arc == 0)
                rrc = sceKernelReleaseDirectMemory(phys, len);
            n += snprintf(s + n, sizeof(s) - (size_t)n, "; probe of the %.1f MiB that failed: rc 0x%08x%s", (double)len / 1048576.0,
                          (unsigned)arc,
                          arc == 0 ? " - the kernel HAS it now (given back): the failure was the mapping / the address, or "
                                     "memory came free since"
                                   : " - the kernel refuses it: no direct memory of this size is left");
            if (arc == 0 && rrc != 0)
                n += snprintf(s + n, sizeof(s) - (size_t)n, " (release rc 0x%08x!)", (unsigned)rrc);
        }
        else
            n += snprintf(s + n, sizeof(s) - (size_t)n, "; no probe (sceKernelReleaseDirectMemory did not resolve)");
    }
    {
        VmaBudget bud[VK_MAX_MEMORY_HEAPS] = {};
        vmaGetHeapBudgets(g_f4.va, bud);
        uint64_t blk = 0, used = 0;
        uint32_t nb = 0, na = 0;
        for (uint32_t i = 0; i < VK_MAX_MEMORY_HEAPS; i++)
        {
            blk += bud[i].statistics.blockBytes;
            used += bud[i].statistics.allocationBytes;
            nb += bud[i].statistics.blockCount;
            na += bud[i].statistics.allocationCount;
        }
        n += snprintf(s + n, sizeof(s) - (size_t)n,
                      "; this module's Vulkan memory: %.1f MiB in %u block(s), %.1f MiB of it used by %u allocation(s); of that "
                      "FSR4: reserved %.1f MiB, chain in use %.1f MiB (not counted: the menu's 21.9 MiB and the driver's own "
                      "pool, the 80 MiB compile arena, the module image)",
                      (double)blk / 1048576.0, nb, (double)used / 1048576.0, na, (double)g_f4.pool_bytes / 1048576.0,
                      (double)g_f4.bytes / 1048576.0);
    }
    {
        size_t tail = 0;
        int chunks = 0;
        const size_t room = lsfg_heap_room(&tail, &chunks);
        int own = 0; /* hotfix 3: the compiler stack's block, and the chunks given at a request's own size to keep it */
        const size_t spared = lsfg_heap_spared(&own);
        n += snprintf(s + n, sizeof(s) - (size_t)n,
                      " | module heap %d chunks, largest freed block %.1f MiB, chunk end %.1f MiB, stack block %s, %.1f MiB "
                      "in %d chunk(s) of a request's own size",
                      chunks, (double)room / 1048576.0, (double)tail / 1048576.0,
                      lsfg_heap_stack_ready() ? "ready" : "NOT ready (the next compile takes 64 MiB)", (double)spared / 1048576.0,
                      own);
    }
    F4L("%s\n", s);
    if (worker)
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4 %s\n", s);
}

/* F4n (THIET-KE-F4N-4K-FG.md): Output 4K with Frame gen asked at launch. g_f4n_fg_out: the chains left out of the
 * reservation only because Frame gen holds their memory (not the 400 MiB cap); g_f4n_rest: of the largest such 4K chain,
 * what is not its history + reprojected (those two go into the Frame gen store once MOTION gives it); g_f4n_split_pool:
 * set (the Frame gen pool) once the store is given - a 4K chain then makes those two images there and everything else
 * inside FSR4's block, never outside both (the kernel's free memory stays the game's). Worker thread only. */
static bool g_f4n_fg_out[F4_NVAR] = {};
static uint64_t g_f4n_rest = 0;
static VmaPool g_f4n_split_pool = VK_NULL_HANDLE;

/* ================================================================ the frame worker: Vulkan */
/* F4b: from the block reserved at module start if there is one; else (or if it has no room, which its size rules out)
 * the lazy path of F4: the allocator's own blocks, then a block of its own. F4n: inside_only - never outside the block */
static bool f4_buffer(uint32_t bytes, VkBufferUsageFlags usage, VkBuffer *b, VmaAllocation *a, void **map, const char *what,
                      bool inside_only = false)
{
    VkBufferCreateInfo bci = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bci.size = bytes ? bytes : 16;
    bci.usage = usage;
    VmaAllocationCreateInfo aci = {};
    aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU; /* the driver has one memory type: device-local, host-visible, coherent */
    aci.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo info = {};
    g_f4.last_want = bytes;
    VkResult r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (g_f4.pool)
    {
        aci.pool = g_f4.pool;
        r = vmaCreateBuffer(g_f4.va, &bci, &aci, b, a, &info);
        aci.pool = VK_NULL_HANDLE;
        if (r != VK_SUCCESS)
            F4L("  alloc %-22s %10u bytes: the reserved block gave %d - %s\n", what, bytes, (int)r,
                inside_only ? "not tried outside it (F4n: the kernel's free memory stays the game's)" : "trying outside it");
    }
    if (r != VK_SUCCESS && !inside_only)
    {
        r = vmaCreateBuffer(g_f4.va, &bci, &aci, b, a, &info);
        if (r == VK_ERROR_OUT_OF_DEVICE_MEMORY && bytes >= (1u << 20))
        {
            aci.flags |= VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
            r = vmaCreateBuffer(g_f4.va, &bci, &aci, b, a, &info);
        }
    }
    if (r != VK_SUCCESS || !info.pMappedData)
    {
        F4L("  alloc %-22s %10u bytes: FAILED %d\n", what, bytes, (int)r);
        if (r == VK_SUCCESS)
            vmaDestroyBuffer(g_f4.va, *b, *a);
        *b = VK_NULL_HANDLE;
        *a = VK_NULL_HANDLE;
        return false;
    }
    *map = info.pMappedData;
    if (bytes >= (1u << 20))
        F4L("  alloc %-22s %10u bytes (%.1f MiB) at %p\n", what, bytes, (double)bytes / 1048576.0, info.pMappedData);
    g_f4.bytes += bytes;
    return true;
}
/* F4n: first - a pool tried before the reserved block (the Frame gen pool, once its store is given); inside_only - never
 * outside those two */
static bool f4_image(uint32_t w, uint32_t h, VkFormat fmt, bool storage, bool sampled, VkImage *img, VmaAllocation *a,
                     VkImageView *view, const char *what, VmaPool first = VK_NULL_HANDLE, bool inside_only = false)
{
    VkImageCreateInfo ici = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent = {w, h, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                (storage ? VK_IMAGE_USAGE_STORAGE_BIT : 0) | (sampled ? VK_IMAGE_USAGE_SAMPLED_BIT : 0);
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo aci = {};
    aci.usage = VMA_MEMORY_USAGE_GPU_ONLY;
    bool dedicated = false;
    g_f4.last_want = (uint64_t)w * h * (fmt == VK_FORMAT_R16G16B16A16_SFLOAT ? 8u : 4u);
    VkResult r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
    const char *where = "";
    if (first)
    {
        aci.pool = first;
        r = vmaCreateImage(g_f4.va, &ici, &aci, img, a, nullptr);
        aci.pool = VK_NULL_HANDLE;
        if (r == VK_SUCCESS)
            where = " in the Frame gen pool (F4n)";
        else
            F4L("  alloc %-22s %ux%u: the Frame gen pool gave %d - trying the reserved block\n", what, w, h, (int)r);
    }
    if (r != VK_SUCCESS && g_f4.pool)
    {
        aci.pool = g_f4.pool;
        r = vmaCreateImage(g_f4.va, &ici, &aci, img, a, nullptr);
        aci.pool = VK_NULL_HANDLE;
        if (r != VK_SUCCESS)
            F4L("  alloc %-22s %ux%u: the reserved block gave %d - %s\n", what, w, h, (int)r,
                inside_only ? "not tried outside it (F4n: the kernel's free memory stays the game's)" : "trying outside it");
    }
    if (r != VK_SUCCESS && !inside_only)
    {
        r = vmaCreateImage(g_f4.va, &ici, &aci, img, a, nullptr);
        if (r == VK_ERROR_OUT_OF_DEVICE_MEMORY)
        {
            aci.flags |= VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
            r = vmaCreateImage(g_f4.va, &ici, &aci, img, a, nullptr);
            dedicated = true;
        }
    }
    if (r != VK_SUCCESS)
    {
        F4L("  alloc %-22s %ux%u fmt %d: FAILED %d\n", what, w, h, (int)fmt, (int)r);
        *img = VK_NULL_HANDLE;
        *a = VK_NULL_HANDLE;
        *view = VK_NULL_HANDLE;
        return false;
    }
    VkImageViewCreateInfo vci = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = *img;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = fmt;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    r = vkCreateImageView(g_f4.dev, &vci, nullptr, view);
    if (r != VK_SUCCESS)
    {
        F4L("  view  %-22s: FAILED %d\n", what, (int)r);
        vmaDestroyImage(g_f4.va, *img, *a);
        *img = VK_NULL_HANDLE;
        *a = VK_NULL_HANDLE;
        *view = VK_NULL_HANDLE;
        return false;
    }
    VkMemoryRequirements req = {};
    vkGetImageMemoryRequirements(g_f4.dev, *img, &req);
    if (req.size >= (1u << 20))
    {
        VmaAllocationInfo ai = {};
        vmaGetAllocationInfo(g_f4.va, *a, &ai);
        F4L("  alloc %-22s %ux%u: %llu bytes (%.1f MiB) at offset %#llx%s%s\n", what, w, h, (unsigned long long)req.size,
            (double)req.size / 1048576.0, (unsigned long long)ai.offset, where,
            dedicated ? " (its own memory block, after an out-of-memory in the pool)" : "");
    }
    g_f4.bytes += req.size;
    return true;
}
static bool f4_pipeline(int k, const char *name, const uint32_t *spv, uint32_t words, const f4_bind *b, uint32_t nb)
{
    VkDescriptorSetLayoutBinding lb[12] = {};
    static const VkDescriptorType T[5] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                                          VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                          VK_DESCRIPTOR_TYPE_SAMPLER};
    for (uint32_t i = 0; i < nb && i < 12; i++)
    {
        lb[i].binding = b[i].n;
        lb[i].descriptorType = T[b[i].kind];
        lb[i].descriptorCount = 1;
        lb[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    /* F8.4: not beside the game's own reset (upscale_live.inc ul_compile_gate). fx-crash 12-18: the gate comes before
     * the layouts and the module too, and all of them are made inside the compile arena's scope with the pipeline, so
     * nothing of a kernel comes from the game's own small-block heap while its reset runs (heap.cpp: that heap is nearly
     * full and the driver does not check; fx's exp module is 40 KB where it was 20) */
    if (const uint64_t gate_ms = ul_compile_gate(name))
        F4L("  compile %-10s waited %llu ms for the game's reset to close (F8.4)\n", name,
            (unsigned long long)gate_ms);
    VkDescriptorSetLayoutCreateInfo lci = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = nb;
    lci.pBindings = lb;
    lsfg_heap_scope(1); /* the driver's small blocks from the compile arena (heap.cpp), not the game's heap */
    VkResult r = vkCreateDescriptorSetLayout(g_f4.dev, &lci, nullptr, &g_f4.dsl[k]);
    if (r == VK_SUCCESS)
    {
        VkPipelineLayoutCreateInfo pci = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pci.setLayoutCount = 1;
        pci.pSetLayouts = &g_f4.dsl[k];
        r = vkCreatePipelineLayout(g_f4.dev, &pci, nullptr, &g_f4.pl[k]);
    }
    if (r == VK_SUCCESS)
    {
        VkShaderModuleCreateInfo smi = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        smi.codeSize = (size_t)words * 4u;
        smi.pCode = spv;
        r = vkCreateShaderModule(g_f4.dev, &smi, nullptr, &g_f4.sm[k]);
    }
    if (r != VK_SUCCESS)
    {
        lsfg_heap_scope(-1);
        F4L("  %s: layout/module FAILED %d\n", name, (int)r);
        return false;
    }
    F4L("  compile %-10s (%6u bytes SPIR-V) ...\n", name, words * 4u); /* a crash in the compiler names its kernel */
    VkComputePipelineCreateInfo ci = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    ci.stage.module = g_f4.sm[k];
    ci.stage.pName = "main";
    ci.layout = g_f4.pl[k];
    const uint64_t t0 = tsc();
    r = vkCreateComputePipelines(g_f4.dev, VK_NULL_HANDLE, 1, &ci, nullptr, &g_f4.pipe[k]);
    lsfg_heap_scope(-1);
    const uint64_t t1 = tsc();
    size_t a_size = 0, a_used = 0, a_live = 0, a_peak = 0, a_miss_max = 0;
    unsigned long long a_allocs = 0, a_full = 0, a_miss_bytes = 0;
    lsfg_heap_arena_stats(&a_size, &a_used, &a_live, &a_peak, &a_allocs, &a_full);
    lsfg_heap_arena_misses(&a_miss_bytes, &a_miss_max);
    size_t m_peak = 0, m_asked = 0, m_ext = 0, m_ext_peak = 0, m_free = 0;
    int m_taken = 0;
    unsigned long long m_bad = 0;
    lsfg_heap_arena_more(&m_peak, &m_asked, &m_ext, &m_ext_peak, &m_taken, &m_free, &m_bad);
    /* 2026-12-17 (TLSF arena): this compile's own high (in use, headers included) and the bytes it asked for at most,
     * the session's high water, the extensions; "requests without room" (the game's heap) keeps its words */
    F4L("  compile %-10s -> %d in %llu ms | arena this compile %zu KiB (asked %zu), high water %zu/%zu KiB, held %zu "
        "KiB, extensions %zu KiB (at most %zu, %d taken), %llu requests without room so far (%llu KiB)\n",
        name, (int)r, (unsigned long long)(TSC_NS(t0, t1) / 1000000ull), m_peak >> 10, m_asked >> 10, a_used >> 10,
        a_size >> 10, a_live >> 10, m_ext >> 10, m_ext_peak >> 10, m_taken, a_full, a_miss_bytes >> 10);
    if (r != VK_SUCCESS)
        g_f4.pipe[k] = VK_NULL_HANDLE;
    return r == VK_SUCCESS;
}
static void f4_pipeline_destroy(int k)
{
    if (g_f4.pipe[k])
        vkDestroyPipeline(g_f4.dev, g_f4.pipe[k], nullptr);
    if (g_f4.sm[k])
        vkDestroyShaderModule(g_f4.dev, g_f4.sm[k], nullptr);
    if (g_f4.pl[k])
        vkDestroyPipelineLayout(g_f4.dev, g_f4.pl[k], nullptr);
    if (g_f4.dsl[k])
        vkDestroyDescriptorSetLayout(g_f4.dev, g_f4.dsl[k], nullptr);
    g_f4.pipe[k] = VK_NULL_HANDLE;
    g_f4.sm[k] = VK_NULL_HANDLE;
    g_f4.pl[k] = VK_NULL_HANDLE;
    g_f4.dsl[k] = VK_NULL_HANDLE;
}
/* a set of pipeline k: each binding's resource by its role (block: whose UBO) */
static VkDescriptorSet f4_set(int k, const f4_bind *b, uint32_t nb, uint32_t block)
{
    VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = g_f4.dpool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &g_f4.dsl[k];
    VkDescriptorSet set = VK_NULL_HANDLE;
    if (vkAllocateDescriptorSets(g_f4.dev, &ai, &set) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    VkWriteDescriptorSet w[12] = {};
    VkDescriptorBufferInfo bi[12] = {};
    VkDescriptorImageInfo ii[12] = {};
    const f4_variant &V = f4_V(g_f4.var);
    for (uint32_t i = 0; i < nb && i < 12; i++)
    {
        w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        w[i].dstSet = set;
        w[i].dstBinding = b[i].n;
        w[i].descriptorCount = 1;
        const uint32_t role = b[i].role;
        if (b[i].kind == F4K_SSBO || b[i].kind == F4K_UBO)
        {
            w[i].descriptorType =
                b[i].kind == F4K_UBO ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            if (role == F4R_SCRATCH)
                bi[i] = {g_f4.scratch, 0, V.scratch};
            else if (role == F4R_UBO)
                bi[i] = {g_f4.ubo[block], 0, F4_UBO_BYTES};
            else if (role == F4R_FILM && g_f4.film != VK_NULL_HANDLE)
                bi[i] = {g_f4.film, 0, g_f4.film_ok ? WF_FILM_ROOM : 16u};
            else if (role == F4R_GRAIN && g_f4.grain != VK_NULL_HANDLE)
                bi[i] = {g_f4.grain, 0, g_f4.grain_a && g_f4.grain_map && g_f4.grain_ok ? WF_GTILE * WF_GTILE * 8u : 16u};
            else if (role == F4R_HAL && g_f4_set_half && g_f4.dofh != VK_NULL_HANDLE)
                bi[i] = {g_f4.dofh, 0, (VkDeviceSize)g_f4.dofh_words * 4u};
            else if (role == F4R_HAL && g_f4.hal != VK_NULL_HANDLE)
                bi[i] = {g_f4.hal, 0, g_f4.hal_room ? (VkDeviceSize)(wf_hbytes_max() + WF_FE_BYTES) : 16u};
            else if (role == F4R_DOFK && g_f4.dofp != VK_NULL_HANDLE && g_f4_set_pass < WD_NDOF)
                bi[i] = {g_f4.dofp, (VkDeviceSize)(block * WD_NSLICE + g_f4_set_pass) * WD_SLICE, sizeof(wd_k)};
            else if (role == F4R_UBO2 && g_f4.dofp != VK_NULL_HANDLE)
                bi[i] = {g_f4.dofp, (VkDeviceSize)(block * WD_NSLICE + WD_SLICE_RC1) * WD_SLICE, F4_UBO_BYTES};
            else if (role == F4R_DOFS && g_f4.dofs != VK_NULL_HANDLE)
                bi[i] = {g_f4.dofs, 0, 64u};
            else if (role == F4R_LENS && g_f4.lens != VK_NULL_HANDLE)
                bi[i] = {g_f4.lens, 0, g_f4.lens_ok ? 2u * WL_HALF_BYTES : 16u};
            else if (role == F4R_DOFM && g_f4.dofm != VK_NULL_HANDLE)
                bi[i] = {g_f4.dofm, 0, g_f4.dofm_ok ? WM_BYTES : 16u};
            else if (role == F4R_HALP && g_f4.halp != VK_NULL_HANDLE && g_f4_set_pass < WF_HMAXPASS)
                bi[i] = {g_f4.halp, (VkDeviceSize)(block * WF_HMAXPASS + g_f4_set_pass) * WF_HPSTRIDE, sizeof(wf_hpass)};
            else if (role >= F4R_W && role < F4R_W + F4_NW && g_f4.wbuf[role - F4R_W] != VK_NULL_HANDLE)
                bi[i] = {g_f4.wbuf[role - F4R_W], 0, f4_w_tab[role - F4R_W].bytes};
            else
                return VK_NULL_HANDLE;
            w[i].pBufferInfo = &bi[i];
        }
        else if (b[i].kind == F4K_SAMP)
        {
            w[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
            ii[i] = {g_f4.samp, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
            w[i].pImageInfo = &ii[i];
        }
        else
        {
            VkImageView v = VK_NULL_HANDLE;
            switch (role)
            {
            case F4R_HIST: v = g_f4.vview[0]; break;
            case F4R_REPROJ: v = g_f4.vview[1]; break;
            case F4R_RECUR: v = g_f4.vview[2]; break;
            case F4R_VEL: v = g_f4.dview[0]; break;
            case F4R_DEPTH: v = g_f4.dview[1]; break;
            case F4R_COLOR: v = g_f4.dview[2]; break;
            case F4R_OUT: v = g_f4.dview[3]; break;
            case F4R_EXP: v = g_f4.xview; break;
            default: break;
            }
            if (v == VK_NULL_HANDLE)
                return VK_NULL_HANDLE;
            const bool st = b[i].kind == F4K_SIMG;
            w[i].descriptorType = st ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
            ii[i] = {VK_NULL_HANDLE, v, st ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            w[i].pImageInfo = &ii[i];
        }
    }
    vkUpdateDescriptorSets(g_f4.dev, nb, w, 0, nullptr);
    return set;
}

/* Step B: the depth of field is made this session - its menu rows are in (WF_CAP_DOF in WF_CAPS, wf_menu.h) or the
 * test file /data/viceFx/ps5-fg-dof-test was there when FSR4 was first picked. Without it nothing of it is made: no compile,
 * no buffer, no set, the blocks as before */
static bool f4_dof_wanted(void)
{
    static int w = -1;
    if (w < 0)
    {
        struct stat st;
        bool caps = false;
#ifdef WF_CAP_DOF
        caps = (g_wf_caps & WF_CAP_DOF) != 0u;
#endif
        w = caps || stat(WD_FLAG_TEST, &st) == 0 ? 1 : 0;
    }
    return w == 1;
}
/* the sets of one chain: up to 12 shared + 3 per block (pre, head / post, the exposure) = 36 */
static VkResult f4_dpool_make(void)
{
    /* WindyFilm 5b: + F4_RING x WF_HMAXPASS halation sets (a UBO slice, the levels, the output image each) and the
     * RCAS sets' binding 6 */
    /* lens Step A: + the RCAS sets' binding 7 (the second F4_RING) */
    /* Step B, only when the depth of field is wanted: a block's six DOF sets + the first RCAS pass's set (7 sets: 20
     * storage buffers, 7 uniform buffers, 5 storage images, 9 sampled images) */
    /* FILM-TAA: + f4_pass.comp's one set a chain (2 storage images, 1 sampled image) */
    /* dofhalf: + Half's six DOF sets a block (14 storage buffers, 6 uniform buffers, 4 storage images, 7 sampled images),
     * room only: none is made before Half is first used */
    /* dofmap 1: + the gather's bokeh map in Quarter's and Half's sets (2 storage buffers) */
    const uint32_t dx = f4_dof_wanted() ? F4_RING : 0u;
    VkDescriptorPoolSize ps[5] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 128 + 8 + F4_RING * WF_HMAXPASS + 2 * F4_RING + 36 * dx},
                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 48 + F4_RING * WF_HMAXPASS + 13 * dx},
                                  {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 96 + F4_RING * WF_HMAXPASS + 9 * dx + 2 * F4_RING + 2},
                                  {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 128 + F4_RING * WF_HMAXPASS + 16 * dx + 2 * F4_RING + 1},
                                  {VK_DESCRIPTOR_TYPE_SAMPLER, 16}};
    VkDescriptorPoolCreateInfo dci = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dci.maxSets = 80 + F4_RING * WF_HMAXPASS + 13 * dx + 1; /* WindyFilm 5a: + 8 grain sets (one a block); 5b: + the halation's */
    dci.poolSizeCount = 5;
    dci.pPoolSizes = ps;
    g_f4.dpool = VK_NULL_HANDLE;
    return vkCreateDescriptorPool(g_f4.dev, &dci, nullptr, &g_f4.dpool);
}
/* once a session, when FSR4 is first picked: what the chains share. One step a tick (a compile each) */
/* f4_exp.comp: the game's colour, the exposure state, the block's UBO as a storage buffer (it writes the reset word) */
static const f4_bind k_f4_exp_b[6] = {{0, F4K_TEX, F4R_COLOR}, {1, F4K_SIMG, 0}, {2, F4K_SSBO, F4R_UBO},
                                      {3, F4K_SSBO, F4R_METER},  /* 3: WindyFilm PROMPT-5, the k meter */
                                      {4, F4K_TEX, F4R_HIST},    /* 4, 5: the flicker diagnostic (read only) */
                                      {5, F4K_SIMG, F4R_OUT}};
/* f4_rcas.comp (F4l): the chain's history (this frame's model colour, read only), the exposure state, the game's TAA
 * output (rgb replaced, alpha kept), the block's UBO; WindyFilm: the film tables; lens Step A: the lens's curves */
static const f4_bind k_f4_rcas_b[8] = {{0, F4K_TEX, F4R_HIST}, {1, F4K_TEX, F4R_EXP}, {2, F4K_SIMG, F4R_OUT},
                                       {3, F4K_UBO, F4R_UBO}, {4, F4K_SSBO, F4R_FILM}, {5, F4K_SSBO, F4R_GRAIN},
                                       {6, F4K_SSBO, F4R_HAL}, {7, F4K_SSBO, F4R_LENS}};
#define F4_RCAS_NB ((uint32_t)(sizeof(k_f4_rcas_b) / sizeof(k_f4_rcas_b[0])))
/* f4_hal.comp (WindyFilm 5b): the pass's UBO slice, the levels, the game's TAA output (FSR4's post wrote it) */
static const f4_bind k_f4_hal_b[4] = {{0, F4K_UBO, F4R_HALP}, {1, F4K_SSBO, F4R_HAL}, {2, F4K_SIMG, F4R_OUT},
                                      {3, F4K_TEX, F4R_EXP}}; /* 3: the exposure state, for wf_k (Fable 12-16) */
/* f4_grain.comp (WindyFilm 5a): the block's UBO (the grain word, the frame, the template's constants), the template */
static const f4_bind k_f4_grain_b[2] = {{0, F4K_UBO, F4R_UBO}, {1, F4K_SSBO, F4R_GRAIN}};
/* f4_hist.comp (2b): the chain's history (read-write, in place), the exposure state (texel 0 now, texel 6 before) */
static const f4_bind k_f4_hist_b[2] = {{0, F4K_SIMG, F4R_HIST}, {1, F4K_TEX, F4R_EXP}};
/* f4_pass.comp (FILM-TAA): the game's TAA output (read), the exposure state, the chain's history as the copy (written) */
static const f4_bind k_f4_pass_b[3] = {{0, F4K_SIMG, F4R_OUT}, {1, F4K_TEX, F4R_EXP}, {2, F4K_SIMG, F4R_HIST}};
/* Step B, the depth of field (wd_dof.glsl): each dispatch's slice of constants, the levels' buffer as scratch; the
 * first RCAS pass: RCAS's set with the block's UBO copy (slice 6) at binding 3 */
static const f4_bind k_f4_dofa_b[7] = {{0, F4K_UBO, F4R_DOFK}, {1, F4K_SSBO, F4R_HAL}, {2, F4K_SIMG, F4R_OUT},
                                       {3, F4K_TEX, F4R_DEPTH}, {4, F4K_TEX, F4R_EXP}, {5, F4K_SSBO, F4R_DOFS},
                                       {6, F4K_SSBO, F4R_LENS}};
static const f4_bind k_f4_dofp_b[2] = {{0, F4K_UBO, F4R_DOFK}, {1, F4K_SSBO, F4R_HAL}};
/* dofmap: the gather's set is the spread's + the bokeh maps at binding 7 (g_f4.dofm; read only under WD_F_MAP) */
static const f4_bind k_f4_dofg_b[3] = {{0, F4K_UBO, F4R_DOFK}, {1, F4K_SSBO, F4R_HAL}, {7, F4K_SSBO, F4R_DOFM}};
static const f4_bind k_f4_dofz_b[6] = {{0, F4K_UBO, F4R_DOFK}, {1, F4K_SSBO, F4R_HAL}, {2, F4K_SIMG, F4R_OUT},
                                       {3, F4K_TEX, F4R_DEPTH}, {4, F4K_SSBO, F4R_DOFS}, {5, F4K_SSBO, F4R_LENS}};
static const f4_bind k_f4_rcas1_b[8] = {{0, F4K_TEX, F4R_HIST}, {1, F4K_TEX, F4R_EXP}, {2, F4K_SIMG, F4R_OUT},
                                        {3, F4K_UBO, F4R_UBO2}, {4, F4K_SSBO, F4R_FILM}, {5, F4K_SSBO, F4R_GRAIN},
                                        {6, F4K_SSBO, F4R_HAL}, {7, F4K_SSBO, F4R_LENS}};
static_assert(sizeof(k_f4_rcas1_b) == sizeof(k_f4_rcas_b), "the first pass's set is RCAS's with another UBO");
/* a DOF dispatch's pipeline (D0-D2 the same kernel by its mode) and bindings */
static int f4_dof_pipe(uint32_t q) { return q < 3u ? F4_PIPE_DOFA : q == 3u ? F4_PIPE_DOFP : q == 4u ? F4_PIPE_DOFG : F4_PIPE_DOFZ; }
static const f4_bind *f4_dof_binds(int pk, uint32_t *nb)
{
    *nb = pk == F4_PIPE_DOFA ? 7u : pk == F4_PIPE_DOFZ ? 6u : pk == F4_PIPE_DOFG ? 3u : 2u;
    return pk == F4_PIPE_DOFA ? k_f4_dofa_b : pk == F4_PIPE_DOFZ ? k_f4_dofz_b : pk == F4_PIPE_DOFG ? k_f4_dofg_b
                                                                                                    : k_f4_dofp_b;
}
/* Step B (the base step, after the lens's room, before rcas): the slices, the focus state, the four kernels - from
 * FSR4's reservation only; any of them missing: no depth of field this session, FSR4 runs */
static void f4_dof_make(void)
{
    const char *why = nullptr;
    bool ok = g_f4.hal_room;
    if (!ok)
        why = "no room for its scratch (the levels' 6.6 MiB)";
    if (ok && !f4_buffer(F4_RING * WD_NSLICE * WD_SLICE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                         &g_f4.dofp, &g_f4.dofp_a, &g_f4.dofp_map, "dof: slices", true))
        ok = false, why = "no room for the slices", g_f4.dofp = VK_NULL_HANDLE;
    if (ok && !f4_buffer(64u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.dofs, &g_f4.dofs_a, &g_f4.dofs_map,
                         "dof: focus state", true))
        ok = false, why = "no room for the focus state", g_f4.dofs = VK_NULL_HANDLE;
    if (ok)
    {
        memset(g_f4.dofp_map, 0, F4_RING * WD_NSLICE * WD_SLICE);
        ps5vk_flush_cpu_cache(g_f4.dofp_map, F4_RING * WD_NSLICE * WD_SLICE);
        memset(g_f4.dofs_map, 0, 64u);
        ps5vk_flush_cpu_cache(g_f4.dofs_map, 64u);
        /* dofmap 2 (FABLE-DOFMAP-DESIGN.md 2.4): the bokeh maps' room, before the sets are made (D4's binding 7); refused:
         * a 16-byte stand-in and round bokeh this session, the depth of field runs */
        g_f4.dofm_ok = f4_buffer(WM_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.dofm, &g_f4.dofm_a, &g_f4.dofm_map,
                                 "bokeh: 2 x maps", true);
        if (g_f4.dofm_ok)
        {
            memset(g_f4.dofm_map, 0, WM_BYTES);
            ps5vk_flush_cpu_cache(g_f4.dofm_map, WM_BYTES);
        }
        else
            (void)f4_buffer(16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.dofm, &g_f4.dofm_a, &g_f4.dofm_map, "bokeh: none");
        F4L("  bokeh map: the room %s\n", g_f4.dofm_ok ? "128 KiB (two halves)"
                                                    : "FAILED (FSR4's reservation is full) - round bokeh this session");
    }
    F4L("  dof: the slices %u KiB, the focus state 64 bytes; the levels' room %s\n", F4_RING * WD_NSLICE * WD_SLICE / 1024u,
        g_f4.hal_room ? (g_f4.film_ok ? "6.6 MiB (shared with the halation)" : "6.6 MiB (for the depth of field; no film this session)")
                      : "NOT there");
    static const struct
    {
        int pipe;
        const char *name;
        const uint32_t *spv;
        uint32_t words;
    } ks[4] = {{F4_PIPE_DOFA, "dofa", f4_spv_dofa, (uint32_t)(sizeof(f4_spv_dofa) / 4u)},
               {F4_PIPE_DOFP, "dofp", f4_spv_dofp, (uint32_t)(sizeof(f4_spv_dofp) / 4u)},
               {F4_PIPE_DOFG, "dofg", f4_spv_dofg, (uint32_t)(sizeof(f4_spv_dofg) / 4u)},
               {F4_PIPE_DOFZ, "dofz", f4_spv_dofz, (uint32_t)(sizeof(f4_spv_dofz) / 4u)}};
    for (int k = 0; k < 4 && ok; k++)
    {
        uint32_t nb = 0;
        const f4_bind *b = f4_dof_binds(ks[k].pipe, &nb);
        if (!f4_pipeline(ks[k].pipe, ks[k].name, ks[k].spv, ks[k].words, b, nb))
        {
            ok = false, why = "a kernel did not compile";
            F4L("dof: kernel %s did not compile - no depth of field this session\n", ks[k].name);
        }
    }
    g_f4.dof_ok = ok;
    __atomic_store_n(&g_wd_live_ok, ok ? 1 : 0, __ATOMIC_RELEASE);
    F4L("  dof: %s%s\n", ok ? "ready" : "off: ", ok ? "" : why);
}
static void f4_base_step(void)
{
    bool ok = true;
    if (g_f4.base_step == 0)
    {
        F4L("F4 (FSR4 fork): FSR4 picked for the first time - the shared part (frame generation: see F4i / F4s below); "
            "student weights: %s; teacher: %s\n", F4_WEIGHTS, F4_TEACHER);
        f4_mem_report("FSR4 first picked", 0, false);
        VkCommandPoolCreateInfo pci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pci.queueFamilyIndex = g_f4.qf;
        VkResult r = vkCreateCommandPool(g_f4.dev, &pci, nullptr, &g_f4.cpool);
        if (r == VK_SUCCESS)
        {
            VkCommandBufferAllocateInfo ai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
            ai.commandPool = g_f4.cpool;
            ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            ai.commandBufferCount = F4_RING;
            r = vkAllocateCommandBuffers(g_f4.dev, &ai, g_f4.cmd);
        }
        if (r == VK_SUCCESS)
            r = f4_dpool_make();
        if (r == VK_SUCCESS)
        {
            VkSamplerCreateInfo sci = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
            sci.magFilter = sci.minFilter = VK_FILTER_LINEAR;
            sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            sci.maxLod = 0.0f;
            r = vkCreateSampler(g_f4.dev, &sci, nullptr, &g_f4.samp);
        }
        ok = r == VK_SUCCESS;
        static const VkFormat df[4] = {VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT,
                                       VK_FORMAT_R16G16B16A16_SFLOAT};
        static const char *const dn[4] = {"view: motion", "view: depth", "view: colour", "view: TAA output"};
        for (int i = 0; i < 4 && ok; i++)
            ok = f4_image(8, 8, df[i], i == 3, i != 3, &g_f4.dimg[i], &g_f4.dimg_a[i], &g_f4.dview[i], dn[i]);
        ok = ok && f4_image(16, 1, VK_FORMAT_R32_SFLOAT, true, true, &g_f4.ximg, &g_f4.ximg_a, &g_f4.xview,
                            "exposure: state");
        /* WindyFilm PROMPT-5: the k meter's room (64 KiB, FSR4's reservation only); none: no meter this session, the
         * exposure's binding 3 takes the block's UBO and is never written */
        if (ok && !f4_buffer(F4_FLK_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.meter, &g_f4.meter_a,
                             &g_f4.meter_map, "WindyFilm k meter", true))
            g_f4.meter = VK_NULL_HANDLE, g_f4.meter_map = nullptr;
        F4L("  command pool, %u command buffers, descriptor pool, sampler, 4 raw views, exposure state: %s (%d)\n",
            F4_RING, ok ? "ok" : "FAILED", (int)r);
    }
    else if (g_f4.base_step == 1)
        ok = f4_pipeline(F4_PIPE_EXP, "exp", f4_spv_exp, (uint32_t)(sizeof(f4_spv_exp) / 4u), k_f4_exp_b, 6);
    else if (g_f4.base_step == 2)
    {
        /* WindyFilm: the two tables' room for RCAS's binding 4 (562 KiB), only when the tables are on this console
         * (/data/viceFx/ps5-fg-film/films.json at FSR4's first pick: memory is short beside Frame gen); else 16 bytes and no
         * film this session */
        struct stat fst;
        const bool have_films = stat(WF_DIR "/films.json", &fst) == 0;
        g_f4.film_ok = have_films && f4_buffer(WF_FILM_ROOM, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.film,
                                               &g_f4.film_a, &g_f4.film_map, "film: 2 tables");
        if (!g_f4.film_ok)
            (void)f4_buffer(16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.film, &g_f4.film_a, &g_f4.film_map, "film: none");
        else if (g_f4.film_map)
        {
            /* WindyFilm 5d: Even grain's three tables behind the two film tables, once (they never change) */
            uint32_t ev[3 * WF_EVEN_N];
            wf_even_pack(ev);
            memcpy((uint8_t *)g_f4.film_map + WF_EVEN_AT, ev, sizeof ev);
            ps5vk_flush_cpu_cache((uint8_t *)g_f4.film_map + WF_EVEN_AT, sizeof ev);
        }
        F4L("  WindyFilm: the film tables' room %s\n", g_f4.film_ok ? "562 KiB (two tables)"
                                                   : have_films ? "FAILED - no film this session"
                                                                : "not made: no " WF_DIR "/films.json - no film this session");
        /* WindyFilm 5a: the grain template's room (2 MiB) and kernel, with the film's room only - from FSR4's
         * reservation only (its 16 MiB margin), never the kernel's free memory: that stays the game's */
        const bool groom = g_f4.film_ok && f4_buffer(WF_GTILE * WF_GTILE * 8u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                                     &g_f4.grain, &g_f4.grain_a, &g_f4.grain_map, "grain: template",
                                                     true);
        if (!groom)
            (void)f4_buffer(16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.grain, &g_f4.grain_a, &g_f4.grain_map,
                            "grain: none");
        g_f4.grain_ok = groom && f4_pipeline(F4_PIPE_GRAIN, "grain", f4_spv_grain, (uint32_t)(sizeof(f4_spv_grain) / 4u),
                                             k_f4_grain_b, 2);
        F4L("  WindyFilm: the grain template %s\n", g_f4.grain_ok ? "2 MiB, its kernel compiled"
                                                 : !g_f4.film_ok ? "not made (no film this session)"
                                                 : groom         ? "kernel FAILED - no grain this session"
                                                                 : "room FAILED - no grain this session");
        /* WindyFilm 5b: halation and bloom - the levels' room for a 4K output (6.6 MiB) and the passes' UBO slices,
         * with the film's room only, from FSR4's reservation only (as the grain's) */
        /* Step B: the levels' room also without a film when the depth of field is wanted (its scratch, 5.96 MiB of it
         * at 4K); g_f4.hal_ok keeps its meaning (the room + the halation's kernel, with a film) */
        g_f4.hal_room = (g_f4.film_ok || f4_dof_wanted()) &&
                        f4_buffer(wf_hbytes_max() + WF_FE_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.hal,
                                  &g_f4.hal_a, &g_f4.hal_map, "halation: levels + fx3's grid", true);
        if (!g_f4.hal_room)
            g_f4.hal = VK_NULL_HANDLE;
        const bool hroom = g_f4.film_ok && g_f4.hal_room &&
                           f4_buffer(F4_RING * WF_HMAXPASS * WF_HPSTRIDE,
                                     VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.halp,
                                     &g_f4.halp_a, &g_f4.halp_map, "halation: passes", true);
        if (!hroom)
        {
            if (g_f4.hal == VK_NULL_HANDLE)
                (void)f4_buffer(16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.hal, &g_f4.hal_a, &g_f4.hal_map,
                                "halation: none");
        }
        else
        {
            memset(g_f4.halp_map, 0, F4_RING * WF_HMAXPASS * WF_HPSTRIDE);
            ps5vk_flush_cpu_cache(g_f4.halp_map, F4_RING * WF_HMAXPASS * WF_HPSTRIDE);
        }
        g_f4.hal_ok = hroom && f4_pipeline(F4_PIPE_HAL, "halation", f4_spv_hal, (uint32_t)(sizeof(f4_spv_hal) / 4u),
                                           k_f4_hal_b, 4);
        F4L("  WindyFilm: halation and bloom %s\n",
            g_f4.hal_ok      ? "- the levels' room 6.6 MiB (a 4K output), its kernel compiled"
            : !g_f4.film_ok  ? (g_f4.hal_room ? "not made (no film this session); the levels' room 6.6 MiB is there for "
                                                 "the depth of field"
                                               : "not made (no film this session)")
            : hroom          ? "kernel FAILED - none this session"
                             : "room FAILED (FSR4's reservation is full) - none this session");
        /* lens Step A: the two halves of a lens's curves (6 KiB), from FSR4's reservation only - always, whether the
         * lens file is there yet or not (a lens works without a film); none: 16 bytes and no lens this session */
        g_f4.lens_ok = f4_buffer(2u * WL_HALF_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.lens, &g_f4.lens_a,
                                 &g_f4.lens_map, "lens: 2 x curves", true);
        if (g_f4.lens_ok)
        {
            memset(g_f4.lens_map, 0, 2u * WL_HALF_BYTES);
            ps5vk_flush_cpu_cache(g_f4.lens_map, 2u * WL_HALF_BYTES);
        }
        else
            (void)f4_buffer(16u, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.lens, &g_f4.lens_a, &g_f4.lens_map, "lens: none");
        F4L("  lens (Step A): the curves' room %s\n", g_f4.lens_ok ? "6 KiB (two halves)"
                                                    : "FAILED (FSR4's reservation is full) - no lens this session");
        /* Step B: the depth of field's four kernels compile here, before rcas (the same arena; each writes its compile
         * line), only when it is wanted */
        if (f4_dof_wanted())
            f4_dof_make();
        /* F4l: RCAS. Without it FSR4 runs as F4k and the Sharpness row does nothing this session */
        g_f4.rcas_ok = f4_pipeline(F4_PIPE_RCAS, "rcas", f4_spv_rcas, (uint32_t)(sizeof(f4_spv_rcas) / 4u), k_f4_rcas_b, F4_RCAS_NB);
        if (!g_f4.rcas_ok)
            F4L("F4l: the RCAS kernel did not compile - Sharpness and Color do nothing this session, FSR4 runs\n");
    }
    else
    {
        /* 2b: the history's rescale. Without it FSR4 runs as F7c did (the history keeps the exposure it was made at) */
        g_f4.hist_ok = f4_pipeline(F4_PIPE_HIST, "hist", f4_spv_hist, (uint32_t)(sizeof(f4_spv_hist) / 4u), k_f4_hist_b, 2);
        if (!g_f4.hist_ok)
            F4L("2b: the history's rescale did not compile - the history keeps its exposure this session, FSR4 runs\n");
    }
    if (!ok)
    {
        g_f4.base = -1;
        g_f4.dead = true;
        F4L("F4: the shared part could not be made - FSR4 is off for this session (GAME TAA shows)\n");
        return;
    }
    if (++g_f4.base_step == 4)
        g_f4.base = 1;
}

/* the chain's own memory and pipelines back (no block of it is in the game's stream any more) */
static void f4_variant_destroy(void)
{
    if (g_f4.dpool)
    {
        /* its sets go with the pool (destroy + create: the calls F1 / F2b used on the console) */
        vkDestroyDescriptorPool(g_f4.dev, g_f4.dpool, nullptr);
        g_f4.set_hist = VK_NULL_HANDLE; /* 2b: went with the pool; no block may bind it now */
        g_f4.set_pass = VK_NULL_HANDLE; /* FILM-TAA: the same */
        g_f4.dof_sets = false;          /* Step B: its sets too */
        g_f4.dofh_sets = false;         /* dofhalf: Half's sets too (made again at the next chain's first use) */
        g_f4.dofh_state = 0;
        if (f4_dpool_make() != VK_SUCCESS)
        {
            g_f4.dead = true;
            F4L("F4: the descriptor pool could not be made again - FSR4 is off for this session\n");
        }
    }
    for (int k = 0; k < F4_KMAX; k++)
        f4_pipeline_destroy(k);
    for (int i = 0; i < 3; i++)
    {
        if (g_f4.vview[i])
            vkDestroyImageView(g_f4.dev, g_f4.vview[i], nullptr);
        if (g_f4.vimg[i])
            vmaDestroyImage(g_f4.va, g_f4.vimg[i], g_f4.vimg_a[i]);
        g_f4.vview[i] = VK_NULL_HANDLE;
        g_f4.vimg[i] = VK_NULL_HANDLE;
    }
    if (g_f4.scratch)
        vmaDestroyBuffer(g_f4.va, g_f4.scratch, g_f4.scratch_a);
    g_f4.scratch = VK_NULL_HANDLE;
    /* dofhalf: Half's scratch with the chain - but one outside the reservation on a console with the driver's pool is
     * kept for the session (memory given back to that pool is never taken again), the next chain reuses it */
    uint64_t dofh_room = 0;
    if (g_f4.dofh && !(g_f4.dofh_out && f4_pool_room(&dofh_room)))
    {
        vmaDestroyBuffer(g_f4.va, g_f4.dofh, g_f4.dofh_a);
        g_f4.dofh = VK_NULL_HANDLE;
        g_f4.dofh_a = VK_NULL_HANDLE;
        g_f4.dofh_words = 0u;
        g_f4.dofh_out = false;
    }
    for (int i = 0; i < F4_NW; i++)
    {
        if (g_f4.wbuf[i])
            vmaDestroyBuffer(g_f4.va, g_f4.wbuf[i], g_f4.wbuf_a[i]);
        g_f4.wbuf[i] = VK_NULL_HANDLE;
    }
    for (uint32_t i = 0; i < F4_RING; i++)
    {
        if (g_f4.ubo[i])
            vmaDestroyBuffer(g_f4.va, g_f4.ubo[i], g_f4.ubo_a[i]);
        g_f4.ubo[i] = VK_NULL_HANDLE;
        g_f4.ubo_map[i] = nullptr;
    }
    const bool had = g_f4.var >= 0;
    if (had)
        F4L("chain %s: freed (%.1f MiB)\n", f4_V(g_f4.var).name, (double)g_f4.bytes / 1048576.0);
    g_f4.bytes = 0;
    if (had)
        f4_mem_report("after a chain was freed", 0, false); /* F4c: what the game itself holds now */
    g_f4.var = -1;
    g_f4.phase = F4P_NONE;
    g_f4.step = 0;
}
static void f4_variant_fail(const char *why, bool mem = false)
{
    const int v = g_f4.var;
    if (v == F4_VAR_TAA) /* FILM-TAA */
        F4L("chain %s: %s - no film over the game's TAA; tried once more when FSR4 is picked or %s comes and goes\n",
            k_f4_taav.name, why, F4_FLAG_FILM_TAA_OFF);
    else
    F4L("chain %s: %s - this size pair shows GAME TAA; tried once more only when FSR4 is picked again in the menu "
        "(GAME TAA, then FSR4)\n", f4_var_tab[v].name, why);
    if (mem)
        f4_mem_report("after the failed allocation, before the chain is freed", g_f4.last_want, true);
    f4_variant_destroy();
    if (v == F4_VAR_TAA)
        g_f4.taa_failed = true;
    else
        g_f4.failed[v] = true;
    g_f4.sw_build = false;
}
/* handoff 6.3 (swfull, THIET-KE: Fable 12-17): before a live FSR4 <-> FSR4 FULL switch frees the chain in use, the
 * compile arena must have room for the next chain's largest compile (P5h_4 p9 asks ~34 MiB on the console, its
 * compile ~36 MiB): 64 MiB free and a free block of 1 MiB. all28's old bump arena had none left and the game exited
 * (exit 0x8b) at p9. The compiler stack's block (lsfg_heap_room) is logged, not required. */
static const size_t F4_SW_ARENA_NEED = (size_t)64 << 20;
/* chain W is the other FSR4 (student <-> teacher) for chain V's size pair */
static bool f4_other_fsr4(int w, int v)
{
    if (w < 0 || v < 0 || w == v || w >= F4_NVAR || v >= F4_NVAR) /* FILM-TAA: the TAA variant is no FSR4 */
        return false;
    const f4_variant &A = f4_var_tab[w], &B = f4_var_tab[v];
    return A.family != B.family && A.lw == B.lw && A.lh == B.lh && A.ow == B.ow && A.oh == B.oh;
}
static bool f4_switch_room(int from, int to)
{
    size_t a_size = 0, a_used = 0, a_live = 0, a_peak = 0, m_peak = 0, m_asked = 0, m_ext = 0, m_ext_peak = 0,
           m_free = 0, tail = 0;
    unsigned long long a_allocs = 0, a_full = 0, m_bad = 0;
    int m_taken = 0, chunks = 0;
    lsfg_heap_arena_stats(&a_size, &a_used, &a_live, &a_peak, &a_allocs, &a_full);
    lsfg_heap_arena_more(&m_peak, &m_asked, &m_ext, &m_ext_peak, &m_taken, &m_free, &m_bad);
    const size_t room = lsfg_heap_room(&tail, &chunks);
    const size_t free_b = a_size > a_live ? a_size - a_live : 0;
    const bool ok = free_b >= F4_SW_ARENA_NEED && m_free >= ((size_t)1 << 20);
    if (ok)
        F4L("chain %s -> %s: live switch - compile arena %zu KiB free (largest %zu KiB), module heap %d chunks, largest "
            "freed block %.1f MiB, chunk end %.1f MiB\n",
            f4_var_tab[from].name, f4_var_tab[to].name, free_b >> 10, m_free >> 10, chunks, (double)room / 1048576.0,
            (double)tail / 1048576.0);
    else
        F4L("chain %s -> %s: live switch REFUSED - compile arena %zu KiB free (largest %zu KiB), %zu KiB needed; %s "
            "stays. Restart the game with the other FSR4 picked\n",
            f4_var_tab[from].name, f4_var_tab[to].name, free_b >> 10, m_free >> 10, F4_SW_ARENA_NEED >> 10,
            f4_var_tab[from].name);
    return ok;
}
/* does chain V read weight buffer i */
static bool f4_w_used(const f4_variant &V, int i)
{
    for (int k = 0; k < V.nk; k++)
        for (uint32_t j = 0; j < V.k[k].nb; j++)
            if (V.k[k].b[j].role == (uint32_t)(F4R_W + i))
                return true;
    return false;
}
/* FILM-TAA: f4_pass.comp, compiled at the first TAA-film use (never in the base step: FSR4-only sessions compile
 * nothing new) and kept for the session; false when it did not compile (then no bent reads under the TAA) */
static bool f4_pass_compile(void)
{
    if (g_f4.pipe[F4_PIPE_PASS] != VK_NULL_HANDLE)
        return true;
    static bool failed = false;
    if (failed)
        return false;
    if (!f4_pipeline(F4_PIPE_PASS, "pass", f4_spv_pass, (uint32_t)(sizeof(f4_spv_pass) / 4u), k_f4_pass_b, 3))
    {
        failed = true;
        F4L("FILM-TAA: the copy's kernel did not compile - no lens bend / barrel / aberration / radial blur over the "
            "game's TAA this session (the film, grain, halation and vignettes still run)\n");
        return false;
    }
    F4L("FILM-TAA: the copy's kernel compiled (f4_pass, %u bytes)\n", (unsigned)sizeof(f4_spv_pass));
    return true;
}
/* one step a tick: the chain's compiles (13 or 14), the memory, the sets. FILM-TAA: the TAA variant (no kernels) -
 * its copy's kernel, then one copy image + the UBOs, then the sets */
static void f4_build_step(void)
{
    const bool taa = g_f4.var == F4_VAR_TAA;
    const f4_variant &V = f4_V(g_f4.var);
    if (taa && g_f4.step == 0 && g_f4.pipe[F4_PIPE_PASS] == VK_NULL_HANDLE)
    {
        (void)f4_pass_compile(); /* a step of its own (the slow one); without it the blocks have no bent reads */
        if (g_f4.pipe[F4_PIPE_PASS] != VK_NULL_HANDLE)
            return;
    }
    if (g_f4.step == 0 && !taa)
        F4L("chain %s (%s, %s): building - %d kernels, one a step; GAME TAA shows meanwhile\n", V.name,
            V.family ? "FSR4 FULL, the teacher" : "FSR4, the student", V.what, V.nk);
    if (g_f4.step < V.nk && g_f4.sw_build)
    {
        /* handoff 6.3: a live switch's build stops at its first request the compile arena sent to the game's heap
         * (GAME TAA) instead of compiling on into the game's last megabytes */
        size_t a_size = 0, a_used = 0, a_live = 0, a_peak = 0;
        unsigned long long a_allocs = 0, a_full = 0;
        lsfg_heap_arena_stats(&a_size, &a_used, &a_live, &a_peak, &a_allocs, &a_full);
        if (g_f4.step == 0)
            g_f4.full0 = a_full;
        else if (a_full > g_f4.full0)
        {
            F4L("chain %s: live switch - %llu requests without room during its compiles\n", V.name, a_full - g_f4.full0);
            f4_variant_fail("the compile arena sent requests to the game's heap");
            return;
        }
    }
    if (g_f4.step < V.nk)
    {
        const f4_kern &K = V.k[g_f4.step];
        if (!f4_pipeline(g_f4.step, K.name, K.spv, K.words, K.b, K.nb))
        {
            f4_variant_fail("a kernel did not compile");
            return;
        }
        g_f4.step++;
        return;
    }
    if (g_f4.step == V.nk)
    {
        /* F4n: a 4K chain after Frame gen gave its store: history + reprojected there, the rest in the reserved block,
         * nothing outside the two */
        /* FILM-TAA 7: the TAA variant - the copy alone (rgba16f at the output), inside FSR4's reservation only */
        const VmaPool fgp = !taa && V.oh == 2160u ? g_f4n_split_pool : VK_NULL_HANDLE;
        const bool split = taa || fgp != VK_NULL_HANDLE;
        bool ok = taa ? f4_image(g_f4.taa_ow, g_f4.taa_oh, VK_FORMAT_R16G16B16A16_SFLOAT, true, true, &g_f4.vimg[0],
                                 &g_f4.vimg_a[0], &g_f4.vview[0], "film copy", VK_NULL_HANDLE, true)
                      : f4_image(V.ow, V.oh, VK_FORMAT_R16G16B16A16_SFLOAT, true, true, &g_f4.vimg[0], &g_f4.vimg_a[0],
                                 &g_f4.vview[0], "history", fgp, split);
        ok = ok && (taa || f4_image(V.ow, V.oh, VK_FORMAT_R16G16B16A16_SFLOAT, true, true, &g_f4.vimg[1], &g_f4.vimg_a[1],
                                    &g_f4.vview[1], "reprojected", fgp, split));
        ok = ok && (taa || f4_image(V.ow, V.oh, VK_FORMAT_R8G8B8A8_UNORM, true, true, &g_f4.vimg[2], &g_f4.vimg_a[2],
                                    &g_f4.vview[2], "recurrent", VK_NULL_HANDLE, split));
        void *m = nullptr;
        ok = ok && (taa || f4_buffer(V.scratch, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.scratch, &g_f4.scratch_a, &m,
                                     "scratch", split));
        if (ok && !taa)
        {
            memset(m, 0, V.scratch);
            ps5vk_flush_cpu_cache(m, V.scratch);
        }
        for (int i = 0; i < F4_NW && ok && !taa; i++)
        {
            if (!f4_w_used(V, i))
                continue; /* the other family's */
            ok = f4_buffer(f4_w_tab[i].bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &g_f4.wbuf[i], &g_f4.wbuf_a[i], &m,
                           f4_w_tab[i].name, split);
            if (ok)
            {
                memcpy(m, f4_w_tab[i].data, f4_w_tab[i].bytes);
                ps5vk_flush_cpu_cache(m, f4_w_tab[i].bytes);
            }
        }
        for (uint32_t i = 0; i < F4_RING && ok; i++)
        {
            ok = f4_buffer(F4_UBO_BYTES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                           &g_f4.ubo[i], &g_f4.ubo_a[i], &g_f4.ubo_map[i], "ubo", split);
            if (ok)
            {
                memset(g_f4.ubo_map[i], 0, F4_UBO_BYTES);
                ps5vk_flush_cpu_cache(g_f4.ubo_map[i], F4_UBO_BYTES);
            }
        }
        if (!ok)
        {
            f4_variant_fail("its memory could not be allocated", true);
            return;
        }
        g_f4.step++;
        return;
    }
    /* the sets; the history, the recurrent state and the exposure state start as whatever the memory held: the first
     * block resets the chain (the render thread's reset on a gap, and f4_exp.comp's on a state without this
     * build's tag), and a reset reads neither */
    bool ok = true;
    for (int k = 1; k < V.nk - 1 && ok; k++)
        ok = (g_f4.set_mid[k] = f4_set(k, V.k[k].b, V.k[k].nb, 0)) != VK_NULL_HANDLE;
    for (uint32_t i = 0; i < F4_RING && ok; i++)
    {
        /* FILM-TAA: the TAA variant has no chain - only the exposure's set and the last passes' */
        g_f4.set_slot[i][0] = taa ? VK_NULL_HANDLE : f4_set(0, V.k[0].b, V.k[0].nb, i);
        g_f4.set_slot[i][1] = taa ? VK_NULL_HANDLE : f4_set(V.nk - 1, V.k[V.nk - 1].b, V.k[V.nk - 1].nb, i);
        /* the exposure (F4f, one kernel): the game's colour through its raw view (as the step-1 kernel's set read it
         * up to F4e), the state, this block's UBO as a storage buffer (written directly) */
        VkDescriptorSetAllocateInfo ai = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = g_f4.dpool;
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &g_f4.dsl[F4_PIPE_EXP];
        VkDescriptorSet sb = VK_NULL_HANDLE;
        if (vkAllocateDescriptorSets(g_f4.dev, &ai, &sb) == VK_SUCCESS)
        {
            VkDescriptorImageInfo ii[4] = {{VK_NULL_HANDLE, g_f4.dview[2], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                           {VK_NULL_HANDLE, g_f4.xview, VK_IMAGE_LAYOUT_GENERAL},
                                           /* the flicker diagnostic: the chain's history, the game's TAA output */
                                           {VK_NULL_HANDLE, g_f4.vview[0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                           {VK_NULL_HANDLE, g_f4.dview[3], VK_IMAGE_LAYOUT_GENERAL}};
            /* binding 3 (WindyFilm PROMPT-5): the k meter, or this block's UBO when there is none (never written then:
             * the CPU only sets the meter's bit with the meter there) */
            VkDescriptorBufferInfo bi[2] = {{g_f4.ubo[i], 0, F4_UBO_BYTES},
                                            g_f4.meter ? VkDescriptorBufferInfo{g_f4.meter, 0, F4_FLK_BYTES}
                                                       : VkDescriptorBufferInfo{g_f4.ubo[i], 0, F4_UBO_BYTES}};
            VkWriteDescriptorSet w[6] = {};
            for (int j = 0; j < 6; j++)
            {
                w[j].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                w[j].dstSet = sb;
                w[j].dstBinding = (uint32_t)j;
                w[j].descriptorCount = 1;
                w[j].descriptorType = j == 0 || j == 4 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
                                      : j == 1 || j == 5 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                                                         : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                if (j < 2)
                    w[j].pImageInfo = &ii[j];
                else if (j >= 4)
                    w[j].pImageInfo = &ii[j - 2];
                else
                    w[j].pBufferInfo = &bi[j - 2];
            }
            vkUpdateDescriptorSets(g_f4.dev, 6, w, 0, nullptr);
        }
        g_f4.set_slot[i][2] = sb;
        ok = (taa || (g_f4.set_slot[i][0] && g_f4.set_slot[i][1])) && sb;
    }
    /* F4l: RCAS's set per block (history, exposure, the game's output, this block's UBO); 8 more of the pool's 64 */
    for (uint32_t i = 0; i < F4_RING && ok && g_f4.rcas_ok; i++)
        if ((g_f4.set_slot[i][3] = f4_set(F4_PIPE_RCAS, k_f4_rcas_b, F4_RCAS_NB, i)) == VK_NULL_HANDLE)
        {
            g_f4.rcas_ok = false;
            F4L("F4l: the RCAS sets could not be made - Sharpness and Color do nothing this session, FSR4 runs\n");
        }
    /* WindyFilm 5a: the grain template's set per block (its UBO); without them no grain this chain */
    for (uint32_t i = 0; i < F4_RING; i++)
        g_f4.set_slot[i][4] = VK_NULL_HANDLE;
    for (uint32_t i = 0; i < F4_RING && ok && g_f4.rcas_ok && g_f4.grain_ok; i++)
        if ((g_f4.set_slot[i][4] = f4_set(F4_PIPE_GRAIN, k_f4_grain_b, 2, i)) == VK_NULL_HANDLE)
        {
            for (uint32_t j = 0; j < F4_RING; j++)
                g_f4.set_slot[j][4] = VK_NULL_HANDLE;
            F4L("WindyFilm: the grain sets could not be made - no grain this chain\n");
            break;
        }
    /* WindyFilm 5b: the halation passes' sets per block (each its own UBO slice); without them none this chain */
    for (uint32_t i = 0; i < F4_RING; i++)
        for (uint32_t q = 0; q < WF_HMAXPASS; q++)
            g_f4.set_hal[i][q] = VK_NULL_HANDLE;
    for (uint32_t i = 0; i < F4_RING && ok && g_f4.rcas_ok && g_f4.hal_ok; i++)
    {
        bool all = true;
        for (uint32_t q = 0; q < WF_HMAXPASS && all; q++)
        {
            g_f4_set_pass = q;
            all = (g_f4.set_hal[i][q] = f4_set(F4_PIPE_HAL, k_f4_hal_b, 4, i)) != VK_NULL_HANDLE;
        }
        if (!all)
        {
            for (uint32_t j = 0; j < F4_RING; j++)
                for (uint32_t q = 0; q < WF_HMAXPASS; q++)
                    g_f4.set_hal[j][q] = VK_NULL_HANDLE;
            F4L("WindyFilm: the halation sets could not be made - no halation / bloom this chain\n");
            break;
        }
    }
    /* Step B: the depth of field's sets per block (six dispatches, each its own slice) and the first RCAS pass's (the
     * block's UBO copy); without them no depth of field this chain */
    for (uint32_t i = 0; i < F4_RING; i++)
    {
        for (uint32_t q = 0; q < WD_NDOF; q++)
            g_f4.set_dof[i][q] = VK_NULL_HANDLE;
        g_f4.set_rc1[i] = VK_NULL_HANDLE;
    }
    g_f4.dof_sets = false;
    if (ok && g_f4.dof_ok)
    {
        bool all = true;
        for (uint32_t i = 0; i < F4_RING && all; i++)
        {
            for (uint32_t q = 0; q < WD_NDOF && all; q++)
            {
                g_f4_set_pass = q;
                uint32_t nb = 0;
                const int pk = f4_dof_pipe(q);
                const f4_bind *b = f4_dof_binds(pk, &nb);
                all = (g_f4.set_dof[i][q] = f4_set(pk, b, nb, i)) != VK_NULL_HANDLE;
            }
            if (all && g_f4.rcas_ok)
                all = (g_f4.set_rc1[i] = f4_set(F4_PIPE_RCAS, k_f4_rcas1_b, F4_RCAS_NB, i)) != VK_NULL_HANDLE;
        }
        if (!all)
        {
            for (uint32_t i = 0; i < F4_RING; i++)
            {
                for (uint32_t q = 0; q < WD_NDOF; q++)
                    g_f4.set_dof[i][q] = VK_NULL_HANDLE;
                g_f4.set_rc1[i] = VK_NULL_HANDLE;
            }
            F4L("dof: the sets could not be made - no depth of field this chain\n");
        }
        else
            g_f4.dof_sets = true;
    }
    g_f4_set_pass = 0;
    /* 2b: the history's rescale, one set for the chain (the pool was made again for it: no set of an older chain) */
    g_f4.set_hist = ok && g_f4.hist_ok && !taa ? f4_set(F4_PIPE_HIST, k_f4_hist_b, 2, 0) : VK_NULL_HANDLE;
    if (ok && g_f4.hist_ok && !taa && g_f4.set_hist == VK_NULL_HANDLE)
        F4L("2b: the history's rescale set could not be made - this chain's history keeps its exposure\n");
    /* FILM-TAA: the copy's set (its kernel compiled: the TAA variant's first step, or an earlier TAA-film use) */
    g_f4.set_pass = ok && g_f4.pipe[F4_PIPE_PASS] != VK_NULL_HANDLE ? f4_set(F4_PIPE_PASS, k_f4_pass_b, 3, 0)
                                                                    : VK_NULL_HANDLE;
    if (!ok)
    {
        f4_variant_fail("a descriptor set could not be made");
        return;
    }
    /* the render thread inserts nothing now (g_f4_live_var < 0, for a while): start the blocks where it stands */
    for (uint32_t i = 0; i < F4_RING; i++)
        __atomic_store_n(&g_f4_slots[i].state, F4S_NONE, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_built, __atomic_load_n(&g_f4_use, __ATOMIC_ACQUIRE) - 1u, __ATOMIC_RELEASE);
    g_f4.build_id++;
    g_f4.next_call = 0;
    g_f4.said_first = false;
    g_f4.phase = F4P_READY;
    g_f4.sw_build = false;
    g_f4c.rebuilds++;
    __atomic_store_n(&g_f4_jlog_req, g_f4_jlog_req + 1u, __ATOMIC_RELEASE); /* F4e: the jitter's phase, 12 calls */
    __atomic_store_n(&g_f4_cen_req, g_f4_cen_req + 1u, __ATOMIC_RELEASE);   /* F4f: the TAA's census, 8 frames */
    if (taa)
        F4L("chain %s (%s): READY, build %u - %.1f MiB of its own (the copy at %ux%u, %u UBOs), copy kernel %s; the "
            "film goes straight into the game's TAA image\n",
            V.name, V.what, g_f4.build_id, (double)g_f4.bytes / 1048576.0, g_f4.taa_ow, g_f4.taa_oh, F4_RING,
            g_f4.set_pass != VK_NULL_HANDLE ? "in" : "NOT in (no bent reads)");
    else
    F4L("chain %s (%s): READY, build %u - %.1f MiB of its own (history, reprojected, recurrent, scratch, weights, %u "
        "UBOs); the output goes straight into the game's TAA image%s\n",
        V.name, V.what, g_f4.build_id, (double)g_f4.bytes / 1048576.0, F4_RING,
        !f4_untrained(V) ? ""
        : f4_native(V)   ? "; NOTE: 1.0x (native AA) is OUTSIDE the student's trained range (1.333x-2.0x)"
                         : "; NOTE: 3.0x is OUTSIDE the student's trained range (1.333x-2.0x) - expect a weaker picture "
                           "than at 2.0x; FSR4 FULL has this ratio as its own Ultra Performance");
    if (f4_untrained(V))
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4g: chain %s (%s) runs OUTSIDE the student's trained range (1.333x-2.0x)\n", V.name, V.what);
    f4_mem_report("after a chain became READY", 0, false); /* F4c: what the game itself holds at this size */
}

/* the descriptors a block may be built for: what F2b measured (formats 71 / 22 / 29 / 71, the render and output
 * sizes), and an output image the chain can store into as it is - uncompressed, laid out as the 1440p one */
/* FILM-TAA 2.7: the key's images as a block needs them, at the key's own sizes (formats, each descriptor's size, the
 * output uncompressed and not the colour) - f4_key_ok without the variant's sizes */
static bool f4_key_shape_ok(const f4_key &K)
{
    static const uint32_t want_fmt[4] = {71u, 22u, 29u, 71u};
    bool ok = true;
    for (int i = 0; i < 4 && ok; i++)
    {
        const uint32_t *w = K.w[i];
        uint32_t dw = 0, dh = 0;
        if (w[0] == 0u || (w[1] | w[2]) == 0u)
            return false;
        mv_desc_size(w[1], w[2], &dw, &dh);
        ok = ((w[1] >> 20) & 0x1ffu) == want_fmt[i] && dw == (i == 3 ? K.ow : K.lw) && dh == (i == 3 ? K.oh : K.lh);
    }
    /* F4m: at render = output the TAA could write in place - then its output is our colour input too: no block */
    return ok && K.w[3][3] == 0x91b00facu && K.w[3][6] == 0u && K.w[3][7] == 0u &&
           !(K.w[3][0] == K.w[0][0] && (K.w[3][1] & 0xffu) == (K.w[0][1] & 0xffu));
}
static bool f4_key_ok(const f4_key &K, const f4_variant &V)
{
    return K.lw == V.lw && K.lh == V.lh && K.ow == V.ow && K.oh == V.oh && f4_key_shape_ok(K);
}
/* FILM-TAA: a key the TAA variant takes - its shape, its output size, a render no larger than the output */
static bool f4_key_taa_ok(const f4_key &K)
{
    return K.ow == g_f4.taa_ow && K.oh == g_f4.taa_oh && K.lw <= K.ow && K.lh <= K.oh && f4_key_shape_ok(K);
}
/* the descriptors the apply call `target` will most likely bring: the last ones, or - if the game alternates between
 * two sets of images - the ones of two calls before */
static void f4_predict(uint64_t call, uint64_t target, f4_key *out)
{
    const f4_key &k0 = g_f4.hk[call & 3u];
    *out = k0;
    if (call < 3 || g_f4.hk_call[(call - 1u) & 3u] != call - 1u || g_f4.hk_call[(call - 2u) & 3u] != call - 2u)
        return;
    const f4_key &k1 = g_f4.hk[(call - 1u) & 3u], &k2 = g_f4.hk[(call - 2u) & 3u];
    if (memcmp(&k0, &k1, sizeof(k0)) != 0 && memcmp(&k0, &k2, sizeof(k0)) == 0 && ((target - call) & 1u))
        *out = k1;
}
static bool f4_is_barrier(const uint32_t *w)
{
    return w[0] == 0xc0064900u && w[1] == 0x0000c52du && w[2] == 0x20000000u && w[8] == 0xc0079300u &&
           (w[9] | 0x100u) == 0x06000115u && w[10] == w[3] && w[11] == w[4] && w[12] == w[5] && w[13] == 0u;
}
/* block `seq` for the images of K: recorded, turned into words, its barriers moved to our own fence. FILM-TAA: taa = a
 * TAA-film block (FABLE-FILM-TAA-DESIGN.md 10, step 4) - no chain and no hist, EXP, [PASS], then the FSR4 block's tail;
 * with taa false every expression below is the one before */
static bool f4_build_slot(uint64_t seq, const f4_key &K, bool taa)
{
    const uint32_t i = (uint32_t)(seq % F4_RING);
    f4_slot &s = g_f4_slots[i];
    const f4_variant &V = f4_V(g_f4.var);
    __atomic_store_n(&s.state, F4S_NONE, __ATOMIC_RELEASE);
    ps5vk_ps5_set_raw_view(g_f4.dview[0], K.w[2]);
    ps5vk_ps5_set_raw_view(g_f4.dview[1], K.w[1]);
    ps5vk_ps5_set_raw_view(g_f4.dview[2], K.w[0]);
    ps5vk_ps5_set_raw_view(g_f4.dview[3], K.w[3]);
    VkCommandBuffer const cmd = g_f4.cmd[i];
    VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    if (vkResetCommandBuffer(cmd, 0) != VK_SUCCESS || vkBeginCommandBuffer(cmd, &bi) != VK_SUCCESS)
        return false;
    /* F4l: + the last dispatch (F4u: RCAS and / or the colour grade; WindyFilm: and / or the film) while the
     * Sharpness or the Color row is not OFF or a film is in (a block with all three OFF is F4k's, word for word) */
    /* lens Step A: and / or the lens; LENSFX: and / or a vignette, aberration, barrel or radial blur */
    /* lens 12-18 (wd_dof.h wd_lens_gate): both follow the Depth of field row - while it says no (OFF, or CINEMATICS
     * ONLY with no cinematic camera) the block has neither; the render thread writes them only where s.lens is set */
    const bool cine = __atomic_load_n(&g_wd_cine.on, __ATOMIC_ACQUIRE) != 0;
    float fxq[8];
    f4_fx_now(fxq);
    uint32_t lword = wd_lens_gate(g_wd_rows.row, cine, f4_lens_word(), fxq);
    /* trioplan 4: the last pass's part of it - 0 for a lens whose curves are flat (the depth of field keeps lword) */
    uint32_t bword = lword != 0u ? f4_lens_bend_word() : 0u;
    const bool lens_now = wd_now(g_wd_rows.row, cine);
    const bool evq = f4_ev_on(); /* O17: the live exposure asks the RCAS pass too (its last step) */
    /* G1: the film's effects alone ask for the pass only where this block can run one (its grain / halation sets; the
     * same tests as `grain` / `hword` below): else a full-size dispatch that adds nothing (COST-FILMOFF-1218.md 3.4) */
    const bool wfx_blk = (g_f4.grain_ok && g_f4.set_slot[i][4] != VK_NULL_HANDLE && f4_grain_word() != 0u) ||
                         (g_f4.hal_ok && g_f4.set_hal[i][0] != VK_NULL_HANDLE && f4_hal_word() != 0u);
    /* FILM-TAA 2.4: the Sharpness row is FSR4's own RCAS - never over the game's TAA (v1) */
    const bool sharp_on = !taa && f4_sharp_now() != 0;
    /* FILM-TAA 2.2: a TAA-film block's bent reads (the lens, barrel / CA / radial blur) read the copy f4_pass.comp
     * makes; without its pipeline or set the block has none of them (the vignettes and the lens's light stay) */
    bool pass = false;
    if (taa)
    {
        pass = wd_taa_pass(g_f4.rcas_ok, bword != 0u, wx_geo(fxq));
        if (pass && (g_f4.set_pass == VK_NULL_HANDLE || g_f4.pipe[F4_PIPE_PASS] == VK_NULL_HANDLE))
        {
            pass = false;
            lword = bword = 0u;
            fxq[0] = fxq[1] = fxq[2] = 0.0f;
        }
    }
    /* softlens (Fable cost review 12-19, trim 2): lens softness asks for the pass only where its Gaussian can be made -
     * the halation kernel and this chain's set, no mist in the word (the PC's `else if`): else a full-size dispatch
     * that adds nothing */
    const bool softblk = wx_soft(fxq) && g_f4.hal_ok && g_f4.set_hal[i][0] != VK_NULL_HANDLE && wf_mist_of(f4_hal_word()) == 0;
    const bool rc_one = g_f4.rcas_ok && (sharp_on || f4_color_now() != 0 || f4_film_word() != 0u ||
                                         wfx_blk || bword != 0u || wx_geo(fxq) || wx_vigs(fxq) || evq || softblk);
    /* Step B (B6, THIET-KE-DOF-B-1217.md 3.2, 5.1): the depth of field in this block - made this session, its row says
     * now, a quarter of the output fits the levels' room, this chain's sets. Then the block may have two RCAS passes:
     * the first (sharpness, colour, the lens's bend) in front of the six DOF dispatches, the last (the film, the
     * halation, the grain, the lens's light) behind the halation */
    /* #21 D2: CINEMATICS ONLY says now while the render thread's cinematic test (wd_cine.h) is on */
    wd_layout dl = {};
    const bool dof_row = g_f4.dof_ok && lens_now;
    /* dofhalf: Half when the row asks for it and its scratch and sets are made (f4_dof_poll), else Quarter */
    const bool half = dof_row && g_f4.dofh_sets && g_f4.set_dofh[i][0] != VK_NULL_HANDLE &&
                      wd_quality_half(g_wd_rows.qual, g_wd_model) && wd_layout_at(K.ow, K.oh, g_f4.dofh_words, &dl, 2u);
    const bool dof_fit = half || (dof_row && wd_layout_at(K.ow, K.oh, wf_hbytes_max() / 4u, &dl));
    if (dof_row)
        __atomic_store_n(&g_wd_half_now,
                         half ? 1 : g_f4.dofh_state < 0 && wd_quality_half(g_wd_rows.qual, g_wd_model) ? -1 : 0,
                         __ATOMIC_RELEASE);
    const bool dof_sets = dof_fit && g_f4.dof_sets && g_f4.set_dof[i][0] != VK_NULL_HANDLE;
    const uint32_t dof = dof_sets ? wd_plan({true, g_f4.rcas_ok && g_f4.set_rc1[i] != VK_NULL_HANDLE, sharp_on,
                                             f4_color_now() != 0, bword != 0u, f4_film_word() != 0u || wfx_blk,
                                             wx_geo(fxq), wx_vigs(fxq), evq, softblk})
                                  : 0u;
    {
        static int said = 0; /* 0 off, 1 on, 2 the quarter does not fit, 3 no sets, 4 CINEMATICS ONLY waiting (D2) */
        const int now = dof ? 1 : !dof_row ? (g_f4.dof_ok && g_wd_rows.row == 1 ? 4 : 0) : !dof_fit ? 2 : 3;
        if (now != said)
        {
            const double zn = (double)__atomic_load_n(&g_wd_znear_um, __ATOMIC_ACQUIRE) * 1e-6; /* the last insert's */
            if (now == 0)
                F4L("dof: OFF (the blocks from now on)\n");
            else if (now == 4) /* D2: the test's flips, each once (the ON line below is said at a change of its numbers) */
                F4L("dof: CINEMATICS ONLY - waiting for a cinematic camera, near %.3f: none (the blocks from now on)\n", zn);
            else if (now == 1 && g_wd_rows.row == 1)
                F4L("dof: CINEMATICS ONLY - a cinematic camera, near %.3f: on (the blocks from now on)\n", zn);
            else if (now == 2)
                F4L("dof: the row is on, but a quarter of %ux%u does not fit the levels' room (%u words) - none at this "
                    "output\n", K.ow, K.oh, wf_hbytes_max() / 4u);
            else if (now == 3)
                F4L("dof: the row is on, but this chain has no DOF sets - none\n");
            said = now; /* ON is said below with its numbers, at every change */
        }
    }
    const bool rcas = dof ? (dof & (WD_RC1 | WD_RC2)) != 0u : rc_one; /* the block has an RCAS dispatch (one or two) */
    const bool last = dof ? (dof & WD_RC2) != 0u : rc_one; /* the RCAS pass that reads the halation, the template, the film */
    /* WindyFilm 5a: + the grain template right before it, with Grain not OFF (G1: film ON or OFF); 5d: Even and Lab
     * add their grain in the last dispatch with no template (gtile false) */
    const bool grain = last && g_f4.grain_ok && g_f4.set_slot[i][4] != VK_NULL_HANDLE && f4_grain_word() != 0u;
    /* labtile (perf 12-20): Lab's too where its lattice's period divides the template (wf_glab_period: 4K at 35 mm is
     * 256 cells of 2 px) - the same dispatch bakes this frame's noise and the last one reads a texel a pixel; else
     * (another width or gauge, the switch) per pixel in the last dispatch as before */
    const bool labtile = grain && wf_gkind(f4_grain_word()) == WF_GKIND_LAB &&
                         !__atomic_load_n(&g_f4_labtile_off, __ATOMIC_ACQUIRE) &&
                         wf_glab_period(wf_glab_at((int)(f4_grain_word() >> 5 & 3u), K.ow)) != 0u;
    const bool gtile = grain && (wf_gkind(f4_grain_word()) == WF_GKIND_TONE || labtile);
    /* WindyFilm 5b: + the halation / bloom passes in front of the grain's, film ON or OFF (G1) with Halation or
     * Bloom not OFF (the worker alone builds blocks: one plan, static) */
    static wf_hplan hp;
    const bool hset = last && g_f4.hal_ok && g_f4.set_hal[i][0] != VK_NULL_HANDLE;
    const uint32_t hword = hset ? f4_hal_word() : 0u;
    /* softlens (THIET-KE-SOFTLENS-1218.md 3.1): lens softness's Gaussian in the mist's place, with or without a film;
     * never with a mist in the word (the PC's `else if`) */
    const bool softq = hset && wx_soft(fxq) && wf_mist_of(hword) == 0;
    /* fx3: the streak's energy steadied (2 on, 1 measured only, 0 off); its grid past the levels (wf_fe_off) */
    const int flare = __atomic_load_n(&g_f4_flare_off, __ATOMIC_ACQUIRE)       ? 0
                      : __atomic_load_n(&g_f4_flare_measure, __ATOMIC_ACQUIRE) ? 1
                                                                               : 2;
    const int nhal = (hword != 0u || softq) &&
                             wf_hplan_make(K.ow, K.oh, hword, f4_fx_stock(), __atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE),
                                           f4_film_kbyte(), wf_hbytes_max() / 4u + WF_FE_WORDS, &hp, flare, wf_fe_off(), softq)
                         ? (int)hp.npass
                         : 0;
    __atomic_store_n(&g_f4_fe_grid, nhal && hp.fmode ? (hp.fgw | hp.fgh << 15 | hp.fmode << 30) : 0u, __ATOMIC_RELEASE);
    /* flareskip: the switch takes the grid from the copies' pass (wf_hal.h: upwh 0 = no copy skipped) */
    if (nhal && __atomic_load_n(&g_f4_flare_noskip, __ATOMIC_ACQUIRE))
        for (uint32_t q = 0; q < hp.npass; q++)
            if (hp.p[q].mode == 10u)
                hp.p[q].up = hp.p[q].upwh = 0u;
    {
        static uint32_t said_fm = 99u;
        const uint32_t fm = nhal ? hp.fmode : 0u;
        if (fm != said_fm && nhal && (hp.ran & 2u))
        {
            said_fm = fm;
            F4L("WindyFilm: block %llu: fx3, the streak's energy steadied: %s (grid %ux%u nodes, A0 %.2f, release %.2f..%.2f)\n",
                (unsigned long long)seq,
                fm == 2u ? "ON" : fm == 1u ? "measured only (" F4_FLAG_FLARE_MEASURE ")" : flare == 0 ? "OFF (" F4_FLAG_FLARE_OFF ")" : "OFF (no room)",
                hp.fgw, hp.fgh, (double)WF_FE_A0, (double)WF_FE_MLO, (double)WF_FE_MHI);
        }
    }
    /* 2b: + the history's rescale right after the exposure (f4_hist.comp leaves at once while the exposure stands) */
    const bool hist = !taa && g_f4.set_hist != VK_NULL_HANDLE && !__atomic_load_n(&g_f4_hist_off, __ATOMIC_ACQUIRE);
    /* Step B (B1): the dispatches as a list (wd_dof.h wd_order: exposure, [hist], the chain, halation x nhal, [the
     * template], [RCAS]); every dispatch ends with its barrier, so the list's length is the barrier count */
    wd_step steps[WD_MAXSTEPS];
    wd_plan_in pin = {taa ? 0 : V.nk, hist, rcas, gtile, nhal, dof};
    pin.taa = taa ? (pass ? 2 : 1) : 0; /* FILM-TAA: EXP, [PASS], the tail */
    const int ndisp = wd_order(pin, steps);
    if (ndisp <= 0)
        return false;
    for (int d = 0; d < ndisp; d++)
    {
        const wd_step st = steps[d];
        if (st.kind == WD_S_HAL)
        {
            const uint32_t q = st.q;
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_HAL]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_HAL], 0, 1, &g_f4.set_hal[i][q], 0,
                                    nullptr);
            uint32_t gx, gy;
            wf_hgroups(hp.p[q], &gx, &gy);
            vkCmdDispatch(cmd, gx, gy, 1);
            continue;
        }
        if (st.kind == WD_S_GTILE)
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_GRAIN]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_GRAIN], 0, 1,
                                    &g_f4.set_slot[i][4], 0, nullptr);
            vkCmdDispatch(cmd, WF_GTILE / 8u, WF_GTILE / 8u, 1);
            continue;
        }
        if (st.kind == WD_S_RCAS)
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_RCAS]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_RCAS], 0, 1,
                                    &g_f4.set_slot[i][3], 0, nullptr);
            vkCmdDispatch(cmd, (K.ow + 7u) / 8u, (K.oh + 7u) / 8u, 1);
            continue;
        }
        if (st.kind == WD_S_RC1) /* Step B: the first RCAS pass, its UBO the block's slice 6 (no film, grain or light) */
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_RCAS]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_RCAS], 0, 1, &g_f4.set_rc1[i], 0,
                                    nullptr);
            vkCmdDispatch(cmd, (K.ow + 7u) / 8u, (K.oh + 7u) / 8u, 1);
            continue;
        }
        if (st.kind == WD_S_DOF) /* Step B: D0 the focus (one group), D1 the circles, D2 the tiles, D3 the spread, D4 the
                                  * gather (a quarter), D5 back to full size; 8 x 8 groups */
        {
            const int pk = f4_dof_pipe(st.q);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[pk]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[pk], 0, 1,
                                    half ? &g_f4.set_dofh[i][st.q] : &g_f4.set_dof[i][st.q], 0, nullptr);
            const uint32_t tw = st.q == 0u ? 8u : st.q == 2u ? dl.TW : st.q == 5u ? K.ow : dl.W4;
            const uint32_t th = st.q == 0u ? 8u : st.q == 2u ? dl.TH : st.q == 5u ? K.oh : dl.H4;
            vkCmdDispatch(cmd, (tw + 7u) / 8u, (th + 7u) / 8u, 1);
            continue;
        }
        if (st.kind == WD_S_PASS) /* FILM-TAA: the TAA output into the copy, one invocation a texel */
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_PASS]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_PASS], 0, 1, &g_f4.set_pass, 0,
                                    nullptr);
            vkCmdDispatch(cmd, (K.ow + 7u) / 8u, (K.oh + 7u) / 8u, 1);
            continue;
        }
        if (st.kind == WD_S_HIST)
        {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[F4_PIPE_HIST]);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[F4_PIPE_HIST], 0, 1, &g_f4.set_hist, 0,
                                    nullptr);
            vkCmdDispatch(cmd, F4_HIST_GX, F4_HIST_GY, 1);
            continue;
        }
        /* the exposure first (the chain's pre and head read it), then the chain in order */
        const bool ex = st.kind == WD_S_EXP;
        const int k = ex ? F4_PIPE_EXP : (int)st.q;
        const VkDescriptorSet set = ex              ? g_f4.set_slot[i][2]
                                    : k == 0        ? g_f4.set_slot[i][0]
                                    : k == V.nk - 1 ? g_f4.set_slot[i][1]
                                                    : g_f4.set_mid[k];
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pipe[k]);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, g_f4.pl[k], 0, 1, &set, 0, nullptr);
        if (ex)
            vkCmdDispatch(cmd, 1, 1, 1); /* one workgroup: f4_exp.comp */
        else
            vkCmdDispatch(cmd, V.k[k].gx, V.k[k].gy, 1);
    }
    if (vkEndCommandBuffer(cmd) != VK_SUCCESS)
        return false;
    uint32_t *const body = s.buf + F4_HEAD;
    const bool ts = !g_f4_nots;
    /* F4l: room for the timestamp in front of the RCAS dispatch; Step B: + d0 and d1 (9.3) */
    const uint32_t mid = ts ? (rcas ? 8u : 0u) + (dof ? 16u : 0u) : 0u;
    uint32_t n = ps5vk_ps5_build_inline(cmd, body, F4_MAX_WORDS - F4_HEAD - F4_TAIL - mid, nullptr, 0,
                                         (uint32_t *)f4_marker(), (uint32_t)seq);
    if (n == 0)
    {
        if (!g_f4.said_barriers)
            F4L("block %llu: ps5vk could not turn the recording into words (too long for %u, or it needs CPU steps)\n",
                (unsigned long long)seq, F4_MAX_WORDS);
        g_f4.said_barriers = true;
        return false;
    }
    /* every dispatch's barrier: to our fence, with our values (rising in build order, which is the run order) */
    const uint64_t fence = (uint64_t)(uintptr_t)f4_fence();
    const uint32_t v0 = ++g_f4.fence_val;
    uint32_t found = 0, w9 = 0, w16 = 0, q_rcas = 0;
    /* B1: the barriers up to the chain's last kernel (FILM-TAA: up to PASS, else the exposure - wd_chain_end) */
    const uint32_t m_at = wd_chain_end(steps, ndisp);
    /* Step B: d0 after the first RCAS pass (the chain's last kernel without one), d1 after D5 */
    const uint32_t d0_at = dof ? ((dof & WD_RC1) ? wd_after(steps, ndisp, WD_S_RC1) : m_at) : 0u;
    const uint32_t d1_at = dof ? wd_after(steps, ndisp, WD_S_DOF) : 0u;
    uint32_t q_d0 = 0, q_d1 = 0;
    for (uint32_t p = 0; p + 17u <= n;)
    {
        if (!f4_is_barrier(body + p))
        {
            p++;
            continue;
        }
        uint32_t *const b = body + p;
        if (found == 0)
        {
            w9 = b[9];
            w16 = b[16];
        }
        const uint32_t v = ++g_f4.fence_val;
        b[3] = b[10] = (uint32_t)fence;
        b[4] = b[11] = (uint32_t)(fence >> 32);
        b[5] = b[12] = v;
        found++;
        p += 17u;
        if (rcas && found == m_at)
            q_rcas = p; /* F4l: right after the chain's last kernel's barrier - the RCAS dispatch's packets follow
                         * (WindyFilm 5a / 5b: the halation passes', the grain template's, then RCAS's: the stamp times
                         * them all). B1: the place from the list - before it the count took any grain off, so with
                         * Even / Lab grain (no template dispatch) the stamp sat one barrier early, inside the chain */
        if (dof && found == d0_at)
            q_d0 = p;
        if (dof && found == d1_at)
            q_d1 = p;
    }
    if (found != (uint32_t)ndisp)
    {
        /* ps5vk's in-stream barrier is off, or not the packets this code knows: without them the kernels would read
         * each other's unfinished work */
        if (!g_f4.said_barriers)
            F4L("block %llu: %u in-stream barriers found in %u words, %d expected - FSR4 is off for this session\n",
                (unsigned long long)seq, found, n, ndisp);
        g_f4.said_barriers = true;
        g_f4.dead = true;
        return false;
    }
    /* F4l: a timestamp between the chain's last kernel (its barrier waits for it: the stamp is when it is done) and
     * the RCAS dispatch; the block is copied whole into the game's buffer, so a packet between two whole packets is
     * safe (the barriers above hold their fence's address and value, nothing points inside the block) */
    const auto put_ts = [&](uint32_t w, volatile uint64_t *where) {
        memmove(body + w + 8u, body + w, (size_t)(n - w) * 4u);
        const uint64_t at = (uint64_t)(uintptr_t)where;
        uint32_t *const q = body + w;
        q[0] = k_f4_ts_packet[0];
        q[1] = k_f4_ts_packet[1];
        q[2] = k_f4_ts_packet[2];
        q[3] = (uint32_t)at;
        q[4] = (uint32_t)(at >> 32);
        q[5] = q[6] = q[7] = 0u;
        n += 8u;
    };
    /* Step B: d1 then d0, from the back so the places in front stay right (d1 may be the end: D5 the last dispatch);
     * with no first pass d0 and the RCAS stamp share a place: d0 goes in first, so the RCAS stamp lands in front of it */
    if (mid && dof && q_d0 > 0 && q_d1 > q_d0 && q_d1 <= n)
    {
        put_ts(q_d1, f4_ts_dof(i, 1));
        put_ts(q_d0, f4_ts_dof(i, 0));
    }
    else
        q_d0 = q_d1 = 0;
    if (mid && q_rcas > 0 && q_rcas < n)
        put_ts(q_rcas, f4_ts_rcas(i));
    else
        q_rcas = 0;
    /* in front: a timestamp, then a barrier - all the game recorded before this (its TAA) is done and in memory */
    uint32_t *h = s.buf;
    for (int t = 0; t < 2; t++)
    {
        uint32_t *const q = t == 0 ? h : body + n;
        if (ts)
        {
            const uint64_t at = (uint64_t)(uintptr_t)f4_ts(i, (uint32_t)t);
            q[0] = k_f4_ts_packet[0];
            q[1] = k_f4_ts_packet[1];
            q[2] = k_f4_ts_packet[2];
            q[3] = (uint32_t)at;
            q[4] = (uint32_t)(at >> 32);
            q[5] = q[6] = q[7] = 0u;
        }
        else
            for (int j = 0; j < 8; j++)
                q[j] = F4_NOP1;
    }
    h += 8;
    h[0] = 0xc0064900u;
    h[1] = 0x0000c52du;
    h[2] = 0x20000000u;
    h[3] = h[10] = (uint32_t)fence;
    h[4] = h[11] = (uint32_t)(fence >> 32);
    h[5] = h[12] = v0;
    h[6] = h[7] = 0u;
    h[8] = 0xc0079300u;
    h[9] = w9;
    h[13] = 0u;
    h[14] = h[15] = UINT32_MAX;
    h[16] = w16;
    s.words = F4_HEAD + n + F4_TAIL;
    s.key = K;
    s.var = g_f4.var;
    s.build = g_f4.build_id;
    s.ubo = g_f4.ubo_map[i];
    s.seq = seq;
    s.rcas = rcas;
    s.grain = grain;
    s.dof = dof;
    s.lens = lens_now;
    s.dof_e2 = -1.0f, s.dof_ty = 0.0f; /* G6: no DOF slices built - the render thread leaves them */
    s.taa = taa;
    s.pass = pass;
    if (taa)
    {
        /* FILM-TAA cost review (FABLE-FILM-TAA-COST.md "do now" 2): one worker line per change of a TAA-film block's
         * plan - what the GPU runs (the 15 s stamps time it). FSR4 blocks never come here */
        static uint32_t said_plan = 0xffffffffu;
        const uint32_t plan = (uint32_t)ndisp | (pass ? 1u : 0u) << 7 | (uint32_t)(nhal & 31) << 8 | (gtile ? 1u : 0u) << 13 |
                              (dof & 0xffu) << 14 | (rcas ? 1u : 0u) << 22 | (K.oh & 0x1fffu) << 23;
        if (plan != said_plan)
        {
            said_plan = plan;
            F4L("FILM-TAA plan: %d dispatches, copy %s, halation %d, grain template %s, DOF 0x%x, last pass %s, at "
                "%ux%u\n",
                ndisp, pass ? "yes" : "no", nhal, gtile ? "yes" : "no", (unsigned)dof, rcas ? "yes" : "no", K.ow, K.oh);
        }
    }
    if (dof && g_f4.dofp_map)
    {
        /* Step B: the six dispatches' constants into this block's slices (wd_dof.h wd_k_make; f4_dofa's mode in c.x);
         * the render thread adds the live words at the insert */
        const wd_rows &r = g_wd_rows;
        wd_k_in in = {};
        in.W = K.ow, in.H = K.oh, in.RW = K.lw, in.RH = K.lh;
        in.scale_pct = (uint32_t)r.scale, in.stop_row = (uint32_t)r.stop;
        in.lens = lword != 0u;
        in.lens_own = (float)__atomic_load_n(&g_f4_lens_own, __ATOMIC_ACQUIRE) * 1e-3f;
        const int lh = __atomic_load_n(&g_f4_lens_half, __ATOMIC_ACQUIRE); /* once: the curves' and the map's half */
        in.lens_base = lh ? 384u : 0u;
        in.map = in.lens && g_f4.dofm_ok && r.map != 0 &&
                 ((__atomic_load_n(&g_f4_lens_mapbits, __ATOMIC_ACQUIRE) >> lh) & 1) != 0; /* dofmap 2: WD_F_MAP */
        in.squeeze = in.lens ? (float)__atomic_load_n(&g_f4_lens_ana, __ATOMIC_ACQUIRE) * 0.01f : 1.0f;
        in.tan_y = (float)r.tany * 1e-3f, in.znear = r.zn, in.zfar = r.zf, in.not_inverted = r.inv == 0;
        in.reads = (uint32_t)r.reads, in.boostat_pct = (uint32_t)r.boostat;
        /* trioplan 3: the row's boost, at least the lens's own (0 for the owner's lenses: the row's as before) */
        in.boost_pct = wd_boost_pct(r.boost, in.lens ? __atomic_load_n(&g_f4_lens_boost, __ATOMIC_ACQUIRE) : 0);
        in.focus_cm = r.focus, in.tint = r.tint != 0;
        wd_k k;
        wd_k_make(in, dl, &k);
        uint8_t *const base = (uint8_t *)g_f4.dofp_map + (size_t)i * WD_NSLICE * WD_SLICE;
        for (uint32_t q = 0; q < WD_NDOF; q++)
        {
            k.c[0] = q < 3u ? q : 0u; /* f4_dofa: 0 the focus, 1 the circles, 2 the tiles; the others read no mode */
            memcpy(base + (size_t)q * WD_SLICE, &k, sizeof(k));
        }
        ps5vk_flush_cpu_cache(base, WD_NDOF * WD_SLICE);
        s.dof_e2 = k.e[2];                   /* G6: COCS as built; the render thread rescales it to the live tan */
        s.dof_ty = r.tany ? 0.0f : WD_TAN_Y; /* ... unless the hidden file gave the tan (it wins) */
        static int said_key[16];
        static bool said_any = false;
        const int key[16] = {(int)dof, (int)K.ow, (int)K.oh, r.row, r.scale, r.stop, r.focus, (int)in.boost_pct, r.boostat,
                             r.reads, r.tany, (int)(r.zn * 1000.0f), (int)r.zf,
                             r.inv | r.tint << 1 | (in.lens ? 4 : 0) | (half ? 8 : 0) | (in.map ? 16 : 0),
                             nhal, (int)(in.lens_own * 1000.0f)};
        if (!said_any || memcmp(key, said_key, sizeof(key)) != 0)
        {
            said_any = true;
            memcpy(said_key, key, sizeof(key));
            char fs[48];
            if (r.focus == 0)
                snprintf(fs, sizeof(fs), "AUTO");
            else if (r.focus == -1)
                snprintf(fs, sizeof(fs), "THE CHARACTER (%s)", __atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1
                                                                     ? "read at each insert, AUTO when not found"
                                                                     : "no source this build: AUTO");
            else
                snprintf(fs, sizeof(fs), "%.2f m (fixed)", (double)r.focus * 0.01);
            F4L("dof: ON - output %ux%u, a %s %ux%u, %u of %u words | stop f/%.2f (%s), scale %.2f, COCS %.4f, "
                "largest circle %.1f, reads %d (cap %u) | focus %s | planes %.3g / %.6g %s, tan_y %.3f%s | passes: "
                "first RCAS %s, last RCAS %s, halation %d | lens %s, bokeh: %s, debug tint %s\n",
                K.ow, K.oh, half ? "half" : "quarter", dl.W4, dl.H4, dl.words,
                half ? g_f4.dofh_words : wf_hbytes_max() / 4u, (double)wd_stop(in.stop_row, in.lens, in.lens_own),
                r.stop == 0 ? "as the lens" : "the row", (double)r.scale * 0.01, (double)k.e[2], (double)k.e[3], r.reads,
                k.c[2], fs, (double)(r.zn > 0.0f ? r.zn : WD_ZNEAR), (double)(r.zf > 0.0f ? r.zf : WD_ZFAR),
                r.inv ? "inverted" : "NOT inverted", (double)(r.tany ? (float)r.tany * 1e-3f : WD_TAN_Y),
                r.tany ? " (the hidden file)" : " (COCS x (it / the live tan)^2 at each insert: the fov: line)",
                (dof & WD_RC1) ? "yes" : "no", (dof & WD_RC2) ? "yes" : "no", nhal,
                in.lens ? "yes (its edge blur, the depth read where it bends)" : "no",
                in.map                               ? "the lens's map"
                : !in.lens                           ? "round"
                : !g_f4.dofm_ok                      ? "round (no room for the map this session)"
                : r.map == 0                         ? "round (" WD_FLAG_MAP " 0)"
                                                     : "round (the lens has no map)",
                r.tint ? "ON" : "off");
        }
    }
    /* WindyFilm 5a: the template's constants for this block (this stock, the gauge's pitch at this output width) into
     * its UBO here on the worker - the render thread only writes the word (apply flushes all F4_UBO_BYTES) */
    s.gword = grain ? f4_grain_word() : 0u;
    /* WindyFilm 5b: the halation passes' UBO slices for this block (the render thread only sets the word's bit 8) */
    s.hal = nhal ? hp.ran : 0u;
    s.lab = nhal ? wf_hlab_word(hp) : 0u;
    /* Wrap's strength x 32: FILM3's Halation strength row (0.25..3 -> 8..96; 1 = 32, the PC's default), its K_WRAP */
    s.wrap = nhal ? wf_hwrap_word(hp, (uint32_t)(32.0f * wf_hstr_of(hword) + 0.5f)) : 0u;
    {
        /* FILM3: the mist - ran, K x 100, Black */
        const int mi = wf_mist_of(hword);
        s.mist = nhal && (hp.ran & 16u) ? 0x4000u | (uint32_t)(wf_mist_k(mi) * 100.0f + 0.5f) << 24 | (mi > 4 ? 0x80000000u : 0u)
                                        : 0u;
        static uint32_t said_nw = 0;
        if ((hword >> 20 & 1u) && !(hp.ran & 64u) && K.ow != said_nw) /* an output wider than 6 553 px, or no room */
        {
            said_nw = K.ow;
            F4L("WindyFilm: Halation WRAP NOT made at %ux%u: its blur (sigma %.1f px) is over 6 texels at 1/8, or its "
                "passes do not fit\n",
                K.ow, K.oh, (double)hp.wsig);
        }
    }
    s.soft = nhal && (hp.ran & 128u); /* softlens: the render thread writes fxa.w only then */
    if (nhal && g_f4.halp_map)
    {
        uint8_t *const base = (uint8_t *)g_f4.halp_map + (size_t)i * WF_HMAXPASS * WF_HPSTRIDE;
        for (int q = 0; q < nhal; q++)
            memcpy(base + (size_t)q * WF_HPSTRIDE, &hp.p[q], sizeof(wf_hpass));
        ps5vk_flush_cpu_cache(base, WF_HMAXPASS * WF_HPSTRIDE);
        static uint32_t said_hw = 0, said_ow = 0;
        if (hword != said_hw || K.ow != said_ow)
        {
            said_hw = hword, said_ow = K.ow;
            char at[96];
            int o = 0;
            for (int b = 0; b < 7; b++)
                o += snprintf(at + o, sizeof(at) - (size_t)o, " %d", hp.lv[b]);
            if (hword == 0u) /* softlens: lens softness's passes alone - its own line below */
                ;
            else if (hp.ran & 64u) /* Halation Wrap (LENSFX 7.2): its mask's level and blur */
                F4L("WindyFilm: block %llu: halation %s (%s), streak %s: %d passes at %ux%u; the mask blurred at 1/%u, "
                    "sigma %.1f px (%.2f texels), strength x %u / 32%s - their time is in the last dispatch's\n",
                    (unsigned long long)seq, WF_HAL_NAMES[wf_hhal_of(hword)],
                    WF_GAUGE_NAMES[__atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE) & 3],
                    WL_STREAK_NAMES[wf_hstreak_of(hword)], nhal, K.ow, K.oh, 4u << hp.wlv, (double)hp.wsig,
                    (double)(hp.wsig / (float)(4u << hp.wlv)), s.wrap >> 16 & 255u,
                    (hword >> 4 & 3u) && !(hp.ran & 2u) ? " (the streak NOT made: the output too small)" : "");
            else if (hp.ran & 12u) /* 5e: Lab's stage - its own levels */
            {
                o = 0;
                for (int b = 0; b < hp.lbn && b < 6; b++)
                    o += snprintf(at + o, sizeof(at) - (size_t)o, " L%d %.2f", hp.llv[b], (double)hp.lsig[b]);
                F4L("WindyFilm: block %llu: Lab - halation %s %d %% + bloom %s (%s, %s), streak %s: %d passes at %ux%u; the "
                    "bloom's blurs%s (to 1/%u, ease %.3f), the halo near L%d %.2f, far L%d %.2f (-2 none)%s - their time is "
                    "in the last dispatch's\n",
                    (unsigned long long)seq, WF_HAL_NAMES[wf_hhal_of(hword)], WF_HSTR_PCT[wf_hstr_idx(hword)],
                    WF_BLOOM_NAMES[f4_bloom_of(hword)], WF_GSTOCK_NAMES[f4_fx_stock()],
                    WF_GAUGE_NAMES[__atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE) & 3],
                    WL_STREAK_NAMES[wf_hstreak_of(hword)], nhal, K.ow, K.oh, hp.lbn ? at : " none", 4u << hp.ltop,
                    (double)hp.lease, hp.lnear, (double)hp.lsn, hp.lfar, (double)hp.lsf,
                    (hword >> 4 & 3u) && !(hp.ran & 2u) ? " (the streak NOT made: the output too small)" : "");
            }
            else
            F4L("WindyFilm: block %llu: halation %s %d %% + bloom %s (%s, %s), streak %s %s %d %%: %d passes at %ux%u, levels "
                "1/4..1/%u, the bases at levels%s (-1 the drive itself, -2 none), the streak's %u levels%s%s - their time "
                "is in the last dispatch's\n",
                (unsigned long long)seq, WF_HAL_NAMES[wf_hhal_of(hword)], WF_HSTR_PCT[wf_hstr_idx(hword)],
                WF_BLOOM_NAMES[f4_bloom_of(hword)], WF_GSTOCK_NAMES[f4_fx_stock()],
                WF_GAUGE_NAMES[__atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE) & 3], WL_STREAK_NAMES[wf_hstreak_of(hword)],
                WL_SCOL_NAMES[(hword >> 6 & 3u) < WL_NSCOL ? (hword >> 6 & 3u) : 0u],
                WF_SSTR_PCT[(hword >> 8 & 7u) < WF_NSSTR ? (hword >> 8 & 7u) : WF_SSTR_DEF], nhal, K.ow, K.oh, 4u << hp.top,
                at, hp.sn, (hp.ran & 32u) ? ", the flare's 4 copies" : "",
                (hword >> 4 & 3u) && !(hp.ran & 2u) ? " (NOT made: the output too small)" : "");
            if (wf_mist_of(hword) != 0) /* FILM3: the mist's own line */
            {
                char ml[64];
                int mo = 0;
                for (int b = 0; b < hp.mn && b < 3; b++)
                    mo += snprintf(ml + mo, sizeof(ml) - (size_t)mo, " L%d %.2f", hp.mlv[b], (double)hp.msig[b]);
                F4L("WindyFilm: block %llu: mist %s (K %.2f)%s: its Gaussians at%s, to 1/%u; %d passes in all\n",
                    (unsigned long long)seq, f4_mist_name(wf_mist_of(hword)), (double)wf_mist_k(wf_mist_of(hword)),
                    (hp.ran & 16u) ? "" : " NOT made (no room in temp B or past WF_HMAXPASS)", hp.mn ? ml : " none",
                    4u << hp.mtop, nhal);
            }
        }
    }
    {
        /* softlens: lens softness's own line, at a change of its state (or of the output's width while made) */
        static int said_sf = 0;
        static uint32_t said_sw = 0;
        const int sf = !wx_soft(fxq) || !last ? 0 : !hset ? 4 : wf_mist_of(hword) != 0 ? 3 : s.soft ? 1 : 2;
        if (sf != said_sf || (sf == 1 && K.ow != said_sw))
        {
            said_sf = sf, said_sw = K.ow;
            if (sf == 1)
                F4L("lens softness: block %llu: %.2f, its Gaussian at L1 %.2f texels (sigma %.1f px at %ux%u), 3 passes of "
                    "%d - its time is in the last dispatch's\n",
                    (unsigned long long)seq, (double)fxq[3], (double)hp.ssig, (double)(WF_SOFT_SIGMA * (float)K.ow), K.ow,
                    K.oh, nhal);
            else if (sf == 2)
                F4L("lens softness: block %llu: NOT made (no room in temp B or past WF_HMAXPASS)\n", (unsigned long long)seq);
            else if (sf == 3)
                F4L("lens softness: block %llu: not with the mist (the mist runs in its place, as on the PC)\n",
                    (unsigned long long)seq);
            else if (sf == 4)
                F4L("lens softness: block %llu: none - no levels' room or halation kernel this session (the film pack)\n",
                    (unsigned long long)seq);
            else
                F4L("lens softness: OFF (the blocks from now on)\n");
        }
    }
    if (s.gword != 0u && s.ubo && wf_gkind(s.gword) == WF_GKIND_TONE)
    {
        const wf_gtemplate gt = wf_gtemplate_at((int)(s.gword >> 2 & 3u), wf_gpitch((int)(s.gword >> 5 & 3u), K.ow));
        memcpy((uint8_t *)s.ubo + 128, &gt, sizeof(gt));
    }
    else if (s.gword != 0u && s.ubo && wf_gkind(s.gword) == WF_GKIND_LAB)
    {
        /* WindyFilm 5d: Lab's numbers at this gauge and output width (wf_grain.h wf_glab_at; the template's bytes) */
        /* labtile: with this block's template dispatch (gtile: its plan above) the period and the baked flag in the nt
         * word - f4_grain.comp bakes the noise, f4_rcas.comp reads it; without, the numbers as before */
        const wf_glab gl0 = wf_glab_at((int)(s.gword >> 5 & 3u), K.ow);
        const wf_glab gl = labtile && gtile ? wf_glab_baked(gl0) : gl0;
        memcpy((uint8_t *)s.ubo + 128, &gl, sizeof(gl));
        static uint32_t said_lw = 0, said_lg = 0, said_lt = 0xffffffffu;
        if (K.ow != said_lw || (s.gword >> 5 & 3u) != said_lg || (gl.nt & WF_GLAB_BAKED) != said_lt)
        {
            said_lw = K.ow, said_lg = s.gword >> 5 & 3u, said_lt = gl.nt & WF_GLAB_BAKED;
            F4L("WindyFilm: Lab grain at %ux%u, %s: cell %.3f px, %.2f levels a unit, clump taps %u (%.4f %.4f %.4f %.4f), "
                "zones %u/%u/%u %%, chroma %u %%%s; noise %s\n",
                K.ow, K.oh, WF_GAUGE_NAMES[said_lg], gl.cell, gl.amount, (gl.nt & WF_GLAB_NT) + 1u, gl.taps[0], gl.taps[1],
                gl.taps[2], gl.taps[3], gl.zones & 255u, gl.zones >> 8 & 255u, gl.zones >> 16 & 255u, gl.zones >> 24,
                gl0.nt > 1u || gl0.cell < 2.0f * (float)gl0.nt ? " - the clump cut to 3 taps (labbake's kernel)" : "",
                (gl.nt & WF_GLAB_BAKED) ? "baked into the template once a frame (labtile)"
                : __atomic_load_n(&g_f4_labtile_off, __ATOMIC_ACQUIRE) ? "per pixel (" F4_FLAG_LABTILE_OFF ")"
                : wf_glab_period(gl0) == 0u ? "per pixel (its period does not divide the template)"
                                            : "per pixel (no template dispatch in this block)");
        }
    }
    else if (s.gword != 0u && s.ubo && (s.gword & WF_GHL_BIT) != 0u)
    {
        /* film_grain_highlights (Even words only carry the flag): the fade at byte 128 (wf_grain.glsl gx0.x) */
        const float fade = wf_ghl_fade(__atomic_load_n(&g_f4_grain_hl, __ATOMIC_ACQUIRE));
        memcpy((uint8_t *)s.ubo + 128, &fade, sizeof(fade));
    }
    __atomic_store_n(&s.state, F4S_READY, __ATOMIC_RELEASE);
    static bool said_dofb = false;
    if (dof && !said_dofb)
    {
        said_dofb = true;
        F4L("block %llu: %u words (%d dispatches, %u barriers), DOF yes: first RCAS %s, D1 %u x %u groups, D2 %u x %u, D5 "
            "%u x %u, halation %d, last RCAS %s; stamps %s\n",
            (unsigned long long)seq, s.words, ndisp, found + 1u, (dof & WD_RC1) ? "yes" : "no", (dl.W4 + 7u) / 8u,
            (dl.H4 + 7u) / 8u, (dl.TW + 7u) / 8u, (dl.TH + 7u) / 8u, (K.ow + 7u) / 8u, (K.oh + 7u) / 8u, nhal,
            (dof & WD_RC2) ? "yes" : "no", q_d1 ? "d0 and d1 in" : "off");
    }
    if (rcas && !g_f4.said_rcas)
    {
        g_f4.said_rcas = true;
        F4L("block %llu: %u words (%d dispatches, %u barriers), RCAS yes: %u x %u groups, reads the history %ux%u, "
            "timestamp %s (sharpness %s, color %s, film %d, lens %d)\n",
            (unsigned long long)seq, s.words, ndisp, found + 1u, (K.ow + 7u) / 8u, (K.oh + 7u) / 8u, K.ow, K.oh,
            q_rcas ? "in front of it" : "off", k_f4_sharp_name[f4_sharp_now()], k_f4_color_name[f4_color_now()],
            __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_lens_on, __ATOMIC_ACQUIRE));
    }
    if (!g_f4.said_first)
    {
        g_f4.said_first = true;
        F4L("block %llu: %u words (%d dispatches, %u barriers on our fence %p from value %u, wait word %08x poll %u, "
            "timestamps %s)\n",
            (unsigned long long)seq, s.words, ndisp, found + 1u, (void *)f4_fence(), v0, w9, w16, ts ? "on" : "off");
    }
    return true;
}
/* keep up to 2 blocks ahead of the game */
static void f4_fill(uint64_t call, const f4_key &K0)
{
    for (int n = 0; n < 2 && !g_f4.dead; n++)
    {
        const uint64_t use = __atomic_load_n(&g_f4_use, __ATOMIC_ACQUIRE), built = g_f4_built;
        if (built + 1u >= use + 2u)
            return;
        const uint64_t target = g_f4.next_call > call ? g_f4.next_call : call + 1u;
        f4_key K;
        f4_predict(call, target, &K);
        (void)K0;
        /* FILM-TAA: TAA-film blocks while the worker says so (a lent FSR4 chain or the TAA variant) */
        const bool taa = __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE) >= 0;
        if (!(g_f4.var == F4_VAR_TAA ? f4_key_taa_ok(K) : f4_key_ok(K, f4_var_tab[g_f4.var])))
        {
            g_f4c.key_bad++;
            if (!g_f4.said_key)
            {
                g_f4.said_key = true;
                static const char *const nm[4] = {"colour", "depth", "motion", "TAA out"};
                F4L("the game's images are not what the chain %s is made for (render %ux%u output %ux%u) - no block "
                    "(said once):\n",
                    f4_V(g_f4.var).name, K.lw, K.lh, K.ow, K.oh);
                for (int i = 0; i < 4; i++)
                    F4L("    %-7s fmt %u | %08x %08x %08x %08x %08x %08x %08x %08x\n", nm[i], (K.w[i][1] >> 20) & 0x1ffu,
                        K.w[i][0], K.w[i][1], K.w[i][2], K.w[i][3], K.w[i][4], K.w[i][5], K.w[i][6], K.w[i][7]);
            }
            return;
        }
        const uint64_t seq = built + 1u;
        if (!f4_build_slot(seq, K, taa))
        {
            g_f4c.build_fails++;
            return;
        }
        g_f4.next_call = target + 1u;
        g_f4c.builds++;
        __atomic_store_n(&g_f4_built, seq, __ATOMIC_RELEASE);
    }
}

/* F4d, for the menu (menu.inc, any thread; the table is constant): is there a chain of `family` (0 FSR4, 1 FSR4 FULL,
 * -1 either) for this size pair */
static bool f4_has_pair(int family, uint32_t lw, uint32_t lh, uint32_t ow, uint32_t oh)
{
    for (int v = 0; v < F4_NVAR; v++)
        if ((family < 0 || f4_var_tab[v].family == family) && f4_var_tab[v].lw == lw && f4_var_tab[v].lh == lh &&
            f4_var_tab[v].ow == ow && f4_var_tab[v].oh == oh && !g_f4.left_out[v])
            return true;
    return false;
}
/* ... and the family's pairs into one output as one help line, from the table: "FSR4: 1080/1116/1188/1260p → 1440p."
 * (the render heights rising). F4g: one output a line - the output running (out_h 2160: 4K, anything else: 1440p) -
 * since all of them no longer fit the help's width, and the line then names only what can run at this output.
 * Written once per family and output; the same bytes whoever writes them. */
/* F4j: a chain's render height the menu can reach at this launch - the launch render, or 1080 / 720 below it where the
 * Render row exists (a 1440p or 1080p launch); every height before the bring-up knows the launch */
static bool f4_pair_reachable(uint32_t lh)
{
    const uint32_t boot = g_ul_boot_rh;
    if (!__atomic_load_n(&g_ul_ready, __ATOMIC_ACQUIRE) || boot == 0u || lh == boot)
        return true;
    return (boot == 1440u || boot == 1080u) && lh < boot && (lh == 1080u || lh == 720u);
}
static const char *f4_pairs_text(int family, uint32_t out_h)
{
    static char text[2][2][96];
    static volatile int done[2][2] = {{0, 0}, {0, 0}};
    const int f = family ? 1 : 0, o = out_h == 2160u ? 1 : 0;
    if (__atomic_load_n(&done[f][o], __ATOMIC_ACQUIRE))
        return text[f][o];
    const uint32_t oh = o ? 2160u : 1440u;
    char t[96];
    /* F4m: the native AA pair (render = output) only while the line still fits the help's width (before the bring-up
     * every height is listed: 720/1080/1116/1188/1260/1440*p is 1079 px of the 848) */
    for (int skip_native = 0; skip_native < 2; skip_native++)
    {
        int n = snprintf(t, sizeof(t), "%s:", f ? "FSR4" : "FSR4-SOLIZ"); /* the menu's names (MD_UPS_NAMES) */
        uint32_t last_lh = 0;
        bool star = false;
        for (int k = 0; k < F4_NVAR && n < (int)sizeof(t) - 48; k++)
        {
            uint32_t lh = UINT32_MAX;
            int at = -1;
            for (int v = 0; v < F4_NVAR; v++)
                if (f4_var_tab[v].family == f && f4_var_tab[v].oh == oh && f4_var_tab[v].lh > last_lh &&
                    f4_var_tab[v].lh < lh && (!skip_native || !f4_native(f4_var_tab[v])) &&
                    f4_pair_reachable(f4_var_tab[v].lh)) /* F4j: only what this launch can reach (the text's width) */
                    lh = f4_var_tab[v].lh, at = v;
            if (lh == UINT32_MAX)
                break;
            const bool un = f4_untrained(f4_var_tab[at]); /* "720*" into 4K: above the student's 2.0x; "1440*": 1.0x */
            star = star || un;
            n += snprintf(t + n, sizeof(t) - (size_t)n, "%s%u%s", last_lh ? "/" : " ", lh, un ? "*" : "");
            last_lh = lh;
        }
        if (!last_lh)
            snprintf(t + n, sizeof(t) - (size_t)n, " no chain into %s.", o ? "4K" : "1440p");
        else
            snprintf(t + n, sizeof(t) - (size_t)n, "p → %s.%s", o ? "4K" : "1440p", star ? " *untrained ratio." : "");
        if (md_text_w(MF_HELP, t, 0.f) <= (float)(MD_W - 2 * MD_L))
            break;
    }
    memcpy(text[f][o], t, sizeof(t));
    if (__atomic_load_n(&g_ul_ready, __ATOMIC_ACQUIRE)) /* F4j: kept once the launch is known */
        __atomic_store_n(&done[f][o], 1, __ATOMIC_RELEASE);
    return text[f][o];
}
/* F4d: the render the game runs at = the launch profile it was patched with (native/one/patches.inc gp_res_profile),
 * unless the live render switch changed it since */
static void f4_log_profile(const char *when, uint32_t lw, uint32_t lh, uint32_t ow, uint32_t oh)
{
    const char *const prof = lw == 2560u && lh == 1440u   ? "QUALITY 1440P (the game's own)"
                             : lw == 2240u && lh == 1260u ? "BALANCED 1260P"
                             : lw == 2112u && lh == 1188u ? "FAST 1188P"
                             : lw == 1984u && lh == 1116u ? "PERF 1116P"
                             : lw == 1920u && lh == 1080u ? "PERF 1080P (or the live Render row)"
                             : lw == 1280u && lh == 720u  ? "PERF 720P (or the live Render row)"
                                                          : "none of the launch profiles";
    /* F4g: a launch profile without the launch upscale lowers the post chain with the render (patches.inc): the
     * game's upscaler then has the same size in and out, and there is no upscale step for FSR4 to replace */
    const char *const hint =
        !(lw == ow && lh == oh) ? ""
        : lw == 2560u ? " (render = output: FSR4 / FSR4 FULL run as native AA (F4m); GAME TAA is the game's plain "
                        "TAA)"
                      : " (render = output at launch: pick GAME TAA / FSR4 - the Output row raises the post chain to "
                        "1440p or 4K through the game's reset (F4j), or Game patches: Launch upscale TO 1440P for no "
                        "reset)";
    char s[640];
    snprintf(s, sizeof(s),
             "launch profile (%s): the game renders %ux%u, its upscaler's output is %ux%u - %s; launched at a render "
             "height of %u; chains for this pair: FSR4 %s, FSR4 FULL %s%s",
             when, lw, lh, ow, oh, prof, g_ul_boot_rh, f4_has_pair(0, lw, lh, ow, oh) ? "yes" : "NO",
             f4_has_pair(1, lw, lh, ow, oh) ? "yes" : "NO",
             hint);
    F4L("%s\n", s);
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4d: %s\n", s);
}

/* F4j: FSR4's reservation as it would be with its 4K pairs kept (f4_defer) - for the "4K beside Frame gen" line */
static uint64_t g_f4j_need_all = 0;
/* F4m: FSR4's reservation with its 1440p-output pairs only (f4_defer) - what it keeps beside a frame generator */
static uint64_t g_f4m_need_1440 = 0;
#if G6_FSR4_FG
/* F4s (fsr4_f4s.inc, included after this file): FSR3 beside FSR4, dry, and the FG block's timestamps */
static void f4s_start(void);   /* module start, after Frame gen READY: the switches and the crash guard */
static void f4s_poll(void);    /* twice a second on the worker: FSR3's build when its rules let it */
static bool f4s_holds_4k(void); /* Output 4K waits while FSR3 is still to be built at the session's start */
static const char *f4s_fz_ask(void); /* fsr4_f4k.inc's frame gen set on the diet store: the freeze capture (step 4) */
/* step 4: the generator of the frames shown (the worker, each block with a generated frame asked): 0 MOTION, 1 FSR3 -
 * the status line's eng= */
static volatile int g_f4s_eng = 0;
#if G6_FSR4_LSFG
/* F4t (fsr4_f4t.inc, G6_FSR4_LSFG=1): LSFG 3.1 beside FSR4 - g_f4s_eng 2 when its frames are shown */
static void f4t_start(void);    /* module start, after f4s_start: the switches and the crash guards */
static void f4t_poll(void);     /* twice a second on the worker, before f4s_poll: LSFG's build */
static bool f4t_holds_4k(void); /* Output 4K waits while LSFG is still to be built at the session's start */
#endif
/* ================================================================ F4i: MOTION frame generation x2 beside FSR4 */
/* The menu's Frame gen row (menu.inc, flag "f4-fg") asks for it at the next launch. Then, at module start:
 *  - FSR4's reservation leaves out the 4K-output pairs, and the Output row stays at 1440P: that memory goes to MOTION;
 *  - f4fg_build sizes one VMA pool exactly - the frame ring (3 x 32 MiB), two output images (2 x 32 MiB) and MOTION's
 *    buffers and images at its 1920x1080 ring (mvfg_spv_f4i.h, ~128 MiB), each as the driver sizes it, placed in the
 *    order they are made - and makes it only if the kernel has it with F4FG_HEADROOM left for the game (Fable's F4i
 *    design: 552 MiB free at a PERF 1080P launch, ~456 MiB for FSR4 + MOTION, ~96 MiB left);
 *  - the LSFG backend as a store only (patch_lsfg_store.py), then MOTION's 13 pipelines and its resources on the frame
 *    worker, every allocation into that pool; then g_f4fg_on: one generated frame a real frame at the most
 *    (loop_label_inline.inc), none in 40 -> 120.
 * Anything short of that: real frames only, as F4h, and the F4 log says why. */
#define F4FG_FLAG "/data/viceFx/ps5-fg-f4-fg"
#define F4FG_HEADROOM (80ull << 20) /* left free for the game after both pools (the kernel's free blocks, summed) */
#define F4FG_MARGIN (4ull << 20)    /* on top of the placed sizes */
static bool worker_run(void (*fn)(void *), void *arg, uint32_t timeout_ms); /* loop_label_inline.inc (below) */
static bool g_f4fg_asked = false; /* Frame gen ON at launch */
static VmaPool g_f4fg_pool = VK_NULL_HANDLE;
static uint64_t g_f4fg_pool_bytes = 0;
static uint64_t g_f4fg_need = 0; /* F4m: the pool f4fg_build sized (kept even when it then refused) */
static uint64_t g_f4fg_store_bytes = 0; /* F4n: the store's share of it (the frame ring + the output images, placed first) */
static bool g_f4fg_pool_kept = false;   /* F4n: MOTION failed and left resources in its pool (not given back) */
static uint64_t g_f4n_img2 = 0;         /* F4n: two RGBA16F 3840x2160 images as the driver sizes and places them */
#define F4N_NO_YIELD_FLAG "/data/viceFx/ps5-fg-f4n-no-yield" /* F4n off: Frame gen keeps the 4K pairs out, as F4m */

/* the kernel's free direct memory: the largest block (2 MiB aligned) and the free blocks summed walking up from 0 (a
 * lower bound, as f4_mem_report says). What the GAME has: the gfx-up fuse's baseline reads this one */
static void f4_kernel_free(uint64_t *big, uint64_t *sum)
{
    *big = *sum = 0;
    if (!sceKernelAvailableDirectMemorySize)
        return;
    const int64_t total = sceKernelGetDirectMemorySize();
    int64_t at = 0;
    size_t z = 0;
    if (sceKernelAvailableDirectMemorySize(0, total, 0x200000, &at, &z) == 0)
        *big = z;
    int blocks = 0;
    int64_t from = 0;
    while (blocks < 128 && from < total)
    {
        int64_t a2 = 0;
        size_t z2 = 0;
        if (sceKernelAvailableDirectMemorySize(from, total, 0x4000, &a2, &z2) != 0 || z2 == 0 || a2 < from)
            break;
        *sum += z2;
        blocks++;
        from = a2 + (int64_t)z2;
    }
}
/* the room for this module's own Vulkan memory, which every FSR4 / Frame gen / capture check sizes against: the kernel's
 * free memory on a base PS5 (f4_kernel_free), the device-memory pool's room where the driver has one (a Pro,
 * f4_pool_room - one bump run, so the largest block is the room itself). The rules on top (F4FG_HEADROOM's 80 MiB
 * kept, f5_pick.h's tiers) are unchanged; on a Pro the 80 MiB stay in the pool for the driver's later blocks. */
static void f4fg_free(uint64_t *big, uint64_t *sum)
{
    uint64_t room = 0;
    if (f4_pool_room(&room))
    {
        *big = *sum = room;
        return;
    }
    f4_kernel_free(big, sum);
}
static uint64_t f4fg_align(uint64_t v, uint64_t a)
{
    return a > 1u ? (v + a - 1u) / a * a : v;
}
/* one image as the driver sizes it (a throw-away image of the same create info, no memory bound), and one buffer */
static bool f4fg_req_image(VkDevice device, uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags usage, uint32_t mips,
                           VkMemoryRequirements *r, VkResult *rc_out = nullptr)
{
    VkImageCreateInfo ici = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent = {w, h, 1};
    ici.mipLevels = mips ? mips : 1u;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImage img = VK_NULL_HANDLE;
    const VkResult rc = vkCreateImage(device, &ici, nullptr, &img);
    if (rc_out)
        *rc_out = rc;
    if (rc != VK_SUCCESS || img == VK_NULL_HANDLE)
        return false;
    *r = {};
    vkGetImageMemoryRequirements(device, img, r);
    vkDestroyImage(device, img, nullptr);
    return true;
}
static bool f4fg_req_buffer(VkDevice device, uint64_t bytes, VkMemoryRequirements *r)
{
    VkBufferCreateInfo bci = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bci.size = bytes;
    bci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT; /* mvfg.inc fg_buffer */
    VkBuffer b = VK_NULL_HANDLE;
    if (vkCreateBuffer(device, &bci, nullptr, &b) != VK_SUCCESS || b == VK_NULL_HANDLE)
        return false;
    *r = {};
    vkGetBufferMemoryRequirements(device, b, r);
    vkDestroyBuffer(device, b, nullptr);
    return true;
}
/* placed at the next free byte past *at that its alignment and the buffer-image granularity allow; F4m: align_max,
 * when given, keeps the largest alignment the driver asked for */
static void f4fg_place_req(const VkMemoryRequirements &r, uint64_t gran, uint64_t *at, uint64_t *align_max)
{
    *at = f4fg_align(*at, r.alignment > gran ? r.alignment : gran) + r.size;
    if (align_max && r.alignment > *align_max)
        *align_max = r.alignment;
}
static void f4fg_refuse(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void f4fg_refuse(const char *fmt, ...)
{
    char s[600];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof(s), fmt, ap);
    va_end(ap);
    F4L("F4i: Frame gen NOT built: %s - real frames only this session (FSR4 as F4h)\n", s);
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4i: Frame gen NOT built: %s\n", s);
}
/* the Frame gen pool as the driver sizes it, everything in the order the store and mvfg_init make it: F4i's store (frame
 * ring 3 + outputs 2) and MOTION with two pyramids, or F4q's diet store (P - a storage image too - + one output) and one
 * pyramid, or F5's x3 store (diet with x3: P + two outputs by generation, two pyramids), or F5d's x4 store (P + three
 * outputs, f5_fg_layout's pyramids). outs / pyramids / share_l0: f5_pick.h f5_layout (f5_fg_layout gives the session's;
 * the placing is f5_fg_pool, host-tested). 0 when the driver refused a throw-away image or buffer.
 * F5d S0: the driver's own size of a pyramid's level 0 (the [CHUA DO] of THIET-KE-F5D-X4.md 4 - option B's exact MiB)
 * and of its levels 1..9, kept for f4fg_build's F5d line */
static VkMemoryRequirements g_f5d_l0 = {}; /* level 0 of a pyramid, as the last f4fg_size had it */
static uint64_t g_f5d_l19 = 0;             /* levels 1..9 of a pyramid, placed one after another */
static f5_fg_reqs g_f4w_q = {};            /* F4W S0: every part, as the last f4fg_size had them (frame: its `diet`) */
static uint64_t g_f4w_gran = 1;            /* and the buffer-image granularity */
static_assert(FG_LEVELS + 1 <= F5_FG_LEVELS_MAX, "f5_pick.h f5_fg_reqs holds every level of a pyramid");
static uint64_t f4fg_size(VkDevice device, VmaAllocator allocator, bool diet, uint32_t outs, uint32_t pyramids,
                          bool share_l0, uint64_t *store_out, uint64_t *motion_out, uint32_t parts = F5_PARTS_MOTION)
{
    VmaAllocatorInfo vai = {};
    vmaGetAllocatorInfo(allocator, &vai);
    VkPhysicalDeviceProperties pp = {};
    vkGetPhysicalDeviceProperties(vai.physicalDevice, &pp);
    const uint64_t gran = pp.limits.bufferImageGranularity ? pp.limits.bufferImageGranularity : 1u;
    const VkImageUsageFlags ring_use = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                       (diet ? VK_IMAGE_USAGE_STORAGE_BIT : 0u); /* patch_lsfg_store.py */
    const VkImageUsageFlags out_use = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                      VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const VkImageUsageFlags fg_use = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT; /* mvfg.inc fg_image */
    VkMemoryRequirements r = {};
    f5_fg_reqs q = {};
    auto take = [&](bool got, f5_req *to) {
        if (got)
            *to = f5_req{r.size, r.alignment};
        return got;
    };
    const uint64_t rn = (uint64_t)FG_RW * FG_RH;
    bool ok = take(f4fg_req_image(device, LSFG_W, LSFG_H, LSFG_FORMAT, ring_use, 1u, &r), &q.frame) &&
              take(f4fg_req_image(device, LSFG_W, LSFG_H, VK_FORMAT_R8G8B8A8_UNORM, out_use, 1u, &r), &q.out) &&
              take(f4fg_req_buffer(device, rn * 8u * 3u, &r), &q.snap) &&
              take(f4fg_req_buffer(device, rn * 4u * 2u, &r), &q.keys) &&
              take(f4fg_req_buffer(device, FG_TAGS_BYTES, &r), &q.tags) &&
              take(f4fg_req_buffer(device, FG_MASK_BYTES, &r), &q.masks) &&
              take(f4fg_req_image(device, FG_RW, FG_RH, VK_FORMAT_R16G16B16A16_SFLOAT, fg_use, 1u, &r), &q.dil);
    {
        uint32_t lw = FG_RW, lh = FG_RH;
        for (int l = 0; l <= FG_LEVELS && ok; l++)
        {
            if (l > 0)
                lw = (lw + 1u) / 2u, lh = (lh + 1u) / 2u;
            ok = take(f4fg_req_image(device, lw, lh, VK_FORMAT_R16G16B16A16_SFLOAT, fg_use, 1u, &r), &q.lvl[l]);
            if (ok && l == 0)
                g_f5d_l0 = r;
        }
        q.nlvl = FG_LEVELS + 1;
    }
    if (!ok)
        return 0;
    /* F4W S0: FSR3's share of the keys (the dry line's lean pools); refused, it stays 0 there and nothing else moves */
    if (take(f4fg_req_buffer(device, rn * 2u, &r), &q.keys23))
        (void)take(f4fg_req_buffer(device, rn * 3u, &r), &q.keys4);
    uint64_t at = 0;
    for (int l = 1; l <= FG_LEVELS; l++)
        f5_place(q.lvl[l], gran, &at);
    g_f5d_l19 = at;
    g_f4w_q = q; /* F4W S0: the parts as the driver sized them, for the F4i line and the dry layouts */
    g_f4w_gran = gran;
    const f5_layout lay = {diet ? 1u : 3u, outs, pyramids, share_l0};
    /* F4W S3: the parts placed - MOTION's whole block (f5_fg_pool, every session but an LSFG one), or LSFG's store
     * alone (F5_PARTS_LSFG: mvfg's tags only, mvfg.inc mvfg_init_store) */
    return f5_fg_pool_parts(&q, gran, lay, parts, F4FG_MARGIN, store_out, motion_out);
}
static uint64_t f4fg_size(VkDevice device, VmaAllocator allocator, const f5_layout &lay, uint64_t *store_out,
                          uint64_t *motion_out, uint32_t parts = F5_PARTS_MOTION)
{
    return f4fg_size(device, allocator, lay.frames == 1u, lay.outs, lay.pyramids, lay.share_l0, store_out, motion_out,
                     parts);
}

/* F4q 2 (THIET-KE-F4Q 2): at module start, before FSR4's reservation - does the diet store fit beside FSR4 with its 4K
 * pairs (all = that reservation)? The kernel's free sum K0 - all - pool >= F4FG_HEADROOM, and the largest block holds
 * each; 8 MiB short is taken from FSR4's 16 MiB margin (rung 2: its largest chain still has 8 left). True: *take is
 * FSR4's reservation. False (short, refused, or /data/viceFx/ps5-fg-f4q-ring3): F4n's layout (168 + 296, the store given for 4K) */
#define F4Q_RING3_FLAG "/data/viceFx/ps5-fg-f4q-ring3"
/* F5 (THIET-KE-F5-X3-FSR3.md S2): the menu's Frame gen row at ON X3 - the x3 layout, if the kernel has it: FSR4 with its
 * 1440p pairs only (n1440) + the diet store with two outputs and both pyramids, 80 MiB left for the game. Then Mode
 * 40 -> 120 carries two generated frames a real one (FSR3) and Output stays 1440P. Short: the layout this launch would
 * have had without the switch (the F4q line below says which). The rule itself is f5_pick.h's f5_tier (host-tested) */
#define F5_X3_FLAG "/data/viceFx/ps5-fg-f4-x3"
/* F5d (THIET-KE-F5D-X4.md S2): the menu's Frame gen row at ON X4 - the x4 layout, if the kernel has it: FSR4 with its
 * 1440p pairs only + the diet store with three outputs (f5_fg_layout's pyramids), 80 MiB left for the game; Output
 * stays 1440P (Output 4K is x2 only). Short: the x3 layout, then the layout this launch would have had without either
 * switch. The x4 layout is the x3 layout and more: g_f5_x3 is set with it, so everything x3 does (the 1440p pairs
 * only, Output held, Mode 40->120 with two) holds there too; g_f5_x4 adds the third output */
#define F5_X4_FLAG "/data/viceFx/ps5-fg-f4-x4"
static_assert(F5_HEADROOM == F4FG_HEADROOM, "f5_pick.h keeps the game's headroom of f4fg_build");
/* F4o (f5_pick.h f5_tier_one, f4o_pick.h): the Generator row's pick at launch - F5_ONE_* (fsr4_f4s.inc) */
static int f4o_launch_gen(void);
static const char *f4o_live_why(void); /* F4W S2: the legacy layout's switch at module start, or nullptr */
/* F4W S3: LSFG picked, its 4K layout asked - F8: unless /data/viceFx/ps5-fg-f4t-no4k (fsr4_f4t.inc; false without LSFG) */
static bool f4t_4k_asked(void);
static bool f4t_guard_asked(void); /* issue 29: the Guard over LSFG's frames - unless its launch switch is there */
/* F4W S3: an LSFG session's tier - FSR4's 4K pairs kept beside LSFG's store (F5_TIER_LSFG_4K: the Output row open;
 * g_f4o_lsfg stays false, the diet store's BOTH paths as MOTION's), or no layout fits the pick (F5_TIER_NONE: no frame
 * gen this session, never another generator's layout - f4fg_build refuses, f4n_after_fg (b) gives FSR4 its 4K pairs) */
static bool g_f4o_lsfg4k = false;
static bool g_f4o_nogen = false;
static void f4o_row_poll(void); /* f4_poll: when the Generator row last changed */
static const char *const F4O_GEN_NAME[3] = {"MOTION", "FSR3", "LSFG"};
/* F4W S0 (THIET-KE-F4W-ONE-GEN.md 1.3, 6.2): what one generator a session would leave the game, from this launch's own
 * sizes (the parts f4fg_size had the driver size, the kernel now): MOTION x2 beside FSR4's 4K pairs; FSR3 lean (no dilated
 * image, no level 0, its share of the keys) at x2 beside the 4K pairs, at x3 / x4 beside the 1440p pairs only / the 4K
 * pairs; LSFG's store alone beside the 1440p pairs only / the 4K pairs. A log line: nothing is decided by it */
static void f4w_dry_line(uint64_t sum, uint64_t all, uint64_t n1440)
{
    const f5_fg_reqs &q = g_f4w_q;
    if (q.frame.size == 0 || q.out.size == 0)
    {
        F4L("F4o: one generator a session, dry: no sizes (the driver refused a throw-away image or buffer)\n");
        return;
    }
    uint64_t s = 0, m = 0;
    const uint64_t g = g_f4w_gran;
    const uint64_t pm = f5_fg_pool_parts(&q, g, f5_fg_layout(true, false, false), F5_PARTS_MOTION, F4FG_MARGIN, &s, &m);
    const uint32_t pf = q.keys23.size && q.keys4.size ? (uint32_t)F5_PARTS_FSR3
                                                      : (uint32_t)((F5_PARTS_FSR3 & ~F5_P_KEYS_FSR3) | F5_P_KEYS);
    const uint64_t p2 = f5_fg_pool_parts(&q, g, f5_fg_layout(true, false, false), pf, F4FG_MARGIN, &s, &m);
    const uint64_t p3 = f5_fg_pool_parts(&q, g, f5_fg_layout(true, true, false), pf, F4FG_MARGIN, &s, &m);
    const uint64_t p4 = f5_fg_pool_parts(&q, g, f5_fg_layout(true, true, true), pf, F4FG_MARGIN, &s, &m);
    const uint64_t pl = f5_fg_pool_parts(&q, g, f5_fg_layout(true, false, false), F5_PARTS_LSFG, F4FG_MARGIN, &s, &m);
    const auto kept = [&](uint64_t fsr4, uint64_t pool) {
        return (double)((int64_t)sum - (int64_t)fsr4 - (int64_t)pool) / 1048576.0;
    };
    char c3[24] = "n/a", c4[24] = "n/a", cl[24] = "n/a"; /* no 1440p-output pair in this build's table */
    if (n1440)
    {
        snprintf(c3, sizeof(c3), "%.1f", kept(n1440, p3));
        snprintf(c4, sizeof(c4), "%.1f", kept(n1440, p4));
        snprintf(cl, sizeof(cl), "%.1f", kept(n1440, pl));
    }
    F4L("F4o: one generator a session, dry: MOTION x2 %.1f | FSR3 x2 %.1f, x3 %s / %.1f, x4 %s / %.1f | LSFG %s / %.1f MiB "
        "kept (%.0f wanted) - pools MOTION %.1f, FSR3 lean x2 %.1f, x3 %.1f, x4 %.1f%s, LSFG %.1f; FSR4 %.1f with its 4K "
        "pairs, %.1f with its 1440p pairs only; the kernel's %.1f (x / y: 1440p pairs only / 4K pairs)\n",
        kept(all, pm), kept(all, p2), c3, kept(all, p3), c4, kept(all, p4), cl, kept(all, pl),
        (double)F4FG_HEADROOM / 1048576.0, (double)pm / 1048576.0, (double)p2 / 1048576.0, (double)p3 / 1048576.0,
        (double)p4 / 1048576.0, q.keys4.size ? "" : " (keys not cut: their share was refused)", (double)pl / 1048576.0,
        (double)all / 1048576.0, (double)n1440 / 1048576.0, (double)sum / 1048576.0);
}
static bool f4q_diet_decide(VkDevice device, VmaAllocator allocator, uint64_t all, uint64_t n1440, uint64_t *take)
{
    uint64_t store = 0, motion = 0;
    const uint64_t pool = f4fg_size(device, allocator, f5_fg_layout(true, false, false), &store, &motion);
    uint64_t big = 0, sum = 0;
    f4fg_free(&big, &sum);
    const bool off = sw_on(F4Q_RING3_FLAG);
    /* F4o: one generator at a time - the layout for the Generator row's pick only: x3 / x4 are FSR3's */
    const int gen = f4o_launch_gen();
    /* F4W S2: one generator a session - that pick is this session's generator; the legacy layout (F4o's live row) only
     * with its switch or a measure that needs two generators built */
    const char *const live_why = f4o_live_why();
    g_f4o_live = live_why != nullptr;
    g_f4o_gen = gen;
    /* Mode 40->120 at launch asks for the x3 layout itself (f5_pick.h f5_mode_asks_x3) */
    const bool x3_mode = !off && !sw_on(F5_X3_FLAG) && !sw_on(F5_X4_FLAG) &&
                         f5_mode_asks_x3(sw_on("/data/viceFx/ps5-fg-patch-120hz"), sw_on("/data/viceFx/ps5-fg-gens0"),
                                         sw_on("/data/viceFx/ps5-fg-gens1"), sw_on("/data/viceFx/ps5-fg-patch-fps-unlock"),
                                         sw_on("/data/viceFx/ps5-fg-patch-fps-40"), sw_on("/data/viceFx/ps5-fg-patch-fps-full"),
                                         gen, sw_on("/data/viceFx/ps5-fg-output-4k"));
    if (x3_mode)
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: Mode 40->120 at launch: the x3 layout asked for it\n");
    const bool x4_flag = !off && sw_on(F5_X4_FLAG), x3_flag = x3_mode || (!off && sw_on(F5_X3_FLAG));
    const bool x4_asked = x4_flag && gen == F5_ONE_FSR3;
    const bool x3_asked = x3_flag && gen == F5_ONE_FSR3;
    const bool x3_try = x3_asked || x4_asked; /* ON X4 short falls to x3 */
    uint64_t store3 = 0, motion3 = 0, store4 = 0, motion4 = 0;
    const uint64_t pool3 = x3_try ? f4fg_size(device, allocator, f5_fg_layout(true, true, false), &store3, &motion3) : 0;
    const f5_layout lay4 = f5_fg_layout(true, true, true);
    const uint64_t pool4 = x4_asked ? f4fg_size(device, allocator, lay4, &store4, &motion4) : 0;
    /* the tier: x4 if asked and it fits, then x3 if asked (or x4 was) and it fits, else F4q's rule as it always was
     * (off: no diet pool to try) */
    bool passed = false;
    /* F4W S3: one generator a session - an LSFG pick sizes the pool for LSFG's store alone (no mvfg block: f5_pick.h
     * F5_PARTS_LSFG, the parts the driver sized above) and f5_tier_w tries FSR4's 4K pairs first with
     * /data/viceFx/ps5-fg-f4t-4k, then its 1440p pairs; neither fits: no frame gen this session, never MOTION's layout.
     * MOTION and FSR3 picks, and the legacy layout: f5_tier_one, to the byte (FSR3's lean pools are S4) */
    const bool lean = !g_f4o_live && gen == F5_ONE_LSFG;
    uint64_t store_l = 0, tags_l = 0;
    const uint64_t pool_l = lean && !off && pool ? f5_fg_pool_parts(&g_f4w_q, g_f4w_gran, f5_fg_layout(true, false, false),
                                                                   F5_PARTS_LSFG, F4FG_MARGIN, &store_l, &tags_l)
                                                 : 0;
    /* issue 29: ON X3 / ON X4 with LSFG picked - the same with two / three outputs, tried first (f5_tier_w) */
    uint64_t store_l3 = 0, store_l4 = 0;
    const uint64_t pool_l3 = pool_l && (x3_flag || x4_flag)
                                 ? f5_fg_pool_parts(&g_f4w_q, g_f4w_gran, f5_fg_layout(true, true, false), F5_PARTS_LSFG,
                                                    F4FG_MARGIN, &store_l3, &tags_l)
                                 : 0;
    const uint64_t pool_l4 = pool_l && x4_flag ? f5_fg_pool_parts(&g_f4w_q, g_f4w_gran, lay4, F5_PARTS_LSFG, F4FG_MARGIN,
                                                                  &store_l4, &tags_l)
                                               : 0;
    const bool l4k_asked = lean && f4t_4k_asked();
    int tier = F5_TIER_F4N;
    if (lean)
    {
        const f5_pools pp = {off ? 0 : pool, pool3, pool4, pool_l, pool_l3, pool_l4};
        const f5_asks aa = {x3_flag, x4_flag, l4k_asked};
        tier = f5_tier_w(sum, big, all, n1440, pp, aa, gen, &passed, take);
    }
    else
        tier = f5_tier_one(sum, big, all, n1440, off ? 0 : pool, pool3, pool4, x3_flag, x4_flag, gen, &passed, take);
    g_f5_x4 = f5_tier_outs(tier) == 3u; /* FSR3's, or LSFG's (issue 29) */
    g_f5_x3 = f5_tier_outs(tier) >= 2u;
    g_f4o_lsfg = tier == F5_TIER_LSFG;
    g_f4o_lsfg4k = tier == F5_TIER_LSFG_4K;
    g_f4o_nogen = lean && tier == F5_TIER_NONE;
    g_fg_nomotion = lean && f5_lsfg_tier(tier); /* mvfg.inc: mvfg_init makes LSFG's parts only */
    g_f5_x4_asked = x4_asked || (lean && x4_flag); /* F5d S7: the menu's ON X4 help (asked and short) */
    g_f5_x3_asked = x3_try || (lean && (x3_flag || x4_flag));
    if (g_f4o_live)
    {
        F4L("F4o: one generator at a time - the Generator row at launch: %s; the layout is sized for it alone (MOTION: x2; "
            "FSR3: x2 / x3 / x4 as asked; LSFG: FSR4's 1440p pairs + the x2 store). FSR3 and LSFG are built only while the "
            "row picks them, each freed when the row leaves it - F4W's legacy layout (%s): the row switches live\n",
            F4O_GEN_NAME[gen], live_why);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: legacy layout (%s): the Generator row switches live\n",
             live_why);
    }
    else
    {
        F4L("F4o: one generator a session - built for %s (the row at launch); the row's later picks apply at the next "
            "launch\n",
            F4O_GEN_NAME[gen]);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4o: one generator a session - built for %s (the row at launch); the row's later picks apply at the "
             "next launch\n",
             F4O_GEN_NAME[gen]);
    }
    f4w_dry_line(sum, all, n1440); /* F4W S0: the layouts one generator a session would have (a log line) */
    if (passed)
    {
        F4L("F4o: %s%s%s passed over: x3 / x4 are FSR3's (two / three generated frames a real one), the row is %s (one a "
            "block) - the x2 store (pool %.1f MiB) and the rule below\n",
            x3_flag ? F5_X3_FLAG : "", x3_flag && x4_flag ? " and " : "", x4_flag ? F5_X4_FLAG : "", F4O_GEN_NAME[gen],
            (double)pool / 1048576.0);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: x3 / x4 asked, the Generator is %s at launch: x2 layout\n",
             F4O_GEN_NAME[gen]);
    }
    if (lean)
    {
        /* F4W S3: the LSFG pick's layout (THIET-KE-F4W-ONE-GEN.md 2.1): FSR4 with its 4K pairs (LSFG_4K, asked) or its
         * 1440p pairs only + the store alone - or no frame gen this session */
        const bool k4 = tier == F5_TIER_LSFG_4K;
        const uint64_t fsr4 = k4 ? all : n1440;
        /* issue 29: the layout picked - its pool, store and outputs */
        const uint64_t pool_t = g_f5_x4 ? pool_l4 : g_f5_x3 ? pool_l3 : pool_l;
        const uint64_t store_t = g_f5_x4 ? store_l4 : g_f5_x3 ? store_l3 : store_l;
        const int64_t keptl = (int64_t)sum - (int64_t)fsr4 - (int64_t)pool_t;
        if (x3_flag || x4_flag)
        {
            char s4[64] = "", s3[64] = "";
            const auto said = [&](char *at, size_t n, const char *name, uint64_t p) {
                const int64_t kept = (int64_t)sum - (int64_t)n1440 - (int64_t)p;
                snprintf(at, n, "%s %.1f, kept %.1f; ", name, (double)p / 1048576.0, kept > 0 ? (double)kept / 1048576.0 : 0.0);
            };
            if (x4_flag)
                said(s4, sizeof(s4), "x4", pool_l4);
            said(s3, sizeof(s3), "x3", pool_l3);
            F4L("F5: LSFG x3 / x4 asked (%s): pools beside FSR4's 1440p pairs %.1f: %s%sof the kernel's %.1f (%.0f wanted) - "
                "%s\n",
                x4_flag ? F5_X4_FLAG : x3_mode ? "Mode 40->120" : F5_X3_FLAG, (double)n1440 / 1048576.0, s4, s3, (double)sum / 1048576.0,
                (double)F4FG_HEADROOM / 1048576.0,
                g_f5_x4              ? "X4: up to three generated frames a real one, Output held at 1440P"
                : g_f5_x3 && x4_flag ? "x4 SHORT: X3, up to two generated frames a real one, Output held at 1440P"
                : g_f5_x3            ? "X3: up to two generated frames a real one, Output held at 1440P"
                                     : "SHORT: LSFG x2");
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: LSFG x3 / x4 asked: %s\n",
                 g_f5_x4 ? "X4 layout" : g_f5_x3 && x4_flag ? "x4 SHORT, X3 layout" : g_f5_x3 ? "X3 layout" : "SHORT: x2");
        }
        const int64_t kept4 = (int64_t)sum - (int64_t)all - (int64_t)pool_l;
        if (g_f4o_nogen)
        {
            const int64_t short1 = (int64_t)F4FG_HEADROOM - keptl;
            F4L("F4o: LSFG at launch: no layout fits - FSR4 with its 1440p pairs only %.1f + pool %.1f (store %.1f, no mvfg "
                "block) of the kernel's %.1f (largest block %.1f): the game would keep %.1f (%.0f wanted; %s) - no frame gen "
                "this session: real frames only, FSR4 and Output 4K as without frame gen (one generator a session: never "
                "MOTION's layout in its place)\n",
                (double)n1440 / 1048576.0, (double)pool_l / 1048576.0, (double)store_l / 1048576.0,
                (double)sum / 1048576.0, (double)big / 1048576.0, keptl > 0 ? (double)keptl / 1048576.0 : 0.0,
                (double)F4FG_HEADROOM / 1048576.0,
                off      ? "OFF by " F4Q_RING3_FLAG ": no diet store"
                : !pool_l ? "the driver refused a throw-away image while sizing the store"
                : !n1440  ? "this build's table has no 1440p-output pair"
                : short1 > 0 ? "short of the game's 80"
                             : "the largest block");
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
                 "fsr4 F4o: LSFG at launch: no layout fits - no frame gen this session (real frames only)\n");
            return false; /* f4fg_build refuses (g_f4o_nogen); FSR4 takes its 4K pairs back (f4n_after_fg (b)) */
        }
        char why[160];
        if (k4)
            snprintf(why, sizeof(why), "LSFG: Output 4K open");
        else if (g_f5_x3)
            snprintf(why, sizeof(why), "LSFG x%d: Output held at 1440P (Frame gen ON for Output 4K, x2 there)", g_f5_x4 ? 4 : 3);
        else if (l4k_asked)
            snprintf(why, sizeof(why), "LSFG: Output held at 1440P (with the 4K pairs the game would keep %.1f)",
                     kept4 > 0 ? (double)kept4 / 1048576.0 : 0.0);
        else
            snprintf(why, sizeof(why), "LSFG: Output held at 1440P (/data/viceFx/ps5-fg-f4t-no4k), FSR4's 4K pairs (%.1f MiB) left "
                                       "free for LSFG's build and the game",
                     all > n1440 ? (double)(all - n1440) / 1048576.0 : 0.0);
        F4L("F4o: LSFG at launch: FSR4 %.1f + pool %.1f (store %.1f, no mvfg block: tags %.2f) of the kernel's %.1f "
            "(largest block %.1f): the game keeps %.1f (%.0f wanted) - %s\n",
            (double)fsr4 / 1048576.0, (double)pool_t / 1048576.0, (double)store_t / 1048576.0,
            (double)tags_l / 1048576.0, (double)sum / 1048576.0, (double)big / 1048576.0,
            keptl > 0 ? (double)keptl / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0, why);
        {
            /* issue 29: the character Guard over LSFG's frames - its snapshot and keys in the same pool when the game
             * keeps enough with them (f5_pick.h f5_lsfg_guard), after the layout was picked: it never changes that */
            uint64_t store_g = 0, parts_g = 0;
            const bool asked = f4t_guard_asked();
            const uint64_t pool_g = asked ? f5_fg_pool_parts(&g_f4w_q, g_f4w_gran, f5_fg_layout(true, g_f5_x3, g_f5_x4),
                                                             F5_PARTS_LSFG_GUARD, F4FG_MARGIN, &store_g, &parts_g)
                                          : 0;
            const int64_t keptg = (int64_t)sum - (int64_t)fsr4 - (int64_t)pool_g;
            g_fg_lguard_want = f5_lsfg_guard(sum, big, tier, fsr4, pool_g);
            F4L("F4o: LSFG's Guard (issue 29): %s - pool %.1f -> %.1f MiB (snapshot %.1f, keys %.1f, UI masks %.1f), the game would keep "
                "%.1f (%.0f wanted)\n",
                g_fg_lguard_want ? "YES" : asked ? "NO, not enough memory: LSFG without it" : "OFF by its switch",
                (double)pool_t / 1048576.0, (double)(asked ? pool_g : pool_t) / 1048576.0,
                (double)g_f4w_q.snap.size / 1048576.0, (double)g_f4w_q.keys.size / 1048576.0,
                (double)g_f4w_q.masks.size / 1048576.0, keptg > 0 ? (double)keptg / 1048576.0 : 0.0, (double)F5_GUARD_KEEP / 1048576.0);
        }
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4o: LSFG at launch: FSR4 %.1f + pool %.1f (store %.1f, no mvfg block): the game keeps %.1f - %s\n",
             (double)fsr4 / 1048576.0, (double)pool_t / 1048576.0, (double)store_t / 1048576.0,
             keptl > 0 ? (double)keptl / 1048576.0 : 0.0, k4 ? "Output 4K open" : "Output held at 1440P");
        return true; /* the diet store's paths: P and one output (x3 / x4: two / three), LSFG's store alone */
    }
    if (g_f4o_lsfg)
    {
        const int64_t keptl = (int64_t)sum - (int64_t)n1440 - (int64_t)pool;
        F4L("F4o: LSFG at launch: FSR4 with its 1440p pairs only %.1f + pool %.1f (store %.1f - previous frame 1 x %ux%u + "
            "output 1 x %ux%u; MOTION %.1f, one pyramid) of the kernel's %.1f (largest block %.1f): the game keeps %.1f "
            "(%.0f wanted) - LSFG: Output held at 1440P (LSFG runs there), FSR4's 4K pairs (%.1f MiB) left free for LSFG's "
            "build and the game\n",
            (double)n1440 / 1048576.0, (double)pool / 1048576.0, (double)store / 1048576.0, LSFG_W, LSFG_H, LSFG_W, LSFG_H,
            (double)motion / 1048576.0, (double)sum / 1048576.0, (double)big / 1048576.0,
            keptl > 0 ? (double)keptl / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0,
            all > n1440 ? (double)(all - n1440) / 1048576.0 : 0.0);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: LSFG layout (FSR4 1440p pairs + the x2 store)\n");
        return true; /* the diet store's paths, one output and one pyramid */
    }
    if (gen == F5_ONE_LSFG)
        F4L("F4o: LSFG at launch: FSR4's 1440p pairs + the x2 store do not fit (%s) - the x2 rule below, as MOTION\n",
            !pool ? "the diet store was refused or switched off" : !n1440 ? "no 1440p-output pair" : "the game's 80 MiB");
    if (x4_asked)
    {
        const int64_t kept4 = (int64_t)sum - (int64_t)n1440 - (int64_t)pool4;
        /* how much was missing: the game's 80 MiB, or the largest block */
        const int64_t short_sum = (int64_t)F4FG_HEADROOM - kept4;
        const int64_t short_big = (int64_t)(n1440 > pool4 ? n1440 : pool4) - (int64_t)big;
        const int64_t short4 = short_sum > short_big ? short_sum : short_big;
        char why[200];
        if (g_f5_x4)
            snprintf(why, sizeof(why), "X4: up to three generated frames a real one (FSR3), Output held at 1440P");
        else if (!pool4)
            snprintf(why, sizeof(why), "SHORT: the driver refused a throw-away image while sizing the x4 store - x3 next");
        else if (!n1440)
            snprintf(why, sizeof(why), "SHORT: this build's table has no 1440p-output pair - x3 next");
        else
            snprintf(why, sizeof(why), "SHORT by %.1f MiB (%s) - x3 next", short4 > 0 ? (double)short4 / 1048576.0 : 0.0,
                     short_sum >= short_big ? "the game's 80" : "the largest block");
        F4L("F5: x4 asked (" F5_X4_FLAG "): FSR4 with its 1440p pairs only %.1f + pool %.1f (store %.1f - previous frame "
            "1 x %ux%u + outputs %u x %ux%u; MOTION %.1f, %u pyramids%s) of the kernel's %.1f (largest block %.1f): the "
            "game would keep %.1f (%.0f wanted) - %s\n",
            (double)n1440 / 1048576.0, (double)pool4 / 1048576.0, (double)store4 / 1048576.0, LSFG_W, LSFG_H, lay4.outs,
            LSFG_W, LSFG_H, (double)motion4 / 1048576.0, lay4.pyramids, lay4.share_l0 ? ", level 0 shared" : "",
            (double)sum / 1048576.0, (double)big / 1048576.0, kept4 > 0 ? (double)kept4 / 1048576.0 : 0.0,
            (double)F4FG_HEADROOM / 1048576.0, why);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: x4 asked - %s\n",
             g_f5_x4 ? "X4 layout (FSR4 1440p pairs + the x4 store)" : "SHORT: x3 tried next");
        if (g_f5_x4)
            return true; /* the diet store's paths, with the second and third outputs and pyramids (level 0 shared) */
    }
    if (x3_try)
    {
        const int64_t kept3 = (int64_t)sum - (int64_t)n1440 - (int64_t)pool3;
        F4L("F5: %s: FSR4 with its 1440p pairs only %.1f + pool %.1f (store %.1f - previous frame "
            "1 x %ux%u + outputs 2 x %ux%u; MOTION %.1f, two pyramids) of the kernel's %.1f (largest block %.1f): the game "
            "would keep %.1f (%.0f wanted) - %s\n",
            x3_asked ? "x3 asked (" F5_X3_FLAG ")" : "x3 tried (x4 asked and short)", (double)n1440 / 1048576.0,
            (double)pool3 / 1048576.0, (double)store3 / 1048576.0, LSFG_W, LSFG_H, LSFG_W,
            LSFG_H, (double)motion3 / 1048576.0, (double)sum / 1048576.0, (double)big / 1048576.0,
            kept3 > 0 ? (double)kept3 / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0,
            g_f5_x3  ? "X3: two generated frames a real one in Mode 40->120 (FSR3), Output held at 1440P"
            : !pool3 ? "SHORT: the driver refused a throw-away image while sizing the x3 store - the layout below"
            : !n1440 ? "SHORT: this build's table has no 1440p-output pair - the layout below"
                     : "SHORT: the layout below (x2), as without the switch");
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: x3 %s - %s\n", x3_asked ? "asked" : "tried",
             g_f5_x3 ? "X3 layout (FSR4 1440p pairs + the x3 store)" : "SHORT: this launch's x2 layout");
        if (g_f5_x3)
            return true; /* the diet store's paths, with the second output and pyramid */
    }
    const char *v = "SHORT: Frame gen gives its store for 4K (F4n)";
    const bool ok = tier == F5_TIER_BOTH || tier == F5_TIER_BOTH_M8;
    if (off)
        v = "OFF by " F4Q_RING3_FLAG ": Frame gen gives its store for 4K (F4n)";
    else if (!pool)
        v = "SHORT: the driver refused a throw-away image while sizing the diet store - F4n's layout";
    else if (tier == F5_TIER_BOTH)
        v = "BOTH: Output 4K and Frame gen together";
    else if (tier == F5_TIER_BOTH_M8)
        v = "BOTH (margin 8): FSR4's margin 16 -> 8 MiB, Output 4K and Frame gen together";
    const int64_t kept = (int64_t)sum - (int64_t)*take - (int64_t)pool;
    F4L("F4q: 4K with Frame gen: FSR4 %.1f + pool %.1f (store %.1f - previous frame 1 x %ux%u + output 1 x %ux%u; MOTION "
        "%.1f, one pyramid) of the kernel's %.1f (largest block %.1f): the game keeps %.1f (%.0f wanted) - %s\n",
        (double)*take / 1048576.0, (double)pool / 1048576.0, (double)store / 1048576.0, LSFG_W, LSFG_H, LSFG_W, LSFG_H,
        (double)motion / 1048576.0, (double)sum / 1048576.0, (double)big / 1048576.0,
        kept > 0 ? (double)kept / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0, v);
    return ok;
}

/* module start, after FSR4's reservation (f4_defer): the FG pool, the store and MOTION - or nothing */
static void f4fg_build(VkDevice device, VmaAllocator allocator)
{
    if (g_f4o_nogen)
    {
        /* F4W S3: LSFG picked at launch and no layout fits it (f4q_diet_decide's F4o line): one generator a session -
         * no MOTION in its place */
        f4fg_refuse("LSFG was picked at launch and no layout fits it (the F4o line above) - one generator a session: no "
                    "MOTION in its place");
        return;
    }
    /* 1. the launch render must fit MOTION's ring, or be the game's own 1440p (option C: pass 0 takes a 2560x1440
     *    render down to the ring - fg_render_size, fg_down.h - so it generates at its own render; the Render row's
     *    1080P / 720P go in as they are) */
    uint32_t z[4] = {0u, 0u, 0u, 0u};
    if (mv_plausible(MV_OBJ_FALLBACK))
        for (int i = 0; i < 4; i++)
            z[i] = ul_ld32(MV_OBJ_FALLBACK, 0x44 + 4 * i);
    bool sized = true;
    for (int i = 0; i < 4; i++)
        sized = sized && z[i] >= 180u && z[i] <= 7680u;
    if (!sized)
    {
        f4fg_refuse("the game's upscaler holds no plausible sizes at module start (%u x %u -> %u x %u)", z[0], z[1], z[2],
                    z[3]);
        return;
    }
    const bool fits = z[0] <= FG_RW && z[1] <= FG_RH;
    const bool quality = z[0] == 2560u && z[1] == 1440u && z[2] == 2560u && z[3] == 1440u;
    if (!fits && !quality)
    {
        f4fg_refuse("this launch renders %u x %u, above MOTION's %u x %u ring beside FSR4 - Launch resolution PERF 1080P or "
                    "PERF 720P, or QUALITY 1440P",
                    z[0], z[1], FG_RW, FG_RH);
        return;
    }
    const bool diet = g_f4q_diet; /* F4q: the diet store (f4_defer decided it before FSR4's reservation) */
    const bool x3 = g_f5_x3;      /* F5: with two outputs and both pyramids; FSR4 holds no 4K pair then */
    if (!((z[2] == 2560u && z[3] == 1440u) || (diet && !x3 && z[2] == 3840u && z[3] == 2160u)))
    {
        f4fg_refuse("the game's upscaler outputs %u x %u, not the 1440p FSR4 runs at beside Frame gen%s", z[2], z[3],
                    x3 ? " x3 (F5: FSR4 keeps its 1440p pairs only)" : diet ? " (or 4K with the diet store)" : "");
        return;
    }
    /* 2. the pool's size: everything the store and mvfg_init make, as the driver sizes it, in that order */
    VmaAllocatorInfo vai = {};
    vmaGetAllocatorInfo(allocator, &vai);
    uint64_t store_bytes = 0, motion_bytes = 0;
    const bool x4 = g_f5_x4; /* F5d: and a third output (g_f5_x3 is true with it) */
    const f5_layout lay = f5_fg_layout(diet, x3, x4);
    const bool lean = g_fg_nomotion; /* F4W S3: an LSFG session - LSFG's store alone, mvfg's tags (mvfg_init_store) */
    uint64_t need = 0;
    if (lean && g_fg_lguard_want)
    {
        /* issue 29: with the Guard's parts - looked at again now that FSR4 has its block; short, LSFG's store alone */
        uint64_t b1 = 0, s1 = 0;
        need = f4fg_size(device, allocator, lay, &store_bytes, &motion_bytes, F5_PARTS_LSFG_GUARD);
        f4fg_free(&b1, &s1);
        if (!f5_lsfg_guard(s1, b1, F5_TIER_LSFG, 0, need))
        {
            F4L("F4i: LSFG's Guard left out: its pool of %.1f MiB no longer fits (%.1f MiB free, largest block %.1f)\n",
                (double)need / 1048576.0, (double)s1 / 1048576.0, (double)b1 / 1048576.0);
            g_fg_lguard_want = false;
            need = 0;
        }
    }
    if (!need)
        need = f4fg_size(device, allocator, lay, &store_bytes, &motion_bytes,
                         lean ? (uint32_t)F5_PARTS_LSFG : F5_PARTS_MOTION);
    if (!need)
    {
        f4fg_refuse("the driver refused a throw-away image or buffer while sizing the pool");
        return;
    }
    g_f4fg_store_bytes = store_bytes; /* F4n */
    g_f4fg_need = need;
    /* 3. the kernel must have it in one block, and the game keep F4FG_HEADROOM after it */
    uint64_t big = 0, sum = 0;
    f4fg_free(&big, &sum);
    char pyr[80];
    if (lean)
        snprintf(pyr, sizeof(pyr), ", %s: no MOTION this session (F4W, LSFG picked at launch)",
                 g_fg_lguard_want ? "tags + the Guard's" : "tags only");
    else if (x4)
        snprintf(pyr, sizeof(pyr), ", %u pyramids%s (F5d x4 on the diet store)", lay.pyramids,
                 lay.share_l0 ? ", level 0 shared" : "");
    else
        snprintf(pyr, sizeof(pyr), "%s",
                 x3 ? ", two pyramids (F5 x3 on the diet store)" : diet ? ", one pyramid (F4q diet)" : "");
    F4L("F4i: Frame gen pool: %.1f MiB (the store %.1f - %s %ux%u + outputs %d x %ux%u; MOTION %.1f at its %ux%u "
        "ring%s; + %.0f margin); the kernel has %.1f MiB in its largest block, %.1f MiB free in all; after the pool the game "
        "would keep %.1f MiB (at least %.0f wanted) | mvfg parts: snapshot %.2f, keys %.2f, masks %.2f, dilated %.2f, "
        "level 0 %.2f, levels 1..%d %.2f MiB\n",
        (double)need / 1048576.0, (double)store_bytes / 1048576.0, diet ? "previous frame 1 x" : "frame ring 3 x", LSFG_W,
        LSFG_H, (int)lay.outs, LSFG_W, LSFG_H, (double)motion_bytes / 1048576.0, FG_RW, FG_RH, pyr,
        (double)F4FG_MARGIN / 1048576.0, (double)big / 1048576.0,
        (double)sum / 1048576.0, sum > need ? (double)(sum - need) / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0,
        (double)g_f4w_q.snap.size / 1048576.0, (double)g_f4w_q.keys.size / 1048576.0,
        (double)g_f4w_q.masks.size / 1048576.0, (double)g_f4w_q.dil.size / 1048576.0,
        (double)g_f4w_q.lvl[0].size / 1048576.0, FG_LEVELS, (double)g_f5d_l19 / 1048576.0);
    /* F5d S0: a pyramid's level 0 as the driver sizes it - option B's exact MiB (THIET-KE-F5D-X4.md 4, 8) */
    F4L("F5d: MOTION's pyramid as the driver sizes it: level 0 (%ux%u RGBA16F) %.2f MiB, alignment %llu KiB (%.2f MiB "
        "raw); levels 1..%d %.2f MiB placed - a pyramid %.2f MiB, one sharing level 0 (x4, option B) %.2f MiB\n",
        FG_RW, FG_RH, (double)g_f5d_l0.size / 1048576.0, (unsigned long long)(g_f5d_l0.alignment >> 10),
        (double)((uint64_t)FG_RW * FG_RH * 8u) / 1048576.0, FG_LEVELS, (double)g_f5d_l19 / 1048576.0,
        (double)(g_f5d_l0.size + g_f5d_l19) / 1048576.0, (double)g_f5d_l19 / 1048576.0);
    {
        /* F4j: would 4K output fit beside Frame gen? FSR4 would reserve g_f4j_need_all (its 4K pairs kept) instead of
         * g_f4.pool_bytes; the game keeps what is left after that and the pool. The output stays 1440p either way in
         * F4j: this line is the console's evidence for a later build */
        const int64_t keep = (int64_t)sum + (int64_t)g_f4.pool_bytes - (int64_t)g_f4j_need_all - (int64_t)need;
        F4L("F4j: 4K beside Frame gen: FSR4 would take %.1f MiB (now %.1f), the pool %.1f: the game would keep %.1f MiB "
            "(%.0f wanted)%s - Output stays 1440P\n",
            (double)g_f4j_need_all / 1048576.0, (double)g_f4.pool_bytes / 1048576.0, (double)need / 1048576.0,
            keep > 0 ? (double)keep / 1048576.0 : 0.0, (double)F4FG_HEADROOM / 1048576.0,
            keep > 0 ? "" : " (short of memory)");
    }
    if (big < need || sum < need + F4FG_HEADROOM)
    {
        f4fg_refuse("not enough memory beside FSR4: the pool needs %.1f MiB in one block (the largest is %.1f) and %.0f MiB "
                    "must stay free for the game (%.1f would)",
                    (double)need / 1048576.0, (double)big / 1048576.0, (double)F4FG_HEADROOM / 1048576.0,
                    sum > need ? (double)(sum - need) / 1048576.0 : 0.0);
        return;
    }
    /* 4. the pool: one block, made now, kept for the session (FSR4's way) */
    VmaAllocationCreateInfo aci = {};
    aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;
    uint32_t type = 0;
    VkResult r = vmaFindMemoryTypeIndex(allocator, ~0u, &aci, &type);
    VmaPoolCreateInfo pci = {};
    pci.memoryTypeIndex = type;
    pci.blockSize = need;
    pci.minBlockCount = 1;
    pci.maxBlockCount = 1;
    VmaPool pool = VK_NULL_HANDLE;
    if (r == VK_SUCCESS)
        r = vmaCreatePool(allocator, &pci, &pool);
    if (r != VK_SUCCESS && lean && g_fg_lguard_want)
    {
        /* issue 29: the block with the Guard's parts was refused - LSFG's store alone, as without the Guard */
        const uint64_t was = need;
        g_fg_lguard_want = false;
        need = f4fg_size(device, allocator, lay, &store_bytes, &motion_bytes, F5_PARTS_LSFG);
        F4L("F4i: LSFG's Guard left out: its pool of %.1f MiB was refused (%d) - %.1f MiB, LSFG alone\n",
            (double)was / 1048576.0, (int)r, (double)need / 1048576.0);
        g_f4fg_store_bytes = store_bytes;
        g_f4fg_need = need;
        pci.blockSize = need;
        pool = VK_NULL_HANDLE;
        r = need ? vmaCreatePool(allocator, &pci, &pool) : VK_ERROR_OUT_OF_DEVICE_MEMORY;
    }
    if (r != VK_SUCCESS || pool == VK_NULL_HANDLE)
    {
        f4fg_refuse("the pool of %.1f MiB could not be made (%d)", (double)need / 1048576.0, (int)r);
        f4_mem_report("after the failed Frame gen pool", need, true);
        return;
    }
    /* 5. the store, from the pool */
    g_alloc_pool = pool;
    lsfg::Backend *const b = new lsfg::Backend();
    std::string err;
    bool store_ok = b->CreateStore(vai.physicalDevice, device, allocator, LSFG_W, LSFG_H, LSFG_FORMAT, err, lay.frames,
                                   lay.outs); /* F4q: the diet store - P + one output; F5 x3: + gen 1's; F5d x4: + gen 2's */
    if (store_ok && x3 && (!b->OutputView(1, 0) || !b->OutputMapped(1, 0)))
    {
        store_ok = false;
        err = "the x3 store has no second generation's output image";
    }
    if (store_ok && x4 && (!b->OutputView(2, 0) || !b->OutputMapped(2, 0)))
    {
        store_ok = false;
        err = "the x4 store has no third generation's output image";
    }
    if (store_ok)
    {
        /* the copy-out is a plain memcpy into the display buffers only when the output is tiled as they are (ps5vk:
         * 2 MiB alignment, lsfg_test.cpp's output check) - an F4 build made no present image to tile it through */
        VkMemoryRequirements oreq = {};
        vkGetImageMemoryRequirements(device, b->OutputImage(), &oreq);
        if (oreq.alignment < 0x200000u)
        {
            store_ok = false;
            err = "the output image is not tiled (alignment " + std::to_string((unsigned long long)oreq.alignment) + ")";
        }
        if (store_ok && x3)
        {
            /* F5: the second generation's output is copied out the same way */
            vkGetImageMemoryRequirements(device, b->OutputImage(1, 0), &oreq);
            if (oreq.alignment < 0x200000u)
            {
                store_ok = false;
                err = "the second output image is not tiled (alignment " +
                      std::to_string((unsigned long long)oreq.alignment) + ")";
            }
        }
        if (store_ok && x4)
        {
            /* F5d: and the third generation's */
            vkGetImageMemoryRequirements(device, b->OutputImage(2, 0), &oreq);
            if (oreq.alignment < 0x200000u)
            {
                store_ok = false;
                err = "the third output image is not tiled (alignment " +
                      std::to_string((unsigned long long)oreq.alignment) + ")";
            }
        }
    }
    if (store_ok)
    {
        /* 6. MOTION: its pipelines and resources on the frame worker's stack (as lsfg_test.cpp builds it in other
         *    builds), every allocation into the pool */
        g_backend = b;
        struct f4fg_boot
        {
            VkDevice device;
            VmaAllocator allocator;
        } boot = {device, allocator};
        lsfg_heap_scope(1); /* the compiler's small blocks from our own arena, not the game's heap (heap.cpp) */
        if (!worker_run([](void *p) { mvfg_init(((f4fg_boot *)p)->device, ((f4fg_boot *)p)->allocator); }, &boot, 3000))
        {
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
                 "fsr4 F4i: the frame worker did not take MOTION's start-up job - built on the start-up thread\n");
            mvfg_init(device, allocator);
        }
        lsfg_heap_scope(-1);
    }
    g_alloc_pool = VK_NULL_HANDLE;
    VmaDetailedStatistics st = {};
    vmaCalculatePoolStatistics(allocator, pool, &st);
    /* F4W S3: an LSFG session is up when the store's own path passed its self check (mvfg.inc mvfg_init_store) */
    const bool fg_up = lean ? g_fg_store_ready : g_fg_ready;
    if (store_ok && lean && !fg_up)
    {
        const char *const miss = g_fg_store_missing ? g_fg_store_missing : "a part of the store's path";
        F4L("F4o: %s missing - frame gen off this session\n", miss);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: %s missing - frame gen off this session\n", miss);
    }
    if (!store_ok || !fg_up)
    {
        /* give back what can be: the store's images; the pool too when nothing of MOTION's is left in it (a pipeline
         * that failed returns before any resource is made) */
        g_backend = nullptr;
        delete b;
        vmaCalculatePoolStatistics(allocator, pool, &st);
        const uint32_t left = st.statistics.allocationCount;
        if (left == 0)
            vmaDestroyPool(allocator, pool);
        g_f4fg_pool_kept = left != 0; /* F4n: that memory is not back in the kernel */
        f4fg_refuse("%s; the pool %s",
                    !store_ok ? err.c_str()
                    : lean    ? "LSFG's store path is not complete (the F4o line above; ps5-worker.txt: the mvfg: F4W line)"
                              : "MOTION could not be built (ps5-worker.txt: the mvfg: lines)",
                    left == 0 ? "given back" : lean ? "KEPT: the tags are left in it" : "KEPT: MOTION's resources are left in it");
        return;
    }
    g_f4fg_pool = pool;
    g_f4fg_pool_bytes = need;
    __atomic_store_n(&g_f4fg_on, true, __ATOMIC_RELEASE);
    if (lean)
    {
        F4L("F4i: Frame gen READY - LSFG's store beside FSR4 (no MOTION this session): pool %.1f MiB, %.1f MiB of it used "
            "by %u allocations (the store, mvfg's tags%s); LSFG is built on the worker next, before Output 4K opens - real "
            "frames only until then; %s%s\n",
            (double)need / 1048576.0, (double)st.statistics.allocationBytes / 1048576.0, st.statistics.allocationCount,
            g_fg_lguard_uim ? ", the Guard's snapshot and keys, the UI masks" : g_fg_lguard ? ", the Guard's snapshot and keys" : "",
            x4   ? "one, two or three generated frames a real frame (UNLOCK 120HZ; Mode 40->120: two)"
            : x3 ? "one or two generated frames a real frame (UNLOCK 120HZ; Mode 40->120: two)"
                 : "one generated frame a real frame (Mode 30->60 / 60->120)",
            g_f4o_lsfg4k ? "; FSR4 keeps its 4K pairs" : "; Output held at 1440P");
        {
            uint64_t b2 = 0, s2 = 0;
            f4fg_free(&b2, &s2);
            F4L("F4i: LSFG's Guard (issue 29) %s: snapshot %.1f + keys %.1f MiB, passes 0 and 9%s; free memory %.1f -> "
                "%.1f MiB (before / after the pool)\n",
                g_fg_lguard        ? "BUILT"
                : g_fg_lguard_want ? "NOT built, LSFG runs without it (ps5-worker.txt says which part)"
                                   : "not in this session (the lines above), LSFG runs without it",
                g_fg_lguard ? (double)g_f4w_q.snap.size / 1048576.0 : 0.0,
                g_fg_lguard ? (double)g_f4w_q.keys.size / 1048576.0 : 0.0,
                g_fg_lcheck ? ", the exact UI masks and the LSFG check" : g_fg_lguard_uim ? ", the exact UI masks" : "",
                (double)sum / 1048576.0,
                (double)s2 / 1048576.0);
        }
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4i: Frame gen READY (LSFG's store beside FSR4, no MOTION, pool %.1f MiB)\n", (double)need / 1048576.0);
        f4_mem_report("after F4i's Frame gen pool", 0, true);
        return;
    }
    F4L("F4i: Frame gen READY - MOTION x2 beside FSR4 (render up to %ux%u%s -> 4K display buffers): pool %.1f MiB, %.1f "
        "MiB of it used by %u allocations; one generated frame a real frame (Mode 30->60 / 60->120; none in 40->120 / "
        "UNLOCKED / OFF)%s\n",
        FG_RW, FG_RH, FG_DOWNSNAP ? "; up to 2560x1440 taken down to that ring at the snapshot" : "",
        (double)need / 1048576.0, (double)st.statistics.allocationBytes / 1048576.0,
        st.statistics.allocationCount,
        diet ? "; F4q diet store: the current frame read from the game's display buffer, the previous one in P" : "");
    if (x4)
        F4L("F5: the x4 store is up (three outputs by generation, %u pyramids%s): FSR3 builds its third generated frame "
            "on it (the fsr3: F5 x4 store lines); UNLOCK 120HZ then picks x2, x3 or x4 by the frame rate (FSR3; "
            "/data/viceFx/ps5-fg-x3cap: x3 at the most, live), Mode 40->120 carries two as on the x3 store; MOTION keeps one, "
            "none in 40->120\n",
            lay.pyramids, lay.share_l0 ? ", level 0 shared" : "");
    else if (x3)
        F4L("F5: the x3 store is up (two outputs by generation, two pyramids): Mode 40->120 carries two generated frames "
            "a real one once FSR3 is built and the Generator row is FSR3 (fsr4_f4s.inc); MOTION keeps one, none in "
            "40->120\n");
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4i: Frame gen READY (MOTION beside FSR4, pool %.1f MiB%s)\n",
         (double)need / 1048576.0, x4 ? "; F5d x4 store" : x3 ? "; F5 x3 store" : "");
    f4_mem_report("after F4i's Frame gen pool", 0, true);
}

/* ================================================================ F4n: Output 4K with Frame gen asked at launch */
/* THIET-KE-F4N-4K-FG.md (option B2). MOTION runs at 1440p output only, so 4K and MOTION never run together: picking
 * Output 4K stops MOTION for the session and its store - the frame ring and the output images, made first in the Frame
 * gen pool - holds the 4K chain's history + reprojected; the rest of that chain fits FSR4's own block. No pool is made
 * or destroyed for it and the kernel's free memory does not move. Frame gen stays off until the next launch (its row
 * stays ON). Also: Frame gen asked but not built - FSR4 takes its 4K-sized block back at once. */
static VkResult f4n_make_pool(VmaAllocator allocator, uint64_t bytes, VmaPool *pool)
{
    VmaAllocationCreateInfo aci = {};
    aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;
    uint32_t type = 0;
    VkResult r = vmaFindMemoryTypeIndex(allocator, ~0u, &aci, &type);
    VmaPoolCreateInfo pci = {};
    pci.memoryTypeIndex = type;
    pci.blockSize = bytes;
    pci.minBlockCount = 1;
    pci.maxBlockCount = 1;
    *pool = VK_NULL_HANDLE;
    if (r == VK_SUCCESS)
        r = vmaCreatePool(allocator, &pci, pool);
    if (r != VK_SUCCESS)
        *pool = VK_NULL_HANDLE;
    return r;
}
/* the 4K pairs Frame gen held are back (both ways in: the store given, or Frame gen not built) */
static void f4n_pairs_back(void)
{
    for (int v = 0; v < F4_NVAR; v++)
        if (g_f4n_fg_out[v])
            g_f4.left_out[v] = false;
}
/* module start, after f4fg_build and the FSR 3.1 dry run (f4_defer) */
static void f4n_after_fg(VkDevice device, VmaAllocator allocator)
{
    if ((g_f5_x3 || g_f4o_lsfg) && __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE))
    {
        /* F5: the x3 layout runs - FSR4 holds its 1440p pairs only and the store is not given for 4K (its second output
         * and pyramid took that room): Output stays 1440P this session. Not built: F4n's cases (b) / (c) below - FSR4's
         * block takes its 4K size back */
        __atomic_store_n(&g_f4n_yield, F4N_Y_NO, __ATOMIC_SEQ_CST);
        if (g_f4o_lsfg)
        {
            /* F4o: LSFG picked at launch - FSR4's 1440p pairs + the x2 store; the 4K pairs' room is LSFG's build's and
             * the game's. The row may leave LSFG: Output stays 1440P until the next launch sizes for that generator */
            F4L("F4o: the LSFG layout runs - FSR4's reservation %.1f MiB holds its 1440p pairs only: Output stays 1440P "
                "this session (pick MOTION or FSR3 and restart for Output 4K with Frame gen)\n",
                (double)g_f4.pool_bytes / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: LSFG layout runs: Output held at 1440P\n");
            return;
        }
        if (g_f5_x4)
        {
            /* F5d: the x4 layout is the x3 layout and more - the same hold (Output 4K is x2 only) */
            F4L("F5: x4 runs - FSR4's reservation %.1f MiB holds its 1440p pairs only: Output stays 1440P this session "
                "(Frame gen ON, not ON X3 / ON X4, for Output 4K with Frame gen - x2 there)\n",
                (double)g_f4.pool_bytes / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: x4 runs: Output held at 1440P\n");
            return;
        }
        F4L("F5: x3 runs - FSR4's reservation %.1f MiB holds its 1440p pairs only: Output stays 1440P this session (Frame "
            "gen ON, not ON X3, for Output 4K with Frame gen)\n",
            (double)g_f4.pool_bytes / 1048576.0);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F5: x3 runs: Output held at 1440P\n");
        return;
    }
    if (g_f4q_diet && !g_f5_x3 && !g_f4o_lsfg)
    {
        /* F4q 4.4: FSR4 reserved its 4K pairs beside the diet store - nothing to give way: the Output row is open, with
         * Frame gen (BOTH) or without it (it was not built: DONE, as F4n's case (b)) */
        const bool on = __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_f4n_yield, on ? F4N_Y_BOTH : F4N_Y_DONE, __ATOMIC_SEQ_CST);
        __atomic_store_n(&g_ul_out_ok, __atomic_load_n(&g_ul_out_can, __ATOMIC_SEQ_CST), __ATOMIC_SEQ_CST);
        if (g_f4o_lsfg4k && on)
        {
            /* F4W S3: LSFG's 4K layout (F5_TIER_LSFG_4K, /data/viceFx/ps5-fg-f4t-4k) - the same open row, LSFG at both outputs
             * once built (Output 4K waits for its build: f4t_holds_4k) */
            F4L("F4o: the LSFG 4K layout runs - FSR4's reservation %.1f MiB holds its 4K pairs: the Output row is open; LSFG "
                "is built before Output 4K opens and runs at 1440P and 4K\n",
                (double)g_f4.pool_bytes / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4o: LSFG 4K layout runs: Output open\n");
            return;
        }
        F4L("F4q: %s - FSR4's reservation %.1f MiB holds its 4K pairs\n",
            on ? "BOTH: the Output row is open and Frame gen runs at 1440P and at 4K (the diet store)"
               : "the diet store was not built: the Output row is open, real frames only",
            (double)g_f4.pool_bytes / 1048576.0);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: %s\n",
             on ? "BOTH: Output open, Frame gen at 1440P and 4K" : "diet store not built: Output open, real frames");
        return;
    }
    if (g_f4n_rest == 0)
        return; /* no 4K pair in this build's table */
    if (__atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE))
    {
        /* (a) MOTION runs: would its store take the 4K chain's two largest images, and the rest FSR4's block? */
        VmaAllocatorInfo vai = {};
        vmaGetAllocatorInfo(allocator, &vai);
        VkPhysicalDeviceProperties pp = {};
        vkGetPhysicalDeviceProperties(vai.physicalDevice, &pp);
        const uint64_t gran = pp.limits.bufferImageGranularity ? pp.limits.bufferImageGranularity : 1u;
        VkMemoryRequirements r = {};
        const bool ok = f4fg_req_image(device, 3840u, 2160u, VK_FORMAT_R16G16B16A16_SFLOAT,
                                       VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                           VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, /* f4_image's */
                                       1u, &r);
        uint64_t at = 0;
        if (ok)
        {
            f4fg_place_req(r, gran, &at, nullptr);
            f4fg_place_req(r, gran, &at, nullptr);
        }
        g_f4n_img2 = at;
        const bool off = sw_on(F4N_NO_YIELD_FLAG);
        const bool fits = ok && g_f4n_img2 <= g_f4fg_store_bytes && g_f4n_rest + (16ull << 20) <= g_f4.pool_bytes;
        F4L("F4n: 4K by yielding Frame gen: FSR4's two 4K images need %.1f MiB of the store's %.1f; the rest of the largest "
            "4K chain %.1f MiB (+16 margin) of FSR4's %.1f - %s\n",
            (double)g_f4n_img2 / 1048576.0, (double)g_f4fg_store_bytes / 1048576.0, (double)g_f4n_rest / 1048576.0,
            (double)g_f4.pool_bytes / 1048576.0,
            off    ? "OFF by " F4N_NO_YIELD_FLAG
            : fits ? "FITS: the Output row is open, picking 4K stops MOTION for this session"
                   : "SHORT: Output stays 1440P while Frame gen is on");
        __atomic_store_n(&g_f4n_yield, fits && !off ? F4N_Y_CAN : F4N_Y_NO, __ATOMIC_SEQ_CST);
        return;
    }
    if (g_f4fg_pool_kept || !g_f4.pool)
        return; /* (c) MOTION's resources are left in its pool, or FSR4 has no block: as F4m */
    /* (b) Frame gen asked but not built, its pool given back: FSR4's block regrown to the size with its 4K pairs */
    VmaDetailedStatistics st = {};
    vmaCalculatePoolStatistics(allocator, g_f4.pool, &st);
    uint64_t big = 0, sum = 0;
    f4fg_free(&big, &sum);
    const uint64_t was = g_f4.pool_bytes, want = g_f4j_need_all;
    if (st.statistics.allocationCount != 0 || want <= was || sum + was < want + F4FG_HEADROOM)
    {
        F4L("F4n: Frame gen was asked but not built; FSR4's block stays %.1f MiB (%u allocations in it, %.1f MiB wanted, the "
            "kernel has %.1f MiB free) - Output stays 1440P\n",
            (double)was / 1048576.0, st.statistics.allocationCount, (double)want / 1048576.0, (double)sum / 1048576.0);
        return;
    }
    vmaDestroyPool(allocator, g_f4.pool);
    g_f4.pool = VK_NULL_HANDLE;
    VkResult rc = f4n_make_pool(allocator, want, &g_f4.pool);
    if (rc != VK_SUCCESS)
    {
        const VkResult rc2 = f4n_make_pool(allocator, was, &g_f4.pool);
        F4L("F4n: FSR4's block of %.1f MiB FAILED %d; back to %.1f MiB: %s - Output stays 1440P\n", (double)want / 1048576.0,
            (int)rc, (double)was / 1048576.0, rc2 == VK_SUCCESS ? "made" : "FAILED too (FSR4 allocates lazily, as F4)");
        if (rc2 != VK_SUCCESS)
            g_f4.pool_bytes = 0;
        return;
    }
    g_f4.pool_bytes = want;
    f4n_pairs_back();
    __atomic_store_n(&g_f4n_yield, F4N_Y_DONE, __ATOMIC_SEQ_CST);
    __atomic_store_n(&g_ul_out_ok, __atomic_load_n(&g_ul_out_can, __ATOMIC_SEQ_CST), __ATOMIC_SEQ_CST);
    F4L("F4n: Frame gen was asked but not built: FSR4's reservation %.1f -> %.1f MiB (its 4K pairs are back), the Output "
        "row opens\n",
        (double)was / 1048576.0, (double)want / 1048576.0);
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
         "fsr4 F4n: Frame gen was asked but not built: FSR4's reservation %.1f -> %.1f MiB, the Output row opens\n",
         (double)was / 1048576.0, (double)want / 1048576.0);
    f4_mem_report("F4n: after FSR4's block took its 4K size", 0, true);
}
/* ================================================================ F4q: the 4K gate (THIET-KE-F4Q-4K-FG-KIT.md 4.1-4.5)
 * Fixes three faults of the 12-06 run (F4n): (a) the kernel was judged only AFTER MOTION had stopped, so a short kernel
 * cost Frame gen for nothing; (b) FAILED was final - a kernel that later had room never opened 4K; (c) a QUALITY launch
 * (render = post: no upscale step yet) was held to 144 MiB, a rule the 12-06 log refutes for that launch (its first
 * upscale step took 0.7 MiB). Now: Output 4K reaches the game only through g_f4q_4k_go (upscale_live.inc
 * ul_switch_mode), closed until the gate passes; the kernel is looked at before MOTION is touched; a short kernel waits
 * (WAITK, looked at again every poll); a launch with no upscale step goes in three steps - Render 1080P (the game's
 * first upscale step, Frame gen keeps running), Output 4K, then the render back to the launch's, each behind the gate. */
/* the kernel wanted before asking the game for a reset to / at 4K. Hotfix 3 (21 Dec, THIET-KE-HOTFIX3-E64.md 3): no
 * longer 64 MiB always. A reset measured 0.0-0.7 MiB; the 64 stood for the module heap's next 64 MiB chunk (E64), which
 * comes when a compile's stack finds its block given away. Once that chunk had come the gate still asked 64 with 9.8
 * free and never opened (the all39q log). Now f4o_pick.h f4o_gate_need: 8 MiB, and 64 more only while heap.cpp says the
 * next compile's stack has no block. Every line prints the need it used; a line when the need changes */
#include "f4o_pick.h"
static uint64_t f4q_reset_need(void)
{
    static int s_said = -1, s_lines = 0;
    const bool ready = lsfg_heap_stack_ready() != 0;
    const uint64_t need = f4o_gate_need(ready);
    if (s_said != (int)ready && s_lines < 16)
    {
        s_said = (int)ready;
        s_lines++;
        size_t tail = 0;
        int chunks = 0;
        const size_t room = lsfg_heap_room(&tail, &chunks);
        F4L("F4q: the 4K gate wants %.0f MiB of kernel (%s; module heap %d chunks, largest freed block %.1f MiB, chunk "
            "end %.1f MiB)\n",
            (double)need / 1048576.0,
            ready ? "the reset itself: the compiler's stack has its block"
                  : "8 for the reset + 64: the compiler stack's block was given away, the next compile takes a 64 MiB chunk",
            chunks, (double)room / 1048576.0, (double)tail / 1048576.0);
    }
    return need;
}
#define F4Q_RESET_NEED f4q_reset_need()
#define F4Q_DIRECT_NEED (128ull << 20) /* no upscale step yet: straight to 4K only with this much (Fable 12: one reset) */
#define F4Q_STEP_NS 40000000000ull     /* the render step must come within 40 s */
static bool g_f4q_up_seen = false;     /* the game has had an upscale step this session (sticky; the frame worker's) */

static uint64_t f4q_kfree(void)
{
    uint64_t big = 0, sum = 0;
    f4fg_free(&big, &sum);
    __atomic_store_n(&g_f4q_kfree_mib, (uint32_t)(sum >> 20), __ATOMIC_RELEASE);
    return sum;
}

/* F4n's yield, after the gate has passed: MOTION stops; once the frames in flight are done its store goes back into the
 * Frame gen pool for FSR4's 4K history + reprojected. Runs every poll from STOPPING on, whatever the Output row says -
 * a half-stopped MOTION is never left behind */
static void f4q_yield_step(int y)
{
    static uint64_t s_t0 = 0, s_seq0 = 0;
    if (y == F4N_Y_CAN)
    {
        __atomic_store_n(&g_f4fg_on, false, __ATOMIC_SEQ_CST); /* no generated frame recorded from here (gens 0) */
        __atomic_store_n(&g_f4n_gave, true, __ATOMIC_SEQ_CST);
        s_t0 = tsc();
        s_seq0 = __atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_f4n_yield, F4N_Y_STOPPING, __ATOMIC_SEQ_CST);
        F4L("F4n: Output 4K picked with Frame gen running, the gate passed (kernel %u MiB): MOTION stops now (no "
            "generated frames from here), its store goes to FSR4 once the frames in flight are done\n",
            __atomic_load_n(&g_f4q_kfree_mib, __ATOMIC_ACQUIRE));
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4n: Output 4K picked: MOTION stops for this session\n");
        return;
    }
    if (y == F4N_Y_STOPPING)
    {
        /* the blocks MOTION recorded run in the game's stream up to ~3 frames later: 30 real frames and 1.5 s, or 10 s
         * when the game shows nothing new (the system menu) - its GPU work is long over then */
        const uint64_t frames = __atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE) - s_seq0;
        const uint64_t ns = TSC_NS(s_t0, tsc());
        if (!((frames >= 30u && ns >= 1500000000ull) || ns >= 10000000000ull))
            return;
        g_fg_ready = false; /* mvfg.inc: nothing of MOTION's records or resolves any more */
        lsfg::Backend *const b = g_backend;
        g_backend = nullptr;
        delete b; /* the store's images back into the Frame gen pool */
        VmaDetailedStatistics st = {};
        vmaCalculatePoolStatistics(g_f4.va, g_f4fg_pool, &st);
        F4L("F4n: MOTION is quiet (%llu real frames, %.0f ms): the store's %.1f MiB are back in the Frame gen pool - %.1f "
            "MiB used by %u allocations, largest free range %.1f MiB (%.1f for FSR4's two 4K images%s)\n",
            (unsigned long long)frames, (double)ns / 1e6, (double)g_f4fg_store_bytes / 1048576.0,
            (double)st.statistics.allocationBytes / 1048576.0, st.statistics.allocationCount,
            (double)st.unusedRangeSizeMax / 1048576.0, (double)g_f4n_img2 / 1048576.0,
            st.unusedRangeSizeMax >= g_f4n_img2 ? "" : " - SHORT: the 4K chain fails its memory, GAME TAA 4K shows");
        /* the free range is not a gate (F4q 4.5): sized at load (126.7 <= 160.0) and measured twice at 160.0; short, the
         * 4K chain fails in inside_only and the Output still opens, with GAME TAA 4K */
        f4n_pairs_back();
        g_f4n_split_pool = g_f4fg_pool;
        y = F4N_Y_WAITK;
        __atomic_store_n(&g_f4n_yield, F4N_Y_WAITK, __ATOMIC_SEQ_CST);
    }
    if (y == F4N_Y_WAITK)
    {
        static uint32_t said_mib = ~0u;
        const uint64_t k = f4q_kfree();
        if (k < F4Q_RESET_NEED)
        {
            const uint32_t mib = (uint32_t)(k >> 20);
            if (said_mib == ~0u || (said_mib > mib ? said_mib - mib : mib - said_mib) >= 4u)
            {
                said_mib = mib;
                F4L("F4q: the store is given; the kernel has %.1f MiB free, %.0f wanted for the game's reset - 4K waits "
                    "(looked at again every poll)\n",
                    (double)k / 1048576.0, (double)F4Q_RESET_NEED / 1048576.0);
                flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: 4K waits for the kernel (%.1f MiB free)\n",
                     (double)k / 1048576.0);
            }
            return;
        }
        __atomic_store_n(&g_f4n_yield, F4N_Y_DONE, __ATOMIC_SEQ_CST);
        __atomic_store_n(&g_ul_out_ok, __atomic_load_n(&g_ul_out_can, __ATOMIC_SEQ_CST), __ATOMIC_SEQ_CST);
        F4L("F4n: Output opens (the kernel has %.1f MiB free) - FSR4's 4K pairs build history + reprojected in the Frame gen "
            "pool, the rest in its own %.1f MiB; Frame gen stays off until the next launch\n",
            (double)k / 1048576.0, (double)g_f4.pool_bytes / 1048576.0);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4n: Output opens (4K pairs in the Frame gen store)\n");
        f4_mem_report("F4n: after Frame gen gave its store", 0, true);
    }
}

/* F4q 6.4-6.5, the worker's half: the shape changes the render thread noted, in the log; and the Frame gen hold while
 * the shape is odd - generated frames stand on MOTION's snapshots of the same images the block could not trust (no run
 * with Focus and Frame gen on yet: /data/viceFx/ps5-fg-f4q-focus-fg leaves Frame gen running, to find out) */
static void f4q_shape_poll(void)
{
    static uint64_t s_ev_r = 0, s_back_seq = 0;
    const uint64_t ew = __atomic_load_n(&g_f4q_sh.ev_w, __ATOMIC_ACQUIRE);
    if (ew - s_ev_r > F4Q_SH_EV)
        s_ev_r = ew - F4Q_SH_EV;
    const bool ins_any = __atomic_load_n(&g_f4q_focus_insert, __ATOMIC_ACQUIRE);
    const bool fg_keep = __atomic_load_n(&g_f4q_focus_fg, __ATOMIC_ACQUIRE);
    const bool skip = __atomic_load_n(&g_f4_skiptaa, __ATOMIC_ACQUIRE) != 0;
    const bool fg_on = __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE);
    for (; s_ev_r < ew; s_ev_r++)
    {
        const f4q_sh_ev e = g_f4q_sh.ev[s_ev_r % F4Q_SH_EV];
        char ds[112] = "";
        size_t dl = 0;
        for (uint32_t d = 0; d < 3u && d < e.nd && dl < sizeof(ds); d++)
        {
            const int k = snprintf(ds + dl, sizeof(ds) - dl, "%s%ux%u i%04x", d ? ", " : "", e.d[d][0], e.d[d][1],
                                   e.d[d][2] & 0xffffu);
            dl += k > 0 ? (size_t)k : 0u;
        }
        const char *blk = e.ok    ? "inserted"
                          : e.mid ? "inserted before the extra pass (focus-mid)"
                          : ins_any ? "inserted anyway (focus-insert)"
                                    : "held (GAME TAA shows)";
        const char *sk = !skip                              ? "off (RUN)"
                         : e.ok && e.verdict == (uint32_t)F4W_OK ? "patches this shape"
                                                              : "not patched (only the known shape)";
        const char *fg = !fg_on  ? "off"
                         : e.ok  ? "runs again after 30 frames of the known shape"
                         : fg_keep ? "keeps running (focus-fg)"
                                   : "held: real frames only";
        F4L("F4q: upscaler shape changed at apply %llu: %u dispatches [%s%s], %u words (was %u dispatches, %u words) - "
            "FSR4 block %s, SKIP %s, Frame gen %s\n",
            (unsigned long long)e.call, e.nd, ds, e.nd > 3u ? ", ..." : "", e.words, e.pnd, e.pwords, blk, sk, fg);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4q: upscaler shape at apply %llu: %u dispatches, %u words - FSR4 block %s\n",
             (unsigned long long)e.call, e.nd, e.words, blk);
    }
    {
        /* 6.7: the user data at the first focus-mid frame of the run */
        static uint64_t s_udn = 0;
        const uint64_t q = __atomic_load_n(&g_f4q_udn.seq, __ATOMIC_ACQUIRE);
        if ((q & 1u) == 0u && q != s_udn)
        {
            const uint64_t call = g_f4q_udn.call;
            const uint32_t oo = g_f4q_udn.ours_ok, go = g_f4q_udn.game_ok, ours = g_f4q_udn.ours,
                           kn = g_f4q_udn.known, u0 = g_f4q_udn.ud0, u1 = g_f4q_udn.ud1;
            const int rst = g_f4q_udn.rst;
            if (__atomic_load_n(&g_f4q_udn.seq, __ATOMIC_ACQUIRE) == q)
            {
                s_udn = q;
                F4L("F4q 6.7: the user data at the block's place (apply %llu): our block writes USER_DATA mask %04x "
                    "(%s); the game's words leave %s - mask %04x known, USER_DATA_0/1 = %08x %08x - %s\n",
                    (unsigned long long)call, ours, oo ? "walked" : "its words did not walk",
                    go ? "found" : "NOT found (no SET_SH_REG of 0x240 that walks to the place)", kn, u0, u1,
                    rst >= 0 ? "put back behind the block" : "the block is held (the game's TAA picture)");
                if (rst >= 0)
                    F4L("F4q 6.7: %d words put back behind the block\n", rst);
            }
        }
    }
    const bool odd = f4q_shape_odd_now();
    const uint32_t hold = __atomic_load_n(&g_f4q_fg_hold, __ATOMIC_ACQUIRE);
    if (odd && !fg_keep)
    {
        s_back_seq = 0;
        if (!(hold & 8u))
        {
            __atomic_store_n(&g_f4q_fg_hold, hold | 8u, __ATOMIC_RELEASE);
            if (fg_on)
                F4L("F4q: Frame gen held while the upscaler's shape is odd (real frames only)\n");
        }
    }
    else if (hold & 8u)
    {
        const uint64_t seq = __atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE);
        if (s_back_seq == 0)
            s_back_seq = seq ? seq : 1u;
        else if (seq - s_back_seq >= 30u)
        {
            __atomic_store_n(&g_f4q_fg_hold, hold & ~8u, __ATOMIC_RELEASE);
            s_back_seq = 0;
            if (fg_on)
                F4L("F4q: Frame gen back after 30 frames of the known shape (its history starts over)\n");
        }
    }
}

/* F4q 4.3: Frame gen held through the game's resets (bit 1 of g_f4q_fg_hold) - from the poll that sees one wanted or run
 * until 30 real frames after the last one ran, 15 s at the most (a reset the game does not take holds it no longer; the
 * same request does not hold it again). The frames in between go out real (direct_frame); generated frames come back
 * through the worker's restart (MOTION's history over, loop_label_inline.inc) and mvfg_poll looks for the UI layer again */
static void f4q_reset_hold(void)
{
    static bool s_init = false, s_expired = false;
    static uint32_t s_resets = 0;
    static uint64_t s_t0 = 0, s_seq0 = 0;
    const uint32_t rs = __atomic_load_n(&g_ul_resets_done, __ATOMIC_ACQUIRE);
    if (!s_init)
    {
        s_init = true;
        s_resets = rs;
    }
    const bool ran = rs != s_resets;
    s_resets = rs;
    const bool wanted = __atomic_load_n(&g_ul_ready, __ATOMIC_ACQUIRE) && __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE) &&
                        __atomic_load_n(&g_ul_mode, __ATOMIC_ACQUIRE) != g_ul_applied;
    if (!wanted)
        s_expired = false;
    const uint64_t seq = __atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE);
    const uint32_t hold = __atomic_load_n(&g_f4q_fg_hold, __ATOMIC_ACQUIRE);
    const bool fg = __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE);
    if ((wanted && !s_expired) || ran)
    {
        s_seq0 = seq;
        if (!(hold & 1u))
        {
            s_t0 = tsc();
            __atomic_or_fetch(&g_f4q_fg_hold, 1u, __ATOMIC_ACQ_REL);
            if (fg)
                F4L("F4q: Frame gen held through the game's reset (%s; real frames only)\n",
                    ran ? "it ran" : "asked");
        }
        return;
    }
    if (!(hold & 1u))
        return;
    const bool late = TSC_NS(s_t0, tsc()) >= 15000000000ull;
    if (seq - s_seq0 >= 30u || late)
    {
        __atomic_and_fetch(&g_f4q_fg_hold, ~1u, __ATOMIC_ACQ_REL);
        s_expired = late && wanted;
        if (fg)
            F4L("F4q: Frame gen back after the reset (%s; MOTION's history starts over)\n",
                late ? "15 s: the reset did not come" : "30 real frames since it ran");
    }
}

/* twice a second (f4_poll, the frame worker: the same thread that records MOTION's frames) */
static void f4q_poll(void)
{
    static int s_want = 0;
    static uint64_t s_step_t0 = 0, s_step_k0 = 0;
    static uint32_t s_step_resets = 0, s_step3_said = ~0u;
    f4q_shape_poll();
    f4q_reset_hold();
    int y = __atomic_load_n(&g_f4n_yield, __ATOMIC_SEQ_CST);
    if (y == F4N_Y_DONE || y == F4N_Y_BOTH)
    {
        /* ul_install may have come after (it reads g_f4n_yield too); a cheap repeat either way */
        if (__atomic_load_n(&g_ul_out_can, __ATOMIC_SEQ_CST) && !__atomic_load_n(&g_ul_out_ok, __ATOMIC_SEQ_CST))
            __atomic_store_n(&g_ul_out_ok, true, __ATOMIC_SEQ_CST);
    }
    if (y == F4N_Y_STOPPING || y == F4N_Y_WAITK)
    {
        f4q_yield_step(y);
        y = __atomic_load_n(&g_f4n_yield, __ATOMIC_SEQ_CST);
    }
    if (!__atomic_load_n(&g_ul_ready, __ATOMIC_ACQUIRE))
        return; /* no live upscaler this launch: no Output row */
    const uint32_t applied = g_ul_applied;
    if (!g_f4q_up_seen && (g_ul_boot_s90 != g_ul_boot_s94 || applied != UL_KEEP))
    {
        g_f4q_up_seen = true;
        if (g_f4q_gate != F4Q_G_STEP1) /* the staged route logs its own, with the kernel before */
            F4L("F4q: first upscale step (%s): the kernel has %.1f MiB free\n",
                g_ul_boot_s90 != g_ul_boot_s94 ? "the launch's own" : ul_name(applied), (double)f4q_kfree() / 1048576.0);
    }
    const bool want4k = sw_on(UL_FLAG_OUT4K) && sw_on(UL_FLAG_TAA);
    s_want = want4k ? s_want + 1 : 0;
    const int g = g_f4q_gate;
    if (!want4k)
    {
        /* back to 1440P (or GAME TAA off): the next 4K pick goes through the gate again; a store already given goes on
         * being given above (f4q_yield_step) */
        __atomic_store_n(&g_f4q_4k_go, false, __ATOMIC_RELEASE);
        if (__atomic_load_n(&g_f4q_step_r, __ATOMIC_ACQUIRE) >= 0)
        {
            __atomic_store_n(&g_f4q_step_r, -1, __ATOMIC_RELEASE);
            F4L("F4q: Output 1440P picked - the staged route's render step is dropped (the Render row's own again)\n");
        }
        if (g != F4Q_G_IDLE)
            __atomic_store_n(&g_f4q_gate, F4Q_G_IDLE, __ATOMIC_RELEASE);
        return;
    }
    /* F4s (design 4.4): with /data/viceFx/ps5-fg-f4s-ms at launch FSR3 is built first (the kernel still has 84 MiB, 8.6 after
     * the reset to 4K) - the gate waits for that build, 60 s at the most (fsr4_f4s.inc) */
    if (f4s_holds_4k())
        return;
#if G6_FSR4_LSFG
    if (f4t_holds_4k()) /* F4t: LSFG first (/data/viceFx/ps5-fg-f4t-ms, or its row at launch) */
        return;
#endif
    if (s_want >= 2 && __atomic_load_n(&g_f4q_step_fail, __ATOMIC_ACQUIRE))
        __atomic_store_n(&g_f4q_step_fail, false, __ATOMIC_RELEASE); /* picked again: the old failure's help goes */
    int ng = g;
    if (g == F4Q_G_IDLE && s_want >= 2) /* two polls in a row: a second to press back */
    {
        const uint64_t k = f4q_kfree();
        if (g_f4q_up_seen && k >= F4Q_RESET_NEED)
            ng = F4Q_G_OPEN;
        else if (g_f4q_up_seen)
        {
            ng = F4Q_G_WAITK;
            F4L("F4q: Output 4K picked; the kernel has %.1f MiB free, %.0f wanted before anything stops - 4K waits (Frame "
                "gen keeps running), looked at again every poll\n",
                (double)k / 1048576.0, (double)F4Q_RESET_NEED / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: 4K waits: the kernel has %.1f MiB free (%.0f)\n",
                 (double)k / 1048576.0, (double)F4Q_RESET_NEED / 1048576.0);
        }
        else if (k >= F4Q_DIRECT_NEED)
        {
            ng = F4Q_G_OPEN;
            F4L("F4q: Output 4K picked at render = output (QUALITY): the kernel has %.1f MiB free - straight to 4K, one "
                "reset (%.0f wanted for that)\n",
                (double)k / 1048576.0, (double)F4Q_DIRECT_NEED / 1048576.0);
        }
        else
        {
            ng = F4Q_G_STEP1;
            s_step_t0 = tsc();
            s_step_k0 = k;
            s_step_resets = __atomic_load_n(&g_ul_resets_done, __ATOMIC_ACQUIRE);
            __atomic_store_n(&g_f4q_step_r, (int)UL_1080, __ATOMIC_RELEASE);
            F4L("F4q: Output 4K picked at render = output (QUALITY): the kernel has %.1f MiB free - 3 steps (%.0f wanted "
                "for the direct way): Render 1080P, Output 4K, the render back\n",
                (double)k / 1048576.0, (double)F4Q_DIRECT_NEED / 1048576.0);
            F4L("F4q: 4K step 1/3 (Render 1080P): asked; the kernel has %.1f MiB free (%.0f wanted) - Frame gen keeps "
                "running\n",
                (double)k / 1048576.0, (double)F4Q_RESET_NEED / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: 4K in 3 steps: Render 1080P first (kernel %.1f MiB)\n",
                 (double)k / 1048576.0);
        }
    }
    else if (g == F4Q_G_STEP1)
    {
        const bool came = (applied & 0xfu) == UL_1080 && __atomic_load_n(&g_ul_mode, __ATOMIC_ACQUIRE) == applied &&
                          __atomic_load_n(&g_ul_resets_done, __ATOMIC_ACQUIRE) != s_step_resets;
        if (came)
        {
            const uint64_t k = f4q_kfree();
            g_f4q_up_seen = true;
            F4L("F4q: 4K step 1/3 (Render 1080P): done in %.1f s; the kernel %.1f -> %.1f MiB - %s\n",
                (double)TSC_NS(s_step_t0, tsc()) / 1e9, (double)s_step_k0 / 1048576.0, (double)k / 1048576.0,
                k >= F4Q_RESET_NEED ? "step 2 next" : "4K waits for the kernel");
            F4L("F4q: first upscale step this session: the kernel %.1f -> %.1f MiB\n", (double)s_step_k0 / 1048576.0,
                (double)k / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: first upscale step: kernel %.1f -> %.1f MiB\n",
                 (double)s_step_k0 / 1048576.0, (double)k / 1048576.0);
            ng = k >= F4Q_RESET_NEED ? F4Q_G_OPEN : F4Q_G_WAITK;
        }
        else if (TSC_NS(s_step_t0, tsc()) >= F4Q_STEP_NS)
        {
            __atomic_store_n(&g_f4q_step_r, -1, __ATOMIC_RELEASE);
            sw_set(UL_FLAG_OUT4K, false);
            __atomic_store_n(&g_f4q_step_fail, true, __ATOMIC_RELEASE);
            F4L("F4q: 4K step 1/3 (Render 1080P) NOT done: no reset in %.0f s (images made with %s, wanted %s) - Output "
                "back to 1440P, the Render row's own again\n",
                (double)F4Q_STEP_NS / 1e9, ul_name(applied), ul_name(__atomic_load_n(&g_ul_mode, __ATOMIC_ACQUIRE)));
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: the render step for 4K did not come: Output 1440P\n");
            ng = F4Q_G_IDLE;
        }
    }
    else if (g == F4Q_G_WAITK)
    {
        const uint64_t k = f4q_kfree();
        if (k >= F4Q_RESET_NEED)
        {
            F4L("F4q: the kernel has %.1f MiB free now - 4K goes on\n", (double)k / 1048576.0);
            ng = F4Q_G_OPEN;
        }
    }
    if (ng != g)
        __atomic_store_n(&g_f4q_gate, ng, __ATOMIC_RELEASE);
    if (ng != F4Q_G_OPEN)
        return;
    /* OPEN: F4n's layout gives MOTION's store first - the kernel was judged above, before MOTION stops (fix (a)) */
    if (y == F4N_Y_CAN && __atomic_load_n(&g_ul_out_can, __ATOMIC_SEQ_CST))
    {
        f4q_yield_step(y);
        return;
    }
    if (y == F4N_Y_STOPPING || y == F4N_Y_WAITK)
        return; /* the store is on its way (above) */
    if (!__atomic_load_n(&g_f4q_4k_go, __ATOMIC_ACQUIRE))
    {
        __atomic_store_n(&g_f4q_4k_go, true, __ATOMIC_RELEASE); /* ul_poll asks the game for the reset */
        if (__atomic_load_n(&g_f4q_step_r, __ATOMIC_ACQUIRE) >= 0)
            F4L("F4q: 4K step 2/3 (Output 4K): asked; the kernel has %u MiB free (%.0f wanted) - render 1080p into 4K\n",
                __atomic_load_n(&g_f4q_kfree_mib, __ATOMIC_ACQUIRE), (double)F4Q_RESET_NEED / 1048576.0);
        else
            F4L("F4q: 4K gate open (the kernel has %u MiB free): the game's reset to 3840x2160 is asked\n",
                __atomic_load_n(&g_f4q_kfree_mib, __ATOMIC_ACQUIRE));
    }
    /* step 3: 4K is latched with the staged render - the render back to the Render row's choice, one more reset, behind
     * the same gate; short, 1080p -> 4K stays and the log says why */
    if ((applied & UL_OUT4K) != 0 && __atomic_load_n(&g_f4q_step_r, __ATOMIC_ACQUIRE) >= 0)
    {
        const uint64_t k = f4q_kfree();
        if (k >= F4Q_RESET_NEED)
        {
            __atomic_store_n(&g_f4q_step_r, -1, __ATOMIC_RELEASE);
            F4L("F4q: 4K step 2/3 (Output 4K): done (%s)\n", ul_name(applied));
            F4L("F4q: 4K step 3/3 (render back): asked; the kernel has %.1f MiB free (%.0f wanted)\n", (double)k / 1048576.0,
                (double)F4Q_RESET_NEED / 1048576.0);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4q: step 3: the render back at 4K (kernel %.1f MiB)\n",
                 (double)k / 1048576.0);
        }
        else if (s_step3_said != (uint32_t)(k >> 20))
        {
            s_step3_said = (uint32_t)(k >> 20);
            F4L("F4q: 4K step 3/3 (render back) waits: the kernel has %.1f MiB free, %.0f wanted - 1080p -> 4K stays\n",
                (double)k / 1048576.0, (double)F4Q_RESET_NEED / 1048576.0);
        }
    }
}

/* ================================================================ F4m part B: FSR 3.1 frame gen beside FSR4, dry run */
/* THIET-KE-F4M-NATIVE-AA-FSR3.md 10.2-10.5. A frame generator built as UE 4.27 / 5.8 build FSR 3.1's: one context that
 * owns everything (no MOTION resources borrowed), its vector field at the launch render (maxRenderSize), interpolating
 * the store's 4K frames. fsr3fg_list names every resource in the order it would be made - the one list F4n builds from,
 * so what is measured here and what is built later cannot drift apart. This build only asks the driver for the sizes
 * (throw-away images and buffers, nothing bound, nothing kept), prints the pools and whether the game would keep
 * F4FG_HEADROOM beside FSR4 with its 1440p pairs: at module start, after each game reset, and once after 120 s in game.
 * It runs when Frame gen is ON at launch, or with the switch F4M_DRY_FLAG; it makes no pipeline and changes nothing. */
#define F4M_DRY_FLAG "/data/viceFx/ps5-fg-f4m-fsr3-dry"
/* fsr3.inc's sizes (FSR3_LW / LH / LEVELS / MW / MH; that file is not in every F4 build, and is not changed here) */
#define F3_LITE_LW 480u
#define F3_LITE_LH 270u
#define F3_LITE_LEVELS 3
#define F3_PS5_MW 1280u
#define F3_PS5_MH 720u
enum
{
    F3G_SHARED,  /* dilated depth, dilated MVs, reconstructed previous depth - two sets (UE's shared resources) */
    F3G_RENDER,  /* interpolation at the render size */
    F3G_DISPLAY, /* interpolation at the display size: the inpainting pyramid, the inpainting mask */
    F3G_OF,      /* optical flow */
    F3G_UI,      /* PS5's own: the UI masks and the tags */
    F3G_STORE,   /* the frame ring and the outputs (present, as F4i) */
    F3G_N
};
enum
{
    F3OF_UE = 0,   /* optical flow as UE sizes it: luma at the display size, 7 levels */
    F3OF_LITE = 1, /* optical flow as fsr3.inc runs it today: luma 480x270, 3 levels */
    F3OF_PS5 = 2   /* the whole list at today's fsr3.inc sizes, self-owned (its vector field 1280x720) */
};
struct f3_res
{
    bool image;
    uint32_t w, h, mips;
    VkFormat fmt;
    VkImageUsageFlags usage;
    uint64_t bytes; /* buffers */
    uint32_t count;
    int group;
    const char *name;
};
typedef bool (*f3_emit_fn)(void *ctx, const f3_res &r);
static const VkImageUsageFlags F3_USE = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT; /* fsr3.inc fsr3_image */
static uint32_t f3_mips_full(uint32_t w, uint32_t h)
{
    uint32_t m = 1u, z = w > h ? w : h;
    while (z > 1u)
        z >>= 1, m++;
    return m;
}
static bool f3_img(f3_emit_fn emit, void *ctx, int g, const char *name, uint32_t w, uint32_t h, VkFormat fmt, uint32_t count,
                   uint32_t mips = 1u)
{
    const f3_res r = {true, w, h, mips, fmt, F3_USE, 0u, count, g, name};
    return emit(ctx, r);
}
static bool f3_buf(f3_emit_fn emit, void *ctx, int g, const char *name, uint64_t bytes)
{
    const f3_res r = {false, 0u, 0u, 0u, VK_FORMAT_UNDEFINED, 0u, bytes, 1u, g, name};
    return emit(ctx, r);
}
/* fsr3.inc's optical flow at 480x270, 3 levels, one direction (its own images and buffers, fsr3_init) */
static bool f3_list_of_lite(f3_emit_fn emit, void *ctx)
{
    uint32_t lw = F3_LITE_LW, lh = F3_LITE_LH, fw0 = 0, fh0 = 0;
    for (int l = 0; l < F3_LITE_LEVELS; l++)
    {
        if (l > 0)
            lw = (lw + 1u) / 2u, lh = (lh + 1u) / 2u;
        const uint32_t fw = (lw + 7u) / 8u, fh = (lh + 7u) / 8u;
        if (l == 0)
            fw0 = fw, fh0 = fh;
        if (!f3_img(emit, ctx, F3G_OF, "OF luma", lw, lh, VK_FORMAT_R8_UINT, 2u) ||
            !f3_img(emit, ctx, F3G_OF, "OF vectors raw / filtered / predicted", fw, fh, VK_FORMAT_R16G16_SFLOAT, 3u))
            return false;
    }
    return f3_img(emit, ctx, F3G_OF, "OF fields B->A, A->B x2", fw0, fh0, VK_FORMAT_R16G16_SFLOAT, 3u) &&
           f3_buf(emit, ctx, F3G_OF, "OF histogram", 9u * 64u * 4u) && f3_buf(emit, ctx, F3G_OF, "OF scene change", 64u) &&
           f3_buf(emit, ctx, F3G_OF, "OF keys", (uint64_t)fw0 * fh0 * 4u * 2u);
}
/* every resource of the frame generator, in the order it would be made (design 10.3). mrw x mrh: the largest render
 * it takes (the launch render); dw x dh: the display buffers it interpolates (the store's) */
static bool fsr3fg_list(uint32_t mrw, uint32_t mrh, uint32_t dw, uint32_t dh, int of_mode, f3_emit_fn emit, void *ctx)
{
    if (of_mode == F3OF_PS5)
    {
        /* today's fsr3.inc sizes, but owning what it borrows from MOTION today: levels 1..9 of a 2560x1440 ring (from
         * 1280x720, two sets), the scatter keys at 1280x720, the UI masks and tags */
        if (!f3_list_of_lite(emit, ctx) ||
            !f3_img(emit, ctx, F3G_SHARED, "dual depth + MV history", F3_PS5_MW, F3_PS5_MH, VK_FORMAT_R16G16B16A16_SFLOAT, 3u))
            return false;
        uint32_t lw = F3_PS5_MW, lh = F3_PS5_MH;
        for (int l = 1; l <= FG_LEVELS; l++)
        {
            if (l > 1)
                lw = (lw + 1u) / 2u, lh = (lh + 1u) / 2u;
            if (!f3_img(emit, ctx, F3G_DISPLAY, "pyramid level", lw, lh, VK_FORMAT_R16G16B16A16_SFLOAT, 2u))
                return false;
        }
        return f3_buf(emit, ctx, F3G_RENDER, "scatter keys", (uint64_t)F3_PS5_MW * F3_PS5_MH * 8u) &&
               f3_buf(emit, ctx, F3G_UI, "tags", FG_TAGS_BYTES) && f3_buf(emit, ctx, F3G_UI, "UI masks", FG_MASK_BYTES);
    }
    /* shared, two sets (U3): the previous frame's are needed for disocclusion */
    if (!f3_img(emit, ctx, F3G_SHARED, "dilated depth", mrw, mrh, VK_FORMAT_R32_SFLOAT, 2u) ||
        !f3_img(emit, ctx, F3G_SHARED, "dilated MVs", mrw, mrh, VK_FORMAT_R16G16_SFLOAT, 2u) ||
        !f3_img(emit, ctx, F3G_SHARED, "reconstructed previous depth", mrw, mrh, VK_FORMAT_R32_UINT, 2u))
        return false;
    /* interpolation at the render size (U6) */
    if (!f3_img(emit, ctx, F3G_RENDER, "reconstructed depth (interpolated)", mrw, mrh, VK_FORMAT_R32_UINT, 1u) ||
        !f3_img(emit, ctx, F3G_RENDER, "game MV field X / Y", mrw, mrh, VK_FORMAT_R32_UINT, 2u) ||
        !f3_img(emit, ctx, F3G_RENDER, "optical flow MV field X / Y", mrw, mrh, VK_FORMAT_R32_UINT, 2u) ||
        !f3_img(emit, ctx, F3G_RENDER, "disocclusion mask", mrw, mrh, VK_FORMAT_R8G8_UNORM, 1u))
        return false;
    /* interpolation at the display size (U6); no previous-interpolation-source image: the ring's previous frame is it */
    const uint32_t pw = (dw + 1u) / 2u, ph = (dh + 1u) / 2u;
    if (!f3_img(emit, ctx, F3G_DISPLAY, "inpainting pyramid", pw, ph, VK_FORMAT_R16G16B16A16_SFLOAT, 1u, f3_mips_full(pw, ph)) ||
        !f3_img(emit, ctx, F3G_DISPLAY, "inpainting mask", dw, dh, VK_FORMAT_R8_UNORM, 1u))
        return false;
    /* optical flow (U5) */
    if (of_mode == F3OF_UE)
    {
        const uint32_t vw = (dw + 7u) / 8u, vh = (dh + 7u) / 8u;
        if (!f3_img(emit, ctx, F3G_OF, "OF luma, 7 levels", dw, dh, VK_FORMAT_R8_UINT, 2u, 7u) ||
            !f3_img(emit, ctx, F3G_OF, "OF vectors, 7 levels", vw, vh, VK_FORMAT_R16G16_SINT, 2u, 7u) ||
            !f3_img(emit, ctx, F3G_OF, "OF vectors out", vw, vh, VK_FORMAT_R16G16_SINT, 1u) ||
            !f3_buf(emit, ctx, F3G_OF, "OF histogram", 9u * 64u * 4u) || !f3_buf(emit, ctx, F3G_OF, "OF scene change", 64u))
            return false;
    }
    else if (!f3_list_of_lite(emit, ctx))
        return false;
    /* PS5's own: the UI masks and the tags (as MOTION's) */
    return f3_buf(emit, ctx, F3G_UI, "tags", FG_TAGS_BYTES) && f3_buf(emit, ctx, F3G_UI, "UI masks", FG_MASK_BYTES);
}
/* the store, as f4fg_build places it: the frame ring 3 x LSFG and `outputs` x RGBA8 output images */
static bool f3_list_store(uint32_t outputs, f3_emit_fn emit, void *ctx)
{
    const VkImageUsageFlags ring_use = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                       VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    const VkImageUsageFlags out_use = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                      VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const f3_res ring = {true, LSFG_W, LSFG_H, 1u, LSFG_FORMAT, ring_use, 0u, 3u, F3G_STORE, "frame ring"};
    const f3_res out = {true, LSFG_W, LSFG_H, 1u, VK_FORMAT_R8G8B8A8_UNORM, out_use, 0u, outputs, F3G_STORE, "output"};
    return emit(ctx, ring) && emit(ctx, out);
}
/* the dry run's emitter: the driver asked once for each distinct resource, every copy placed as f4fg_build places */
struct f3_dry
{
    VkDevice device;
    uint64_t gran;
    struct
    {
        bool image;
        uint32_t w, h, mips;
        VkFormat fmt, used; /* used: fmt, or the stand-in the driver took in its place (F4m-2) */
        VkImageUsageFlags usage;
        uint64_t bytes;
        VkMemoryRequirements req;
    } cache[64];
    VkPhysicalDevice phys;
    char subs[320]; /* F4m-2: "name fmt->stand-in (rc, features)", one per refused format */
    int ncache;
    uint32_t queries;
    /* this run */
    uint64_t at, raw, align_max, grp[F3G_N];
    uint32_t images, buffers;
    char refused[200];
};
static f3_dry g_f3d; /* module start only (f4_defer), then read by nothing: no lock */
static uint32_t f3_bpp(VkFormat f)
{
    switch (f)
    {
    case VK_FORMAT_R8_UINT:
    case VK_FORMAT_R8_UNORM:
        return 1u;
    case VK_FORMAT_R8G8_UNORM:
    case VK_FORMAT_R16_UINT:
    case VK_FORMAT_R16_SFLOAT:
        return 2u;
    case VK_FORMAT_R16G16B16A16_SFLOAT:
        return 8u;
    default:
        return 4u; /* R32 / RG16 / RGBA8 / A2B10G10R10 */
    }
}
/* F4m-2: formats to size an image with when the driver refuses the FSR3 one as a storage image - the same size first,
 * then larger (a real port would need the same stand-in, so the pool is honest); 0 ends the list */
static VkFormat f3_standin(VkFormat f, int i)
{
    static const VkFormat rg8[] = {VK_FORMAT_R16_UINT, VK_FORMAT_R32_UINT, VK_FORMAT_UNDEFINED};
    static const VkFormat r8u[] = {VK_FORMAT_R8_UINT, VK_FORMAT_R16_UINT, VK_FORMAT_R32_UINT, VK_FORMAT_UNDEFINED};
    static const VkFormat r8i[] = {VK_FORMAT_R8_UNORM, VK_FORMAT_R16_UINT, VK_FORMAT_R32_UINT, VK_FORMAT_UNDEFINED};
    const VkFormat *l = f == VK_FORMAT_R8G8_UNORM ? rg8 : f == VK_FORMAT_R8_UNORM ? r8u : f == VK_FORMAT_R8_UINT ? r8i : nullptr;
    return l ? l[i] : VK_FORMAT_UNDEFINED;
}
static bool f3_dry_emit(void *p, const f3_res &r)
{
    f3_dry &d = *(f3_dry *)p;
    int k = 0;
    for (; k < d.ncache; k++)
    {
        const auto &e = d.cache[k];
        if (e.image == r.image && (r.image ? e.w == r.w && e.h == r.h && e.mips == r.mips && e.fmt == r.fmt && e.usage == r.usage
                                           : e.bytes == r.bytes))
            break;
    }
    VkMemoryRequirements req;
    VkFormat used = r.fmt;
    if (k < d.ncache)
        req = d.cache[k].req, used = d.cache[k].used;
    else
    {
        d.queries++;
        VkResult rc = VK_SUCCESS;
        bool ok = r.image ? f4fg_req_image(d.device, r.w, r.h, r.fmt, r.usage, r.mips, &req, &rc)
                          : f4fg_req_buffer(d.device, r.bytes, &req);
        if (!ok && r.image)
        {
            /* F4m-2: say what the driver offers for the format, then size it with a stand-in it takes */
            VkFormatProperties fp = {};
            if (d.phys)
                vkGetPhysicalDeviceFormatProperties(d.phys, r.fmt, &fp);
            VkFormat sub = VK_FORMAT_UNDEFINED;
            for (int i = 0; (sub = f3_standin(r.fmt, i)) != VK_FORMAT_UNDEFINED; i++)
                if (f4fg_req_image(d.device, r.w, r.h, sub, r.usage, r.mips, &req))
                    break;
            const size_t n = strlen(d.subs);
            if (n + 2 < sizeof(d.subs))
                snprintf(d.subs + n, sizeof(d.subs) - n, "%s%s format %d -> %d (rc %d, optimal features %#x)", n ? "; " : "",
                         r.name, (int)r.fmt, (int)sub, (int)rc, (unsigned)fp.optimalTilingFeatures);
            if (sub != VK_FORMAT_UNDEFINED)
                ok = true, used = sub;
        }
        if (!ok)
        {
            if (r.image)
                snprintf(d.refused, sizeof(d.refused), "%s, %ux%u, format %d, %u mip(s), no stand-in taken either", r.name,
                         r.w, r.h, (int)r.fmt, r.mips);
            else
                snprintf(d.refused, sizeof(d.refused), "%s, %llu bytes", r.name, (unsigned long long)r.bytes);
            return false;
        }
        if (d.ncache < (int)(sizeof(d.cache) / sizeof(d.cache[0])))
        {
            auto &e = d.cache[d.ncache++];
            e.image = r.image, e.w = r.w, e.h = r.h, e.mips = r.mips, e.fmt = r.fmt, e.usage = r.usage, e.bytes = r.bytes;
            e.req = req, e.used = used;
        }
    }
    uint64_t raw = r.bytes;
    if (r.image)
    {
        raw = 0;
        for (uint32_t m = 0; m < (r.mips ? r.mips : 1u); m++)
        {
            const uint32_t mw = r.w >> m ? r.w >> m : 1u, mh = r.h >> m ? r.h >> m : 1u;
            raw += (uint64_t)mw * mh * f3_bpp(used);
        }
    }
    for (uint32_t i = 0; i < r.count; i++)
    {
        const uint64_t before = d.at;
        f4fg_place_req(req, d.gran, &d.at, &d.align_max);
        d.grp[r.group] += d.at - before;
        d.raw += raw;
        if (r.image)
            d.images++;
        else
            d.buffers++;
    }
    return true;
}
static void f3_dry_begin(uint64_t start)
{
    g_f3d.at = start;
    g_f3d.raw = g_f3d.align_max = 0;
    for (int g = 0; g < F3G_N; g++)
        g_f3d.grp[g] = 0;
    g_f3d.images = g_f3d.buffers = 0;
}
/* the pools the dry run measured (+ F4FG_MARGIN, 2 MiB rounded, as f4fg_build): UE, UE with a 4-image store, UE at
 * 1280x720, LITE-OF, PS5-LITE; 0 = not measured */
enum
{
    F3P_UE,
    F3P_UE4,
    F3P_UE720,
    F3P_LITE,
    F3P_PS5,
    F3P_N
};
static uint64_t g_f4m_pool[F3P_N] = {};
static bool g_f4m_dry_ok = false;
static double f3_mib(uint64_t v)
{
    return (double)v / 1048576.0;
}
/* F5d S0: vkloader/vk_mem_alloc.cpp - the allocator's own blocks one by one (size, unused, largest unused range) */
extern "C" uint32_t ps5vma_default_blocks(VmaAllocator a, uint32_t max, uint32_t *type, VkDeviceSize *size,
                                          VkDeviceSize *unused, VkDeviceSize *range_max);
static void f4m_fsr3_verdict(const char *when)
{
    if (!g_f4m_dry_ok)
        return;
    uint64_t big = 0, sum = 0;
    f4fg_free(&big, &sum);
    /* the allocator's own blocks, unused: what VMA holds beyond its allocations, less the free part of the two pools
     * (printed only, not decided on) */
    uint64_t slack = 0;
    {
        VmaBudget bud[VK_MAX_MEMORY_HEAPS] = {};
        vmaGetHeapBudgets(g_f4.va, bud);
        uint64_t blk = 0, used = 0;
        for (uint32_t i = 0; i < VK_MAX_MEMORY_HEAPS; i++)
            blk += bud[i].statistics.blockBytes, used += bud[i].statistics.allocationBytes;
        uint64_t pool_free = 0;
        const VmaPool pools[2] = {g_f4.pool, g_f4fg_pool};
        for (int i = 0; i < 2; i++)
            if (pools[i] != VK_NULL_HANDLE)
            {
                VmaDetailedStatistics st = {};
                vmaCalculatePoolStatistics(g_f4.va, pools[i], &st);
                pool_free += st.statistics.blockBytes - st.statistics.allocationBytes;
            }
        const uint64_t unused = blk > used ? blk - used : 0;
        slack = unused > pool_free ? unused - pool_free : 0;
    }
    /* F5d S0 (THIET-KE-F5D-X4.md 3): those blocks one by one - their size, unused bytes and largest unused range (one
     * image needs one range of its size in one block: option C's question). Printed only */
    char blocks[300];
    {
        enum
        {
            SHOW = 6
        };
        uint32_t bt[SHOW] = {};
        VkDeviceSize bs[SHOW] = {}, bu[SHOW] = {}, br[SHOW] = {};
        const uint32_t nb = ps5vma_default_blocks(g_f4.va, SHOW, bt, bs, bu, br);
        int at = snprintf(blocks, sizeof(blocks), " (%u block%s, MiB size / unused / largest unused range:", nb,
                          nb == 1u ? "" : "s");
        for (uint32_t i = 0; i < nb && i < (uint32_t)SHOW && at > 0 && at < (int)sizeof(blocks); i++)
            at += snprintf(blocks + at, sizeof(blocks) - (size_t)at, "%s type %u %.1f / %.1f / %.1f", i ? "," : "", bt[i],
                           f3_mib(bs[i]), f3_mib(bu[i]), f3_mib(br[i]));
        if (at > 0 && at < (int)sizeof(blocks))
            snprintf(blocks + at, sizeof(blocks) - (size_t)at, "%s)", nb > (uint32_t)SHOW ? ", ..." : nb ? "" : " none");
    }
    const int64_t avail = (int64_t)sum + (int64_t)g_f4.pool_bytes + (int64_t)g_f4fg_pool_bytes;
    double keep[F3P_N];
    const char *v[F3P_N];
    for (int i = 0; i < F3P_N; i++)
    {
        const int64_t k = avail - (int64_t)g_f4m_need_1440 - (int64_t)g_f4m_pool[i];
        keep[i] = (double)k / 1048576.0;
        v[i] = k >= (int64_t)F4FG_HEADROOM ? "FITS" : "SHORT";
    }
    char s[1000]; /* flog keeps 1023 bytes */
    snprintf(s, sizeof(s),
             "F4m: FSR3 FG beside FSR4 (%s): kernel free %.1f MiB in all, largest block %.1f | held now: FSR4 %.1f, MOTION's "
             "pool %.1f | FSR4 with its 1440p pairs only: %.1f | the allocator's own blocks: %.1f MiB unused%s | the game "
             "would keep: UE %.1f, UE 4-image %.1f, UE@720 %.1f, LITE-OF %.1f, PS5-LITE %.1f MiB (%.0f wanted) -> UE %s, UE "
             "4-image %s, UE@720 %s, LITE-OF %s, PS5-LITE %s",
             when, f3_mib(sum), f3_mib(big), f3_mib(g_f4.pool_bytes), f3_mib(g_f4fg_pool_bytes), f3_mib(g_f4m_need_1440),
             f3_mib(slack), blocks, keep[F3P_UE], keep[F3P_UE4], keep[F3P_UE720], keep[F3P_LITE], keep[F3P_PS5],
             f3_mib(F4FG_HEADROOM), v[F3P_UE], v[F3P_UE4], v[F3P_UE720], v[F3P_LITE], v[F3P_PS5]);
    F4L("%s\n", s);
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 %s\n", s);
}
/* module start, after f4fg_build (f4_defer): the sizes, the pools, the first verdict */
static void f4m_fsr3_dry(VkDevice device, VmaAllocator allocator)
{
    uint32_t z[4] = {0u, 0u, 0u, 0u};
    if (mv_plausible(MV_OBJ_FALLBACK))
        for (int i = 0; i < 4; i++)
            z[i] = ul_ld32(MV_OBJ_FALLBACK, 0x44 + 4 * i);
    if (z[0] < 180u || z[0] > 7680u || z[1] < 180u || z[1] > 7680u)
    {
        F4L("F4m: FSR3 FG dry run stopped: the game's upscaler holds no plausible render size at module start (%u x %u)\n",
            z[0], z[1]);
        return;
    }
    const uint32_t mrw = z[0], mrh = z[1], dw = LSFG_W, dh = LSFG_H;
    VmaAllocatorInfo vai = {};
    vmaGetAllocatorInfo(allocator, &vai);
    VkPhysicalDeviceProperties pp = {};
    vkGetPhysicalDeviceProperties(vai.physicalDevice, &pp);
    g_f3d.device = device;
    g_f3d.phys = vai.physicalDevice;
    g_f3d.gran = pp.limits.bufferImageGranularity ? pp.limits.bufferImageGranularity : 1u;
    g_f3d.ncache = 0;
    g_f3d.queries = 0;
    g_f3d.refused[0] = 0;
    g_f3d.subs[0] = 0;
    const uint64_t t0 = tsc();
    auto pool = [](uint64_t at) { return f4fg_align(at + F4FG_MARGIN, 2ull << 20); };
    bool ok = true;
    /* the store: 5 images (as F4i) and 4 (one output) */
    f3_dry_begin(0);
    ok = f3_list_store(2u, f3_dry_emit, &g_f3d);
    const uint64_t store5 = g_f3d.at;
    f3_dry_begin(0);
    ok = ok && f3_list_store(1u, f3_dry_emit, &g_f3d);
    const uint64_t store4 = g_f3d.at;
    /* UE at the launch render, placed after the 5-image store: the first line's numbers */
    uint64_t grp[F3G_N] = {}, raw = 0, amax = 0;
    uint32_t nimg = 0, nbuf = 0;
    if (ok)
    {
        f3_dry_begin(store5);
        ok = fsr3fg_list(mrw, mrh, dw, dh, F3OF_UE, f3_dry_emit, &g_f3d);
        for (int g = 0; g < F3G_N; g++)
            grp[g] = g_f3d.grp[g];
        raw = g_f3d.raw, amax = g_f3d.align_max, nimg = g_f3d.images, nbuf = g_f3d.buffers;
        g_f4m_pool[F3P_UE] = pool(g_f3d.at);
    }
    const uint64_t placed_ue = g_f3d.at - store5;
    if (ok)
    {
        f3_dry_begin(store4);
        ok = fsr3fg_list(mrw, mrh, dw, dh, F3OF_UE, f3_dry_emit, &g_f3d);
        g_f4m_pool[F3P_UE4] = pool(g_f3d.at);
    }
    if (ok)
    {
        f3_dry_begin(store5);
        ok = fsr3fg_list(1280u, 720u, dw, dh, F3OF_UE, f3_dry_emit, &g_f3d);
        g_f4m_pool[F3P_UE720] = pool(g_f3d.at);
    }
    uint64_t of_lite = 0;
    if (ok)
    {
        f3_dry_begin(store5);
        ok = fsr3fg_list(mrw, mrh, dw, dh, F3OF_LITE, f3_dry_emit, &g_f3d);
        of_lite = g_f3d.grp[F3G_OF];
        g_f4m_pool[F3P_LITE] = pool(g_f3d.at);
    }
    if (ok)
    {
        f3_dry_begin(store5);
        ok = fsr3fg_list(mrw, mrh, dw, dh, F3OF_PS5, f3_dry_emit, &g_f3d);
        g_f4m_pool[F3P_PS5] = pool(g_f3d.at);
    }
    if (g_f3d.subs[0])
    {
        F4L("F4m: the driver refuses some FSR3 formats as storage images; sized with a stand-in it takes (the same size "
            "or larger - a real FSR3 port needs the same): %s\n", g_f3d.subs);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4m: FSR3 formats refused, stand-ins used: %s\n", g_f3d.subs);
    }
    if (!ok)
    {
        F4L("F4m: FSR3 FG dry run stopped: the driver refused a throw-away image or buffer (%s)\n", g_f3d.refused);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
             "fsr4 F4m: FSR3 FG dry run stopped: the driver refused a throw-away image or buffer (%s)\n", g_f3d.refused);
        return;
    }
    F4L("F4m: FSR3 FG as UE sizes it (dry run, nothing kept): display %ux%u, max render %ux%u | shared (dilated depth, "
        "dilated MVs, reconstructed depth, x2) %.1f MiB | interpolation at render size %.1f | at display size (inpainting "
        "pyramid %ux%u, mask) %.1f | optical flow UE (luma %ux%u, 7 levels x2) %.1f, LITE (luma %ux%u, 3 levels) %.1f | UI "
        "masks %.1f | no previous-source image (the ring's previous frame) | %u images, %u buffers, largest alignment %llu "
        "KiB, granularity %llu, padding over the raw sizes %.1f MiB\n",
        dw, dh, mrw, mrh, f3_mib(grp[F3G_SHARED]), f3_mib(grp[F3G_RENDER]), (dw + 1u) / 2u, (dh + 1u) / 2u,
        f3_mib(grp[F3G_DISPLAY]), dw, dh, f3_mib(grp[F3G_OF]), F3_LITE_LW, F3_LITE_LH, f3_mib(of_lite), f3_mib(grp[F3G_UI]), nimg,
        nbuf, (unsigned long long)(amax >> 10), (unsigned long long)g_f3d.gran,
        placed_ue > raw ? f3_mib(placed_ue - raw) : 0.0);
    F4L("F4m: FSR3 FG store: ring 3 + outputs 2 x %ux%u = %.1f MiB (with one output %.1f)\n", dw, dh, f3_mib(store5),
        f3_mib(store4));
    char motion[64];
    if (g_f4fg_need)
        snprintf(motion, sizeof(motion), "%.1f", f3_mib(g_f4fg_need));
    else
        snprintf(motion, sizeof(motion), "not sized (Frame gen OFF at launch)");
    F4L("F4m: FSR3 FG pools (+ %.0f MiB margin each): UE @ %ux%u %.1f MiB (4-image store %.1f) | UE @ 1280x720 %.1f | "
        "LITE-OF @ %ux%u %.1f | PS5-LITE (today's fsr3.inc sizes, self-owned) %.1f | MOTION as F4i sizes it %s\n",
        f3_mib(F4FG_MARGIN), mrw, mrh, f3_mib(g_f4m_pool[F3P_UE]), f3_mib(g_f4m_pool[F3P_UE4]),
        f3_mib(g_f4m_pool[F3P_UE720]), mrw, mrh, f3_mib(g_f4m_pool[F3P_LITE]), f3_mib(g_f4m_pool[F3P_PS5]), motion);
    F4L("F4m: FSR3 FG dry run: %u driver queries for %d distinct resources, %llu ms\n", g_f3d.queries, g_f3d.ncache,
        (unsigned long long)(TSC_NS(t0, tsc()) / 1000000ull));
    g_f4m_dry_ok = true;
    f4m_fsr3_verdict("module start");
}
#endif /* G6_FSR4_FG */

/* module_start: the device and the allocator are left here, and (F4b) FSR4's memory is reserved; the rest is made when
 * FSR4 is first picked */
static void *f4_status_thread(void *);
static void gfxset_tick(const char *rkeys, unsigned real_x100); /* gfxset.inc (F4z): the game's graphics settings */
static void gs_up_start(uint64_t k0); /* gfxset.inc (F4z3): the gfx-up fuse's memory check at module start */
static void rstat_start(void);                 /* fsr4_rstat.inc: the overlay's DRAWS / GPU TIME */
static void rstat_tick(char *out, size_t cap); /* ... their keys, once a second */
static int rstat_busy_pct(void);              /* F5f: ... and the GPU busy share for the stats bar (-1: not known) */
alignas(0x4000) static uint8_t g_f4_status_stack[256u * 1024u];
static void f4_defer(VkDevice device, VmaAllocator allocator, uint32_t qf)
{
    g_f4.dev = device;
    g_f4.va = allocator;
    g_f4.qf = qf;
    g_f4.var = -1;
    {
        const int fd = open(F4_LOG, O_WRONLY | O_CREAT | O_TRUNC, 0777); /* a new log each session */
        if (fd >= 0)
            close(fd);
    }
    F4L("F4b (FSR4 fork) F4i F4j F4k F4l F4m F4u F4v F4w F4x F5: module start; student weights: %s; teacher: %s\n", F4_WEIGHTS, F4_TEACHER);
#if G6_FSR4_FG
    /* F4i: Frame gen asked at launch - FSR4 keeps its 1440p-output pairs only and the Output row stays at 1440P, so
     * that memory goes to MOTION (f4fg_build, after the reservation) */
    g_f4fg_asked = sw_on(F4FG_FLAG);
    if (g_f4fg_asked)
    {
        __atomic_store_n(&g_ul_out_ok, false, __ATOMIC_RELEASE);
        F4L("F4i: Frame gen ON at launch (" F4FG_FLAG "): with the diet store beside FSR4's 4K pairs if the kernel has "
            "both (F4q, the line below); else FSR4's 4K-output pairs are left out of its reservation and the Output row "
            "starts at 1440P - picking 4K stops MOTION for this session and gives its store to those pairs (F4n)\n");
    }
    else
        F4L("F4i: Frame gen OFF at launch (the menu's Frame gen row, then restart the game): real frames only\n");
#endif
    f4_mem_report("module start, before FSR4's reservation", 0, true);
#if G6_FSR4_FG
    {
        uint64_t big = 0, sum = 0; /* F4z3 (THIET-KE-F4Z3 4.3): K0 for the gfx-up fuse - the kernel's, never f4q_kfree */
        f4_kernel_free(&big, &sum); /* the game's memory, also on a Pro with a pool (f4fg_free reads the pool there) */
        gs_up_start(sum); /* without Frame gen in the build: no baseline, the fuse stays off */
    }
#endif
    /* F4b: FSR4's memory NOW, while the kernel still has it (on the console every chain failed for memory when it was
     * asked for at the first pick, after the game's resets): one block for the largest chain - both its output-size
     * images, the recurrent state, the scratch buffer - plus the weights, the UBOs, the shared small images and a
     * margin; kept for the session, every chain cut from it (a VMA pool of exactly one block). */
    {
        /* F4c: each chain's own need - its three output-size images, its scratch, its weights - and the block is the
         * largest of them + a margin (alignment between images and buffers, the UBOs, the 8x8 / exposure images),
         * if that is 400 MiB at the most; else the teacher pairs that do not fit are left out (their size pair then
         * shows GAME TAA under FSR4 FULL) and the block is the largest of the rest */
        const uint64_t margin = 16ull << 20, cap = 400ull << 20;
        uint64_t one[F4_NVAR], need = 0, need_all = 0; /* F4j: need_all = the block with the 4K pairs kept too */
        uint64_t need_1440 = 0;                        /* F4m: the block with the 1440p-output pairs only */
#if G6_FSR4_FG
        /* F4q 2: Frame gen asked - the diet store beside FSR4 WITH its 4K pairs, if the kernel has both (decided here,
         * before anything is reserved); else F4n's layout below (the 4K pairs left out, given back when 4K is picked) */
        uint64_t diet_take = 0;
        if (g_f4fg_asked)
        {
            uint64_t all = 0, n1440 = 0; /* F5: n1440 = the block with the 1440p-output pairs only (need_1440 below) */
            for (int v = 0; v < F4_NVAR; v++)
            {
                const f4_variant &V = f4_var_tab[v];
                uint64_t o = (uint64_t)V.ow * V.oh * (8u + 8u + 4u) + V.scratch;
                for (int i = 0; i < F4_NW; i++)
                    if (f4_w_used(V, i))
                        o += f4_w_tab[i].bytes + 0x10000u;
                const bool over = V.family == 1 && ((o + margin + 0x1fffffull) & ~0x1fffffull) > cap;
                if (!over && o > all)
                    all = o;
                if (!over && V.oh != 2160u && o > n1440)
                    n1440 = o;
            }
            all = (all + margin + 0x1fffffull) & ~0x1fffffull;
            if (n1440)
                n1440 = (n1440 + margin + 0x1fffffull) & ~0x1fffffull;
            g_f4q_diet = f4q_diet_decide(device, allocator, all, n1440, &diet_take);
        }
        /* F5: the x3 layout is the diet store too, but FSR4 keeps its 1440p pairs only - the 4K pairs are left out as in
         * F4n's layout (and come back the same way if Frame gen is then not built: f4n_after_fg (b)) */
        const bool fg_holds_4k = g_f4fg_asked && (!g_f4q_diet || g_f5_x3 || g_f4o_lsfg); /* F4o: LSFG's layout too */
#endif
        for (int v = 0; v < F4_NVAR; v++)
        {
            const f4_variant &V = f4_var_tab[v];
            one[v] = (uint64_t)V.ow * V.oh * (8u + 8u + 4u) + V.scratch;
            for (int i = 0; i < F4_NW; i++)
                if (f4_w_used(V, i))
                    one[v] += f4_w_tab[i].bytes + 0x10000u;
            const bool over = V.family == 1 && ((one[v] + margin + 0x1fffffull) & ~0x1fffffull) > cap;
#if G6_FSR4_FG
            const bool fg_out = fg_holds_4k && V.oh == 2160u; /* F4i: Frame gen holds the 4K pairs' memory (not F4q's diet) */
#else
            const bool fg_out = false;
#endif
            g_f4.left_out[v] = over || fg_out;
            g_f4n_fg_out[v] = fg_out && !over; /* F4n: Output 4K brings these back */
            if (!over && V.oh == 2160u)
            {
                /* F4n: what a 4K chain keeps in FSR4's block once history + reprojected sit in the Frame gen store */
                const uint64_t two = (uint64_t)V.ow * V.oh * 16u, rest = one[v] > two ? one[v] - two : 0;
                g_f4n_rest = rest > g_f4n_rest ? rest : g_f4n_rest;
            }
            F4L("  chain %-8s (%s, %s): %d kernels, needs %.1f MiB%s%s%s\n", V.name, V.family ? "FSR4 FULL" : "FSR4", V.what,
                V.nk, (double)one[v] / 1048576.0,
                over     ? " - LEFT OUT: over the 400 MiB the reservation may take"
                : fg_out ? (g_f5_x3      ? " - LEFT OUT while Frame gen x3 runs (F5): Output stays 1440P"
                            : g_f4o_lsfg ? " - LEFT OUT: the Generator row is LSFG at launch (F4o): Output stays 1440P"
                                         : " - LEFT OUT while Frame gen runs (F4i); Output 4K brings it back (F4n)")
                         : "",
                f4_untrained(V) ? " - outside the student's trained range (1.333x-2.0x)" : "",
                V.family == 1 && V.oh > 2u * V.lh
                    ? (F4_TEACHER_ULTRA_4U ? " - 3.0x with FSR4's own Ultra Performance model (v07 i8 ultraperf)"
                                           : " - 3.0x with FSR4's QUALITY model (its Ultra Performance model is not embedded)")
                : !(f4_native(V) && V.family == 1) ? ""
                : F4_TEACHER_NATIVE_N              ? " - native AA with FSR4's own Native AA model (v07 i8 native)"
                                                   : " - native AA with FSR4's QUALITY model (its Native AA model is not embedded)");
            if (!g_f4.left_out[v])
                need = one[v] > need ? one[v] : need;
            if (!over)
                need_all = one[v] > need_all ? one[v] : need_all;
            if (!over && V.oh != 2160u)
                need_1440 = one[v] > need_1440 ? one[v] : need_1440;
        }
        need += margin;
        need = (need + 0x1fffffull) & ~0x1fffffull;
        g_f4j_need_all = (need_all + margin + 0x1fffffull) & ~0x1fffffull;
        g_f4m_need_1440 = (need_1440 + margin + 0x1fffffull) & ~0x1fffffull;
#if G6_FSR4_FG
        if (g_f4q_diet && !g_f5_x3 && !g_f4o_lsfg && diet_take)
            need = diet_take; /* F4q: all the pairs (rung 2: 8 MiB less margin); F5 x3: the 1440p pairs, as sized here */
#endif
        VmaAllocationCreateInfo aci = {};
        aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;
        uint32_t type = 0;
        VkResult r = vmaFindMemoryTypeIndex(allocator, ~0u, &aci, &type);
        VmaPoolCreateInfo pci = {};
        pci.memoryTypeIndex = type;
        pci.blockSize = need;
        pci.minBlockCount = 1; /* allocated here, never given back */
        pci.maxBlockCount = 1;
        g_f4.last_want = need;
        if (r == VK_SUCCESS)
            r = vmaCreatePool(allocator, &pci, &g_f4.pool);
        if (r != VK_SUCCESS)
        {
            g_f4.pool = VK_NULL_HANDLE;
            F4L("reservation: %.1f MiB FAILED %d - FSR4 allocates when it is picked, as F4 did (and may fail the same way)\n",
                (double)need / 1048576.0, (int)r);
            flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 F4: reservation of %.1f MiB FAILED %d - lazy allocation\n",
                 (double)need / 1048576.0, (int)r);
            f4_mem_report("after the failed reservation", need, true);
        }
        else
        {
            g_f4.pool_bytes = need;
            F4L("reservation: %.1f MiB in one block, kept for the session - every chain's images and buffers come from it\n",
                (double)need / 1048576.0);
            f4_mem_report("after FSR4's reservation", 0, true);
        }
    }
    /* F4d: which launch profile runs - the sizes the game's upscaler holds now (as the menu reads them); if it is not
     * sized yet, f4_tick says it at the first upscaler call */
    if (mv_plausible(MV_OBJ_FALLBACK))
    {
        const uint32_t z[4] = {ul_ld32(MV_OBJ_FALLBACK, 0x44), ul_ld32(MV_OBJ_FALLBACK, 0x48), ul_ld32(MV_OBJ_FALLBACK, 0x4c),
                               ul_ld32(MV_OBJ_FALLBACK, 0x50)};
        if (z[0] >= 180u && z[0] <= 7680u && z[1] >= 180u && z[1] <= 7680u && z[2] >= 180u && z[2] <= 7680u && z[3] >= 180u &&
            z[3] <= 7680u)
        {
            f4_log_profile("module start", z[0], z[1], z[2], z[3]);
            g_f4.said_profile = true;
        }
    }
#if G6_FSR4_FG
    if (g_f4fg_asked)
        f4fg_build(device, allocator); /* F4i: MOTION beside FSR4, or nothing (the F4 log says why) */
    if (g_f4fg_asked || sw_on(F4M_DRY_FLAG))
        f4m_fsr3_dry(device, allocator); /* F4m part B: FSR 3.1 FG's memory as UE sizes it, nothing kept */
    if (g_f4fg_asked)
        f4n_after_fg(device, allocator); /* F4n: can Output 4K take MOTION's store - or FSR4's 4K pairs back now */
    f4s_start(); /* F4s: /data/viceFx/ps5-fg-f4s-ms, -off, the unfinished-build marker (FSR3 is built later, on the worker) */
#if G6_FSR4_LSFG
    f4t_start(); /* F4t: /data/viceFx/ps5-fg-f4t-ms, -on, -off, the crash markers (LSFG is built later, on the worker) */
#endif
#endif
    rstat_start(); /* the overlay's DRAWS / GPU TIME: /data/viceFx/ps5-fg-norstat */
    g_f4.deferred = true;
    pthread_attr_t attr;
    pthread_t th = {};
    int rc = -99;
    if (pthread_attr_init(&attr) == 0)
    {
        rc = pthread_attr_setstack(&attr, g_f4_status_stack, sizeof(g_f4_status_stack));
        if (rc == 0)
            rc = pthread_create(&th, &attr, f4_status_thread, nullptr);
        pthread_attr_destroy(&attr);
    }
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt",
         "fsr4 F4c: Upscaler > FSR4 (%s, the student) / FSR4 FULL (%s, the teacher) build their chain when first "
         "picked; frame generation %s; reserved %.1f MiB; student weights: %s; teacher: %s; status thread %d\n",
         F4_FLAG, F4_FLAG_FULL,
         !__atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE) ? "OFF this session (its resources are not made)"
         : g_fg_nomotion ? "ON (F4W: LSFG's store beside FSR4, no MOTION)"
                         : "ON (F4i: MOTION x2 beside FSR4)",
         (double)g_f4.pool_bytes / 1048576.0, F4_WEIGHTS, F4_TEACHER, rc);
}
/* twice a second, with the other switches */
/* WindyFilm (the worker, from f4_poll): the film row's files; a film asked for and not in yet is read from
 * /data/viceFx/ps5-fg-film/ straight into the half of g_f4.film not in use, checked there (wf_film.h), flushed, and only then
 * flipped in. A film that fails is said once and not tried again until the row changes; the one before stays */
static bool f4_film_read(int fd, void *p, size_t n)
{
    uint8_t *q = (uint8_t *)p;
    errno = 0;
    while (n)
    {
        const ssize_t r = read(fd, q, n);
        if (r <= 0)
            return false;
        q += r, n -= (size_t)r;
    }
    return true;
}
/* hdrsdr: the trim's files -> g_f4_hm_word (the worker's poll, live); one F4L line per change */
static void f4_hm_poll(void)
{
    const auto rd = [](const char *path, int def) { return sw_on(path) ? f4r_read_int(path, def) : def; };
    const bool off = sw_on(WF_FLAG_HM_OFF);
    const int g = rd(WF_FLAG_HM_G, 0), gm = rd(WF_FLAG_HM_GAM, 100), sp = rd(WF_FLAG_HM_SAT, 100);
    const uint32_t u = off ? 0u : wf_hm_word(g, gm, sp); /* a block carries it at 224 as wf_hm_vec's floats */
    __atomic_store_n(&g_f4_hm_word, u, __ATOMIC_RELEASE);
    static uint32_t said = ~0u;
    static int said_off = -1;
    if (u != said || (int)off != said_off)
    {
        float gg = 1.0f, gam = 1.0f, s = 1.0f;
        if (u)
            wf_hm_read(u, &gg, &gam, &s);
        if (said != ~0u || u != 0u || off)
            F4L("hdrsdr: HDR trim %s (asked gain %+d/100 stop, gamma %d %%, saturation %d %%): gain %+.3f stop, "
                "gamma %.3f, saturation %.3f, word %#x; applied only while the output is HDR (SDR untouched)\n",
                off ? "OFF (/data/viceFx/ps5-fg-hdrmatch-off)" : u ? "ON" : "neutral (none)", g, gm, sp, (double)log2f(gg),
                (double)gam, (double)s, u);
        said = u, said_off = off;
    }
}
static char g_f4_film_json[32768];
static wf_entry g_f4_film_list[WF_ID_MAX];
static void f4_film_poll(void)
{
    /* the WINDYFILM page's picks (wf_menu.h) once the menu has them; before that, the files it keeps them in - only the
     * film and its strength while the files are older than WF_FILES_VER (Fable 12-16, 3g: the rows saved under step
     * 4c's meaning start over at the first look's; the menu's wf_load rewrites them and the version) */
    const bool menu = __atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0;
    wf_files ff{WF_FILES_VER, 0, 100, 0, WF_CON_PCT_DEF, WF_HDR_PCT_DEF, 0, WF_GAUGE_DEF, 0, 0, 0, WF_SSTR_DEF, 0};
    if (!menu)
    {
        const auto rd = [](const char *path, int def) { return sw_on(path) ? f4r_read_int(path, def) : def; };
        ff = wf_files_start(wf_files{rd(WF_FLAG_VER, 0), rd(WF_FLAG_ID, 0), rd(WF_FLAG_STR, 100), rd(WF_FLAG_EI, 0),
                                     rd(WF_FLAG_CON, WF_CON_PCT_DEF), rd(WF_FLAG_HDR, WF_HDR_PCT_DEF),
                                     rd(WF_FLAG_GRAIN, 0), rd(WF_FLAG_GAUGE, WF_GAUGE_DEF), rd(WF_FLAG_HAL, 0),
                                     rd(WF_FLAG_BLOOM, 0), rd(WF_FLAG_STREAK, 0), rd(WF_FLAG_SSTR, WF_SSTR_DEF),
                                     rd(WF_FLAG_SCOL, 0)});
    }
    {
        static int said_ao = -1;
        static int64_t said_aov = 0;
        const bool on = sw_on(WF_FLAG_AOFF);
        const int64_t v = on ? wfa_read_i64(WF_FLAG_AOFF) : 0;
        __atomic_store_n(&g_wfa_ao, v, __ATOMIC_RELEASE);
        __atomic_store_n(&g_wfa_ao_on, on ? 1 : 0, __ATOMIC_RELEASE);
        if ((on ? 1 : 0) != said_ao || v != said_aov)
        {
            if (said_ao != -1 || on)
                F4L("WindyFilm A: %s\n", !on ? "found by the search (" WF_FLAG_AOFF " gone)"
                                    : v == 0 ? "off by hand (" WF_FLAG_AOFF " 0): the old k"
                                             : "by hand at the texel's offset in " WF_FLAG_AOFF);
            said_ao = on ? 1 : 0, said_aov = v;
        }
        /* Fable 12-17: A's k is used once found and trusted, unless WF_FLAG_ANOUSE; WF_FLAG_AK trims its constant */
        static int said_nouse = -1, said_ak = -1;
        const int nouse = sw_on(WF_FLAG_ANOUSE) ? 1 : 0;
        __atomic_store_n(&g_wfa_nouse_on, nouse, __ATOMIC_RELEASE);
        if (nouse != said_nouse)
        {
            if (said_nouse != -1 || nouse)
                F4L("WindyFilm A: %s\n", nouse ? "searched and logged, NOT used (" WF_FLAG_ANOUSE "): the r-curve's k"
                                               : "used once found and trusted (no " WF_FLAG_ANOUSE ")");
            said_nouse = nouse;
        }
        int akh = sw_on(WF_FLAG_AK) ? f4r_read_int(WF_FLAG_AK, 70) : 70;
        akh = akh < 30 ? 30 : akh > 150 ? 150 : akh;
        g_wfa_ak = (float)akh / 100.0f;
        if (akh != said_ak)
        {
            if (said_ak != -1 || akh != 70)
                F4L("WindyFilm A: k = A x r x %.2f (" WF_FLAG_AK " %d)\n", (double)akh / 100.0, akh);
            said_ak = akh;
        }
    }
    {
        static int said_km = -100000;
        const int km = wf_kmax_clamp(sw_on(WF_FLAG_KMAX) ? f4r_read_int(WF_FLAG_KMAX, WF_KMAX_DEF) : WF_KMAX_DEF);
        __atomic_store_n(&g_f4_film_kmax, km, __ATOMIC_RELEASE);
        if (km != said_km)
        {
            if (said_km != -100000 || km != WF_KMAX_DEF)
                F4L("WindyFilm: k %s (" WF_FLAG_KMAX " %d)\n",
                    km > 0 ? "AUTO, capped" : km == 0 ? "AUTO, no cap (the first look as it was)" : "FIXED", km);
            said_km = km;
        }
        static int said_ko = -1;
        const int ko = sw_on(WF_FLAG_KOLD) ? 1 : 0;
        __atomic_store_n(&g_f4_film_kold, ko, __ATOMIC_RELEASE);
        if (ko != said_ko)
        {
            if (said_ko != -1 || ko)
                F4L("WindyFilm: k %s\n", ko ? "the old AUTO (" WF_FLAG_KOLD " is there): the chain's own metering"
                                            : "from the game's r by the measured curve (PROMPT-5; no " WF_FLAG_KOLD ")");
            said_ko = ko;
        }
    }
    const int want = menu ? __atomic_load_n(&g_wf_live_id, __ATOMIC_ACQUIRE)
                          : ff.id;
    const int str = menu ? __atomic_load_n(&g_wf_live_str, __ATOMIC_ACQUIRE)
                         : ff.str;
    const int ei = menu ? __atomic_load_n(&g_wf_live_ei, __ATOMIC_ACQUIRE)
                        : ff.ei;
    const int con = menu ? __atomic_load_n(&g_wf_live_con, __ATOMIC_ACQUIRE)
                         : ff.con;
    const int hdr = menu ? __atomic_load_n(&g_wf_live_hdr, __ATOMIC_ACQUIRE)
                         : ff.hdr;
    const int gl = menu ? __atomic_load_n(&g_wf_live_grain, __ATOMIC_ACQUIRE)
                        : ff.grain;
    const int gg = menu ? __atomic_load_n(&g_wf_live_gauge, __ATOMIC_ACQUIRE)
                        : ff.gauge;
    const int hl = menu ? __atomic_load_n(&g_wf_live_hal, __ATOMIC_ACQUIRE)
                        : ff.hal;
    const int bl = menu ? __atomic_load_n(&g_wf_live_bloom, __ATOMIC_ACQUIRE)
                        : ff.bloom;
    const int sk = menu ? __atomic_load_n(&g_wf_live_streak, __ATOMIC_ACQUIRE)
                        : ff.streak;
    const int sc = menu ? __atomic_load_n(&g_wf_live_scol, __ATOMIC_ACQUIRE)
                        : ff.scol;
    const int ss = menu ? __atomic_load_n(&g_wf_live_sstr, __ATOMIC_ACQUIRE)
                        : ff.sstr;
    /* FILM3: the halation's strength - the menu's row once it has published (with WF_CAP_HALSTR), its file before */
    const int hst = f4_halstr_idx(menu && (g_wf_caps & WF_CAP_HALSTR) != 0u ? __atomic_load_n(&g_wf_live_halstr, __ATOMIC_ACQUIRE)
                                  : sw_on(WF_FLAG_HALSTR)                  ? f4r_read_int(WF_FLAG_HALSTR, 100)
                                                                           : 100);
    /* FILM3: the mist filter - the menu's row once it has published (with WF_CAP_MIST), its file before */
    const int mst = menu && (g_wf_caps & WF_CAP_MIST) != 0u ? __atomic_load_n(&g_wf_live_mist, __ATOMIC_ACQUIRE)
                    : sw_on(WF_FLAG_MIST)                   ? f4r_read_int(WF_FLAG_MIST, 0)
                                                            : 0;
    {
        static int said_m = -1;
        const int m9 = mst < 0 || mst >= WF_NMIST ? 0 : mst;
        __atomic_store_n(&g_f4_mist, m9, __ATOMIC_RELEASE);
        if (m9 != said_m)
        {
            if (said_m >= 0 || m9 != 0)
                F4L("WindyFilm: the mist filter %s (" WF_FLAG_MIST " %d)%s\n", f4_mist_name(m9), mst,
                    !g_f4.hal_ok && m9 ? " - none this session (no room or no kernel: see the build lines)" : "");
            said_m = m9;
        }
    }
    {
        static int said_h = -1, said_hs = -1;
        const int h4 = (int)wf_hword(hl, bl, sk, sc, ss);
        __atomic_store_n(&g_f4_halstr, hst, __ATOMIC_RELEASE);
        if (hst != said_hs)
        {
            if (said_hs >= 0 || hst != WF_HSTR_DEF)
                F4L("WindyFilm: the halation's strength %d %% (" WF_FLAG_HALSTR ")\n", WF_HSTR_PCT[hst]);
            said_hs = hst;
        }
        __atomic_store_n(&g_f4_hal_lvl, wf_hhal_of((uint32_t)h4), __ATOMIC_RELEASE); /* 3: Wrap (bit 20) */
        __atomic_store_n(&g_f4_bloom_lvl, f4_bloom_of((uint32_t)h4), __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4_streak_lvl, wf_hstreak_of((uint32_t)h4), __ATOMIC_RELEASE); /* 4: the flare (bit 19) */
        __atomic_store_n(&g_f4_scol, (h4 >> 4 & 3) ? h4 >> 6 & 3 : 0, __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4_sstr, (h4 >> 4 & 3) ? h4 >> 8 & 7 : WF_SSTR_DEF, __ATOMIC_RELEASE);
        if (h4 != said_h)
        {
            if (said_h >= 0 || h4 != 0)
                F4L("WindyFilm: the rows ask halation %s, bloom %s, streak %s%s%s\n", WF_HAL_NAMES[wf_hhal_of((uint32_t)h4)],
                    WF_BLOOM_NAMES[f4_bloom_of((uint32_t)h4)], WL_STREAK_NAMES[wf_hstreak_of((uint32_t)h4)],
                    (h4 & 3) == 3 || (h4 >> 11 & 1) ? " (Lab: a row not LAB is OFF, as on the PC)"
                    : (h4 >> 20 & 1)                ? " (Wrap: no bloom with it, as on the PC)"
                                                    : "",
                    !g_f4.hal_ok ? " - none this session (no room or no kernel: see the build lines)" : "");
            said_h = h4;
        }
    }
    {
        /* film_grain_highlights - Even grains only, 0 Kept */
        static int said_hl = -1;
        /* the menu's row once it has published (with WF_CAP_GRAINHL), its file before */
        static_assert(WFX_NGHL == WF_NGHL, "wf_menu.h's Even grain in highlights row and wf_grain.h agree");
        const int hr = menu && (g_wf_caps & WF_CAP_GRAINHL) != 0u ? __atomic_load_n(&g_wf_live_grainhl, __ATOMIC_ACQUIRE)
                       : sw_on(WFX_GHL_FILE)                       ? f4r_read_int(WFX_GHL_FILE, 0)
                                                                   : 0;
        const int h5 = hr < 0 || hr >= WF_NGHL ? 0 : hr;
        __atomic_store_n(&g_f4_grain_hl, h5, __ATOMIC_RELEASE);
        if (h5 != said_hl)
        {
            if (said_hl >= 0 || h5 != 0)
                F4L("WindyFilm: Even grain in highlights %s (" WFX_GHL_FILE " %d)\n",
                    h5 ? (h5 == 1 ? "25 %" : h5 == 2 ? "50 %" : h5 == 3 ? "75 %" : "100 %") : "kept", hr);
            said_hl = h5;
        }
    }
    {
        static int said_g = -1;
        const int g3 = (gl < 0 ? 0 : gl > WF_GROW_MAX ? WF_GROW_MAX : gl) | (gg & 3) << 4; /* the stock: the film's (set at
                                                                                          * its load) */
        __atomic_store_n(&g_f4_grain_lvl, g3 & 7, __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4_grain_gauge, g3 >> 4 & 3, __ATOMIC_RELEASE);
        if (g3 != said_g)
        {
            if (said_g >= 0 || (g3 & 7) != 0)
                F4L("WindyFilm: the rows ask grain %s, %s (the stock: %s, the film's or Neg 400 without one)%s\n", WF_GRAIN_NAMES[g3 & 7],
                    WF_GAUGE_NAMES[g3 >> 4 & 3],
                    WF_GSTOCK_NAMES[f4_fx_stock()],
                    !g_f4.grain_ok ? " - no grain this session (no template: see the build lines)" : "");
            said_g = g3;
        }
    }
    /* FILM3: the colour input - the menu's row once it has published (with WF_CAP_INPUT), its file before; Neutral only
     * for films, not cans */
    const int inp_row = (menu && (g_wf_caps & WF_CAP_INPUT) != 0u ? __atomic_load_n(&g_wf_live_input, __ATOMIC_ACQUIRE)
                         : sw_on(WF_FLAG_INPUT)                ? f4r_read_int(WF_FLAG_INPUT, 0)
                                                               : 0) == 1
                            ? 1
                            : 0;
    const int inp = want > 0 && want <= WF_ID_FILMS ? inp_row : 0;
    const int st = str < 0 ? 0 : str > 100 ? 100 : str, e = ei < WF_EI_MIN ? WF_EI_MIN : ei > WF_EI_MAX ? WF_EI_MAX : ei;
    const int cn = con < WF_CON_MIN ? WF_CON_MIN : con > 100 ? 100 : con;
    const int hd = hdr < WF_HDR_MIN ? WF_HDR_MIN : hdr > 100 ? 100 : hdr;
    static int said_want = -1, said_str = -1, said_ei = -100, said_con = -1, said_hdr = -1, said_inp = -1, failed = 0;
    static int no_n33 = 0; /* the film whose .n33 was not usable at the last Neutral ask (it runs on its .f33) */
    static uint64_t left_t = 0; /* when a half was last left (a flip or OFF) */
    __atomic_store_n(&g_f4_film_str, st, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_film_ei, e, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_film_con, cn, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_film_hdr, hd, __ATOMIC_RELEASE);
    const int cur = __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE), cur_inp = __atomic_load_n(&g_f4_film_input, __ATOMIC_ACQUIRE);
    if (inp_row != said_inp)
    {
        if (said_inp >= 0 || inp_row)
            F4L("WindyFilm: the row asks colour input %s (" WF_FLAG_INPUT ")%s\n", inp_row ? "NEUTRAL" : "SRGB",
                inp_row && want > WF_ID_FILMS ? " - this film is a Film LUT can: SRGB" : "");
        said_inp = inp_row;
        failed = 0, no_n33 = 0;
    }
    if (want != said_want || st != said_str || e != said_ei || cn != said_con || hd != said_hdr)
    {
        if (said_want >= 0 || want > 0)
            F4L("WindyFilm: the row asks film %d, strength %d %%, contrast %d %%, HDR contrast %d %%, LUT EI %+d%s\n", want,
                st, cn, hd, e, want > 0 ? "" : " (no film)");
        said_want = want, said_str = st, said_ei = e, said_con = cn, said_hdr = hd;
        failed = 0; /* the row changed: a film that failed may be tried again */
    }
    if (want <= 0 || want > WF_ID_MAX)
    {
        if (cur != 0)
        {
            __atomic_store_n(&g_f4_film_id, 0, __ATOMIC_RELEASE);
            left_t = tsc();
            F4L("WindyFilm: film OFF (the blocks from now on)\n");
        }
        return;
    }
    /* the table wanted: the film and its input (a Neutral ask whose .n33 was not usable runs the .f33, once said) */
    const int tin = inp && no_n33 != want ? 1 : 0;
    if (want == cur && cur_inp == tin)
    {
        __atomic_store_n(&g_wf_live_input_ok, inp ? (cur_inp ? 1 : 0) : -1, __ATOMIC_RELEASE);
        return; /* in already */
    }
    if (want == failed || g_f4.film == VK_NULL_HANDLE)
        return; /* failed already, or FSR4's shared part (the tables' room) is not made yet */
    char why[128] = "";
    const wf_entry *en = nullptr;
    const int h = 1 - __atomic_load_n(&g_f4_film_half, __ATOMIC_ACQUIRE);
    const uint64_t t0 = tsc();
    if (!g_f4.film_ok)
        snprintf(why, sizeof why, "no room for the tables this session (none made: films.json was not there when FSR4 "
                                  "was first picked, or the room failed - see the build lines)");
    else if (left_t && TSC_NS(left_t, t0) < WF_FLIP_NS)
        return; /* the half not in use was left less than WF_FLIP_NS ago: a block in flight may still read it */
    else
    {
        const int fd = open(WF_DIR "/films.json", O_RDONLY);
        ssize_t n = 0;
        if (fd >= 0)
        {
            for (ssize_t r; n < (ssize_t)sizeof(g_f4_film_json) &&
                            (r = read(fd, g_f4_film_json + n, sizeof(g_f4_film_json) - (size_t)n)) > 0;)
                n += r;
            close(fd);
        }
        const int m = n > 0 ? wf_list_parse(g_f4_film_json, (size_t)n, g_f4_film_list, WF_ID_MAX) : 0;
        for (int i = 0; i < m && !en; i++)
            if (g_f4_film_list[i].id == want)
                en = &g_f4_film_list[i];
        if (fd < 0)
            snprintf(why, sizeof why, "no " WF_DIR "/films.json");
        else if (!en)
            snprintf(why, sizeof why, "film %d is not in films.json (%d films read of %lld bytes)", want, m, (long long)n);
    }
    if (!why[0])
    {
        char path[96];
        snprintf(path, sizeof path, WF_DIR "/%s", en->file);
        const size_t pl = strlen(path);
        if (tin && pl > 3) /* FILM3 3: the Neutral table beside the .f33: NN-CODE.n33 */
            memcpy(path + pl - 3, "n33", 3);
        int fd = open(path, O_RDONLY), got_in = -1;
        if (tin && fd < 0) /* no .n33 for this film: its .f33, said once, the row's help says so */
        {
            F4L("WindyFilm: film %d has no %s: the sRGB input's table (.f33) is used\n", want, path);
            no_n33 = want;
            memcpy(path + pl - 3, "f33", 3);
            fd = open(path, O_RDONLY);
        }
        const int need_in = tin && no_n33 != want ? 1 : 0;
        uint8_t head[WF_HEAD], more = 0;
        uint8_t *const dst = (uint8_t *)g_f4.film_map + (size_t)h * WF_NODES * 8u;
        const char *bad = nullptr;
        if (fd < 0)
            bad = "the file is not there";
        else if (!f4_film_read(fd, head, WF_HEAD) || (bad = wf_f33_head_check(head, &got_in)) != nullptr)
            bad = bad ? bad : "shorter than its header";
        else if (got_in != need_in)
            bad = need_in ? "its CAP is the sRGB input's, not the Neutral one's" : "its CAP is the Neutral input's";
        else if (!f4_film_read(fd, dst, WF_NODES * 8u))
            bad = errno == EFAULT ? "read into the tables' room refused (EFAULT)" : "shorter than 287512 bytes";
        else if (read(fd, &more, 1) != 0)
            bad = "longer than 287512 bytes";
        else
            bad = wf_f33_nodes_check(dst);
        if (fd >= 0)
            close(fd);
        if (bad)
            snprintf(why, sizeof why, "%s: %s", path, bad);
        else
            ps5vk_flush_cpu_cache(dst, WF_NODES * 8u);
    }
    if (why[0] && tin && no_n33 != want)
    { /* a damaged .n33: the film on its .f33 at the next poll, said */
        F4L("WindyFilm: film %d's Neutral table NOT loaded: %s - the sRGB input's table (.f33) next\n", want, why);
        no_n33 = want;
        return;
    }
    if (why[0])
    {
        failed = want;
        F4L("WindyFilm: film %d NOT loaded: %s - %s\n", want, why, cur > 0 ? "the film before stays" : "no film");
        return;
    }
    __atomic_store_n(&g_f4_film_bias, en->ei, __ATOMIC_RELEASE); /* a block between these stores: one frame's EI off */
    __atomic_store_n(&g_f4_film_mono, en->mono ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_grain_stock, wf_film_stock(*en), __ATOMIC_RELEASE); /* the grain's and halation's stock */
    __atomic_store_n(&g_f4_film_half, h, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_film_id, want, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_film_input, tin && no_n33 != want ? 1 : 0, __ATOMIC_RELEASE); /* a block between: one frame's cap */
    __atomic_store_n(&g_wf_live_input_ok, inp ? (tin && no_n33 != want ? 1 : 0) : -1, __ATOMIC_RELEASE);
    left_t = tsc();
    F4L("WindyFilm: film %d \"%s\" (%s%s%s) in half %d, read and checked in %.1f ms; strength %d %%, contrast %d %%, LUT "
        "EI %+d + the film's own %+d; k %s%s %.2f (byte 116 %.2f: the first look's auto k, every frame metered to "
        "middle grey; Fable 12-16); stock %s (the grain's and halation's) - %s\n",
        want, en->name, en->file, en->mono ? ", black and white" : "",
        __atomic_load_n(&g_f4_film_input, __ATOMIC_ACQUIRE) ? ", NEUTRAL input: its .n33" : "", h,
        (double)TSC_NS(t0, left_t) / 1e6, st, cn, e,
        en->ei,
        f4_film_kbyte() <= 0.0f && !__atomic_load_n(&g_f4_film_kold, __ATOMIC_ACQUIRE)
            ? "from the game's r by the measured curve (PROMPT-5), with no r "
            : "",
        f4_film_kbyte() > 0.0f ? "FIXED" : f4_film_kbyte() < 0.0f ? "AUTO, capped at" : "AUTO, no cap",
        (double)fabsf(f4_film_kbyte()), (double)f4_film_kbyte(), WF_GSTOCK_NAMES[wf_film_stock(*en) & 3],
        __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0 ? "in the blocks from now on"
                                                                : "no FSR4 chain is live: nothing is filmed yet");
}
/* lens Step A (the worker, from f4_poll, twice a second): the lens rows' files - /data/viceFx/ps5-fg-lens-id (the number in
 * list.tsv; <= 0 OFF), -ana (100 none), -amt (100 %) - read at every poll; once the menu publishes the lens
 * (WF_CAP_LENS in WF_CAPS, wf_menu.h), its pick in place of the id file. A lens asked for and not in is read from
 * /data/viceFx/ps5-fg-lens/windylens.wld (its own record and map only, wl_lens.h wl_mini_read), baked on the worker
 * (wlg_bake: a few thousand powf) straight into the half of g_f4.lens not in use, flushed, and only then flipped in, as
 * f4_film_poll does with the films. Baked again when the lens, the amount, the anamorphic, the picture's shape or (G4,
 * lensstop-1218) the Aperture row changes: the lens stops down with it as on the PC (wl_lens.h wl_fstop). A lens
 * that fails is said once and not tried again until the rows change (or, for a missing file, until the file is there;
 * for a file refused as a whole, until its size or time changes); the one before stays.
 * The menu's g_wl_live_ok (wf_menu.h: 0 greys every lens row "No lens file") is 0 only while the file is missing or
 * refused as a whole; one lens that fails (not in the file, a value not finite) leaves it 1, so another can be picked */
/* lensdmem-1218 (region trade, FABLE-LENSDMEM-DESIGN.md): the read and the bake's scratch - wlg_bake's whole table
 * (134 KiB; before it, the reader's room to skip) and the lens's own record and map (40 KiB) - on the worker's stack,
 * not in .bss (171 KiB of the module's region). Only the 3 KiB of curves in dst and the lens's own stop outlive the
 * call. noinline: the 171 KiB frame stays here, not under every poll of poll_live_switches. ONLY on frame_worker,
 * whose stack is the 8 MiB g_worker_stack (lsfg_test.cpp); the other threads' stacks are 64-512 KiB. Returns
 * wl_mini_read's / wl_bake_curves's reason, nullptr when baked; *bytes the file's lens bytes (wl_why_whole_file) */
static_assert(WLG_BYTES + WL_MINI_MAX <= 256u * 1024u, "the lens scratch on the worker's 8 MiB stack stays small");
/* trioplan 2: extra - the file is WL_XFILE (lens want.lens is its record want.lens - WL_X_BASE + 1), whose record's +80
 * is the map's kind (*kind; 0 for windylens.wld); trioplan 3: +84 its own Bokeh boost (*boost; 0 for windylens.wld) */
static __attribute__((noinline)) const char *f4_lens_read_bake(int fd, uint64_t size, const wl_key &want,
                                                                 uint32_t *dst, uint32_t *mdst, bool *mapped, float *own,
                                                                 float *vtan, bool extra, uint32_t *kind, float *boost)
{
    uint32_t bake[WLG_WORDS]; /* wlg_bake sets all of it before use; the skip only writes it */
    uint8_t mini[WL_MINI_MAX]; /* wl_mini_read writes every byte it reports */
    /* forward only: a skip reads into the bake's room, which is free until the bake */
    const auto rdf = [fd, &bake](void *p, size_t n) -> bool {
        if (p)
            return f4_film_read(fd, p, n);
        while (n)
        {
            const size_t c = n < sizeof(bake) ? n : sizeof(bake);
            if (!f4_film_read(fd, bake, c))
                return false;
            n -= c;
        }
        return true;
    };
    uint64_t bytes = 0;
    const char *bad = wl_mini_read(rdf, size, wl_x_rec(want.lens, extra), mini, &bytes);
    if (bad)
        return bad;
    bad = wl_bake_curves(mini, bytes, 1u, want, bake, dst); /* a value of this lens not finite: this lens only */
    if (!bad)
    {
        /* dofmap 2: the map read with the record (wl_mini_read: the file's last WL_MAP_BYTES) into the bokeh half, with
         * the curves just baked (box, sides, gain, opening); mdst null: no room this session. trioplan 2: an extra
         * lens's map by its record's kind (a modelled map: the light rule); the map's lens word stays the lens number */
        *kind = extra ? wl_x_kind(mini + 16) : 0u;
        *boost = extra ? wl_x_boost(mini + 16) : 0.0f;
        *mapped = mdst && wl_map_pack(mini + bytes - WL_MAP_BYTES, dst, (uint32_t)want.lens, mdst, *kind);
        wlg_file wf;
        const uint8_t *const l = wlg_open(wf, mini, bytes) ? wlg_lens(wf, 1u) : nullptr;
        *own = l ? wlg_f(l + 40) : 0.0f;
        /* lensview: its own view's tangent (wl_view.h: the focal length in its name, its crop +44, the anamorphic) */
        *vtan = l ? wlv_tan(wlv_focal_mm((const char *)l, 40), wlg_f(l + 44), want.ana) : 0.0f;
    }
    return bad;
}
/* g_f4_lens_amt / g_f4_lens_ana: with g_f4_lens_own above (Step B reads them at the build) */
static void f4_lens_poll(void)
{
    const auto rd = [](const char *path, int def) { return sw_on(path) ? f4r_read_int(path, def) : def; };
    int id = 0, ana_raw = WL_ANA_DEF, amt_raw = WL_AMT_DEF;
    bool live = false; /* the menu's rows (WF_CAP_LENS): its pick, not the files (it writes them itself) */
#ifdef WF_CAP_LENS
    if ((g_wf_caps & WF_CAP_LENS) != 0u && __atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0)
    {
        live = true;
        id = __atomic_load_n(&g_wf_live_lens, __ATOMIC_ACQUIRE);
        ana_raw = __atomic_load_n(&g_wf_live_ana, __ATOMIC_ACQUIRE);
        amt_raw = __atomic_load_n(&g_wf_live_amt, __ATOMIC_ACQUIRE);
    }
#endif
    if (!live)
        id = rd(WL_FLAG_ID, 0), ana_raw = rd(WL_FLAG_ANA, WL_ANA_DEF), amt_raw = rd(WL_FLAG_AMT, WL_AMT_DEF);
    const int ana = wl_ana_clamp(ana_raw), amt = wl_amt_clamp(amt_raw);
    /* the file as a whole: there (the switch cache), refused (at this size and time) - windylens.wld's only (trioplan 2:
     * the extra lenses' file never greys the owner's lens rows) */
    static bool whole_bad = false;
    static int64_t bad_size = -1, bad_mtime = 0;
    const bool there = sw_on(WL_FILE);
    if (whole_bad && there)
    {
        struct stat st;
        if (stat(WL_FILE, &st) == 0 && ((int64_t)st.st_size != bad_size || (int64_t)st.st_mtime != bad_mtime))
            whole_bad = false; /* another file: tried again below (failed is cleared there) */
    }
    const auto publish = [&]() {
#ifdef WF_CAP_LENS
        __atomic_store_n(&g_wl_live_ok, there && !whole_bad ? 1 : 0, __ATOMIC_RELEASE);
#endif
    };
    const auto publish_view = [](uint32_t packed) { /* lensview: the lens in use's own view (wl_view.h wlv_pack) */
#ifdef WF_CAP_LENS
        __atomic_store_n(&g_wl_live_view, packed, __ATOMIC_RELEASE);
#else
        (void)packed;
#endif
    };
    publish();
    static uint32_t asp = 1777u, wide = 3840u; /* the live chain's output; 16:9 4K before any */
    const int lvar = __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE);
    const int var = lvar >= 0 ? lvar : __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE); /* FILM-TAA: or its blocks' */
    if (var >= 0 && var < F4_NVAR)
        asp = wl_asp(f4_var_tab[var].ow, f4_var_tab[var].oh), wide = f4_var_tab[var].ow;
    else if (var == F4_VAR_TAA && g_f4.taa_ow && g_f4.taa_oh)
        asp = wl_asp(g_f4.taa_ow, g_f4.taa_oh), wide = g_f4.taa_ow;
    /* G4: the Aperture row as the worker holds it (f4_dof_poll runs first; 0 AS THE LENS, and with no DOF) */
    const wl_key want{id > 0 ? id : 0, amt, ana, asp, g_wd_rows.stop};
    char ap[24];
    if (want.stop > 0)
        snprintf(ap, sizeof(ap), "f/%.2f", (double)wl_fstop(want.stop));
    else
        snprintf(ap, sizeof(ap), "as the lens");
    static wl_key said{-1, 0, 0, 0, 0}, cur{0, 0, 0, 0, 0}, failed{-1, 0, 0, 0, 0};
    static bool failed_nofile = false, failed_whole = false;
    static uint64_t left_t = 0; /* when a half was last left (a flip or OFF) */
    if (!wl_key_eq(want, said))
    {
        if (said.lens >= 0 || want.lens > 0)
            F4L("lens: the rows ask lens %d, amount %d %%, anamorphic %.2fx, picture %.3f:1, aperture %s%s\n",
                want.lens, amt, (double)ana * 0.01, (double)asp * 1e-3, ap, want.lens > 0 ? "" : " (no lens)");
        said = want;
    }
    const int on = __atomic_load_n(&g_f4_lens_on, __ATOMIC_ACQUIRE);
    if (want.lens <= 0)
    {
        if (on != 0)
        {
            __atomic_store_n(&g_f4_lens_on, 0, __ATOMIC_RELEASE);
            left_t = tsc();
            F4L("lens: OFF (the blocks from now on)\n");
        }
        publish_view(0u);
        return;
    }
    if (on > 0 && wl_key_eq(want, cur))
        return; /* in already */
    if (wl_key_eq(want, failed) && !(failed_nofile && there) && !(failed_whole && !whole_bad))
        return; /* failed already: the rows have not changed, the missing file has not come, the refused one not changed */
    if (g_f4.lens == VK_NULL_HANDLE)
        return; /* FSR4's shared part (the curves' room) is not made yet */
    const uint64_t t0 = tsc();
    if (g_f4.lens_ok && left_t && TSC_NS(left_t, t0) < WF_FLIP_NS)
        return; /* the half not in use was left less than WF_FLIP_NS ago: a block in flight may still read it */
    const int h = 1 - __atomic_load_n(&g_f4_lens_half, __ATOMIC_ACQUIRE);
    uint32_t *const dst = g_f4.lens_ok ? (uint32_t *)g_f4.lens_map + (size_t)h * WL_HALF_WORDS : nullptr;
    /* dofmap 2: the bokeh map's half h, not in use either (the same flip); its bit off until it is written */
    uint32_t *const mdst = g_f4.dofm_ok ? (uint32_t *)g_f4.dofm_map + (size_t)h * WM_HALF_WORDS : nullptr;
    bool mapped = false;
    /* trioplan 2: a number from WL_X_BASE on is the extra lenses' file's while that file is there (else windylens.wld's,
     * refused there as before); its failure is this lens's only (never `whole`), tried again when the rows change */
    const bool extra = want.lens >= WL_X_BASE && sw_on(WL_XFILE);
    const char *const lf = extra ? WL_XFILE : WL_FILE;
    uint32_t kind = 0u;
    float lboost = 0.0f; /* trioplan 3: its own Bokeh boost */
    __atomic_and_fetch(&g_f4_lens_mapbits, ~(1 << h), __ATOMIC_ACQ_REL);
    __atomic_and_fetch(&g_f4_lens_flatbits, ~(1 << h), __ATOMIC_ACQ_REL); /* trioplan 4 */
    char why[160] = "";
    bool nofile = false, whole = false;
    float own = 0.0f; /* Step B: the lens's own widest stop (its record's byte 40) */
    float vtan = 0.0f; /* lensview: its own view's tangent (wl_view.h: the focal length in its name, its crop +44) */
    if (!dst)
        snprintf(why, sizeof why, "no room for the curves this session (see the build lines)");
    else
    {
        struct stat st;
        const int fd = stat(lf, &st) == 0 ? open(lf, O_RDONLY) : -1;
        if (fd < 0)
        {
            nofile = !extra;
            snprintf(why, sizeof why, extra ? "no " WL_XFILE " (it went: put extra.wld, xlist.tsv, xshort.tsv back)"
                                            : "no " WL_FILE " (copy windylens.wld and list.tsv into " WL_DIR "/)");
        }
        else
        {
            const char *bad =
                f4_lens_read_bake(fd, (uint64_t)st.st_size, want, dst, mdst, &mapped, &own, &vtan, extra, &kind, &lboost);
            close(fd);
            if (!extra && wl_why_whole_file(bad)) /* the file, not this lens: the menu greys its lens rows until it changes */
            {
                whole = true;
                bad_size = (int64_t)st.st_size, bad_mtime = (int64_t)st.st_mtime;
            }
            if (bad)
                snprintf(why, sizeof why, "%s, lens %d: %s", lf, want.lens, bad);
            else
            {
                ps5vk_flush_cpu_cache(dst, WL_HALF_BYTES);
                if (mdst)
                    ps5vk_flush_cpu_cache(mdst, WM_HALF_BYTES); /* written either way (a refused map: zeros) */
            }
        }
    }
    if (!extra)
        whole_bad = whole;
    publish();
    if (why[0])
    {
        failed = want, failed_nofile = nofile, failed_whole = whole;
        F4L("lens: lens %d NOT in: %s%s - %s\n", want.lens, why, whole ? " (the whole file refused)" : "",
            on > 0 ? "the lens before stays" : "no lens");
        return;
    }
    failed = wl_key{-1, 0, 0, 0, 0}, failed_nofile = false, failed_whole = false;
    __atomic_store_n(&g_f4_lens_amt, amt, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_lens_ana, ana, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_lens_own, own > 0.5f && own < 64.0f ? (int)(own * 1000.0f + 0.5f) : 500, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_lens_boost, (int)(lboost * 100.0f + 0.5f), __ATOMIC_RELEASE); /* trioplan 3 */
    if (mapped)
        __atomic_or_fetch(&g_f4_lens_mapbits, 1 << h, __ATOMIC_ACQ_REL); /* dofmap 2: before the flip */
    const bool flat = wl_curves_flat(dst); /* trioplan 4: before the flip too */
    if (flat)
        __atomic_or_fetch(&g_f4_lens_flatbits, 1 << h, __ATOMIC_ACQ_REL);
    __atomic_store_n(&g_f4_lens_half, h, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_lens_on, want.lens, __ATOMIC_RELEASE);
    publish_view(wlv_pack(want.lens, vtan));
    cur = want;
    left_t = tsc();
    const wl_figs fg = wl_figures(dst, asp, wide);
    char vw[96];
    if (wlv_pct(vtan) > 0)
        snprintf(vw, sizeof vw, ", its own view %.2f deg (%d %% of the game's)",
                 2.0 * atan((double)vtan) * 180.0 / 3.14159265358979, wlv_pct(vtan));
    else
        snprintf(vw, sizeof vw, ", no focal length in its name: no view of its own");
    F4L("lens: lens %d in half %d (amount %d %%, anamorphic %.2fx, picture %.3f:1), read and baked in %.1f ms; at the "
        "corner %.0f %% of the light, the distortion moves it %.1f px, the colour spreads %.1f px (at %u wide), the "
        "middle x %.3f%s - %s\n",
        want.lens, h, amt, (double)ana * 0.01, (double)asp * 1e-3, (double)TSC_NS(t0, left_t) / 1e6,
        (double)fg.light * 100.0, (double)fg.shift_px, (double)fg.fringe_px, wide, fg.scale > 0.f ? 1.0 / (double)fg.scale : 0.0,
        vw,
        __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0 ? "in the blocks from now on"
                                                                : "no FSR4 chain is live: nothing is bent yet");
    /* G4: the opening read back from the table baked (row 130 texel 2 a), its own line (lensview adds words above) */
    F4L("lens: lens %d at aperture %s: opening %.3f (edge blur x it, fall-off light^it; 1.000 wide open)\n",
        want.lens, ap, (double)wl_cv(dst, 2, 130, 3));
    /* dofmap 2: its bokeh map, from the header packed (wl_lens.h WM_W_*) */
    if (mapped)
    {
        float hw[9];
        memcpy(hw, mdst, sizeof(hw));
        F4L("lens: lens %d bokeh map yes (box %.1f x %.1f texels at %.1f %.1f, gain %.3f, reach %.2f) in half %d%s%s\n",
            want.lens, (double)(2.0f * hw[WM_W_BOX + 2]), (double)(2.0f * hw[WM_W_BOX + 3]), (double)hw[WM_W_BOX],
            (double)hw[WM_W_BOX + 1], (double)hw[WM_W_GAIN], (double)hw[WM_W_REACH], h,
            (kind & WM_KIND_LIGHT) ? ", a light map (" WL_XFILE ")" : extra ? " (" WL_XFILE ")" : "",
            (kind & WM_KIND_ROUND) ? ", round" : "");
    }
    else
        F4L("lens: lens %d bokeh map no (%s): round bokeh\n", want.lens,
            mdst ? "empty" : g_f4.dofm != VK_NULL_HANDLE ? "no room this session" : "no depth of field this session");
    if (flat)
        F4L("lens: lens %d's curves change no pixel: no last-pass work for it (its bend word 0; the depth of field keeps "
            "its map)\n",
            want.lens);
    if (lboost > 0.0f) /* trioplan 3 */
        F4L("lens: lens %d's own Bokeh boost %.2f: the depth of field's boost is at least it (the row's when higher, the "
            "row's threshold)\n",
            want.lens, (double)lboost);
}
/* LENSFX (the worker, from f4_poll, twice a second; THIET-KE-LENSFX-1217.md 1.3): the five rows' files (wx_fx.h WX_FILE_*,
 * x 100; absent 0 = OFF) and the hidden tan_y file, into the eight floats of g_f4_fx (wx_ubo); once the menu publishes
 * (WF_CAP_VIG / WF_CAP_GEO in WF_CAPS, wf_menu.h), its rows in place of their files and the Field of view row's percent.
 * Said at every change */
static void f4_fx_poll(void)
{
    const auto rd = [](const char *path) { return sw_on(path) ? f4r_read_int(path, 0) : 0; };
    int fov = 100; /* the Field of view row's percent (100: OFF, or the view code not in) */
    bool vlive = false, glive = false;
#ifdef WF_CAP_VIG
    if (__atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0)
    {
        vlive = (g_wf_caps & WF_CAP_VIG) != 0u, glive = (g_wf_caps & WF_CAP_GEO) != 0u;
        fov = __atomic_load_n(&g_wf_live_fovpct, __ATOMIC_ACQUIRE);
    }
#endif
    wx_rows raw = {};
#ifdef WF_CAP_VIG
    if (vlive)
        raw.vig = __atomic_load_n(&g_wf_live_xvig, __ATOMIC_ACQUIRE),
        raw.natvig = __atomic_load_n(&g_wf_live_xnatvig, __ATOMIC_ACQUIRE);
    if (glive)
        raw.ca = __atomic_load_n(&g_wf_live_xca, __ATOMIC_ACQUIRE),
        raw.radial = __atomic_load_n(&g_wf_live_xradial, __ATOMIC_ACQUIRE),
        raw.distort = __atomic_load_n(&g_wf_live_xdistort, __ATOMIC_ACQUIRE);
#endif
    if (!vlive)
        raw.vig = rd(WX_FILE_VIG), raw.natvig = rd(WX_FILE_NATVIG);
    if (!glive)
        raw.ca = rd(WX_FILE_CA), raw.radial = rd(WX_FILE_RADIAL), raw.distort = rd(WX_FILE_DISTORT);
    bool slive = false; /* softlens: the menu's Lens softness once it publishes (WF_CAP_SOFT), else its file */
#ifdef WF_CAP_SOFT
    if (__atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0 && (g_wf_caps & WF_CAP_SOFT) != 0u)
        slive = true, raw.soft = __atomic_load_n(&g_wf_live_xsoft, __ATOMIC_ACQUIRE);
#endif
    if (!slive)
        raw.soft = rd(WX_FILE_SOFT);
    const wx_rows r = wx_clamp(raw);
    const int tf = rd(WX_FILE_TANY);
    const float ty = wx_tany(tf, fov);
    const bool tyfile = tf >= WX_TANY_MIN && tf <= WX_TANY_MAX; /* wx_tany took the file's */
    float f[8];
    wx_ubo(r, ty, f);
    static wx_rows said = {};
    static int said_tf = 0, said_fov = 100;
    static bool once = false;
    const bool tany_moved = r.natvig > 0 && (tf != said_tf || fov != said_fov);
    if (!once || !wx_rows_eq(r, said) || tany_moved)
    {
        if (once || wx_geo(f) || wx_vigs(f) || wx_soft(f))
        {
            char fv[96];
            if (tyfile)
                snprintf(fv, sizeof fv, "%s", WX_FILE_TANY);
            else if (fov == 100) /* G6: the render thread puts the live tan in its place (the fov: line) */
                snprintf(fv, sizeof fv, "the camera's live tan at each insert; when not live, FOV row OFF");
            else
                snprintf(fv, sizeof fv, "the camera's live tan at each insert; when not live, FOV row %d %%", fov);
            F4L("lens fx: vignette %.2f, natural %.2f (tan_y %.3f, %s), aberration %.2f %%, barrel %.2f, radial %.2f%s, "
                "softness %.2f%s - %s\n",
                (double)r.vig * 0.01, (double)r.natvig * 0.01, (double)ty, fv, (double)r.ca * 0.01,
                (double)r.distort * 0.01, (double)r.radial * 0.01,
                r.radial > 0 && r.ca > 0 ? " (the radial blur takes the aberration's place)" : "", (double)r.soft * 0.01,
                r.soft > 0 && !g_f4.hal_ok ? " (softness: none this session - no levels' room or halation kernel)" : "",
                __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0 ? "in the blocks from now on"
                                                                        : "no FSR4 chain is live: nothing yet");
        }
        said = r, said_tf = tf, said_fov = fov, once = true;
    }
    __atomic_store_n(&g_f4_fx_tyfile, tyfile ? 1 : 0, __ATOMIC_RELEASE);
    for (int i = 0; i < 8; i++)
    {
        uint32_t b;
        memcpy(&b, &f[i], 4);
        __atomic_store_n(&g_f4_fx[i], b, __ATOMIC_RELEASE);
    }
}
/* O17 (the worker, from f4_poll, twice a second; THIET-KE-EV-1218.md 6): the live exposure from its file (wx_fx.h
 * WX_FILE_EV, hundredths of a stop; absent 0 = none); once the menu publishes (WF_CAP_EV in WF_CAPS, wf_menu.h), its
 * row in place of the file. Said at every change */
static void f4_ev_poll(void)
{
    int x = 0;
    bool live = false;
#ifdef WF_CAP_EV
    if (__atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0 && (g_wf_caps & WF_CAP_EV) != 0u)
        live = true, x = __atomic_load_n(&g_wf_live_ev, __ATOMIC_ACQUIRE);
#endif
    if (!live)
        x = sw_on(WX_FILE_EV) ? f4r_read_int(WX_FILE_EV, 0) : 0;
    x = wx_ev_clamp(x);
    static int said = 0;
    if (x != said)
    {
        F4L("ev: live exposure %+.2f EV (x %.4f, %s) - %s\n", (double)x * 0.01, exp2((double)x * 0.01),
            live ? "the menu's row" : WX_FILE_EV,
            __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) < 0 ? "no FSR4 chain is live: nothing yet"
            : !g_f4.rcas_ok                                         ? "no RCAS pass in this chain: not applied"
                                                                    : "in the blocks from now on");
        said = x;
    }
    __atomic_store_n(&g_f4_ev, x, __ATOMIC_RELEASE);
}
/* Step B (the worker, from f4_poll, twice a second, only when the depth of field is made this session): the rows' files
 * and the hidden switches; the blocks built from then on take them (the build says a change once) */
/* dofhalf (FABLE-DOFHALF-DESIGN.md 3): Half's scratch and its six sets a block, by the worker at first use (every VMA
 * call of F4 is the worker's). Where from, in order: a console with the driver's pool (a Pro) - one dedicated buffer of
 * a 4K output's size outside the reservation when the pool keeps F4FG_HEADROOM after it (kept for the session);
 * else inside FSR4's reservation, this chain's size (never past it); else the kernel's free memory, dedicated, only
 * with F4FG_HEADROOM left for the game. None: refused, Quarter runs. No clear: D1-D3 write every word D4 / D5 read */
static void f4_dofh_make(uint32_t ow, uint32_t oh)
{
    wd_layout l4, lc;
    if (!wd_layout_at(3840u, 2160u, 0xffffffffu, &l4, 2u) || !wd_layout_at(ow, oh, 0xffffffffu, &lc, 2u))
    {
        g_f4.dofh_state = -1;
        return;
    }
    const char *from = "kept";
    if (g_f4.dofh != VK_NULL_HANDLE && g_f4.dofh_words < lc.words)
    {
        vmaDestroyBuffer(g_f4.va, g_f4.dofh, g_f4.dofh_a); /* a smaller one (another output): made again */
        g_f4.dofh = VK_NULL_HANDLE;
        g_f4.dofh_a = VK_NULL_HANDLE;
        g_f4.dofh_words = 0u;
        g_f4.dofh_out = false;
    }
    uint64_t room = 0, big = 0, sum = 0;
    const bool pro_pool = f4_pool_room(&room);
    if (g_f4.dofh == VK_NULL_HANDLE)
    {
        VkBufferCreateInfo bci = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        VmaAllocationCreateInfo aci = {};
        aci.usage = VMA_MEMORY_USAGE_CPU_TO_GPU; /* the driver's one memory type */
        VmaAllocationInfo info = {};
        VkResult r = VK_ERROR_OUT_OF_DEVICE_MEMORY;
        const uint64_t b4 = (uint64_t)l4.words * 4u, bc = (uint64_t)lc.words * 4u;
        const uint64_t bo = b4 > bc ? b4 : bc;
        if (pro_pool && room >= bo + F4FG_HEADROOM)
        {
            bci.size = bo;
            aci.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
            r = vmaCreateBuffer(g_f4.va, &bci, &aci, &g_f4.dofh, &g_f4.dofh_a, &info);
            if (r == VK_SUCCESS)
                g_f4.dofh_words = (uint32_t)(bo / 4u), g_f4.dofh_out = true, from = "the driver's pool (kept)";
        }
        if (r != VK_SUCCESS && g_f4.pool != VK_NULL_HANDLE)
        {
            bci.size = bc;
            aci.flags = VMA_ALLOCATION_CREATE_NEVER_ALLOCATE_BIT;
            aci.pool = g_f4.pool;
            r = vmaCreateBuffer(g_f4.va, &bci, &aci, &g_f4.dofh, &g_f4.dofh_a, &info);
            aci.pool = VK_NULL_HANDLE;
            if (r == VK_SUCCESS)
                g_f4.dofh_words = lc.words, g_f4.dofh_out = false, from = "FSR4's reservation";
        }
        if (r != VK_SUCCESS && !pro_pool)
        {
            f4fg_free(&big, &sum);
            if (big >= bc && sum >= bc + F4FG_HEADROOM)
            {
                bci.size = bc;
                aci.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
                r = vmaCreateBuffer(g_f4.va, &bci, &aci, &g_f4.dofh, &g_f4.dofh_a, &info);
                if (r == VK_SUCCESS)
                    g_f4.dofh_words = lc.words, g_f4.dofh_out = true, from = "the kernel's free memory";
            }
        }
        if (r != VK_SUCCESS)
        {
            g_f4.dofh = VK_NULL_HANDLE;
            g_f4.dofh_a = VK_NULL_HANDLE;
            g_f4.dofh_words = 0u;
            g_f4.dofh_state = -1;
            if (!pro_pool)
                f4fg_free(&big, &sum);
            F4L("dof half: no memory for %.2f MiB (driver's pool %s %.1f MiB, kernel largest %.1f / free %.1f MiB, %.0f MiB "
                "kept for the game) - QUARTER runs; tried again with the next chain or when the row comes back to "
                "HALF\n",
                (double)bc / 1048576.0, pro_pool ? "room" : "none,", (double)room / 1048576.0, (double)big / 1048576.0,
                (double)sum / 1048576.0, (double)F4FG_HEADROOM / 1048576.0);
            return;
        }
    }
    bool all = true;
    g_f4_set_half = true;
    for (uint32_t i = 0; i < F4_RING && all; i++)
        for (uint32_t q = 0; q < WD_NDOF && all; q++)
        {
            g_f4_set_pass = q;
            uint32_t nb = 0;
            const int pk = f4_dof_pipe(q);
            const f4_bind *b = f4_dof_binds(pk, &nb);
            all = (g_f4.set_dofh[i][q] = f4_set(pk, b, nb, i)) != VK_NULL_HANDLE;
        }
    g_f4_set_half = false;
    g_f4_set_pass = 0;
    if (!all)
    {
        for (uint32_t i = 0; i < F4_RING; i++)
            for (uint32_t q = 0; q < WD_NDOF; q++)
                g_f4.set_dofh[i][q] = VK_NULL_HANDLE;
        g_f4.dofh_state = -1;
        F4L("dof half: the sets could not be made - QUARTER runs this chain\n");
        return;
    }
    g_f4.dofh_sets = true;
    g_f4.dofh_state = 1;
    F4L("dof half: ready - %u words (%.2f MiB) from %s, for a %ux%u output (a half %ux%u)\n", g_f4.dofh_words,
        (double)g_f4.dofh_words * 4.0 / 1048576.0, from, ow, oh, lc.W4, lc.H4);
}
static void f4_dof_poll(void)
{
    if (!f4_dof_wanted())
        return;
    const auto rd = [](const char *path, int def) { return sw_on(path) ? f4r_read_int(path, def) : def; };
    const auto cl = [](int v, int lo, int hi, int def) { return v < lo || v > hi ? def : v; };
    wd_rows r = g_wd_rows;
    /* B8: once the menu has its picks (WF_CAP_DOF), its six rows as it published them; the files before that */
    const bool menu = (g_wf_caps & WF_CAP_DOF) != 0u && __atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE) != 0;
    const auto lv = [](volatile int &v) { return __atomic_load_n(&v, __ATOMIC_ACQUIRE); };
    r.row = cl(menu ? lv(g_wf_live_dof) : rd(WD_FLAG_ROW, 0), 0, 2, 0);
    const int sc = menu ? lv(g_wf_live_dscale) : rd(WD_FLAG_SCALE, 100), st = menu ? lv(g_wf_live_dstop) : rd(WD_FLAG_STOP, 0),
              fo = menu ? lv(g_wf_live_dfocus) : rd(WD_FLAG_FOCUS, 0), bo = menu ? lv(g_wf_live_dboost) : rd(WD_FLAG_BOOST, 0);
    r.scale = sc == 0 ? 0 : cl(sc, 50, 600, 100);
    r.stop = st == 0 ? 0 : cl(st, 70, 1600, 140);
    r.focus = fo == -1 ? -1 : cl(fo, 100, 5000, 0);
    r.boost = bo == 0 ? 0 : cl(bo, 100, 600, 0);
    r.boostat = cl(menu ? lv(g_wf_live_dboostat) : rd(WD_FLAG_BOOSTAT, 30), 10, 200, 30);
    r.reads = (int)wd_reads((uint32_t)cl(rd(WD_FLAG_READS, 64), 0, 1000, 64));
    r.tany = cl(rd(WD_FLAG_TANY, 0), 10, 50000, 0);
    r.tint = sw_on(WD_FLAG_TINT) ? 1 : 0;
    r.qual = cl(menu ? lv(g_wf_live_dqual) : rd(WD_FLAG_QUAL, WD_Q_QUARTER), 0, 2, WD_Q_QUARTER); /* dofhalf */
    r.map = rd(WD_FLAG_MAP, 1) != 0 ? 1 : 0;                                                      /* dofmap */
    r.zn = 0.0f, r.zf = 0.0f, r.inv = 1;
    if (sw_on(WD_FLAG_Z))
    {
        char t[64];
        const int fd = open(WD_FLAG_Z, O_RDONLY);
        const ssize_t n = fd >= 0 ? read(fd, t, sizeof(t) - 1u) : -1;
        if (fd >= 0)
            close(fd);
        float zn = 0.0f, zf = 0.0f;
        int inv = 1;
        if (n > 0)
        {
            t[n] = 0;
            if (sscanf(t, "%f %f %d", &zn, &zf, &inv) >= 2 && zn > 0.0f && zf > 2.0f * zn && zf < 1e7f)
                r.zn = zn, r.zf = zf, r.inv = inv != 0 ? 1 : 0;
        }
    }
    g_wd_rows = r;
    /* dofhalf: the console once; Half's scratch at first use - a chain READY with its DOF sets, the row not OFF, Half
     * asked. A refusal stays until the next chain or until the row leaves Half */
    if (g_wd_model < 0)
        g_wd_model = wd_model_of(sceKernelGetDirectMemorySize());
    const bool want_half = wd_quality_half(r.qual, g_wd_model);
    if (!want_half && g_f4.dofh_state < 0)
        g_f4.dofh_state = 0;
    if (!want_half)
        __atomic_store_n(&g_wd_half_now, 0, __ATOMIC_RELEASE);
    if (want_half && r.row != 0 && g_f4.dofh_state == 0 && g_f4.phase == F4P_READY && g_f4.dof_sets)
        f4_dofh_make(f4_var_tab[g_f4.var].ow, f4_var_tab[g_f4.var].oh);
    __atomic_store_n(&g_wd_zfix, r.zn > 0.0f ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wd_row, r.row, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wd_focus, r.focus, __ATOMIC_RELEASE);
    /* B7: THE CHARACTER's source - the build test once a session (four marks in the eboot's read-only data), its off
     * switch, the probe once a DOF block went in (/data/viceFx/ps5-fg-dof-probe, then renamed .done) */
    __atomic_store_n(&g_wd_subj_off, sw_on(WD_FLAG_SUBJOFF) ? 1 : 0, __ATOMIC_RELEASE);
#ifdef WLS_VA_FRAMES
    const auto rdw = [](uint64_t a, void *d, size_t n) -> bool {
        if (!wfa_mapped(a, n))
            return false;
        memcpy(d, (const void *)(uintptr_t)a, n);
        return true;
    };
    if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) < 0)
    {
        const int k = wls_marks_ok(GAME_BASE, rdw);
        __atomic_store_n(&g_wd_subj_ok, k == WLS_NMARKS ? 1 : 0, __ATOMIC_RELEASE);
        if (k == WLS_NMARKS)
            F4L("dof: THE CHARACTER's source: this game build (%d of %d marks)\n", k, WLS_NMARKS);
        else
            F4L("dof: the character's source is not for this game build (%d of %d marks) - THE CHARACTER is AUTO\n", k,
                WLS_NMARKS);
    }
    if (sw_on(WD_FLAG_PROBE) && __atomic_load_n(&g_f4c.dof_blocks, __ATOMIC_ACQUIRE) != 0)
    {
        const int hits = wls_probe(GAME_BASE, rdw, [](const char *fmt, auto... a) { F4L(fmt, a...); });
        const int rc = rename(WD_FLAG_PROBE, WD_FLAG_PROBE ".done");
        F4L("dof probe: done (%d triples), %s\n", hits, rc == 0 ? WD_FLAG_PROBE " renamed .done" : "could NOT rename the file");
    }
    /* D0, the cinematic probe: read only (no picture change), on the worker after a frame's work, one write a sample */
    static int cine_n = 0;
    static uint64_t cine_t0 = 0, cine_next = 0;
    if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1 && sw_on(WD_FLAG_CINE))
    {
        const uint64_t now = tsc();
        if (cine_n == 0 && cine_t0 == 0)
        {
            cine_t0 = cine_next = now;
            F4L("cine probe: on - one sample a second to " WD_CINE_LOG ", at most %d\n", WD_CINE_MAX);
        }
        if (now >= cine_next)
        {
            static char buf[WLS_CINE_CAP];
            const unsigned ds = (unsigned)(TSC_NS(cine_t0, now) / 100000000ull);
            const size_t len = wls_cine_sample(GAME_BASE, rdw, ds, buf, sizeof buf);
            const int fd = open(WD_CINE_LOG, O_WRONLY | O_CREAT | O_APPEND, 0777);
            if (fd >= 0)
            {
                (void)!write(fd, buf, len);
                close(fd);
            }
            cine_next = now + NS_TO_TSC(1000000000ull);
            if (++cine_n >= WD_CINE_MAX)
            {
                const int rc = rename(WD_FLAG_CINE, WD_FLAG_CINE ".done");
                F4L("cine probe: %d samples, done; %s\n", cine_n,
                    rc == 0 ? WD_FLAG_CINE " renamed .done" : "could NOT rename the file");
                cine_n = 0, cine_t0 = 0;
            }
        }
    }
    else if (cine_t0 != 0)
    {
        F4L("cine probe: off after %d samples\n", cine_n);
        cine_n = 0, cine_t0 = 0;
    }
#else
    if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) < 0)
    {
        __atomic_store_n(&g_wd_subj_ok, 0, __ATOMIC_RELEASE);
        F4L("dof: the character's source is not in this build - THE CHARACTER is AUTO\n");
    }
#endif
}
/* the flicker diagnostic's dump: both rings, oldest first, one line a frame (the worker; the render thread may be
 * writing the newest entries meanwhile - a torn line is one frame, the seq columns tell). fx-crash 3: written in 4 KiB
 * chunks from the worker's stack (f4_chunkw.h) - the same bytes as the 201 KiB static buffer it had, which made the
 * payload module's region 47424 KiB and more (the Frame gen ON launch crash: every pass <= 47152) */
static void f4_flk_dump(void)
{
    const float *const m = (const float *)g_f4.meter_map;
    const int fd = open(F4_FLK_OUT, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
        return;
    f4_chunkw w = {};
    w.fd = fd;
    f4cw_put(&w, "# flk: seq | gpu: ok in_mean in_lg taa_mean taa_lg ours_prev_mean ours_prev_lg ev_before "
                 "ev_after in_w pre_g pre_q pre pre_n | cpu: seq call tsc_us flags reads r0 r1 r2 r3 A lock "
                 "strk_raw strk_out strk_rel\n");
    if (!m)
        f4cw_put(&w, "# no meter buffer this session: no GPU ring\n");
    else
        ps5vk_flush_cpu_cache(m + F4_FLK_BASE, F4_FLK_N * F4_FLK_STRIDE * 4u);
    /* the newest frame: the largest seq the CPU ring holds */
    uint32_t hi = 0;
    for (uint32_t i = 0; i < F4_FLK_N; i++)
        hi = g_f4_flkc[i].seq > hi ? g_f4_flkc[i].seq : hi;
    const uint64_t t0 = g_f4_flkc[(hi + 1u) % F4_FLK_N].tsc;
    for (uint32_t k = 0; k < F4_FLK_N; k++)
    {
        const uint32_t sq = hi + 1u + k; /* oldest first */
        const uint32_t i = sq % F4_FLK_N;
        float g[15] = {};
        uint32_t gs = 0;
        if (m)
        {
            memcpy(g, m + F4_FLK_BASE + i * F4_FLK_STRIDE, sizeof(g));
            memcpy(&gs, &g[0], 4);
        }
        const auto &c = g_f4_flkc[i];
        f4cw_put(&w, "%u | %u %.6g %.5f %.6g %.5f %.6g %.5f %.6g %.6g %.1f %.5f %.4f %.5f %.0f | %u %llu %llu %u %u %.6g %.6g %.6g %.6g "
                              "%.6g %u %.6g %.6g %.4f\n",
                              gs, g[10] == 1.0f ? 1u : 0u, (double)g[1], (double)g[2], (double)g[3], (double)g[4],
                              (double)g[5], (double)g[6], (double)g[7], (double)g[8], (double)g[9], (double)g[11],
                              (double)g[12], (double)g[13], (double)g[14], c.seq,
                              (unsigned long long)c.call,
                              (unsigned long long)(c.tsc >= t0 && t0 ? TSC_NS(t0, c.tsc) / 1000ull : 0ull), c.flags,
                              c.reads, (double)c.r[0], (double)c.r[1], (double)c.r[2], (double)c.r[3], (double)c.A,
                              c.lock, (double)c.fs[0], (double)c.fs[1], (double)c.fs[2]);
    }
    f4cw_flush(&w);
    close(fd);
    F4L("flk: the flicker diagnostic's rings dumped to " F4_FLK_OUT " (%lld bytes, newest seq %u)\n", w.total, hi);
}
static void f4_poll(void)
{
    __atomic_store_n(&g_f4_flk, sw_on(F4_FLAG_FLK) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_pre_off, sw_on(F4_FLAG_PRE_OFF) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_pre_lock, sw_on(F4_FLAG_PRE_LOCK) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_pre_measure, sw_on(F4_FLAG_PRE_MEASURE) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_flare_off, sw_on(F4_FLAG_FLARE_OFF) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_flare_measure, sw_on(F4_FLAG_FLARE_MEASURE) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_labtile_off, sw_on(F4_FLAG_LABTILE_OFF) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_flare_noskip, sw_on(F4_FLAG_FLARE_NOSKIP) ? 1 : 0, __ATOMIC_RELEASE);
    {
        static uint64_t flk_t = 0;
        const uint64_t now = tsc();
        if (flk_t == 0 || TSC_NS(flk_t, now) > 1000000000ull)
        {
            flk_t = now;
            /* fx-crash 3: the switch cache, not a stat() of our own each second; renamed first, so a stale cache
             * hit cannot dump twice, then dropped from the cache */
            if (sw_on(F4_FLAG_FLK_DUMP))
            {
                if (rename(F4_FLAG_FLK_DUMP, F4_FLAG_FLK_DUMP ".done") == 0)
                    f4_flk_dump();
                sw_set(F4_FLAG_FLK_DUMP, false);
            }
        }
    }
    const bool taa = sw_on(UL_FLAG_TAA);
    __atomic_store_n(&g_f4_flag, !taa ? 0 : sw_on(F4_FLAG_FULL) ? 2 : sw_on(F4_FLAG) ? 1 : 0, __ATOMIC_RELEASE);
    const int jm = sw_on(F4_FLAG_JIT_GAME) ? 1 : sw_on(F4_FLAG_JIT_X) ? 2 : sw_on(F4_FLAG_JIT_Y) ? 3 : 0;
    if (jm != g_f4_jitmode) /* F4e: the FSR4 jitter row changed - the jitter's phase once more (this thread and
                             * f4_build_step, both the worker, are the only writers of the request) */
        __atomic_store_n(&g_f4_jlog_req, g_f4_jlog_req + 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_jitmode, jm, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_expmode,
                     sw_on(F4_FLAG_EXP_STEP)  ? 1
                     : sw_on(F4_FLAG_EXP_F7C) ? 2
                     : sw_on(F4_FLAG_EXP_HOLD) ? 3
                     : sw_on(F4_FLAG_EXP_I6A) ? 4
                                              : 0,
                     __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_nots, sw_on(F4_FLAG_NOTS) ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4_gapreset, sw_on(F4_FLAG_GAP_RESET) ? 1 : 0, __ATOMIC_RELEASE); /* 2d */
    __atomic_store_n(&g_f4_rcashdr_off, sw_on(F4_FLAG_RCAS_HDR_OFF) ? 1 : 0, __ATOMIC_RELEASE); /* 2c */
    __atomic_store_n(&g_f4_rcasdark_off, sw_on(F4_FLAG_RCAS_DARK_OFF) ? 1 : 0, __ATOMIC_RELEASE); /* 2e */
    __atomic_store_n(&g_f4_hist_off, sw_on(F4_FLAG_HIST_OFF) ? 1 : 0, __ATOMIC_RELEASE); /* 2b */
    __atomic_store_n(&g_f4_taa_off, sw_on(F4_FLAG_FILM_TAA_OFF) ? 1 : 0, __ATOMIC_RELEASE); /* FILM-TAA 8.5 */
    __atomic_store_n(&g_f4_skiptaa, sw_on(F4_FLAG_SKIP_TAA) ? 1 : 0, __ATOMIC_RELEASE); /* F4f, experimental */
    {
        /* F4r (P3): the motion factor's file (opened only while the switch cache says it is there) */
        const int k = sw_on(F4R_MVK_FILE) ? f4r_read_int(F4R_MVK_FILE, 1000) : 1000;
        static int k_said = 1000;
        __atomic_store_n(&g_f4r_mvk, k, __ATOMIC_RELEASE);
        if (k != k_said)
        {
            k_said = k;
            F4L("F4r: the motion's scale in FSR4's UBO x %.3f (" F4R_MVK_FILE "%s)\n", (double)k / 1000.0,
                k == 1000 ? ": gone or 1000, as before" : ", TEST");
        }
    }
    {
        /* F4q 6.5: the Focus test switches (none by default). 6.8 (owner 12-16, all16 on the console: L3+R3 twice, the
         * user data found and put back both times, no crash, a clean picture): focus-mid is ON by default now -
         * /data/viceFx/ps5-fg-f4q-focus-mid-off goes back to the GAME TAA picture in Focus (focus-insert only acts where
         * focus-mid finds no place, as before) */
        const bool fi = sw_on("/data/viceFx/ps5-fg-f4q-focus-insert"), ff = sw_on("/data/viceFx/ps5-fg-f4q-focus-fg");
        const bool fm = !sw_on("/data/viceFx/ps5-fg-f4q-focus-mid-off"); /* 6.6, 6.8 */
        static int said = -1;
        const int now = (fi ? 1 : 0) + (ff ? 2 : 0) + (fm ? 4 : 0);
        __atomic_store_n(&g_f4q_focus_insert, fi, __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4q_focus_fg, ff, __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4q_focus_mid, fm, __ATOMIC_RELEASE);
        if (now != said)
        {
            said = now;
            F4L("F4q: the upscaler's shape guard: a range that is not the plain two passes gets %s; Frame gen in it %s\n",
                fm   ? "our block right behind the second pass when it starts with the plain two (focus-mid, the default since 6.8)"
                : fi ? "our block anyway (TEST: focus-insert)"
                     : "no FSR4 block (GAME TAA shows)",
                ff ? "keeps running (TEST: focus-fg)" : "is held (real frames only)");
        }
    }
    {
        /* F4l: the Sharpness row's switches (the same ones the display RCAS of the plain builds reads) */
        const int sh = sw_on("/data/viceFx/ps5-fg-rcas-high") ? 3 : sw_on("/data/viceFx/ps5-fg-rcas-med") ? 2
                     : sw_on("/data/viceFx/ps5-fg-rcas-low")  ? 1 : 0;
        static int sh_said = -1, force_said = -2;
        const int force = __atomic_load_n(&g_f4_sharp_force, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_f4_sharp, sh, __ATOMIC_RELEASE);
        if (sh != sh_said || force != force_said)
        {
            const int now = f4_sharp_now();
            const bool live = __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0;
            if (sh_said < 0)
                F4L("F4l: Sharpness is FSR4's own RCAS (after the chain's last kernel, before the game's post): OFF / "
                    "LOW / MED / HIGH = s 0 / 0.35 / 0.70 / 0.95, strength exp2(-(2 - 2 s)) = 0 / 0.406 / 0.660 / "
                    "0.933; source: the chain's history image (no memory of its own); now %s\n",
                    k_f4_sharp_name[now]);
            else
                F4L("F4l: Sharpness %s -> %s (s %.2f, strength %.3f)%s - %s\n",
                    k_f4_sharp_name[sh_said < 0 ? 0 : sh_said], k_f4_sharp_name[sh], (double)k_f4_sharp_s[now],
                    (double)k_f4_sharp_con[now],
                    force == 0 ? "; forced OFF by the comparison capture" : "",
                    live ? "in the blocks built from now on"
                         : "no FSR4 chain is live (GAME TAA / OFF): nothing is sharpened in this build");
            sh_said = sh;
            force_said = force;
        }
    }
    {
        /* F4u: the Color & contrast row's switches (the same ones the display grade of the plain builds reads) and
         * the test split (no menu row) */
        const int co = sw_on("/data/viceFx/ps5-fg-color-cinema") ? 3 : sw_on("/data/viceFx/ps5-fg-color-vivid") ? 2
                     : sw_on("/data/viceFx/ps5-fg-color-subtle") ? 1 : 0;
        const int split = sw_on("/data/viceFx/ps5-fg-color-split") ? 1 : 0;
        static int co_said = -1, cforce_said = -2, split_said = -1;
        const int force = __atomic_load_n(&g_f4_color_force, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_f4_color, co, __ATOMIC_RELEASE);
        __atomic_store_n(&g_f4_color_split, split, __ATOMIC_RELEASE);
        if (co != co_said || force != cforce_said || split != split_said)
        {
            const int now = f4_color_now();
            const bool live = __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE) >= 0;
            const uint32_t w = f4_grade_word();
            if (co_said < 0)
                F4L("F4u: Color & contrast is graded in the FSR4 block (its last dispatch, after RCAS, on scene-linear "
                    "colour before the game's post): OFF / SUBTLE / VIVID / CINEMA = contrast 0 / 0.16 / 0.26 / 0.42, "
                    "vibrance 0 / 0.45 / 1.00 / 0.30; pivot: the exposure state's mean luminance; no memory of its own; "
                    "now %s%s\n",
                    k_f4_color_name[now], split ? " (TEST split: left half only)" : "");
            else
            {
                char forced[48] = "";
                if (force >= 0)
                    snprintf(forced, sizeof forced, "; forced %s by the comparison capture", k_f4_color_name[now]);
                F4L("F4u: Color %s -> %s (contrast %.2f, vibrance %.2f, UBO byte 100 = 0x%08x)%s%s - %s\n",
                    k_f4_color_name[co_said < 0 ? 0 : co_said], k_f4_color_name[co], (double)k_f4_color_con[now],
                    (double)k_f4_color_vib[now], w, forced, split ? "; TEST split: left half only" : "",
                    live ? "in the blocks built from now on"
                         : "no FSR4 chain is live (GAME TAA / OFF): nothing is graded in this build");
            }
            co_said = co;
            cforce_said = force;
            split_said = split;
        }
    }
    f4_film_poll(); /* WindyFilm */
    f4_hm_poll();   /* hdrsdr: the HDR-only trim */
    f4_dof_poll();  /* Step B - first (G4): the lens bake below keys on its Aperture row */
    f4_lens_poll(); /* lens Step A */
    f4_fx_poll();   /* LENSFX */
    f4_ev_poll();   /* O17: the live exposure */
    /* F4j: after each game reset the live path asked for (a new render / output): the kernel's memory and the sizes
     * the game's upscaler holds now - the game's memory at every Output / Render pick, as evidence */
    static uint32_t resets_seen = 0;
    const uint32_t rd = __atomic_load_n(&g_ul_resets_done, __ATOMIC_ACQUIRE);
    if (rd != resets_seen && g_f4.deferred)
    {
        resets_seen = rd;
        g_f4.said_native = false; /* F4m: the native AA key line again at the new sizes */
        f4_mem_report("F4j: after a game reset", 0, true);
        if (mv_plausible(MV_OBJ_FALLBACK))
            f4_log_profile("F4j: after a game reset", ul_ld32(MV_OBJ_FALLBACK, 0x44), ul_ld32(MV_OBJ_FALLBACK, 0x48),
                           ul_ld32(MV_OBJ_FALLBACK, 0x4c), ul_ld32(MV_OBJ_FALLBACK, 0x50));
#if G6_FSR4_FG
        f4m_fsr3_verdict("after a game reset"); /* F4m part B (nothing when the dry run did not run) */
#endif
    }
#if G6_FSR4_FG
    {
        /* F4m part B: the verdict once more after 120 s of the game's upscaler running without a stop (in game, not in
         * a loading screen or the pause menu) - does the game take more memory after start-up? */
        static bool said_120 = false;
        static uint64_t calls_prev = 0, run_t0 = 0;
        const uint64_t c = __atomic_load_n(&g_f4c.calls, __ATOMIC_ACQUIRE);
        if (g_f4m_dry_ok && !said_120)
        {
            if (c == calls_prev)
                run_t0 = 0;
            else if (calls_prev != 0 && run_t0 == 0)
                run_t0 = tsc();
            else if (run_t0 != 0 && TSC_NS(run_t0, tsc()) >= 120000000000ull)
            {
                said_120 = true;
                f4m_fsr3_verdict("120 s in game");
            }
        }
        calls_prev = c;
    }
    f4o_row_poll(); /* F4o: when the Generator row last changed (one generator at a time: settle, free, then build) */
#if G6_FSR4_LSFG
    f4t_poll(); /* F4t: LSFG's build - first, FSR3's waits for it; F4o: or its free */
#endif
    f4s_poll(); /* F4s: FSR3's build (before the 4K gate below, which waits for it at the session's start) */
    f4q_poll(); /* F4q: the 4K gate; F4n: Output 4K picked while MOTION runs - MOTION gives its store */
#endif
}
/* FILM-TAA (8.3, reuse): a READY FSR4 chain lent to TAA-film blocks gets the copy's kernel and set when a bent read is
 * first wanted - one step a tick; the kernel only once the launch is settled (F8.5). Until then the blocks have no
 * bent reads (f4_build_slot) */
static void f4_pass_prepare(void)
{
    if (g_f4.set_pass != VK_NULL_HANDLE)
        return;
    if (g_f4.pipe[F4_PIPE_PASS] == VK_NULL_HANDLE)
    {
        static bool began = false;
        if (!began && !g_tr_shared.quiet)
            return;
        began = true;
        (void)f4_pass_compile();
        return;
    }
    g_f4.set_pass = f4_set(F4_PIPE_PASS, k_f4_pass_b, 3, 0);
    F4L("FILM-TAA: chain %s lent to the film over the game's TAA: the copy's set %s\n", f4_V(g_f4.var).name,
        g_f4.set_pass != VK_NULL_HANDLE ? "made (the lens bend / barrel / aberration / radial blur from the next block)"
                                        : "could NOT be made (no bent reads on this chain)");
}
/* every loop of the frame worker: one slow step at the most, then this frame's blocks */
static void f4_tick(void)
{
    const tr_busy_probe busy_probe("an FSR4 build step"); /* F8.5 (trainer.inc): a build step (a chain's compile) marks the launch busy */
    if (!g_f4.deferred || g_label == nullptr)
        return;
    const int mode = __atomic_load_n(&g_f4_flag, __ATOMIC_ACQUIRE); /* 0 off, 1 FSR4, 2 FSR4 FULL */
    const bool flag = mode != 0;
    /* F4b: FSR4 picked again (off -> on, or the other of FSR4 / FSR4 FULL): a chain that failed may be tried once
     * more - one try a pick, never a loop */
    if (flag && mode != g_f4.mode_prev)
        for (int v = 0; v < F4_NVAR; v++)
            if (g_f4.failed[v])
            {
                g_f4.failed[v] = false;
                F4L("chain %s: FSR4 picked again - one more try\n", f4_var_tab[v].name);
            }
    if (flag && mode != g_f4.mode_prev)
        g_f4.taa_failed = false; /* FILM-TAA: the TAA variant is tried once more too */
    if (mode != g_f4.mode_prev)
        g_f4.sw_keep = false; /* handoff 6.3: a refused live switch is tried again at the next pick, once */
    g_f4.mode_prev = mode;
    f4_key K;
    uint64_t call = 0, t = 0;
    const bool have = f4_pub_read(&K, &call, &t) && TSC_NS(t, tsc()) < 1000000000ull;
    if (have && !g_f4.said_profile)
    {
        g_f4.said_profile = true;
        f4_log_profile("the first upscaler call", K.lw, K.lh, K.ow, K.oh);
    }
    if (have && K.lw == K.ow && K.lh == K.oh && __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE) && !g_f4.said_native)
    {
        /* F4m: what the game's plain TAA brings at render = output - the shape FSR4 needs, on the first run */
        g_f4.said_native = true;
        uint32_t sz[4][2] = {};
        for (int i = 0; i < 4; i++)
            if (K.w[i][0] != 0u && (K.w[i][1] | K.w[i][2]) != 0u)
                mv_desc_size(K.w[i][1], K.w[i][2], &sz[i][0], &sz[i][1]);
        float jx = 0.0f, jy = 0.0f;
        uint32_t jmod = 0;
        if (mv_plausible(MV_OBJ_FALLBACK))
        {
            const uint32_t jb[2] = {ul_ld32(MV_OBJ_FALLBACK, 0xf8), ul_ld32(MV_OBJ_FALLBACK, 0xfc)};
            memcpy(&jx, &jb[0], 4);
            memcpy(&jy, &jb[1], 4);
            jmod = ul_ld32(MV_OBJ_FALLBACK, 0x1c0);
        }
        int nv = -1;
        for (int v = 0; v < F4_NVAR && nv < 0; v++)
            if (f4_native(f4_var_tab[v]) && f4_var_tab[v].lw == K.lw && f4_var_tab[v].lh == K.lh)
                nv = v;
        const bool same = K.w[3][0] == K.w[0][0] && (K.w[3][1] & 0xffu) == (K.w[0][1] & 0xffu);
        char s[512];
        snprintf(s, sizeof(s),
                 "F4m: native AA key (render = output %ux%u): colour fmt %u %ux%u | depth fmt %u %ux%u | motion fmt %u "
                 "%ux%u | TAA out fmt %u %ux%u, word 3 %08x, words 6/7 %08x %08x, %s | jitter %+.5f %+.5f, phase mod %u | "
                 "chains: FSR4 %s, FSR4 FULL %s -> key %s",
                 K.lw, K.lh, (K.w[0][1] >> 20) & 0x1ffu, sz[0][0], sz[0][1], (K.w[1][1] >> 20) & 0x1ffu, sz[1][0],
                 sz[1][1], (K.w[2][1] >> 20) & 0x1ffu, sz[2][0], sz[2][1], (K.w[3][1] >> 20) & 0x1ffu, sz[3][0],
                 sz[3][1], K.w[3][3], K.w[3][6], K.w[3][7], same ? "THE SAME image as colour" : "another image than colour",
                 (double)jx, (double)jy, jmod, f4_has_pair(0, K.lw, K.lh, K.ow, K.oh) ? "yes" : "NO",
                 f4_has_pair(1, K.lw, K.lh, K.ow, K.oh) ? "yes" : "NO",
                 nv < 0 ? "- (no 1:1 chain)" : f4_key_ok(K, f4_var_tab[nv]) ? "OK" : "REFUSED");
        F4L("%s\n", s);
        flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "fsr4 %s\n", s);
    }
    if (have && g_f4.hk_call[call & 3u] != call)
    {
        g_f4.hk[call & 3u] = K;
        g_f4.hk_call[call & 3u] = call;
    }
    if (!g_f4.dead && __atomic_load_n(&g_f4_layout, __ATOMIC_ACQUIRE) < 0)
    {
        g_f4.dead = true;
        F4L("F4: the game's command buffer is not laid out as this code expects (the upscaler's words did not land in "
            "the render thread's buffer, or sceAgcCbNop moved its pointer by another amount) - FSR4 is off for this "
            "session, GAME TAA shows\n");
    }
    /* the chain this moment asks for: the upscaler live, a size pair we have a chain for; built when FSR4 is first
     * picked there, then kept while the pair stays (GAME TAA <-> FSR4 is then instant) */
    int want = -1;
    if (!g_f4.dead && !have)
        want = g_f4.var; /* no upscaler call for a second (a pause, a loading screen, a reset): keep what is there */
    else if (!g_f4.dead && __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE))
        for (int v = 0; v < F4_NVAR; v++)
            if (K.lw == f4_var_tab[v].lw && K.lh == f4_var_tab[v].lh && K.ow == f4_var_tab[v].ow &&
                K.oh == f4_var_tab[v].oh && !g_f4.failed[v] && !g_f4.left_out[v] &&
                (flag ? f4_var_tab[v].family == mode - 1 : g_f4.var == v))
                want = v;
    /* handoff 6.3: a refused live switch keeps the chain in use (the same size pair, the other FSR4) */
    if (g_f4.sw_keep && g_f4.phase == F4P_READY && f4_other_fsr4(want, g_f4.var))
        want = g_f4.var;
    /* FILM-TAA (FABLE-FILM-TAA-DESIGN.md 8.2-8.5): with no FSR4 chain asked for, the film over the game's TAA - in any
     * Upscaler mode (the apply hook is in for the session, mvview.inc); FSR4's rules above decide first */
    float fxw[8];
    f4_fx_now(fxw);
    const bool tw = !qs_picked() && wd_taa_want(f4_film_word() != 0u, f4_color_now() != 0, g_wd_rows.row,
                                g_f4.base == 1 ? g_f4.dof_ok : f4_dof_wanted(), f4_lens_bend_word() != 0u, wx_geo(fxw),
                                wx_vigs(fxw));
    const bool kill = __atomic_load_n(&g_f4_taa_off, __ATOMIC_ACQUIRE) != 0;
    {
        static bool kill_said = false;
        if (kill != kill_said)
        {
            kill_said = kill;
            g_f4.taa_failed = false; /* a toggle is a new try */
            F4L("FILM-TAA: %s %s - %s\n", F4_FLAG_FILM_TAA_OFF, kill ? "there" : "gone",
                kill ? "no film over the game's TAA (FSR4 untouched)" : "the film over the game's TAA may run again");
        }
    }
    const bool tkey = have && f4_key_shape_ok(K) && K.lw <= K.ow && K.lh <= K.oh;
    {
        const ft_in fi = {want, F4_VAR_TAA, g_f4.dead, have, tw, kill, g_f4.taa_failed, tkey};
        want = ft_want(fi);
        static bool said_key = false; /* once: the film is wanted with no chain, but the images are not a block's */
        if (want < 0 && fi.chain < 0 && !g_f4.dead && have && tw && !kill && !tkey && !said_key)
        {
            said_key = true;
            F4L("FILM-TAA: the film is on but the game's images at render %ux%u output %ux%u are not a block's (formats "
                "%u %u %u %u, TAA out %s colour) - no film over the TAA (said once)\n",
                K.lw, K.lh, K.ow, K.oh, (K.w[0][1] >> 20) & 0x1ffu, (K.w[1][1] >> 20) & 0x1ffu, (K.w[2][1] >> 20) & 0x1ffu,
                (K.w[3][1] >> 20) & 0x1ffu,
                K.w[3][0] == K.w[0][0] && (K.w[3][1] & 0xffu) == (K.w[0][1] & 0xffu) ? "THE SAME image as" : "another image than");
        }
    }
    /* the TAA variant is made for one output: another output size drains it (and builds it again after the hold) */
    if (want == F4_VAR_TAA && g_f4.var == F4_VAR_TAA && have && (K.ow != g_f4.taa_ow || K.oh != g_f4.taa_oh))
        want = -1;
    if (want == F4_VAR_TAA)
    {
        if (g_f4.taa_t0 == 0)
            g_f4.taa_t0 = tsc();
    }
    else
        g_f4.taa_t0 = 0, g_f4.taa_go = false;
    switch (g_f4.phase)
    {
    case F4P_NONE:
        if (want < 0 || !have)
            break;
        if (f4v_staged())
            break; /* F4v: a screenshot's staging sits in this reservation for about a second (it is taken only while
                    * a chain is READY, so a switch drains the old chain as always); the new chain is built after it */
        if (want == F4_VAR_TAA)
        {
            /* FILM-TAA 8.3 / 8.4: wanted for 2 s with no break, and the launch settled (F8.5) when it begins - so a
             * Frame gen ON launch with a film saved ON compiles and allocates nothing more in its window */
            const bool quiet = g_tr_shared.quiet != 0;
            if (!ft_may_start(TSC_NS(g_f4.taa_t0, tsc()), g_f4.taa_go, quiet))
            {
                static uint64_t said_wait = 0;
                if (!quiet && TSC_NS(g_f4.taa_t0, tsc()) >= FT_HOLD_NS && said_wait != g_f4.taa_t0)
                {
                    said_wait = g_f4.taa_t0;
                    F4L("FILM-TAA: the film over the game's TAA waits for the launch to settle (F8.5)\n");
                }
                break;
            }
            if (!g_f4.taa_go)
            {
                g_f4.taa_go = true;
                F4L("FILM-TAA: the film over the game's TAA - render %ux%u output %ux%u (Upscaler hook %s), key OK: "
                    "%s the TAA variant (the copy %.1f MiB, inside FSR4's reservation)\n",
                    K.lw, K.lh, K.ow, K.oh, __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE) ? "in" : "out",
                    g_f4.base == 1 ? "building" : "the shared part first, then",
                    (double)K.ow * (double)K.oh * 8.0 / 1048576.0);
            }
        }
        if (g_f4.base == 0)
        {
            f4_base_step();
            break;
        }
        g_f4.var = want;
        if (want == F4_VAR_TAA) /* FILM-TAA: its copy's size */
            g_f4.taa_ow = K.ow, g_f4.taa_oh = K.oh;
        g_f4.step = 0;
        g_f4.bytes = 0;
        g_f4.phase = F4P_BUILDING;
        break;
    case F4P_BUILDING:
        if (want != g_f4.var)
        {
            F4L("chain %s: the size pair changed while it was built\n", f4_V(g_f4.var).name);
            f4_variant_destroy(); /* no block of it was ever built */
        }
        else
            f4_build_step();
        break;
    case F4P_READY:
        if (want >= 0 && want != g_f4.var && want < F4_NVAR && g_f4.var < F4_NVAR && /* FILM-TAA: chains only */
            f4_var_tab[want].ow == f4_var_tab[g_f4.var].ow &&
            f4_var_tab[want].oh == f4_var_tab[g_f4.var].oh && f4_var_tab[want].scratch == f4_var_tab[g_f4.var].scratch &&
            f4_var_tab[want].family == f4_var_tab[g_f4.var].family && f4_var_tab[want].nk == f4_var_tab[g_f4.var].nk &&
            f4_var_tab[want].k[0].spv == f4_var_tab[g_f4.var].k[0].spv &&
            f4_var_tab[want].k[f4_var_tab[want].nk - 1].spv == f4_var_tab[g_f4.var].k[f4_var_tab[want].nk - 1].spv)
        {
            /* the other 4K chain: the same kernels, images and scratch - only the render size differs, and that is in
             * each block's key and UBO. Blocks built for the old pair are dropped by their key. */
            F4L("chain %s -> %s: the same kernels and output-size memory, kept\n", f4_var_tab[g_f4.var].name,
                f4_var_tab[want].name);
            __atomic_store_n(&g_f4_live_var, -1, __ATOMIC_RELEASE);
            g_f4.var = want;
            break;
        }
        if (f4_other_fsr4(want, g_f4.var))
        {
            /* handoff 6.3: a live FSR4 <-> FSR4 FULL switch - only when the compile arena has room for the next chain */
            if (!f4_switch_room(g_f4.var, want))
            {
                g_f4.sw_keep = true;
                __atomic_store_n(&g_f4_live_var, flag ? g_f4.var : -1, __ATOMIC_RELEASE);
                if (flag && have)
                    f4_fill(call, K);
                break;
            }
            g_f4.sw_build = true;
        }
        if (want != g_f4.var)
        {
            /* no new insertions; its memory goes back once the GPU ran the last block that was inserted */
            __atomic_store_n(&g_f4_taa_live, -1, __ATOMIC_SEQ_CST); /* FILM-TAA: neither kind */
            __atomic_store_n(&g_f4_live_var, -1, __ATOMIC_SEQ_CST); /* F4e: before g_f4_inflight is read (DRAINING) */
            g_f4.said_inflight = false;
            for (uint32_t i = 0; i < F4_RING; i++)
            {
                int ready = F4S_READY;
                (void)__atomic_compare_exchange_n(&g_f4_slots[i].state, &ready, F4S_NONE, false, __ATOMIC_ACQ_REL,
                                                  __ATOMIC_ACQUIRE);
            }
            g_f4.drain_t0 = tsc();
            g_f4.drain_calls = __atomic_load_n(&g_f4c.calls, __ATOMIC_ACQUIRE);
            g_f4.phase = F4P_DRAINING;
            break;
        }
        {
            /* FILM-TAA 8.3: FSR4's live word as before (a table chain, FSR4 picked); else TAA-film blocks on this chain
             * (GAME TAA after FSR4: lent) or on the TAA variant. The word going to -1 is stored first: never both */
            int lv = -1, tl = -1;
            ft_live(g_f4.var, F4_VAR_TAA, flag, tw, kill, &lv, &tl);
            if (tl >= 0 && g_f4.var != F4_VAR_TAA && g_wd_rows.row != 0 && (f4_lens_bend_word() != 0u || wx_geo(fxw)))
                f4_pass_prepare();
            if (lv < 0)
            {
                __atomic_store_n(&g_f4_live_var, -1, __ATOMIC_SEQ_CST);
                __atomic_store_n(&g_f4_taa_live, tl, __ATOMIC_RELEASE);
            }
            else
            {
                __atomic_store_n(&g_f4_taa_live, -1, __ATOMIC_SEQ_CST);
                __atomic_store_n(&g_f4_live_var, lv, __ATOMIC_RELEASE);
            }
            if (have && (lv >= 0 || tl >= 0))
                f4_fill(call, K);
        }
        break;
    case F4P_DRAINING:
    {
        const uint64_t ns = TSC_NS(g_f4.drain_t0, tsc());
        /* F4e: no render thread inside f4_apply_after's insertion - read FIRST: g_f4_live_var is -1 since the drain
         * began, so once this reads 0 no block can be taken any more and last_seq below is final. Not 0: nothing is
         * freed this tick (the worker does not wait either; it looks again at its next loop) */
        const int busy = __atomic_load_n(&g_f4_inflight, __ATOMIC_SEQ_CST);
        ps5vk_flush_cpu_cache((const void *)f4_marker(), 4);
        const uint64_t last = __atomic_load_n(&g_f4c.last_seq, __ATOMIC_ACQUIRE);
        const bool ran = last == 0 || (int32_t)(*f4_marker() - (uint32_t)last) >= 0;
        /* not by time alone: a block the GPU has not run yet may still be queued (a pause, rest mode) - freed unseen
         * only once the game has recorded 30 more frames since, i.e. that block was never submitted */
        const uint64_t more = __atomic_load_n(&g_f4c.calls, __ATOMIC_ACQUIRE) - g_f4.drain_calls;
        if (busy != 0)
        {
            /* said once a drain, and only when it has lasted: a thread inside for 2 s is stopped (a debugger, a
             * suspend), not slow - the chain stays until it is out, however long (freeing under it is the one thing
             * this guards against; a render thread that never comes out means the game is gone) */
            if (ns > 2000000000ull && !g_f4.said_inflight)
            {
                g_f4.said_inflight = true;
                F4L("chain %s: %d render thread(s) still inside the insertion %llu ms after the drain began - not "
                    "freed until they are out\n",
                    f4_V(g_f4.var).name, busy, (unsigned long long)(ns / 1000000ull));
            }
            break;
        }
        if (ns > 200000000ull && (ran || (ns > 3000000000ull && more >= 30u)))
        {
            if (!ran)
                F4L("chain %s: the last inserted block (%llu) did not report after 3 s and %llu more frames (marker "
                    "%u) - never submitted: freed\n",
                    f4_V(g_f4.var).name, (unsigned long long)last, (unsigned long long)more,
                    (unsigned)*f4_marker());
            f4_variant_destroy();
        }
        break;
    }
    default:
        break;
    }
}

/* ================================================================ the status file and the counters */
/* F4f: text appended to a line being put together; never past cap, always ended */
static void f4_cat(char *buf, size_t cap, size_t *len, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static void f4_cat(char *buf, size_t cap, size_t *len, const char *fmt, ...)
{
    if (*len + 1u >= cap)
        return;
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf + *len, cap - *len, fmt, ap);
    va_end(ap);
    if (n > 0)
        *len = *len + (size_t)n < cap ? *len + (size_t)n : cap - 1u;
}
static void *f4_status_thread(void *)
{
    uint64_t seq = 0, last_calls = 0, last_ins = 0, last_tsc = tsc(), ticks = 0;
    uint64_t c0[7] = {0, 0, 0, 0, 0, 0, 0};
    uint64_t w_tsc = last_tsc, w_calls = 0, w_flips = 0; /* F4d: the 15 s window's start, for the real frame rate */
    uint64_t w_gpu_resets = 0;                           /* F4e: ... and for the resets the GPU raised */
    uint64_t w_exp[3] = {0, 0, 0};                       /* i6b: ... and the exposure kernel's frames read back */
    uint64_t j_read = 0;                                 /* F4e: the jitter-phase notes written so far */
    uint64_t w_taa_ts = 0;                               /* F4f: the TAA timestamps at the window's start */
    uint64_t c_read = 0;                                 /* F4f: the census records written so far */
    uint64_t w_skip[3] = {0, 0, 0};                      /* F4f: SKIP's counters at the window's start */
    bool said_skip = false, said_skip_why = false;
    uint32_t dump_seen = 0; /* F4h: g_f4_dump.seq written out */
    /* F4s: the present thread's real flips and shown generated frames at the last line (the banner's counters, read
     * here for the overlay's REAL / FRAME) */
    uint64_t m_real = __atomic_load_n(&g_real_flips, __ATOMIC_RELAXED);
    uint64_t m_gen = __atomic_load_n(&g_submit_ok, __ATOMIC_RELAXED);
    uint32_t wfa_tick = 0; /* WindyFilm PROMPT-4: A, r, k every 5 s while an FSR4 chain runs (PROMPT-5: film OFF too) */
    for (;;)
    {
        usleep(1000000);
        const uint64_t now = tsc();
        const uint64_t calls = __atomic_load_n(&g_f4c.calls, __ATOMIC_ACQUIRE);
        const uint64_t ins = __atomic_load_n(&g_f4c.inserted, __ATOMIC_ACQUIRE);
        /* FILM-TAA: TAA-film blocks (not in ins); insb = every block, for the film / colour / lens / fx / DOF lines */
        const uint64_t tins = __atomic_load_n(&g_f4c.taa_inserted, __ATOMIC_ACQUIRE);
        const uint64_t insb = ins + tins;
        static uint64_t st_tins = 0; /* the status line's taafilm=: a TAA-film block went in since the last write */
        const int taafilm = tins != st_tins ? 1 : 0;
        st_tins = tins;
        const double s = (double)TSC_NS(last_tsc, now) / 1e9;
        const uint64_t dc = calls - last_calls, di = ins - last_ins;
        const double fps = s > 0.0 ? (double)dc / s : 0.0;
        last_calls = calls;
        last_ins = ins;
        last_tsc = now;
        /* WindyFilm PROMPT-4 / 5: the search for A and its log, with a film ON or while FSR4 blocks go in (film OFF:
         * PROMPT-5 step 3 takes the candidates at noon and at night with no film) */
        if (f4_film_word() != 0u || di != 0u)
        {
            wfa_scan();
            if (++wfa_tick % 5u == 0u)
                wfa_log(wfa_tick % 30u == 0u);
        }
        f4_key K = {};
        uint64_t call = 0, t = 0;
        const bool have = f4_pub_read(&K, &call, &t);
        const bool fsr4 = di != 0 && di * 2u >= dc;
        const int lv = __atomic_load_n(&g_f4_live_var, __ATOMIC_ACQUIRE);
        const bool full = lv >= 0 && lv < F4_NVAR && f4_var_tab[lv].family == 1;
        const unsigned c100 = (unsigned)(fps * 100.0 + 0.5);
        /* F4i: MOTION beside FSR4 - the generated frames a real frame now (the worker's count, held at 1), the output
         * rate from it, and the display's refresh */
        const bool fgon = __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE);
        /* F5: two with the x3 store and FSR3 in Mode 40->120; F5d S6: three with the x4 store in UNLOCK 120HZ (gens=3,
         * out = base x 4) */
        const uint32_t gcapv = f5_gens_cap();
        const uint32_t gcap = gcapv > 1u ? gcapv : 1u;
        const uint32_t gn = fgon ? (g_gens > gcap ? gcap : (uint32_t)g_gens) : 0u;
        char hz[16] = "-";
        if (gn != 0u && g_vblank_ticks != 0u)
            snprintf(hz, sizeof(hz), "%u", (unsigned)((double)g_tsc_hz * 100.0 / (double)g_vblank_ticks + 0.5));
        /* F4s: measured real= / total= (fps x100) - only while frame generation presents (Mode OFF flips directly and
         * these counters stand still): without them the overlay falls back to base= / out= */
        const uint64_t mr = __atomic_load_n(&g_real_flips, __ATOMIC_RELAXED);
        const uint64_t mg = __atomic_load_n(&g_submit_ok, __ATOMIC_RELAXED);
        const uint64_t dmr = mr - m_real, dmg = mg - m_gen;
        m_real = mr;
        m_gen = mg;
        char meas[48] = "";
        if (gn != 0u && dmr != 0u && s > 0.0)
            snprintf(meas, sizeof(meas), " real=%u total=%u", (unsigned)((double)dmr * 100.0 / s + 0.5),
                     (unsigned)((double)(dmr + dmg) * 100.0 / s + 0.5));
        /* F4s step 4: the generator of the frames shown (fsr4_f4s.inc f4s_block_gen) */
        const int engv = __atomic_load_n(&g_f4s_eng, __ATOMIC_ACQUIRE);
        const char *const eng = !fgon ? "-" : engv == 2 ? "lsfg" : engv ? "fsr3" : "mvfg";
        /* the OnionHEN overlay's DRAWS / GPU TIME (fsr4_rstat.inc): draws= dapx= prims= papx= gpu= gb= gfg= */
        char rkeys[160];
        rstat_tick(rkeys, sizeof(rkeys));
        /* F5h: the dynamic count - dyn=off, x2 / x3 / x4, or x2-30 (x4's fallback: 30 real + 1 generated, 2 vblanks
         * each); at the end, after the keys the overlay reads */
        const bool f5h = __atomic_load_n(&g_f5d_on, __ATOMIC_ACQUIRE) && __atomic_load_n(&g_f5h.on, __ATOMIC_ACQUIRE);
        char dyn[16];
        if (!__atomic_load_n(&g_f5d_on, __ATOMIC_ACQUIRE))
            snprintf(dyn, sizeof dyn, "off");
        else if (f5h)
            snprintf(dyn, sizeof dyn, "x2-30");
        else
            snprintf(dyn, sizeof dyn, "x%u", (unsigned)__atomic_load_n(&g_f5d.n, __ATOMIC_ACQUIRE));
        char line[420];
        const int n = snprintf(line, sizeof(line),
                               "v=1 seq=%llu fg=%u eng=%s gens=%u base=%u out=%u%s hz=%s hdr=%u ul=%d ups=%s rin=%ux%u "
                               "rout=%ux%u%s dyn=%s taafilm=%d\n",
                               (unsigned long long)++seq, gn != 0u ? 1u : 0u, eng, gn, c100,
                               c100 * (1u + gn), meas, hz, menu_hdr_now() ? 1u : 0u, menu_ups_state(),
                               fsr4 ? (full ? "fsr4full" : "fsr4")
                               : qs_shown() ? "qssr"
                               : __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE) ? "taa" : "off",
                               have ? K.lw : 0u, have ? K.lh : 0u, have ? K.ow : 0u, have ? K.oh : 0u, rkeys, dyn,
                               taafilm);
        const int fd = open(F4_STATUS ".tmp", O_WRONLY | O_CREAT | O_TRUNC, 0777);
        if (fd >= 0)
        {
            (void)!write(fd, line, (size_t)n);
            close(fd);
            (void)rename(F4_STATUS ".tmp", F4_STATUS);
        }
        /* F4z: the same values for the module's own stats bar (menu.inc menu_bar_f4): the two bars say the same */
        {
            menu_bar_f4 bar = {};
            const bool m = meas[0] != 0;
            bar.real_x100 = m ? (unsigned)((double)dmr * 100.0 / s + 0.5) : c100;
            bar.total_x100 = m ? (unsigned)((double)(dmr + dmg) * 100.0 / s + 0.5) : c100 * (1u + gn);
            bar.fg = gn != 0u;
            bar.ups = fsr4 ? (full ? 3 : 2) : __atomic_load_n(&g_ul_on, __ATOMIC_ACQUIRE) ? 1 : 0;
            bar.ul = menu_ups_state();
            bar.rin_w = have ? K.lw : 0u, bar.rin_h = have ? K.lh : 0u;
            bar.rout_w = have ? K.ow : 0u, bar.rout_h = have ? K.oh : 0u;
            const auto key = [&](const char *k) { /* draws= / dapx= of rstat_tick's keys; "-" -> -1 */
                const char *at = strstr(rkeys, k);
                if (!at)
                    return -1;
                at += strlen(k);
                return *at >= '0' && *at <= '9' ? (int)strtol(at, nullptr, 10) : -1;
            };
            bar.draws = key(" draws="), bar.dapx = key(" dapx="), bar.papx = key(" papx=");
            {
                const char *at = strstr(rkeys, " prims="); /* up to 4e9: not an int */
                at = at ? at + 7 : nullptr;
                bar.prims = at && *at >= '0' && *at <= '9' ? strtoll(at, nullptr, 10) : -1;
            }
            bar.gpu_pct = rstat_busy_pct(); /* F5f: the bar only, not the status line (rstat_gpu.h) */
            bar.f5h = f5h && gn != 0u;
            bar.eng = !fgon ? 0 : engv == 2 ? 3 : engv ? 2 : 1; /* the same as eng= above */
            bar.gens = gn;
            menu_bar_f4_put(bar);
            gfxset_tick(rkeys, bar.real_x100); /* F4z: ps5-gfxset.txt (reads only) */
        }
        /* F4e: the jitter's phase - the render thread's notes, as they come (at most F4_JLOG_CALLS a request) */
        {
            const uint64_t jw = __atomic_load_n(&g_f4_jlog_w, __ATOMIC_ACQUIRE);
            if (jw - j_read > F4_JLOG)
                j_read = jw - F4_JLOG; /* lapped (never, at 12 a request): the oldest are gone */
            for (; j_read < jw; j_read++)
            {
                const f4_jrec r = g_f4_jlog[j_read % F4_JLOG];
                float f[6];
                memcpy(&f[0], r.jit[0], 8);
                memcpy(&f[2], r.jit[1], 8);
                memcpy(&f[4], r.ubo, 8);
                F4L("jitter phase: apply %llu | before: counter %u (mod %u) jitter %+.5f %+.5f | after: counter %u "
                    "(mod %u) jitter %+.5f %+.5f%s | +0x190: %08x %08x %08x %08x | block %s, UBO jitter %+.5f %+.5f "
                    "(%s)\n",
                    (unsigned long long)r.call, r.cnt[0], r.mod[0], (double)f[0], (double)f[1], r.cnt[1], r.mod[1],
                    (double)f[2], (double)f[3],
                    r.jit[0][0] != r.jit[1][0] || r.jit[0][1] != r.jit[1][1] ? " (the apply CHANGED it)" : " (unchanged)",
                    r.tab[0], r.tab[1], r.tab[2], r.tab[3], r.inserted ? "inserted" : "not inserted", (double)f[4],
                    (double)f[5], k_f4_jitname[__atomic_load_n(&g_f4_jitmode, __ATOMIC_ACQUIRE) & 3]);
            }
        }
        /* F4f: the census of what the game's upscaler recorded - the render thread's records, as they come (at most
         * F4_CEN_FRAMES a READY; the ring holds two requests' worth) */
        {
            const uint64_t cw = __atomic_load_n(&g_f4_cen_w, __ATOMIC_ACQUIRE);
            if (cw - c_read > F4_CEN)
                c_read = cw - F4_CEN;
            for (; c_read < cw; c_read++)
            {
                static f4_taa_rec r; /* this thread's alone; not on its stack */
                r = g_f4_cen[c_read % F4_CEN];
                char t[900];
                size_t tl = 0;
                t[0] = 0;
                for (uint32_t f = 0; f < 12u; f++)
                    if (r.flags & (1u << f))
                        f4_cat(t, sizeof(t), &tl, "%s%s", tl ? ", " : "", k_f4wf_name[f]);
                F4L("TAA census: apply %llu | %u words between the buffer's pointer before the apply and our block, "
                    "%u walked, %u packets (type 0: %u, type 2: %u, one-word NOPs: %u) | for SKIP: %s%s | flagged: %s\n",
                    (unsigned long long)r.call, r.words, r.walked, r.packets, r.type0, r.type2, r.nop1,
                    k_f4w_name[r.verdict < 6u ? r.verdict : 1u], r.verdict == F4W_OK ? "" : " - it would NOT be patched",
                    tl ? t : "nothing");
                if (r.verdict == F4W_BROKEN || r.verdict == F4W_REFUSED)
                    F4L("TAA census: apply %llu | the first packet not on the list: header %08x (type %u, opcode %02x, "
                        "%u words) at word %u\n",
                        (unsigned long long)r.call, r.why_h, r.why_h >> 30, (r.why_h >> 8) & 0xffu,
                        (r.why_h >> 30) == 2u || r.why_h == F4_NOP1 ? 1u : ((r.why_h >> 16) & 0x3fffu) + 2u, r.why_at);
                tl = 0;
                t[0] = 0;
                for (uint32_t op = 0; op < 256u; op++)
                    if (r.hist[op])
                        f4_cat(t, sizeof(t), &tl, " %02x x%u", op, (unsigned)r.hist[op]);
                F4L("TAA census: apply %llu | type-3 packets by opcode:%s\n", (unsigned long long)r.call, tl ? t : " none");
                tl = 0;
                t[0] = 0;
                for (uint32_t d = 0; d < r.ndisp && d < F4_TAA_MAX_DISP; d++)
                {
                    if (((r.disp_h[d] >> 8) & 0xffu) == 0x15u)
                        f4_cat(t, sizeof(t), &tl, " | word %u DIRECT %u x %u x %u (header %08x, initiator %08x)",
                               r.disp_at[d], r.disp_w[d][0], r.disp_w[d][1], r.disp_w[d][2], r.disp_h[d], r.disp_w[d][3]);
                    else
                        f4_cat(t, sizeof(t), &tl, " | word %u INDIRECT offset %u (header %08x, initiator %08x)",
                               r.disp_at[d], r.disp_w[d][0], r.disp_h[d], r.disp_w[d][1]);
                }
                for (uint32_t d = 0; d < r.nib; d++)
                    f4_cat(t, sizeof(t), &tl, " | INDIRECT_BUFFER words %08x %08x %08x", r.ib[d][0], r.ib[d][1], r.ib[d][2]);
                F4L("TAA census: apply %llu | %u dispatch packet%s%s\n", (unsigned long long)r.call, r.ndisp,
                    r.ndisp == 1u ? "" : "s", t);
                /* F4h: every wait and what SKIP makes of it on this frame's words */
                for (uint32_t k = 0; k < r.nwait && k < F4_TAA_MAX_WAIT; k++)
                {
                    const f4_taa_wait &q = r.wait[k];
                    F4L("TAA census: apply %llu | wait %u of %u at word %u: control %08x (function %s, %s, engine %s), "
                        "address %#llx, reference %08x, mask %08x, poll %u | for SKIP: %s | writer: %s at word %u, value "
                        "%08x\n",
                        (unsigned long long)r.call, k + 1u, r.nwait, q.at, q.ctl, k_f4pm_func[f4pm_wait_func(q.ctl)],
                        f4pm_wait_space(q.ctl) == 1u ? "memory" : f4pm_wait_space(q.ctl) == 0u ? "REGISTER" : "space ?",
                        f4pm_wait_engine(q.ctl) ? "PFP" : "ME", (unsigned long long)q.addr, q.ref, q.mask, q.poll,
                        k_f4q_name[q.why < 9u ? q.why : 2u], q.wr_op ? f4pm_op_name(q.wr_op) : "none", q.wr_at, q.wr_val);
                }
            }
        }
        /* F4r (P4): the dumps - three lines (the object in two), then the words that differ from the first dump */
        {
            static uint32_t r_seen = 0;
            static bool have_first = false;
            static f4r_dump D, F; /* this thread's alone: the one just read, the first one */
            const uint32_t s0 = __atomic_load_n(&g_f4r_seq, __ATOMIC_ACQUIRE);
            if (s0 != r_seen && !(s0 & 1u))
            {
                memcpy(&D, &g_f4r_dump, sizeof(D));
                __atomic_thread_fence(__ATOMIC_ACQUIRE);
                if (__atomic_load_n(&g_f4r_seq, __ATOMIC_ACQUIRE) == s0) /* else: written meanwhile, next second */
                {
                    r_seen = s0;
                    const uint32_t nsw = __atomic_load_n(&g_ul_render_switches, __ATOMIC_ACQUIRE),
                                   nsm = __atomic_load_n(&g_ul_same_resets, __ATOMIC_ACQUIRE),
                                   nrs = __atomic_load_n(&g_ul_resets_seen, __ATOMIC_ACQUIRE);
                    char tag[64];
                    if (!have_first)
                        snprintf(tag, sizeof(tag), "%s", nrs == 0u ? "launch" : "first (after resets)");
                    else
                        snprintf(tag, sizeof(tag), "reset %u", nrs);
                    F4L("F4r dump %s render %ux%u output %ux%u | apply %llu, phase %u of %u, resets seen %u (live render "
                        "switches %u, same-size %u), slot-10 calls inside resets %llu\n",
                        tag, D.lw, D.lh, D.ow, D.oh, (unsigned long long)D.call, D.cnt % (D.cyc ? D.cyc : 1u), D.cyc, nrs,
                        nsw, nsm, (unsigned long long)D.gen);
                    for (uint32_t h = 0; h < 2u; h++)
                    {
                        char t[600];
                        size_t tl = 0;
                        t[0] = 0;
                        for (uint32_t j = h * 56u; j < (h + 1u) * 56u; j++)
                            f4_cat(t, sizeof(t), &tl, " %08x", D.obj[j]);
                        F4L("F4r dump %s | obj+%#x:%s\n", tag, 0x40u + h * 56u * 4u, t);
                    }
                    {
                        char t[440];
                        size_t tl = 0;
                        t[0] = 0;
                        for (uint32_t j = 0; j < 22u; j++)
                            f4_cat(t, sizeof(t), &tl, " %016llx", (unsigned long long)D.in[j]);
                        F4L("F4r dump %s | in:%s\n", tag, t);
                    }
                    if (D.cb_ok)
                    {
                        char t[520];
                        size_t tl = 0;
                        t[0] = 0;
                        for (uint32_t j = 0; j < F4R_CB_WORDS; j++)
                            f4_cat(t, sizeof(t), &tl, " %08x", D.cb[j]);
                        F4L("F4r dump %s | taa cb @%#llx (DMA_DATA control %08x, %u bytes, %u in the range):%s\n", tag,
                            (unsigned long long)D.cb_src, D.cb_ctl, D.cb_bytes & 0x3ffffffu, D.ndma, t);
                    }
                    else
                        F4L("F4r dump %s | taa cb: not readable (%s; source %#llx, control %08x)\n", tag,
                            D.ndma == 0u ? "no DMA_DATA in the range, or no range walked" : "not an address in memory",
                            (unsigned long long)D.cb_src, D.cb_ctl);
                    if (!have_first)
                    {
                        memcpy(&F, &D, sizeof(F));
                        have_first = true;
                    }
                    else if (D.lw == F.lw && D.lh == F.lh && D.ow == F.ow && D.oh == F.oh)
                    {
                        char to[420], tc[300];
                        size_t ol = 0, cl = 0;
                        to[0] = tc[0] = 0;
                        uint32_t no = 0, nc = 0, ni = 0;
                        for (uint32_t j = 0; j < F4R_OBJ_WORDS; j++)
                            if (D.obj[j] != F.obj[j] && no++ < 40u)
                                f4_cat(to, sizeof(to), &ol, " +%#x", 0x40u + 4u * j);
                        for (uint32_t j = 0; j < 22u; j++)
                            ni += D.in[j] != F.in[j];
                        if (D.cb_ok && F.cb_ok)
                            for (uint32_t j = 0; j < F4R_CB_WORDS; j++)
                                if (D.cb[j] != F.cb[j] && nc++ < 40u)
                                    f4_cat(tc, sizeof(tc), &cl, " %u", j);
                        F4L("F4r diff %s vs the first dump (same render %ux%u, output %ux%u): obj words differ: %u%s%s ; in "
                            "words differ: %u of 22 ; cb words differ: %s%u%s%s\n",
                            tag, D.lw, D.lh, D.ow, D.oh, no, no ? " at" : "", to, ni, D.cb_ok && F.cb_ok ? "" : "(not both readable) ",
                            nc, nc ? " at" : "", tc);
                    }
                    else
                        F4L("F4r diff %s: render %ux%u output %ux%u, the first dump %ux%u -> %ux%u - not the same sizes, "
                            "no diff\n",
                            tag, D.lw, D.lh, D.ow, D.oh, F.lw, F.lh, F.ow, F.oh);
                }
            }
        }
        /* F4h: the first census frame's words, whole: hex, then every packet decoded (fsr4_f4_pm4.h) */
        {
            const uint32_t s0 = __atomic_load_n(&g_f4_dump.seq, __ATOMIC_ACQUIRE);
            if (s0 != dump_seen && !(s0 & 1u))
            {
                static uint32_t dw[F4_DUMP_WORDS]; /* this thread's alone */
                static f4_taa_rec dr;
                const uint32_t dn = g_f4_dump.n <= F4_DUMP_WORDS ? g_f4_dump.n : F4_DUMP_WORDS, dtotal = g_f4_dump.total;
                const uint64_t dcall = g_f4_dump.call;
                memcpy(dw, g_f4_dump.w, (size_t)dn * 4u);
                if (__atomic_load_n(&g_f4_dump.seq, __ATOMIC_ACQUIRE) == s0) /* else: written meanwhile, next second */
                {
                    dump_seen = s0;
                    F4L("TAA words: apply %llu | the game's upscaler recorded %u words; %u of them follow (hex, 8 a "
                        "line), then each packet\n",
                        (unsigned long long)dcall, dtotal, dn);
                    for (uint32_t i = 0; i < dn; i += 8u)
                    {
                        char t[160];
                        size_t tl = 0;
                        t[0] = 0;
                        for (uint32_t j = i; j < dn && j < i + 8u; j++)
                            f4_cat(t, sizeof(t), &tl, " %08x", dw[j]);
                        F4L("TAA words: %4u:%s\n", i, t);
                    }
                    f4_taa_walk(dw, dn, &dr); /* the waits' verdicts for the text (the same code SKIP runs) */
                    uint32_t i = 0, wk = 0;
                    while (i < dn)
                    {
                        const uint32_t h = dw[i];
                        const uint32_t size = ((h >> 30) == 2u || h == F4_NOP1) ? 1u : ((h >> 16) & 0x3fffu) + 2u;
                        if ((h >> 30) == 1u || size > dn - i)
                        {
                            F4L("TAA packet: word %u: %08x - not a packet this walk follows (or cut by the %u-word "
                                "limit): stopped\n",
                                i, h, F4_DUMP_WORDS);
                            break;
                        }
                        const f4_taa_wait *q = nullptr;
                        if ((h >> 30) == 3u && h != F4_NOP1 && ((h >> 8) & 0xffu) == 0x3cu)
                        {
                            if (wk < dr.nwait && wk < F4_TAA_MAX_WAIT && dr.wait[wk].at == i)
                                q = &dr.wait[wk];
                            wk++;
                        }
                        char t[700];
                        f4pm_packet_text(dw + i, size, i, q, t, sizeof(t));
                        F4L("TAA packet: %s\n", t);
                        i += size;
                    }
                    F4L("TAA words: apply %llu | for SKIP this frame: %s (%u dispatch packet%s, %u wait%s)\n",
                        (unsigned long long)dcall, k_f4w_name[dr.verdict < 6u ? dr.verdict : 1u], dr.ndisp,
                        dr.ndisp == 1u ? "" : "s", dr.nwait, dr.nwait == 1u ? "" : "s");
                }
            }
        }
        /* F4f, SKIP: the first frame it patched, and the first it refused with the reason - once each */
        if (!said_skip && __atomic_load_n(&g_f4c.skip_frames, __ATOMIC_ACQUIRE) != 0)
        {
            said_skip = true;
            F4L("Game TAA under FSR4 = SKIP: patching - on frames with our block the TAA's dispatch packets become NOPs "
                "of the same length (%llu packets on %llu frames so far); the output's alpha and the TAA's history are "
                "no longer refreshed by the game\n",
                (unsigned long long)g_f4c.skip_disp, (unsigned long long)g_f4c.skip_frames);
            /* F4h: what the first patched frame stood on - every wait it kept, and why */
            if (__atomic_load_n(&g_f4_skip_ok.set, __ATOMIC_ACQUIRE) != 0)
            {
                F4L("Game TAA under FSR4 = SKIP: first patched at apply %llu - %u words, %u dispatch packet(s) made "
                    "NOPs, %u wait(s) kept%s\n",
                    (unsigned long long)g_f4_skip_ok.call, g_f4_skip_ok.words, g_f4_skip_ok.ndisp, g_f4_skip_ok.nwait,
                    g_f4_skip_ok.nwait ? ":" : "");
                for (uint32_t k = 0; k < g_f4_skip_ok.nwait && k < F4_TAA_MAX_WAIT; k++)
                {
                    const f4_taa_wait &q = g_f4_skip_ok.wait[k];
                    F4L("Game TAA under FSR4 = SKIP: kept wait at word %u: memory %#llx, (value & %08x) %s %08x, engine "
                        "%s - satisfied by the %s at word %u of the same range, which stays and writes %08x there\n",
                        q.at, (unsigned long long)q.addr, q.mask, k_f4pm_func[f4pm_wait_func(q.ctl)], q.ref,
                        f4pm_wait_engine(q.ctl) ? "PFP" : "ME", f4pm_op_name(q.wr_op), q.wr_at, q.wr_val);
                }
            }
        }
        if (!said_skip_why && __atomic_load_n(&g_f4_skip_why.set, __ATOMIC_ACQUIRE) != 0)
        {
            said_skip_why = true;
            char t[400];
            size_t tl = 0;
            t[0] = 0;
            for (uint32_t f = 0; f < 12u; f++)
                if (g_f4_skip_why.flags & (1u << f))
                    f4_cat(t, sizeof(t), &tl, "%s%s", tl ? ", " : "", k_f4wf_name[f]);
            F4L("Game TAA under FSR4 = SKIP: NOT patched at apply %llu, the TAA ran (said once; counted in the 15 s TAA "
                "line) - %s | %u words, the first packet not on the list: header %08x (type %u, opcode %02x) at word "
                "%u | flagged: %s\n",
                (unsigned long long)g_f4_skip_why.call, k_f4w_name[g_f4_skip_why.verdict < 6u ? g_f4_skip_why.verdict : 1u],
                g_f4_skip_why.words, g_f4_skip_why.why_h, g_f4_skip_why.why_h >> 30, (g_f4_skip_why.why_h >> 8) & 0xffu,
                g_f4_skip_why.why_at, tl ? t : "nothing");
            for (uint32_t k = 0; k < g_f4_skip_why.nwait && k < 4u; k++) /* F4h: the waits, each with its verdict */
                F4L("Game TAA under FSR4 = SKIP: wait %u of %u at word %u: control %08x, address %#llx, reference %08x, "
                    "mask %08x - %s | writer: %s at word %u, value %08x\n",
                    k + 1u, g_f4_skip_why.nwait, g_f4_skip_why.wait[k].at, g_f4_skip_why.wait[k].ctl,
                    (unsigned long long)g_f4_skip_why.wait[k].addr, g_f4_skip_why.wait[k].ref, g_f4_skip_why.wait[k].mask,
                    k_f4q_name[g_f4_skip_why.wait[k].why < 9u ? g_f4_skip_why.wait[k].why : 2u],
                    g_f4_skip_why.wait[k].wr_op ? f4pm_op_name(g_f4_skip_why.wait[k].wr_op) : "none",
                    g_f4_skip_why.wait[k].wr_at, g_f4_skip_why.wait[k].wr_val);
        }
        f4_fov_say(); /* G6: the live field of view's kill switch and its flips */
        /* the counters, every 15 s while FSR4 was ever picked (the log exists from then on) */
        if (++ticks % 15u != 0)
            continue;
        /* F4d: the window as it really was (15 sleeps of 1 s are longer than 15 s), whether the line is written or not */
        const uint64_t w_ticks = now - w_tsc;
        const uint64_t w_dc = calls - w_calls;
        const uint64_t flips = __atomic_load_n(&g_flips, __ATOMIC_RELAXED); /* the worker's: the game's flips taken */
        const uint64_t w_df = flips - w_flips;
        w_tsc = now;
        w_calls = calls;
        w_flips = flips;
        if (g_f4.base == 0 || g_label == nullptr)
            continue;
        /* GPU time of the last blocks: the two timestamps around each (10 ns ticks) */
        double ms_min = 1e30, ms_sum = 0.0;
        int ms_n = 0;
        /* F4f: the game's TAA - from the timestamp in front of the upscaler's commands to the block's head (taa), and
         * to the block's end (all); only a head that follows its TAA timestamp within 50 ms is the same frame's */
        double taa_min = 1e30, taa_sum = 0.0, all_sum = 0.0;
        int taa_n = 0;
        /* F4l: RCAS - from the stamp in front of it to the block's end; only a stamp between the block's two is this
         * block's (a slot's last RCAS stamp stays behind when its next block has none) */
        double rc_min = 1e30, rc_sum = 0.0, ch_sum = 0.0;
        int rc_n = 0;
        /* Step B: the depth of field's d0 / d1, only when both are between this block's head and end */
        double df_min = 1e30, df_sum = 0.0, df_first = 0.0, df_rest = 0.0, df_tail = 0.0;
        int df_n = 0, df_firstn = 0;
        ps5vk_flush_cpu_cache((const void *)f4_ts(0, 0), F4_RING * 48u); /* + F4l's RCAS stamps + Step B's two */
        ps5vk_flush_cpu_cache((const void *)f4_marker(), 4);
        ps5vk_flush_cpu_cache((const void *)f4_fence(), 8);
        for (uint32_t i = 0; i < F4_RING; i++)
        {
            const uint64_t a = *f4_ts(i, 0), b = *f4_ts(i, 1);
            if (a != 0 && b > a && b - a < 100000000ull)
            {
                const double ms = (double)(b - a) / 100000.0;
                ms_min = ms < ms_min ? ms : ms_min;
                ms_sum += ms;
                ms_n++;
                const uint64_t m = *f4_ts_rcas(i);
                if (m > a && m < b)
                {
                    const double rm = (double)(b - m) / 100000.0;
                    rc_min = rm < rc_min ? rm : rc_min;
                    rc_sum += rm;
                    ch_sum += (double)(m - a) / 100000.0;
                    rc_n++;
                }
                const uint64_t d0 = *f4_ts_dof(i, 0), d1 = *f4_ts_dof(i, 1);
                if (d0 > a && d1 > d0 && d1 <= b)
                {
                    const bool hm = m > a && m <= d0;
                    df_first += hm ? (double)(d0 - m) / 100000.0 : 0.0;
                    df_firstn += hm ? 1 : 0;
                    const double dm = (double)(d1 - d0) / 100000.0;
                    df_min = dm < df_min ? dm : df_min;
                    df_sum += dm;
                    df_rest += (double)(b - d1) / 100000.0;
                    df_tail += (double)(b - (hm ? m : d0)) / 100000.0;
                    df_n++;
                }
                const uint64_t t0 = *f4_ts_taa(i);
                if (t0 != 0 && a > t0 && a - t0 < 5000000ull)
                {
                    const double tm = (double)(a - t0) / 100000.0;
                    taa_min = tm < taa_min ? tm : taa_min;
                    taa_sum += tm;
                    all_sum += (double)(b - t0) / 100000.0;
                    taa_n++;
                }
            }
        }
        const uint64_t c1[7] = {calls, ins, g_f4c.notready, g_f4c.keymiss, g_f4c.noroom, g_f4c.resets, g_f4c.bridged};
        const int var = g_f4.var, phase = g_f4.phase;
        const uint32_t jbits[2] = {g_f4_jit[0], g_f4_jit[1]};
        float jlog[2];
        memcpy(jlog, jbits, 8);
        static const char *const pn[4] = {"none", "building", "ready", "draining"};
        char f4r_line[200]; /* F4r (P5): how dirty the pictures are, and the motion factor when it is a test */
        {
            const int mk = f4r_mvk_now();
            const int ml = snprintf(f4r_line, sizeof(f4r_line),
                                    " | live render switches %u (same-size resets %u), render at launch %ux%u",
                                    __atomic_load_n(&g_ul_render_switches, __ATOMIC_ACQUIRE),
                                    __atomic_load_n(&g_ul_same_resets, __ATOMIC_ACQUIRE), g_ul_boot_rw, g_ul_boot_rh);
            if (mk != 1000 && ml > 0 && (size_t)ml < sizeof(f4r_line))
                snprintf(f4r_line + ml, sizeof(f4r_line) - (size_t)ml, " | mv k %.3f", (double)mk / 1000.0);
        }
        F4L("15 s: chain %s (%s%s) render %ux%u output %ux%u | applies %llu, inserted %llu, skipped: not ready %llu, "
            "other images %llu, no room %llu | history resets %llu, gaps bridged %llu%s | totals: inserted %llu of %llu, "
            "not ready %llu, "
            "other images %llu, no room %llu, not in the buffer %llu, layout bad %llu | blocks built %llu, build "
            "fails %llu, images refused %llu, chain builds %llu | block %llu words, GPU %s%.2f ms min %.2f ms avg "
            "(%d blocks), TAA %.2f ms (%d) | marker %u of %llu, fence %u of %u | jitter in the UBO %+.4f %+.4f (%s)%s\n",
            var >= 0 ? f4_V(var).name : "-", pn[phase & 3], g_f4.dead ? ", OFF for the session" : "", have ? K.lw : 0u,
            have ? K.lh : 0u, have ? K.ow : 0u, have ? K.oh : 0u, (unsigned long long)(c1[0] - c0[0]),
            (unsigned long long)(c1[1] - c0[1]), (unsigned long long)(c1[2] - c0[2]), (unsigned long long)(c1[3] - c0[3]),
            (unsigned long long)(c1[4] - c0[4]), (unsigned long long)(c1[5] - c0[5]),
            (unsigned long long)(c1[6] - c0[6]),
            __atomic_load_n(&g_f4_gapreset, __ATOMIC_ACQUIRE) ? " (TEST gap-reset: none bridged)" : "",
            (unsigned long long)ins,
            (unsigned long long)calls, (unsigned long long)g_f4c.notready, (unsigned long long)g_f4c.keymiss,
            (unsigned long long)g_f4c.noroom, (unsigned long long)g_f4c.nocb, (unsigned long long)g_f4c.layout_bad,
            (unsigned long long)g_f4c.builds, (unsigned long long)g_f4c.build_fails, (unsigned long long)g_f4c.key_bad,
            (unsigned long long)g_f4c.rebuilds, (unsigned long long)g_f4c.words, ms_n ? "" : "(no timestamps) ",
            ms_n ? ms_min : 0.0, ms_n ? ms_sum / ms_n : 0.0, ms_n, taa_n ? taa_sum / taa_n : 0.0, taa_n,
            (unsigned)*f4_marker(),
            (unsigned long long)g_f4c.last_seq, (unsigned)*f4_fence(), g_f4.fence_val, (double)jlog[0], (double)jlog[1],
            k_f4_jitname[__atomic_load_n(&g_f4_jitmode, __ATOMIC_ACQUIRE) & 3], f4r_line);
        memcpy(c0, c1, sizeof(c0));
        {
            /* FILM-TAA: the film after the game's TAA - said while it runs or once it ever ran */
            static uint64_t w_tins = 0, w_tps = 0;
            const uint64_t tps = __atomic_load_n(&g_f4c.taa_pass, __ATOMIC_ACQUIRE);
            const int tl = __atomic_load_n(&g_f4_taa_live, __ATOMIC_ACQUIRE);
            if (tl >= 0 || tins != 0u)
                F4L("15 s film after TAA: %s | inserted %llu (with the copy %llu), totals %llu (%llu) | kill switch %s\n",
                    tl < 0                ? "not running"
                    : tl == F4_VAR_TAA    ? "on its own variant (EXP + copy)"
                                          : "on the FSR4 chain kept from before (lent)",
                    (unsigned long long)(tins - w_tins), (unsigned long long)(tps - w_tps), (unsigned long long)tins,
                    (unsigned long long)tps, __atomic_load_n(&g_f4_taa_off, __ATOMIC_ACQUIRE) ? "ON" : "off");
            w_tins = tins;
            w_tps = tps;
        }
        {
            /* F4l: the sharpness, what reached the GPU and what RCAS costs there */
            static uint64_t w_rcas = 0, w_ins = 0;
            const uint64_t rb = __atomic_load_n(&g_f4c.rcas_blocks, __ATOMIC_ACQUIRE);
            const int now = f4_sharp_now();
            F4L("15 s sharpness: %s (s %.2f)%s%s | blocks with RCAS inserted %llu of %llu | RCAS on the GPU %s%.2f ms min "
                "%.2f ms avg (%d blocks: last chain kernel done -> block end) | chain without it %.2f ms avg\n",
                k_f4_sharp_name[now], (double)k_f4_sharp_s[now],
                __atomic_load_n(&g_f4_sharp_force, __ATOMIC_ACQUIRE) == 0 ? " forced OFF (comparison)" : "",
                g_f4.rcas_ok ? "" : " - RCAS not built", (unsigned long long)(rb - w_rcas),
                (unsigned long long)(ins - w_ins), rc_n ? "" : "(no stamps) ", rc_n ? rc_min : 0.0,
                rc_n ? rc_sum / rc_n : 0.0, rc_n, rc_n ? ch_sum / rc_n : 0.0);
            w_rcas = rb;
            w_ins = ins;
        }
        {
            /* F4u: the colour grade, what reached the GPU and what the last dispatch (RCAS and / or the grade) costs */
            static uint64_t w_col = 0, w_ins2 = 0;
            const uint64_t cb = __atomic_load_n(&g_f4c.color_blocks, __ATOMIC_ACQUIRE);
            const int now = f4_color_now();
            F4L("15 s color: %s (contrast %.2f, vibrance %.2f)%s%s | sharpness %s | blocks with the grade inserted %llu "
                "of %llu | last dispatch (RCAS and / or grade) on the GPU %s%.2f ms min %.2f ms avg (%d blocks) | UBO "
                "byte 100 = 0x%08x\n",
                k_f4_color_name[now], (double)k_f4_color_con[now], (double)k_f4_color_vib[now],
                __atomic_load_n(&g_f4_color_force, __ATOMIC_ACQUIRE) >= 0 ? " forced (comparison)" : "",
                __atomic_load_n(&g_f4_color_split, __ATOMIC_ACQUIRE) ? " split test" : "",
                k_f4_sharp_name[f4_sharp_now()], (unsigned long long)(cb - w_col), (unsigned long long)(insb - w_ins2),
                rc_n ? "" : "(no stamps) ", rc_n ? rc_min : 0.0, rc_n ? rc_sum / rc_n : 0.0, rc_n, f4_grade_word());
            w_col = cb;
            w_ins2 = insb;
        }
        {
            /* WindyFilm: the film, what reached the GPU; its cost is the last dispatch's time with it against without */
            static uint64_t w_film = 0, w_ins3 = 0;
            const uint64_t fb = __atomic_load_n(&g_f4c.film_blocks, __ATOMIC_ACQUIRE);
            const uint32_t fw = f4_film_word();
            /* k (wf_k.h): its mode, and in AUTO the k the window's exposures give (min / mean / max) */
            char kl[200];
            {
                const float fk = f4_film_kbyte();
                const uint32_t en = g_f4_expw.n;
                char md[32];
                if (fk < 0.0f)
                    snprintf(md, sizeof md, "capped at %.2f", (double)-fk);
                else
                    snprintf(md, sizeof md, "no cap");
                if (fk <= 0.0f && __atomic_load_n(&g_wfa.using_a, __ATOMIC_ACQUIRE))
                    snprintf(kl, sizeof kl,
                             "k = %.4f: A x r x %.2f = %.4f (A %.5g, r %.5g) at w %.2f over the r-curve's %.4f (Fable "
                             "12-17)",
                             (double)g_wfa.kf, (double)g_wfa_ak, (double)g_wfa.ka,
                             (double)g_wfa.A, (double)g_wfa.r, (double)g_wfa.w, (double)g_wfa.kr);
                else if (fk <= 0.0f && g_f4_film_kr > 0.0f)
                    snprintf(kl, sizeof kl, "k from r by the measured curve = %.4f (r %.5g; A: %s)",
                             (double)g_f4_film_kr, (double)g_f4_film_krr,
                             __atomic_load_n(&g_wfa.lock, __ATOMIC_ACQUIRE) == 0  ? "searching"
                             : __atomic_load_n(&g_wfa_nouse_on, __ATOMIC_ACQUIRE) ? "off by " WF_FLAG_ANOUSE
                             : !g_wfa.trusted                                     ? "not trusted"
                                                                                  : "easing");
                else if (fk > 0.0f)
                    snprintf(kl, sizeof kl, "k FIXED %.2f", (double)fk);
                else if (en && g_f4_expw.seen == __atomic_load_n(&g_f4_expw_req, __ATOMIC_ACQUIRE))
                    snprintf(kl, sizeof kl, "k AUTO %s, live min / mean / max %.3f / %.3f / %.3f", md,
                             (double)wf_k_cpu(fk, exp2f(g_f4_expw.mn[0]), WF_PRE_EXPOSURE),
                             (double)wf_k_cpu(fk, exp2f((float)(g_f4_expw.s[0] / en)), WF_PRE_EXPOSURE),
                             (double)wf_k_cpu(fk, exp2f(g_f4_expw.mx[0]), WF_PRE_EXPOSURE));
                else
                    snprintf(kl, sizeof kl, "k AUTO %s (no exposure window yet)", md);
            }
            if (fw != 0u || fb != w_film || f4_wfx_on()) /* G1: and with the film OFF while an effect runs */
                F4L("15 s film: %d (strength %d %%, contrast %d %%, HDR contrast %d %%, LUT EI %+d + the film's %+d, half "
                    "%d, %s; grain %s %s %s%s; halation %s, bloom %s, streak %s%s) | blocks with the film "
                    "inserted %llu of %llu | last dispatch (RCAS, grade and / or film, and the halation passes' and the "
                    "grain template's before it) on the GPU %s%.2f ms min "
                    "%.2f ms avg (%d blocks) | UBO byte 112 = 0x%08x\n",
                    __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_film_str, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_film_con, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_film_hdr, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_film_ei, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_film_bias, __ATOMIC_ACQUIRE), __atomic_load_n(&g_f4_film_half, __ATOMIC_ACQUIRE),
                    kl, WF_GRAIN_NAMES[__atomic_load_n(&g_f4_grain_lvl, __ATOMIC_ACQUIRE) & 7],
                    WF_GSTOCK_NAMES[f4_fx_stock()],
                    WF_GAUGE_NAMES[__atomic_load_n(&g_f4_grain_gauge, __ATOMIC_ACQUIRE) & 3],
                    f4_grain_word() != 0u && !g_f4.grain_ok ? " - no template this session" : "",
                    WF_HAL_NAMES[__atomic_load_n(&g_f4_hal_lvl, __ATOMIC_ACQUIRE) % WF_NHAL],
                    WF_BLOOM_NAMES[__atomic_load_n(&g_f4_bloom_lvl, __ATOMIC_ACQUIRE) % WF_NBLOOM],
                    WL_STREAK_NAMES[__atomic_load_n(&g_f4_streak_lvl, __ATOMIC_ACQUIRE) < WL_NSTREAK
                                        ? __atomic_load_n(&g_f4_streak_lvl, __ATOMIC_ACQUIRE) : WL_NSTREAK - 1],
                    f4_hal_word() != 0u && !g_f4.hal_ok ? " - none this session" : "",
                    (unsigned long long)(fb - w_film), (unsigned long long)(insb - w_ins3), rc_n ? "" : "(no stamps) ",
                    rc_n ? rc_min : 0.0, rc_n ? rc_sum / rc_n : 0.0, rc_n, fw);
            w_film = fb;
            w_ins3 = insb;
        }
        {
            /* lens Step A: the lens, what reached the GPU; its cost is the last dispatch's time with it against without
             * (the 15 s color line, lens OFF, same sharpness and film) */
            static uint64_t w_lens = 0, w_ins4 = 0;
            const uint64_t lb = __atomic_load_n(&g_f4c.lens_blocks, __ATOMIC_ACQUIRE);
            const int ln = __atomic_load_n(&g_f4_lens_on, __ATOMIC_ACQUIRE);
            if (ln > 0 || lb != w_lens)
                F4L("15 s lens: %d (amount %d %%, anamorphic %.2fx, half %d) | sharpness %s, film %d | blocks with the "
                    "lens inserted %llu of %llu | last dispatch on the GPU %s%.2f ms min %.2f ms avg (%d blocks) | UBO "
                    "byte 100 = 0x%08x\n",
                    ln, __atomic_load_n(&g_f4_lens_amt, __ATOMIC_ACQUIRE),
                    (double)__atomic_load_n(&g_f4_lens_ana, __ATOMIC_ACQUIRE) * 0.01,
                    __atomic_load_n(&g_f4_lens_half, __ATOMIC_ACQUIRE), k_f4_sharp_name[f4_sharp_now()],
                    __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE), (unsigned long long)(lb - w_lens),
                    (unsigned long long)(insb - w_ins4), rc_n ? "" : "(no stamps) ", rc_n ? rc_min : 0.0,
                    rc_n ? rc_sum / rc_n : 0.0, rc_n, f4_grade_word() | f4_lens_bend_word());
            w_lens = lb;
            w_ins4 = insb;
        }
        {
            /* LENSFX: the rows, what reached the GPU; the cost is the last dispatch's time against the same line with
             * the rows OFF (the console plan, THIET-KE-LENSFX-1217.md 12) */
            static uint64_t w_fx = 0, w_ins6 = 0;
            const uint64_t xb = __atomic_load_n(&g_f4c.fx_blocks, __ATOMIC_ACQUIRE);
            float f[8];
            f4_fx_now(f);
            char nv[112]; /* G6: natural vignetting's tan: the hidden file's, else the live one */
            if (__atomic_load_n(&g_f4_fx_tyfile, __ATOMIC_ACQUIRE) != 0)
                snprintf(nv, sizeof(nv), "%.3f, the hidden file", (double)f[6]);
            else
            {
                char lv[80];
                f4_fov_str(lv, sizeof(lv));
                snprintf(nv, sizeof(nv), "%.3f when not live, fov %s", (double)f[6], lv);
            }
            if (wx_geo(f) || wx_vigs(f) || wx_soft(f) || xb != w_fx)
                F4L("15 s fx: vignette %.2f, natural %.2f (tan_y %s), aberration %.4f, barrel %.2f, radial %.3f, "
                    "softness %.2f | sharpness %s, film %d, lens %d | blocks with them inserted %llu of %llu | last "
                    "dispatch on the GPU %s%.2f ms min %.2f ms avg (%d blocks)\n",
                    (double)f[4], (double)f[5], nv, (double)f[1], (double)f[0], (double)f[2], (double)f[3],
                    k_f4_sharp_name[f4_sharp_now()], __atomic_load_n(&g_f4_film_id, __ATOMIC_ACQUIRE),
                    __atomic_load_n(&g_f4_lens_on, __ATOMIC_ACQUIRE), (unsigned long long)(xb - w_fx),
                    (unsigned long long)(ins - w_ins6), rc_n ? "" : "(no stamps) ", rc_n ? rc_min : 0.0,
                    rc_n ? rc_sum / rc_n : 0.0, rc_n);
            w_fx = xb;
            w_ins6 = ins;
        }
#ifdef WF_CAP_LENS
        if ((g_wf_caps & WF_CAP_LENS) != 0u && __atomic_load_n(&g_wf_live_lview, __ATOMIC_ACQUIRE) == 1)
        {
            /* lensview (#17): The lens's own view at CINEMATICS ONLY - the cinematic test as the render thread has it */
            const int zum = __atomic_load_n(&g_wd_znear_um, __ATOMIC_ACQUIRE);
            F4L("15 s lens view: CINEMATICS %s (near %.3f%s)%s\n",
                __atomic_load_n(&g_wd_cine.on, __ATOMIC_ACQUIRE) != 0 ? "on" : "waiting", (double)zum * 1e-6,
                zum > 0 ? ", the camera's" : ": no planes read",
                __atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1 ? ""
                                                                      : " - the camera's planes have no source this session");
        }
#endif
        {
            /* Step B: the depth of field while its row is on or its blocks went in. What it costs is "chain end ->
             * block end" here against the same figure with the row OFF (the RCAS line's last dispatch), same rows */
            static uint64_t w_dof = 0, w_ins5 = 0, w_drs = 0, w_subj[WD_SUBJ_NOSRC + 1] = {};
            const uint64_t db = __atomic_load_n(&g_f4c.dof_blocks, __ATOMIC_ACQUIRE);
            const uint64_t dr = __atomic_load_n(&g_f4c.dof_restarts, __ATOMIC_ACQUIRE);
            const int row = __atomic_load_n(&g_wd_row, __ATOMIC_ACQUIRE);
            if (f4_dof_wanted() && (row != 0 || db != w_dof))
            {
                const int fo = __atomic_load_n(&g_wd_focus, __ATOMIC_ACQUIRE);
                char fs[48];
                if (fo == 0)
                    snprintf(fs, sizeof(fs), "AUTO");
                else if (fo == -1)
                    snprintf(fs, sizeof(fs), "THE CHARACTER");
                else
                    snprintf(fs, sizeof(fs), "%.2f m (fixed)", (double)fo * 0.01);
                char sj[320] = "";
                if (fo == -1) /* B7: the reads at the inserts of this window, and why none */
                {
                    int o = snprintf(sj, sizeof(sj), ": %.2f m now (%s", (double)__atomic_load_n(&g_wd_subj_mm, __ATOMIC_ACQUIRE) * 1e-3,
                                     f4_subj_names[0]);
                    for (int k = 0; k <= WD_SUBJ_NOSRC && o > 0 && o < (int)sizeof(sj); k++)
                    {
                        const uint64_t c = __atomic_load_n(&g_f4c.subj[k], __ATOMIC_ACQUIRE);
                        if (k == 0 || c != w_subj[k])
                            o += snprintf(sj + o, sizeof(sj) - (size_t)o, "%s%s %llu", k == 0 ? " " : ", AUTO: ",
                                          k == 0 ? "" : f4_subj_names[k], (unsigned long long)(c - w_subj[k]));
                    }
                    if (o > 0 && o < (int)sizeof(sj))
                        snprintf(sj + o, sizeof(sj) - (size_t)o, ")");
                }
                const double fr = (double)__atomic_load_n(&g_wd_frate, __ATOMIC_ACQUIRE) * 1e-4;
                const double fps = fr > 0.0 && fr < 1.0 ? 60.0 * log(0.92) / log(1.0 - fr) : 0.0;
                const int zum = __atomic_load_n(&g_wd_znear_um, __ATOMIC_ACQUIRE);
                char zs[48];
                if (zum > 0)
                    snprintf(zs, sizeof(zs), "%.3f (the camera's)", (double)zum * 1e-6);
                else
                    snprintf(zs, sizeof(zs), "%.3f (fixed)", (double)(g_wd_rows.zn > 0.0f ? g_wd_rows.zn : WD_ZNEAR));
                char rs[48]; /* #21 D2: CINEMATICS ONLY's test as the render thread has it now (wd_cine.h) */
                if (row == 1 && __atomic_load_n(&g_wd_cine.on, __ATOMIC_ACQUIRE) != 0)
                    snprintf(rs, sizeof(rs), "CINEMATICS: on (near %.3f)", (double)zum * 1e-6);
                else
                    snprintf(rs, sizeof(rs), "%s", row == 2 ? "WHOLE GAME" : row == 1 ? "CINEMATICS: waiting" : "OFF");
                const int hn = __atomic_load_n(&g_wd_half_now, __ATOMIC_ACQUIRE);
                const char *const qn[3] = {"AUTO", "QUARTER", "HALF"};
                char fv[80]; /* G6: the field of view the circles take */
                f4_fov_str(fv, sizeof(fv));
                F4L("15 s dof: %s%s, quality %s (row %s, %s) | blocks with it inserted %llu of %llu | focus %s%s | near "
                    "%s | fov %s%s | easing %.4f (%.1f fps), started over %llu | on the GPU %sfirst pass %.2f (%d), dof "
                    "%.2f min %.2f avg, rest %.2f, chain end -> block end %.2f ms avg (%d blocks)\n",
                    rs, g_f4.dof_ok ? "" : " - not made this session",
                    hn > 0 ? "HALF" : hn < 0 ? "QUARTER (no memory for HALF)" : "QUARTER",
                    qn[g_wd_rows.qual >= 0 && g_wd_rows.qual <= 2 ? g_wd_rows.qual : 1],
                    g_wd_model == 2 ? "PS5 Pro" : g_wd_model == 1 ? "base PS5" : "console not known",
                    (unsigned long long)(db - w_dof), (unsigned long long)(insb - w_ins5), fs, sj, zs, fv,
                    g_wd_rows.tany ? " - the hidden tan file wins" : "", fr, fps, (unsigned long long)(dr - w_drs),
                    df_n ? "" : "(no stamps) ", df_firstn ? df_first / df_firstn : 0.0, df_firstn, df_n ? df_min : 0.0,
                    df_n ? df_sum / df_n : 0.0, df_n ? df_rest / df_n : 0.0, df_n ? df_tail / df_n : 0.0, df_n);
            }
            w_dof = db;
            w_ins5 = insb;
            w_drs = dr;
            for (int k = 0; k <= WD_SUBJ_NOSRC; k++)
                w_subj[k] = __atomic_load_n(&g_f4c.subj[k], __ATOMIC_ACQUIRE);
        }
        {
            /* G6 C4, the log only: the angle the picture takes (the upscaler's inputs, as on the PC) beside the camera
             * frame's own (wl_subject.h wls_fov), read now - console check K2 of FABLE-LIVEFOV-DESIGN.md: is the tan
             * ratio one constant (0.6375 on foot in D0), or do the two agree somewhere? */
            const int u6 = __atomic_load_n(&g_wfv_tan_u6, __ATOMIC_ACQUIRE);
            if (u6 != 0 || __atomic_load_n(&g_wfv_bad, __ATOMIC_ACQUIRE) != 0u)
            {
                char lv[80], fr[112];
                f4_fov_str(lv, sizeof(lv));
                snprintf(fr, sizeof(fr), "not read (no source this build)");
#ifdef WLS_VA_FRAMES
                if (__atomic_load_n(&g_wd_subj_ok, __ATOMIC_ACQUIRE) == 1)
                {
                    /* the game's writable globals only (always mapped); never the render thread's ped cache */
                    const auto rd = [](uint64_t a, void *d, size_t n) -> bool {
                        if (a < GAME_BASE + GB(WLS_VA_DATA_LO) || a + n > GAME_BASE + GB(WLS_VA_DATA_HI))
                            return false;
                        memcpy(d, (const void *)(uintptr_t)a, n);
                        return true;
                    };
                    static const char *const nm[WLS_FOV_NWHY] = {"ok", "no slot", "not readable", "not a number",
                                                                 "out of 5 .. 120 deg", "tan not tan(deg / 2)",
                                                                 "not 16 / 9"};
                    float o[3];
                    const int why = wls_fov(GAME_BASE, rd, o);
                    if (why == WLS_FOV_OK && u6 > 0)
                        snprintf(fr, sizeof(fr), "%.2f deg (tan %.4f, ok) | tan upscaler / frame %.4f", (double)o[0],
                                 (double)o[2], (double)u6 * 1e-6 / (double)o[2]);
                    else if (why == WLS_FOV_OK)
                        snprintf(fr, sizeof(fr), "%.2f deg (tan %.4f, ok)", (double)o[0], (double)o[2]);
                    else
                        snprintf(fr, sizeof(fr), "refused: %s", nm[why >= 0 && why < WLS_FOV_NWHY ? why : 2]);
                }
                else
                    snprintf(fr, sizeof(fr), "not read (the character's source: not this game build, or not tested)");
#endif
                F4L("15 s fov: upscaler %s | frame %s\n", lv, fr);
            }
        }
        /* F4f: the game's TAA in GPU time, a line of its own. Both timestamps are written when the GPU's pipe reaches
         * them: "TAA" is what ran between the upscaler's first command and the block's head; if the TAA's compute
         * were still running at the head (the block's opening barrier, after the head, waits for it), that part shows
         * in the block's own time instead - "start to block end" holds both whichever way, so that figure with the
         * TAA run and with it skipped is the whole gain. */
        {
            const uint64_t tt = __atomic_load_n(&g_f4c.taa_ts, __ATOMIC_RELAXED);
            F4L("15 s TAA: the game's TAA on the GPU %s%.2f ms min %.2f ms avg (%d blocks: upscaler start -> block "
                "head) | upscaler start -> block end %.2f ms avg | timestamps in front of the upscaler: %llu, %llu in "
                "all%s\n",
                taa_n ? "" : "(no pair) ", taa_n ? taa_min : 0.0, taa_n ? taa_sum / taa_n : 0.0, taa_n,
                taa_n ? all_sum / taa_n : 0.0, (unsigned long long)(tt - w_taa_ts), (unsigned long long)tt,
                __atomic_load_n(&g_f4_nots, __ATOMIC_ACQUIRE) ? " (timestamps are off: " F4_FLAG_NOTS ")" : "");
            w_taa_ts = tt;
            const uint64_t sk[3] = {__atomic_load_n(&g_f4c.skip_frames, __ATOMIC_RELAXED),
                                    __atomic_load_n(&g_f4c.skip_disp, __ATOMIC_RELAXED),
                                    __atomic_load_n(&g_f4c.skip_refused, __ATOMIC_RELAXED)};
            F4L("15 s TAA skip: Game TAA under FSR4 = %s | frames with the TAA's dispatches skipped %llu (%llu "
                "dispatch packets), frames with our block where the TAA still ran because its words did not pass the "
                "list %llu | in all: %llu frames, %llu packets, %llu not passed\n",
                __atomic_load_n(&g_f4_skiptaa, __ATOMIC_ACQUIRE) ? "SKIP (experimental)" : "RUN (the default)",
                (unsigned long long)(sk[0] - w_skip[0]), (unsigned long long)(sk[1] - w_skip[1]),
                (unsigned long long)(sk[2] - w_skip[2]), (unsigned long long)sk[0], (unsigned long long)sk[1],
                (unsigned long long)sk[2]);
            {
                /* F4q 6.5: the upscaler's shape over the window */
                static uint64_t w_sh[8] = {0, 0, 0, 0, 0, 0, 0, 0};
                static uint64_t w_mud = 0;
                const uint64_t mud = __atomic_load_n(&g_f4q_sh.mid_ud, __ATOMIC_RELAXED);
                const uint64_t sh[8] = {__atomic_load_n(&g_f4q_sh.known, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4q_sh.other, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4q_sh.held, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4q_sh.back_resets, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_flip_seq, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4c.calls, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4q_sh.mid, __ATOMIC_RELAXED),
                                        __atomic_load_n(&g_f4q_sh.mid_bad, __ATOMIC_RELAXED)};
                const f4_key pk = g_f4_pub.key; /* the pair now running (a log only: a torn read shows as odd sizes) */
                F4L("15 s shape: known (2: %ux%u + %ux%u) on %llu frames | other on %llu (last %u dispatches, extra "
                    "%ux%u, first at apply %llu) | blocks held for the shape %llu, history resets on return %llu | put "
                    "before the extra pass %llu (tail not movable %llu, the game's user data not found %llu) | SKIP "
                    "patched %llu | flips %llu, applies %llu%s%s%s\n",
                    (pk.lw + 7u) / 8u, (pk.lh + 7u) / 8u, (pk.ow + 7u) / 8u, (pk.oh + 7u) / 8u,
                    (unsigned long long)(sh[0] - w_sh[0]), (unsigned long long)(sh[1] - w_sh[1]),
                    (unsigned)g_f4q_sh.last_nd, (unsigned)g_f4q_sh.ex_w, (unsigned)g_f4q_sh.ex_h,
                    (unsigned long long)g_f4q_sh.first_other, (unsigned long long)(sh[2] - w_sh[2]),
                    (unsigned long long)(sh[3] - w_sh[3]), (unsigned long long)(sh[6] - w_sh[6]),
                    (unsigned long long)(sh[7] - w_sh[7]), (unsigned long long)(mud - w_mud),
                    (unsigned long long)(sk[0] - w_skip[0]),
                    (unsigned long long)(sh[4] - w_sh[4]), (unsigned long long)(sh[5] - w_sh[5]),
                    __atomic_load_n(&g_f4q_focus_insert, __ATOMIC_ACQUIRE) ? " | TEST focus-insert" : "",
                    __atomic_load_n(&g_f4q_focus_fg, __ATOMIC_ACQUIRE) ? " | TEST focus-fg" : "",
                    __atomic_load_n(&g_f4q_focus_mid, __ATOMIC_ACQUIRE) ? " | focus-mid" : " | focus-mid OFF");
                memcpy(w_sh, sh, sizeof(w_sh));
                w_mud = mud;
            }
            memcpy(w_skip, sk, sizeof(w_skip));
        }
        /* F4d: the real frame rate and what paces it. A line of its own (flog cuts at 1024 bytes). The limiter's
         * figures are the worker's plain globals, read here as write_counters reads them from the housekeeping thread;
         * a figure caught mid-change is one window's line at the most. */
        {
            const uint64_t per = __atomic_load_n(&g_period_ticks, __ATOMIC_RELAXED);
            const uint64_t vbl = __atomic_load_n(&g_vblank_ticks, __ATOMIC_RELAXED);
            const uint64_t hz = __atomic_load_n(&g_tsc_hz, __ATOMIC_RELAXED);
            const uint32_t gfps = __atomic_load_n(&g_game_fps, __ATOMIC_RELAXED);
            const int mode = g_ival[IT_MODE];
            const double w_s = hz ? (double)w_ticks / (double)hz : 0.0;
            const uint64_t gr = __atomic_load_n(&g_f4c.gpu_resets, __ATOMIC_RELAXED);
            const uint64_t ef = __atomic_load_n(&g_f4c.exp_frames, __ATOMIC_RELAXED);
            const uint64_t emv = __atomic_load_n(&g_f4c.exp_moving, __ATOMIC_RELAXED);
            const uint64_t ech = __atomic_load_n(&g_f4c.exp_changed, __ATOMIC_RELAXED);
            const int em = __atomic_load_n(&g_f4_expmode, __ATOMIC_ACQUIRE);
            F4L("15 s exposure: %s | history resets raised on the GPU (the exposure kernel's, read back 8 blocks "
                "later) %llu, %llu in all | of %llu frames read back: moving after %llu, changed in %llu | the history "
                "follows the exposure (2b): %s\n",
                k_f4_expname[em >= 0 && em <= 4 ? em : 0], (unsigned long long)(gr - w_gpu_resets),
                (unsigned long long)gr, (unsigned long long)(ef - w_exp[0]), (unsigned long long)(emv - w_exp[1]),
                (unsigned long long)(ech - w_exp[2]),
                __atomic_load_n(&g_f4_hist_off, __ATOMIC_ACQUIRE) ? "OFF (TEST " F4_FLAG_HIST_OFF ")"
                : g_f4.set_hist != VK_NULL_HANDLE                  ? "on, in the frames it changed in"
                                                                   : "OFF (the kernel or its set failed)");
            w_gpu_resets = gr;
            w_exp[0] = ef, w_exp[1] = emv, w_exp[2] = ech;
            {
                /* fix 1 (FABLE-PREEXP-1217): the pre-exposure estimate */
                static uint64_t w_pre[2] = {0, 0};
                const uint64_t pn = g_f4_pre_n, pu = g_f4_pre_used;
                F4L("15 s pre-exposure (fix 1): %s | of %llu frames read back, %llu off 1 by more than 1 %%\n",
                    __atomic_load_n(&g_f4_pre_off, __ATOMIC_ACQUIRE)    ? "OFF (" F4_FLAG_PRE_OFF ")"
                    : __atomic_load_n(&g_f4_pre_measure, __ATOMIC_ACQUIRE)
                        ? (__atomic_load_n(&g_f4_pre_lock, __ATOMIC_ACQUIRE) ? "GAIN LOCK, measured only (" F4_FLAG_PRE_MEASURE ")"
                                                                              : "measured only (" F4_FLAG_PRE_MEASURE ")")
                    : __atomic_load_n(&g_f4_pre_lock, __ATOMIC_ACQUIRE) ? "GAIN LOCK applied (" F4_FLAG_PRE_LOCK ")"
                                                                        : "estimated (input against the last input), APPLIED",
                    (unsigned long long)(pn - w_pre[0]), (unsigned long long)(pu - w_pre[1]));
                w_pre[0] = pn, w_pre[1] = pu;
            }
            {
                /* i6b: the window's levels (log2; +1 = one stop brighter), then a new window */
                const uint32_t n = g_f4_expw.n;
                if (n && g_f4_expw.seen == __atomic_load_n(&g_f4_expw_req, __ATOMIC_ACQUIRE))
                    F4L("15 s exposure levels (log2, min / mean / max of %u frames): exposure %.2f / %.2f / %.2f | "
                        "geometric mean %.2f / %.2f / %.2f | arithmetic mean %.2f / %.2f / %.2f\n",
                        n, (double)g_f4_expw.mn[0], g_f4_expw.s[0] / n, (double)g_f4_expw.mx[0],
                        (double)g_f4_expw.mn[1], g_f4_expw.s[1] / n, (double)g_f4_expw.mx[1],
                        (double)g_f4_expw.mn[2], g_f4_expw.s[2] / n, (double)g_f4_expw.mx[2]);
                /* WindyFilm step 3: the game's 1 x 1 at the upscaler's inputs +0x30, beside the chain's (same window) */
                const uint32_t gn = g_f4_gx.n, gd = g_f4_gx.nd;
                if (g_f4_gx.seen == __atomic_load_n(&g_f4_expw_req, __ATOMIC_ACQUIRE) || g_f4_gx.reads == 0u)
                    F4L("15 s game exposure (inputs +0x30, 1x1 RGBA32F at %#llx, moved %llu): now %g %g %g %g | log2 "
                        "min / mean / max of %u: r %.2f / %.2f / %.2f, g %.2f / %.2f / %.2f, b %.2f / %.2f / %.2f, a "
                        "%.2f / %.2f / %.2f | of %u: log2 r - the chain's exposure %.2f / %.2f / %.2f, log2 r + the "
                        "geometric mean %.2f / %.2f / %.2f | reads %llu, not readable %llu, other descriptor %llu "
                        "(%08x %08x %08x %08x)\n",
                        (unsigned long long)g_f4_gx.base, (unsigned long long)g_f4_gx.moved, (double)g_f4_gx.last[0],
                        (double)g_f4_gx.last[1], (double)g_f4_gx.last[2], (double)g_f4_gx.last[3], gn,
                        (double)g_f4_gx.mn[0], gn ? g_f4_gx.s[0] / gn : 0.0, (double)g_f4_gx.mx[0],
                        (double)g_f4_gx.mn[1], gn ? g_f4_gx.s[1] / gn : 0.0, (double)g_f4_gx.mx[1],
                        (double)g_f4_gx.mn[2], gn ? g_f4_gx.s[2] / gn : 0.0, (double)g_f4_gx.mx[2],
                        (double)g_f4_gx.mn[3], gn ? g_f4_gx.s[3] / gn : 0.0, (double)g_f4_gx.mx[3], gd,
                        (double)g_f4_gx.dmn[0], gd ? g_f4_gx.sd[0] / gd : 0.0, (double)g_f4_gx.dmx[0],
                        (double)g_f4_gx.dmn[1], gd ? g_f4_gx.sd[1] / gd : 0.0, (double)g_f4_gx.dmx[1],
                        (unsigned long long)g_f4_gx.reads, (unsigned long long)g_f4_gx.unreadable,
                        (unsigned long long)g_f4_gx.bad_desc, g_f4_gx.d[0], g_f4_gx.d[1], g_f4_gx.d[2], g_f4_gx.d[3]);
                __atomic_add_fetch(&g_f4_expw_req, 1u, __ATOMIC_ACQ_REL);
            }
            F4L("15 s pacing: real %.2f fps (%llu applies in %.2f s; %.2f by the game's %llu flips) | mode %s | game "
                "frame rate %u (0 = free) | limiter %.2f fps (%llu vblank%s a frame%s) | output %.2f Hz\n",
                w_s > 0.0 ? (double)w_dc / w_s : 0.0, (unsigned long long)w_dc, w_s,
                w_s > 0.0 ? (double)w_df / w_s : 0.0, (unsigned long long)w_df,
                mode < 0 || mode > MODE_OTHER                     ? "?"
                : !__atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE) ? MD_IT[IT_MODE].vals[mode]
                : g_f5_x3 && mode == MODE_40_120                 ? MD_F5_MODE_NAME        /* F5: the x3 layout's first slot */
                                                                 : MD_MODE_FG_NAMES[mode], /* F4i/F4j: MOTION runs */
                gfps,
                per ? (double)hz / (double)per : 0.0, (unsigned long long)(vbl ? (per + vbl / 2u) / vbl : 0u),
                vbl && (per + vbl / 2u) / vbl == 1u ? "" : "s", g_hold2 ? ", 30 held at 120 Hz" : "",
                vbl ? (double)hz / (double)vbl : 0.0);
            /* F4j: UNLOCK FG 120HZ - the real frame interval, the generated frame's phase and how the intervals fall
             * on the vblanks (the flip hook's counts), this window */
            static uint64_t w_hist[5] = {}, w_gen = 0, w_ronly = 0;
            uint64_t dh[5];
            for (int i = 0; i < 5; i++)
            {
                const uint64_t h = __atomic_load_n(&g_f4j_hist[i], __ATOMIC_RELAXED);
                dh[i] = h - w_hist[i];
                w_hist[i] = h;
            }
            const uint64_t gen = __atomic_load_n(&g_generated, __ATOMIC_RELAXED),
                           ronly = __atomic_load_n(&g_real_only, __ATOMIC_RELAXED);
            if (__atomic_load_n(&g_f4j_adapt, __ATOMIC_ACQUIRE))
            {
                const uint64_t ema = __atomic_load_n(&g_f4j_ema, __ATOMIC_RELAXED);
                F4L("F4j: unlock + FG: real interval %.2f ms = %.2f vblanks, t %.3f | real intervals of 2/3/4/5/6+ "
                    "vblanks: %llu/%llu/%llu/%llu/%llu | generated shown %llu, real only %llu\n",
                    hz ? (double)ema * 1000.0 / (double)hz : 0.0, vbl ? (double)ema / (double)vbl : 0.0, (double)g_f4j_t,
                    (unsigned long long)dh[0], (unsigned long long)dh[1], (unsigned long long)dh[2],
                    (unsigned long long)dh[3], (unsigned long long)dh[4], (unsigned long long)(gen - w_gen),
                    (unsigned long long)(ronly - w_ronly));
            }
            w_gen = gen;
            w_ronly = ronly;
        }
    }
    return nullptr;
}
