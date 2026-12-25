/* game_build.h - the game builds this payload knows, picked at run time (the loader: gb_pick in game_pick.inc; the
 * module: gb_in_game). Every address in the sources stays the one of 01.002.001; GB(x) gives its place in the running
 * build. On 01.002.001 GB(x) is x, so that build runs exactly as before.
 *
 *   build 0   PPSA38500 01.002.001
 *   build 1   PPSA01547 and PPSA38500 01.003.001 (one eboot, byte for byte): game_build_0103.h, made by
 *             native/tools/build_gen.py. That file is PRIVATE; without it (a public tree) only build 0 is known.
 *
 * Our own places (the text padding, the text tables, the shared page) move as whole pieces, so cave.inc, vp_room.h and
 * the lists they read stay in 01.002.001's addresses on every build; only a read or a write goes through GB().
 * An address with no known place gives GB_NONE + x's low bits: nothing is mapped there, so the loader's read fails and
 * the part says so. The module must ask gb_has() first where a part can be missing. Pure C and C++, host-tested. */
#ifndef GAME_BUILD_H
#define GAME_BUILD_H
#include <stdint.h>
#include <string.h>

struct gb_pair { uint32_t was, now; };
struct gb_range { uint32_t lo, hi, now; };
struct gb_region { uint32_t was, now, len; uint64_t fnv; };
struct gb_fix { uint32_t was; uint8_t b[4]; };
struct gb_mark { uint32_t va; uint8_t b[16]; };
#ifndef GB_HAVE_0103
#if defined(__has_include)
#if __has_include("game_build_0103.h")
#define GB_HAVE_0103 1
#endif
#endif
#endif
#ifndef GB_HAVE_0103
#define GB_HAVE_0103 0
#endif
#if GB_HAVE_0103
#include "game_build_0103.h"
#endif

enum { GB_0102 = 0, GB_0103 = 1, GB_COUNT = 1 + GB_HAVE_0103 };
#define GB_NONE 0xfff00000u
#define GB_IS_NONE(va) ((va) >= GB_NONE)

/* the title ids; the version is the build's (the code decides, not the id) */
#define GB_NTITLES 2
static const char GB_TITLES[GB_NTITLES][10] = {"PPSA38500", "PPSA01547"};
static const char *const GB_VERSIONS[2] = {"01.002.001", "01.003.001"};
#define GB_KNOWN_TEXT "PPSA38500 01.002.001" /* for the log; + GB_KNOWN_MORE */
#if GB_HAVE_0103
#define GB_KNOWN_MORE ", PPSA38500 01.003.001, PPSA01547 01.003.001"
#else
#define GB_KNOWN_MORE ""
#endif

/* one of each for the whole program (three C files of the loader share them) */
__attribute__((weak)) int g_gb;           /* the running build */
__attribute__((weak)) int g_gb_title;     /* the running title: an index of GB_TITLES */
__attribute__((weak)) uint32_t g_gb_miss; /* the last address asked for that has no place in the running build */

static inline int gb_title_index(const char *s) {
    for (int i = 0; i < GB_NTITLES; i++)
        if (memcmp(s, GB_TITLES[i], 9) == 0)
            return i;
    return -1;
}
static inline const char *gb_title(void) { return GB_TITLES[g_gb_title]; }
static inline const char *gb_version(void) { return GB_VERSIONS[g_gb]; }
/* the memory baseline's label (seriess.inc, gfxset.inc: one file, written by the module, read by the loader): a baseline
 * of another build does not count. 01.002.001's keeps the text the files already hold */
static inline const char *gb_kbase_label(void) { return g_gb == GB_0102 ? "PPSA38500 01.002.003" : gb_version(); }

/* a call, not a copy at each of the module's 160 uses: inlined it cost 47 KiB of the module's region (12-23) */
#define GB_CALL static __attribute__((noinline, unused))
GB_CALL uint32_t gb_va_in(int build, uint32_t was) {
    if (build == GB_0102)
        return was;
#if GB_HAVE_0103
    if (build == GB_0103) {
        uint32_t a = 0, b = (uint32_t)(sizeof(GB_0103_MAP) / sizeof(GB_0103_MAP[0]));
        while (a < b) {
            const uint32_t m = (a + b) / 2u;
            if (GB_0103_MAP[m].was < was)
                a = m + 1u;
            else
                b = m;
        }
        if (a < sizeof(GB_0103_MAP) / sizeof(GB_0103_MAP[0]) && GB_0103_MAP[a].was == was)
            return GB_0103_MAP[a].now;
        for (uint32_t i = 0; i < sizeof(GB_0103_RANGES) / sizeof(GB_0103_RANGES[0]); i++)
            if (was >= GB_0103_RANGES[i].lo && was < GB_0103_RANGES[i].hi)
                return GB_0103_RANGES[i].now + (was - GB_0103_RANGES[i].lo);
    }
#endif
    return GB_NONE | (was & 0xfffu);
}
GB_CALL uint32_t gb_va(uint32_t was) {
    const uint32_t now = gb_va_in(g_gb, was);
    if (GB_IS_NONE(now))
        g_gb_miss = was;
    return now;
}
#define GB(was) gb_va(was)
static inline int gb_has(uint32_t was) { return !GB_IS_NONE(gb_va_in(g_gb, was)); }

