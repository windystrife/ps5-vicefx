/* qssr.inc - QSSR in the game's frame (qssr.h has the how and why), included by mvview.inc. Picked in the menu's Upscaler row
 * (/data/viceFx/ps5-fg-upscaler-qssr, with GAME TAA's own switch): GAME TAA's machinery, render and output rows run as for
 * GAME TAA, FSR4 and the film over the TAA rest.
 *
 * The player puts libScePsmlMfsr2b.prx into /data/viceFx/qssr; the game's own system loader loads it the first time QSSR is
 * picked, so nothing is loaded, allocated or hooked in a session without it. The setup takes one step a frame. Its memory
 * (about 163 MiB at 4K) and the library stay until the game ends: given back, the memory was not always to be had again.
 *
 * Only 01.003.001: the addresses below are that build's own (they do not go through GB()). On another build the pick says so
 * in the menu and GAME TAA shows. Everything but qs_poll and qs_menu_line runs on the game's render thread. */
#include "fsr4_f4_pm4.h"
#include "qssr.h"

#define QS_LIB "/data/viceFx/qssr/libScePsmlMfsr2b.prx"
#define QS_FLAG "/data/viceFx/ps5-fg-upscaler-qssr"
#define QS_LOG "/data/viceFx/ps5-framegen-logs/ps5-qssr.txt"
extern "C" int sceKernelLoadStartModule(const char *path, size_t argc, const void *argv, uint32_t flags, void *opt, int *res) __attribute__((weak));
extern "C" int sceKernelDlsym(int module, const char *name, void **at) __attribute__((weak));
extern "C" int64_t sceKernelGetDirectMemorySize(void);
extern "C" int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
extern "C" int32_t sceKernelMapDirectMemory(void **, size_t, int, int, int64_t, size_t);
extern "C" int32_t sceKernelReleaseDirectMemory(int64_t, size_t);

#define QS_0103_REC_BODY 0x61f57c3u  /* PSSR's recorder (0x61f5780), behind its Pro question */
#define QS_0103_GUARD 0xa346098u     /* holds the address of the stack guard */
#define QS_0103_GOT_SIZE 0xa347458u  /* PSSR's library: the words a frame needs, */
#define QS_0103_GOT_RUN 0xa347460u   /* and recording it; neither is called on a base PS5 */
#define QS_0103_PRO 0xe003cd0u       /* byte: a Pro; +8, byte: known */
#define QS_0103_EXPOSURE 0xbe60908u  /* the Pro's exposure handle; 0 on a base PS5 */
#define QS_0103_LOD 0xe2af0c8u       /* and -4, byte: its mode */
#define QS_0103_MASK_SLOT 0xb32fd36u
#define QS_0103_A 0xbe605e0u         /* two buffers {A, 1 / A, 8, 1 / 8}, in turns: the frame code binds [1 - index] */
#define QS_0103_A_INDEX 0xbe6093cu

#define QS_TEXELS 16u /* of 256 bytes: another one each frame, so no cache holds an old one */
#define QS_STEADY 60u /* frames an output size has to last before anything is made for it */

enum { QS_WAIT, QS_INIT, QS_MAKE, QS_READY, QS_FAILED };
static const char *const QS_PHASE[5] = {"loading the library", "starting it", "making its context", "ready", "FAILED"};
static struct
{
    qs_api api;
    int phase, failed_at, error, module;
    uint32_t w, h, steady, mism, idle;      /* the output now, for how many frames; frames of another one; frames not picked */
    uint32_t ctx_w, ctx_h, view_w, view_h;
    int64_t phys;
    uint64_t bytes, context, shared;
    uint64_t got_size, got_run;             /* what the two entries held */
    uint8_t *texel;
    alignas(16) uint32_t etex[8];
    alignas(16) uint64_t empty[4];          /* an exposure handle with nothing in it */
    float pre;
    bool rec, dirty, cont, go;              /* recording; the TAA's history is old; our last frame was the one before; this frame */
    uint64_t *cb;                           /* the command buffer: bottom, top, up, down */
    uint64_t start, sub, done;              /* before the TAA; around the library's words */
    alignas(16) uint8_t scene[0xb0];        /* the inputs with a cut in them */
    f4_taa_rec walk;
    /* for the log and the menu */
    uint32_t calls, frames, taa_off, kept, refused, why, exposed, focus;
    int rc;
} g_qs;
static volatile bool g_qs_pick = false, g_qs_file = false; /* qs_poll's */

