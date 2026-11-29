# GHOST-HIDE-1: every placement ghost hides exactly what the original hides, and nothing pops back at release

**Why this matters:** under a placement ghost the rebuild hides trees and bushes so the ghost reads cleanly. The
owner asked that rocks and bushes never disappear wrongly, and that this holds for **all** ghosts, not only roads
("make sure rocks and bushes dont disappear!"; "this mechanic is not just for roads only but all buildings or farm
tiles!", owner, 2026-11-29, relayed by ORCH III). ROAD-GHOST-RCA-1 fixed the road side only (main `521d1066`): a road
ghost hides only overlappable objects on its own tiles, and no tree is drawn over a released road before the placed
road is on screen.

- **Status:** draft, 2026-11-29, for the owner's `/egm:egm-review`. Not released.
- **Lane:** the Windows executor (`src/app`, viewer scripts; HE frame reading on this PC).
- **Branch:** `task/GHOST-HIDE-1`, base origin/main (at least `b26ae68d`).
- **Size:** one concern (which scenery a ghost hides, and when it comes back), about 3-4 h. Step 4 is a fix only if
  step 3 measures a pop; if the fix grows beyond about an hour, stop after step 3 and report (a GHOST-HIDE-2 then
  carries the fix).

Paths: code and doc paths are relative to the repository root; videos are in `E:\1503_test_videos\`.

## What is known

- **The rule the rebuild uses (S + code, UI-GHOST-2, `docs/BUILDINGSOBJECTS.md` 10.2, rows 210, 627-628, 675-679):**
  a shown ghost hides objects whose type flag word has bit `0x20` (trees, bushes, crops, dry crops, stones, ruins:
  all `ROHSTOFF` 41 are `0x29`) and that its footprint overwrites (`overwrites()`). Rocks (`FELSEN` `0x8018`),
  cliffs, rivers and waterfalls have `0x20` clear and are never selected. Refused ghosts hide nothing
  (`AnnoFrame 0x10047848`). Code: `collect_suppressed_object_indices` (`src/app/src/placement_ghost.cpp`),
  `Viewer::ghost_update_patch` (`src/app/src/viewer.cpp`), the patch is `FrameRenderer::set_objects_patch`.
- **The original (D):** the ghost is written into the island's chunk ghost layer at `0x1009e267`-`0x1009e306`
  (AnnoWelt) and draws over the objects of its own footprint; nothing beside the footprint is touched.
- **Already tested:**
  - building ghost: `tools/test/viewer_wiring/ui_ghost2.script` (forest hidden under a valid house ghost, restored on
    move, cancel and unaffordable blink; nothing hidden under a refused ghost), `ui_ghost2_occupied.script`;
  - road ghost: `src/app/tests/placement_ghost_test.cpp` case "ghost suppression, road path: ..." (a bush on a path
    tile hidden, a rock on a path tile and bushes beside the path kept), `road_ghost_flicker.script`
    (`tool.road.hold_tree_pops == 0`).
- **Not tested:** a rock or bush **beside** a building footprint or a field; a mine (flag `0x10`) over a rock
  (`overwrites()` keeps a `0x10` rock under a `0x10` mine); a crop-field ghost (types 104 and 708,
  BUILDINGSOBJECTS line 722); any comparison with HE frames for buildings or fields.
- **Bush on a road tile:** the owner chose "Like original" (2026-11-29): a bush standing on a road tile is hidden
  under the preview. This packet confirms it in HE frames; it does not change it.
- **Release pop, roads only fixed:** at a road release the held commit keeps the tree-hiding patch until the placed
  road is presented (ROAD-GHOST-RCA-1, `road_commit_ghost_`). A building or field release has no such hold: after the
  click the ghost on that tile is refused (the tile is now occupied), so the patch is cleared, while the picture that
  removes the trees has not arrived yet. Whether the trees show for some frames is **not measured** (L).
- **Hold edges (ORCH III review of ROAD-GHOST-RCA-1, non-blocking):** a new road drag or a zoom during a road hold
  can still drop the kept patch, because the patch is kept only when its group and island match.
- **OQ-910 (`docs/open-questions.md`):** a rock vanished under a refused road ghost on the build before
  ROAD-GHOST-RCA-1 (`pier01.mp4`, tick 32550-32600, hover 1280,564). By the code no ghost path selects a rock. Not
  reproduced on the current main.

## Goals and non-goals

- **Goals:**
  1. a table, per ghost kind (building, mine, field, road), of what HE hides on the footprint and beside it, from
     frames, each row with its evidence (video, frame, crop);
  2. the rebuild matches that table, with a test per row;
  3. no hidden object is drawn again between the release and the frame that presents the placed object, for every
     ghost kind, including a zoom or a new drag during the hold;
  4. OQ-910 is closed or re-scoped with a reproduction on the current main.
- **Non-goals:** the yellow refusal rectangle, the refused tail blink, the sea sand patch (OQ-775), docks, piers and
  bridges (OQ-909), the lone road tile on uneven ground, re-shaping on demolition.

## What to do

1. **HE reference (no code).** Read the owner's HE recordings in `E:\1503_test_videos\` (`HE_UI_1.mp4`,
   `he_01.mp4`, the HE parts of `roads_docks01.mp4` and `road_02.mp4`; reports in the `*_work` folders say which
   parts are HE). Find frames where a ghost (building, mine, field, road) sits on or beside trees, bushes or rocks,
   and fill the goal 1 table with crops at 2x. Add a row for a lone road tile at each cursor rotation if the frames
   show one (ORCH III, optional evidence for ROAD-LONE-ROT-1). For each table row with no frame, write one line of a
   capture request for the owner (what to place where, in HE). Do not fill a row from the code alone.
2. **Tests for the table.** Extend `placement_ghost_test.cpp` with covers for a 2x2 building, a mine (flag `0x10`) and
   a field tile: an overlappable object on the footprint is hidden; a rock on or beside it, and an overlappable object
   beside it, are kept; a `0x10` rock under a `0x10` mine is kept. Use the existing `make_gelaende_payload` helper (it
   appends bytes; keep it that way, GCC 13 `-O3 -Wnull-dereference`).
3. **Measure the release pop.** Add a fact `tool.ghost.release_pops`: the count of frames, after a building or field
   commit, in which an object the ghost hid at the release is drawn and the placed object is not yet presented.
   Script `tools/test/viewer_wiring/ghost_release.script` (registered like `viewer_wiring_ui_ghost2`): place a
   pioneer house 501 on the forest tile of `ui_ghost2.script` (`hover-land 1188 516`), then a field on forest, then a
   road with a zoom in the middle of the hold; read the counter after each. Run it on this branch before any fix and
   record the numbers.
4. **Fix, only if step 3 counts a pop.** Hold the released building or field the way `road_commit_ghost_` holds a
   road: keep its cover, and the last patch, until the picture reports the placed object visible; keep the patch
   across a zoom and a new drag while a hold is active. Reuse the road hold; do not add a second mechanism.
5. **OQ-910.** On the current main, hover a dirt road over the `pier01.mp4` rock (1280,564; map and camera from
   `E:\1503_test_videos\pier01_work\`) until the ghost is refused, read the tile's object id (bit `0x10` rock or bit
   `0x20` scenery) and whether it is drawn. Close OQ-910 if the rock stays drawn; otherwise re-scope it with what was
   found.

## Acceptance

- The goal 1 table is in `docs/BUILDINGSOBJECTS.md` 10.2, every row marked H (HE frame) or listed as an open
  capture request; no row stated from code alone.
- New unit cases and the script pass; `tool.ghost.release_pops == 0` and `tool.road.hold_tree_pops == 0` after the
  zoom and the new drag; `ui_ghost2`, `ui_ghost2_occupied` and `road_ghost_flicker` still pass.
- A negative control: the step 3 script fails on the branch base if step 3 measured a pop.
- OQ-910 closed or re-scoped with the reproduction's evidence.
- Changed lanes (app, viewer_wiring) green on msvc; `tools/check_unix_warnings.sh` clean in WSL; clang-format
  23.1.3 clean. The report lists `git diff --numstat` against the base.
- **Owner check in the viewer:** a house and a field placed on forest beside a rock; the rock stays, the bushes
  beside the footprint stay, nothing flashes at the click.