/* the other way, only for our own places (another patch's line in the running game's padding): the 01.002.001 address,
 * or GB_NONE when the address is in none of them */
static inline uint32_t gb_pad_was(uint32_t now) {
    if (g_gb == GB_0102)
        return now;
#if GB_HAVE_0103
    if (g_gb == GB_0103)
        for (uint32_t i = 0; i < sizeof(GB_0103_RANGES) / sizeof(GB_0103_RANGES[0]); i++)
            if (now >= GB_0103_RANGES[i].now && now - GB_0103_RANGES[i].now < GB_0103_RANGES[i].hi - GB_0103_RANGES[i].lo)
                return GB_0103_RANGES[i].lo + (now - GB_0103_RANGES[i].now);
#endif
    return GB_NONE | (now & 0xfffu);
}

/* the running build's bytes of a place whose 01.002.001 bytes are src[0, len): the same instructions, their relative
 * operands this build's. 0 = the code is another here (never write to it) */
GB_CALL int gb_orig(uint8_t *dst, uint32_t was, const uint8_t *src, uint32_t len) {
    memcpy(dst, src, len);
#if GB_HAVE_0103
    if (g_gb == GB_0103) {
        for (uint32_t i = 0; GB_0103_BAD[i]; i++)
            if (GB_0103_BAD[i] == was)
                return 0;
        for (uint32_t i = 0; i < sizeof(GB_0103_FIX) / sizeof(GB_0103_FIX[0]); i++)
            if (GB_0103_FIX[i].was >= was && GB_0103_FIX[i].was + 4u <= was + len)
                memcpy(dst + (GB_0103_FIX[i].was - was), GB_0103_FIX[i].b, 4);
    }
#endif
    return gb_has(was);
}
static inline int gb_same(const uint8_t *cur, uint32_t was, const uint8_t *src, uint32_t len) {
    uint8_t want[64];
    return len <= sizeof(want) && gb_orig(want, was, src, len) && memcmp(cur, want, len) == 0;
}

/* the module, inside the game: the program parameters' mark ("ORBI" at +8) sits at another address in each build; both
 * addresses are readable data in both. -1 = neither */
#define GB_PARAM_0102 0xa3ed980u
static inline int gb_in_game(uint64_t game_base) {
    if (memcmp((const void *)(uintptr_t)(game_base + GB_PARAM_0102 + 8u), "ORBI", 4) == 0)
        return GB_0102;
#if GB_HAVE_0103
    if (memcmp((const void *)(uintptr_t)(game_base + GB_0103_PARAM + 8u), "ORBI", 4) == 0)
        return GB_0103;
#endif
    return -1;
}

/* the same from the system's own answer (issue #33): p = sceKernelGetProcParam(), where the game's program parameters
 * are in memory. Some consoles load the game elsewhere at every launch, so 0x400000 may be mapped to nothing. The game
 * starts on a 16 KiB page and the parameters sit at another place in their page in each build: p alone gives the build
 * and *base, and only p is read. -1 = none of them (*base is left alone) */
#define GB_PAGE 0x4000u
static inline int gb_from_param(uint64_t p, uint64_t *base) {
    if (!p || memcmp((const void *)(uintptr_t)(p + 8u), "ORBI", 4) != 0)
        return -1;
    if (p > GB_PARAM_0102 && (p - GB_PARAM_0102) % GB_PAGE == 0) {
        *base = p - GB_PARAM_0102;
        return GB_0102;
    }
#if GB_HAVE_0103
    if (p > GB_0103_PARAM && (p - GB_0103_PARAM) % GB_PAGE == 0) {
        *base = p - GB_0103_PARAM;
        return GB_0103;
    }
#endif
    return -1;
}
#endif
