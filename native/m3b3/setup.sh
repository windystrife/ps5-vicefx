#!/bin/bash
# setup.sh - stage the M3c build inputs under /tmp (the WSL filesystem was cleared).
#   /tmp/lsfg-src   -> the LSFG sources (copied from build-328, then marker-patched)
#   /tmp/vkloader    -> VKLoader + VMA
#   /tmp/lsfg_test.cpp, /tmp/heap.cpp, /tmp/g6-module.map
# Run from WSL before build-lsfg.sh (or let build-m3b3c.sh do it).
set -euo pipefail

NATIVE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
M3="$NATIVE/m3b3"
M2="$NATIVE/m3b2"
# the LSFG backend sources: the owner's local checkout if present, else the repo's vendored copy
# (third_party/lsfg-vk, GPL-3.0, lsfg-vk + Eden Emulator Project). Override LSFG_REF to point elsewhere.
LSFG_LOCAL="$HOME/build-328/ps5/coreorbis/orbis-shims/lsfg"
LSFG_REF=${LSFG_REF:-$([ -d "$LSFG_LOCAL" ] && echo "$LSFG_LOCAL" || echo "$NATIVE/../third_party/lsfg-vk")}

mkdir -p /tmp/lsfg-src
# 1. LSFG sources (headers + cpp) -> /tmp/lsfg-src
cp "$LSFG_REF"/*.h "$LSFG_REF"/*.cpp /tmp/lsfg-src/

# 2. inject the step markers into the four files the patch scripts own
python3 "$M3/patch_backend.py"
python3 "$M3/patch_chain.py"
python3 "$M3/patch_common.py"
python3 "$M3/patch_mipmaps.py"

# 2b. the game M3d: the frame images + output image become CPU-mapped (the module's frame loop)
python3 "$M3/patch_lsfg_host.py"
# 2b2. the output image tiled (the display layout), so the copy-out is a plain memcpy;
#      G6_OUTPUT_LINEAR=1 keeps it linear (the module then tiles it through its present image)
if [ "${G6_OUTPUT_LINEAR:-0}" != 1 ]; then
  python3 "$M3/patch_lsfg_output_tiled.py"
fi
# 2b3. zero-copy (G6_ZEROCOPY=1 only, NOT validated: its one in-game send crashed the console on
#      2026-11-28): frame + output images can live in our display buffers (the module binds them).
#      Default (0): item 15's display-paced copying build, the one that ran 15 minutes clean.
G6_ZEROCOPY=${G6_ZEROCOPY:-0}
if [ "$G6_ZEROCOPY" = 1 ]; then
  python3 "$M3/patch_lsfg_zerocopy.py"
fi
# 2b4. 40->120 (G6_MULTIGEN=1): a second output image + Record(cmd, gens); the loop picks 1 or 2 generated
#      frames per real frame from the display's measured refresh (loop_label_multi.inc)
G6_MULTIGEN=${G6_MULTIGEN:-0}
if [ "$G6_MULTIGEN" = 1 ] && [ "$G6_ZEROCOPY" = 1 ]; then
  echo "setup.sh: G6_MULTIGEN and G6_ZEROCOPY are separate loops; pick one" >&2
  exit 1
fi
if [ "$G6_MULTIGEN" = 1 ]; then
  python3 "$M3/patch_lsfg_multigen.py"
fi
# 2b5. G6_RING3=1 (with G6_MULTIGEN=1): three LSFG input frames + the three-thread loop (loop_label_multi_3thread.inc).
#      NOT the default: with ps5vk's single in-flight submission it was worse (87% real-only, HANDOFF item 41) - it
#      only pays once two chains can be in flight (or the chain runs inside the game's own DCB).
G6_RING3=${G6_RING3:-0}
# 2b6. G6_INLINE=1 (with G6_MULTIGEN=1): the chain runs INSIDE THE GAME'S DCB (loop_label_inline.inc, the driver's
#      ps5vk_ps5_build_inline, HANDOFF item 42); it needs the 3-frame ring too.
G6_INLINE=${G6_INLINE:-0}
if [ "$G6_MULTIGEN" = 1 ] && { [ "$G6_RING3" = 1 ] || [ "$G6_INLINE" = 1 ]; }; then
  python3 "$M3/patch_lsfg_ring3.py"
fi
# 2b7. G6_MVVIEW=1 (with G6_INLINE=1): the motion-vector view (mvview.inc, HANDOFF item 45) - hooks the game's upscaler
#      apply for its texture descriptors and, on /data/viceFx/ps5-mv-capture, saves its motion/depth/luma read through them.
#      Needs the driver with ps5vk_ps5_set_raw_view (patch_driver_ps5rawview.py).
G6_MVVIEW=${G6_MVVIEW:-0}
# 2b8. G6_MVFG=1: motion-vector frame generation (mvfg.inc, mvfg.comp -> mvfg_spv.h, HANDOFF item 51); it uses
#      mvview's upscaler hook and raw views, so it turns G6_MVVIEW on; the backend gets Advance/FrameView/OutputView.
G6_MVFG=${G6_MVFG:-0}
if [ "$G6_MVFG" = 1 ]; then
  G6_MVVIEW=1
fi
if [ "$G6_MVVIEW" = 1 ] && { [ "$G6_MULTIGEN" != 1 ] || [ "$G6_INLINE" != 1 ]; }; then
  echo "setup.sh: G6_MVVIEW / G6_MVFG need G6_MULTIGEN=1 G6_INLINE=1" >&2
  exit 1
fi
if [ "$G6_MVFG" = 1 ]; then
  python3 "$M3/patch_lsfg_mvfg.py"
fi
# 2c. A/B (G6_FRAMES_DEVICE_LOCAL=1): the frame images go back to device-local, as PS5SX2 has them
if [ "${G6_FRAMES_DEVICE_LOCAL:-0}" = 1 ]; then
  python3 "$M3/patch_lsfg_frames_devlocal.py"
fi
# 2c2. G6_FSR4_FG=1 (F4i, only with G6_FSR4_F4=1): MOTION frame generation beside FSR4 - the LSFG backend as a plain
#      image store (the frame ring + two output images, no shaders, no chain), every allocation from one exact pool
#      (patch_lsfg_store.py; fsr4/fsr4_f4.inc f4fg_build)
G6_FSR4_FG=${G6_FSR4_FG:-0}
if [ "$G6_FSR4_FG" = 1 ]; then
  if [ "${G6_FSR4_F4:-0}" != 1 ] || [ "$G6_MVFG" != 1 ]; then
    echo "setup.sh: G6_FSR4_FG=1 is F4i: it needs G6_FSR4_F4=1 (with G6_MVFG=1)" >&2
    exit 1
  fi
  python3 "$M3/patch_lsfg_store.py"
fi
# 2c3. G6_FSR4_LSFG=1 (F4t, with G6_FSR4_F4=1 G6_FSR4_FG=1; the owner's console only, never a release): LSFG 3.1's chain
#      beside FSR4 on the diet store, its frames borrowed, its memory placed in the blocks held (patch_lsfg_diet.py;
#      fsr4/fsr4_f4t.inc). Never with G6_LSFG_QUALITY=1 (its passes are the performance set's).
G6_FSR4_LSFG=${G6_FSR4_LSFG:-0}
if [ "$G6_FSR4_LSFG" = 1 ]; then
  if [ "$G6_FSR4_FG" != 1 ] || [ "${G6_FSR4_F4:-0}" != 1 ]; then
    echo "setup.sh: G6_FSR4_LSFG=1 is F4t: it needs G6_FSR4_F4=1 and G6_FSR4_FG=1" >&2
    exit 1
  fi
  if [ "${G6_LSFG_QUALITY:-0}" = 1 ]; then
    echo "setup.sh: G6_FSR4_LSFG=1 runs the performance set: not with G6_LSFG_QUALITY=1" >&2
    exit 1
  fi
  python3 "$M3/patch_lsfg_diet.py"
fi
# 2d. G6_LSFG_QUALITY=1: LSFG 3.1's quality shader set (four channels through alpha..delta, less ghosting, more GPU)
#     in place of the performance set; lsfg_quality/ holds the replaced passes. Must run after every other LSFG patch.
G6_LSFG_QUALITY=${G6_LSFG_QUALITY:-0}
if [ "$G6_LSFG_QUALITY" = 1 ]; then
  python3 "$M3/patch_lsfg_quality.py"
fi

# 3. VKLoader + VMA
rm -rf /tmp/vkloader
cp -r "$M3/vkloader" /tmp/vkloader

# 4. the module bring-up + allocator override + emutls replacement + version script
cp "$M3/lsfg_test.cpp" /tmp/lsfg_test.cpp
cp "$M3/heap.cpp" /tmp/heap.cpp
cp "$M3/heap_pool.h" /tmp/heap_pool.h                 # issue #12: a Pro's pool slice for the heap (lsfg_test.cpp)
cp "$M3/emutls_simple.cpp" /tmp/emutls_simple.cpp
cp "$M3/dispatch_spv.h" /tmp/dispatch_spv.h
cp "$M3/dispatch_img_spv.h" /tmp/dispatch_img_spv.h   # probes/c0-images (gen_img_spv_h.py)
cp "$M3/golden_c0.h" /tmp/golden_c0.h                 # the golden c0 stage (gen_golden_h.py)
cp "$M3/replica_spv.h" /tmp/replica_spv.h             # the mipmaps mini-replica (replica/gen_replica_spv_h.py)
echo "#define G6_ZEROCOPY $G6_ZEROCOPY" > /tmp/g6_build_config.h
# G6_BRINGUP_ONLY=1: module loads + brings up LSFG (76 pipelines) + marker, then returns WITHOUT arming
# the frame loop - the 13.00 foundation test (run under m2inj-add0, which keeps the picture).
echo "#define G6_BRINGUP_ONLY ${G6_BRINGUP_ONLY:-0}" >> /tmp/g6_build_config.h
echo "#define G6_MULTIGEN $G6_MULTIGEN" >> /tmp/g6_build_config.h
echo "#define G6_LSFG_QUALITY $G6_LSFG_QUALITY" >> /tmp/g6_build_config.h
echo "#define G6_MVVIEW $G6_MVVIEW" >> /tmp/g6_build_config.h
echo "#define G6_MVFG $G6_MVFG" >> /tmp/g6_build_config.h
G6_FSR3=${G6_FSR3:-$G6_MVFG}
if [ "$G6_FSR3" = 1 ] && [ "$G6_MVFG" != 1 ]; then
  echo "setup.sh: G6_FSR3 needs G6_MVFG=1" >&2
  exit 1
fi
echo "#define G6_FSR3 $G6_FSR3" >> /tmp/g6_build_config.h
# G6_PROF=1 (dev builds only, off by default): /data/viceFx/ps5-fg-prof-<name> leaves parts of the block out, to measure them
echo "#define G6_PROF ${G6_PROF:-0}" >> /tmp/g6_build_config.h
# FSR4 fork, F1 (fsr4/fsr4_f1.inc): G6_FSR4_F1=1 builds the FP16 + student-chain test in place of frame generation;
# its data header (fsr4/fsr4_f1_data.h, gitignored) comes from fsr4/gen_f1_h.py (toolchain/fsr4/build-f1-wsl.sh)
echo "#define G6_FSR4_F1 ${G6_FSR4_F1:-0}" >> /tmp/g6_build_config.h
# F2/F3 (fsr4/fsr4_f2.inc, with G6_FSR4_F1=1): the chain on the game's own frames + the TAA log
echo "#define G6_FSR4_F2 ${G6_FSR4_F2:-0}" >> /tmp/g6_build_config.h
# F4 (fsr4/fsr4_f4.inc, the FULL module, never with G6_FSR4_F1): the student chain over the game's TAA output, picked in
# the menu; its data header (fsr4/fsr4_f4_data.h, gitignored) comes from fsr4/gen_f4_h.py
echo "#define G6_FSR4_F4 ${G6_FSR4_F4:-0}" >> /tmp/g6_build_config.h
echo "#define G6_FSR4_FG $G6_FSR4_FG" >> /tmp/g6_build_config.h  # F4i: MOTION x2 beside FSR4 (above)
echo "#define G6_FSR4_LSFG $G6_FSR4_LSFG" >> /tmp/g6_build_config.h  # F4t: LSFG beside FSR4 (above)
if [ "${G6_FSR4_F4:-0}" = 1 ]; then
  if [ "${G6_FSR4_F1:-0}" = 1 ] || [ "$G6_MVVIEW" != 1 ] || [ "$G6_MVFG" != 1 ]; then
    echo "setup.sh: G6_FSR4_F4=1 is the full module (G6_MVFG=1, the inline loop), without G6_FSR4_F1" >&2
    exit 1
  fi
  if [ ! -f "$M3/fsr4/fsr4_f4_data.h" ]; then
    echo "setup.sh: G6_FSR4_F4=1 needs $M3/fsr4/fsr4_f4_data.h (python3 -I fsr4/gen_f4_h.py)" >&2
    exit 1
  fi
  cp "$M3/fsr4/fsr4_f4.inc" /tmp/fsr4_f4.inc
  cp "$M3/fsr4/fsr4_f4k.inc" /tmp/fsr4_f4k.inc  # F4k: the comparison capture, included after fsr4_f4.inc
  cp "$M3/fsr4/fsr4_f4s.inc" /tmp/fsr4_f4s.inc  # F4s: FSR3 beside FSR4 (dry) + the FG block's timestamps, after fsr4_f4k.inc
  cp "$M3/fsr4/fsr4_f4_pm4.h" /tmp/fsr4_f4_pm4.h  # F4h: the PM4 walk of the game's upscaler words (host-tested)
  cp "$M3/fsr4/fsr4_rstat.inc" /tmp/fsr4_rstat.inc  # the OnionHEN overlay's DRAWS / GPU TIME, after fsr4_f4s.inc
  cp "$M3/fsr4/fsr4_f4v.inc" /tmp/fsr4_f4v.inc  # F4v: the remote screenshot (the display buffer just flipped), after fsr4_rstat.inc
  cp "$M3/fsr4/f4v_pick.h" /tmp/f4v_pick.h  # ... take_buffer's skip of the pinned buffer (host-tested)
  cp "$M3/fsr4/f5_pick.h" /tmp/f5_pick.h  # F5: Frame gen's memory tier beside FSR4, the generated frames a block carries (host-tested)
  cp "$M3/fsr4/f4o_pick.h" /tmp/f4o_pick.h  # F4o: one generator at a time - free the one the row left, then build (host-tested)
  cp "$M3/gfxset.inc" /tmp/gfxset.inc  # F4z: the game's graphics settings (the payload's probe) + A/B records, after fsr4_f4v.inc
  cp "$M3/gfxset_rows.h" /tmp/gfxset_rows.h  # ... its 108 rows (native/tools/gen_gfxset.py)
  cp "$M3/fsr4/rstat_pm4.h" /tmp/rstat_pm4.h  # ... the frame's chain walk (host-tested)
  cp "$M3/fsr4/rstat_gpu.h" /tmp/rstat_gpu.h  # ... GPU TIME from the timestamps, the status keys (host-tested)
  cp "$M3/fsr4/fsr4_f4_data.h" /tmp/fsr4_f4_data.h
  cp "$M3/qssr.inc" /tmp/qssr.inc  # QSSR in place of the game's TAA (included by mvview.inc)
  cp "$M3/qssr.h" /tmp/qssr.h  # ... its part without the console (tests/qssr_test.cpp)
  if [ "$G6_FSR4_LSFG" = 1 ]; then
    cp "$M3/fsr4/fsr4_f4t.inc" /tmp/fsr4_f4t.inc  # F4t: LSFG beside FSR4, after fsr4_f4s.inc
    cp "$M3/fsr4/f4t_pick.h" /tmp/f4t_pick.h  # ... its rules (host-tested)
  fi
fi
cp "$M3/fsr4/fsr4_wavefix.inc" /tmp/fsr4_wavefix.inc  # the PS5 compute wave-ID fix (every build)
if [ "${G6_FSR4_F1:-0}" = 1 ]; then
  if [ ! -f "$M3/fsr4/fsr4_f1_data.h" ]; then
    echo "setup.sh: G6_FSR4_F1=1 needs $M3/fsr4/fsr4_f1_data.h (python3 -I fsr4/gen_f1_h.py)" >&2
    exit 1
  fi
  cp "$M3/fsr4/fsr4_f1.inc" /tmp/fsr4_f1.inc
  cp "$M3/fsr4/fsr4_f1b.inc" /tmp/fsr4_f1b.inc  # F1b: per-kernel checks, included by fsr4_f1.inc
  cp "$M3/fsr4/fsr4_f1_data.h" /tmp/fsr4_f1_data.h
  cp "$M3/fsr4/fsr4_f2.inc" /tmp/fsr4_f2.inc  # F2/F3, included by fsr4_f1.inc
fi
cp "$M3/mvfg.inc" /tmp/mvfg.inc           # motion-vector frame generation (included only with G6_MVFG=1)
if [ "$G6_FSR3" = 1 ]; then
  # F4s (G6_FSR4_FG=1): the passes for a 960x540 vector field, fsr3_spv_f4s.h (gen_fsr3_spv_h.sh with FSR3_MW=960
  # FSR3_MH=540 FSR3_SRW=1920 FSR3_SRH=1080 FSR3_OUT=fsr3_spv_f4s.h), go in as fsr3_spv.h - as mvfg_spv_f4i.h below
  fsr3_hdr=fsr3_spv.h
  if [ "$G6_FSR4_FG" = 1 ]; then
    fsr3_hdr=fsr3_spv_f4s.h
  fi
  fsr3_want=$(python3 -c 'import hashlib,sys; h=hashlib.sha256(); [h.update(open(p,"rb").read().replace(b"\r",b"")) for p in sys.argv[1:]]; print(h.hexdigest()[:16])' \
    "$M3/fsr3/of_luma.comp" "$M3/fsr3/of_downsample.comp" "$M3/fsr3/of_scd.comp" "$M3/fsr3/of_scd_finalize.comp" \
    "$M3/fsr3/of_search.comp" "$M3/fsr3/of_filter.comp" "$M3/fsr3/of_scale.comp" "$M3/fsr3/of_warp.comp" \
    "$M3/fsr3/fi_of_clear.comp" "$M3/fsr3/fi_of_scatter.comp" "$M3/fsr3/fi_of_resolve.comp" \
    "$M3/fsr3/fi_mv_prep.comp" "$M3/fsr3/fi_mv_scatter_keys.comp" "$M3/fsr3/fi_mv_scatter_write.comp" \
    "$M3/fsr3/fi_mv_down4.comp" "$M3/fsr3/fi_resolve.comp")
  fsr3_have=$(sed -n 's/^#define FSR3_SRC_HASH "\([0-9a-f]*\)".*/\1/p' "$M3/$fsr3_hdr")
  if [ "$fsr3_have" != "$fsr3_want" ]; then
    echo "FAIL: $fsr3_hdr is stale (built from ${fsr3_have:-unknown}, the tree has $fsr3_want): run native/m3b3/fsr3/gen_fsr3_spv_h.sh" >&2
    exit 1
  fi
  cp "$M3/fsr3.inc" /tmp/fsr3.inc
  cp "$M3/$fsr3_hdr" /tmp/fsr3_spv.h
