/* Host test of skip_hist.h / skip_hist.inc (SKIP: the game's TAA history kept right where the game reads it): the hooks as
 * the module sets them, on a fake game - its slot table in a read-only page, an upscaler with two histories, its copy, and
 * frame code that calls slot 6 with the current picture where the real one keeps it. An image is one number: which
 * frame's picture it holds. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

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

/* what skip_hist.inc takes from the module */
enum { GB_0102, GB_0103 };
static int g_gb = GB_0103;
static uint8_t *g_mem;
#define GAME_BASE ((uint64_t)(uintptr_t)g_mem)
#define MV_VT_FALLBACK (GAME_BASE + 0xa2a85d0ull)
#define MV_OBJ_FALLBACK (GAME_BASE + 0xb32f990ull)
static bool mv_plausible(uint64_t a) { return a > 0x10000u; }
static uint64_t g_skips;
static uint64_t taa_skipped_frames(void) { return g_skips; }
#include "../skip_hist.inc"

#define W8(a, v) (*(uint8_t *)(uintptr_t)(a) = (uint8_t)(v))
#define W4(a, v) (*(uint32_t *)(uintptr_t)(a) = (uint32_t)(v))
#define W64(a, v) (*(uint64_t *)(uintptr_t)(a) = (uint64_t)(v))
static uint64_t slot(uint32_t n) { return sh_u64(MV_VT_FALLBACK + n * 8u); }

static uint64_t g_img[3]; /* the picture, history 0 and 1 */
enum { PIC, H0, H1 };
static uint64_t g_frame = 100, UP;
static uint8_t g_pause[32], g_in[0xb0];
static int g_copies;
static float g_fov_seen;

/* the game's slot 16: the same fields as the real one */
static void game_copy(uint64_t u)
{
    uint32_t mode;
    memcpy(&mode, (void *)(uintptr_t)(u + 0x9c), 4);
    g_copies++;
    if (mode)
        return;
    uint64_t dst = sh_u64(u + 0x88);
    if (!dst)
        dst = sh_u64(u + 0x58);
    *(uint64_t *)(uintptr_t)dst = *(uint64_t *)(uintptr_t)sh_u64(u + 0x278 + 8u * sh_u8(u + 0x1d1));
}
static uint64_t game_view(uint64_t u) { return 0x1000u + sh_u8(u + 0x1d1); }
static void jump_to(uint32_t va, uint64_t fn) /* movabs rax, fn; jmp rax */
{
    uint8_t *p = g_mem + va;
    p[0] = 0x48, p[1] = 0xb8, p[10] = 0xff, p[11] = 0xe0;
    memcpy(p + 2, &fn, 8);
}

static void swap(void) { W8(UP + 0x1d1, sh_u8(UP + 0x1d0)), W8(UP + 0x1d0, 1 - sh_u8(UP + 0x1d1)); }
/* one frame of the upscaler as mv_apply_hook runs it */
static void apply(uint64_t up, bool skip, int extra)
{
    W8(g_in + 0x60, extra);
    g_copies = 0;
    sh_apply_before(up, (uint64_t)(uintptr_t)g_in);
    memcpy(&g_fov_seen, (void *)(uintptr_t)(up + 0xa0), 4);
    const float fov = 50.f;
    memcpy((void *)(uintptr_t)(up + 0xa0), &fov, 4);
    if (up == UP)
    {
        g_img[PIC] = ++g_frame;
        if (!skip)
            g_img[H0 + sh_u8(UP + 0x1d0)] = g_frame;
    }
    g_skips += skip;
    sh_apply_after(up);
}
static void frame(bool skip) { swap(), apply(UP, skip, 0); }
static void paused(void) { g_copies = 0, ((void (*)(uint64_t))(uintptr_t)slot(16))(UP); }
/* a pause; the picture's memory is used for something else at once */
static bool pause_ok(bool flag, bool skip)
{
    g_pause[0x10] = flag;
    frame(skip);
    if (flag)
        g_img[PIC] = 0xbad;
    swap(), paused();
    const bool ok = g_img[PIC] == g_frame;
    g_img[PIC] = 0xbad, paused();
    g_pause[0x10] = 0;
    return ok && g_img[PIC] == g_frame;
}
/* the frame code at 0x36f83f8: sub rsp, 0x408; its two pictures at +0x330 / +0x300; call slot 6 (returns to 0x36f8415) */
static const uint8_t ASK[] = {0x48, 0x81, 0xec, 0x08, 0x04, 0, 0, 0x48, 0x89, 0xb4, 0x24, 0x30, 0x03, 0, 0,
                              0x48, 0x89, 0x94, 0x24, 0x00, 0x03, 0, 0, 0x48, 0x8b, 0x07, 0xff, 0x50, 0x30,
                              0x48, 0x81, 0xc4, 0x08, 0x04, 0, 0, 0xc3};
