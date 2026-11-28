# ROAD-WATER-ORDER-1: roads on the shore and on water follow the original's rule

- **Status:** draft 2026-11-28 by the orchestrator for the render lane; the owner chose this item next ("Road under
  water", 2026-11-28). It needs the orchestrator's EGM review before release.
- **Branch:** `task/ROAD-WATER-ORDER-1`, base origin/main.
- **Size:** one concern (how road pieces meet the water), about 2-4 h. The docs-only outcomes below are much shorter.

Paths: evidence files are relative to `E:\1503_test_videos\road_sea_dock_work\`; doc and code paths are relative to the
repository root.

## The finding

From the owner's narrated test `road_sea_dock.mp4` (build `main` `d3f7bd3c`, started with `--water enhanced`; report
`road_sea_dock-report.md`, row 13):

- **(a) Valid placement-ghost tiles far out on open sea draw as a sand-coloured patch under the water surface.**
  Evidence: `crops/sea_road_ghost_f35580-35582_x2.png`, `sheets/flick_436_00.png`. Near the shore the tiles are
  refused (yellow box, `TerrainRefused`). (A placement ghost is the preview of what a click would build.)
- **(b) The committed shore road is almost invisible.** At 448 s, a road dragged down to the waterline commits 5 of 8
  records (`command #12: Applied (5 of 8 records)`). On the shore slope it shows only as a faint dark band at the
  waterline. Owner: "this is what came out of it. You can't even see it." Evidence:
  `sheets/fisher_road_440_446_448_509.png`.

(b) matters most. The report could not tell whether the owner's "did you see that" at 7:26 (row 12) meant this road or
the waterline at the fisher's hut, so the owner check asks.

## Expected outcome and candidate causes

**What the docs predict:**
- **Road frames are decals.** They are `BSH_RGBAH`: depth is tested but never written (`docs/re/annodisplay.md`
  line 70).
- **The original covers whatever lies below its sea.** It draws the sea per frame as a checkerboard over every cached
  pixel below the plane (`docs/render/depth.md` §1). The plane is the shore height H, 26.5 `HEIGHT` units.
- **This renderer does the same.** `Target::submerged` (`src/render/src/depth.cpp` 103-120) marks every depth-tested
  pixel whose depth in the buffer lies behind the plane. A road decal leaves the terrain's depth there, so a road
  pixel over terrain below H is marked and covered, as in the original.
- **So the expected difference is only the strength of the cover:** in Enhanced water, our capped-alpha pass plus
  `object_in_water`'s foam line, against the original's 50 % checkerboard. Original water (`--water original`) reproduces the original's
  checkerboard.

**Candidate causes of (b), to tell apart:**
1. Faithful coverage, where only the shade differs (the expected case).
2. The decal is hidden by its own slope's terrain: a decal is hidden where the terrain under it rises above its
   item's height plane (`docs/render/depth.md` §2.1; which height a road passes is OQ-026).
3. The order of the fluid pass against tile objects (report hypothesis 13a, not read).
4. The original never leaves a dirt road there. In HE, a road dragged down a shore turns into pier pieces (report
   row 14). Piers are `Unsupported` here (`docs/BUILDINGSOBJECTS.md` gap 5), so the rebuild lays dirt road where the
   original lays a pier.

**What the original allows on water.** The flat straight road pieces may stand on sea tiles that are inside the
territory (`docs/BUILDINGSOBJECTS.md` 10.1 item 6). So a road on water is not by itself a bug.

**(a) is undecided between two causes:**
- OQ-775 (`patch_submerged_fs`, CAND12-PATCH-SUB-1): the ghost-patch pass draws no sea over submerged pixels in
  Enhanced water, so the seabed shows through. It is deferred to RENDER-DIRECT-3, not part of 3a.
- Or the general coverage of the candidates above.

The same ghost in Original water decides which: there `patch_submerged_fs` runs (it discards only in Enhanced,
`src/render/shaders/gpu.wgsl` line 976).

**Out of scope:** the 5-of-8 stop is the ROADS-2b refusal of a re-shaped slope piece on water. It is an ADAPTATION
until OQ-765 is read.

## Goals and non-goals

- **Goal:** the road on the shore and the road ghost on water follow the original's rule, or the rule is recorded and
  the work is handed to the packet that owns it.
- **Non-goals:**
  - the water level and the pier piles (row 11, the owner's request to raise the water);
  - Original water's stepped edges (row 11b);
  - the waterline moving at the fisher's hut (row 12);
  - roads turning into pier pieces (row 14, research first). This packet only records whether that is the cause.

## Alternatives considered

- **Exclude non-writing (H) pixels from the submerged marking:** rejected. The original covers them (§1), so this
  would be unfaithful.
- **A road-specific exception:** rejected. The rule is per depth format, not per object type.

## Risks

- **A shade change reaches every submerged pixel in Enhanced water**, pier poles and every flat decal under the plane
  included (fields, ground pieces), not only roads. An H-only shade is an option to show the owner, not a default.
- **The pier poles must stay covered** (WATER-SUBMERGED-1). That test only checks that the cover is drawn, not how it
  looks.
- **CPU and GPU are equal only in Original water.** The CPU paths draw the second sea pass only there
  (`src/render/src/frame.cpp` 986-988, `src/render/src/scene.cpp` 1791-1793) and have no `object_in_water`. Enhanced's
  cover is GPU-only.
- **Scene digests may move.**
- **The look is the owner's decision.** Enhanced water's shade is this project's own design, not the original's, so a
  change to how it looks is the owner's to decide; present it, do not choose it.

## What to do

1. **The pier gate first, from the evidence on hand.**
   - Report row 14 already shows HE turning a road dragged down a shore into pier pieces:
     `sheets/he_road_to_dock_472_478_484_489.png` (472 s ghost, 478 s placed, 484 s road continuing inland). HE is the
     History Edition of the game, the reference for live tests (owner rule 2026-11-16, `docs/orchestration/TASKS.md`).
   - **Check that sheet:** does HE lay pier pieces where (b)'s road runs below the waterline?
   - **If yes:**
     - record in `docs/BUILDINGSOBJECTS.md` gap 5 and 10.1 that the original's road drag lays pier pieces there, so
       it never leaves a dirt road below the waterline on a shore slope;
     - add one sentence to `docs/render/depth.md` §2.3 that a road decal below the plane does not occur in the
       original;
     - close (b) as part of the row-14 research, with no render change, and go to step 3.
   - **If the sheet cannot decide it:** ask the orchestrator for an HE capture by the owner. Name the shore (the lan5
     fisher's-hut shore of (b)) and the zoom. Continue with step 2 meanwhile.
2. **Tell the candidates apart** (only if step 1 did not close (b)):
   - **The scene:** the viewer-wiring harness on lan5, as `viewer_wiring_ui_roads_shape` does
     (`tools/test/viewer_wiring.py` with `tools/test/viewer_wiring/ui_roads_shape.script`; registered in
     `src/app/CMakeLists.txt`). Add a script `tools/test/viewer_wiring/road_water.script` that drags a road from land
     down to the waterline at the fisher's-hut shore of (b), commits it, and takes screenshots. Take the GPU and CPU
     pair with `tools/test/roads_shape_pixel_check.py --renderer cpu|gpu`.
   - **The switches:**
     - `--depth on|off` and `--water original|enhanced` are CLI flags (`src/app/src/cli.cpp`).
     - `GpuLimits::submerged_over_objects` and `GpuLimits::object_waterline` have no runtime control. Toggle them in a
       new case in `src/render/tests/gpu_test.cpp`, next to the WATER-SUBMERGED-1 case (lines 1480-1564). Render the
       shore tiles of the scene there. `object_waterline` acts only in Enhanced water on the GPU.
   - **Toggle one switch at a time from the default.** Read the result:

     | The road shows when | Candidate |
     |---|---|
     | `submerged_over_objects` is off (Enhanced) | 1, the cover |
     | `--water original` gives the original's checkerboard and the road shows through it | 1, Enhanced's shade only |
     | only `--depth off` shows it, and `submerged_over_objects` off does not | 2, hidden by its slope (OQ-026) |
     | `object_waterline` is off | the foam line (part of 1) |
     | none of these | 3, the pass order: stop and report |

   - **Confirm the road format:** the road frames are `BSH_RGBAH` (`docs/re/annodisplay.md` line 70,
     `docs/render/depth.md` §2.2). Quote the `format=` of the road entries' frames from `tools/figuren.py` (it prints
     each frame's format) for ids 2500-2503 and 2520-2524.
3. **The fix, by candidate:**
   - **Candidate 1, Original water:** compare our cover over the road with the original's 50 % checkerboard against
     a GOG Wine capture of a covered pixel area (the Wine runner, `docs/testing/`). The bar is the same pixels within
     ±2 per channel. Fix only a mismatch.
   - **Candidate 1, Enhanced water:**
     - The current cover is `sea_shade(pos, true)` at alpha `0.7 * (1 - piece.transparent)`
       (`src/render/shaders/gpu.wgsl` 917-918).
     - Show the owner three screenshots of the scene: today's alpha 0.7; Original water's checkerboard drawn in
       Enhanced; and an alpha of 0.5.
     - Implement the owner's pick. Change no default without that pick.
   - **Candidate 2 or 3:** stop and report with the evidence. The fix gets its own packet.
4. **The ghost (a):**
   - **Is the tile inside the territory?** Read it with the range darkening (UI-RANGE-1) or the sim's territory query
     at the ghost's tile.
     - **Outside:** the sim accepting it is a sim bug. Report it; do not fix it here.
     - **Inside, with a straight piece:** that is faithful.
   - **Separately:** if the picture is the unshaped ghost drawn while the road probe (the sim's once-per-turn answer
     to the drag) is unanswered, it belongs to the UI lane's road-ghost flicker finding (report rows 2 and 3). That
     packet is not written yet; name the rows.
   - **The drawing:** render the same ghost in Original water.
     - Sea over the ghost there means OQ-775: leave it to RENDER-DIRECT-3, and record whether this packet changes
       OQ-775.
     - A sand patch there too means the cover of step 2.

A stop ends only its own finding, (a) or (b); the other is still worked through.

## Acceptance, by outcome

- **(b) closed by the pier gate:**
  - the sheet check;
  - the `docs/BUILDINGSOBJECTS.md` and `docs/render/depth.md` entries;
  - any OQ updated in `docs/open-questions.md`.
- **(b) as candidate 1 or 2 with no change:** the step 2 table filled in, with its screenshots, and the rule in
  `docs/render/depth.md` §2.3.
- **(b) fixed (candidate 1):**
  - **Original water:** CPU and GPU agree bit for bit (`tools/test/roads_shape_pixel_check.py`), and the cover
    matches the GOG Wine capture within ±2 per channel.
  - **Enhanced water:** GPU before and after inside the `Chunk::submerged` mask, with the owner's pick named.
  - **A new assertion** in the new `gpu_test.cpp` case: a road decal (`RGBAH`) over terrain below H is marked
    submerged and covered; a decal over terrain above H is not.
  - **Pier poles:** the WATER-SUBMERGED-1 case still passes, and its mask pixels before and after are in the report.
  - **Digests:** update only the scene digests this change moves, each named with its reason. Changing any other
    check is out of scope (owner rule 2026-11-28).
  - **Gates:**
    - the msvc build;
    - `anno_render_tests` and `anno_render_gpu_tests` on the RTX 4090;
    - `viewer_wiring_ui_roads_shape`, `viewer_wiring_ui_roads_shape_pixel_check` and the new road-water script;
    - `tools/check_unix_warnings.sh` in WSL (`wsl -d Ubuntu -- bash tools/check_unix_warnings.sh`);
    - hosted CI on the exact head.
  - **Owner check:** the owner checks a shore road in the viewer before landing.
- **The ghost (a):** which case it was, with its evidence, and which packet or OQ it went to.
- **Every outcome:**
  - the report asks the owner whether "did you see that" (7:26) meant this road or the waterline (row 12);
  - the report is appended to `docs/orchestration/REPORTS.md` under the 2026-11-28 owner rules (a numstat line, no
    check edited just to pass it, at most 2 fix rounds).

## Files

- **Always:** `docs/BUILDINGSOBJECTS.md`, `docs/render/depth.md`, `docs/open-questions.md`,
  `docs/orchestration/REPORTS.md`.
- **Step 2:** new `tools/test/viewer_wiring/road_water.script`, registered in `src/app/CMakeLists.txt`; modify
  `src/render/tests/gpu_test.cpp`.
- **Only if a fix lands:** `src/render/shaders/gpu.wgsl` (`sea_submerged_fs`), `src/render/src/gpu.cpp`, and, for
  Original water, `src/render/src/frame.cpp` and `src/render/src/scene.cpp`.
