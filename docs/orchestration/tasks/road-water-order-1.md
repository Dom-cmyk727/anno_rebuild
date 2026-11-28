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
  `object_in_water`'s foam line, against the original's 50 % checkerboard. Classic water reproduces the original's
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
- OQ-775: the ghost-patch pass draws no sea over submerged pixels in Enhanced water, so the seabed shows through.
  It is deferred to RENDER-DIRECT-3, not part of 3a.
- Or this packet's rule.

The same ghost in classic water decides which.

**Out of scope:** the 5-of-8 stop is the ROADS-2b refusal of a re-shaped slope piece on water. It is an ADAPTATION
until OQ-765 is read.

## Goals and non-goals

- **Goal:** the road on the shore and the road ghost on water follow the original's rule, or the rule is recorded and
  the work is handed to the packet that owns it.
- **Non-goals:**
  - the water level and the pier piles (row 11, the owner's request to raise the water);
  - classic water's stepped edges (row 11b);
  - the waterline moving at the fisher's hut (row 12);
  - roads turning into pier pieces (row 14, research first). This packet only records whether that is the cause.

## Alternatives considered

- **Exclude non-writing (H) pixels from the submerged marking:** rejected. The original covers them (§1), so this
  would be unfaithful.
- **A road-specific exception:** rejected. The rule is per depth format, not per object type.

## Risks

- **A shade change reaches more than roads.** It changes every H decal under the plane, fields and ground pieces
  included, not only roads.
- **The pier-pole case** (WATER-SUBMERGED-1) must not change.
- **CPU and GPU must stay equal.**
- **Scene digests may move.**
- **The look is the owner's decision.** Enhanced water's shade is this project's own design, not the original's, so a
  change to how it looks is the owner's to decide; present it, do not choose it.

## What to do

0. **Tell the candidates apart** on the committed road of (b):
   - run with `GpuLimits::submerged_over_objects` off and on;
   - with `GpuLimits::object_waterline` off and on;
   - with `--depth off` (`Scene::depth_test`);
   - with `--water classic` and `--water enhanced`.
   - Confirm from the data that the road frames are `RGBAH`.
   - Record which candidate it is.
1. **The pier gate (candidate 4).**
   - **How:** HE is the History Edition of the game, the reference for live tests (owner rule 2026-11-16). In HE, drag
     a dirt road down the same kind of shore slope below the waterline, and capture the result at one zoom.
   - **If HE lays pier pieces, or will not leave a dirt road below the waterline:** record that in
     `docs/render/depth.md` §2.3 and in `docs/BUILDINGSOBJECTS.md` gap 5, close (b) as part of the row-14 research, and
     stop (b) without a render change. That is a valid, complete outcome. Step 3 still runs.
2. **The shade (candidate 1, only if step 1 did not stop (b)):**
   - compare our classic water with the original's checkerboard on a pixel level, against a GOG Wine capture or the
     CPU reference (HE is scaled, so use it qualitatively only);
   - for Enhanced water, show the owner the current shade and one alternative, and implement the one the owner picks.
   - Candidates 2 and 3: if step 0 shows one of them, fix it at its rule and say so.
3. **The ghost (a):**
   - **Is the tile inside the territory?**
     - outside the territory, the sim accepting it is a sim bug: report it, do not fix it here;
     - inside the territory with a straight piece, it is faithful and is drawn by this packet's rule;
     - if it is only the unshaped ghost drawn while the road probe is unanswered, it belongs to ROAD-GHOST-FLICKER-1
       (UI lane).
   - **The drawing:** decide OQ-775 against this packet's rule with the same ghost in classic water. If it is OQ-775,
     leave it to RENDER-DIRECT-3 and say whether this packet's findings change OQ-775.
4. **What a stop stops.** A stop in step 0, 1 or 3 ends only that branch. The other finding is still worked through.

## Acceptance, by outcome

- **Docs-only outcome** (the pier gate, or faithful coverage with no shade change):
  - the evidence of steps 0-1;
  - the rule in `docs/render/depth.md` §2.3;
  - any OQ updated in `docs/open-questions.md`;
  - the report.
- **Shade or rule fix:**
  - **Pixel check:** CPU and GPU renders of the shore-road scene, before and after, compared by pixel against a GOG
    Wine capture or the CPU reference. Name the method and the numbers. The GPU must match the CPU.
  - **Digests:** list every scene digest that moves and why.
  - **No regression:** the WATER-SUBMERGED-1 pier-pole case is unchanged.
  - **Gates:**
    - the msvc build;
    - the tests of the changed code: `anno_render_tests` and `anno_render_gpu_tests` on the RTX 4090, plus any viewer
      wiring test touched;
    - WSL `check_unix_warnings.sh`;
    - hosted CI on the exact head.
  - **Owner check:** the owner checks a shore road in the viewer before landing.
- **The ghost (step 3):** which case it was, with its evidence, and where it went.
- **Report:** append it to `docs/orchestration/REPORTS.md`, following the owner rules of 2026-11-28 in
  `docs/orchestration/TASKS.md` (a numstat line, no check edited just to pass it, at most 2 fix rounds).

## Files

- `docs/render/depth.md`, `docs/BUILDINGSOBJECTS.md`, `docs/open-questions.md`;
- only if a fix lands: the chunk build's submerged marking or the compositor's submerged pass (CPU path and GPU,
  `src/render/`) and their tests;
- `docs/orchestration/REPORTS.md`.