static uint64_t qs_skipped_frames(void) { return __atomic_load_n(&g_qs.taa_off, __ATOMIC_ACQUIRE); }
static bool qs_picked(void) { return __atomic_load_n(&g_qs_pick, __ATOMIC_ACQUIRE); }
/* the last upscaled frame is QSSR's */
static bool qs_shown(void) { return qs_picked() && __atomic_load_n(&g_qs.cont, __ATOMIC_ACQUIRE); }

/* the game's recorder from behind its Pro question: the frame its own first instructions make, then into it. It returns to
 * our caller by itself */
extern "C" __attribute__((visibility("hidden"))) uint64_t qs_record(uint64_t *out, void *view, uint64_t in, uint64_t body, uint64_t guard);
__asm__(".pushsection .text.qs_record,\"ax\",@progbits\n"
        ".globl qs_record\n.hidden qs_record\n.type qs_record,@function\n.balign 16\n"
        "qs_record:\n"
        "  push %rbp\n  mov %rsp, %rbp\n  push %r15\n  push %r14\n  push %r13\n  push %r12\n  push %rbx\n"
        "  sub $0xc8, %rsp\n"
        "  mov %r8, %rbx\n  mov %rsi, %r15\n  mov %rdi, %r14\n"
        "  mov (%rbx), %rax\n  mov %rax, -0x30(%rbp)\n"
        "  jmp *%rcx\n"
        ".size qs_record, .-qs_record\n.popsection\n");

/* the render thread's command buffer, as f4_apply_before finds it */
static uint64_t *qs_cb(void)
{
    const uint64_t fs = dcbp_fs();
    if (!dcbp_readable(fs - 0x28u, 8))
        return nullptr;
    const uint64_t cb = *(const volatile uint64_t *)(uintptr_t)(fs - 0x28u) + 0x12610u;
    return dcbp_readable(cb, 0x30) ? (uint64_t *)(uintptr_t)cb : nullptr;
}
static int qs_refuse(int why)
{
    g_qs.why = (uint32_t)why;
    g_qs.refused++;
    return -1;
}

/* the game's exposure r, read as f4_game_exposure reads it. 0 = not to be had */
static float qs_read_r(uint64_t in)
{
    const uint64_t obj = sh_u64(in + 0x30u);
    if (!dcbp_readable(obj + 0x28u, 8) || !dcbp_readable(sh_u64(obj + 0x28u) + 0x18u, 8))
        return 0.0f;
    const uint64_t d = sh_u64(sh_u64(obj + 0x28u) + 0x18u);
    const uint64_t a = dcbp_readable(d, 32) ? qs_texel_at((const uint32_t *)(uintptr_t)d) : 0u;
    if (!a || !dcbp_readable(a, 16))
        return 0.0f;
    ps5vk_flush_cpu_cache((const void *)(uintptr_t)a, 16);
    float r;
    memcpy(&r, (const void *)(uintptr_t)a, 4);
    return qs_r_ok(r) ? r : 0.0f;
}
/* A into our texel, in the stream, and that is the library's exposure. false: it measures by itself */
static bool qs_expose(qs_frame *f, uint64_t in)
{
    const uint32_t i = *(const volatile uint32_t *)(uintptr_t)(GAME_BASE + QS_0103_A_INDEX);
    const uint64_t o = i <= 1u ? sh_u64(GAME_BASE + QS_0103_A + 8u * (1u - i)) : 0u;
    const uint64_t a = dcbp_readable(o + 0x18u, 8) ? sh_u64(o + 0x18u) : 0u;
    const float r = qs_read_r(in);
    if (!g_qs.texel || !a || (a & 3u) || a >> 40 || r == 0.0f || g_qs.cb[3] - g_qs.cb[2] < 4096u)
        return false;
    const uint64_t t = (uint64_t)(uintptr_t)g_qs.texel + 256u * (g_qs.calls % QS_TEXELS);
    qs_copy16((uint32_t *)(uintptr_t)g_qs.cb[2], a, t);
    g_qs.cb[2] += QS_COPY_WORDS * 4u;
    qs_texel(g_qs.etex, t);
    f->tex[4] = g_qs.etex;
    g_qs.pre = qs_pre(g_qs.pre, r, !g_qs.cont || (f->c[QS_C_CUT] & 255u) != 0u);
    memcpy(&f->c[QS_C_PRE], &g_qs.pre, 4);
    f->c[QS_C_FLAGS] &= ~QS_F_MEASURE;
    g_qs.exposed++;
    return true;
}

