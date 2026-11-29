#!/usr/bin/env python3
"""Deterministic check that documented facts match the original files (stdlib only).

  python -I tools/doc_evidence_check.py [--manifest FILE]... [--doc SUBSTR] [--quiet]

Manifests: docs/evidence/claims-*.json by default, {"version": 1, "claims": [...]}. A claim is
  {"id", "doc", "anchor", "kind", "args", "expect": {"gog": v, "he": v}[, "anchor_value": false]}
"anchor" is a literal copied from the doc: it must still be in the doc and, unless anchor_value is
false, show the expected value (or, for the pe_* kinds with a va, the cited address). Args with an
edition prefix ("he_file", "he_module") replace "file"/"module" for that edition. Kinds (k_* below):
file_size, file_sha256 (16 hex), glob_count, tex_count, tex_size, inc_count, inc_id, dat_field,
text_sections, text_lines, text_hash, text_equal, text_line_hash, pe_bytes, pe_cstr, pe_ref_str,
pe_xref (call/dword target), pe_rtti, pe_export, pe_bits, anlagen, anlagen_count,
anlagen_distinct, anlagen_group_count, anlagen_record_count, anlagen_record_str(_count),
anlagen_objectpos_count, figur, figur_count; cross-edition (GOG vs HE): x_inc_size_diffs,
x_anlagen_diff, x_anlagen_placement_diff. The original files are read at run time from
ANNO1503_GAME_DIR (GOG) and ANNO1503_HE_DIR (History Edition); the manifests hold only ids,
offsets, small numbers and short hashes, never original data.

Per claim: PASS, FAIL or UNCHECKABLE (edition dir unset). Summary per doc.
Exit 0 all checked claims pass, 1 any FAIL, 2 bad manifest (empty, malformed, unknown kind,
duplicate id), 77 ANNO1503_GAME_DIR unset (anchors are still checked; a missing anchor is 1).
"""
import argparse
import fnmatch
import glob
import hashlib
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import figuren  # noqa: E402,F401  (first, so buildings_inventory reuses this checkout's copy)
import tex  # noqa: E402
import text  # noqa: E402
import ui_layout  # noqa: E402
import units_inventory  # noqa: E402
# last: it puts a fixed checkout's tools/ first on sys.path; every sibling is imported before that
import buildings_inventory  # noqa: E402

EDITIONS = (("gog", "ANNO1503_GAME_DIR"), ("he", "ANNO1503_HE_DIR"))


class Bad(Exception):
    """A manifest error (exit 2)."""


def fpath(root, rel):
    """Case-insensitive path lookup under root (the game files mix cases; Linux CI is exact)."""
    cur = root
    for part in re.split(r"[\\/]", rel):
        p = os.path.join(cur, part)
        if not os.path.exists(p) and os.path.isdir(cur):
            low = {n.lower(): n for n in os.listdir(cur)}
            p = os.path.join(cur, low.get(part.lower(), part))
        cur = p
    if not os.path.exists(cur):
        raise FileNotFoundError(rel)
    return cur


_cache = {}


def cached(key, fn):
    if key not in _cache:
        _cache[key] = fn()
    return _cache[key]


def read(path):
    return cached(("raw", path), lambda: open(path, "rb").read())


