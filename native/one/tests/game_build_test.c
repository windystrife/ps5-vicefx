/* game_build_test.c - the table of game builds (game_build.h) and the pick at launch (game_pick.inc) on made-up memory:
 * 01.002.001 keeps every address, the other build's table is in order and its places go both ways, and a game neither
 * of them is refused with its reason. Built twice: with and without the private table (GB_HAVE_0103=0, a public tree).
 *   GB_ELF_0102=<eboot> GB_ELF_0103=<eboot>: the same on the real files (decrypted, never in the tree). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include "../game_build.h"

static int g_n, g_bad;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        g_n++;                                                                                                         \
        if (!(c)) {                                                                                                    \
            g_bad++;                                                                                                   \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

/* the game's memory from the outside: an array, or an ELF file's segments */
#define MEM_LEN 0xF000000u
static uint8_t *g_mem;
static int g_closed;
static char g_log[4096];
static int rd(pid_t pid, uintptr_t at, void *dst, size_t n) {
    (void)pid;
    if (g_closed || at + n > MEM_LEN)
        return -1;
    memcpy(dst, g_mem + at, n);
    return 0;
}
static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const size_t l = strlen(g_log);
    vsnprintf(g_log + l, sizeof(g_log) - l, fmt, ap);
    va_end(ap);
}
#include "../game_pick.inc"