/* ---- PSSR's two entries. The recorder adds the words it was told to the buffer afterwards; the library has moved it
 * already, so the count, 0x14 behind the span, becomes 0 */
static int qs_got_size(uint64_t ctx, uint32_t *words)
{
    if (!g_qs.rec)
        return ((int (*)(uint64_t, uint32_t *))(uintptr_t)g_qs.got_size)(ctx, words);
    *words = 0x3000u;
    return 0;
}
static uint64_t g_qs_in; /* the inputs of the frame being recorded */
static int qs_got_run(uint64_t ctx, uint8_t *span, const qs_frame *made)
{
    if (!g_qs.rec)
        return ((int (*)(uint64_t, uint8_t *, const qs_frame *))(uintptr_t)g_qs.got_run)(ctx, span, made);
    memset(span + 0x14, 0, 4);
    if (!ctx || ctx != g_qs.context)
        return qs_refuse(QS_NO_CONTEXT);
    qs_frame f;
    memcpy(&f, made, offsetof(qs_frame, sharp));
    f.sharp = 0u;
    f.c[QS_C_FLAGS] = (f.c[QS_C_FLAGS] & ~QS_F_SHARPEN) | QS_F_MEASURE;
    const int why = qs_check(&f, g_qs.view_w, g_qs.view_h, g_qs.ctx_w, g_qs.ctx_h);
    if (why != QS_OK)
        return qs_refuse(why);
    const uint64_t before = g_qs.cb[2];
    qs_expose(&f, g_qs_in);
    const int rc = g_qs.api.dispatch(ctx, g_qs.cb, &f);
    g_qs.sub = before;
    g_qs.done = g_qs.cb[2];
    if (rc != 0)
    {
        g_qs.rc = rc;
        g_qs.cb[2] = before; /* our copy goes with it */
        return qs_refuse(QS_REFUSED);
    }
    if (g_qs.done <= before || g_qs.done - before > 0x20000u)
        return qs_refuse(QS_WORDS);
    g_qs.frames++;
    return 0;
}

