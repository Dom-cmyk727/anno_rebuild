#!/usr/bin/env python3
"""road_ghost_flicker_pixel_check.py: ROAD-GHOST-FLICKER-1 step 5, the sea-patch pixel proof.

    python -I tools/test/road_ghost_flicker_pixel_check.py <anno1503 executable> [--save-dir <dir>]

Runs tools/test/viewer_wiring/road_ghost_flicker.script twice, once per `--water` style
(enhanced, original), and compares each run's three sea-drag screenshots (sea_drag_shore,
sea_drag_mid, sea_drag_settled) against a reference sand-colour sample averaged once from the
owner's own evidence crop (outside git -- not present on hosted CI or a fresh checkout, so this
check skips, not fails, when it is missing): a Euclidean RGB distance under 30 to that reference,
averaged over the ghost's own screen rect in the screenshot, counts as "patch"; at or above it
counts as "no patch." ROAD_RECT is the sea-drag ghost's own screen rect at the default 1024x768
start view and zoom (the same tiles the .script drags over).

Exit: 0 pass (reports which outcome, step 5 of the packet, is not itself a pass/fail condition --
only a crash or a missing capture fails), 1 fail, 2 bad arguments, 77 skipped.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parents[2]
SCRIPT = HERE / "tools" / "test" / "viewer_wiring" / "road_ghost_flicker.script"
REFERENCE_CROP = Path(r"E:\1503_test_videos\road_sea_dock_work\crops"
                       r"\sea_road_ghost_f35580-35582_x2.png")
# REFERENCE_CROP is a 3-frame contact sheet (title bars + mostly open water); this is the sandy
# diamond alone, inside the middle frame, sampled by eye.
REFERENCE_RECT = (730, 215, 930, 330)
NAMES = ("sea_drag_shore", "sea_drag_mid", "sea_drag_settled")
# The ghost's own screen rect for the sea-drag tiles (1060,442)..(1042,442) at the default
# 1024x768 start view/zoom -- a generous box around where the dragged tiles render.
ROAD_RECT = (380, 280, 620, 420)
PATCH_DISTANCE = 30.0


def mean_rgb(img, rect):
    x0, y0, x1, y1 = rect
    px = img.load()
    r = g = b = n = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            pr, pg, pb = px[x, y][:3]
            r += pr
            g += pg
            b += pb
            n += 1
    return (r / n, g / n, b / n)


def rgb_distance(a, b):
    return sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5


def run_style(exe_path, game_dir, water, out_session):
    env = dict(os.environ, ANNO_DEV_SCRIPT=str(SCRIPT), ANNO_DEV_SESSION=str(out_session),
               SDL_VIDEODRIVER="dummy", ANNO_VIEW_QUIT_S="240")
    proc = subprocess.run(
        [str(exe_path), "--play", str(HERE / "data" / "maps" / "lan5.txt"), "--game-dir",
         game_dir, "--construction-menu", "on", "--layout", str(HERE / "data" / "ui"),
         "--renderer", "cpu", "--water", water],
        env=env, capture_output=True, text=True, timeout=260, check=False)
    return proc


def main(argv):
    save_dir = None
    pos = []
    it = iter(argv)
    for a in it:
        if a == "--save-dir":
            save_dir = Path(next(it, ""))
        else:
            pos.append(a)
    if len(pos) != 1:
        print(__doc__)
        return 2
    exe_path = Path(pos[0]).resolve()
    if not exe_path.is_file():
        print(f"FAIL: executable not found: {pos[0]}")
        return 1
    if os.name != "nt":
        print("skipping: the screenshot step is Windows-only (viewer.cpp)")
        return 77
    game_dir = os.environ.get("ANNO1503_GAME_DIR")
    if not game_dir:
        print("skipping: ANNO1503_GAME_DIR is not set (needs the original game files)")
        return 77
    if not Path(game_dir, "Anlagen.dat").is_file():
        print(f"skipping: Anlagen.dat is not in this game directory ({game_dir})")
        return 77
    if not REFERENCE_CROP.is_file():
        print(f"skipping: the owner's evidence crop is not present ({REFERENCE_CROP}) -- not in "
              f"git, only on the owner's own machine")
        return 77
    try:
        from PIL import Image
    except ImportError:
        print("skipping: Pillow (PIL) is not installed")
        return 77

    reference = mean_rgb(Image.open(REFERENCE_CROP).convert("RGB"), REFERENCE_RECT)

    with tempfile.TemporaryDirectory(prefix="anno_road_ghost_flicker_") as session:
        for water in ("enhanced", "original"):
            session_dir = Path(session) / water
            proc = run_style(exe_path, game_dir, water, session_dir)
            log = session_dir / "script.log"
            if proc.returncode != 0:
                print(f"{water}: anno1503 exited {proc.returncode}\nstderr:\n{proc.stderr}")
                if log.is_file():
                    print(log.read_text(encoding="utf-8", errors="replace"))
                return 1
            if save_dir is not None:
                out = save_dir / water
                out.mkdir(parents=True, exist_ok=True)
                for n in NAMES:
                    if (session_dir / f"{n}.png").is_file():
                        shutil.copy2(session_dir / f"{n}.png", out / f"{n}.png")
            any_patch = False
            for n in NAMES:
                png = session_dir / f"{n}.png"
                if not png.is_file():
                    print(f"FAIL: {png} was not captured")
                    return 1
                img = Image.open(png).convert("RGB")
                if img.size != (1024, 768):
                    print(f"FAIL: {png} is {img.size}, expected (1024, 768)")
                    return 1
                sample = mean_rgb(img, ROAD_RECT)
                distance = rgb_distance(sample, reference)
                patch = distance < PATCH_DISTANCE
                any_patch = any_patch or patch
                print(f"{water} {n}: mean RGB {tuple(round(c) for c in sample)}, distance to "
                      f"sand reference {distance:.1f} -> {'patch' if patch else 'no patch'}")
            print(f"{water}: {'patch seen' if any_patch else 'no patch in any frame'}")
    print("road_ghost_flicker_pixel_check: done (see outcome lines above; "
          "docs/orchestration/REPORTS.md records which of step 5's two branches applies)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