fi
cp "$M3/menu.inc" /tmp/menu.inc           # the in-game menu (included by the inline loop)
cp "$M3/menu_draw.h" /tmp/menu_draw.h     # its look + compositing (no console code; menu_preview.py runs it on a PC)
cp "$M3/menu_font.h" /tmp/menu_font.h     # its text (gen_menu_font.py from DejaVu Sans)
cp "$M3/menu_lang.h" /tmp/menu_lang.h     # the Language row: a language pack's words and glyphs (menu_draw.h; host-tested)
cp "$M3/menu_key.h" /tmp/menu_key.h       # the Menu button row: the shortcut's values and pad logic (menu_draw.h; host-tested)
cp "$M3/menu_tr.h" /tmp/menu_tr.h         # the Trainer page's rows (menu_draw.h)
cp "$M3/menu_tr.inc" /tmp/menu_tr.inc     # its pad and values (menu.inc)
cp "$M3/trainer.inc" /tmp/trainer.inc     # the Trainer: clock words, script tick, natives (menu.inc)
cp "$M3/menu_lk.h" /tmp/menu_lk.h         # the LOOK & WORLD page's rows (menu_draw.h; ViceTuner port)
cp "$M3/wf_menu.h" /tmp/wf_menu.h         # the WINDYFILM page's rows (menu_draw.h; host-tested)
cp "$M3/wf_words.h" /tmp/wf_words.h       # ... their value names in the PC's words (wf_menu.h, stab.inc; PCTAB P2)
cp "$M3/cg_pick.h" /tmp/cg_pick.h         # ... car gloss's Car preset row, its pure part (wf_menu.h, cargloss.h; FABLE-CARPRESET)
cp "$M3/fsr4/wf_film.h" /tmp/wf_film.h    # ... and WindyFilm's table / word / films.json pieces (also fsr4_f4.inc)
cp "$M3/fsr4/wf_grain.h" /tmp/wf_grain.h  # ... and WindyFilm's grain (step 5a: its template and word; fsr4_f4.inc)
cp "$M3/fsr4/wf_hal.h" /tmp/wf_hal.h      # ... and its halation / bloom plan (step 5b; fsr4_f4.inc)
cp "$M3/fsr4/wf_k.h" /tmp/wf_k.h          # ... and its k: fixed / auto / auto with the night cap (Fable 12-16; wf_film.h, wf_hal.h)
cp "$M3/fsr4/wf_a.h" /tmp/wf_a.h          # ... and k = A x r x 0.6, A found at run time (PROMPT-4; fsr4_f4.inc)
cp "$M3/fsr4/wl_glass.h" /tmp/wl_glass.h  # lens Step A: the measured lens's table, no data (the PC's glass.rs; fsr4_f4.inc)
cp "$M3/fsr4/wl_lens.h" /tmp/wl_lens.h    # ... its rows' files, one-lens read, the last pass's word (tests/run_wl_lens_test.sh)
cp "$M3/fsr4/wd_dof.h" /tmp/wd_dof.h      # Step B: the block's dispatch order, the depth of field (tests/run_wd_dof_test.sh)
cp "$M3/fsr4/wd_cine.h" /tmp/wd_cine.h    # #21: Depth of field CINEMATICS ONLY's test (fsr4_f4.inc; tests/run_wd_cine_test.sh)
cp "$M3/fsr4/wx_fx.h" /tmp/wx_fx.h        # LENSFX: the vignettes, aberration, barrel, radial blur (tests/run_wx_fx_test.sh)
cp "$M3/fsr4/wl_view.h" /tmp/wl_view.h    # #17: the lens's own view, its percent of the game's (tests/run_wl_view_test.sh)
cp "$M3/fsr4/wd_fov.h" /tmp/wd_fov.h      # G6: the live field of view, DOF and natural vignetting (run_wd_fov_test.sh)
cp "$M3/fsr4/ftaa_pick.h" /tmp/ftaa_pick.h # FILM-TAA: the worker's decisions for the film over the game's TAA (tests/run_ftaa_test.sh)
cp "$M3/fsr4/f4_chunkw.h" /tmp/f4_chunkw.h # fx-crash 3: the flicker dump in chunks (tests/run_f4_chunkw_test.sh)
# Step B (B7): THE CHARACTER's source - PRIVATE game offsets (fsr4/wl_subject.h): never in a tester build, never public.
# Without it fsr4_f4.inc's __has_include leaves THE CHARACTER as AUTO
rm -f /tmp/wl_subject.h
if [ -f "$M3/fsr4/wl_subject.h" ] && [ "${TESTER:-0}" != 1 ]; then cp "$M3/fsr4/wl_subject.h" /tmp/wl_subject.h; fi
# #37: the lens picture card (wlp.h, wlp_menu.h): its pack of the owner's photos is PRIVATE, so never in a tester build.
# Without wlp_menu.h, wf_menu.h's __has_include leaves WF_CAP_LENSPIC out and menu.inc builds no card (nor its memory)
rm -f /tmp/wlp.h /tmp/wlp_menu.h /tmp/stab_card.h
if [ "${TESTER:-0}" != 1 ]; then
  cp "$M3/wlp.h" /tmp/wlp.h             # the pack's reader, BC1, the card's compose (tests/run_wlp_test.sh)
  cp "$M3/wlp_menu.h" /tmp/wlp_menu.h   # its rows, rest, file and drawing (menu.inc; tests/menu_test.cpp)
  cp "$M3/stab_card.h" /tmp/stab_card.h # L3: the card over the game's Settings tab (stab.inc; tests/stab_test.cpp)