# --- PE (32- and 64-bit) -------------------------------------------------------------------------
def pe(path):
    def load():
        b = read(path)
        if b[:2] != b"MZ":
            raise ValueError("not a PE")
        o = struct.unpack_from("<I", b, 0x3C)[0]
        if b[o:o + 4] != b"PE\0\0":
            raise ValueError("no PE signature")
        n, so = struct.unpack_from("<H", b, o + 6)[0], struct.unpack_from("<H", b, o + 20)[0]
        opt = o + 24
        magic = struct.unpack_from("<H", b, opt)[0]
        if magic == 0x10B:
            base, ddir = struct.unpack_from("<I", b, opt + 28)[0], opt + 96
        elif magic == 0x20B:
            base, ddir = struct.unpack_from("<Q", b, opt + 24)[0], opt + 112
        else:
            raise ValueError("bad optional header")
        secs = []
        for i in range(n):
            s = opt + so + 40 * i
            vs, va, rs, rp = struct.unpack_from("<IIII", b, s + 8)
            ch = struct.unpack_from("<I", b, s + 36)[0]
            secs.append(dict(name=b[s:s + 8].rstrip(b"\0").decode("latin1"), va=va, vs=vs, rs=rs,
                             rp=rp, code=bool(ch & 0x20000020)))
        exp_rva, exp_size = struct.unpack_from("<II", b, ddir)
        return dict(buf=b, base=base, secs=secs, bits=32 if magic == 0x10B else 64,
                    exp=(exp_rva, exp_size))
    return cached(("pe", path), load)


def pe_sec(p, va):
    rva = va - p["base"]
    for s in p["secs"]:
        if s["va"] <= rva < s["va"] + max(s["vs"], s["rs"]):
            return s, rva
    raise ValueError(f"{va:#x} is in no section")


def pe_read(p, va, n):
    s, rva = pe_sec(p, va)
    off = s["rp"] + rva - s["va"]
    if rva - s["va"] + n > s["rs"]:
        raise ValueError(f"{va:#x}+{n} runs past the section's file data")
    return p["buf"][off:off + n]


def pe_cstr_at(p, va):
    s, rva = pe_sec(p, va)
    off = s["rp"] + rva - s["va"]
    end = p["buf"].find(b"\0", off, s["rp"] + s["rs"])
    return p["buf"][off:end].decode("latin1")


def pe_xrefs(path):
    """Set of VAs targeted by an E8 call rel32 in a code section or by a dword (vtables, tables).
    shortcut: a linear byte scan, so a stray E8 inside another instruction can add a false target;
    a function cited only by such a byte would pass. Upgrade to a disassembler if that matters."""
    def load():
        p = pe(path)
        b, base, out = p["buf"], p["base"], set()
        lo = base + min(s["va"] for s in p["secs"])
        hi = base + max(s["va"] + s["vs"] for s in p["secs"])
        for s in p["secs"]:
            data = b[s["rp"]:s["rp"] + s["rs"]]
            if s["code"]:
                start = base + s["va"]
                i = data.find(b"\xe8")
                while i >= 0 and i + 5 <= len(data):
                    t = (start + i + 5 + struct.unpack_from("<i", data, i + 1)[0]) & 0xFFFFFFFFFFFFFFFF
                    if lo <= t < hi:
                        out.add(t)
                    i = data.find(b"\xe8", i + 1)
            if p["bits"] == 32:
                for i in range(0, len(data) - 3):
                    v = struct.unpack_from("<I", data, i)[0]
                    if lo <= v < hi:
                        out.add(v)
        return out
    return cached(("xref", path), load)


def pe_exports(p):
    rva, size = p["exp"]
    if not rva:
        return set()
    b = p["buf"]

    def off(r):
        for s in p["secs"]:
            if s["va"] <= r < s["va"] + max(s["vs"], s["rs"]):
                return s["rp"] + r - s["va"]
        raise ValueError("export rva outside sections")
    d = off(rva)
    n_names, names_rva = struct.unpack_from("<I", b, d + 24)[0], struct.unpack_from("<I", b, d + 32)[0]
    out = set()
    for i in range(n_names):
        no = off(struct.unpack_from("<I", b, off(names_rva) + 4 * i)[0])
        out.add(b[no:b.index(b"\0", no)].decode("latin1"))
    return out


# --- value readers: (edition root, args) -> value ------------------------------------------------
def k_file_size(root, a):
    return os.path.getsize(fpath(root, a["file"]))


def k_file_sha256(root, a):
    return hashlib.sha256(read(fpath(root, a["file"]))).hexdigest()[:16]


