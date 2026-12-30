/* qssr.h - QSSR, the base PS5's own upscaler library, as one more pick of the Upscaler row: the parts without the console
 * (host-tested: tests/qssr_test.cpp). qssr.inc calls them on the game's render thread.
 *
 * How it goes in: the game still has PSSR's recorder, unused on a base PS5. Behind its "is this a Pro" question it needs an
 * upscaler view, the frame's inputs and two library entries (words needed, record). The view is filled from the game TAA's
 * own one, and the two entries are ours while we record: they call the library with the frame the recorder made. The TAA
 * records first, as always; then QSSR records into the same picture, and the TAA's dispatches become NOPs. On any doubt
 * they stay, and the TAA's picture shows.
 *
 * The frame setup, the library's structures and the checks on a frame come from VI.QSSR (Clippy95, GPL-3.0,
 * github.com/Clippy95/VI.QSSR).
 *
 * The exposure: the game stores each frame divided by a scale A, made new by a compute pass for every frame, up to a stop
 * and more apart from one to the next. Left to measure the brightness by itself the library lags behind that, and the
 * picture flashes. picture x A x r is the same light in every frame (r: the texel at the inputs' +0x30, as wf_a.h has it),
 * so the library is given A as its exposure and 1 / r as the pre-exposure. A is only right on the GPU's side, so the
 * command processor copies it, right in front of the library's work. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ---- the library (libScePsmlMfsr2b.prx; the player's own copy, nothing of it is here) */
struct qs_need { uint64_t bytes, align, count; };
struct qs_region { uint64_t phys, bytes; };
struct qs_shared { uint64_t zero; const qs_region *regions; uint64_t count; uint16_t w, h; uint32_t pad; };
struct qs_params { uint64_t zero, shared; const qs_region *regions; uint64_t count; const char *label; uint16_t w, h; uint32_t flags; };
struct qs_frame { const uint32_t *tex[6]; uint32_t c[15]; uint32_t sharp; };
static_assert(sizeof(qs_shared) == 32 && sizeof(qs_params) == 48 && offsetof(qs_frame, sharp) == 108, "the library's structures");
/* tex: the picture, colour, motion, depth, exposure, reactive mask */
#define QS_C_PRE 0       /* float: the pre-exposure */
#define QS_C_CUT 13      /* its low byte: the history starts new */
#define QS_C_FLAGS 14
#define QS_F_MEASURE 2u  /* the library measures the brightness itself */
#define QS_F_SHARPEN 8u

/* its eight functions stand 16 bytes apart in this order; the three with a name tell where, and must agree */
struct qs_api
{
    int (*init)(void);
    int (*shared_size)(qs_need *, const qs_shared *);
    int (*shared_create)(uint64_t *, const qs_shared *);
    int (*shared_release)(uint64_t);
    int (*context_size)(qs_need *, const qs_params *);
    int (*context_create)(uint64_t *, const qs_params *);
    int (*context_release)(uint64_t);
    int (*dispatch)(uint64_t, uint64_t *, const qs_frame *);
};
static_assert(sizeof(qs_api) == 64, "eight functions");
struct qs_name { uint32_t index; const char *name; };
static const qs_name QS_NAMES[3] = {
    {0, "_ZN3sce4Psml6Mfsr2b4initEv"},
    {1, "_ZN3sce4Psml6Mfsr2b33getSharedResourcesInitRequirementEPNS0_5Mfsr230SharedResourcesInitRequirementEPKNS2_29SharedResourcesInitParametersE"},
    {4, "_ZN3sce4Psml6Mfsr2b25getContextInitRequirementEPNS0_5Mfsr222ContextInitRequirementEPKNS2_21ContextInitParametersE"}};
static inline bool qs_bind(const uint64_t at[3], qs_api *api)
{
    const uint64_t first = at[0];
    if (!first || (first & 15u))
        return false;
    for (int i = 1; i < 3; i++)
        if (at[i] != first + 16u * QS_NAMES[i].index)
            return false;
    uint64_t f[8];
    for (uint32_t i = 0; i < 8; i++)
        f[i] = first + 16u * i;
    memcpy(api, f, sizeof(f));
    return true;
}

