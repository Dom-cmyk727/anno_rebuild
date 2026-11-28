# UI-PAUSE-3: the pause button looks like the original's

- **Status:** draft 2026-11-28 by the orchestrator, split from the reviewed UI-PAUSE-2 (EGM reports in
  `E:\anno1503\cache\egm\ui-pause-2\`). **Held:** step 1 runs first and decides whether the rest is needed. The
  rest needs the owner's `/egm:egm-review` before release, and lands after UI-PAUSE-2a and 2b.
- **Lane:** the Windows executor. **Branch:** `task/UI-PAUSE-3`, base origin/main after UI-PAUSE-2b.
- **Size:** step 1 alone, under 1 h. A fix, if needed, 2-4 h.

## The finding

The owner's maximised test of `main` `d3f7bd3c` (`E:\1503_test_videos\ours_pause_d3f7bd3c_paused.png`, 2576 x 1408,
GPU window) against HE (`he_pause_menu_2026-11-28.webp`):

- **A pale rectangle behind the button:** an opaque pale rectangle of about 240 x 65 at 1:1, with hard edges above and
  to the right of the frame. In HE the frame lies on the parchment.
- **An inner plate:** a lighter inner plate with a doubled thin line along the top and left of the button. HE shows
  one plaque with dark end caps.
- **The label sits low:** it sits against the bottom of the frame. In HE it is vertically centred.
- **Smaller differences:** the frame sits a few px right of HE's, and a thin pale fringe runs along the parchment's
  top edge.

GOG at 1024 x 768 (`E:\anno1503-worktrees\anno1503-UI-1\cache\orig\ui-1\shots\f15_pause.png`) shows none of these.
Its label "Continue game" sits at (350, 523), centred in the button (`docs/re/ui.md` 1362).

## What is known

- **Each defect has a candidate cause in the code.** None is confirmed.
  - **The pale rectangle:** the `.tex` header's colour key is not applied. Only RLE gaps become transparent
    (`src/assets/include/anno/assets/texture.hpp` 3-7, OQ-021). If `MESSAGEBOX_BUTTONS` 1513 stores its background in
    the key colour, it is drawn.
  - **The inner plate:** `data/ui/inc.txt` has two blocks with the same names. 2279-2280 has `MESSAGEBOX_BK` 1512 at
    579 x 386 and `MESSAGEBOX_BUTTONS` 1513 at 244 x 67; 2498-2499 has the same ids at 452 x 302 and 191 x 52, which
    may be another resolution. `MESSAGEBOX_BUTTON` (singular) id 508 is at 1851. HE's parchment is 1518
    (`docs/re/ui-options-mainmenu.md` 296).
  - **The low label:** `hud.txt` 98 puts the label row at y 523..548 inside the button's 500..567, which is centred. A
    low look would come from the glyphs or the blit: the CPU path draws the pause text with `blit_xrgb`, which
    overwrites instead of blending (`src/app/src/ui_mock.cpp` 1410, against the comment at 468-472).
- **The registered pixel check passed** (`ui_dynamic_draw_check.py` row 10, CPU, 1024 x 768, against the Python
  decoder). So these defects may show only on the GPU overlay or only in a large window.

## What to do

1. **Find which defects are real, and where** (no code change):
   - paused screenshots of our build at 1024 x 768, on the CPU window and on the GPU window, and at 2576 x 1408 on the
     GPU window;
   - compare each with `f15_pause.png` over the button (286, 500, 244 x 67), the label row (286, 523, 244 x 25) and
     the parchment's top 6 rows. Report a table: defect × (CPU 1024, GPU 1024, GPU 2576), present or absent, with
     the differing-pixel counts.
   - Decode `fenster.tex` 1513 (and 508) with `anno-dump` and report:
     - whether the pale rectangle's colour equals the header's colour key;
     - which pixels of the sprite carry it.

   **Then stop and report.** The orchestrator writes the fix steps from this table: a global colour key (it touches
   every sprite and needs every committed sprite figure re-checked), a per-element key, a sprite id change, or a GPU
   overlay fix. Each of these is a different packet.

## Acceptance for step 1

- The table, the screenshots under `C:\Users\altin\Pictures\anno-review\UI-PAUSE-3\` and the decoded key colour.
- No change to `src/` or `data/`.
- The report follows the 2026-11-28 owner rules: a numstat line, at most 2 fix rounds.

## Files

- Modify: `docs/orchestration/REPORTS.md` only.