def k_glob_count(root, a):
    d = fpath(root, a.get("dir", "."))
    pat = a["pattern"].lower()
    if a.get("recursive"):
        return sum(1 for _, _, fs in os.walk(d) for f in fs if fnmatch.fnmatch(f.lower(), pat))
    return sum(1 for f in os.listdir(d) if os.path.isfile(os.path.join(d, f))
               and fnmatch.fnmatch(f.lower(), pat))


def tex_entries(root, a):
    p = fpath(root, a["file"])
    return cached(("tex", p), lambda: [e for k, e in tex.entries(read(p)) if k == "TEXTURE"])


def k_tex_count(root, a):
    return len(tex_entries(root, a))


def k_tex_size(root, a):
    es = tex_entries(root, a)
    if "index" in a:  # the n-th texture in file order ("the first texture")
        return [es[a["index"]]["width"], es[a["index"]]["height"]]
    for e in es:
        if e["id"] == a["id"]:
            return [e["width"], e["height"]]
    raise KeyError(f"texture id {a['id']} not in {a['file']}")


def inc_recs(root, a):
    p = fpath(root, a["file"])
    r = tex.access_records(read(p))
    if r is None:
        raise ValueError(f"{a['file']}: not an ACCESS .inc")
    return r


def k_inc_count(root, a):
    return len(inc_recs(root, a))


def k_inc_id(root, a):
    for name, n in inc_recs(root, a):
        if name.decode("latin1") == a["name"]:
            return n
    raise KeyError(f"ACCESS {a['name']} not in {a['file']}")


def k_dat_field(root, a):
    d = ui_layout.parse_dat_file(fpath(root, a["file"]))
    if a["field"] == "file":
        return d["file"]
    for r in d["textures"]:
        if r["access"] == a["access"]:
            v = r[a["field"]]
            return list(v) if isinstance(v, tuple) else v
    raise KeyError(f"ACCESS {a['access']} not in {a['file']}")


def texte(root, a):
    p = fpath(root, a.get("file", "Texte.dat"))

    def load():
        ls = text.lines(read(p))
        body = ls[:-1] if ls[-1][1] == b"" and ls[-1][2] is None else ls
        secs = {}
        order = []
        cur = None
        for _, t, _ in body:
            h = text.header(t)
            if h is not None:
                cur = h.decode("latin1")
                order.append(cur)
                secs.setdefault(cur, [])
            elif cur is not None:
                secs[cur].append(t)
        return order, secs
    return cached(("texte", p), load)


def section(root, a):
    order, secs = texte(root, a)
    if a["section"] not in secs:
        raise KeyError(f"section {a['section']} not in Texte.dat")
    return secs[a["section"]]


def k_text_sections(root, a):
    return len(texte(root, a)[0])


def k_text_lines(root, a):
    return len(section(root, a))


def k_text_hash(root, a):
    return text.fnv64(b"".join(t + b"\n" for t in section(root, a)))


def k_text_equal(root, a):
    s = section(root, a)
    return s[a["a"]] == s[a["b"]]


def k_text_line_hash(root, a):
    return text.fnv64(section(root, a)[a["index"]])


def module(root, a):
    return pe(fpath(root, a["module"]))


def va_of(root, a):
    """The cited address; with "rva": true it is relative to the image base (the HE x64 notes)."""
    return int(a["va"], 16) + (module(root, a)["base"] if a.get("rva") else 0)


def k_pe_bytes(root, a):
    return pe_read(module(root, a), va_of(root, a), a["n"]).hex()


def k_pe_cstr(root, a):
    return pe_cstr_at(module(root, a), va_of(root, a))


def k_pe_ref_str(root, a):
    """The C string an instruction at va loads: push imm32 (68) or mov r32, imm32 (b8..bf)."""
    p = module(root, a)
    ins = pe_read(p, va_of(root, a), 5)
    if ins[0] != 0x68 and not 0xB8 <= ins[0] <= 0xBF:
        raise ValueError(f"{a['va']}: not push/mov imm32 (byte {ins[0]:02x})")
    return pe_cstr_at(p, struct.unpack_from("<I", ins, 1)[0])