/* ---- the setup, one step a frame */
static void qs_fail(int rc)
{
    g_qs.failed_at = g_qs.phase;
    g_qs.error = rc;
    __atomic_store_n(&g_qs.phase, (int)QS_FAILED, __ATOMIC_RELEASE);
}
static int qs_hook_got(void)
{
    if (g_qs.got_run)
        return 0;
    const uint64_t s = GAME_BASE + QS_0103_GOT_SIZE, r = GAME_BASE + QS_0103_GOT_RUN, page = s & ~0x3fffull;
    if ((r & ~0x3fffull) != page || mprotect((void *)(uintptr_t)page, 0x4000, 0x3 /* PROT_READ|PROT_WRITE */) != 0)
        return -1;
    g_qs.got_size = sh_u64(s);
    g_qs.got_run = sh_u64(r);
    __atomic_store_n((uint64_t *)(uintptr_t)s, (uint64_t)(uintptr_t)&qs_got_size, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(uintptr_t)r, (uint64_t)(uintptr_t)&qs_got_run, __ATOMIC_RELEASE);
    mprotect((void *)(uintptr_t)page, 0x4000, 0x1 /* PROT_READ: RELRO back */);
    return 0;
}
static int qs_load(void)
{
    if (!sceKernelLoadStartModule || !sceKernelDlsym)
        return -1;
    if (!g_qs.module)
    {
        int res = 0;
        const int m = sceKernelLoadStartModule(QS_LIB, 0, nullptr, 0, nullptr, &res);
        if (m <= 0 || res < 0)
            return m < 0 ? m : res < 0 ? res : -2;
        g_qs.module = m;
    }
    uint64_t at[3] = {};
    for (int i = 0; i < 3; i++)
    {
        void *p = nullptr;
        const int rc = sceKernelDlsym(g_qs.module, QS_NAMES[i].name, &p);
        if (rc != 0 || !p)
            return rc ? rc : -3;
        at[i] = (uint64_t)(uintptr_t)p;
    }
    return qs_bind(at, &g_qs.api) ? 0 : -4;
}
static int qs_drop(void)
{
    int rc;
    if (g_qs.context && (rc = g_qs.api.context_release(g_qs.context)) != 0)
        return rc;
    g_qs.context = 0;
    if (g_qs.shared && (rc = g_qs.api.shared_release(g_qs.shared)) != 0)
        return rc;
    g_qs.shared = 0;
    return 0;
}
static int qs_make(uint32_t w, uint32_t h)
{
    int rc;
    qs_need n = {};
    qs_shared sh = {};
    sh.w = (uint16_t)w;
    sh.h = (uint16_t)h;
    if ((rc = g_qs.api.shared_size(&n, &sh)) != 0)
        return rc;
    if (n.count || n.bytes)
        return -10;
    if ((rc = g_qs.api.shared_create(&g_qs.shared, &sh)) != 0)
        return rc;
    qs_params p = {};
    p.shared = g_qs.shared;
    p.label = "MainCTX";
    p.w = (uint16_t)w;
    p.h = (uint16_t)h;
    if ((rc = g_qs.api.context_size(&n, &p)) != 0)
        return rc;
    if (n.count != 1u || !n.bytes || n.bytes > (256ull << 20) || !n.align || (n.align & (n.align - 1u)))
        return -11;
    const uint64_t bytes = (n.bytes + 0x3fffull) & ~0x3fffull;
    if (g_qs.bytes < bytes) /* the largest so far serves all */
    {
        if (g_qs.bytes && (rc = sceKernelReleaseDirectMemory(g_qs.phys, g_qs.bytes)) != 0)
            return rc;
        g_qs.bytes = 0;
        if ((rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), bytes, n.align < 0x4000u ? 0x4000u : n.align, 11, &g_qs.phys)) != 0)
            return rc;
        g_qs.bytes = bytes;
    }
    if (!g_qs.texel) /* as g_label's page; without it the library measures the brightness */
    {
        int64_t phys = -1;
        void *t = nullptr;
        if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), 0x4000, 0x4000, 12, &phys) == 0)
        {
            if (sceKernelMapDirectMemory(&t, 0x4000, 0x33, 0, phys, 0x4000) == 0 && t)
                g_qs.texel = (uint8_t *)t;
            else
                (void)sceKernelReleaseDirectMemory(phys, 0x4000);
        }
    }
    const qs_region reg = {(uint64_t)g_qs.phys, bytes};
    p.regions = &reg;
    p.count = 1;
    if ((rc = g_qs.api.context_create(&g_qs.context, &p)) != 0 || !g_qs.context)
    {
        g_qs.context = 0;
        return rc ? rc : -12;
    }
    g_qs.ctx_w = w;
    g_qs.ctx_h = h;
    return 0;
}
static void qs_step(uint32_t w, uint32_t h)
{
    int rc;
    if (w != g_qs.w || h != g_qs.h)
        g_qs.w = w, g_qs.h = h, g_qs.steady = 0;
    else if (g_qs.steady < QS_STEADY)
        g_qs.steady++;
    int next = g_qs.phase;
    switch (g_qs.phase)
    {
    case QS_WAIT:
        if (g_qs.steady < QS_STEADY || !__atomic_load_n(&g_qs_file, __ATOMIC_ACQUIRE))
            return;
        if ((rc = qs_load()) != 0)
            return qs_fail(rc);
        next = QS_INIT;
        break;
    case QS_INIT:
        if ((rc = g_qs.api.init()) != 0 || (rc = qs_hook_got()) != 0)
            return qs_fail(rc);
        next = QS_MAKE;
        break;
    case QS_MAKE:
        if (g_qs.steady < QS_STEADY)
            return;
        if ((rc = qs_make(w, h)) != 0)
        {
            qs_fail(rc);
            (void)qs_drop();
            return;
        }
        g_qs.mism = 0;
        next = QS_READY;
        break;
    case QS_READY: /* another output: the old context goes once the GPU is long done with it */
        g_qs.mism = w == g_qs.ctx_w && h == g_qs.ctx_h ? 0u : g_qs.mism + 1u;
        if (g_qs.mism < QS_STEADY)
            return;
        if ((rc = qs_drop()) != 0)
            return qs_fail(rc);
        next = QS_MAKE;
        break;
    default:
        return;
    }
    __atomic_store_n(&g_qs.phase, next, __ATOMIC_RELEASE);
}