fi
cp "$M3/menu_lk.inc" /tmp/menu_lk.inc     # its pad, values and worker half (menu.inc)
cp "$M3/lookfx.inc" /tmp/lookfx.inc       # the look tick: thunk, lk_apply, the table (menu.inc)
cp "$M3/tclight.inc" /tmp/tclight.inc     # the lighting switch, step 1 read only (menu.inc; lighting handoff 12-16 part B)
cp "$M3/tc_switch.h" /tmp/tc_switch.h     # ... its pure pieces and the store's layout (tests/tc_switch_test.cpp)
# ... its table: PRIVATE game data, only with TC_TABLE=<.tctg>, written to /tmp only; never in a build for other people
if [ -n "${TC_TABLE:-}" ] && [ "${TESTER:-0}" = 1 ]; then
  echo "setup.sh: TC_TABLE (a lighting mod's private table) is never in a tester build (TESTER=1)" >&2
  exit 1
fi
python3 -I "$M3/gen_tc_table_h.py" "${TC_TABLE:-}" /tmp/tc_table_data.h
cp "$M3/vt_look.h" /tmp/vt_look.h         # ViceTuner's looks and table builder (menu_lk.h)
# the game builds known (GB: an address of 01.002.001 -> the running build's). game_build_0103.h: PRIVATE game offsets,
# without it game_build.h knows 01.002.001 only (a public tree)
cp "$NATIVE/one/game_build.h" /tmp/game_build.h
rm -f /tmp/game_build_0103.h
if [ -f "$NATIVE/one/game_build_0103.h" ]; then cp "$NATIVE/one/game_build_0103.h" /tmp/game_build_0103.h; fi
# the timecycle data's shape and variable numbers in the running build; game_tc_0103.h: PRIVATE, as game_build_0103.h
cp "$NATIVE/one/tc_layout.h" /tmp/tc_layout.h
rm -f /tmp/game_tc_0103.h
if [ -f "$NATIVE/one/game_tc_0103.h" ]; then cp "$NATIVE/one/game_tc_0103.h" /tmp/game_tc_0103.h; fi
cp "$NATIVE/one/look_rows.h" /tmp/look_rows.h # the look tick's site and handshake, shared with the payload
cp "$NATIVE/one/trainer_rows.h" /tmp/trainer_rows.h   # the Trainer's addresses and ids, shared with the payload
cp "$NATIVE/one/trainer_holds.h" /tmp/trainer_holds.h # round 2: the holds planner (menu_tr.h, trainer.inc; host-tested)
cp "$M3/stab.h" /tmp/stab.h               # the settings tab's rows, labels, values, sync rule (host-tested)
cp "$M3/lk_words.h" /tmp/lk_words.h       # ... its ViceTuner page's grids and words (stab.h; VPVT 5, host-tested)
cp "$M3/stab.inc" /tmp/stab.inc           # ... its entries, glue and poll (after menu.inc)
cp "$NATIVE/one/stab_rows.h" /tmp/stab_rows.h # ... its sites and handshake, shared with the payload
# F4z2: the Series S rows and the own-choices file, shared with the payload (native/one): flat beside menu_draw.h and
# gfxset.inc, which take "../one/..." in the tree and the flat name here (__has_include)
cp "$NATIVE/one/seriess_build.h" /tmp/seriess_build.h
cp "$NATIVE/one/seriess_rows.h" /tmp/seriess_rows.h   # native/tools/gen_seriess.py
cp "$NATIVE/one/gamegfx_file.h" /tmp/gamegfx_file.h
cp "$NATIVE/one/ssk_build.h" /tmp/ssk_build.h   # F4z3: the Series X key test's word (gfxset.inc reads KEYHIT)
cp "$NATIVE/one/fan_switch.h" /tmp/fan_switch.h   # F5f: the Fan row's values and switches (menu_draw.h; shared with sensors.inc)
# the VI-Patch page (menu_draw.h md_vp_*): VI-Patch's entries table and the code room check, shared with the payload
# (native/one/user_patches.inc); vp_room.h takes cave_layout.h beside it
cp "$NATIVE/one/vipatch_rows.h" /tmp/vipatch_rows.h
cp "$NATIVE/one/vp_room.h" /tmp/vp_room.h
cp "$NATIVE/one/cave_layout.h" /tmp/cave_layout.h
# mvfg_spv.h must be compiled from the mvfg.comp in the tree (2b0249f changed the shader without regenerating it, so
# its builds kept running the older resolve): refuse a stale header instead of building with it
mvfg_want=$(tr -d '\r' < "$M3/mvfg.comp" | (sha256sum 2>/dev/null || shasum -a 256) | cut -c1-16)
# F4i (G6_FSR4_FG=1): the passes at a 1920x1080 ring, mvfg_spv_f4i.h (gen_mvfg_spv_h.sh with MVFG_RW=1920 MVFG_RH=1080
# MVFG_OUT=mvfg_spv_f4i.h), go in as mvfg_spv.h
mvfg_hdr=mvfg_spv.h
if [ "$G6_FSR4_FG" = 1 ]; then
  mvfg_hdr=mvfg_spv_f4i.h