def k_pe_xref(root, a):
    p = module(root, a)
    va = va_of(root, a)
    if not pe_sec(p, va)[0]["code"]:
        return False
    return va in pe_xrefs(fpath(root, a["module"]))


def k_pe_dref(root, a):
    """A data address (vtable, table, global) that some dword or call in the module points at."""
    pe_sec(module(root, a), va_of(root, a))
    return va_of(root, a) in pe_xrefs(fpath(root, a["module"]))


def k_glob_size_sum(root, a):
    d = fpath(root, a.get("dir", "."))
    pat = a["pattern"].lower()
    return sum(os.path.getsize(os.path.join(d, f)) for f in os.listdir(d) if fnmatch.fnmatch(f.lower(), pat))


def k_figur_record_count(root, a):
    """Number of figure types that carry record a["record"]."""
    p = fpath(root, a.get("file", "FigurenHeader.dat"))
    t = cached(("figraw", p), lambda: units_inventory.read(p))
    return sum(1 for e in t.values() if a["record"] in e["records"])


def k_pe_rtti(root, a):
    b = read(fpath(root, a["module"]))
    n = a["name"].encode("latin1")
    return any(t + n + b"@@" in b for t in (b".?AV", b".?AU"))


def k_pe_export(root, a):
    return a["name"] in pe_exports(module(root, a))


def k_pe_bits(root, a):
    return module(root, a)["bits"]


def anlagen(root, a):
    p = fpath(root, a.get("file", "Anlagen.dat"))
    return cached(("anl", p), lambda: buildings_inventory.load(p))


def k_anlagen_count(root, a):
    t = anlagen(root, a)
    if "where" not in a:
        return len(t)
    (f, v), = a["where"].items()
    return sum(1 for r in t.values() if r[f] == v)


def anlagen_records(root, a):
    """id -> {record name: payload} of every ANLAGEN/ENTRY (the buildings_inventory.load walk)."""
    p = fpath(root, a.get("file", "Anlagen.dat"))

    def load():
        buf = read(p)
        top = figuren.records(buf, 16, 16 + struct.unpack_from("<I", buf, 12)[0])
        anl = next(q for n, q in top if n == "ANLAGEN")
        out = {}
        for n, q in figuren.records(anl, 0, len(anl)):
            if n == "ENTRY":
                e = figuren.entry(q)
                out[e["id"]] = dict(e["records"])
        return out
    return cached(("anlrec", p), load)


def k_anlagen_record_count(root, a):
    """Number of types that carry record a["record"]."""
    return sum(1 for r in anlagen_records(root, a).values() if a["record"] in r)


def k_anlagen_record_str(root, a):
    """First C string of record a["record"] of type a["id"] (e.g. INFRAMIN, PRODTYPE)."""
    return anlagen_records(root, a)[a["id"]][a["record"]].split(b"\0", 1)[0].decode("latin1")


def k_anlagen_record_sha256(root, a):
    """First 16 hex of the SHA-256 of record a["record"] of type a["id"] (compare records by hash)."""
    return hashlib.sha256(anlagen_records(root, a)[a["id"]][a["record"]]).hexdigest()[:16]


def k_anlagen_record_str_count(root, a):
    """Number of types whose record a["record"] starts with the C string a["value"]."""
    v = a["value"].encode("latin1")
    return sum(1 for r in anlagen_records(root, a).values()
               if a["record"] in r and r[a["record"]].split(b"\0", 1)[0] == v)


def k_anlagen_objectpos_count(root, a):
    """Number of OBJECTPOS sub-records named a["name"] over all types."""
    return sum(1 for r in anlagen_records(root, a).values() if "OBJECTPOS" in r
               for nm, _ in buildings_inventory.objectpos(r["OBJECTPOS"]) if nm == a["name"])


def k_anlagen_distinct(root, a):
    """Sorted distinct values of field a["field"] over the types matching a["where"]."""
    (f, v), = a["where"].items()
    return sorted({r[a["field"]] for r in anlagen(root, a).values() if r[f] == v})


