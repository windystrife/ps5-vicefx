"""game_build_check.py - every fixed address the sources pass through GB(..) has a place in each build's table.

Reads the sources only (no eboot). An argument is a number, a #define or a sum of them; what is only known at run time (a
row of a table: tools/build_addrs.py lists those tables, build_gen.py names the ones without a place) is counted. A game
address used without GB() is found too: "GAME_BASE + x" in the module, "base + 0x.." or "base + VA_.." in the loader.
Run: python -I native/tools/tests/game_build_check.py"""
import glob
import os
import re
import sys

TOP = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
TABLE = os.path.join(TOP, "native", "one", "game_build_0103.h")
# asked only where the code checks first: on 01.002.001 only, or gb_has()
CHECKED = {"GP_ALTS": (0xA722AF, 0xA724CD)}
# not the game's addresses: the payload's own image, sizes
OK_BARE = ("CM_REGION_BYTES", "REG_HOOK2_OFF", "STG_IMG_LOADER_OFF",
           # skip_hist.inc: 01.003.001's own addresses, used on that build only and compared with the slots first
           "SH_0103_VIEW", "SH_0103_COPY", "SH_0103_VIEW_RET", "SH_0103_PAUSE",
           # qssr.inc: the same, on that build only
           "QS_0103_REC_BODY", "QS_0103_GUARD", "QS_0103_GOT_SIZE", "QS_0103_GOT_RUN", "QS_0103_PRO", "QS_0103_EXPOSURE",
           "QS_0103_LOD", "QS_0103_MASK_SLOT", "QS_0103_A", "QS_0103_A_INDEX")


def sources():
    out = {}
    for d in ("one", "m2r", "m3b2", "m3b3", "m3b3/fsr4", "auto"):
        for e in ("c", "h", "inc", "cpp"):
            for p in glob.glob(os.path.join(TOP, "native", d, "*." + e)):
                if os.path.getsize(p) < 2 << 20:
                    s = open(p, encoding="utf-8", errors="replace").read()
                    out[os.path.relpath(p, TOP).replace("\\", "/")] = re.sub(
                        r"/\*.*?\*/|//[^\n]*", lambda m: "\n" * m.group().count("\n") or " ", s, flags=re.S)
    return out


def value(expr, defs, depth=0):
    """the number, or None"""
    if depth > 12:
        return None
    e = re.sub(r"\b(0x[0-9a-fA-F]+|\d+)(?:ull|ul|u)\b", r"\1", expr, flags=re.I)

    def sub(m):
        v = value(defs[m.group()], defs, depth + 1) if m.group() in defs else None
        return "?" if v is None else str(v)
    e = re.sub(r"\b[A-Za-z_]\w*\b(?!\s*\()", lambda m: m.group() if m.group().startswith("0x") else sub(m), e)
    return eval(e, {"__builtins__": {}}) if re.fullmatch(r"[0-9a-fA-Fx+\-*() ]+", e) else None


def main():
    src = sources()
    defs = {}
    for s in src.values():
        for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+(\S.*?)[ \t]*$", s, re.M):
            defs.setdefault(m.group(1), m.group(2))
    bare = []
    for p, s in src.items():
        if (p.startswith(("native/m2r/", "native/m3b2/")) and not p.endswith("m2inj.c")) or p.endswith("peekbuf.c"):
            continue  # old probes, not in the payload
        inside = p.startswith("native/m3b3/") and not p.endswith("m3b3c.c")
        for n, ln in enumerate(s.split("\n"), 1):
            for m in re.finditer(r"\bGAME_BASE \+ (?!GB\()(\w+)|\bbase \+ (0x[0-9a-fA-F]{5,}|\w*VA_\w+)", ln):
                if not (inside and m.group(2)) and (m.group(1) or m.group(2)) not in OK_BARE and "static_assert" not in ln and "GAME_BASE + 0x10000000" not in ln:
                    bare.append("%s:%d: %s" % (p, n, m.group()))
    for b in bare:
        print("FAIL a game address without GB():", b)
    if not os.path.isfile(TABLE):
        print("game_build_check: no other build's table in this tree; %d addresses without GB()" % len(bare))
        return 1 if bare else 0
    t = open(TABLE, encoding="utf-8").read()
    head, ranges = t.split("GB_0103_RANGES[]")[0], t.split("GB_0103_RANGES[]")[1].split("};")[0]
    pairs = {int(a, 16) for a in re.findall(r"^    \{(0x[0-9a-f]+)u, 0x[0-9a-f]+u\}", head.split("GB_0103_MAP[]")[1], re.M)}
    pieces = [(int(a, 16), int(b, 16)) for a, b in re.findall(r"\{(0x[0-9a-f]+)u, (0x[0-9a-f]+)u,", ranges)]
    seen, later, bad = {}, set(), 0
    for p, s in src.items():
        if p.endswith("game_build.h"):
            continue
        for m in re.finditer(r"\bGB\(", s):
            i, d = m.end(), 1
            while d:
                d += {"(": 1, ")": -1}.get(s[i], 0)
                i += 1
            a = s[m.end():i - 1].strip()
            v = value(a, defs)
            if v is None:
                later.add(a)
            elif v not in seen:
                seen[v] = (a, "%s:%d" % (p, s.count("\n", 0, m.start()) + 1))
    for v, (a, where) in sorted(seen.items()):
        if v not in pairs and not any(lo <= v < hi for lo, hi in pieces) and not any(v in c for c in CHECKED.values()):
            bad += 1
            print("FAIL %s: GB(%s) = %#x has no place on the other build" % (where, a, v))
    print("game_build_check: %d fixed addresses, %d without a place; %d known at run time only: %s; %d without GB()" % (
        len(seen), bad, len(later), ", ".join(sorted(later)), len(bare)))
    return 1 if bad or bare else 0


sys.exit(main())
