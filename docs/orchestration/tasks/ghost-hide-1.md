# GHOST-HIDE-1: every placement ghost hides what the original hides: its footprint, and the trees in a 2-tile ring

**Why this matters:** in the original, a ghost hides what is under it, plus the trees within 2 tiles around it, so
the player sees where it goes. The rebuild hides only its footprint, so trees beside a road or a house cover the ghost.
The owner described the original's rule and asked for it for **all** ghosts. In the owner's words, HE trees disappear "two tiles
in every direction including diagonal", and bushes "only ... as soon as the road is hitting their tile"
(`roads_docks01.mp4` 3:44-4:34, 5:54-6:03). He also said "make sure rocks and bushes dont disappear!" and "this
mechanic is not just for roads only but all buildings or farm tiles!" (2026-11-29). ROAD-GHOST-RCA-1 (main `521d1066`)
fixed the road footprint side and the tree pop at a road release.

- **Status:** draft, 2026-11-29, for the owner's `/egm:egm-review`. Not released. The evidence below was gathered first
  at the owner's request ("do that first"; "check in the original game files and code ... HE VS original").
- **Lane:** the Windows executor (`src/app`, viewer scripts).
- **Branch:** `task/GHOST-HIDE-1`, base origin/main (at least `b26ae68d`).
- **Size:** one concern (the ring), about 3-4 h. Steps 5 and 6 are measurements and fix only what they find. If the
  release fix grows beyond about an hour, stop and report; a GHOST-HIDE-2 then carries it.

