/* menu_preview.cpp - run the in-game menu's console code (menu_draw.h) on a PC: one frame in the display buffers'
 * layout (3840 x 2176, 64KB_R_X tiles) through md_render + md_convert + md_copy_frame, as show() does on the console.
 * menu_preview.py builds and drives it (PNG in, PNG out, SDR and HDR).
 *   menu_preview <sel> <hdr 0|1> <values, one digit an item in IT_* order> <frame-in.raw> <frame-out.raw> [page 0-17]
 *                [output the game runs at: 0 1440p, 1 4K; default: the Output row's value]
 *                [the render the game launched with: 0 1440p, 1 1080p, -1 no Render resolution row; default 0]
 *                (the output first, then the launch render)
 * Pages: 0 main, 1 tuning, 2 game patches, 3 your XML patches with sample entries (the console builds it from the
 * payload's list, menu.inc), 4 the same page with no patches found, 5 upscaling (the menu's page 4: Upscaler digit 0 OFF
 * greys the Render resolution row, 1 GAME TAA), 6..10 the trainer's TRAINER, PLAYER, WEAPONS, VEHICLE and WORLD pages
 * (menu_tr.h md_build_tr_page from a sample: READY, in a vehicle, God mode, Run speed +10% and Infinite ammo ON, a saved
 * place in slot 1). The Preset row lists the four built-in presets and
 * a sample of the players' own; its digit past them shows CUSTOM.
 * The VI-Patch page (the menu's pages 18 / 19, menu_draw.h md_vp_build) from a sample list of VI-Patch v1.9.5's
 * entries (vipatch_rows.h's names, the design's cave ranges; nothing of VI-Patch's file): 11 the hub, 12 Camera &
 * controls, 13 Characters, 14 Gore, 15 Picture, 16 Built in, 17 the hub with no VI-Patch file (vp_view's own numbers:
 * these less 5). The sample: Untested
 * entries SHOW, First person, No camera shake and Ultrawide 21:9 applied at this launch, Dismemberment 50% picked
 * since; MD_VP_HIDE=1: Untested entries HIDE, only No camera shake picked. Every help line of every VI-Patch view
 * goes through the fit check.
 * The raw frames are linear (row-major) 3840 x 2176 texels of 4 bytes, in the display format. */
#include <chrono>
#include <fcntl.h>
#include <stdlib.h>

#include "menu_draw.h"

#define FW 3840u
#define FH 2176u

