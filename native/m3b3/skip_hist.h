/* skip_hist.h - the game's TAA history while "Game TAA under FSR4 = SKIP" leaves it unwritten. Host-tested
 * (tests/skip_hist_test.cpp); mvview.inc sets the hooks and calls it.
 *
 * SKIP turns the TAA's dispatches into NOPs, so the two history images keep whatever they held. The game still reads them:
 *   - paused (menu, map, weapon wheel): it does not run the upscaler, slot 16 copies the last history over the picture
 *   - an effect that blends the last frame (adrenaline): it asks slot 6 for the last history before this frame's upscaler
 *   - a third pass (Focus): the TAA runs for real, on that old history
 * and an old picture shows. Here the picture is copied into the history, by the game's own copy, on the frames that need it:
 *   - the last normal frame before a pause: the game thread's flag is up before the render thread takes it over
 *     (measured on 01.003.001: 6 of 6 pauses, one normal frame in between), and every frame an effect asked for the last one
 *   - the first paused frame, when the flag was missed. Only then: the picture's memory can already be in use for
 *     something else there, which showed as stripes while the map opened
 *   - an effect's first frame has no saved picture yet: it gets the current one's view
 *   - Focus: the last field of view is made impossible, and the game drops its history as on a camera cut
 * Every other frame costs one look at a flag. All calls come from the game's render thread. */
#pragma once
#include <stdint.h>
#include <string.h>

#define SH_SLOT_VIEW 6u  /* the last history's view */
#define SH_SLOT_COPY 16u /* paused: the last history over the picture */

/* the upscaler object */
#define SH_UP_PIC 0x58u      /* the picture, */
#define SH_UP_PIC2 0x88u     /* or this one when it is set */
#define SH_UP_MODE 0x9cu     /* 0 = picture and history are the same kind of image: a plain copy */
#define SH_UP_FOV 0xa0u      /* the last frame's field of view */
#define SH_UP_CUR 0x1d0u     /* byte: the history this frame writes */
#define SH_UP_LAST 0x1d1u    /* byte: the one the last frame wrote */
#define SH_UP_HIST 0x278u    /* the two histories */
#define SH_UP_BYTES 0x2b8u   /* all the copy reads lies below */
#define SH_IN_EXTRA 0x60u    /* the inputs, byte: 1 = the extra pass (Focus) */
#define SH_PAUSE_GAME 0x10u  /* the pause object, byte: the game thread's flag */
/* the frame code around its slot-6 call: the current picture, from where the return address lies */
#define SH_FRAME_PIC 0x338u
#define SH_FRAME_PIC2 0x308u

typedef void (*sh_copy_t)(uint64_t up);

struct sh_state
{
    uint64_t up;         /* the upscaler this is for; 0 = the hooks are not in, nothing here does anything */
    sh_copy_t copy;      /* the game's slot 16 */
    uint64_t pause_ptr;  /* where the game keeps the pause object's address */
    uint64_t view_ret;   /* the return address of the one slot-6 call whose frame is known */
    uint64_t last;       /* the skipped frames before the last upscaled one */
    uint64_t saved;      /* their number at our last copy */
    uint64_t dropped;    /* and at the last history made invalid for the extra pass */
    bool wanted;         /* an effect asked for the last history in this frame */
    uint32_t n_early, n_late, n_first; /* copies in time, on a paused frame, effects' first frames */
};

static inline uint64_t sh_u64(uint64_t a)
{
    uint64_t v;
    memcpy(&v, (const void *)(uintptr_t)a, 8);
    return v;
}
static inline uint8_t sh_u8(uint64_t a) { return *(const volatile uint8_t *)(uintptr_t)a; }

/* picture -> history h: the game's own copy on a stand-in object with the two images swapped */
static inline bool sh_save(struct sh_state *s, uint64_t up, uint32_t h, uint64_t skips)
{
    uint32_t mode;
    memcpy(&mode, (const void *)(uintptr_t)(up + SH_UP_MODE), 4);
    if (h > 1u || mode != 0u)
        return false;
    const uint64_t hist = sh_u64(up + SH_UP_HIST + 8u * h);
    const uint64_t pic2 = sh_u64(up + SH_UP_PIC2);
    const uint64_t pic = pic2 ? pic2 : sh_u64(up + SH_UP_PIC);
    if (!hist || !pic)
        return false;
    alignas(16) uint8_t swapped[SH_UP_BYTES] = {};
    memcpy(swapped + SH_UP_PIC2, &hist, 8);
    memcpy(swapped + SH_UP_HIST, &pic, 8);
    s->saved = skips;
    s->copy((uint64_t)(uintptr_t)swapped);
    return true;
}

/* before the game's upscaler records. skips = frames skipped so far */
static inline void sh_before(struct sh_state *s, uint64_t up, uint64_t in, uint64_t skips)
{
    s->last = skips;
    if (!skips || !s->up || up != s->up || sh_u8(in + SH_IN_EXTRA) != 1u || skips == s->dropped)
        return;
    s->dropped = skips; /* once: this frame's TAA writes a right one */
    const float none = 1e30f;
    memcpy((void *)(uintptr_t)(up + SH_UP_FOV), &none, 4); /* the game puts the right value back itself */
}

/* after everything of this frame's upscaler is recorded */
static inline void sh_after(struct sh_state *s, uint64_t up, uint64_t skips)
{
    if (!s->up)
        return;
    const bool wanted = s->wanted;
    s->wanted = false;
    if (skips == s->last || up != s->up)
        return; /* this frame's TAA ran: its history is right */
    if (!wanted)
    {
        const uint64_t p = sh_u64(s->pause_ptr);
        if (!p || !sh_u8(p + SH_PAUSE_GAME))
            return;
    }
    if (sh_save(s, up, sh_u8(up + SH_UP_CUR), skips))
        s->n_early++;
}

/* the last frame was skipped and its picture not saved */
static inline bool sh_stale(const struct sh_state *s, uint64_t skips) { return skips != s->last && skips != s->saved; }

/* slot 16, before the game's own copy */
static inline void sh_paused(struct sh_state *s, uint64_t up, uint64_t skips)
{
    if (up == s->up && sh_stale(s, skips) && sh_save(s, up, sh_u8(up + SH_UP_LAST), skips))
        s->n_late++;
}

/* slot 6: the view to answer with, 0 = the game's own answer. at = where the caller's return address lies */
static inline uint64_t sh_view(struct sh_state *s, uint64_t up, uint64_t at, uint64_t skips)
{
    if (up != s->up)
        return 0;
    s->wanted = true;
    if (!sh_stale(s, skips) || sh_u64(at) != s->view_ret)
        return 0;
    uint64_t v = sh_u64(at + SH_FRAME_PIC);
    if (!v)
        v = sh_u64(at + SH_FRAME_PIC2);
    if (v)
        v = sh_u64(v + 8u);
    if (v)
        v = sh_u64(v + 0x28u);
    if (v)
        s->n_first++;
    return v;
}