fi
mvfg_have=$(sed -n 's/^#define MVFG_SRC_HASH "\([0-9a-f]*\)".*/\1/p' "$M3/$mvfg_hdr")
if [ "$mvfg_have" != "$mvfg_want" ]; then
  echo "FAIL: $mvfg_hdr is stale (built from mvfg.comp ${mvfg_have:-unknown}, the tree has $mvfg_want): run native/m3b3/gen_mvfg_spv_h.sh" >&2
  exit 1
fi
# the same guard for mvview_spv.h (both of its sources, in this order, no separator), so editing mvview.comp
# or mvcalib.comp without regenerating cannot silently ship the old shader
mvview_want=$({ tr -d '\r' < "$M3/mvview.comp"; tr -d '\r' < "$M3/mvcalib.comp"; } | (sha256sum 2>/dev/null || shasum -a 256) | cut -c1-16)
mvview_have=$(sed -n 's/^#define MVVIEW_SRC_HASH "\([0-9a-f]*\)".*/\1/p' "$M3/mvview_spv.h")
if [ "$mvview_have" != "$mvview_want" ]; then
  echo "FAIL: mvview_spv.h is stale (built from mvview.comp + mvcalib.comp ${mvview_have:-unknown}, the tree has $mvview_want): run native/m3b3/gen_mvview_spv_h.sh" >&2
  exit 1
