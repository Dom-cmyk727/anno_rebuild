# UI-PAUSE-2a: the pause box shows "Pause!" and "Continue game"

- **Status:** released 2026-11-29 to the Windows executor, after the owner's EGM review (consolidated report
  `E:\anno1503\cache\egm\ui-pause-2a\consolidated_review_report.md`; its edits are applied here). Split from the
  reviewed UI-PAUSE-2 together with UI-PAUSE-2b (placement, `ui-pause-2b.md`) and UI-PAUSE-3 (the button,
  `ui-pause-3.md`).
- **Lane:** the Windows executor. **Branch:** `task/UI-PAUSE-2a`, base origin/main.
- **Size:** one concern (two text indices, the records that state them, and one test row), 1-2 h.

## The finding

The owner's test of `main` at `d3f7bd3c` (`--play lan5 --ui classic --construction-menu on`, P pressed) shows the pause
box reading "Player bankrupt!" with a button labelled "Back". GOG's English shot shows "Pause!" and "Continue game".

Evidence, all local to the owner's Windows PC:
- **The owner's History Edition (HE) shot, German:** `E:\1503_test_videos\he_pause_menu_2026-11-28.webp`.
- **Our build's shot:** `E:\1503_test_videos\ours_pause_d3f7bd3c_paused.png`.
- **GOG's English shot at 1024 x 768,** captured under Wine during the UI-1 work:
  `E:\anno1503-worktrees\anno1503-UI-1\cache\orig\ui-1\shots\f15_pause.png` (`cache/` is git-ignored). It shows
  "Pause!" and "Continue game". This is the shot UI-PAUSE-1 measured.

## Cause (checked by the orchestrator, 2026-11-28)

- `data/ui/hud.txt` lines 97-98 set `pause_text ... text_section MESSAGEBOX text_index 27` and
  `pause_label ... text_index 19`. `text_index` is 0-based within the named section. Two readers look the section up
  by its exact name and count every line, blank lines included:
  - `TexCache::text_line`, `src/app/src/ui_mock.cpp` 135-150, via `fixed_text_of` (639-645);
  - `texte_line`, `tools/test/ui_dynamic_draw_check.py` 73-85.
  The file format is `src/formats/src/text.cpp` 249-277.
- `python -I tools/text.py texte --full game/app/Texte.dat` lists `MESSAGEBOX` (56 lines, starting at line 2171 of
  `Texte.dat`), 0-based: 16 "Continue game", 19 "Back", 24 "Pause!", 27 "Player bankrupt!".
- The owner's run showed index 27 as "Player bankrupt!", so the owner's install counts the same as `game/app`.
- The indices are wrong in our data, not a quirk of the original's text lookup. The strings in `f15_pause` are the ones
  at 24 and 16. UI-PAUSE-1 most likely matched the literal strings and wrote down the wrong indices. An earlier entry
  already had 24/16 (`docs/open-questions.md` 3489-3490, OQ-684; `docs/re/ui-options-mainmenu.md` 298).
- **Why the test passed:** the pause row of `ui_dynamic_draw_check.py` builds its expected image with `with_text`
  (88-105) from the same `hud.txt` index the build uses, so the check passes for any index.
- **Other consumers of `text_section MESSAGEBOX`:** none in `data/ui/`, `src/` or `tools/`.

## Goals and non-goals

- **Goal:**
  - `pause_text` uses MESSAGEBOX index 24 and `pause_label` index 16;
  - the four records in step 3 are corrected (REPORTS.md history is not rewritten);
  - the pause row of `ui_dynamic_draw_check.py` fails on a wrong string on GOG English data.
- **Not in this packet:**
  - placement (UI-PAUSE-2b);
  - the button's background, the inner plate, the label's look and the parchment's fringe (UI-PAUSE-3);
  - how P opens the box and what the button does (OQ-908);
  - any change to how text is looked up: the original's own descriptor carries a MESSAGEBOX index
    (`docs/re/ui.md` 1349), so an index is the faithful form.

## What to do

1. **Confirm the count** on the game folder your build uses:
   `python -I tools/text.py texte --full "%ANNO1503_GAME_DIR%\Texte.dat"`. Quote lines 16, 19, 24 and 27 of
   `MESSAGEBOX` in your report in `docs/orchestration/REPORTS.md`. If your folder gives other strings, stop and report:
   the language or edition probably differs, and the fix needs the owner.
