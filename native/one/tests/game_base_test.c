/* Host test of game_base.h: the loader's write of the game's address into the module's relocated image. */
#include <stdio.h>
#include <stdlib.h>
#include "../game_base.h"

static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)

int main(void) {
    enum { LEN = 0x10000 };
    static uint8_t img[LEN], was[LEN];
    const struct game_base_block b = {{GAME_BASE_MARK0, GAME_BASE_MARK1}, GAME_BASE_USUAL};
    /* bases seen on a 14.23 console and the usual one */
    static const uint64_t bases[] = {GAME_BASE_USUAL, 0x4c9e0000, 0x552f8000, 0x23950000, 0x119d8000};
    static const uint64_t places[] = {0, 0x7f0, 0x8008, LEN - sizeof(b)};
    CHECK(memcmp(b.mark, "VFXGAMEBASE-0001", 16) == 0);
    for (unsigned p = 0; p < sizeof(places) / sizeof(places[0]); p++)
        for (unsigned i = 0; i < sizeof(bases) / sizeof(bases[0]); i++) {
            for (unsigned k = 0; k < LEN; k++)
                img[k] = (uint8_t)(k * 31u + (k >> 8));
            memcpy(img + places[p], &b, sizeof(b));
            memcpy(was, img, LEN);
            CHECK(game_base_put(img, LEN, bases[i]) == 1);
            CHECK(memcmp(img + places[p] + 16, &bases[i], 8) == 0);
            memcpy(img + places[p] + 16, &b.base, 8); /* nothing else changed */
            CHECK(memcmp(img, was, LEN) == 0);
        }
    /* no block (an older module): refused, untouched */
    memset(img, 0, LEN);
    memcpy(was, img, LEN);
    CHECK(game_base_put(img, LEN, 0x4c9e0000) == 0 && memcmp(img, was, LEN) == 0);
    /* half a mark, and a block cut off by the end */
    memcpy(img + 64, b.mark, 8);
    memcpy(img + LEN - 16, b.mark, 16);
    memcpy(was, img, LEN);
    CHECK(game_base_put(img, LEN, 0x4c9e0000) == 0 && memcmp(img, was, LEN) == 0);
    /* two blocks: which one the module reads is not known */
    memset(img, 0, LEN);
    memcpy(img + 128, &b, sizeof(b)), memcpy(img + 256, &b, sizeof(b));
    memcpy(was, img, LEN);
    CHECK(game_base_put(img, LEN, 0x4c9e0000) == 0 && memcmp(img, was, LEN) == 0);
    CHECK(game_base_put(img, 8, 0x4c9e0000) == 0);
    if (g_bad)
        printf("%d checks failed\n", g_bad);
    else
        printf("PASS: the game's address goes into the module's block and nowhere else\n");
    return g_bad != 0;
}
