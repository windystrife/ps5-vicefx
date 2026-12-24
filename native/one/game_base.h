/* game_base.h - where the game's image is, handed from the loader to the module.
 *
 * Up to firmware 13 the eboot is always at 0x400000. From firmware 14 it is at another address on every launch, so the
 * module cannot have that address built in (issue #33: it read the wrong place in its first static initializer and the
 * game closed). The loader knows the address (kernel_dynlib_mapbase_addr) and builds the module's image itself, so it
 * writes it into this block, found by its mark, before the game reads the image. The block is plain initialised data:
 * it holds the right address before any static initializer runs. Pure C and C++, host-tested (tests/game_base_test.c). */
#ifndef GAME_BASE_H
#define GAME_BASE_H
#include <stdint.h>
#include <string.h>

#define GAME_BASE_USUAL UINT64_C(0x400000)
#define GAME_BASE_MARK0 UINT64_C(0x42454d4147584656) /* "VFXGAMEB" */
#define GAME_BASE_MARK1 UINT64_C(0x313030302d455341) /* "ASE-0001" */
struct game_base_block { uint64_t mark[2], base; };

/* the loader: put `base` into the module's block in its relocated image. 1 = written; 0 = there is no block (a module
 * from before this file) or more than one, nothing changed */
static inline int game_base_put(uint8_t *img, uint64_t len, uint64_t base) {
    const uint64_t mark[2] = {GAME_BASE_MARK0, GAME_BASE_MARK1};
    uint8_t *at = 0;
    for (uint64_t o = 0; o + sizeof(struct game_base_block) <= len; o += 8)
        if (memcmp(img + o, mark, sizeof(mark)) == 0) {
            if (at)
                return 0;
            at = img + o;
        }
    if (!at)
        return 0;
    memcpy(at + sizeof(mark), &base, sizeof(base));
    return 1;
}
#endif