static void clear(void) {
    munmap(g_mem, MEM_LEN);
    g_mem = mmap(NULL, MEM_LEN, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    g_log[0] = 0, g_closed = 0;
}
static void stub(uint32_t at, uint32_t slot) {
    const uint32_t d = slot - (at + 6u);
    g_mem[at] = 0xff, g_mem[at + 1] = 0x25;
    memcpy(g_mem + at + 2, &d, 4);
}
static void game(int b) {
    stub(gb_va_in(b, 0x8f678e0u), gb_va_in(b, 0xa3eaa28u));
    stub(gb_va_in(b, 0x8f69210u), gb_va_in(b, 0xa3eb6c0u));
}
static int pick_all(pid_t pid) { /* as m2inj's poll asks */
    int r = 0;
    for (int i = 0; i < 2 * GB_PICK_TRIES && !(r = gb_pick(pid, 0)); i++)
        ;
    return r;
}
static int load_elf(const char *path) { /* PT_LOAD and PT_SCE_RELRO */
    FILE *f = fopen(path, "rb");
    uint8_t eh[64], ph[56];
    uint64_t at, w[6];
    uint16_t n;
    if (!f || fread(eh, 1, 64, f) != 64)
        return 0;
    memcpy(&at, eh + 32, 8), memcpy(&n, eh + 56, 2);
    for (int i = 0; i < n; i++) {
        uint32_t t;
        if (fseek(f, (long)(at + 56u * (unsigned)i), SEEK_SET) || fread(ph, 1, 56, f) != 56)
            return 0;
        memcpy(&t, ph, 4), memcpy(w, ph + 8, 48);
        if ((t != 1 && t != 0x61000010u) || !w[3] || w[1] + w[3] > MEM_LEN)
            continue;
        if (fseek(f, (long)w[0], SEEK_SET) || fread(g_mem + w[1], 1, w[3], f) != w[3])
            return 0;
    }
    fclose(f);
    return 1;
}

int main(void) {
    g_mem = mmap(NULL, MEM_LEN, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    clear();
    /* the titles */
    CHECK(gb_title_index("PPSA38500") == 0 && gb_title_index("PPSA01547") == 1, "the two title ids");
    CHECK(gb_title_index("PPSA38501") < 0 && gb_title_index("CUSA38500") < 0 && gb_title_index("PPSA29660") < 0, "no other");
    /* 01.002.001: nothing moves */
    static const uint32_t SOME[] = {0u, 0x1000u, 0x1050u, 0x8f678e0u, 0x9ec8f00u, 0xa34c548u, 0xe7c6000u, 0xe7c8000u, 0xfffffu};
    g_gb = GB_0102;
    for (size_t i = 0; i < sizeof(SOME) / sizeof(SOME[0]); i++)
        CHECK(GB(SOME[i]) == SOME[i] && gb_has(SOME[i]) && gb_pad_was(SOME[i]) == SOME[i], "01.002.001: %#x stays", SOME[i]);
    uint8_t b8[8] = {1, 2, 3, 4, 5, 6, 7, 8}, o8[8];
    CHECK(gb_orig(o8, 0x64b3f68u, b8, 8) && !memcmp(o8, b8, 8) && gb_same(b8, 0x64b3f68u, b8, 8), "its bytes stay");
#if GB_HAVE_0103
    const size_t nm = sizeof(GB_0103_MAP) / sizeof(GB_0103_MAP[0]), nr = sizeof(GB_0103_RANGES) / sizeof(GB_0103_RANGES[0]);
    CHECK(nm > 200 && nr == 4, "the table: %zu places, %zu pieces", nm, nr);
    g_gb = GB_0103;
    for (size_t i = 0; i < nm; i++) {
        CHECK(!i || GB_0103_MAP[i - 1].was < GB_0103_MAP[i].was, "in order at %#x (a binary search reads it)", GB_0103_MAP[i].was);
        CHECK(GB(GB_0103_MAP[i].was) == GB_0103_MAP[i].now && !GB_IS_NONE(GB_0103_MAP[i].now), "%#x found", GB_0103_MAP[i].was);
    }
    for (size_t i = 0; i < nr; i++) {
        const struct gb_range *r = &GB_0103_RANGES[i];
        CHECK(r->lo < r->hi && (r->lo & 63u) == (r->now & 63u), "piece %zu keeps its alignment", i);
        for (uint32_t a = r->lo; a < r->hi; a += 7u)
            if (GB(a) != r->now + (a - r->lo) || gb_pad_was(GB(a)) != a) {
                CHECK(0, "piece %zu at %#x: %#x and back %#x", i, a, GB(a), gb_pad_was(GB(a)));
                break;
            }
        for (size_t k = 0; k < i; k++)
            CHECK(r->now >= GB_0103_RANGES[k].now + (GB_0103_RANGES[k].hi - GB_0103_RANGES[k].lo), "pieces %zu %zu apart", k, i);
    }
    /* the shared page's end and the bss end stay in the same 16 KiB page as our words */
    CHECK((GB(0xe7c6000u) >> 14) == ((GB(0xe7c8000u) - 1u) >> 14) && (GB(0xe7c5500u) >> 14) == (GB(0xe7c6000u) >> 14) &&
              GB(0xe7c54e8u) <= GB(0xe7c5500u), "our words: the last page of the bss, after its end");
    /* an address with no place: far outside the game, told by its low bits, and remembered */
    g_gb_miss = 0;
    CHECK(!gb_has(0x123457u) && GB_IS_NONE(GB(0x123457u)) && (GB(0x123457u) & 0xfffu) == 0x457u && g_gb_miss == 0x123457u, "none");
    CHECK(GB_IS_NONE(gb_pad_was(0x123457u)), "not one of our places");
    /* an original with an operand of its own */
    const struct gb_fix *x = &GB_0103_FIX[0];
    uint8_t w[8] = {0xaa, 0, 0, 0, 0, 0xbb, 0xcc, 0xdd}, g[8];
    if (gb_has(x->was - 1u)) {
        CHECK(gb_orig(g, x->was - 1u, w, 8) && g[0] == 0xaa && !memcmp(g + 1, x->b, 4) && !memcmp(g + 5, w + 5, 3), "4 bytes changed");
        CHECK(gb_same(g, x->was - 1u, w, 8) && !gb_same(w, x->was - 1u, w, 8), "compared with them");
    }
    CHECK(!gb_orig(g, 0x123457u, w, 8), "no original for a place not found");
#endif
    /* the pick: each build by its code, whatever the title */
    for (int b = 0; b < GB_COUNT; b++)
        for (int t = 0; t < GB_NTITLES; t++) {
            clear(), game(b);
            g_gb = 99, g_gb_title = t;
            CHECK(gb_pick(100 + 10 * b + t, 0) == 1 && g_gb == b && strstr(g_log, GB_VERSIONS[b]) && strstr(g_log, GB_TITLES[t]),
                  "build %d as %s: %s", b, GB_TITLES[t], g_log);
        }
    /* not linked yet, not readable: asked again, never refused */
    clear();
    g_gb = GB_0102;
    CHECK(pick_all(200) == 0 && !g_log[0], "zeros are not a build yet");
    g_closed = 1;
    CHECK(pick_all(201) == 0 && !g_log[0], "not readable is not a build yet");
    /* another build: refused, and said once with what was seen */
    clear();
    stub(0x8f678e0u, 0xa3eaa30u), stub(0x8f69210u, 0xa3eb6c0u);
    CHECK(gb_pick(202, 0) == 0 && pick_all(202) == -1 && g_gb_refused && strstr(g_log, "does not know") &&
              strstr(g_log, GB_KNOWN_TEXT GB_KNOWN_MORE) && strstr(g_log, "ff 25"), "one stub of another build: %s", g_log);
    clear();
    memset(g_mem + 0x8f60000u, 0xcc, 0x10000);
    CHECK(pick_all(203) == -1 && g_gb == GB_0102, "other code");
    clear(), game(0);
    CHECK(gb_pick(204, 0) == 1 && !g_gb_refused, "a known game after it");
#if !GB_HAVE_0103
    CHECK(GB_COUNT == 1 && !strstr(GB_KNOWN_TEXT GB_KNOWN_MORE, "01.003"), "without the table only 01.002.001 is known");
#endif
    /* the module's own look, from the inside */
    clear();
    const uint64_t base = (uint64_t)(uintptr_t)g_mem;
    CHECK(gb_in_game(base) == -1, "the module: neither");
    memcpy(g_mem + GB_PARAM_0102 + 8u, "ORBI", 4);
    CHECK(gb_in_game(base) == GB_0102, "the module: 01.002.001");
#if GB_HAVE_0103
    clear();
    memcpy(g_mem + GB_0103_PARAM + 8u, "ORBI", 4);
    CHECK(gb_in_game((uint64_t)(uintptr_t)g_mem) == GB_0103, "the module: 01.003.001");
#endif
    /* the same from sceKernelGetProcParam's answer: build and load address, wherever the game is (issue #33) */
    {
        const uint32_t param[2] = {GB_PARAM_0102,
#if GB_HAVE_0103
                                   GB_0103_PARAM
#else
                                   0
#endif
        };
        const uint64_t b0 = ((uint64_t)(uintptr_t)g_mem + GB_PAGE - 1u) / GB_PAGE * GB_PAGE;
        uint64_t at = 1;
        CHECK(gb_from_param(0, &at) == -1 && at == 1, "no answer from the system");
        for (int b = 0; b < GB_COUNT; b++)
            for (uint32_t k = 0; k < 6; k++) { /* other load addresses, page by page */
                clear();
                const uint64_t game = b0 + k * GB_PAGE, p = game + param[b];
                at = 1;
                CHECK(gb_from_param(p, &at) == -1 && at == 1, "build %d: no mark there", b);
                memcpy((void *)(uintptr_t)(p + 8u), "ORBI", 4);
                CHECK(gb_from_param(p, &at) == b && at == game, "build %d at page %u: base %#llx", b, k, (unsigned long long)at);
            }
        clear(); /* another game version: its parameters are at another place in the page */
        at = 1;
        memcpy((void *)(uintptr_t)(b0 + GB_PARAM_0102 + 0x10u + 8u), "ORBI", 4);
        CHECK(gb_from_param(b0 + GB_PARAM_0102 + 0x10u, &at) == -1 && at == 1, "a build that is not known");
    }
    /* the real eboots */
    for (int b = 0; b < GB_COUNT; b++) {
        const char *p = getenv(b ? "GB_ELF_0103" : "GB_ELF_0102");
        if (!p)
            continue;
        clear();
        CHECK(load_elf(p), "%s could not be read", p);
        CHECK(gb_pick(300 + b, 0) == 1 && g_gb == b, "%s: build %d", p, g_gb);
        CHECK(gb_in_game((uint64_t)(uintptr_t)g_mem) == b, "%s: the module's look", p);
#if GB_HAVE_0103
        int marks = 0;
        for (int k = 0; k < 4; k++)
            marks += !memcmp(g_mem + GB_0103_MARKS[k].va, GB_0103_MARKS[k].b, 16);
        CHECK(marks == (b ? 4 : 0), "%s: %d of 01.003.001's 4 marks", p, marks);
        for (size_t k = 0; b && k < sizeof(GB_0103_FP) / sizeof(GB_0103_FP[0]); k++) {
            uint64_t h = 0xcbf29ce484222325ull;
            if (GB_0103_FP[k].was == 0x8f67550u) /* the check a backport or the PSSR patch changes: hashed as linked */
                continue;
            for (uint32_t i = 0; i < GB_0103_FP[k].len; i++)
                h = (h ^ g_mem[GB_0103_FP[k].now + i]) * 0x100000001b3ull;
            CHECK(h == GB_0103_FP[k].fnv, "%s: region %#x", p, GB_0103_FP[k].now);
        }
#endif
        printf("%s: checked\n", p);
    }
    printf("game_build_test (%d build%s): %d checks, %d failed\n", GB_COUNT, GB_COUNT > 1 ? "s" : "", g_n, g_bad);
    return g_bad != 0;
}