/* ---- why a frame was left to the TAA */
enum
{
    QS_OK = 0,
    QS_NO_CONTEXT,  /* the recorder came with another context */
    QS_NO_IMAGE,    /* one of the four images is missing, or is the picture itself */
    QS_SIZE,        /* an image of another size than the view says */
    QS_FORMAT,      /* picture or colour not RGBA16F */
    QS_COMPRESSED,  /* the picture has compression data the library would not keep right */
    QS_REFUSED,     /* the library returned an error */
    QS_WORDS,       /* it wrote no words, or too many */
    QS_PRO,         /* the game says this is a Pro, or does not know yet */
    QS_VIEW,        /* a render size outside 480 lines .. the output's */
    QS_MASKS,       /* the frame wants the masks, and there is no slot or image for them */
    QS_NCAUSES
};
static const char *const QS_WHY[QS_NCAUSES] = {"-", "another context", "an image is missing", "an image's size", "an image's format",
                                               "a compressed picture", "refused by the library", "the library's words",
                                               "not a base PS5", "the render size", "no room for the masks"};

static inline uint32_t qs_tex_w(const uint32_t *t) { return ((t[1] >> 30) | ((t[2] & 4095u) << 2)) + 1u; }
static inline uint32_t qs_tex_h(const uint32_t *t) { return ((t[2] >> 14) & 16383u) + 1u; }
static inline uint32_t qs_tex_fmt(const uint32_t *t) { return (t[1] >> 20) & 511u; }
/* the frame as the game's recorder made it, before the library gets it */
static inline int qs_check(const qs_frame *f, uint32_t vw, uint32_t vh, uint32_t ow, uint32_t oh)
{
    for (int i = 0; i < 4; i++)
        if (!f->tex[i] || !f->tex[i][0] || (i && f->tex[i][0] == f->tex[0][0]))
            return QS_NO_IMAGE;
    for (int i = 0; i < 4; i++)
    {
        if (qs_tex_w(f->tex[i]) != (i ? vw : ow) || qs_tex_h(f->tex[i]) != (i ? vh : oh))
            return QS_SIZE;
        if (i < 2 && qs_tex_fmt(f->tex[i]) != 71u)
            return QS_FORMAT;
    }
    return f->tex[0][6] || f->tex[0][7] ? QS_COMPRESSED : QS_OK;
}

/* ---- the upscaler's view: 680 bytes. The game TAA's one (up), and the one PSSR's recorder reads (made here) */
#define QS_VIEW_BYTES 680u
struct qs_view_in
{
    uint64_t dest, context;
    uint32_t lod;       /* the game's own two words beside its texture bias */
    uint8_t lod_mode;
    uint16_t mask_slot;
    bool keep;          /* our last frame was the frame before this one: the history goes on */
};
static inline uint32_t qs_u32(const void *p, uint32_t at)
{
    uint32_t v;
    memcpy(&v, (const uint8_t *)p + at, 4);
    return v;
}
static inline uint64_t qs_u64(const void *p, uint32_t at)
{
    uint64_t v;
    memcpy(&v, (const uint8_t *)p + at, 8);
    return v;
}
static inline void qs_put32(void *p, uint32_t at, uint32_t v) { memcpy((uint8_t *)p + at, &v, 4); }
static inline void qs_put64(void *p, uint32_t at, uint64_t v) { memcpy((uint8_t *)p + at, &v, 8); }
#define QS_UP_RENDER 0x44u /* render w, h, output w, h */
#define QS_UP_FOCUS 0x98u  /* byte: the extra pass of the game's Focus */
#define QS_IN_CUT 0x3du    /* the inputs, byte: a camera cut */
#define QS_IN_MASKS 0x60u  /* byte: the frame wants the masks too (SH_IN_EXTRA) */
static inline int qs_view(uint8_t v[QS_VIEW_BYTES], const void *up, const void *in, const qs_view_in *x)
{
    memset(v, 0, QS_VIEW_BYTES);
    qs_put64(v, 88, x->dest);
    qs_put64(v, 144, x->context);
    for (uint32_t i = 0; i < 2; i++) /* the camera's offset: the TAA has it as (+2, -2), PSSR as (-2, +2) */
    {
        const uint32_t j = qs_u32(up, 248 + 4 * i) ^ 0x80000000u;
        qs_put32(v, 224 + 8 * i, j);
        qs_put32(v, 228 + 8 * i, j);
    }
    qs_put32(v, 264, x->keep ? 1u : 0u);
    for (uint32_t i = 0; i < 4; i++)
        qs_put32(v, 272 + 4 * i, qs_u32(up, QS_UP_RENDER + 4 * i));
    qs_put32(v, 288, 3u);
    qs_put32(v, 292, x->lod);
    v[300] = x->lod_mode;
    if (((const uint8_t *)in)[QS_IN_MASKS] != 1u)
        return QS_OK;
    if (!x->mask_slot || !qs_u64(in, 112) || !qs_u64(in, 136))
        return QS_MASKS;
    v[332] = 1;
    qs_put32(v, 560, x->mask_slot);
    qs_put32(v, 444, 3u);
    for (uint32_t i = 0; i < 5; i++)
        qs_put64(v, 496 + 8 * i, qs_u64(up, 328 + 8 * i));
    for (uint32_t i = 0; i < 2; i++)
        qs_put32(v, 428 + 4 * i, qs_u32(up, 268 + 4 * i) ? qs_u32(up, 260 + 4 * i) : 0xffffffffu);
    return QS_OK;
}

