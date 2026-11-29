#!/usr/bin/env python3
"""Contract of tools/doc_evidence_check.py on synthetic files (stdlib only, no game files).

  doc_evidence_check_contract_test.py [--checker PATH] [--timeout 60]

Each case runs the checker as a child process on a temp repo (doc + manifest) and a temp game dir
(Texte.dat, a text file, a tiny PE32). Must hold:
  correct claims                     exit 0, every claim PASS
  wrong expectation                  exit 1, FAIL naming the claim id
  anchor missing from the doc        exit 1
  anchor not showing the value       exit 1
  source file missing                exit 1 (never PASS)
  empty / malformed manifest         exit 2
  unknown kind, duplicate id         exit 2
  ANNO1503_GAME_DIR unset            exit 77, no PASS line
  HE claim with ANNO1503_HE_DIR unset UNCHECKABLE, exit 0
  the repo's own manifests           load and keep their anchors (exit 77 or 0 without game files)
The same cases run against an echo stand-in that always reports PASS; it must fail the contract.
Exit 0 when the checker holds and the stand-in does not, 1 otherwise.
"""
import argparse
import json
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
DOC = "# T\n\nThe help folder has **2** pages; `Texte.dat` has 2 sections.\n" \
      "`[A]` has 3 lines, index 0 and index 2 are equal.\n" \
      "`f.txt` is 5 bytes. Function `0x10001010` (`cmp edi, 6`), called at `0x10001000`;\n" \
      "`0x10001005` pushes the string `HELLO`.\n"