/* ---- the frame */
/* an image handle's surface, 0 = none */
static uint64_t qs_surface(uint64_t h)
{
    uint64_t p = h ? sh_u64(h + 8u) : 0u;
    p = p ? sh_u64(p + 0x28u) : 0u;
    return p ? sh_u64(p + 0x18u) : 0u;
}
static void qs_try(uint64_t up, uint64_t in, uint64_t dest)
{
    const uint8_t *const pro = (const uint8_t *)(uintptr_t)(GAME_BASE + QS_0103_PRO);
    const uint64_t im[3] = {sh_u64(in), sh_u64(in + 8u), sh_u64(in + 0x28u)};
    if (pro[8] != 1u || pro[0])
        return (void)qs_refuse(QS_PRO);
    if (!qs_surface(dest))
        return (void)qs_refuse(QS_NO_IMAGE);
    for (int i = 0; i < 3; i++)
        if (!qs_surface(im[i]) || im[i] == dest)
            return (void)qs_refuse(QS_NO_IMAGE);
    if (g_qs.view_h < 480u || g_qs.view_h > g_qs.ctx_h || g_qs.view_w > g_qs.ctx_w)
        return (void)qs_refuse(QS_VIEW);
    qs_view_in x = {};
    x.dest = dest;
    x.context = g_qs.context;
    x.lod = qs_u32((const void *)(uintptr_t)(GAME_BASE + QS_0103_LOD), 0);
    x.lod_mode = sh_u8(GAME_BASE + QS_0103_LOD - 4u);
    memcpy(&x.mask_slot, (const void *)(uintptr_t)(GAME_BASE + QS_0103_MASK_SLOT), 2);
    x.keep = g_qs.cont;
    alignas(16) uint8_t view[QS_VIEW_BYTES];
    const int why = qs_view(view, (const void *)(uintptr_t)up, (const void *)(uintptr_t)in, &x);
    if (why != QS_OK)
        return (void)qs_refuse(why);
    volatile uint64_t *const expo = (volatile uint64_t *)(uintptr_t)(GAME_BASE + QS_0103_EXPOSURE);
    const uint64_t was = *expo;
    uint64_t handles[7];
    *expo = (uint64_t)(uintptr_t)g_qs.empty; /* the recorder reads through it */
    g_qs_in = in;
    g_qs.rec = true;
    (void)qs_record(handles, view, in, GAME_BASE + QS_0103_REC_BODY, sh_u64(GAME_BASE + QS_0103_GUARD));
    g_qs.rec = false;
    *expo = was;
}
/* before the game's upscaler records, behind everything of ours. The inputs to give it: after frames of QSSR the TAA's
 * history is old, and it is told so as on a camera cut */