typedef uint64_t (*ask_t)(uint64_t, const void *, const void *);
static uint64_t ask(uint64_t up, const void *a, const void *b)
{
    swap(); /* the frame's own swap comes first; frame() does it again */
    const uint64_t v = ((ask_t)(uintptr_t)(g_mem + 0x36f83f8))(up, a, b);
    swap();
    return v;
}

static void reset(void)
{
    const uint64_t page = MV_VT_FALLBACK & ~0x3fffull;
    mprotect((void *)(uintptr_t)page, 0x4000, 3);
    W64(MV_VT_FALLBACK + 48, GAME_BASE + 0x61f9080), W64(MV_VT_FALLBACK + 128, GAME_BASE + 0x61fbe40);
    mprotect((void *)(uintptr_t)page, 0x4000, 1);
    g_sh = {}, g_sh_tried = false, g_skips = 0, g_gb = GB_0103;
}
static bool stock(void) { return slot(6) == GAME_BASE + 0x61f9080 && slot(16) == GAME_BASE + 0x61fbe40; }

int main(void)
{
    g_mem = (uint8_t *)mmap(nullptr, 0xb400000, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (g_mem == MAP_FAILED)
        return 2;
    UP = MV_OBJ_FALLBACK;
    const uint64_t other = GAME_BASE + 0x1000;
    jump_to(0x61fbe40, (uint64_t)(uintptr_t)&game_copy), jump_to(0x61f9080, (uint64_t)(uintptr_t)&game_view);
    memcpy(g_mem + 0x36f83f8, ASK, sizeof(ASK));
    W64(UP, MV_VT_FALLBACK), W64(other, MV_VT_FALLBACK), W64(GAME_BASE + 0xaf05060, (uintptr_t)g_pause);
    W64(UP + 0x58, (uintptr_t)&g_img[PIC]);
    W64(UP + 0x278, (uintptr_t)&g_img[H0]), W64(UP + 0x280, (uintptr_t)&g_img[H1]);
    W8(UP + 0x1d1, 1);
    reset();

    /* SKIP off: the game's own table and pause */
    CHECK(pause_ok(true, false) && g_copies == 1 && stock());

    /* SKIP on: the hooks go in at the frame after the first skipped one; no copy on normal frames */
    frame(true), frame(true);
    CHECK(!stock() && slot(6) != GAME_BASE + 0x61f9080 && slot(16) != GAME_BASE + 0x61fbe40);
    int n = 0;
    for (int i = 0; i < 300; i++)
        frame(true), n += g_copies;
    CHECK(n == 0 && g_sh.n_early == 0);

    /* pauses: one copy on the last normal frame, right although the picture's memory is reused */
    CHECK(pause_ok(true, true) && g_sh.n_early == 1 && g_sh.n_late == 0);
    for (int i = 0; i < 30; i++)
    {
        for (int k = 0; k < i % 5; k++)
            frame(true);
        CHECK(pause_ok(true, true));
    }
    CHECK(g_sh.n_early == 31 && g_sh.n_late == 0);
    /* the flag missed: the copy on the first paused frame, once */
    CHECK(pause_ok(false, true) && g_sh.n_late == 1 && g_copies == 1);
    /* the last frame's TAA ran: nothing of ours */
    frame(true);
    CHECK(pause_ok(true, false) && g_sh.n_early == 31 && g_sh.n_late == 1);
    /* the picture in the other place; another kind of copy; no pause object */
    W64(UP + 0x88, sh_u64(UP + 0x58)), W64(UP + 0x58, 0);
    CHECK(pause_ok(true, true));
    W64(UP + 0x58, sh_u64(UP + 0x88)), W64(UP + 0x88, 0);
    g_pause[0x10] = 1, W4(UP + 0x9c, 1), frame(true);
    CHECK(g_copies == 0);
    W4(UP + 0x9c, 0), W64(GAME_BASE + 0xaf05060, 0), frame(true);
    CHECK(g_copies == 0);
    W64(GAME_BASE + 0xaf05060, (uintptr_t)g_pause), g_pause[0x10] = 0;
    /* the upscaler object is not changed by our copy */
    uint8_t was[0x370];
    memcpy(was, (void *)(uintptr_t)UP, sizeof(was));
    g_pause[0x10] = 1, apply(UP, true, 0), g_pause[0x10] = 0;
    CHECK(g_copies == 1 && memcmp(was, (void *)(uintptr_t)UP, sizeof(was)) == 0);

    /* an effect: its first frame gets the current picture's view, each later one the frame right before it */
    static uint64_t res[6] = {0, 0, 0, 0, 0, 0x7777}, cur[2];
    cur[1] = (uintptr_t)res;
    frame(true), frame(true);
    CHECK(ask(UP, cur, nullptr) == 0x7777 && g_sh.n_first == 1);
    frame(true);
    for (int i = 0; i < 30; i++)
    {
        const int h = sh_u8(UP + 0x1d0);
        CHECK(g_copies == 1 && g_img[H0 + h] == g_frame && ask(UP, cur, nullptr) == 0x1000u + (unsigned)h);
        frame(true);
    }
    frame(true);
    CHECK(g_copies == 0 && g_sh.n_first == 1);
    frame(true);
    CHECK(ask(UP, nullptr, cur) == 0x7777 && g_sh.n_first == 2);
    frame(true), frame(true);
    CHECK(ask(UP, nullptr, nullptr) >> 12 == 1); /* no current picture: the game's answer */
    frame(true), frame(true);
    CHECK(((uint64_t(*)(uint64_t))(uintptr_t)slot(6))(UP) >> 12 == 1); /* another caller */
    frame(true), frame(true);
    CHECK(((ask_t)(uintptr_t)(g_mem + 0x36f83f8))(other, cur, nullptr) == 0x1000); /* another object */
    frame(true);
    CHECK(g_copies == 0);
    frame(false);
    CHECK(ask(UP, cur, nullptr) >> 12 == 1); /* the last frame's TAA ran */

    /* Focus: the first frame drops the old history, the next ones keep theirs */
    frame(true), frame(true), apply(UP, false, 1);
    CHECK(g_fov_seen == 1e30f);
    apply(UP, false, 1);
    CHECK(g_fov_seen == 50.f);
    frame(true), apply(other, false, 1), apply(other, false, 1);
    CHECK(g_fov_seen == 50.f);

    /* another build, or another function in a slot: nothing written */
    reset(), g_gb = GB_0102, frame(true), frame(true), apply(UP, false, 1);
    CHECK(stock() && g_fov_seen == 50.f);
    reset();
    const uint64_t page = MV_VT_FALLBACK & ~0x3fffull;
    mprotect((void *)(uintptr_t)page, 0x4000, 3), W64(MV_VT_FALLBACK + 128, 0x1111);
    mprotect((void *)(uintptr_t)page, 0x4000, 1);
    frame(true), frame(true);
    CHECK(slot(6) == GAME_BASE + 0x61f9080 && slot(16) == 0x1111);

    printf("skip_hist: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