fi
cp "$M3/lsfg_hdr.inc" /tmp/lsfg_hdr.inc   # LSFG with 10-bit display buffers (opt-in, included with mvfg.inc)
if [ "$G6_MVFG" = 1 ]; then
  post_want=$(tr -d '\r' < "$M3/post_rcas.comp" | (sha256sum 2>/dev/null || shasum -a 256) | cut -c1-16)
  post_have=$(sed -n 's/^#define POST_SRC_HASH "\([0-9a-f]*\)".*/\1/p' "$M3/post_spv.h")
  if [ "$post_have" != "$post_want" ]; then
    echo "FAIL: post_spv.h is stale (built from post_rcas.comp ${post_have:-unknown}, the tree has $post_want): run native/m3b3/gen_post_spv_h.sh" >&2
    exit 1
  fi
  cp "$M3/post_rcas.inc" /tmp/post_rcas.inc
  cp "$M3/post_spv.h" /tmp/post_spv.h
fi
cp "$M3/padhook.inc" /tmp/padhook.inc     # remote camera control for unattended testing (final-1160)
cp "$M3/antilag.inc" /tmp/antilag.inc     # Anti-Lag 2 / Reflex-style pre-input pacer (/data/viceFx/ps5-fg-antilag)
cp "$M3/native_pace.h" /tmp/native_pace.h # I6: native pacing's pure pieces (the inline loop; tests/native_pace_test.cpp)
cp "$M3/fg_down.h" /tmp/fg_down.h         # option C: MOTION's size gate + pass 0's downsample math (tests/fg_down_test.cpp)
cp "$M3/$mvfg_hdr" /tmp/mvfg_spv.h       # its passes (gen_mvfg_spv_h.sh from mvfg.comp; F4i: the 1920x1080 ring's)
# F6g: the copy into P in its own pipeline (fg_copy.comp -> fg_copy_spv.h, mvfg.inc f4q_copy_build): refused stale, as
# the other headers
fgc_want=$(tr -d '\r' < "$M3/fg_copy.comp" | (sha256sum 2>/dev/null || shasum -a 256) | cut -c1-16)
fgc_have=$(sed -n 's/^#define FG_COPY_SRC_HASH "\([0-9a-f]*\)".*/\1/p' "$M3/fg_copy_spv.h")
if [ "$fgc_have" != "$fgc_want" ]; then
  echo "FAIL: fg_copy_spv.h is stale (built from fg_copy.comp ${fgc_have:-unknown}, the tree has $fgc_want): run native/m3b3/gen_fg_copy_spv_h.sh" >&2
  exit 1