2. **Fix the data:** `data/ui/hud.txt` line 97 `text_index 24`, line 98 `text_index 16`. Change no lookup code.
3. **Correct the four records that say 27/19:**
   - the `hud.txt` comment, lines 93-96;
   - the `fixed_text_of` comment, `src/app/src/ui_mock.cpp` 637-638;
   - `docs/re/ui.md` §9.4, lines 1354 and 1360-1362:
     - name `f15_pause.png` and the strings at indices 24 and 16;
     - say that 27/19 was a miscount;
     - keep the measured positions and widths, which already fit these strings;
   - OQ-908, `docs/open-questions.md` 4101-4102. Line 4102's "no code or data stores 27 next to 19" was a search for the
     wrong values. Say so, and that it was not repeated for 24/16. Do not redo that research here.
   Also mark OQ-684's "`MESSAGEBOX` 24 / 16 assumed" (3489-3490) as confirmed by UI-PAUSE-2a. Leave REPORTS.md history
   (for example line 18410) as it is.
4. **Make the test catch a wrong string.** In `tools/test/ui_dynamic_draw_check.py`, before the pause row's png check
   (218-252), so that a missing capture cannot hide it:
   - **Language check:** if `texte_line(game_dir, "MESSAGEBOX", 16) != b"Continue game"` (exact match), the folder is
     not GOG English. Print a skip line for these checks and add no failure.
   - **String check:** otherwise, for `pause_text` and `pause_label`, read the element's index from the parsed
     `hud.txt` (`int(el["text_index"])`, as `with_text` does). Append to `failures` unless
     `texte_line(game_dir, el["text_section"], index)` is `b"Pause!"` and `b"Continue game"` respectively.
   - **Negative control:** a run of the check with `hud.txt` set back to 27/19 (see Acceptance). Add no fixed-index
     asserts.
5. **Compare the glyphs with the original** in a one-off script under `cache/ui-pause-2a/`. It is not a CI test, since
   the shot is not in git.
   - **Capture our frame** the way `ui_dynamic_draw_check.py` 172-183 does:
     - run `--play data/maps/lan5.txt --construction-menu on --renderer cpu`;
     - set `ANNO_DEV_SCRIPT=tools/test/viewer_wiring/ui_dynamic_draw_check.script` and `SDL_VIDEODRIVER=dummy`;
     - set `ANNO_DEV_SESSION` to a folder under `cache/ui-pause-2a/` so the capture is kept.
     Use its `hud_paused_live.png` (1024 x 768, default UI scale 1.0).
   - **The mask:** for each string, the alpha of `ui_layout.info_render_text` (`tools/ui_layout.py` 1424). Place it at
     `ui_layout.centred_text_x` (1453) inside the element's rectangle, as `with_text` (100-104) does.
     - Rectangles are (x, y, width x height), top-left origin: the text row (232, 349, 579 x 25) and the label row
       (286, 523, 244 x 25).
     - The strings land at (497, 349) and (350, 523), the positions UI-PAUSE-1 measured. UI-PAUSE-2b moves nothing at
       1024 x 768.
   - **Count** the pixels whose RGB differs at all between our frame and `f15_pause.png`, over the mask pixels with
     alpha 255. Report separately:
     - the pixels with partial alpha: their count and the largest channel difference;
     - the number of white glyph pixels in each rectangle, on both sides.

## Acceptance

- Step 1's four lines are quoted.
- Step 5: 0 differing pixels over the alpha-255 glyph mask in both rectangles, plus the partial-alpha and white-pixel
  counts.
- `ui_dynamic_draw_check` passes. Run it once with `hud.txt` set back to 27/19 and quote the failure, then restore.
- The checks:
  - the msvc build;
  - the CTest tests `ui_dynamic_draw_check` and `viewer_wiring_ui_pause_gpu` (it needs the GPU window,
    `RESOURCE_LOCK gpu`);
  - `tools/check_unix_warnings.sh` in WSL;
  - hosted CI on the exact head.
- A screenshot of the paused box at 1024 x 768, under `C:\Users\altin\Pictures\anno-review\UI-PAUSE-2a\`.
- The owner checks the pause box in the viewer before landing.
- The report follows the owner rules of 2026-11-28 (`docs/orchestration/TASKS.md`): a `git diff --numstat` line, no
  check edited just to make it pass, at most 2 fix rounds.

## Files

- Modify: `data/ui/hud.txt`, `src/app/src/ui_mock.cpp` (one comment), `tools/test/ui_dynamic_draw_check.py`,
  `docs/re/ui.md`, `docs/open-questions.md`, `docs/orchestration/REPORTS.md`.
- Outside git: the step 5 script and capture under `cache/ui-pause-2a/`, and the screenshot.
