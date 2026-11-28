# ROAD-GHOST-FLICKER-1: make the road ghost never show unshaped pieces, and never misrender as a wrong-colored patch on open sea

**Why this matters:** the road-placement preview is what a player watches while deciding where to build. It
flipping between correct and wrong shapes (rows 2, 3 below), or misrendering as a wrong-colored patch instead of
the correct ghost on open sea (row 13(a) below), makes dragging a road hard to read correctly while it's
happening.

- **Status:** reviewed 2026-11-29. The owner had the Windows executor run `/egm:egm-review` on it (5 rounds, stopped
  by the owner before full convergence; reports in `E:nno1503-worktreesoard\cache\egmoad-ghost-flicker-1\`),
  and the orchestrator checked the edits. Queued for the Windows executor after UI-PAUSE-2a. The owner asked for it
  ("write the flicker packet", 2026-11-28) and confirmed the 7:26 reaction was to the road on the water (report
  row 12).
- **Lane:** the Windows executor (the UI lane is offline; the change is in `src/app`).
- **Branch:** `task/ROAD-GHOST-FLICKER-1`, base origin/main.
- **Size:** one concern (what the road ghost draws between the pointer and the sim's answer), about 4-6 h after the
  review added the hold state, the sea verb, the pixel checker and the app test.

Paths: evidence files are relative to `E:\1503_test_videos\road_sea_dock_work\`; doc and code paths are relative to the
repository root.

## The findings

From the owner's narrated test `road_sea_dock.mp4` (build `main` `d3f7bd3c`, `--water enhanced`; report
`road_sea_dock-report.md`):

- **Row 2: a single road tile flips its rotation while the pointer moves**, at cursor rotations 0 and 2, not at 3.
  Evidence: `crops/lone_tile_flip_f1609-1611_x2.png`, `crops/lone_tile_flip_rot2_f3857-3859_x2.png`,
  `crops/lone_tile_rot3_stable_f3647-3649.png`. The History Edition (HE, the owner's live-test reference build)
  keeps one orientation (`sheets/flick_150_00.png`).
- **Row 3: while dragging, the whole path switches to unshaped pieces for some frames** (every tile in the cursor's
  rotation, the corner missing). Over f6920-6949 the shaped path shows in 4 of 30 frames. The hover tile is **constant**
  over f6926-6929 and f6936-6941 while the picture still falls back to unshaped. Evidence: `sheets/road_6920x30.png`,
  `crops/lturn_unshaped_f5767-5770.png`; 94 flicker groups (`scan/flicker_events.csv`).
- **Row 13(a): valid ghost tiles far out on open sea draw as a sand-coloured patch** in Enhanced water during the
  drag. The owner's "did you see that" (7:26) was this (owner, 2026-11-28). Evidence:
  `crops/sea_road_ghost_f35580-35582_x2.png`, `sheets/flick_436_00.png`. ROAD-WATER-ORDER-1 found a **settled**
  single-tile hover ghost on a sea tile hidden in Enhanced water — a hypothesis, not yet confirmed; step 5 below
  tests it directly.

## What the code does today

- **The answer comes once per sim turn.** `Viewer::ghost_refresh` (`src/app/src/viewer.cpp` 3067-3112) builds the
  path from `DevInput::road_preview_placements` (cursor rotation, not reshaped), requests a probe
  (`PlayRunner::request_road_probe`) and takes the snapshot's answer only when `snap->road_probe->probe == probe`.
  The sim thread fills the answer in `one_turn` (`src/app/src/play.cpp` 1156, `fill_road_probe` 1441), once per
  `mp_turn_real_ms` = 100 ms (`src/sim/include/anno/sim/clock.hpp` 71). Between turns it answers only while paused
  (`answer_inspection_while_paused`, play.cpp 1629, called at 667). The running loop sleeps in `mp_step_real_ms` =
  10 ms steps (play.cpp 685-696) without answering.
- **Until then the unshaped records are drawn.** `road_ghost_previews` (viewer.cpp 3037-3065) draws
  `road_ghost_path_` whenever `road_ghost_shaped_` is shorter than the path. That is rows 2 and 3's first cause: a
  lone straight is reshaped to rotation 3 (`sim::reshape_road_path`, `src/sim/src/road_shape.cpp`; BUILDINGSOBJECTS
  10.1 item 8), so only cursor rotation 3 looks steady.
- **The second cause of row 3 is not found** (constant hover, the answer lost again after one shaped frame).
  Candidates: another snapshot publish without `road_probe`; the probe's records changing from frame to frame.
- **The road ghost is a window overlay, like the building ghost.** It goes into the frame's `overlay` sprite list
  (viewer.cpp 4476-4482, `GpuCompositor::render`'s `overlay`, `src/render/include/anno/render/gpu.hpp` 613) and,
  on the CPU path, `blend_preview` (viewer.cpp 4898-4905). It is **not** written into the island's tile objects:
  BUILDINGSOBJECTS 10.1 item 9 describes the original. So OQ-775 (the ghost's submerged pass) may apply to road
  ghosts, which revises ROAD-WATER-ORDER-1's scope note in `docs/open-questions.md` OQ-775 (updated on the board
  with this packet).
- **What the original does:** it reshapes and draws the ghost in the same frame (`0x1004b7f0`, `0x1004b762`,
  `0x1007cc40`; 10.1 items 7-9). No unshaped frame exists there.

## Goals and non-goals

- **Goals:**
  - no frame ever draws unshaped road records — this holds regardless of whether row 3's second, unfound cause
    (above) is ever found, since the hold-last-shaped fix is cause-agnostic;
  - the ghost's answer follows the pointer within one sim poll (10 ms), not one turn — **this latency goal is
    not shown to be cause-agnostic**: if row 3's second, unfound cause turns out to be a stray/racing publish,
    it could still violate this goal even after the hold-last-shaped fix; step 3's investigation should confirm
    or scope this before the goal is called met;
  - before any shaped answer exists yet for a drag (its very first frame), draw nothing rather than a stale
    ghost from a previous, unrelated placement;
  - the cause of 13(a) is named with evidence; it is fixed here only if the cause is this lag, otherwise step 5
    records it as OQ-775's own finding.
- **Non-goals (not in this packet):** the lone tile's rotation choice (row 2's owner question: the original's
  rotation 3 or the panel's rotation; the faithful rule stays until the owner picks); OQ-910 (the rock); OQ-775's
  fix itself (deferred to RENDER-DIRECT-3); piers (OQ-909); the hitches (rows 5, 7: a drag-frame perf hitch and a
  construction-UI stall, per `road_sea_dock-report.md` rows 5 and 7 — perf-only, not investigated against this
  packet's own code paths).

## Alternatives considered

- Client-side prediction/extrapolation of the ghost shape between turns was rejected: `reshape_road_path` needs
  live sim state (neighbouring placed tiles). The viewer only holds a snapshot from its last matched turn/poll
  (line 40) — not continuous access fast enough without a probe round-trip — so this is a freshness gap, not a
  capability gap, but the gap is real either way.
- A brand-new publish path was rejected in favor of reusing `answer_inspection_while_paused`, to avoid adding a
  third independent call site. This reduces the surface area around row 3's second, unfound cause rather than
  fixing a confirmed cause — the candidates named above are themselves unconfirmed.
- The original's synchronous same-frame reshape-and-draw (above) — the one documented zero-flicker baseline —
  was not replicated: sim and viewer run on separate threads here, unlike the original, so a same-frame answer
  would require blocking the viewer on the sim thread every frame.

## Risk and mitigation

- **Risk (frequency):** answering the probe every 10 ms poll instead of once per 100 ms turn means
  `answer_inspection_while_paused`'s snapshot clone/publish can run up to 10x more often during a drag, from a
  second control-flow context (running, not just paused) it wasn't written for. Calling it from a second context
  is itself close to the row 3 candidate cause named above ("another snapshot publish without `road_probe`") —
  not shown to be free of that interaction.
  **Mitigation:** step 3's logging (per-frame probe sent / snapshot's probe / publishing site) should explicitly
  check whether the running-loop's new call recreates or interacts with that candidate cause, not just
  characterize it in isolation.
- **Risk (volume):** publish volume/throughput during a drag is not bounded or tested. No evidence in the
  findings above shows this as an actual problem (unlike unshaped_frames/probe_lost, which are measured in step
  1) — a volume counter with an arbitrary budget would be complexity ahead of a proven bottleneck.
  **Deferred, not mitigated here:** if the owner's manual check (Acceptance) or step 6's tests surface a real
  perf regression, open a follow-up ticket to measure and bound publish volume then, with real numbers instead
  of a guessed budget.
- **Risk (no prior answer):** at the very start of a drag, before any shaped answer has matched, "hold last
  shaped" has nothing to hold.
  **Mitigation:** draw nothing in that case; step 6's tests should include it as its own case.

## What to do

1. **Measure first.** `ghost_refresh` has no member carrying state from the previous call to this one (its
   `prev_draw`/`prev_path_size` locals are snapshotted from the current call's own members, before they're
   overwritten, not from an earlier frame) — add two new members, `prev_hover_` and `prev_road_probe_matched_`,
   set at the end of `ghost_refresh` to this call's hover tile and `road_probe_matched_`. Add a counter fact
   `tool.road.unshaped_frames`: frames whose drawn road ghost used `road_ghost_path_` while armed with a
   non-empty path (viewer.cpp 3046). Add `tool.road.probe_lost`: frames where `*hover == prev_hover_` but
   `road_probe_matched_` (set at viewer.cpp 3093) went from `prev_road_probe_matched_ == true` to `false` this
   call. There is currently no doc indexing `tool.*` dev-script facts (`docs/ui.md` does not exist; the nine
   existing `tool.road.*` facts — `dragging`, `path`, `ready`, `valid`, `affordable`, `unaffordable`, `drawn`,
   `commit_matched_preview`, `shaped` — are only named in `viewer.cpp` 3753-3782 and in the `.script` files that
   read them) — name both new facts as a comment beside that existing block instead of in a doc; a facts-index
   doc is a separate follow-up, not this packet.
2. **The script.** Add `tools/test/viewer_wiring/road_ghost_flicker.script` (registered in `src/app/CMakeLists.txt`
   like `viewer_wiring_ui_roads_shape`, CMakeLists 528-540). It arms dirt road 2520 as `ui_roads_shape.script` does,
   then:
   - moves a single tile across five land tiles, one tile per rotation in the order 0, 1, 2, 3, then a fifth tile
     reusing rotation 3 to confirm it stays stable twice, with `hover-land`, **no** `wait fact tool.road.ready`
     between moves, one frame each; before each of the four distinct-rotation moves' screenshots and the fifth
     move's check, `wait fact tool.road.ready == 1` once (this one wait is the screenshot-readiness gate, not a
     per-move gate — it does not contradict "no wait... between moves," which is about not waiting before the
     *next move*) so the shaped answer has actually landed, then screenshot; `tool.road.shaped` encodes only
     `type:rotation`, not coordinates (viewer.cpp 3768-3782), so it reads identically for the fourth and fifth
     moves if rotation 3 really is stable — the fifth move's stability check is `note fact tool.road.shaped` after
     the fourth move, then `expect fact tool.road.shaped same` after the fifth (`dev_script.cpp` 943, 963), no
     screenshot needed. Four screenshots total, matching Acceptance below.
   - drags an L of at least 8 tiles with `ldown-land`, `lmove-land` one tile per frame, then holds still 30 frames;
   - drags from the island's shore onto open sea: `ldrag_px` cannot do this (it is a single press/motion/release
     between two fixed pixels, not an incremental walk — `dev_script.cpp` 690-719), so add a new `lmove-sea` verb
     (next to `hover-sea`, mirroring `lmove-land`'s pattern — `dev_script.cpp` arity list 278-280, dispatch
     768-800), one tile per frame;
   - reads both counters and takes three screenshots of the sea drag per water style (shore tile, mid-drag over
     sea, drag's final settled tile; six screenshots total across both styles, step 5 below).
   Run it on this packet's own branch right after steps 1-2 land, before step 4's fix (the owner's narrated-test
   build, `d3f7bd3c` at line 20, is the video evidence's provenance only — the counters and `lmove-sea` verb don't
   exist on `origin/main` itself, so this pre-fix baseline can only run once they're added here) and record both
   counters. Expect `unshaped_frames > 0`; if it comes back 0, the script isn't reproducing rows 2/3 and needs
   fixing before continuing.
3. **Find the second cause** (only if `probe_lost > 0`): log per frame the probe sent, the snapshot's probe and which
   site published the snapshot (`one_turn` or `answer_inspection_while_paused`). Name the cause with the log lines.
   Fix it if it is in `play.cpp` or `viewer.cpp`; otherwise stop and report. **Unconditionally after step 4
   lands** (regardless of whether this step found and fixed a cause, or stopped and reported), re-run this same
   logging once more specifically to check whether the running-loop's new call (step 4) recreates or interacts
   with the candidate cause named here ("another snapshot publish without `road_probe`") — keep the logging only
   for this re-run, then remove it; it is not meant to ship.
4. **The fix:**
   - **Answer between turns.** In the running loop's wait (play.cpp 685-696), answer a changed probe before
     sleeping, with the same function the pause uses (`answer_inspection_while_paused`, which also answers the
     current inspection and build probes, not just the road probe — calling it unpaused means those two also get
     answered on every running-loop poll instead of only while paused; not a goal of this packet, but note it as
     an accepted side effect in the report rather than leaving it undiscovered). The sim's state is only read,
     never changed, so turns, checksums and replays are *expected* to stay the same; step 6 adds one new test
     case that checks this for the running-loop path specifically (not a claim that every sim test re-verifies
     it generally — those tests were already passing and are expected to keep passing unchanged, per Acceptance).
   - **Add the state the hold needs.** `road_ghost_path_` is overwritten with the fresh hover's path on every
     call (viewer.cpp 3080), before any comparison could run, and nothing today stores the path/probe a
     currently-held `road_ghost_shaped_` corresponds to. Add a new member `road_ghost_shaped_path_` (the
     `RoadPathProbe` or path the held `road_ghost_shaped_` was validated against), set only when
     `snap->road_probe->probe == probe` is true (next to the existing assignment at viewer.cpp 3089-3090), never
     overwritten on a mismatch.
   - **Fix the clear that currently defeats this.** `ghost_refresh` (viewer.cpp 3086) unconditionally runs
     `road_ghost_shaped_.clear();` before checking whether the snapshot matches — change this so a mismatch no
     longer clears `road_ghost_shaped_` or the new `road_ghost_shaped_path_`.
   - **Never draw unshaped records.** Each call, compare this frame's freshly rebuilt `road_ghost_path_` (from
     `road_preview_placements(*hover)`, viewer.cpp 3080-3081) against `road_ghost_shaped_path_`. While a new
     answer is pending and they're equal, keep drawing `road_ghost_shaped_` (its records and count) instead of
     `road_ghost_path_` — this also means `road_ghost_previews`'s shaped-vs-unshaped selection (the size
     comparison at viewer.cpp 3046) must switch to this path-equality check instead. The moment they differ (tile
     moved, or cursor rotation changed the path shape), treat the held answer as unrelated, clear it, and draw
     nothing (same rule as "before the first answer of a drag"); the verdict/plan path (viewer.cpp 3092-3108)
     runs with no verdict on that frame, same as today's "no match" case — no change needed there.
   - Add a new fact `tool.road.drawn_shaped`: 1 for a frame that drew `road_ghost_shaped_` (held or fresh) per
     the rule above, 0 otherwise — distinct from `tool.road.drawn` (counts any preview, shaped or unshaped) and
     from `tool.road.shaped` (now populated whenever `road_ghost_shaped_` is non-empty, including held-but-
     unrelated frames, so it alone can't confirm what was actually drawn). Run the script again: `unshaped_frames`
     must be 0 and `tool.road.drawn_shaped == 1` for at least one frame per continuous hover-without-tile-change
     span; `probe_lost`'s target depends on step 3 (Acceptance, below) — this step does not require it to reach
     0 on its own.
5. **13(a), the sea patch.** With the fix in, repeat the sea drag in Enhanced and in Original water (`--water
   original|enhanced`, `src/app/src/cli.cpp`), under the CPU render path (`SDL_VIDEODRIVER=dummy`, the script
   harness's default), which exercises `blend_preview` (viewer.cpp 4898-4905) — *a* path the ghost overlay draws
   through on this build, not verified here against the separate GPU compositor overlay path (viewer.cpp
   4476-4482); if the owner's manual check (Acceptance) later shows a GPU-only discrepancy, that's a follow-up,
   not this packet. Add a companion Python checker, `tools/test/viewer_wiring/road_ghost_flicker_pixel_check.py`
   (same pattern as the existing pixel-check scripts registered at CMakeLists.txt 521-540), that takes each of
   the three per-style screenshots (not a continuous per-frame sample — the script only captures three points per
   style), averages RGB over the ghost's screen rect in each, and compares against a reference sand-color sample
   averaged once from the existing evidence crop (`crops/sea_road_ghost_f35580-35582_x2.png`) using the same
   method: a Euclidean RGB distance under 30 (chosen to tolerate anti-aliasing/compression noise while still
   rejecting a genuinely different color; tune against the evidence crop if it over- or under-fires) to that
   reference counts as "patch" in that screenshot, at or above it counts as "no patch."
   - **No patch in any frame:** treat the lag as the cause (no further confirmation planned beyond this test).
     Record it in OQ-775's scope note.
   - **Patch still there:** the lag is not the (sole) cause; record this as evidence toward OQ-775's submerged-pass
     hypothesis (still not confirmed by this alone) rather than as a settled cause. Do not fix it here. Record in
     OQ-775 that road ghosts reach it, with the screenshots, and stop that finding.
6. **Determinism and old tests.** `PlayRunner` (the class holding the running loop and `answer_inspection_while_paused`)
   is an app-layer class (`src/app/include/anno/app/play.hpp`, defined in `play.cpp`), not sim-layer, so
   `anno_sim_tests` cannot reach it — add the new case to `src/app/tests/play_test.cpp` (not `play_load_test.cpp`,
   which is for scenario loading, not runtime polling): run the running (non-paused) loop's per-poll path with a
   changed probe and confirm that `PlayRunner::state_hash()` (`play.hpp` 575, the world's own hash; `PlaySnapshot`
   carries no checksum) after N turns is identical with and without the extra answers, and that the answer equals
   the paused-path answer for the same input, since no such case exists today. Separately, every *sim* test (`anno_sim_tests`) must stay unchanged,
   since the sim's own state and code are untouched. Also add the no-prior-shaped-answer case to the script: on
   a drag's very first frame, before any probe has matched (`tool.road.drawn_shaped == 0` and no screenshot
   content), draw nothing — check this via the fact, not only a screenshot, since step 4's running-loop answer
   could in principle land within the same poll and isn't otherwise guaranteed not to. Run the gates below.

A stop ends only its own finding; the others are still worked through.

## Acceptance

- `tool.road.unshaped_frames == 0` in the new script, with the before-fix number in the report, **and**
  `tool.road.drawn_shaped == 1` for at least one frame per continuous hover-without-tile-change span (the shaped
  ghost positively confirmed drawn, not merely absent, per step 4's last bullet).
- `tool.road.probe_lost == 0` **only** when step 3 confirms and fixes the second cause; if step 3 stops and
  reports instead (line 154), record the before/after `probe_lost` count in the report rather than requiring it
  to reach zero. (This is the sole acceptance line for `probe_lost`; step 4's own bullet does not also require
  it unconditionally.)
- The lone tile shows one orientation at every cursor rotation (the reshaper's rotation 3): four screenshots (one
  per rotation 0, 1, 2, 3).
- The first frame of a drag, before any probe has matched, draws nothing (step 6's added case): one screenshot.
- 13(a): which outcome of step 5, with six sea-drag screenshots (shore tile, mid-drag, settled — three per water
  style, both styles).
- Changing any existing test, oracle or spec to pass is out of scope (owner rule 2026-11-28). Existing scripts that
  `wait fact tool.road.ready == 1` must still pass unchanged.
- **Gates:**
  - the msvc build;
  - `anno_app_tests`, `anno_sim_tests`, the `viewer_wiring_ui_roads*` tests and the new script;
  - `tools/check_unix_warnings.sh` in WSL;
  - clang-format 23.1.3;
  - hosted CI on the exact head.
- **Owner check:** the owner drags roads in the viewer, on land and onto the sea, before landing — no flicker
  between shaped and unshaped pieces at any point during the drag, and (only if step 5 landed on "No patch in
  any frame") no wrong-colored patch where a valid ghost should show; if step 5 instead stopped on "Patch still
  there" (deferred to OQ-775), the owner check isn't expected to show a fix for that case.
- The report is appended to `docs/orchestration/REPORTS.md` under the 2026-11-28 owner rules (numstat line, no check
  edited to pass, at most 2 fix rounds).

## Files

- `src/app/src/viewer.cpp` (counters, `prev_hover_`/`prev_road_probe_matched_`, the new `road_ghost_shaped_path_`
  member, the `ghost_refresh` clear-on-mismatch fix, last-shaped hold), `src/app/src/play.cpp` (answer between
  turns), `src/app/src/dev_script.cpp` (the new `lmove-sea` verb), `src/app/CMakeLists.txt`,
  new `tools/test/viewer_wiring/road_ghost_flicker.script`,
  new `tools/test/viewer_wiring/road_ghost_flicker_pixel_check.py` (step 5's patch detection),
  `src/app/tests/play_test.cpp` (step 6's running-loop determinism case).
- `docs/BUILDINGSOBJECTS.md` 10.1 item 9 (the road ghost now follows the pointer without an unshaped frame — add
  this as a new sub-point under item 9, which currently only describes the original; already covered in steps 1
  and 4 above, text written once the fix is verified), `docs/open-questions.md` OQ-775 (step 5's outcome),
  `docs/orchestration/REPORTS.md`.