fi
cp "$M3/fg_copy_spv.h" /tmp/fg_copy_spv.h
cp "$M3/mvview.inc" /tmp/mvview.inc       # the motion-vector view (included only with G6_MVVIEW=1)
cp "$M3/upscale_live.inc" /tmp/upscale_live.inc # the live render resolution (included by mvview.inc)
cp "$M3/volres.h" /tmp/volres.h           # ... issue #16's rule: Unclamped below a 1440p render (tests/volres_test.cpp)
cp "$M3/lod_bias.inc" /tmp/lod_bias.inc # the texture LOD bias (included by mvview.inc)
cp "$M3/skip_hist.inc" /tmp/skip_hist.inc # SKIP: the game's TAA history (included by mvview.inc with G6_FSR4_F4=1)
cp "$M3/skip_hist.h" /tmp/skip_hist.h     # ... its pure part (tests/skip_hist_test.cpp)
cp "$M3/dcbprobe.inc" /tmp/dcbprobe.inc   # one-shot frame command-buffer dump (/data/viceFx/ps5-fg-dcbdump; inline loop)
cp "$M3/thunt.inc" /tmp/thunt.inc         # probe 12: the game's memory searched for descriptor words (dcbprobe.inc)
cp "$M3/cgprobe.inc" /tmp/cgprobe.inc     # probe cgp1: the glossy-car probe, log only (/data/viceFx/ps5-fg-cgprobe; dcbprobe.inc)
cp "$M3/cgp_scan.h" /tmp/cgp_scan.h       # ... its pure scan (tests/cgp_scan_test.cpp)
cp "$M3/cargloss.inc" /tmp/cargloss.inc   # glossy cars, route C (R3 + Up, /data/viceFx/ps5-fg-cargloss-*; loop_label_inline.inc)
cp "$M3/cargloss.h" /tmp/cargloss.h       # ... its pure part (tests/cargloss_test.cpp)
cp "$M3/cargloss_tab.h" /tmp/cargloss_tab.h # ... the 234 vehicle programs (generated, private)
cp "$M3/mvcalib.inc" /tmp/mvcalib.inc     # its phase-1 calibration capture (included by mvview.inc)
cp "$M3/uimocap.inc" /tmp/uimocap.inc     # the UI-motion capture (included by mvcalib.inc)
cp "$M3/mvview_spv.h" /tmp/mvview_spv.h   # its shader (gen_mvview_spv_h.sh from mvview.comp)
rm -f /tmp/do_frame_zc.inc
if [ "$G6_ZEROCOPY" = 1 ]; then
  cp "$M3/loop_label.inc" /tmp/loop_label.inc         # the label + present-thread frame loop, zero-copy
  cp "$M3/do_frame_zc.inc" /tmp/do_frame_zc.inc       # its frame step (zero-copy + the copying fallback)