/* page 3's first row (menu.inc mx_build_rows: the VI-Patch page's way in) */
static md_vp g_pvp;
static void xml_vp_row(md_item &it)
{
    static const char *const NONE[4] = {"", "", "", ""};
    it.icon = "✦", it.label = "VI-Patch", it.nvals = 0, it.help = md_vp_entry_help(g_pvp), it.info = false;
    it.greyed = false;
    for (int j = 0; j < MD_MAX_VALS; j++)
        it.vals[j] = j < 4 ? NONE[j] : "";
}
/* the VI-Patch page's sample list, as the payload writes ps5-fg-vp-list.txt (user_patches.inc up_write_vp_list) */
static bool g_pvp_hide = false;
static bool vp_sample_on(const char *name, void *)
{
    static const char *const ON[] = {"vp-nocamerashake", "vp-firstperson", "vp-uw-219", "vp-untested"};
    for (size_t k = 0; k < sizeof(ON) / sizeof(ON[0]); k++)
        if (strcmp(name, ON[k]) == 0)
            return !g_pvp_hide || k == 0;
    return false;
}
static void vp_samples(bool file)
{
    static const struct
    {
        const char *slot, *cave;
    } CAVE[] = {
        {"firstperson", "8f692e0:156"},
        {"noclothing", "8f69580:378,8f69800:893,8f6a000:501,8f6a39e:88,8f6ae00:109"},
        {"char-mandy", "8f69700:233,8f6ac00:286,8f69b80:1127"},
        {"char-vicky", "8f69700:233,8f6ac00:286,8f69b80:1127"},
        {"uw-219", "8f6a220:76"},
        {"uw-329", "8f6a220:76"},
        {"freecam", "8f6b000:945"},
        {"gyroaim", "8f6a600:512,8f6a800:308,8f6bc00:458"},
        {"nobloom", "8f6bf00:90"},
        {"dism-25", "8f6ab60:59"},
        {"dism-50", "8f6ab60:59"},
        {"dism-100", "8f6ab60:59"},
        {"nocriminalprofile", "8f6aba0:26"},
    };
    static char text[8192];
    g_pvp_hide = getenv("MD_VP_HIDE") != nullptr;
    size_t o = (size_t)snprintf(text, sizeof(text), "%s#pieces\t3877\t2068\t53\t303\t36\t181\t51\n#taken\t-\n",
                                file ? "#file\tps5-fg-patches/VI-Patch.xml\t33\t33\n" : "#file\t-\t0\t0\n");
    for (int r = 0; file && r < VP_NROWS; r++)
    {
        const vp_row &w = VP_ROWS[r];
        const char *cave = "-";
        for (size_t k = 0; k < sizeof(CAVE) / sizeof(CAVE[0]); k++)
            if (strcmp(CAVE[k].slot, w.slot) == 0)
                cave = CAVE[k].cave;
        char flags[32];
        const bool x = (w.flags & VP_F_X) != 0, ss = strcmp(w.slot, "freecam") == 0 || strcmp(w.slot, "gyroaim") == 0;
        if (w.builtin)
            snprintf(flags, sizeof(flags), "B:%s", w.builtin);
        else
            snprintf(flags, sizeof(flags), "%s", x ? "X" : (w.flags & VP_F_U) ? (ss ? "U,S" : "U") : ss ? "S" : "-");
        o += (size_t)snprintf(text + o, sizeof(text) - o, "%s\t%s\t%08x\t%s\t%s\t%s%s\n", w.slot, w.builtin || x ? "na" : "off",
                              0x5a000000u + (unsigned)r, flags, cave, w.name,
                              x ? "\tthe mod sets resolution and frame rate" : "");
    }
    g_pvp.model = 2;
    md_vp_parse(g_pvp, text);
    md_vp_read_picks(g_pvp, vp_sample_on, nullptr);
    for (int i = 0; i < g_pvp.n; i++) /* the last launch applied the picks; Dismemberment 50% picked since */
    {
        if (g_pvp.e[i].pick)
            g_pvp.e[i].state = MD_VPS_APPLIED;
        if (!g_pvp_hide && strcmp(g_pvp.e[i].slot, "dism-50") == 0)
            g_pvp.e[i].pick = true;
    }
}
/* the VI-Patch view of the preview's page 6-12 (6 / 12 the hub, 7-10 a group, 11 Built in) */
static void vp_view(int arg)
{
    g_pvp.view = arg == 6 || arg == 12 ? MD_VPV_HUB : arg == 11 ? MD_VPV_BUILTIN : MD_VPV_GROUP;
    static const int G[4] = {VP_G_CAMERA, VP_G_CHARS, VP_G_GORE, VP_G_PICTURE}; /* all39e: the groups are the PC's now */
    g_pvp.group = arg >= 7 && arg <= 10 ? G[arg - 7] : VP_G_CAMERA, g_pvp.off = 0, g_pvp.refused = -1;
    md_vp_build(g_pvp, g_pvp.view == MD_VPV_HUB ? MD_VP : MD_VPG);
}
/* page 3's rows as menu.inc's mx_build_rows makes them, from a sample list */
static void xml_samples(bool empty)
{
    static const char *const ONOFF[4] = {"OFF", "ON", "", ""};
    static const char *const NA[4] = {"UNAVAILABLE", "", "", ""};
    static const char *const NONE[4] = {"", "", "", ""};
    int r = 0;
    auto row = [&](const char *icon, const char *label, int n, const char *const *vals, const char *help, bool info) {
        md_item &it = g_md_xitems[r++];
        it.icon = icon, it.label = label, it.nvals = n, it.help = help, it.info = info, it.greyed = false;
        for (int j = 0; j < MD_MAX_VALS; j++)
            it.vals[j] = j < 4 ? vals[j] : "";
    };
    xml_vp_row(g_md_xitems[r++]); /* VI-Patch › */
    if (empty)
        row("◈", g_pvp.found ? "No other XML patches" : "No XML patches found", 0, NONE,
            "Put .xml files in /data/viceFx/ps5-fg-patches/ (or use the PS\nPatch System's file), then launch the game again.",
            true);
    else
    {
        row("◈", "AP8 - Native 60 - PSSR 35% - 432p output target", 2, ONOFF,
            "From xml_prospero/PPSA38500.xml.\nApplied at this launch.", false);
        row("◈", "Full refresh (60 Hz: 60 cap, 120 Hz: uncapped)", 2, ONOFF,
            "Untested. Flip rate 0 instead of 1: caps at the screen...\nSwitched on: applies at the next launch.", false);
        row("◈", "PSSR off", 2, ONOFF,
            "From xml_prospero/PPSA38500.xml.\nNot applied at this launch: line 1 (0x9367550) would ...", false);
        row("◈", "Old camera distance", 1, NA,
            "From ps5-fg-patches/camera.xml.\nCannot be used: made for version 01.000.000 (this is ...", false);
        row("◈", "Brighter nights", 2, ONOFF, "Lifts the night ambient a little.\nOff. ON applies it at the next launch.",
            false);
        row("◈", "Motion blur off", 2, ONOFF,
            "From xml_prospero/PPSA38500.xml.\nNot applied at this launch: line 1 (0x4467792) overlaps...", false);
        row("↻", "More patches", 0, NONE, "The next patches in the list.\nCircle goes back.", false);
    }
    g_md_xcount = r;
}
/* pages 6..10: the trainer's five pages as the worker builds them (trainer.inc tr_poll), from a sample state; returns
 * the page's row values as menu.inc's tr_row_val gives them */
