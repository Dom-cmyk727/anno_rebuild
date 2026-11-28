# ROAD-WATER-ORDER-1: roads on the shore and on water are drawn as the original draws them

- **Status:** draft 2026-11-28 by the orchestrator for the render lane (owner: "Road under water", 2026-11-28);
  needs the orchestrator's EGM review before release.
- **Branch:** `task/ROAD-WATER-ORDER-1`, base origin/main.
- **Size:** one concern (how road pieces meet the water), about 3 h. Cause first; the fix may be small.

## The finding

From the owner's narrated test `road_sea_dock.mp4` (build `main` `d3f7bd3c`; report
`E:\1503_test_videos\road_sea_dock_work\road_sea_dock-report.md`, row 13; evidence files below are in that folder):

- **(b) The committed shore road is almost invisible.** At 448 s a road dragged down to the waterline commits 5 of 8
  records (`command #12: Applied (5 of 8 records)`). On the shore slope it shows only as a faint dark band at the
  waterline. Owner: "this is what came out of it. You can't even see it." Evidence:
  `sheets/fisher_road_440_446_448_509.png`.
- **(a) Road ghost tiles far out on open sea draw as a sand-coloured patch under the water surface.** Evidence:
  `crops/sea_road_ghost_f35580-35582_x2.png`, `sheets/flick_436_00.png`. Near the shore the tiles are refused
  (yellow box, `TerrainRefused`).

## Cause, as read by the orchestrator (unverified)

`docs/render/depth.md` §2.3: the sea is a plane at the shore height H (26.5). The chunk build marks each object pixel
whose depth lies behind that plane as `submerged`. Since WATER-SUBMERGED-1, the compositor draws the sea over those
pixels in both water styles; in Enhanced it uses a capped alpha. A road piece on a slope below H is such an object,
so the water covers it.

What the original draws for a road piece below its water plane is not documented. Related, already known:
- OQ-775: inside a placement ghost, `patch_submerged_fs` gives no sea over submerged pixels in Enhanced water.
  RENDER-DIRECT-3 is meant to fix it.
- The 5-of-8 prefix stop is the documented ROADS-2b refusal of a re-shaped slope piece on water (OQ-765). It is not
  this packet's bug.

## What to do

0. **Confirm the mechanism.** For the committed road of (b):
   - find which pass draws over the road's pixels: the submerged pass, `object_in_water`'s foam line, or the terrain
     shore rule;
   - show it with `GpuLimits::submerged_over_objects` off and on, and with `--water classic` and enhanced.
   If the road is not covered by the submerged pass, stop and report what covers it.
1. **Find what the original draws.** Two sources, both needed:
   - **HE live:** HE is the reference for live tests (owner rule 2026-11-16). Capture a dirt road on a shore slope
     that runs below the waterline, at one zoom, and the same tiles without the road.
   - **The code:** the depth class of the road's `Weg` sprites (`docs/render/depth.md` §2.2's table), and whether
     the original's water plane is drawn over them. Read the format of the road frames and, if needed, the draw call
     (`docs/re/annodisplay.md` §9.3 has the plane).
   Record the rule in `docs/render/depth.md` §2.3 with its evidence. If the original also covers the road and only
   the shade differs, record that and fix only the shade.
2. **Fix it at the rule, for all objects of that class, not for roads by name.** Keep the WATER-SUBMERGED-1
   behaviour for the objects it was made for (pier poles and other tall thin objects). Both water styles must follow
   the same rule.
3. **The ghost (a):**
   - **First,** check whether the sim really accepts a road far out on open sea, or whether that is the unshaped
     ghost the UI draws while the road probe is unanswered (ROAD-GHOST-FLICKER-1, UI lane). The original refuses
     roads on water.
   - **If the sim accepts it,** stop and report it as a sim/roads bug; do not fix it here.
   - **The drawing:** if the ghost's patch pass shares the cause of step 0, fix it with step 2. If it is OQ-775's gap,
     leave it to RENDER-DIRECT-3 and say so.

## Not in this packet

- The water level and the pier piles (row 11; the owner's request to raise the water).
- Classic water's stepped edges (row 11b).
- The waterline moving at the fisher's hut (row 12).
- Roads turning into pier pieces on a slope (row 14, research first).

## Acceptance

- **Step 0:** the mechanism shown with the diagnostic switch.
- **Step 1:** the original's rule, with its evidence in `docs/render/depth.md`.
- **Pixel check:** a CPU and a GPU render of the shore road scene, before and after, with the road pixels compared
  against the original's capture by the project's pixel-compare method; name the method and the numbers. The GPU
  render must match the CPU reference.
- **Regressions:**
  - the existing water and depth tests pass (the scene digests change only where this packet says they should; list
    every digest that moves and why);
  - the WATER-SUBMERGED-1 pier-pole case is unchanged.
- **Gates:** msvc build, the changed lanes' tests including the RTX 4090 GPU tests, WSL `check_unix_warnings.sh`, and
  hosted CI on the exact head.
- **Owner check:** the owner checks a shore road in the viewer before landing.
- **Report:** follows the 2026-11-28 owner rules (a numstat line, no check edited just to pass it, at most 2 fix
  rounds).

## Files

- The chunk build's submerged marking and the compositor's submerged pass (CPU path and GPU, `src/render/`);
- `docs/render/depth.md`;
- the tests that cover them;
- `docs/orchestration/REPORTS.md`.