elif [ "$G6_MULTIGEN" = 1 ] && [ "$G6_INLINE" = 1 ]; then
  cp "$M3/loop_label_inline.inc" /tmp/loop_label.inc   # the chain inline in the game's DCB (item 42)
elif [ "$G6_MULTIGEN" = 1 ] && [ "$G6_RING3" = 1 ]; then
  cp "$M3/loop_label_multi_3thread.inc" /tmp/loop_label.inc   # experimental: worker + submit + present threads
elif [ "$G6_MULTIGEN" = 1 ]; then
  cp "$M3/loop_label_multi.inc" /tmp/loop_label.inc   # 40->120: 1 or 2 generated per real, pipelined
else
  cp "$M3/loop_label_paced.inc" /tmp/loop_label.inc   # item 15: the display-paced copying loop
fi
cp "$M3/module.map" /tmp/g6-module.map

# 5. the shared struct, so lsfg_test.cpp can read the allocator function pointers
cp "$M2/alloc_shared.h" /tmp/lsfg-src/alloc_shared.h
# 5b. the m2r reghook's struct (our registered buffers, the game's buffers): the real header, never a copy
cp "$NATIVE/one/vfx_move.inc" /tmp/vfx_move.inc   # datadir: the late sweep of old-place switches (loop_label_inline.inc)
cp "$NATIVE/m2r/reg_shared.h" /tmp/reg_shared.h

echo "setup.sh: staged LSFG src + vkloader + module files under /tmp (G6_ZEROCOPY=$G6_ZEROCOPY)"
