# Review: ROAD-WATER-ORDER-1 (5caa09e3) and ROAD-GHOST-ROCK-1 (3c5822fc), 2026-11-28

Orchestrator ORCH III. Both branches docs-only, base `31961ea4`, hosted CI green on the exact heads
(runs 46159078485 and 46167266837).

## Numstat against the base

- ROAD-WATER-ORDER-1: `BUILDINGSOBJECTS.md` +4-1, `open-questions.md` +29-0, `REPORTS.md` +73-0, `render/depth.md`
  +3-0. The one deleted line is gap 5's table row, replaced by its extended version.
- ROAD-GHOST-ROCK-1: `open-questions.md` +21-0, `REPORTS.md` +45-0. (The report says +19 for the OQ file; the diff is
  +21.)

## ROAD-WATER-ORDER-1: accepted

- **Pier gate, finding (b):** checked against the sheet itself
  (`E:\1503_test_videos\road_sea_dock_work\sheets\he_road_to_dock_472_478_484_489.png`) and report row 14. The sheet
  shows pier pieces over the declining shore and dirt road resuming on flat ground; that the **drag** made them rests
  on the owner's narration (8:16-8:24), and `docs/re/road-placement.md` already puts `PIER` `0x4087` in the road class.
  Tagged H, with the code path left open as OQ-909. Accepted as docs-only.
- **Ghost, finding (a):** the coverage result (hidden in Enhanced, faint through Original's checkerboard) and the
  OQ-775 scope note (road ghosts are island tile objects, not the building-ghost patch) agree with
  `BUILDINGSOBJECTS.md` 10.1 item 9. **Overclaim corrected at landing:** the probe's "inside" tile (1050, 442) was
  chosen by island 1's rectangle (`hud.status.island == 1`), not by the player's territory, so "the sim's territory
  gate is faithful" is not shown. OQ-775's note now says the rectangle and that territory was not checked. A sea tile
  inside the rectangle but outside the Kontor's radius would settle it; that goes with the road-ghost flicker packet.
- Row 12's question (7:26 "did you see that") stays with the owner.

## ROAD-GHOST-ROCK-1 (OQ-910): filed, hypothesis corrected

- The suggested fix (add `Refused` to the guard at `viewer.cpp:3159`) cannot hide or show a rock by the OQ's own
  premise: rocks have bit `0x20` clear, so the patch pass never selects one. Added an orchestrator note to OQ-910:
  check the road path first (road ghosts are written as island tile objects; the picture diffs road objects and
  cleared scenery markers), and read the hidden object's id to tell a `0x10` rock from `0x20` scenery.
- Queued as a small investigate-then-fix packet for the UI lane next to the road-ghost flicker finding (report rows
  2, 3), not released now.

## Orchestrator edits in the landing commit (owner second review, harness item 11)

- `docs/open-questions.md`: OQ-775 scope note wording (rectangle, territory unchecked); OQ-910 review bullet.
- This file.