static uint64_t qs_apply_before(uint64_t up, uint64_t in)
{
    g_qs.go = false;
    if (g_gb != GB_0103 || up != MV_OBJ_FALLBACK || !mv_plausible(in))
        return in;
    g_qs.calls++;
    if (g_qs.dirty)
    {
        memcpy(g_qs.scene, (const void *)(uintptr_t)in, sizeof(g_qs.scene));
        g_qs.scene[QS_IN_CUT] = 1;
        in = (uint64_t)(uintptr_t)g_qs.scene;
    }
    const bool on = qs_picked() && !f4_blocks_live() && sh_u64(MV_ACTIVE_ADDR) == up;
    if (!on)
    {
        if (g_qs.idle < 120u && ++g_qs.idle == 120u && g_qs.phase == QS_FAILED) /* picked again = tried again */
            __atomic_store_n(&g_qs.phase, g_qs.failed_at == QS_READY ? (int)QS_MAKE : g_qs.failed_at, __ATOMIC_RELEASE);
    }
    else
    {
        g_qs.idle = 0;
        const void *const u = (const void *)(uintptr_t)up;
        const uint32_t w = qs_u32(u, QS_UP_RENDER + 8u), h = qs_u32(u, QS_UP_RENDER + 12u);
        if (qs_output_ok(w, h))
            qs_step(w, h);
        else
            g_qs.w = g_qs.h = 0; /* the next one starts to count anew */
        const bool focus = sh_u8(up + QS_UP_FOCUS) == 1u;
        g_qs.focus += focus;
        g_qs.view_w = qs_u32(u, QS_UP_RENDER);
        g_qs.view_h = qs_u32(u, QS_UP_RENDER + 4u);
        if (g_qs.phase == QS_READY && w == g_qs.ctx_w && h == g_qs.ctx_h && !focus && (g_qs.cb = qs_cb()) != nullptr)
        {
            g_qs.start = g_qs.cb[2];
            g_qs.go = true;
        }
    }
    g_qs.dirty = false;
    if (!g_qs.go)
        __atomic_store_n(&g_qs.cont, false, __ATOMIC_RELEASE);
    return in;
}
/* right after it: a = its result, in = the game's own inputs */
static void qs_apply_after(uint64_t a, uint64_t up, uint64_t in)
{
    if (!g_qs.go)
        return;
    g_qs.go = false;
    const uint32_t had = g_qs.frames;
    const uint64_t bottom = g_qs.cb[0], end = g_qs.cb[2], second = sh_u64(a + 0x30u);
    qs_try(up, in, second ? second : sh_u64(a));
    const bool did = g_qs.frames != had;
    __atomic_store_n(&g_qs.cont, did, __ATOMIC_RELEASE);
    if (!did)
        return;
    /* the picture is QSSR's from here on; the TAA under it goes when all of this is where it should be */
    const uint64_t fin = g_qs.cb[2];
    bool ok = bottom && g_qs.cb[0] == bottom && bottom <= g_qs.start && g_qs.start < end && end <= g_qs.sub && g_qs.sub < g_qs.done &&
              g_qs.done <= fin && fin <= g_qs.cb[3] && end - g_qs.start <= 0x1000u && fin - end <= 0x20000u &&
              !((g_qs.start | end | g_qs.sub | g_qs.done | fin) & 3u);
    if (ok)
    {
        uint32_t *const taa = (uint32_t *)(uintptr_t)g_qs.start;
        f4_taa_walk(taa, (end - g_qs.start) / 4u, &g_qs.walk);
        ok = qs_taa_may_go(&g_qs.walk, g_qs.view_w, g_qs.view_h, g_qs.ctx_w, g_qs.ctx_h, sh_u8(in + QS_IN_MASKS) == 1u) &&
             qs_dispatches((const uint32_t *)(uintptr_t)g_qs.sub, (const uint32_t *)(uintptr_t)g_qs.done) != 0u;
        if (ok)
            qs_taa_off(taa, &g_qs.walk);
    }
    if (ok)
    {
        g_qs.dirty = true;
        __atomic_store_n(&g_qs.taa_off, g_qs.taa_off + 1u, __ATOMIC_RELEASE);
    }
    else
        g_qs.kept++;
}

