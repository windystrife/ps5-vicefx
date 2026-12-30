/* Host test of qssr.h / qssr.inc: the hooks as mv_apply_hook calls them, on a fake game - its TAA writes two dispatches, its
 * PSSR recorder is entered behind the Pro question with the frame its own first instructions make, and the library is eight
 * functions of ours. QSSR_TEST_IMAGE: the game's real recorder instead. */
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
        }                                                                                                              \
    } while (0)

/* ---- what the two files take from the module */
enum { GB_0102, GB_0103 };
static int g_gb = GB_0103;
static uint8_t *g_mem;
#define GAME_BASE ((uint64_t)(uintptr_t)g_mem)
#define MV_VT_FALLBACK (GAME_BASE + 0xa2a85d0ull)
#define MV_OBJ_FALLBACK (GAME_BASE + 0xb32f990ull)
#define MV_ACTIVE_ADDR (GAME_BASE + 0xb32ed18ull)
#define TSC_NS(a, b) ((b) - (a))
static uint64_t tsc(void) { return 1; }
static bool mv_plausible(uint64_t a) { return a > 0x10000u; }
static uint64_t g_unreadable = 0;
static bool dcbp_readable(uint64_t a, uint64_t) { return a > 0x10000u && a != g_unreadable; }
static uint64_t dcbp_fs(void)
{
    uint64_t f;
    __asm__("mov %%fs:0, %0" : "=r"(f));
    return f;
}
static void ps5vk_flush_cpu_cache(const void *, size_t) {}
static char g_log[4096];
static void flog(const char *, const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    vsnprintf(g_log + strlen(g_log), sizeof(g_log) - strlen(g_log), f, ap);
    va_end(ap);
}
static bool g_blocks = false;
static bool f4_blocks_live(void) { return g_blocks; }
static uint64_t qs_skipped_frames(void);
static uint64_t taa_skipped_frames(void) { return qs_skipped_frames(); }
static bool g_file = true; /* the player's copy of the library is there */
#define stat(p, s) ((void)(s), g_file ? 0 : -1)
#include "../skip_hist.inc"
#include "../qssr.inc"