/* ---- the exposure */
static inline bool qs_r_ok(float r) { return r > 1e-7f && r < 1e7f; } /* false on NaN */
/* the pre-exposure 1 / r, eased over a few frames; at once after a gap or a cut */
static inline float qs_pre(float last, float r, bool at_once)
{
    const float want = 1.0f / r;
    return at_once || !(last > 0.0f) ? want : last + (want - last) * 0.25f;
}
#define QS_COPY_WORDS 7u
/* 16 bytes by the command processor, through L2, and it waits for them (DMA_DATA; driver/ps5vk_private.h has the fields) */
static inline void qs_copy16(uint32_t w[QS_COPY_WORDS], uint64_t from, uint64_t to)
{
    w[0] = 0xc0055000u;
    w[1] = 0xe0300000u;
    w[2] = (uint32_t)from;
    w[3] = (uint32_t)(from >> 32);
    w[4] = (uint32_t)to;
    w[5] = (uint32_t)(to >> 32);
    w[6] = 16u;
}
/* a 1 x 1 linear RGBA32F image at a (256-byte aligned) */
static inline void qs_texel(uint32_t d[8], uint64_t a)
{
    memset(d, 0, 32);
    d[0] = (uint32_t)(a >> 8);
    d[1] = (uint32_t)(a >> 40) | 77u << 20;
    d[3] = 0x90000facu;
    d[5] = 0x700000u;
}
/* the image behind a descriptor, 0 = not that kind */
static inline uint64_t qs_texel_at(const uint32_t d[8])
{
    return qs_tex_fmt(d) != 77u || d[2] || (d[1] >> 30) ? 0u : (uint64_t)d[0] << 8 | (uint64_t)(d[1] & 255u) << 40;
}

/* ---- the TAA's words of this frame (fsr4_f4_pm4.h has walked them): may its dispatches go? The plain two, and the third
 * one of a frame with masks, which our recorder made as well */
static inline bool qs_taa_may_go(const f4_taa_rec *t, uint32_t vw, uint32_t vh, uint32_t ow, uint32_t oh, bool masks)
{
    if (!f4q_first_two_ok(t, vw, vh, ow, oh))
        return false;
    return t->ndisp == 2u || (masks && t->ndisp == 3u && ((t->disp_h[2] >> 8) & 0xffu) == 0x15u && t->disp_w[2][2] == 1u);
}
static inline void qs_taa_off(uint32_t *w, const f4_taa_rec *t)
{
    for (uint32_t d = 0; d < t->ndisp; d++)
        w[t->disp_at[d]] = (t->disp_h[d] & 0x3fff0000u) | 0xc0001000u; /* a NOP of the same length */
}
/* the dispatches in the library's words; 0 = none, or not packets */
static inline uint32_t qs_dispatches(const uint32_t *p, const uint32_t *end)
{
    uint32_t n = 0;
    while (p < end)
    {
        const uint32_t h = *p, len = ((h >> 16) & 0x3fffu) + 2u;
        if (h == F4_NOP1 || h >> 30 == 2u)
        {
            p++;
            continue;
        }
        if (h >> 30 != 3u || len > (size_t)(end - p))
            return 0;
        n += ((h >> 8) & 255u) == 0x15u && len == 5u && p[1] && p[2] && p[3];
        p += len;
    }
    return n;
}
/* the outputs there is a context for */
static inline bool qs_output_ok(uint32_t w, uint32_t h) { return (w == 3840u && h == 2160u) || (w == 2560u && h == 1440u); }