def k_x_anlagen_diff(root, a):
    """[types in both that differ, only GOG, only HE] between GOG Anlagen.dat and an HE file,
    by buildings_inventory.diff (footprint, flags, arrows, costs, radius, crop, upkeep, goods)."""
    g = anlagen(DIRS["gog"], {"file": "Anlagen.dat"})
    _, nd, og, oo = buildings_inventory.diff(g, anlagen(root, a), {}, a.get("file", "Anlagen.dat"))
    return [nd, len(og), len(oo)]


PLACEMENT = ("ptype", "w", "h", "F", "radius", "gold", "tools", "wood", "bricks", "marble", "highmap")


def k_x_anlagen_placement_diff(root, a):
    """[types in both whose placement fields differ, only GOG, only HE] (BUILDINGSOBJECTS 6 row
    "Placement fields": PRODTYPE, footprint, flag word, radius, costs, HIGHMAP)."""
    g, h = anlagen(DIRS["gog"], {"file": "Anlagen.dat"}), anlagen(root, a)
    both = set(g) & set(h)
    return [sum(1 for i in both if any(g[i][k] != h[i][k] for k in PLACEMENT)),
            len(set(g) - set(h)), len(set(h) - set(g))]


def k_anlagen_group_count(root, a):
    """Types in buildings_inventory's PRODTYPE group a["group"] (the doc's own grouping)."""
    return sum(1 for r in anlagen(root, a).values() if buildings_inventory.group_of(r["ptype"]) == a["group"])


def k_anlagen_head_byte(root, a):
    """HEAD byte a["offset"] of type a["id"] (HEAD zero-filled to 56 bytes, as the loader does)."""
    return anlagen(root, a)[a["id"]]["head"][a["offset"]]


def k_anlagen(root, a):
    v = anlagen(root, a)[a["id"]][a["field"]]
    return v.hex() if isinstance(v, bytes) else v


def figures(root, a):
    p = fpath(root, a.get("file", "FigurenHeader.dat"))
    return cached(("fig", p), lambda: {i: units_inventory.row(i, e) for i, e in
                                        units_inventory.read(p).items()})


def k_figur_count(root, a):
    t = figures(root, a)
    if "where" not in a:
        return len(t)
    (f, v), = a["where"].items()
    return sum(1 for r in t.values() if r[f] == v)


def k_figur_distinct_count(root, a):
    """Number of distinct values of field a["field"] over all figure types."""
    return len({r[a["field"]] for r in figures(root, a).values()})


def k_x_figur_diff(root, a):
    """Sorted ids (in both editions) whose records a["records"] differ in presence or bytes."""
    g = cached(("figraw", "gog"), lambda: units_inventory.read(fpath(DIRS["gog"], "FigurenHeader.dat")))
    h = cached(("figraw", "he"), lambda: units_inventory.read(fpath(root, a.get("file", "FigurenHeader.dat"))))
    return sorted(i for i in set(g) & set(h)
                  if any(g[i]["records"].get(n) != h[i]["records"].get(n) for n in a["records"]))


def k_x_figur_ids_differ(root, a):
    """Number of figure ids that exist in only one edition."""
    g = cached(("figraw", "gog"), lambda: units_inventory.read(fpath(DIRS["gog"], "FigurenHeader.dat")))
    h = cached(("figraw", "he"), lambda: units_inventory.read(fpath(root, a.get("file", "FigurenHeader.dat"))))
    return len(set(g) ^ set(h))


def figur_gfx_set(root, a):
    """Zoom group a["group"] frame list of sprite set a.get("set", 0) of figure a["id"]."""
    p = fpath(root, a.get("file", "FigurenHeader.dat"))
    ents = cached(("figparse", p), lambda: {e["id"]: e for e in figuren.parse(read(p))[0]})
    g = ents[a["id"]]["gfx"][a.get("set", 0)]
    return next(s["frames"] for s in g["sets"] if s["group"] == a["group"])


def k_figur_frame_count(root, a):
    return len(figur_gfx_set(root, a))


