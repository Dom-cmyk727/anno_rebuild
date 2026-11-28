# ROAD-GHOST-FLICKER-1: make the road ghost never show unshaped pieces, and never misrender as a wrong-colored patch on open sea

**Why this matters:** the road-placement preview is what a player watches while deciding where to build. It
flipping between correct and wrong shapes (rows 2, 3 below), or misrendering as a wrong-colored patch instead of
the correct ghost on open sea (row 13(a) below), makes dragging a road hard to read correctly while it's
happening.

- **Status:** draft 2026-11-28 by the orchestrator. The owner asked for it ("write the flicker packet", 2026-11-28)
  and confirmed the 7:26 reaction was to the road on the water (report row 12). It needs the owner's
  `/egm:egm-review` before release.
- **Lane:** the Windows executor (the UI lane is offline; the change is in `src/app`).
- **Branch:** `task/ROAD-GHOST-FLICKER-1`, base origin/main.
- **Size:** one concern (what the road ghost draws between the pointer and the sim's answer), about 2-4 h.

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
  10 ms steps (play.cpp 684-695) without answering.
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
- **Risk (volume):** publish volume/throughput during a drag is not bounded or tested.
  **Mitigation:** step 4 should add a publishes-per-drag (or per-second) counter with an explicit budget, not
  only a latency check — latency and throughput are different metrics, and a latency-only check would miss a
  volume regression.
- **Risk (no prior answer):** at the very start of a drag, before any shaped answer has matched, "hold last
  shaped" has nothing to hold.
  **Mitigation:** draw nothing in that case; step 6's tests should include it as its own case.

## What to do

1. **Measure first.** Add a counter fact `tool.road.unshaped_frames`: frames whose drawn road ghost used
   `road_ghost_path_` while armed with a non-empty path (viewer.cpp 3046). Add `tool.road.probe_lost`: frames where the
   hover and path are unchanged from the previous frame but `road_probe_matched_` went from 1 to 0. Name both in
   `docs/ui.md` where the other `tool.road.*` facts are listed.
2. **The script.** Add `tools/test/viewer_wiring/road_ghost_flicker.script` (registered in `src/app/CMakeLists.txt`
   like `viewer_wiring_ui_roads_shape`, CMakeLists 528-540). It arms dirt road 2520 as `ui_roads_shape.script` does,
   then:
   - moves a single tile across five land tiles at cursor rotations 0, 1, 2, 3 with `hover-land`, **no**
     `wait fact tool.road.ready` between moves, one frame each;
   - drags an L of at least 8 tiles with `ldown-land`, `lmove-land` one tile per frame, then holds still 30 frames;
   - drags from the island's shore onto open sea with `ldrag_px` or new `lmove-sea` steps (add the verb to
     `src/app/src/dev_script.cpp` next to `hover-sea` if `ldrag_px` cannot place the end tile), one tile per frame;
   - reads both counters and takes screenshots of the sea drag at three points.
   Run it on today's main first and record both counters. Expect `unshaped_frames > 0`.
3. **Find the second cause** (only if `probe_lost > 0`): log per frame the probe sent, the snapshot's probe and which
   site published the snapshot (`one_turn` or `answer_inspection_while_paused`). Name the cause with the log lines.
   Fix it if it is in `play.cpp` or `viewer.cpp`; otherwise stop and report.
4. **The fix:**
   - **Answer between turns.** In the running loop's wait (play.cpp 684-695), answer a changed probe before sleeping,
     with the same function the pause uses. The sim's state is only read, never changed, so turns, checksums and
     replays stay the same; show that with the existing determinism tests (step 6).
   - **Never draw unshaped records.** While a new answer is pending, keep drawing the last matched shaped ghost (its
     records and count) instead of `road_ghost_path_`. Before the first answer of a drag, draw nothing.
   - Run the script again: both counters must be 0.
5. **13(a), the sea patch.** With the fix in, repeat the sea drag in Enhanced and in Original water (`--water
   original|enhanced`, `src/app/src/cli.cpp`).
   - **No patch in any frame:** 13(a) was the lag. Record it in OQ-775's scope note.
   - **Patch still there:** the overlay's submerged pass is the cause (OQ-775). Do not fix it here. Record in OQ-775
     that road ghosts reach it, with the screenshots, and stop that finding.
6. **Determinism and old tests.** The change to `play.cpp` must leave every sim test unchanged. Run the gates below.

A stop ends only its own finding; the others are still worked through.

## Acceptance

- `tool.road.unshaped_frames == 0` and `tool.road.probe_lost == 0` in the new script, with the before-fix numbers in
  the report.
- The lone tile shows one orientation at every cursor rotation (the reshaper's rotation 3): three screenshots.
- 13(a): which outcome of step 5, with screenshots of both water styles.
- Changing any existing test, oracle or spec to pass is out of scope (owner rule 2026-11-28). Existing scripts that
  `wait fact tool.road.ready == 1` must still pass unchanged.
- **Gates:**
  - the msvc build;
  - `anno_app_tests`, `anno_sim_tests`, the `viewer_wiring_ui_roads*` tests and the new script;
  - `tools/check_unix_warnings.sh` in WSL;
  - clang-format 23.1.3;
  - hosted CI on the exact head.
- **Owner check:** the owner drags roads in the viewer, on land and onto the sea, before landing.
- The report is appended to `docs/orchestration/REPORTS.md` under the 2026-11-28 owner rules (numstat line, no check
  edited to pass, at most 2 fix rounds).

## Files

- `src/app/src/viewer.cpp` (counters, last-shaped hold), `src/app/src/play.cpp` (answer between turns),
  `src/app/src/dev_script.cpp` (only if `lmove-sea` is needed), `src/app/CMakeLists.txt`,
  new `tools/test/viewer_wiring/road_ghost_flicker.script`.
- `docs/ui.md` (the facts), `docs/BUILDINGSOBJECTS.md` 10.1 (the ghost now follows the pointer without an unshaped
  frame), `docs/open-questions.md` (OQ-775), `docs/orchestration/REPORTS.md`.