/* ---- the worker: the switch, the file, the log */
static bool sw_on(const char *path);
static void qs_poll(void)
{
    static int said = -1;
    static bool was = false, shown = false;
    static uint64_t t0 = 0;
    const bool pick = sw_on(QS_FLAG) && sw_on("/data/viceFx/ps5-fg-upscaler-taa");
    if (pick)
    {
        struct stat st;
        __atomic_store_n(&g_qs_file, stat(QS_LIB, &st) == 0, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&g_qs_pick, pick, __ATOMIC_RELEASE);
    if (pick != was)
    {
        flog(QS_LOG, "QSSR %s%s%s\n", pick ? "picked" : "not picked", pick && g_gb != GB_0103 ? "; only for game version 01.003.001: GAME TAA shows" : "",
             pick && !g_qs_file ? "; " QS_LIB " is missing: GAME TAA shows" : "");
        was = pick;
        shown = false;
    }
    const int ph = __atomic_load_n(&g_qs.phase, __ATOMIC_ACQUIRE);
    if (ph != said && (pick || ph != QS_WAIT))
    {
        if (ph == QS_FAILED)
            flog(QS_LOG, "FAILED at %s: %#x. GAME TAA shows; picked again it is tried again\n", QS_PHASE[g_qs.failed_at], (unsigned)g_qs.error);
        else
            flog(QS_LOG, "%s: module %#x, context %ux%u, %llu bytes\n", QS_PHASE[ph], (unsigned)g_qs.module, g_qs.ctx_w, g_qs.ctx_h, (unsigned long long)g_qs.bytes);
        said = ph;
    }
    if (pick && !shown && qs_shown())
    {
        flog(QS_LOG, "on the screen: %ux%u -> %ux%u\n", g_qs.view_w, g_qs.view_h, g_qs.ctx_w, g_qs.ctx_h);
        shown = true;
    }
    if (pick && (t0 == 0 || TSC_NS(t0, tsc()) > 30000000000ull))
    {
        t0 = tsc();
        flog(QS_LOG, "calls %u, QSSR %u, TAA off %u, TAA left on under it %u, given the exposure %u, left to the TAA %u (last: %s, %#x), Focus %u\n",
             g_qs.calls, g_qs.frames, g_qs.taa_off, g_qs.kept, g_qs.exposed, g_qs.refused, QS_WHY[g_qs.why < QS_NCAUSES ? g_qs.why : 0], (unsigned)g_qs.rc, g_qs.focus);
    }
}
/* the Upscaler row's first help line while QSSR is picked (the menu's threads) */
static const char *qs_menu_line(char *t, size_t n)
{
    const int ph = __atomic_load_n(&g_qs.phase, __ATOMIC_ACQUIRE);
    if (g_gb != GB_0103)
        return "QSSR: only on game version 01.003.001. GAME TAA shows.";
    if (ph == QS_FAILED)
    {
        snprintf(t, n, "QSSR did not start (0x%08x): GAME TAA shows.", (unsigned)g_qs.error);
        return t;
    }
    if (ph == QS_WAIT && !__atomic_load_n(&g_qs_file, __ATOMIC_ACQUIRE))
        return "libScePsmlMfsr2b.prx is missing: GAME TAA shows.";
    return ph != QS_READY ? "QSSR is starting: GAME TAA shows until then." : "QSSR upscales from the render below.";
}