/* ---- the system and the library */
static struct { int load, sym, init, sc, sr, cs, cc, cr, run, alloc, unalloc, map, taa; } n;
static int rc_load = 0x55, rc_init, rc_alloc, rc_run;
static uint32_t bad_name = 9, L_none;
static uint64_t L_ctx, L_w, L_h;
static qs_frame L_f;
static uint32_t L_etex[8];
static uint64_t L_cb;
alignas(16) static uint8_t L_code[8 * 16];
static bool g_flag = true;
static bool sw_on(const char *p) { return strstr(p, "-qssr") ? g_flag : true; }
extern "C" int sceKernelLoadStartModule(const char *p, size_t, const void *, uint32_t, void *, int *res)
{
    n.load++;
    *res = 0;
    return strcmp(p, QS_LIB) ? -7 : rc_load;
}
extern "C" int sceKernelDlsym(int m, const char *name, void **at)
{
    n.sym++;
    for (uint32_t i = 0; i < 3; i++)
        if (m == 0x55 && i != bad_name && !strcmp(name, QS_NAMES[i].name))
            return *at = L_code + 16 * QS_NAMES[i].index, 0;
    return -5;
}
extern "C" int64_t sceKernelGetDirectMemorySize(void) { return 1ll << 34; }
extern "C" int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t len, size_t al, int type, int64_t *p)
{
    if (len == 0x4000 && type == 12)
        return *p = 0x4000, 0;
    n.alloc++;
    if (rc_alloc)
        return rc_alloc;
    *p = 0x2f9e00000;
    return type == 11 && al == 0x10000 && !(len & 0x3fff) ? 0 : -8;
}
extern "C" int32_t sceKernelMapDirectMemory(void **a, size_t len, int, int, int64_t, size_t)
{
    n.map++;
    *a = mmap((void *)0x300000000ull, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return 0;
}
extern "C" int32_t sceKernelReleaseDirectMemory(int64_t, size_t) { return n.unalloc++, 0; }
static int l_init(void) { return n.init++, rc_init; }
static int l_ss(qs_need *q, const qs_shared *) { return *q = {}, 0; }
static int l_sc(uint64_t *o, const qs_shared *) { return n.sc++, *o = 0, 0; }
static int l_sr(uint64_t) { return n.sr++, 0; }
static int l_cs(qs_need *q, const qs_params *p) { return n.cs++, *q = {p->w == 3840 ? 170459136ull : 79233024ull, 0x10000, 1}, 0; }
static int l_cc(uint64_t *o, const qs_params *p)
{
    n.cc++;
    L_w = p->w, L_h = p->h;
    CHECK(p->count == 1 && p->regions->phys == 0x2f9e00000 && p->regions->bytes >= (p->w == 3840 ? 170459136u : 79233024u));
    return *o = L_ctx = 0x5000 + (uint64_t)n.cc, 0;
}
static int l_cr(uint64_t x) { return n.cr++, x != L_ctx; }
static int l_run(uint64_t x, uint64_t *cb, const qs_frame *f)
{
    n.run++;
    L_cb = cb[2];
    memcpy(&L_f, f, sizeof(L_f));
    if (f->tex[4])
        memcpy(L_etex, f->tex[4], 32);
    if (rc_run || x != L_ctx)
        return rc_run ? rc_run : -9;
    uint32_t *w = (uint32_t *)cb[2];
    for (uint32_t i = 0; i < 7; i++, w += 5)
        w[0] = 0xc0031500u, w[1] = L_none ? 0u : 240u, w[2] = 135u, w[3] = 1u, w[4] = 0x41u;
    cb[2] = (uint64_t)w;
    return 0;
}

/* ---- the game */
static thread_local uint64_t g_tls[128]; /* right below fs:0: the render thread's context pointer lies in it */
static uint32_t g_words[1 << 16];
static uint64_t *cb;
static uint32_t RW = 1920, RH = 1080, OW = 3840, OH = 2160;
static uint64_t h_out, g_in[22], g_out[7];
static uint32_t *g_taa;
static int g_third = 0;
static bool g_odd = false, g_told_cut;
static uint64_t img(uint32_t at, uint32_t fmt, uint32_t w, uint32_t h) /* handle +8 -> +0x28 -> +0x18 -> descriptor */
{
    uint64_t *p = (uint64_t *)calloc(1, 512);
    uint32_t *d = (uint32_t *)(p + 40);
    d[0] = at, d[1] = fmt << 20 | ((w - 1) & 3) << 30, d[2] = (w - 1) >> 2 | (h - 1) << 14;
    p[1] = (uint64_t)(p + 8), p[8 + 5] = (uint64_t)(p + 20), p[20 + 3] = (uint64_t)d;
    return (uint64_t)p;
}
static uint32_t *desc(uint64_t h) { return (uint32_t *)qs_surface(h); }
static uint32_t *disp(uint32_t *w, uint32_t x, uint32_t y) { return w[0] = 0xc0031500u, w[1] = x, w[2] = y, w[3] = 1u, w[4] = 0x41u, w + 5; }
static uint64_t game_taa(uint64_t in)
{
    n.taa++;
    g_told_cut = ((const uint8_t *)in)[0x3d] == 1;
    uint32_t *w = g_taa = (uint32_t *)cb[2];
    *w++ = 0xc0017600u, *w++ = 0x240u, *w++ = 2u;
    w = disp(w, (RW + 7) / 8, (RH + 7) / 8);
    if (g_odd)
        *w++ = 0xc0002d00u, *w++ = 3u; /* a draw */
    w = disp(w, (OW + 7) / 8, (OH + 7) / 8);
    if (g_third)
        w = disp(w, (uint32_t)g_third, 68);
    cb[2] = (uint64_t)w;
    memset(g_out, 0, sizeof(g_out));
    g_out[0] = h_out;
    return 0x77;
}
/* the recorder from behind the Pro question: out in r14, the view in r15, the inputs in rdx, the guard at -0x30(rbp) */
static uint64_t g_seen_expo;
extern "C" __attribute__((used)) void test_recorder(uint64_t *, const uint8_t *v, const uint64_t *in)
{
    uint32_t words = 0;
    const uint64_t ctx = qs_u64(v, 144);
    CHECK((((int (*)(uint64_t, uint32_t *))sh_u64(GAME_BASE + QS_0103_GOT_SIZE))(ctx, &words)) == 0 && words == 0x3000);
    qs_frame f = {};
    g_seen_expo = sh_u64(GAME_BASE + QS_0103_EXPOSURE);
    CHECK(sh_u64(g_seen_expo + 8) == 0); /* it reads through it */
    f.tex[0] = desc(qs_u64(v, 88)), f.tex[1] = desc(in[0]), f.tex[2] = desc(in[5]), f.tex[3] = desc(in[1]);
    const float one = 1.0f;
    memcpy(&f.c[0], &one, 4);
    f.c[3] = qs_u32(v, 272), f.c[4] = qs_u32(v, 276), f.c[5] = qs_u32(v, 224), f.c[6] = qs_u32(v, 232);
    f.c[QS_C_CUT] = !qs_u32(v, 264) || ((const uint8_t *)in)[0x3d];
    alignas(8) uint8_t span[32];
    memset(span, 0xff, sizeof(span));
    ((int (*)(uint64_t, uint8_t *, const qs_frame *))sh_u64(GAME_BASE + QS_0103_GOT_RUN))(ctx, span, &f);
    CHECK(qs_u32(span, 0x14) == 0);
}
extern "C" void test_body(void);
__asm__(".text\n.globl test_body\ntest_body:\n mov %r14, %rdi\n mov %r15, %rsi\n call test_recorder\n mov -0x30(%rbp), %rax\n"
        " cmp (%rbx), %rax\n jne 1f\n lea -0x28(%rbp), %rsp\n pop %rbx\n pop %r12\n pop %r13\n pop %r14\n pop %r15\n pop %rbp\n ret\n1: ud2\n");
static void jump(void *at, const void *fn) /* movabs rax, fn; jmp rax */
{
    uint8_t *p = (uint8_t *)at;
    p[0] = 0x48, p[1] = 0xb8, p[10] = 0xff, p[11] = 0xe0;
    memcpy(p + 2, &fn, 8);
}
/* a frame as mv_apply_hook runs it */
static uint64_t frame(uint64_t up = 0)
{
    up = up ? up : MV_OBJ_FALLBACK;
    cb[2] = (uint64_t)g_words;
    const uint64_t in = (uint64_t)g_in, given = qs_apply_before(up, in), r = game_taa(given);
    qs_apply_after((uint64_t)g_out, up, in);
    return r;
}
static void frames(int k)
{
    while (k--)
        frame();
}
static bool taa_on(void) { return g_taa[3] == 0xc0031500u && g_taa[8] == 0xc0031500u; }
static bool taa_off(void) { return g_taa[3] == 0xc0031000u && g_taa[8] == 0xc0031000u; }
static float pre(void)
{
    float f;
    memcpy(&f, &L_f.c[QS_C_PRE], 4);
    return f;
}

int main(void)
{
    const char *image = getenv("QSSR_TEST_IMAGE");
    g_mem = (uint8_t *)mmap(nullptr, 0xf000000, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (image)
    {
        const int fd = open(image, O_RDONLY);
        const off_t len = fd < 0 ? -1 : lseek(fd, 0, SEEK_END);
        if (len <= 0 || mmap(g_mem, (size_t)len, 7, MAP_PRIVATE | MAP_FIXED, fd, 0) == MAP_FAILED)
            return printf("cannot map %s\n", image), 2;
        g_mem[0x21fed0] = 0xc3; /* an image transition: nothing to do here */
    }
    else
        jump(g_mem + QS_0103_REC_BODY, (const void *)test_body);
    const uint64_t fs = dcbp_fs(), tl = (uint64_t)g_tls;
    if (tl > fs || fs - tl > sizeof(g_tls) + 64)
        return puts("the thread's block is not where this test needs it"), 2;
    uint8_t *ctx = (uint8_t *)calloc(1, 0x60000);
    *(uint64_t *)(fs - 0x28) = (uint64_t)ctx;
    *(uint32_t *)(fs - 0xf0) = 2; /* the game's own per-thread guard of a first use */
    cb = (uint64_t *)(ctx + 0x12610);
    cb[0] = cb[2] = (uint64_t)g_words;
    cb[1] = cb[3] = (uint64_t)(g_words + (1 << 16));
    static uint64_t guard = 0xabcdef00;
    static void *const fn[8] = {(void *)l_init, (void *)l_ss, (void *)l_sc, (void *)l_sr, (void *)l_cs, (void *)l_cc, (void *)l_cr, (void *)l_run};
    mprotect((void *)((uint64_t)L_code & ~4095ull), 8192, 7);
    for (int i = 0; i < 8; i++)
        jump(L_code + 16 * i, fn[i]);
#define PUT(va, v) (*(uint64_t *)(g_mem + (va)) = (uint64_t)(v))
    PUT(QS_0103_GUARD, &guard);
    PUT(QS_0103_GOT_SIZE, 0x111);
    PUT(QS_0103_GOT_RUN, 0x222);
    PUT(QS_0103_EXPOSURE, 0);
    PUT(QS_0103_A, 0);
    PUT(QS_0103_A + 8, 0);
    g_mem[QS_0103_PRO] = 0, g_mem[QS_0103_PRO + 8] = 1;
    memset(g_mem + QS_0103_LOD - 4, 0, 8);
    memset(g_mem + QS_0103_MASK_SLOT, 0, 2);
    uint8_t *up = (uint8_t *)MV_OBJ_FALLBACK;
    *(uint64_t *)MV_ACTIVE_ADDR = (uint64_t)up;
    uint32_t *vw = (uint32_t *)up;
    vw[17] = RW, vw[18] = RH, vw[19] = OW, vw[20] = OH;
    const float off[2] = {.25f, -.5f}, planes[2] = {.1f, 1e4f};
    memcpy(vw + 62, off, 8);
    memcpy((uint8_t *)g_in + 0x40, planes, 8);
    g_in[0] = img(0x1000, 71, RW, RH), g_in[1] = img(0x2000, 22, RW, RH), g_in[5] = img(0x3000, 29, RW, RH);
    h_out = img(0x9000, 71, OW, OH);
    const uint64_t page = (GAME_BASE + QS_0103_GOT_SIZE) & ~0x3fffull;
    if (page & 4095)
        return 2;
    mprotect((void *)page, 0x4000, PROT_READ);
    uint8_t before[0x400];
    memcpy(before, up, sizeof(before));
    char line[96];

    /* nothing before it is picked */
    g_flag = false;
    qs_poll();
    frames(200);
    CHECK(!n.load && !n.map && n.taa == 200 && taa_on() && !g_told_cut && !qs_shown());
    /* picked without the file */
    g_flag = true, g_file = false;
    qs_poll();
    frames(200);
    CHECK(!n.load && taa_on() && strstr(qs_menu_line(line, 96), "missing") && strstr(g_log, "missing"));
    /* FSR4 or the film is live */
    g_file = true, g_blocks = true;
    qs_poll();
    frames(200);
    CHECK(!n.load && taa_on());
    g_blocks = false;
    /* another game build */
    g_gb = GB_0102;
    frames(200);
    CHECK(!n.load && strstr(qs_menu_line(line, 96), "01.003.001"));
    g_gb = GB_0103;
    /* the setup */
    vw[19] = 1920, vw[20] = 1080;
    frames(100);
    CHECK(!n.load); /* no context for a 1080p output */
    vw[19] = OW, vw[20] = OH;
    frames(QS_STEADY);
    CHECK(!n.load);
    frame();
    CHECK(n.load == 1 && g_qs.phase == QS_INIT && taa_on());
    frames(2);
    CHECK(n.init == 1 && n.cc == 1 && L_w == 3840 && L_h == 2160 && g_qs.phase == QS_READY);
    CHECK(sh_u64(GAME_BASE + QS_0103_GOT_RUN) == (uint64_t)&qs_got_run && g_qs.got_run == 0x222);
    /* the first frame came with the context: the TAA is off, the library starts its history new */
    CHECK(n.run == 1 && g_qs.frames == 1 && taa_off() && (L_f.c[QS_C_CUT] & 255u) == 1u && g_qs.taa_off == 1 && taa_skipped_frames() == 1);
    CHECK(L_f.tex[0] == desc(h_out) && L_f.tex[1] == desc(g_in[0]) && L_f.tex[2] == desc(g_in[5]) && L_f.tex[3] == desc(g_in[1]) && !L_f.tex[4]);
    CHECK(L_f.c[3] == 1920 && L_f.c[4] == 1080 && (L_f.c[QS_C_FLAGS] & 10u) == 2u && !L_f.sharp);
    const float turned[2] = {-.25f, .5f};
    CHECK(!memcmp(&L_f.c[5], turned, 8));
    CHECK(g_taa[0] == 0xc0017600u && g_taa[4] == 240 && cb[2] == (uint64_t)(g_taa + 13 + 35));
    CHECK(!sh_u64(GAME_BASE + QS_0103_EXPOSURE) && !memcmp(before, up, sizeof(before)));
    frame();
    CHECK((L_f.c[QS_C_CUT] & 255u) == 0u && g_told_cut && !((uint8_t *)g_in)[0x3d]); /* the TAA is told its own is old */
    frames(500);
    qs_poll();
    CHECK(g_qs.frames == 502 && g_qs.taa_off == 502 && !g_qs.refused && qs_shown() && strstr(g_log, "on the screen: 1920x1080 -> 3840x2160"));
    ((uint8_t *)g_in)[0x3d] = 1;
    frame();
    CHECK((L_f.c[QS_C_CUT] & 255u) == 1u);
    ((uint8_t *)g_in)[0x3d] = 0;
    frame();

    /* doubts: the TAA's picture */
    g_odd = true;
    frame();
    CHECK(g_qs.kept == 1 && g_taa[3] == 0xc0031500u); /* a packet not on the list: it runs under QSSR */
    frame();
    CHECK(!g_told_cut); /* and its history is right then */
    g_odd = false;
    L_none = 1;
    frame();
    CHECK(g_qs.kept == 3 && taa_on());
    L_none = 0;
    desc(h_out)[6] = 5;
    uint32_t was = g_qs.frames;
    frame();
    CHECK(g_qs.frames == was && g_qs.why == QS_COMPRESSED && taa_on() && cb[2] == (uint64_t)(g_taa + 13) && !qs_shown());
    desc(h_out)[6] = 0;
    frame();
    CHECK((L_f.c[QS_C_CUT] & 255u) == 1u && taa_off()); /* a gap: its history starts new */
    rc_run = (int)0x8a8a000d;
    frame();
    CHECK(g_qs.why == QS_REFUSED && taa_on() && cb[2] == (uint64_t)(g_taa + 13));
    rc_run = 0;
    g_mem[QS_0103_PRO] = 1;
    frame();
    CHECK(g_qs.why == QS_PRO && taa_on());
    g_mem[QS_0103_PRO] = 0;
    vw[18] = 400;
    frame();
    CHECK(g_qs.why == QS_VIEW && taa_on());
    vw[18] = RH;
    up[QS_UP_FOCUS] = 1;
    was = g_qs.frames;
    frame();
    CHECK(g_qs.frames == was && g_qs.focus == 1 && taa_on());
    up[QS_UP_FOCUS] = 0;
    frame();
    static uint8_t other[0x400];
    frame((uint64_t)other);
    CHECK(g_qs.frames == was + 1 && taa_on());

    /* a frame with masks: a third TAA pass, which goes only then */
    ((uint8_t *)g_in)[0x60] = 1, g_third = 120;
    g_in[14] = img(0x5000, 71, 960, 540), g_in[17] = img(0x6000, 71, 960, 540);
    frame();
    CHECK(g_qs.why == QS_MASKS && taa_on());
    if (!image) /* the real one's mask part needs more of the game than there is here */
    {
        g_mem[QS_0103_MASK_SLOT] = 8;
        frame();
        CHECK(taa_off() && g_taa[13] == 0xc0031000u);
    }
    ((uint8_t *)g_in)[0x60] = 0;
    was = g_qs.kept;
    frame();
    CHECK(g_qs.kept == was + 1 && taa_on());
    g_third = 0;
    frames(2);

    /* the exposure: A of this frame into our texel, in the stream; r as 1 / pre-exposure */
    {
        uint8_t *low = (uint8_t *)mmap((void *)0x4000000000ull, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        const uint64_t x = (uint64_t)low;
        static uint64_t b[2][8], o[8], l[8];
        static uint32_t d[8];
        float *r = (float *)low;
        b[0][3] = x + 0x800, b[1][3] = x + 0xc00;
        qs_texel(d, x);
        CHECK(qs_texel_at(d) == x);
        l[3] = (uint64_t)d, o[5] = (uint64_t)l, g_in[6] = (uint64_t)o;
        PUT(QS_0103_A, b[0]);
        PUT(QS_0103_A + 8, b[1]);
        memset(g_mem + QS_0103_A_INDEX, 0, 4);
        *r = .5f;
        frame();
        const uint32_t *p = g_taa + 13;
        const uint64_t t = (uint64_t)p[4] | (uint64_t)p[5] << 32;
        CHECK(p[0] == 0xc0055000u && p[1] == 0xe0300000u && p[2] == (uint32_t)b[1][3] && p[3] == 0x40 && p[6] == 16 && L_cb == (uint64_t)(p + 7));
        CHECK(t >= (uint64_t)g_qs.texel && t < (uint64_t)g_qs.texel + 0x1000 && L_f.tex[4] == g_qs.etex && qs_texel_at(L_etex) == t);
        CHECK(pre() == 2.0f && !(L_f.c[QS_C_FLAGS] & 2u) && taa_off());
        g_mem[QS_0103_A_INDEX] = 1;
        frame();
        p = g_taa + 13;
        CHECK(p[2] == (uint32_t)b[0][3] && ((uint64_t)p[4] | (uint64_t)p[5] << 32) != t);
        *r = .25f;
        frame();
        CHECK(pre() == 2.5f);
        frames(40);
        CHECK(pre() > 3.99f && pre() <= 4.0f);
        *r = 1;
        ((uint8_t *)g_in)[0x3d] = 1;
        frame();
        CHECK(pre() == 1.0f);
        ((uint8_t *)g_in)[0x3d] = 0;
        /* not to be had: the library measures */
        was = g_qs.exposed;
        *r = __builtin_nanf("");
        frame();
        CHECK(g_qs.exposed == was && !L_f.tex[4] && (L_f.c[QS_C_FLAGS] & 2u) && taa_off());
        *r = 1;
        g_unreadable = x;
        frame();
        CHECK(g_qs.exposed == was);
        g_unreadable = 0;
        PUT(QS_0103_A, 0);
        frame();
        CHECK(g_qs.exposed == was);
        PUT(QS_0103_A, b[0]);
        rc_run = 5;
        frame();
        CHECK(cb[2] == (uint64_t)(g_taa + 13) && taa_on()); /* the copy goes with a refused frame */
        rc_run = 0;
        frame();
    }

    /* another output: a new context in the same memory once the old one has rested */
    const uint64_t h4 = h_out;
    vw[19] = OW = 2560, vw[20] = OH = 1440;
    h_out = img(0xa000, 71, OW, OH);
    was = g_qs.frames;
    frames(QS_STEADY - 1);
    CHECK(!n.cr && g_qs.frames == was && taa_on());
    frames(10);
    CHECK(n.cr == 1 && n.cc == 2 && L_w == 2560 && n.alloc == 1 && !n.unalloc && g_qs.frames > was && taa_off());
    vw[19] = OW = 3840, vw[20] = OH = 2160;
    h_out = h4;
    frames(130);
    CHECK(L_w == 3840 && n.alloc == 1 && taa_off());

    /* FSR4 picked: at once the TAA under it, everything of ours stays; back: from the first frame */
    g_flag = false;
    qs_poll();
    frame();
    CHECK(taa_on() && g_told_cut);
    frames(300);
    CHECK(n.cr == 2 && g_qs.phase == QS_READY && !g_told_cut);
    g_flag = true;
    qs_poll();
    frame();
    CHECK(taa_off() && (L_f.c[QS_C_CUT] & 255u) == 1u && n.load == 1 && n.init == 1);

    /* no memory: the TAA stays, and it is tried again when picked again */
    g_qs.phase = QS_MAKE, g_qs.bytes = 0, g_qs.context = 0;
    rc_alloc = (int)0x80020023;
    was = g_qs.frames;
    frames(200);
    CHECK(g_qs.phase == QS_FAILED && g_qs.frames == was && taa_on() && strstr(qs_menu_line(line, 96), "0x80020023"));
    rc_alloc = 0;
    g_flag = false;
    qs_poll();
    frames(130);
    g_flag = true;
    qs_poll();
    frames(5);
    CHECK(g_qs.phase == QS_READY && taa_off());

    /* a library that is refused, or of another build */
    memset(&g_qs.api, 0, sizeof(g_qs.api));
    g_qs.phase = QS_WAIT, g_qs.module = 0, rc_load = (int)0x80020063;
    frame();
    CHECK(g_qs.phase == QS_FAILED && g_qs.error == (int)0x80020063 && taa_on());
    g_qs.phase = QS_WAIT, rc_load = 0x55, bad_name = 1;
    frame();
    CHECK(g_qs.phase == QS_FAILED && g_qs.error == -5);
    const uint64_t good[3] = {0x1000, 0x1010, 0x1040}, moved[3] = {0x1000, 0x1010, 0x1050}, odd[3] = {0x1008, 0x1018, 0x1048};
    qs_api api;
    CHECK(qs_bind(good, &api) && (uint64_t)api.dispatch == 0x1070 && !qs_bind(moved, &api) && !qs_bind(odd, &api));

    printf("qssr_test%s: %d checks, %d failed\n", image ? " (the game's own recorder)" : "", g_checks, g_fail);
    return g_fail != 0;
}