def k_figur_frame_size(root, a):
    f = figur_gfx_set(root, a)[a.get("k", 0)]
    return [f["width"], f["height"]]


def k_figur(root, a):
    return figures(root, a)[a["id"]][a["field"]]


DIRS = {}  # edition -> root, set by main(); only the cross-edition x_ kinds read it


def k_x_inc_size_diffs(root, a):
    """Number of ACCESS names in both editions' .inc whose texture size differs (GOG vs HE)."""
    if not DIRS.get("gog"):
        raise OSError("x_ kinds need ANNO1503_GAME_DIR as well")
    g = {n: i for n, i in inc_recs(DIRS["gog"], a)}
    h = {n: i for n, i in inc_recs(root, a)}
    gs = {e["id"]: (e["width"], e["height"]) for e in tex_entries(DIRS["gog"], dict(a, file=a["tex"]))}
    hs = {e["id"]: (e["width"], e["height"]) for e in tex_entries(root, dict(a, file=a["tex"]))}
    return sum(1 for n in g if n in h and gs.get(g[n]) != hs.get(h[n]))


KINDS = {k[2:]: v for k, v in globals().items() if k.startswith("k_")}
VA_KINDS = {"pe_bytes", "pe_cstr", "pe_ref_str", "pe_xref", "pe_dref"}


# --- anchors -------------------------------------------------------------------------------------
def shows(anchor, v):
    """Does the anchor text show value v the way the docs write it?"""
    if isinstance(v, bool):
        return True
    if isinstance(v, int):
        s = str(v)
        grouped = re.sub(r"(?<=\d)(?=(\d{3})+$)", " ", s)
        alts = {s, grouped, grouped.replace(" ", " "), grouped.replace(" ", " "),
                grouped.replace(" ", ","), hex(v), f"0x{v:04x}"}
        return any(re.search(r"(?<![0-9A-Za-z])" + re.escape(x) + r"(?![0-9A-Za-z])", anchor)
                   for x in alts)
    if isinstance(v, list) and len(v) == 2 and all(isinstance(x, int) for x in v) and \
            re.search(rf"(?<!\d){v[0]} ?[×x] ?{v[1]}(?!\d)", anchor):
        return True  # a size, "w × h"
    if isinstance(v, list):
        return all(shows(anchor, x) for x in v)
    return str(v) in anchor


def load_manifests(paths):
    claims, ids = [], set()
    for path in paths:
        try:
            m = json.load(open(path, encoding="utf-8"))
        except (OSError, ValueError) as e:
            raise Bad(f"{path}: {e}")
        cs = m.get("claims") if isinstance(m, dict) else None
        if not isinstance(cs, list):
            raise Bad(f"{path}: no claims list")
        for c in cs:
            for f in ("id", "doc", "anchor", "kind", "args", "expect"):
                if f not in c:
                    raise Bad(f"{path}: claim {c.get('id', '?')} lacks {f}")
            if c["kind"] not in KINDS:
                raise Bad(f"{path}: claim {c['id']}: unknown kind {c['kind']}")
            if not isinstance(c["expect"], dict) or not c["expect"] or \
                    set(c["expect"]) - {e for e, _ in EDITIONS}:
                raise Bad(f"{path}: claim {c['id']}: expect must map gog/he to values")
            if c["kind"] in VA_KINDS and not re.fullmatch(r"0x[0-9a-f]+", c["args"].get("va", "")):
                raise Bad(f"{path}: claim {c['id']}: va must be lower-case 0x hex")
            if c["id"] in ids:
                raise Bad(f"{path}: duplicate claim id {c['id']}")
            ids.add(c["id"])
            claims.append(c)
    if not claims:
        raise Bad("no claims (an empty manifest is never success)")
    return claims


def doc_lines(root, doc):
    return cached(("doc", doc), lambda: open(os.path.join(root, doc), encoding="utf-8").read()
                  .split("\n"))