Paths: code and doc paths are relative to the repository root. Videos are in `E:\1503_test_videos\`. The RE notes
`cache/re-ghost-hide/notes.md` are in the main checkout's cache (`E:\anno1503\cache\`, git-ignored). Copy the parts
you cite into `docs/BUILDINGSOBJECTS.md` 10.2.

Tags: **D** read in the disassembly (with an address), **P** parsed from the game files, **H** HE frames,
**L** likely.

## The original's rule (D, GOG and HE)

From `cache/re-ghost-hide/notes.md` (2026-11-29). The orchestrator re-read the ring loop and the tree test in
`f45620.txt`.

- **Footprint.** The ghost covers its own footprint in the chunk ghost layer, which hides every object there,
  bushes included (AnnoWelt `0x1009e267`-`0x1009e306`).
- **Ring.** AnnoFrame `0x10045620` (HE RVA `0x9410`) runs right after the ghost write.
  - **Shape:** it hides trees in the square rings r = 1 and 2 around each ghost record's footprint, diagonals
    included (`0x10045fed inc eax; cmp eax,2; jle 0x10045779`). For a 1x1 road tile that is the 5x5 square.
  - **Footprint size:** the rings start at the footprint's edges, with the type's W/H swapped for rotations 1 and 3.
    Every size is covered.
  - **Tiles skipped:** tiles outside the island, and for a road, the tiles of path records up to 4 before and 4 after
    (`0x100457fa`-`0x10045901`).
- **What a tree is.** An object whose first output goods (WARE[0], type `+0xac(0)`) is BAUM `0x46`
  (`0x10045961`-`0x10045967`). A young tree (`ROHSTWACHS`) is tested as id + 1 (`0x1004593b`). Flag bits play no part.
  The tree is removed from the ghost layer through island `+0x7c(x, y, 1)` = AnnoWelt `0x1008ee70`.
  - Trees: palms, broadleaf, jungle, steppe and dead trees are BAUM (P).
  - Bushes (Buschwerk 150-153, Flussbusch 189-196, Dschungelstrauch 248/249, JoshuaTree 239) have no WARE. So they
    hide only on the footprint (P).
  - Rocks are never hidden.
- **Which ghosts run it.**
  - Every building cursor (n = 1, the footprint from `0x10043e20`, hover path `0x10047853`-`0x1004790a`).
  - Roads (n = the placeable prefix from `0x1004b6e0`, costs ignored).
  - It returns early in these cases (D):
    - the armed type's first **input** goods is BAUM (`0x1004566e`, HE `0x9466`): the woodcutter Holzfaeller01, id
      801, which is the hut the owner calls the forester;
    - PRODTYPE above `0xe0`: walls (`MAUER` 257) hide nothing;
    - n = 0, no armed type, or no island and no city.
- **Blink.** The ring sets the ghost mask `+0x210`, not the blink mask `+0x218`. So the ring's trees stay hidden
  through the unaffordable blink, while footprint objects show again in the real-tile phase
  (`0x1009e374`-`0x1009e3b9`).
- **Refused.** Nothing is hidden: n = 0 returns at `0x10045637`, and buildings jump past both the ghost write and the
  ring (`0x10047557`, `0x100477a5`, `0x100478aa`).
- **Release.** The ring is not called. The ghost layers are cleared, so the ring's trees come back, and the
  footprint's are gone because the placed object stands there.
- **HE vs GOG.** The same rule and range.
  - HE calls the ring twice on press (`0xbe46`, `0xbe7a`), once per building in its multi-placement loop (`0xb8a7`),
    and skips the call at n = 0.
  - HE `Anlagen.addon` equals GOG `Anlagen.dat` for all nature types and for 801 and 1301 (P).
  - No file or setting names a radius (P).
- **Not read (L):** the rotation rewrite at `0x10047e80` (flag 8, may shift the ring by one tile on a non-square
  footprint). The HE clear (`0x53610`) and ghost write (`0x52ec0`) were matched by call shape only.

## The HE frames (H; `E:\1503_test_videos\ghost_hide_he\report.md`, crops and sheets beside it)

| # | Case | Frames | Result | Against the code |
|---|---|---|---|---|
| 1a | road drag, trees and firs | `roads_docks01` 329-434 s, fixed camera, 20 trees | distance <= 2: 2,135 of 2,136 tree-frames hidden, the 54 at (2, 2) diagonal included (not a diamond); distance 4: 20 of 2,571 (one spot, not viewed); distance 3: 9-13 %, mostly one fir likely misplaced by one tile | agrees |
| 1b | hiding follows the ghost | f29738 -> f29739 | a tree hides in the first frame the path comes in range | agrees |
| 1c | road, bushes and palms | `road_sea_dock` f14560 vs f14640; `roads_docks01` f29740 | bush on the ghost tile and a tree 2 away hidden; bushes 1-2 away and a palm 3 away kept | agrees (palm 3 away is outside the ring) |
| 2a | market house ghost | `he_01` f19840 vs f19120 | firs 2-4 tiles from the footprint stay drawn | **conflict**: Markthaupt 1301 (MARKT 34, input none) is not skipped by the code. Open; capture 1 |
| 2b | forester (woodcutter 801) ghost | `he_01` f29280 | trees 1-2 tiles away stay | agrees (input BAUM skip) |
| 5 | road release | `he_01` f33452 -> f33453 | trees beside the road reappear in the frame gold drops | agrees |
| 3, 4, 6, 7 | field ghost, rocks, refused ghost, lone road rotation | - | not in the footage | capture 2-6 |

## Capture requests for the owner (HE, default zoom, about 1 s per position)

1. **Market house and a pioneer house** (Pionierhaus 501): hover each with trees at exactly 1 and 2 tiles from the
   footprint, straight and diagonal; then place one and film the release. Settles row 2a.
2. **Rocks:** drag a road ghost, without placing it, past a large grey stone and a cliff edge at 1, 2 and 3 tiles.
   Then hover a pioneer house whose footprint touches the stone.
3. **Fields:** arm a potato field and hover it on trees, on a bush, and 1-2 tiles from trees; place one.
4. **Refused:** hover a road and a house on a blocked tile beside trees.
5. **Distance 3:** a lone road ghost exactly 3 tiles from an isolated fir, straight and diagonal.
6. **Lone road rotation:** one road tile over grass, rotate key 4 times about 1 s apart (evidence for
   ROAD-LONE-ROT-1).

The executor starts on steps 1-4 without them. A capture that contradicts the code is reported, not patched over.

## What the rebuild does today

- `collect_suppressed_object_indices` (`src/app/src/placement_ghost.cpp`) selects flag-`0x20` objects that a cover
  `overwrites()`.
- `Viewer::ghost_update_patch` (`src/app/src/viewer.cpp`) builds the covers: the building footprint, or the drawn road
  path plus a held road commit.
- There is **no ring**. The tests pin the footprint rule only: `ui_ghost2.script`, `ui_ghost2_occupied.script`,
  `placement_ghost_test.cpp` "ghost suppression, road path", `road_ghost_flicker.script`.
- OQ-910: a rock vanished under a refused road ghost on the build before ROAD-GHOST-RCA-1 (`pier01.mp4`, hover
  1280,564). The code selects no rock; not reproduced on current main.

## Goals and non-goals

- **Goals:**
  1. while a valid or phase-0 unaffordable ghost is shown, the trees (WARE[0] BAUM, young trees through id + 1) in
     the 2-tile ring around every drawn ghost record are hidden, for buildings and roads, with the original's skips;
  2. the footprint rule is unchanged: bushes on the footprint are hidden, bushes and rocks outside it stay drawn,
     rocks are never hidden;
  3. the ring's trees stay hidden through the blink; nothing is hidden for a refused ghost; at a release the ring's
     trees come back in the frame the placed object appears, and no footprint object is drawn in between;
  4. OQ-910 is closed or re-scoped with a reproduction on current main.
- **Non-goals:** the yellow refusal rectangle, the refused tail blink, the sea sand patch (OQ-775), piers and bridges
  (OQ-909), the lone road tile on uneven ground, re-shaping on demolition, HE's multi-placement.

## What to do

1. **Doc first.** Add the rule above to `docs/BUILDINGSOBJECTS.md` 10.2 (D addresses, P data, the H table). Replace
   the current "the preview hides the objects under its footprint" reading at its line ~613. Add an open question for
   row 2a and for `0x10047e80`.
2. **The tree test, data-driven.** A tree is a type whose first output goods is BAUM, or a ROHSTWACHS type whose
   id + 1 is one. Read it from the loaded `Anlagen` data (no id list in code).
   - Find where the rebuild already parses WARE: the `formats` Anlagen reader and `anlage_head_flags` beside it.
   - The skip test (armed type's first input goods is BAUM, PRODTYPE > `0xe0`) uses the same data.
3. **The ring.** In `collect_suppressed_object_indices` (or one helper beside it), add for each cover the tiles of rings
   1 and 2 around it, inside the island. Select the tree objects anchored there; keep the footprint selection as it
   is. Apply the road's ±4 path-record skip and the armed-type skips. Do not touch the `Scene`; the patch stays the only
   mechanism.
4. **Tests.** Unit cases in `placement_ghost_test.cpp` (use the appending `make_gelaende_payload`, GCC 13
   `-O3 -Wnull-dereference`):
   - a 1x1 road: trees at Chebyshev 1 and 2 hidden, the (2, 2) diagonal included, distance 3 kept;
   - a bush at 1 kept, on the tile hidden; a rock at 1 and on the tile kept;
   - a 2x2 house at rotation 0 and a 4x3 market at rotations 0 and 1: the ring around the rotated footprint;
   - the woodcutter (input BAUM) and a wall (PRODTYPE 257): no ring;
   - a young tree hidden through id + 1;
   - a refused ghost: nothing.

   Extend `ui_ghost2.script` with `tool.ghost.suppressed` counts for a house beside forest, and with the blink keeping
   the ring's trees hidden.
5. **Release.** Measure in a script: place a pioneer house 501 on forest (the `ui_ghost2.script` tile), then a road.
   Add a fact `tool.ghost.release_pops`: footprint objects drawn after the click before the placed object is
   presented. The ring's trees coming back at the release is the original's behaviour, not a pop.
   - If the count is above 0: hold the released building the way `road_commit_ghost_` holds a road (its footprint
     cover and the last patch until the picture shows it). Reuse that hold; no second mechanism.
   - Keep the patch across a zoom and a new drag during a hold (ORCH III, ROAD-GHOST-RCA-1 review).
6. **OQ-910.** On current main, hover a dirt road over the `pier01.mp4` rock (1280,564; map and camera from
   `pier01_work\`) until refused. Read the tile's object id and whether it is drawn. Close the OQ or re-scope it.

## Acceptance

- `docs/BUILDINGSOBJECTS.md` 10.2 holds the rule with its D/P/H evidence; row 2a and `0x10047e80` are open questions.
- The new unit cases and the scripts pass. `tool.ghost.release_pops == 0` and `tool.road.hold_tree_pops == 0`, also
  after a zoom and a new drag. `ui_ghost2`, `ui_ghost2_occupied` and `road_ghost_flicker` still pass.
- **Negative control:** the ring unit cases fail on the branch base.
- OQ-910 closed or re-scoped with its evidence.
- Checks:
  - changed lanes (app, viewer_wiring) green on msvc;
  - `tools/check_unix_warnings.sh` clean in WSL;
  - clang-format 23.1.3 clean;
  - the report lists `git diff --numstat` against the base.
- **Owner check in the viewer:**
  - a road dragged through forest clears the trees 2 tiles around it, and the bushes beside it stay;
  - a pioneer house on a forest edge beside a rock: the rock stays;
  - nothing flashes at the click.
