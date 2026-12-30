/* skip_hist.inc - skip_hist.h's hooks, included by mvview.inc. The upscaler's slots 6 and 16 are taken once, on the render
 * thread, at the first upscaled frame after a skipped one, so a session without SKIP never touches them.
 * Only 01.003.001: the addresses below are that build's own (they do not go through GB()), and each slot must hold the
 * function named here. On another build nothing is hooked and SKIP is as it was. */
#include "skip_hist.h"

#define SH_0103_VIEW 0x61f9080u     /* slot 6 */
#define SH_0103_COPY 0x61fbe40u     /* slot 16 */
#define SH_0103_VIEW_RET 0x36f8415u /* behind the frame code's slot-6 call */
#define SH_0103_PAUSE 0xaf05060u    /* qword: the pause object */

static struct sh_state g_sh;
static bool g_sh_tried = false;
static uint64_t g_sh_view_orig = 0;

static void sh_copy_hook(uint64_t up)
{
    sh_paused(&g_sh, up, taa_skipped_frames());
    g_sh.copy(up);
}

__attribute__((noinline)) static uint64_t sh_view_hook(uint64_t up)
{
    /* the return address lies right above the saved frame pointer */
    const uint64_t at = (uint64_t)(uintptr_t)__builtin_frame_address(0) + 8u;
    const uint64_t v = sh_view(&g_sh, up, at, taa_skipped_frames());
    return v ? v : ((uint64_t(*)(uint64_t))(uintptr_t)g_sh_view_orig)(up);
}

static void sh_install(uint64_t up)
{
    g_sh_tried = true;
    if (g_gb != GB_0103)
        return;
    const uint64_t vt = MV_VT_FALLBACK;
    const uint64_t s6 = vt + SH_SLOT_VIEW * 8ull, s16 = vt + SH_SLOT_COPY * 8ull;
    const uint64_t page = s6 & ~0x3fffull;
    if (sh_u64(s6) != GAME_BASE + SH_0103_VIEW || sh_u64(s16) != GAME_BASE + SH_0103_COPY ||
        page != (s16 & ~0x3fffull) || mprotect((void *)(uintptr_t)page, 0x4000, 0x3 /* PROT_READ|PROT_WRITE */) != 0)
        return;
    g_sh_view_orig = sh_u64(s6);
    g_sh.copy = (sh_copy_t)(uintptr_t)sh_u64(s16);
    g_sh.pause_ptr = GAME_BASE + SH_0103_PAUSE;
    g_sh.view_ret = GAME_BASE + SH_0103_VIEW_RET;
    g_sh.up = up;
    __atomic_store_n((uint64_t *)(uintptr_t)s6, (uint64_t)(uintptr_t)&sh_view_hook, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(uintptr_t)s16, (uint64_t)(uintptr_t)&sh_copy_hook, __ATOMIC_RELEASE);
    mprotect((void *)(uintptr_t)page, 0x4000, 0x1 /* PROT_READ: RELRO back */);
}

static void sh_apply_before(uint64_t up, uint64_t in)
{
    const uint64_t skips = taa_skipped_frames();
    if (skips && !g_sh_tried && up == MV_OBJ_FALLBACK)
        sh_install(up);
    if (mv_plausible(in))
        sh_before(&g_sh, up, in, skips);
    else
        g_sh.last = skips;
}
static void sh_apply_after(uint64_t up) { sh_after(&g_sh, up, taa_skipped_frames()); }
