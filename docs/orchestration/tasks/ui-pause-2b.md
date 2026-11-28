# UI-PAUSE-2b: the pause box is centred in the window at every size

- **Status:** draft 2026-11-28 by the orchestrator, split from the reviewed UI-PAUSE-2 (EGM reports in
  `E:\anno1503\cache\egm\ui-pause-2\`). It needs the owner's `/egm:egm-review` before release, and lands after
  UI-PAUSE-2a (`ui-pause-2a.md`).
- **Lane:** the Windows executor. **Branch:** `task/UI-PAUSE-2b`, base origin/main after UI-PAUSE-2a.
- **Size:** one concern (where the pause box sits in a window larger than 1024 x 768), 2-3 h.

## The finding

- **Our build:** in a maximised window (2576 x 1408), the pause box stays at the top left, at its 1024 x 768 position
  (222, 191) (`E:\1503_test_videos\ours_pause_d3f7bd3c_paused.png`).
- **HE:** the owner's History Edition shot (`E:\1503_test_videos\he_pause_menu_2026-11-28.webp`, 2000 x 1056 as
  saved) shows the box in the middle of the window, with the map around it.

## What is known

- **The UI scale is not the cause.** The default UI scale is 1.0, the original's 1:1 UI (ADR 0004 R3, owner decision
  2026-11-14, `docs/adr/0004-ui-toolkit.md` 264-279). HE's scaling is the `--ui-scale` option (`src/app/src/cli.cpp`
  162).
- **The top-left position is a recorded choice, not a slip.** OQ-618 (`docs/open-questions.md` 3012) keeps pop-ups at
  their 1024 x 768 position because the rule was unread. `data/ui/hud.txt` 186-187 says the same.
- **(222, 191) is the centre of the whole 1024 x 768 window** for a 579 x 386 box: (1024-579)/2 = 222 and
  (768-386)/2 = 191 (`docs/re/ui.md` 1342).
- **HE centres on the whole window, not on the play area.** The orchestrator measured the HE shot roughly: the
  parchment's centre is near (993, 530) against the window centre (1000, 528); the play area without the right panel
  would centre near x 898. This needs a precise measurement (step 1).
- **One placement path draws and hit-tests every element.** `hud.txt` gives each element an `anchor`, which
  `UiPlacement::place` (`src/app/src/ui_layout.cpp` 122-136) turns into an offset in a larger layer.
  - Both pause draw blocks go through it: CPU `ui_mock.cpp` 1402-1413, GPU overlay 1658-1669.
  - So does the click: `ui_hit` (`ui_layout.cpp` 165-184) maps a press into the parchment's 1024 x 768 coordinates,
    and `viewer.cpp` 2243-2256 tests `pause_button` there.
  - Anchors today: absent (stays), `right`, `bottom`, `right-bottom`, `after-statusbar` (`data/ui/README.md` 45-53).
    There is no centre.

## Goals and non-goals

- **Goal:** one new anchor value, `centre`, that moves an element by half the layer's extra width and height, set on the
  four pause elements. It gives (222, 191) at 1024 x 768 by construction.
- **Not in this packet:** the strings (UI-PAUSE-2a); the button's look and the inner layout (UI-PAUSE-3); the rating
  screen, which OQ-618 also names (leave it at its position, and say so in OQ-618); how P opens the box (OQ-908).

## What to do

1. **Measure HE.** On `he_pause_menu_2026-11-28.webp`, find the parchment's bounding box (its opaque art against the
   map) and the window size as saved. Report the parchment's centre against the window centre and against the play
   area's centre (the window minus the right panel and the bottom status bar).
   - Window centre within 4 px (the shot is a lossy, scaled .webp): go on.
   - Anything else: stop and report; the owner decides.
2. **Add the anchor `centre`:**
   - `UiAnchor` in `src/app/include/anno/app/ui_layout.hpp` 23-35;
   - `to_anchor` and the parser's error text in `src/app/src/ui_layout.cpp` (62-72, 409-416, and the same text at
     about 600 and 830);
   - `UiPlacement::place`: `{x + dx / 2, y + dy / 2}`, integer division of the non-negative extra size. State that
     rounding in the README;
   - the grammar in `data/ui/README.md` 45-53.
   `tools/ui_layout.py` does not place by anchor (no `after-statusbar` in it), so it needs no change.
3. **Set `anchor centre`** on `pause_parchment`, `pause_button`, `pause_text` and `pause_label` in `data/ui/hud.txt`
   (91-98). All four need it, because `ui_hit` maps the button through the parchment's offset. Update the comment at
   186-187. Change no pause coordinate in `ui_mock.cpp` or `viewer.cpp`.
4. **Tests:**
   - a unit case in `src/app/tests/ui_transform_test.cpp`, which already tests `UiPlacement` (no anchor has a unit case
     yet): `centre` gives
     (222, 191) for the parchment at 1024 x 768 and (222 + 776, 191 + 320) at 2576 x 1408;
   - in `tools/test/viewer_wiring/ui_pause.script`, after the existing 1024 x 768 proofs, `resize 2576 1408`, pause,
     click the moved button's centre ((286 + 776 + 122, 500 + 320 + 33)) and expect `game.paused == 0`. Then pause
     again and click the button's old 1024 position (408, 533) and expect it still paused. Do not reuse
     `click_px 790 200`: at that size the point is not in the box.
5. **Docs:** resolve OQ-618 for the pause box (rule, the measurement of step 1, the rating screen left open). Correct
   `docs/re/ui.md` line 98, which says the parchment "hides the map": GOG at 1024 x 768 shows map around it too
   (`f15_pause.png`).

## Acceptance

- Step 1's measurement in the report.
- The unit case and `viewer_wiring_ui_pause` pass; the 1024 x 768 proofs in the script still pass unchanged.
- The dynamic draw check still passes at the reference size (the anchor moves nothing at 1024 x 768).
- Screenshots of the paused box at 1024 x 768 and 2576 x 1408 (GPU window), next to the HE shot, under
  `C:\Users\altin\Pictures\anno-review\UI-PAUSE-2b\`.
- The msvc build, `tools/check_unix_warnings.sh` in WSL, and hosted CI on the exact head.
- The owner checks the box in a maximised viewer before landing.
- The report follows the 2026-11-28 owner rules: a numstat line, no check edited just to make it pass, at most 2 fix
  rounds.

## Files

- Modify: `src/app/include/anno/app/ui_layout.hpp`, `src/app/src/ui_layout.cpp`, `data/ui/hud.txt`,
  `data/ui/README.md`, `src/app/tests/ui_transform_test.cpp`,
  `tools/test/viewer_wiring/ui_pause.script`, `docs/open-questions.md`, `docs/re/ui.md`,
  `docs/orchestration/REPORTS.md`.
