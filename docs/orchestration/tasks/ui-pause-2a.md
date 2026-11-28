# UI-PAUSE-2a: the pause box shows "Pause!" and "Continue game"

- **Status:** draft 2026-11-28 by the orchestrator. The owner chose to split the reviewed UI-PAUSE-2 into this packet,
  UI-PAUSE-2b (placement, `ui-pause-2b.md`) and UI-PAUSE-3 (the button, `ui-pause-3.md`). EGM review of the
  unsplit draft: `E:\anno1503\cache\egm\ui-pause-2\` (stages 5-9). It needs the owner's `/egm:egm-review`
  before release.
- **Lane:** the Windows executor. **Branch:** `task/UI-PAUSE-2a`, base origin/main.
- **Size:** one concern (two text indices and the records that state them), 1-2 h.

## The finding

The owner's test of `main` `d3f7bd3c` (`--play lan5 --ui classic --construction-menu on`, P pressed) shows the pause
box reading "Player bankrupt!" with a button labelled "Back". The original shows "Pause!" and "Continue game".

Evidence:
- **The owner's HE shot (German):** `E:\1503_test_videos\he_pause_menu_2026-11-28.webp`.
- **Our build's shots:** `E:\1503_test_videos\ours_pause_d3f7bd3c_paused.png`.
- **GOG's shot at 1024 x 768 (English, Wine runner, UI-1 round):**
  `E:\anno1503-worktrees\anno1503-UI-1\cache\orig\ui-1\shots\f15_pause.png`. It shows "Pause!" and
  "Continue game". This is the reference shot UI-PAUSE-1 measured; it is local only (`cache/` is git-ignored).

All evidence files are local to this PC.

## Cause (checked by the orchestrator, 2026-11-28)

- `data/ui/hud.txt` lines 97-98 set `pause_text ... text_section MESSAGEBOX text_index 27` and
  `pause_label ... text_index 19`. `text_index` is 0-based within the named section; both readers look the section up
  by its exact name and count every line:
  - `TexCache::text_line`, `src/app/src/ui_mock.cpp` 135-150, via `fixed_text_of` (639-645);
  - `texte_line`, `tools/test/ui_dynamic_draw_check.py` 73-85;
  - the format: `src/formats/src/text.cpp` 249-277.
- `python -I tools/text.py texte --full game/app/Texte.dat` lists `MESSAGEBOX` (56 lines, file line 2171), 0-based:
  16 "Continue game", 19 "Back", 24 "Pause!", 27 "Player bankrupt!".
- So the indices are wrong in our data, not in a rule of the original. UI-PAUSE-1 recorded 27/19 as glyph-exact on
  `f15_pause`. That record is wrong: the shot shows the strings at 24/16. An earlier note already had 24/16
  (open-questions.md 3489-3490, `docs/re/ui-options-mainmenu.md` 298).
- **Why the test passed:** the pause row of `ui_dynamic_draw_check.py` builds its expected image with `with_text`
  (88-105) from the same `hud.txt` index the build uses, so any string passes.
- **Other users:** only `pause_text` and `pause_label` use `text_section MESSAGEBOX` in `data/ui/`, `src/` and `tools/`.

## Goals and non-goals

- **Goal:** the two strings come from the right lines, every record that states 27/19 is corrected, and a test fails
  on a wrong string.
- **Not in this packet:** placement (UI-PAUSE-2b); the button's background, inner plate, label position and the
  parchment's fringe (UI-PAUSE-3); how P opens the box and what the button does (OQ-908); any change to how text is
  looked up.

## What to do

1. **Confirm the count** with `tools/text.py texte --full` on the game folder your build uses (`ANNO1503_GAME_DIR`).
   Quote the four lines in the report. If your folder gives other numbers, stop and report: the language or edition
   differs and the fix needs the owner.
2. **Fix the data:** `data/ui/hud.txt` line 97 `text_index 24`, line 98 `text_index 16`. Change no lookup code.
3. **Correct the records that say 27/19:**
   - the `hud.txt` comment, lines 93-96;
   - the `fixed_text_of` comment, `src/app/src/ui_mock.cpp` 637-638;
   - `docs/re/ui.md` §9.4, lines 1354 and 1360-1362 (say which shot and which strings, and that 27/19 was a miscount);
   - OQ-908, `docs/open-questions.md` 4101-4102.
4. **Make the test catch a wrong string.** In the pause row of `tools/test/ui_dynamic_draw_check.py`, assert that
   `texte_line(game_dir, "MESSAGEBOX", 24)` is `b"Pause!"` and `texte_line(game_dir, "MESSAGEBOX", 16)` is
   `b"Continue game"` when the game folder is GOG English. Detect that by the bytes of `MESSAGEBOX` line 0; on any
   other language, print a skip line and do not assert. Then assert that the row's `hud.txt` indices are 24 and 16, so
   that a later edit of `hud.txt` fails the test. Add a negative control in the row's existing style: index 27 must
   not equal `b"Pause!"`.
5. **Compare the glyphs with the original.** At 1024 x 768, take our build's paused frame (CPU window, `--ui classic`,
   default UI scale 1.0). Compare two rectangles with `f15_pause.png`:
   - the text row (232, 349, 579 x 25);
   - the label row (286, 523, 244 x 25).
   Compare only the pixels where our glyph is drawn (alpha > 0). Do it in a one-off script under `cache/` and put the
   counts in the report; it does not become a CI test, since the shot is not in git.

## Acceptance

- Step 1's four lines quoted.
- Step 5: 0 differing glyph pixels in both rectangles. A glyph that differs only where the parchment or the button
  behind it differs is not counted. Describe each such pixel group; the button background is UI-PAUSE-3's.
- `ui_dynamic_draw_check.py` passes with the new asserts and fails if `hud.txt` is set back to 27/19 (run it once that
  way and quote the failure).
- The msvc build, `viewer_wiring_ui_pause` and the dynamic draw check pass. `tools/check_unix_warnings.sh` passes in
  WSL; hosted CI passes on the exact head.
- A screenshot of the paused box at 1024 x 768, under `C:\Users\altin\Pictures\anno-review\UI-PAUSE-2a\`.
- The owner checks the pause box in the viewer before landing.
- The report follows the 2026-11-28 owner rules: a numstat line, no check edited just to make it pass, at most 2 fix
  rounds.

## Files

- Modify: `data/ui/hud.txt`, `src/app/src/ui_mock.cpp` (one comment), `tools/test/ui_dynamic_draw_check.py`,
  `docs/re/ui.md`, `docs/open-questions.md`, `docs/orchestration/REPORTS.md`.
- Create: nothing in git.