static void tr_samples(int page, int *vals)
{
    tr_page_state s = {};
    s.state = TR_ST_READY, s.why = TR_WHY_READY, s.bound = TR_ALL_BOUND, s.season_ok = true, s.in_veh = 1;
    s.spawn_ok = true;
    s.clock = "14.35";
    static const char *const SLOTS[TR_NSLOTS] = {"1  -1234 5678", "2  EMPTY", "3  EMPTY", "4  EMPTY"};
    for (int k = 0; k < TR_NSLOTS; k++)
        s.slot_txt[k] = SLOTS[k], s.slot_used[k] = k == 0;
    s.hold[TR_H_GOD] = 1, s.hold[TR_H_RUN] = 2, s.hold[TR_H_AMMO] = 1;
    md_build_tr_page(s);
    int n = 0;
    (void)md_page_items(page, &n);
    for (int i = 0; i < n; i++)
    {
        const tr_rowdef *rd = tr_rowdef_of(page, i);
        vals[i] = rd && rd->hold >= 0 ? s.hold[rd->hold] : 0;
    }
}
/* pages 0-2 as menu.inc's menu_refresh builds them, with sample presets */
static void page_samples(const int *v, bool hdr, int out_now, int render_top)
{
    md_state s = {};
    for (int id = 0; id < IT_COUNT; id++)
        s.v[id] = v[id];
    s.hdr = hdr;
    static const char *const NAMES[] = {"AUTO", "QUALITY", "PERFORMANCE", "NIGHT DRIVE", "CUSTOM"};
    s.npresets = 4;
    for (int k = 0; k < 5; k++)
        s.preset_names[k] = NAMES[k];
    static const char *const HELP[] = {
        "Recommended for this PS5 Pro and its 120 Hz screen:\nSets 40→120 · MOTION · sharp LOW · blur OFF",
        "The best picture: MOTION, sharper, the cinema grade:\nSets 40→120 · MOTION · sharp MED · color CINEMA · blur OFF",
        "The most GPU headroom: FSR3, no sharpening:\nSets 40→120 · FSR3 · sharp OFF · blur OFF",
        "Yours, from /data/viceFx/ps5-fg-presets/night-drive.txt:\nSets FSR3 · sharp MED · color CINEMA",
        "Your own mix. Left / right picks a preset (presets\nleave the overlay, skip intro and XML patches alone)."};
    const int p = v[IT_PRESET] >= 0 && v[IT_PRESET] <= 4 ? v[IT_PRESET] : 4;
    s.preset_help = HELP[p];
    s.save_help = "Saves these settings as a .txt file in /data/viceFx/ps5-fg-\npresets/: it joins the Preset row. Share it with others.";
    s.out_now = out_now >= 0 ? out_now : v[IT_OUTPUT];
    s.render_top = render_top;
    s.pro = getenv("MD_PRO") != nullptr;         /* MD_PRO=1: a PS5 Pro (the Upscaling page's first row) */
    s.pro_taa = getenv("MD_PRO_TAA") != nullptr; /* MD_PRO_TAA=1: launched in the Pro's TAA mode */
    s.render_off = !(v[IT_UPSCALER] == UPS_TAA || v[IT_UPSCALER] == UPS_FSR4 || v[IT_UPSCALER] == UPS_FSR4FULL || v[IT_UPSCALER] == UPS_QSSR); /* the Render resolution row greyed while the Upscaler is OFF */
    s.out_off = !(v[IT_UPSCALER] == UPS_TAA || v[IT_UPSCALER] == UPS_FSR4 || v[IT_UPSCALER] == UPS_FSR4FULL || v[IT_UPSCALER] == UPS_QSSR); /* the Output row greyed while the Upscaler is OFF */
    s.ups_stuck = false;
    /* the Upscaling rows' live help (menu.inc menu_ups_helps builds it from the sizes running now): samples */
    if (v[IT_UPSCALER] == UPS_TAA || v[IT_UPSCALER] == UPS_FSR4 || v[IT_UPSCALER] == UPS_FSR4FULL || v[IT_UPSCALER] == UPS_QSSR)
    {
        /* "Now:" follows the Render and Output rows' values */
        static const char *const RENDER[3] = {"2560x1440", "1920x1080", "1280x720"};
        static char ups[128], ren[128];
        const char *r = RENDER[v[IT_RENDER] >= 0 && v[IT_RENDER] <= 2 ? v[IT_RENDER] : 1];
        const char *o = v[IT_OUTPUT] == 1 ? "3840x2160" : "2560x1440";
        snprintf(ups, sizeof(ups), "The game’s own TAA upscales from the render below.\nNow: %s → %s.", r, o);
        snprintf(ren, sizeof(ren), "Below the output: more fps, a softer picture.\nNow: %s → %s.", r, o);
        s.ups_help = ups;
        s.render_help = ren;
    }
    else if (v[IT_UPSCALER] == UPS_OFF)
    {
        s.ups_help = "The game’s upscaler as shipped, nothing changed in it.\nNow: 2560x1440, no upscaling.";
        s.render_help = "Below the output: more fps, a softer picture.\nNow: 2560x1440, no upscaling.";
    }
    /* MD_UPS_HELP="line 1|line 2": a live help text (menu.inc menu_ups_helps) to check and look at */
    static char env_help[256];
    if (const char *e = getenv("MD_UPS_HELP"))
    {
        snprintf(env_help, sizeof(env_help), "%s", e);
        for (char *c = env_help; *c; c++)
            if (*c == '|')
                *c = '\n';
        s.ups_help = env_help;
        s.ups_greyed = getenv("MD_UPS_GREYED") != nullptr;
    }
    s.f4fg_now = getenv("MD_F4FG_NOW") != nullptr; /* F4i/F4j: MOTION runs beside FSR4 (the Mode row's FG names) */
    s.f5_x3 = s.f4fg_now && getenv("MD_F5_X3") != nullptr; /* F5: on the x3 layout (the first slot is 40→120) */
    /* F6g: MD_F4FG_MULT=2..4 - what the Frame gen row shows while ON (menu.inc: the status line's gens + 1) */
    s.f4fg_mult = s.f4fg_now && getenv("MD_F4FG_MULT") ? atoi(getenv("MD_F4FG_MULT")) : 0;
    /* F4n: MD_OUT_YIELD=1..4 - Frame gen giving way to Output 4K (1 can, 2 stopping, 3 done, 4 failed: row greyed) */
    if (const char *e = getenv("MD_OUT_YIELD"))
    {
        s.out_yield = atoi(e);
        s.f4fg_yield = s.out_yield >= 2 && v[IT_F4FG] >= 1;
        if (s.out_yield == 4)
            s.out_off = true, s.out_off_help = MD_OUT_YIELD_HELP[2];
    }
    s.rcas_f4 = v[IT_UPSCALER] == UPS_FSR4 || v[IT_UPSCALER] == UPS_FSR4FULL; /* F4l: as menu.inc */
    s.f4s_gen = getenv("MD_F4S_GEN") ? atoi(getenv("MD_F4S_GEN")) : 0; /* F4s step 4: FSR3's state (F4S_MS_*) */
    md_build_pages(s);
}