def pe32():
    """MZ + PE32, base 0x10000000, one code section at RVA 0x1000 (file 0x200)."""
    code = bytearray(0x40)
    code[0:5] = b"\xe8" + struct.pack("<i", 0x1010 - 0x1005)           # call 0x10001010
    code[5:10] = b"\x68" + struct.pack("<I", 0x10001020)               # push "HELLO"
    code[0x10:0x13] = b"\x83\xff\x06"                                  # cmp edi, 6
    code[0x20:0x26] = b"HELLO\0"
    b = bytearray(0x200)
    b[0:2] = b"MZ"
    struct.pack_into("<I", b, 0x3C, 0x40)
    b[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", b, 0x44, 0x14C, 1, 0, 0, 0, 0xE0, 0x2102)
    opt = 0x58
    struct.pack_into("<H", b, opt, 0x10B)
    struct.pack_into("<I", b, opt + 28, 0x10000000)
    sec = opt + 0xE0
    b[sec:sec + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", b, sec + 8, len(code), 0x1000, len(code), 0x200)
    struct.pack_into("<I", b, sec + 36, 0x60000020)
    return bytes(b) + bytes(code)


GOOD = [
    dict(id="t-1", anchor="has **2** pages", kind="glob_count", args=dict(dir="help", pattern="*.htm"), expect=dict(gog=2)),
    dict(id="t-2", anchor="has 2 sections", kind="text_sections", args={}, expect=dict(gog=2)),
    dict(id="t-3", anchor="`[A]` has 3 lines", kind="text_lines", args=dict(section="A"), expect=dict(gog=3)),
    dict(id="t-4", anchor="index 0 and index 2 are equal", kind="text_equal", args=dict(section="A", a=0, b=2), expect=dict(gog=True)),
    dict(id="t-5", anchor="`f.txt` is 5 bytes", kind="file_size", args=dict(file="f.txt"), expect=dict(gog=5)),
    dict(id="t-6", anchor="Function `0x10001010` (`cmp edi, 6`)", kind="pe_bytes", args=dict(module="m.dll", va="0x10001010", n=3), expect=dict(gog="83ff06")),
    dict(id="t-7", anchor="Function `0x10001010`", kind="pe_xref", args=dict(module="m.dll", va="0x10001010"), expect=dict(gog=True)),
    dict(id="t-8", anchor="`0x10001005` pushes the string `HELLO`", kind="pe_ref_str", args=dict(module="m.dll", va="0x10001005"), expect=dict(gog="HELLO")),
    dict(id="t-9", anchor="Function `0x10001010` (`cmp edi, 6`)", kind="pe_bytes", args=dict(module="m.dll", va="0x1010", n=3, rva=True), expect=dict(gog="83ff06"), anchor_value=False),
]


def setup(tmp):
    repo, game = os.path.join(tmp, "repo"), os.path.join(tmp, "game")
    os.makedirs(os.path.join(repo, "docs"))
    os.makedirs(os.path.join(game, "help"))
    open(os.path.join(repo, "docs", "t.md"), "w", encoding="utf-8").write(DOC)
    for n in ("a.htm", "b.htm"):
        open(os.path.join(game, "help", n), "w").write("x")
    open(os.path.join(game, "Texte.dat"), "wb").write(b"[A]\r\nx\r\ny\r\nx\r\n[B]\r\nz\r\n")
    open(os.path.join(game, "f.txt"), "wb").write(b"12345")
    open(os.path.join(game, "m.dll"), "wb").write(pe32())
    return repo, game


def run(cmd, repo, game, claims, timeout, he=None, raw=None):
    path = os.path.join(repo, "m.json")
    with open(path, "w", encoding="utf-8") as f:
        if raw is not None:
            f.write(raw)
        else:
            json.dump({"version": 1, "claims": [dict(c, doc="docs/t.md") for c in claims]}, f)
    env = {k: v for k, v in os.environ.items() if k not in ("ANNO1503_GAME_DIR", "ANNO1503_HE_DIR")}
    if game:
        env["ANNO1503_GAME_DIR"] = game
    if he:
        env["ANNO1503_HE_DIR"] = he
    try:
        p = subprocess.run(cmd + ["--manifest", path, "--repo", repo], capture_output=True, text=True,
                           timeout=timeout, env=env)
        return p.returncode, p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        return -1, "timeout"


def check(cmd, timeout):
    errs = []
    with tempfile.TemporaryDirectory() as tmp:
        repo, game = setup(tmp)

        def case(name, ok):
            if not ok:
                errs.append(name)

        rc, out = run(cmd, repo, game, GOOD, timeout)
        case(f"correct claims exit 0 with {len(GOOD)} PASS (got {rc})",
             rc == 0 and sum(l.startswith("PASS ") for l in out.splitlines()) == len(GOOD))
        for c in GOOD:
            bad = dict(c, expect=dict(gog="wrong" if isinstance(c["expect"]["gog"], str) else 99))
            if isinstance(c["expect"]["gog"], bool):
                bad["expect"] = dict(gog=False)
            rc, out = run(cmd, repo, game, [bad], timeout)
            case(f"wrong expectation {c['id']} FAILs", rc == 1 and f"FAIL {c['id']}" in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[0], anchor="not in the doc")], timeout)
        case("missing anchor FAILs", rc == 1 and "FAIL t-1" in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[4], anchor="`f.txt` is")], timeout)
        case("anchor without the value FAILs", rc == 1 and "FAIL t-5" in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[6], anchor="called at `0x10001000`")], timeout)
        case("anchor without the address FAILs", rc == 1 and "FAIL t-7" in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[4], args=dict(file="gone.txt"))], timeout)
        case("missing source FAILs", rc == 1 and "PASS" not in out)
        rc, _ = run(cmd, repo, game, [], timeout, raw='{"version": 1, "claims": []}')
        case("empty manifest exit 2", rc == 2)
        rc, _ = run(cmd, repo, game, [], timeout, raw="{not json")
        case("malformed manifest exit 2", rc == 2)
        rc, _ = run(cmd, repo, game, [dict(GOOD[0], kind="no_such_kind")], timeout)
        case("unknown kind exit 2", rc == 2)
        rc, _ = run(cmd, repo, game, [GOOD[0], GOOD[0]], timeout)
        case("duplicate id exit 2", rc == 2)
        rc, out = run(cmd, repo, None, GOOD, timeout)
        case("no game dir exit 77 without PASS", rc == 77 and "PASS " not in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[1], expect=dict(gog=2, he=2))], timeout)
        case("HE claim without HE dir is UNCHECKABLE", rc == 0 and "UNCHECKABLE t-2" in out)
        rc, out = run(cmd, repo, game, [dict(GOOD[1], expect=dict(gog=2, he=2))], timeout, he=game)
        case("HE claim with HE dir PASSes", rc == 0 and out.count("PASS t-2") == 2)
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--checker", default=os.path.join(HERE, "doc_evidence_check.py"))
    ap.add_argument("--timeout", type=float, default=60.0)
    a = ap.parse_args()
    py = [sys.executable, "-I"]
    errs = check(py + [a.checker], a.timeout)
    with tempfile.TemporaryDirectory() as tmp:
        echo = os.path.join(tmp, "echo.py")
        open(echo, "w").write("print('PASS t-1 docs/t.md:1 x gog got=1')\n")
        if not check(py + [echo], a.timeout):
            errs.append("an echo stand-in passed the contract")
    env = {k: v for k, v in os.environ.items() if k not in ("ANNO1503_GAME_DIR", "ANNO1503_HE_DIR")}
    p = subprocess.run(py + [a.checker, "--quiet"], capture_output=True, text=True, timeout=a.timeout * 5, env=env)
    if p.returncode not in (0, 77):
        errs.append(f"repo manifests without game files exit {p.returncode}:\n{p.stdout[-2000:]}{p.stderr[-2000:]}")
    for e in errs:
        print(f"FAIL {e}")
    print("doc_evidence_check contract: " + ("FAIL" if errs else "ok"))
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main())