def anchor_line(root, c):
    """-> (line number or None, error or None)"""
    try:
        ls = doc_lines(root, c["doc"])
    except OSError:
        return None, f"doc {c['doc']} missing"
    for n, t in enumerate(ls, 1):
        if c["anchor"] in t:
            return n, None
    return None, "anchor not in doc"


def check(c, repo, dirs):
    """-> list of (status, edition, detail)."""
    n, err = anchor_line(repo, c)
    if err:
        return n, [("FAIL", "-", err)]
    a = c["args"]
    if c.get("anchor_value", True):
        if c["kind"] in VA_KINDS:
            if a["va"][2:] not in c["anchor"].lower():  # docs write 0x10009240 or 10009240
                return n, [("FAIL", "-", f"anchor does not show {a['va']}")]
        elif not any(shows(c["anchor"], v) for v in c["expect"].values()):
            return n, [("FAIL", "-", "anchor does not show the expected value")]
    out = []
    for ed, want in c["expect"].items():
        root = dirs.get(ed)
        if not root or (c["kind"].startswith("x_") and not dirs.get("gog")):
            out.append(("UNCHECKABLE", ed, "edition dir unset"))
            continue
        args = dict(a)
        for k in list(args):
            if k.startswith(ed + "_"):  # e.g. he_file, he_module override file, module
                args[k[len(ed) + 1:]] = args.pop(k)
        args = {k: v for k, v in args.items() if not k.startswith(("gog_", "he_"))}
        try:
            got = KINDS[c["kind"]](root, args)
        except (OSError, KeyError, ValueError, IndexError, struct.error, tex.Bad) as e:
            out.append(("FAIL", ed, f"source: {type(e).__name__}: {e}"))
            continue
        out.append(("PASS" if got == want else "FAIL", ed,
                    f"got={json.dumps(got)}" + ("" if got == want else f" want={json.dumps(want)}")))
    return n, out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--manifest", action="append")
    ap.add_argument("--doc", help="only claims whose doc path contains this")
    ap.add_argument("--repo", default=ROOT, help="root the doc paths are relative to")
    ap.add_argument("--quiet", action="store_true", help="print only FAIL lines and the summary")
    o = ap.parse_args(argv)
    paths = o.manifest or sorted(glob.glob(os.path.join(ROOT, "docs", "evidence", "claims-*.json")))
    try:
        claims = load_manifests(paths)
    except Bad as e:
        print(f"doc_evidence_check: {e}", file=sys.stderr)
        return 2
    if o.doc:
        claims = [c for c in claims if o.doc in c["doc"]]
    dirs = {ed: os.environ.get(var) for ed, var in EDITIONS}
    DIRS.update(dirs)
    for ed, var in EDITIONS:
        if dirs[ed] and not os.path.isdir(dirs[ed]):
            print(f"doc_evidence_check: {var}={dirs[ed]} is not a directory", file=sys.stderr)
            return 2
    per_doc, any_fail = {}, False
    for c in claims:
        n, results = check(c, o.repo, dirs)
        for st, ed, detail in results:
            per_doc.setdefault(c["doc"], {"PASS": 0, "FAIL": 0, "UNCHECKABLE": 0})[st] += 1
            any_fail |= st == "FAIL"
            if st == "FAIL" or not o.quiet:
                print(f"{st} {c['id']} {c['doc']}:{n or '?'} {c['kind']} {ed} {detail}")
    print("SUMMARY doc pass fail uncheckable")
    for d in sorted(per_doc):
        s = per_doc[d]
        print(f"SUMMARY {d} {s['PASS']} {s['FAIL']} {s['UNCHECKABLE']}")
    for ed, var in EDITIONS:
        if not dirs[ed]:
            print(f"note: {var} unset, {ed} claims are UNCHECKABLE")
    if any_fail:
        return 1
    if not dirs["gog"]:
        # The gate classes a skip by this wording (tools/test/ctest_verdict.py REQUIRED).
        print("skipping: ANNO1503_GAME_DIR not set")
        return 77
    return 0


if __name__ == "__main__":
    sys.exit(main())