static double ms_since(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
static size_t buf_offset(uint32_t x, uint32_t y)
{
    return ((size_t)(y >> 7) * MD_BUF_TPR + (x >> 7)) * 65536u + (g_md_dx[x & 127] ^ g_md_dy[y & 127]);
}

int main(int argc, char **argv)
{
    if (argc < 6)
    {
        fprintf(stderr, "usage: %s <sel> <hdr> <values> <in.raw> <out.raw>\n", argv[0]);
        return 2;
    }
    md_init_tiling();
    if (const char *pack = getenv("MD_LANG")) /* a language pack (lang/zh-Hans.bin): the menu in it */
    {
        const int fd = open(pack, O_RDONLY);
        const char *const bad = fd < 0 ? "not there" : lang_read(fd, g_lang);
        if (bad)
        {
            fprintf(stderr, "%s: %s\n", pack, bad);
            return 2;
        }
        close(fd);
        g_lang_on = 1;
    }
    md_view v = {};
    v.sel = atoi(argv[1]);
    v.hdr = atoi(argv[2]) != 0;
    v.page = argc > 6 ? atoi(argv[6]) : 0;
    const int arg = v.page;
    const bool trainer = arg >= 6 && arg <= 10;
    const bool windyfilm = arg == 18; /* WINDYFILM (wf_menu.h): film 59, strength 100 %, LUT EI +2 - the names from
                                       * $WF_LUTS/films.json when given, else a sample list */
    if (trainer)
        v.page = MD_TR + (arg - 6);
    /* the VI-Patch views: 11..17 here, VI-Patch's own numbering below (6 hub .. 12 hub with no file) */
    const int arg_page = arg >= 11 && arg <= 17 ? arg - 5 : trainer ? -1 : arg;
    vp_samples(arg_page != 12);
    xml_samples(v.page == 4);
    if (v.page == 4)
        v.page = 3;
    else if (v.page == 5)
        v.page = 4;
    else if (arg_page >= 6 && arg_page <= 12)
        v.page = arg_page == 6 || arg_page == 12 ? MD_VP : MD_VPG;
    int ival[IT_COUNT] = {};
    for (int i = 0; i < IT_COUNT && argv[3][i]; i++)
        ival[i] = argv[3][i] - '0';
    page_samples(ival, v.hdr, argc > 7 ? atoi(argv[7]) : -1, argc > 8 ? atoi(argv[8]) : 0);
    int count = 0;
    (void)md_page_items(v.page, &count);
    for (int i = 0; i < count && !trainer; i++)
        v.vals[i] = v.page == 3 ? (i == 1 || i == 5) : ival[g_md_rowid[v.page][i]];
    if (trainer)
        tr_samples(v.page, v.vals);
    if (windyfilm)
    {
        static wf_page g = {0, {}, -1, false, WF_STR_DEF, WF_CON_DEF, WF_HDR_DEF, 0, 0, 0, "", ""};
        static char js[32768];
        const char *luts = getenv("WF_LUTS");
        char path[512];
        snprintf(path, sizeof(path), "%s/films.json", luts ? luts : "");
        FILE *jf = luts ? fopen(path, "rb") : nullptr;
        const size_t got = jf ? fread(js, 1, sizeof(js), jf) : 0;
        if (jf)
            fclose(jf);
        g.n = got ? wf_list_parse(js, got, g.e, WF_ID_MAX) : 0;
        for (; g.n < 72; g.n++) /* the sample list */
        {
            g.e[g.n].id = g.n + 1;
            snprintf(g.e[g.n].name, sizeof(g.e[g.n].name), "%s %d", g.n + 1 == 59 ? "Cine Natural" : "Film", g.n + 1);
        }
        wf_set(g, 59, 100, 2);
        md_build_wf_page(g);
        v.page = MD_WF;
        for (int i = 0; i < MD_MAX_ITEMS; i++) /* by the row's id (wf_menu.h wf_row_id) */
            v.vals[i] = wf_row_val(g, wf_row_id(MD_WF, i));
    }
    v.real_fps = 40, v.gen_fps = 80;

    /* the help lines must fit between the panel's margins: every item's, every value's */
    auto check = [](const char *what, int i, const char *h) {
        while (h && *h)
        {
            const float w = md_text_w(MF_HELP, h, 0.f);
            if (w > MD_W - 2 * MD_L)
                printf("WARN: %s %d help line is %.0f px wide (room: %d): %.40s...\n", what, i, w, MD_W - 2 * MD_L, h);
            while (*h && *h != '\n')
                h++;
            if (*h)
                h++;
        }
    };
    for (int i = 0; i < IT_COUNT; i++)
        check("item", i, MD_IT[i].help);
    for (int i = 0; i < 6; i++)
        check("mode", i, MD_MODE_HELP[i]);
    for (int i = 0; i < 4; i++)
    {
        if (i < 3) /* MOTION / LSFG / FSR3 (the hybrid is gone) */
            check("generator", i, MD_GEN_HELP[i]);
        check("hud", i, MD_HUD_HELP[i]), check("output", i, MD_OUT_HELP[i / 2][i % 2]);
    }
    for (int i = 0; i < UPS_COUNT; i++)
        check("upscaler", i, MD_UPS_HELP[i]);
    check("upscaler stuck", 0, MD_UPS_STUCK_HELP);
    check("render off", 0, MD_RENDER_OFF_HELP);
    check("output off", 0, MD_OUT_OFF_HELP);
    check("output no live", 0, MD_OUT_NOLIVE_HELP);
    for (int i = 0; i < 3; i++)
        check("output yield", i, MD_OUT_YIELD_HELP[i]); /* F4n */
    check("frame gen yield", 0, MD_F4FG_YIELD_HELP);
    for (int i = 0; i < 6; i++)
        check("mode with frame gen", i, MD_MODE_FG_HELP[i]);
    for (int i = 0; i < 4; i++)
        check("frame gen", i, MD_F4FG_HELP[i / 2][i % 2]);
    for (int i = 0; i < 2; i++)
        check("frame gen x3", i, MD_F5_X3_HELP[i]); /* F5 */
    check("mode 40->120 with x3", 0, MD_F5_MODE_HELP);
    for (int i = 0; i < 4; i++)
        check("frame gen x4", i, MD_F5_X4_HELP[i]); /* F5d */
    check("mode unlock with x4", 0, MD_F5_X4_UNLOCK_HELP);
    check("output x3 / x4", 0, MD_OUT_X34_HELP);
#if G6_FSR4_F4
    check("sharpness fsr4", 0, MD_RCAS_F4_HELP); /* F4l */
    check("sharpness greyed", 0, MD_RCAS_F4_OFF_HELP);
    for (int i = 0; i < F4S_MS_COUNT; i++) /* F4s step 4: the Generator row beside FSR4 */
        check("generator fsr3 f4", i, MD_GEN_F4_FSR3_HELP[i]);
    check("generator motion f4", 0, MD_GEN_F4_MOTION_HELP);
    check("generator lsfg f4", 0, MD_GEN_F4_LSFG_HELP);
    check("generator off f4", 0, MD_GEN_F4_OFF_HELP);
#endif
    for (int page = 0; page < MD_PAGES; page++)
    {
        int n = 0;
        const md_item *items = md_page_items(page, &n);
        for (int i = 0; i < n; i++)
            check(page == 3 ? "xml row" : "row", i, items[i].help);
    }
    /* the VI-Patch page: every view's rows (a list's every screen), then the one asked for again */
    for (int a = 6; a <= 11; a++)
    {
        vp_view(a);
        for (int screen = 0; screen < 3; screen++)
        {
            for (int i = 0; i < g_md_xcount; i++)
                check("vi-patch row", a * 100 + i, g_md_xitems[i].help);
            if (g_md_xcount < 1 || g_md_vprow[g_md_xcount - 1].kind != MD_VPR_MORE)
                break;
            int fov = 0, tp, ts;
            md_vp_press(g_pvp, MD_VPG, g_md_xcount - 1, 1, &fov, &tp, &ts);
        }
    }
    check("vi-patch page 3 row", 0, md_vp_entry_help(g_pvp));
    if (arg_page >= 6 && arg_page <= 12)
    {
        if (arg_page == 12)
            vp_samples(false);
        vp_view(arg_page);
        for (int i = 0; i < g_md_xcount; i++)
            v.vals[i] = g_md_vprow[i].val;
    }
    else if (v.page == 3)
        xml_samples(arg_page == 4);

    const size_t bytes = (size_t)FW * FH * 4u;
    uint8_t *lin = (uint8_t *)malloc(bytes);
    uint8_t *src = (uint8_t *)aligned_alloc(64, bytes), *dst = (uint8_t *)aligned_alloc(64, bytes);
    uint16_t *cv = (uint16_t *)aligned_alloc(64, (size_t)MD_W * MD_H * 8u);
    uint32_t *col = (uint32_t *)aligned_alloc(64, (size_t)MD_TILES * MD_TILE_TEXELS * 4u);
    uint8_t *alpha = (uint8_t *)aligned_alloc(64, (size_t)MD_TILES * MD_TILE_TEXELS);
    FILE *f = fopen(argv[4], "rb");
    if (!f || fread(lin, 1, bytes, f) != bytes)
    {
        fprintf(stderr, "cannot read %s\n", argv[4]);
        return 1;
    }
    fclose(f);
    for (uint32_t y = 0; y < FH; y++)
        for (uint32_t x = 0; x < FW; x++)
            memcpy(src + buf_offset(x, y), lin + ((size_t)y * FW + x) * 4u, 4);

    auto t0 = std::chrono::steady_clock::now();
    md_render(cv, v);
    const double t_render = ms_since(t0);
    t0 = std::chrono::steady_clock::now();
    md_convert(cv, col, alpha, v.hdr);
    const double t_convert = ms_since(t0);
    /* the stats overlay, with sample readings. F4z: MD_BAR=1 / MD_BAR=2 draw the OnionHEN-look bar at the top / bottom
     * centre instead of the corner overlay (THIET-KE-F4Z 7.2's sample; MD_BAR_WORST=1: the widest values) */
    const int bar = getenv("MD_BAR") ? atoi(getenv("MD_BAR")) : 0;
    uint16_t *scv = (uint16_t *)aligned_alloc(64, (size_t)MB_W * MB_H * 8u);
    uint32_t *scol = (uint32_t *)aligned_alloc(64, (size_t)MB_TW * MD_TILE_TEXELS * 4u);
    uint8_t *salpha = (uint8_t *)aligned_alloc(64, (size_t)MB_TW * MD_TILE_TEXELS);
    md_stats_view sv = {40, 120, 63, 71, 47, 2230, 38, 186};
    t0 = std::chrono::steady_clock::now();
    md_layer sly = {MS_TX0, MS_TY0, MS_TW, MS_TH, scol, salpha, v.hdr};
    if (bar)
    {
        const bool worst = getenv("MD_BAR_WORST") != nullptr;
        sv.real_fps = 35, sv.total_fps = 50, sv.cpu_c = 66, sv.cpu_pct = 26, sv.gpu_c = 48, sv.gpu_mhz = 2230;
        sv.fan_pct = 55, sv.power_w = 222;
        sv.f4 = true, sv.fg_on = true, sv.real_x100 = 3460, sv.frame_x100 = 4950;
        sv.fg_eng = 3, sv.fg_gens = 1; /* FG LSFG X2 */
        sv.ups = 2, sv.ul = 0, sv.rin_w = 1920, sv.rin_h = 1080, sv.rout_w = 2560, sv.rout_h = 1440;
        sv.draws = 2572, sv.dapx = 0, sv.prims = 1143000, sv.papx = 0, sv.hdr = v.hdr ? 1 : 0;
        if (worst)
        {
            sv.cpu_c = sv.gpu_c = 100, sv.cpu_pct = sv.fan_pct = 100, sv.gpu_mhz = 2230, sv.power_w = 288;
            sv.real_x100 = 11994, sv.frame_x100 = 23988, sv.draws = 12572, sv.dapx = 12, sv.ul = 2;
            sv.prims = 3999995000ll, sv.papx = 12; /* "~4000.00M": rstat_pm4.h RS_PRIMS_CAP */
            sv.rin_w = 1708, sv.rin_h = 1067, sv.rout_w = 3840, sv.rout_h = 2400;
            sv.fg_eng = 1, sv.fg_gens = 3; /* FG MOTION X4 */
        }
        sv.bottom = bar == 2;
        const int rows = md_render_bar(scv, sv);
        md_convert(scv, scol, salpha, v.hdr, MB_W, MB_H);
        sly = md_layer{MB_TX0, bar == 2 ? MB_TY_BOTTOM : MB_TY_TOP, MB_TW, 1u, scol, salpha, v.hdr};
        printf("stats bar: %d row(s), ", rows);
    }
    else
    {
        md_render_stats(scv, sv);
        md_convert(scv, scol, salpha, v.hdr, MS_W, MS_H);
    }
    printf("stats overlay: render + convert %.1f ms\n", ms_since(t0));
    const md_layer ly[2] = {{MD_TX0, MD_TY0, MD_TW, MD_TH, col, alpha, v.hdr}, sly};
    md_copy_frame(dst, src, bytes, nullptr, 0); /* warm-up: the buffers' first touch */
    double t_copy = 1e9, t_plain = 1e9;
    for (int rep = 0; rep < 5; rep++)
    {
        t0 = std::chrono::steady_clock::now();
        md_copy_frame(dst, src, bytes, nullptr, 0); /* without the menu: every tile copied */
        const double p = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        md_copy_frame(dst, src, bytes, ly, 2);
        const double m = ms_since(t0);
        t_plain = p < t_plain ? p : t_plain;
        t_copy = m < t_copy ? m : t_copy;
    }
    printf("render %.1f ms, convert %.1f ms, frame copy with the menu %.2f ms (plain copy %.2f ms)\n", t_render,
           t_convert, t_copy, t_plain);

    for (uint32_t y = 0; y < FH; y++)
        for (uint32_t x = 0; x < FW; x++)
            memcpy(lin + ((size_t)y * FW + x) * 4u, dst + buf_offset(x, y), 4);
    f = fopen(argv[5], "wb");
    if (!f || fwrite(lin, 1, bytes, f) != bytes)
    {
        fprintf(stderr, "cannot write %s\n", argv[5]);
        return 1;
    }
    fclose(f);
    return 0;
}
