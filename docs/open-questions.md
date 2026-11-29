# Open questions

Log of hypotheses and unknowns. Per `CLAUDE.md`, guesses go here, never into code comments stated as fact. Each entry gets a stable number; close an entry by setting Status to `resolved` with a link to the evidence (format spec, `docs/re/` note, commit), never by deleting it.

Sources abbreviated: GFA = `docs/research/game-files-analysis.md`, CL = `docs/research/community-landscape.md`, PLAN = `docs/PLAN.md`. All file facts refer to GOG 2.0.0.5.

---

## OQ-001: Trailing bytes after the root chunk in `.scp` files
- **Status:** open
- **Area:** formats / chunk container / islands
- **Question:** What is the data after the end of the root chunk in `.scp` island templates, and is it needed for loading islands?
- **What we know:** All 465 `.scp` files parse with `tools/chunks.py` up to the end of the root chunk; 444 of them carry additional bytes after it (GFA §2–3). Format unknown.
- **How to resolve:** Dump trailing lengths and look for correlation with island size (`Po_064x064_…` file names, `INFO`); check whether the bytes are another chunk sequence with a different header; find the `.scp` loader in `AnnoWelt.dll` (`GetAnnoInselFileData`) in Ghidra. Parser must keep the bytes (`trailing`) for round-trip meanwhile (PLAN M1.1).
- **Update 2026-10-16:** the trailer is always exactly 60 bytes and occurs in exactly the 444 files whose root contains `INSEL5`; the 21 `INSEL4` files have none (P: `anno-dump chunks` over all 465 `.scp`). Reader/writer keep it verbatim (`docs/formats/chunk-container.md`).

## OQ-002: `FigurenHeader.dat` record layout and claimed big-endian first 4 bytes
- **Status:** resolved 2026-10-16 — all little-endian; root `ANNO` → `FIGUREN` → 368 `ENTRY` (8-byte prefix + ordinary chunk records), sprite sets in `HAEUSER`, 36-byte frame headers in `TEXTURES` (width, height, colour table, format, anchor, offset, length), three volume headers at the file end. The "big-endian first 4 bytes" claim does not hold for this build. Spec: `docs/formats/figuren.md`; byte-identical round trip in `figuren_corpus`. Remaining unknowns moved to OQ-023.
- **Area:** formats / figures
- **Question:** What is the exact layout of `FigurenHeader.dat` (ENTRY header, key-value records, per-sprite header), and are the first 4 bytes of a sprite header really big-endian?
- **What we know:** Does not parse with the generic chunk parser; ENTRY contains key-value records (12-byte key + u32) with a differing header, keys include `VERSION2`, `HEAD`, `BEWOHNTYPE`, `ROUTETYPE`, `LOGIC`, `PATH`, `COLORS`, `HAEUSER` (GFA §3, PLAN M1.3). Community: sprite header holds height, width, palette id, tag, midpoint, offset, length; "first 4 bytes big-endian" (CL §3, no primary URL recorded). Amsel spec would cover this but is behind a GitLab login (CL §1).
- **How to resolve:** Hex-inspect the file against the community field list; test both endiannesses for plausibility (offsets/lengths within `Figuren*.dat` sizes); obtain Amsel docs bundle (AnnoZone file 9287); locate the reader in Ghidra.

## OQ-003: RLE format of `Figuren*.dat`
- **Status:** resolved 2026-10-16 — `.tex` row RLE (`skip, count, data`, `0xFE`/`0xFF`) with 1 byte per pixel (`V`, `H`, `AV`), 2 bytes `[z, index]` (`Z`, `AZ`) or none (`BSH_ALPHA` shadows = coverage masks); `A` formats put a 2-bit level in the top bits of the count byte. External palettes per figure type (`COLORS`). All 655,842 distinct frame ranges decode; visual check on mower, sheep, galleon, gondola and shadows. Spec: `docs/formats/figuren.md`. Meaning of `z`, `level`, `H`: OQ-023.
- **Area:** formats / figures / rendering
- **Question:** How is sprite pixel data in `Figuren*.dat` encoded (run types, transparency, row termination, bit depth), and how are shadows (`BSH_ALPHA`) stored?
- **What we know:** 16 files, ~280 MB, raw data without header, indexed by `FigurenHeader.dat` (GFA §2). Hypothesis: 8-bit indexed RLE with transparency runs and external palette, by analogy with 1602 BSH (mdcii, anno16_docs) (PLAN M1.3) — 1602 formats are not proven for 1503 (CL §3). Shadows reportedly greyscale `BSH_ALPHA` (CL §3). `AnnoDisplay.dll` RTTI shows blitters for 555/565, alpha, shadow, Z (GFA §1). A₂X Graphics Decoder (GPLv3) decodes these (CL §1).
- **How to resolve:** Decode a known sprite (e.g. figure id 203 = carrier per AnnoZone) and render it; cross-check with Amsel spec or A₂X decoder output; disassemble `tBrush2Screen…` blitters in `AnnoDisplay.dll`.

## OQ-004: Pixel format of `TEXTURE` chunks and `COLOR`/`COLORS` palettes
- **Status:** resolved 2026-10-16 — 8-bit indexed pixels (`BSH_RGB` row RLE, `TEX_RGB` raw), palettes 256 × `[B, G, R, 0]` in both `.tex` `COLOR` and `Anlagen.dat` `COLORS`; `ACCESS` = `"<source>,<texture id>"` records. Specs: `docs/formats/tex.md`, `docs/formats/palette.md`. The community note "palettes are PCX without header, 4-byte entries" fits: every `COLORS` table names a `Farbtabellen\*.pcx` source. Remaining unknowns moved to OQ-021/OQ-022.
- **Area:** formats / textures / palettes
- **Question:** What pixel format do `TEXTURE` chunks in `.tex` use (indexed vs. 16-bit 555/565 vs. other), what is the layout of `COLOR` (`.tex`) and `COLORS` (`Anlagen.dat`, 440 ENTRY), and what does `ACCESS` in `.inc` contain?
- **What we know:** `.tex`/`.inc` parse fully as chunks (GFA §3). Community: palettes are "PCX" without header, 4-byte entries (CL §3). Renderer has 555/565 blitters (GFA §1). drkohler's GFX Extractor reads `Felder.tex` (32×32 ground tiles) (CL §2, PLAN M1.2).
- **How to resolve:** Inspect `Textures/debug.tex` and `ToolGfx/Felder.tex`; try candidate decodings and export PNG; compare with GFX Extractor output if obtainable.

## OQ-005: Does single-player use the internal client/server split?
- **Status:** resolved 2026-10-17
- **Update 2026-10-17:** no — single-player applies player actions to the world directly (`tNetClient`, `AnnoFrame.dll` `0x100589a0`); multiplayer (`tNetClientNet`) encodes the same actions as commands in 100 ms turns and applies them through the same function (`docs/re/tick-loop.md` §4).
- **Area:** RE / architecture
- **Question:** Is the `AnnoGame` server (`CreateAnnoServerInstance`) plus `AnnoFrame` NetClient/NetServer path also used in single-player, i.e. do player actions always travel as messages to a server?
- **What we know:** `AnnoGame.dll` exports `CreateAnnoServerInstance`, imports only KERNEL32; `AnnoFrame.dll` exports NetClient/NetServer and imports WS2_32 (GFA §1). Explicitly flagged as "to be checked" (GFA §1).
- **How to resolve:** Ghidra: call graph from `CreateAnnoNetClientInstance` / `CreateAnnoServerInstance` in a single-player start path (PLAN §7 item 4); map `iAnnoNetClient`/`iAnnoNetServer` vtables (`docs/re/interfaces.md`). If yes, the message catalogue gives the command set for `crates/sim`.

## OQ-006: Simulation tick rate of the original
- **Status:** resolved 2026-10-17
- **Update 2026-10-17:** no fixed rate in single-player: each frame advances the world by trunc(dt × speed + 0.5) game ms (capped at 100); one simulation tick = 2 game ms (`AnnoWelt.dll` `0x100ae040`, `ms >> 1`, verified in the disassembly). Multiplayer: fixed 10 ms steps, 10 steps per 100 ms turn. Buildings step every 500 ticks, houses every 2,500 (verified: `0x100680b0`, `0x10076230`), taxes every 2,000 (`docs/re/tick-loop.md`, `production.md`, `population.md`).
- **Area:** RE / sim / net
- **Question:** At what fixed rate (if any) does the original simulation advance, and is it decoupled from frame rate?
- **What we know:** PLAN M4 leaves the tick rate "e.g. 10–20 Hz, to be decided from M2 findings". Contemporary reports say <15 fps caused more sync errors (CL §4), suggesting coupling to frame rate — not proven.
- **How to resolve:** Locate the tick/update loop in `AnnoWelt.dll`/`AnnoFrame.dll` (PLAN M2); look for timer calls (`GetTickCount`/`timeGetTime`) and divisors.

## OQ-007: x87 floating point in simulation formulas
- **Status:** mostly resolved 2026-10-17
- **Update 2026-10-17:** the update path of the world clock, the PRNG, production, growth, population and taxes is integer-only; floats appear in the step-size computation (speed factors give exact integer steps), at load time (`PROD3`, `BGruppen.dat` `Menge` × 40.96, rounded to integers) and in figure movement (speed, positions; `__ftol` at `0x100b5f90`) — the remaining determinism risk (`docs/re/tick-loop.md` §6, `production.md`, `population.md`). Open: figure movement in detail, x87 precision/rounding mode.
- **Area:** RE / sim / determinism
- **Question:** Which simulation formulas (production, growth, taxes, movement, fire) use floating point in the original, and what fixed-point equivalent reproduces them within acceptable tolerance?
- **What we know:** MSVC 6 build uses x87 (80-bit intermediates); x64 uses SSE2, so results may differ (GFA §4). Project rule: no floats in checksummed sim state (CLAUDE.md). PLAN §8: "faithful ≠ bit-identical float".
- **How to resolve:** During M2, flag every x87 instruction sequence in recovered sim functions; write differential fixtures; define tolerance per formula.

## OQ-008: Trailing garbage in 12-byte chunk names
- **Status:** open
- **Area:** formats / chunk container
- **Question:** What do the bytes after the NUL terminator in the 12-byte chunk name contain (uninitialised memory, previous name, meaningful data), and must they be preserved verbatim for a byte-identical round trip?
- **What we know:** Names are NUL-terminated and "the rest can be garbage" (GFA §3, `tools/chunks.py`). Round-trip tests require byte-identical output (CLAUDE.md, PLAN M1.1).
- **How to resolve:** Histogram the post-NUL bytes across the corpus; if not reproducible, store the raw 12 bytes in the parsed chunk and write them back unchanged. Check the writer in the original (`SaveGame` in `AnnoScene.dll`) for how it fills the name buffer.
- **Update 2026-10-16:** 22 of 17,529 name fields have non-zero bytes after the NUL (14 `.tex`, 6 `.zei`, 2 `.inc`; names `TEXTURE`, `ANNO`, `COLOR`, `CHARSET`, `HEAD`, `BODY`); the rest are zero-padded. The writer stores the raw 12 bytes, so round trip no longer depends on the answer (`chunk_corpus` asserts the counts).

## OQ-009: Differences between `ANNO` and `ANNOADDON1` roots
- **Status:** open
- **Area:** formats / scenarios
- **Question:** Beyond gating add-on content, how do `.sze` files with root `ANNOADDON1` (27) differ structurally from root `ANNO` (23) — extra chunks, different versions, different field layouts?
- **What we know:** Root counts per GFA §2; community says the root switches add-on content (CL §3). DatEditor handles "ADDON chunks" in `Anlagen.dat` (CL §1).
- **How to resolve:** Diff the chunk-path histograms (`tools/chunks.py` `walk`) of both groups; compare same-named chunks' sizes.

## OQ-010: Versioned chunk names (`INSEL4`/`INSEL5`, `PROD2`, `MONOPOL2`, `BERGWERK2`, `COMPPROFIL2`, `VERSION2`)
- **Status:** open
- **Area:** formats / scenarios / islands
- **Question:** Do earlier versions (`INSEL4`, and possibly unsuffixed `PROD`, `MONOPOL`, …) occur in the GOG corpus, and how do the layouts differ between versions?
- **What we know:** Both `INSEL4` and `INSEL5` occur (GFA §3). Suffix numbers suggest format evolution the loader must cover (GFA §3, PLAN M1.5). Which older names actually occur is not recorded.
- **How to resolve:** Count every chunk name across the full corpus; for names with multiple versions, compare payload sizes/structure; find version dispatch in the loader (Ghidra).

## OQ-011: Symbols in the `FileGame.dll` debug build
- **Status:** open
- **Area:** RE
- **Question:** Does `FileGame.dll` (debug build, Jan 2004) contain assert strings, source file names or other symbol information that names functions or structures shared with the release modules?
- **What we know:** PDB path `E:\Sources\Anno1503\AddOn\Projects\FileGame\Debug\FileGame.pdb`; export `CreateFileGame`; 369 KB (GFA §1). The PDB itself is not shipped (not listed in GFA). PLAN M2 lists this as a task.
- **How to resolve:** `strings`/Ghidra pass over `FileGame.dll`; record findings in `docs/re/filegame.md`.

## OQ-012: `Data/Debug.dat` is a Bink file
- **Status:** open
- **Area:** formats / assets
- **Question:** What is `Data/Debug.dat` (a Bink video per its magic), and does the game load it at all?
- **What we know:** Identified as Bink (`BIKi`) (GFA §2). Purpose unknown.
- **How to resolve:** Search for the string `Debug.dat` in all modules (Ghidra/strings); play it with ffmpeg to see content.

## OQ-013: Generic container detection is heuristic
- **Status:** open
- **Area:** formats / chunk container
- **Question:** Is there an explicit rule (known set of container names, flag, version) for which chunks contain sub-chunks, or can a leaf payload accidentally parse as chunks?
- **What we know:** `tools/chunks.py` treats a payload as a container if it parses exactly into ≥1 valid chunks with names matching `^[A-Z][A-Z0-9_]{1,11}$`, up to depth 6 (`tools/chunks.py`). This is a heuristic, not evidence of the original's rule.
- **How to resolve:** Build the list of container chunk names from the corpus; check that no leaf name is ever classified as container; confirm against the loader in Ghidra. The Rust parser should then use an explicit container-name table. Until then `anno_formats::chunk` deliberately mirrors the same heuristic (and the depth limit `MAX_DEPTH = 6`) so it agrees with `tools/chunks.py`; example: in `Po_064x064_0008_Eskimo.scp` the 20,459-byte `INSEL5` payload does not parse as a chunk sequence, because it starts with 12 bytes that are not a chunk header (`00 00 00 00 40 00 40 00 00 00 00 00`) followed by `INFO`, `HEIGHT`×4, `GFXID`×4, `GELAENDE`×4, `FRUCHTBAR`, `FLUESSE`… chunks. Hypothesis (unverified): the two `u16` 0x40 are the 64×64 island size from the file name. Container detection therefore needs per-chunk knowledge of such prefixes (M1.5).

## OQ-014: `.tex` vs `.inc` count mismatch
- **Status:** open
- **Area:** formats / textures
- **Question:** Why are there 1,214 `.tex` but only 1,213 `.inc` files — which `.tex` has no `.inc`, and is `.inc` optional?
- **What we know:** Counts per GFA §2–3.
- **How to resolve:** Pair files by stem and list the unpaired one; check how the loader handles a missing `.inc`.

## OQ-015: `Anlagen.dat` ENTRY layout
- **Status:** open
- **Area:** formats / buildings
- **Question:** What is the field layout of the 921 `ANLAGEN` ENTRY records (size, footprint, graphics ids, production fields) in the GOG build?
- **What we know:** Chunk structure parses (GFA §2–3). Community sources: Azukee DatEditor `AnlagenParser.cs` (classes `TAnlage*`, `THaus*`), easy-player-boost `build_mod.py` field offsets (production interval, coverage radius, `VermehrTab`) — the latter targets the History Edition files (`Anlagen.dat/.classic/.addon`) and is untested (CL §1). Original function name `parseAnlageReal` (CL §1).
- **How to resolve:** Retrieve DatEditor from Software Heritage (reference only, no licence); verify each offset against GOG `Anlagen.dat` and `Texte.dat [ANLAGEN]` names; locate `parseAnlageReal` equivalent in Ghidra.

## OQ-016: Encoding and grammar of plain-text data files
- **Status:** open
- **Area:** formats / data
- **Question:** What exact syntax (comments, sections, `Key: value`, `Id` blocks, numeric formats) and character encoding do `Data/*.dat` and `Texte.dat` use?
- **What we know:** Described as INI-like plain text with `[SECTION]` headers and `Key: value` or `id:Text` lines (GFA §2, PLAN M1.5); `BGruppen.dat` uses `Id` blocks (CL §3). Encoding not recorded.
- **How to resolve:** Survey all 12 `Data/*.dat` files plus `Texte.dat`; detect non-ASCII bytes and decide codepage (likely Windows-1252, unverified); write grammar into `docs/formats/data-text.md`.

## OQ-017: Sources of non-determinism in the original (fire spread, mass actions)
- **Status:** open
- **Area:** RE / sim / net
- **Question:** Why do fire spread and large-scale clearing/planting desync, and how does the original detect an "Async"?
- **What we know:** Player reports (History Edition) of desyncs during fire spread and mass clearing/planting (CL §4); original MP had undetected asyncs, OS-mix desyncs (CL §4); string "Async aufgetreten! …" in `AnnoFrame.dll` (GFA §1).
- **How to resolve:** Ghidra: find the code referencing the Async string and what it compares; inspect fire-spread code for unseeded/global RNG or float use (PLAN M2).

## OQ-018: CompLogic vs. CompLogicClassic selection
- **Status:** open
- **Area:** RE / AI
- **Question:** When does the game load `CompLogic.dll` vs. `CompLogicClassic.dll`, and how do their behaviours differ?
- **What we know:** Both export `CompCreateInstance`; described as add-on vs. classic variant (GFA §1). Removing them disables AI (Venedig mod, CL §2).
- **How to resolve:** Find the `LoadLibrary` call sites in `AnnoFrame.dll`/`AnnoGame.dll`; diff the two DLLs' function sets.
- **Update 2026-10-22 (T18, selection answered):**
  - *Selection (D):* `AnnoWelt.dll` `0x1009c630` loads `CompLogic.dll` when world property 14 has bit 1 set (`0x1009c681`; set by an `ANNOADDON1` scenario root), otherwise `CompLogicClassic.dll`.
  - *Shared interface (D):* both export the same `CompCreateInstance`. Their per-player parameter setters have the same 36 cases with the same fields and value limits (`CompLogic` `0x10004550`, `CompLogicClassic` `0x10002e50`).
  - *Still open:* how their AI behaviour behind those fields differs (`docs/re/annoscene.md` §11.5, §11.8).

## OQ-019: Role of `Max_Sound.dll` and `DrvMgt.dll`
- **Status:** open
- **Area:** RE
- **Question:** Does `Max_Sound.dll` use DirectSound via COM, and what does `DrvMgt.dll` (exports Setup/Remove) do?
- **What we know:** Both roles marked "presumably"/"not verified" in GFA §1. `DrvMgt.dll` dated January 2004 like `FileGame.dll`.
- **How to resolve:** Check COM CLSIDs/IIDs referenced in `Max_Sound.dll`; inspect `DrvMgt.dll` exports and strings. Low priority.

## OQ-020: Location and format of original savegames
- **Status:** open
- **Area:** formats / savegame
- **Question:** Where does the GOG 2.0.0.5 build write Spielstände, with which extension, and are they the same chunk container as `.sze` (root `ANNO`/`ANNOADDON1`) with additional live-state chunks?
- **What we know:** `AnnoScene.dll` exports `SaveGame`, `AnnoWelt.dll` exports `RepairSavegame` (`analysis/pe_symbols.json`). No savegame exists in the extracted install.
- **Partly answered (T16, 2026-10-22, Wine runner; `docs/testing/original-wine.md` §2.5):**
  - F10 writes `SaveGame/<profile>/Lastgame.sav` in the game folder;
  - it is the same chunk container, root `ANNOADDON1`, with `WELT`, `MAIN`, `GUID`, `ALIASNAME`, `WARETYPE`, `SPIELER` × n, `INSEL5` × n, `SKTIMER`, `MONOPOL2`, `LIMITS`, `BIGBROTHER`;
  - `MAIN` `u32` +0 = game time in whole seconds.
  Open: the extension and folder of named saves, the meaning of `MAIN` +4, and the field-by-field comparison with the scenario a game started from.
- **How to resolve:** create saves with the original (PLAN M2.1), run `anno-dump chunks` on them, compare chunk sets with the scenario they started from.

## OQ-021: Unknown fields in `.tex` entries and `TEXTURE/HEAD`
- **Status:** open
- **Area:** formats / textures
- **Question:** What do these fields mean: (a) `HEAD` 0x06 (`u16`, always 8, plausibly bits per pixel); (b) `HEAD` 0x14 (4 bytes, `ff 00 ff 00` = magenta in 5,169 of 5,176 textures, `ff 94 00 00` ×5, `00 00 00 00` ×2, plausibly a transparency key); (c) `HEAD` 0x18/0x1A (two `u16`, often `(width/2, height)` but out of bounds for 1,207 textures, plausibly an anchor point); (d) the `H` in `BSH_RGBH` (one texture, `Textures/debug.tex`); (e) the first `u32` of the 8-byte `COLOR` prefix, 0 except for 10 palettes (ids 32, 73–75, 98 in `ToolGfx/fenster.tex` and `fenster8.tex`) where it is 2.
- **What we know:** all from corpus statistics (P), `crates/formats/tests/tex_corpus.rs`; layout in `crates/formats/src/tex.rs`. Visual check 2026-10-16 (b): transparency comes from RLE skips alone — 299 exported textures (every 8th of `ToolGfx/fenster.tex`, all of `Textures/Felder.tex` and `debug.tex`) contain no opaque `ff00ff` pixel, so decoding does not need the key; its use (e.g. a key for the original's blitter) is still unknown.
- **How to resolve:** render textures and compare with in-game screenshots (anchor, key); find the texture loader in `AnnoDisplay.dll`/`View.dll` in Ghidra.

## OQ-022: Constant fields and special entries in `Anlagen.dat` `COLORS`
- **Status:** open — (a), (b) resolved 2026-10-17; (c) partly (no index is special for player colours)
- **Update 2026-10-17 (a) resolved:** the `flag` is the colour-table kind passed to `AnnoDisplay.dll`, 0 meaning 3 (`Effects`); 4 = `EffectsMulti`, the player-colour variants, used by `Flagge01_01.PCX` (D: `AnnoGame.dll` `0x10004e60`, `docs/re/annogame.md`).
- **Area:** formats / palettes
- **Question:** (a) What is the `u32` at `ENTRY` 0x000? It is 0 in 439 tables and 4 in one, id 109 `Farbtabellen\Flagge01_01.PCX` ("Flagge" = flag); compare the `.tex` `COLOR` prefix, which is 2 on 10 palettes in `ToolGfx/fenster*.tex` (OQ-021 e). Hypothesis, unverified: a palette-kind marker, e.g. a player-colour remap table for flags. (b) What is the `u16` 0 between each 4-byte tag (`BODY`, `NAME`) and its `u16` length — the high half of a `u32` length, or a separate field? (c) Do palette entry 0 (a grey in ≥ 439 of 440 tables) and entry 1 (magenta `ff00ff` in 287) have a fixed role, e.g. shadow/transparency key? (d) Which records refer to a colour table `id` (`ANLAGEN`, `TEXTURES`, `Figuren*`)?
- **What we know:** layout and counts from all 440 entries (P), `docs/formats/palette.md`, `crates/formats/tests/colors_corpus.rs`. The same tag + `u16` + `u16` record shape may occur in `ANLAGEN` or `TEXTURES`; not yet probed.
- **How to resolve:** probe `ANNO/ANLAGEN/ENTRY` and `ANNO/TEXTURES` for the same record shape and for `u16`/`u32` values in 1…440; find the colour-table loader in Ghidra (strings `BODY`, `NAME`, `Farbtabellen`).
- **Update 2026-10-17 (b) resolved:** `BODY`/`NAME` + `u16` 0 + `u16` length is the tagged-record header of the scenario players: a 6-byte NUL-padded name and a `u16` length. The `u16` 0 is the padding of `BODY\0\0`; there is no 32-bit length (P, 29,686 records in all 724 `SPIELER`; `docs/formats/sze.md`, "Tagged records").
- **Update 2026-10-16 (d) resolved for `ANLAGEN`:** each `ANLAGEN/ENTRY` `COLORS` record is a list of 1–3 `u32` ids of these 440 tables (0 = unused slot), and building frames select `COLORS[frame.palette]` (P, `anlagen_corpus`; `docs/formats/anlagen.md`).
- **Update 2026-10-16 (d):** `FigurenHeader.dat` carries its own colour tables per figure type (same `ENTRY` layout, ids from 0 per entry), and frames select them by per-entry index (`docs/formats/figuren.md`), so figures do not refer to the 440 `Anlagen.dat` tables by id. Whether `ANLAGEN`/`TEXTURES` in `Anlagen.dat` do is still open.

## OQ-023: Unknown records and fields in `FigurenHeader.dat` and frame pixels
- **Status:** open
- **Update 2026-11-17 (UNITS-REF-1, D):** (a) narrowed. The loader `AnnoGame 0x1000fe00` was read for `HEAD`, `LOGIC`, `BEWOHNTYPE`, `ROUTETYPE`, `FORSCHTYPE`, `WARE`, `BAUWARE`, `OBJECTPOS`/`SCHUSSPOS`; the field map is in `docs/UNITS.md` Part B. The remaining meanings are OQ-751. `VERSION2` and the pixel questions are unchanged.
- **Update 2026-10-16 (static analysis, `docs/re/annodisplay.md`):** (c) `z` = signed 8-bit per-pixel depth offset relative to the sprite depth, smaller = nearer (confirmed); (d) `level` 0/1/2/3 = 25/50/75 % blend / opaque, with brush-dependent exceptions (confirmed); (e) `H` = depth-tested but not depth-writing (flat decal), `V` = writing (confirmed; letter reading likely); `M` = melt blend at equal depth; `W` = every-second-column checkerboard (confirmed; decoder fixed); (f) anchors are signed 16-bit and mark the frame pixel placed on the projected object point (confirmed). Still open: (a), (b), the world point the game passes for an object.
- **Area:** formats / figures / rendering
- **Question:** (a) Contents of the entry records `VERSION2` (24 bytes), `HEAD` (16/20), `LOGIC` (28–44, contains `1.0f`), `SCHUSSPOS`, `OBJECTPOS`, and meaning of the strings `BEWOHNTYPE`, `ROUTETYPE`, `FORSCHTYPE`, `WARE`, `BAUWARE`. (b) The 16-byte sprite-set prefix (259 distinct values, trailing bytes look like uninitialised memory) and the records `BODY2` (44), `ANIM` (24), `SOUND2` (128), `GFXDATA` (84, holds a `.tga` source path). (c) What `z` (first byte of `Z` pixel pairs) encodes — per-pixel depth for occlusion? The sheep's values are nearly all 255. (d) What the 2-bit `level` of `A` formats encodes — 4 alpha steps? In the gondola level 3 dominates (2,195 of 2,322 pixels) and drawing all levels opaque looks right, so 3 is probably opaque; levels 0–2 are unconfirmed. (e) The `H` in `BSH_RGBH` (24 frames; also one `.tex` texture, OQ-021 d). (f) Anchor semantics: `(width/2, height−4)` for walking figures, the waterline for ships, outside the frame for 783 frames — draw origin relative to the tile?
- **What we know:** layout, counts and decodability from the whole corpus (P), `docs/formats/figuren.md`, `crates/formats/tests/figuren_corpus.rs`. `AnnoDisplay.dll` has blitters for alpha, shadow and Z (GFA §1).
- **How to resolve:** Ghidra: the figure loader (strings `HAEUSER`, `GFXDATA`, `BSH_RGBAZ`) and the `tBrush2Screen…` blitters in `AnnoDisplay.dll` for `z`, `level` and anchors; statistics over `ANIM`/`BODY2` against frame counts (e.g. 128 frames = 8 directions × 16 steps?); render scenes in the M1.6 viewer and compare with screenshots.
- **Update 2026-10-22 (in-game help, `docs/research/manual-and-help.md` §1.4):** (a) part of `LOGIC`, **likely**: `0x1c` = damage × 10 (equal to the help for 10 of 14 units); `0x12`/`0x27` = ranges in 1/8 field (every help range equals one of them); `0x14` = unit slots (the crews of war machines exactly as the manual gives them; the troops a ship carries). **Guess:** `0x16` = price, `0x15` = upkeep per minute. `BAUWARE` = the goods a unit needs (sword and armour for the swordsman, P).

## OQ-024: What island `GFXID` values refer to, and the other island records
- **Status:** open
- **Update 2026-11-17 (ISLAND-CROPS-1 1a):** `ANBAU` decoded: NUL-terminated crop names (`docs/formats/insel.md`, "ANBAU"); its loader edge cases are OQ-708.
- **Update 2026-10-16 (item `state`):** resolved — `height << 8 | phase` (`docs/formats/insel.md`, "Placed objects"). Duplicate items and the remaining 115 overlapping `PROD2` tiles stay open.
- **Update 2026-10-16 (b) partly resolved:** `GELAENDE`/`PROD2`/`FLUESSE` items are placed `Anlagen.dat` objects: `u16 id | rotation << 14`, `u16 state`, `u8 x, u8 y` (block-relative top-left); footprint from `ANLAGEN` `HEAD` bytes 0–1 (`docs/formats/insel.md`, "Placed objects"). Open: `state` (mostly `0x3000`), why 97,041 `GELAENDE` and 485 `PROD2` items are exact duplicates, and the remaining 115 overlapping `PROD2` tiles.
- **Update 2026-10-16 (a) resolved:** `GFXID = texture << 8 | u << 5 | v << 2 | r` — a 32 × 32 cell of a 256 × 256 `Textures/Felder.tex` texture with `r` quarter turns; texture 0 = open water. Evidence: corpus statistics and top-down rendering (`docs/formats/insel.md`, "Ground"). Still open from (a): how open water is drawn (no texture 0 exists in any `.tex`), and texture 205 (36 tiles, absent from `Felder.tex`). The `Anlagen.dat` hypothesis below was a dead end for ground; it still holds for buildings (M1.4).
- **Update 2026-11-07 (owner screenshots, negative finding — does not resolve this OQ):** pixel-level review (nearest-neighbour zoom) of land-to-water edges in today's reference screenshots — a river bank, a plain pebble beach, and an ice-floe edge (see OQ-081 for the full method) — found no visible height-step cue (a dedicated highlight row, shadow row, or bevel line) distinguishing a river edge from a plain sea-coast edge or an ice-floe edge: all three use the same checkerboard dither blend between the two adjacent tile colours. This is only an absence-of-visible-cue observation from a handful of screenshots; it says nothing about how `HEIGHT`/`FLUESSE` values are meant to be rendered and does not resolve part (c) of this question.
- **Area:** formats / islands / rendering
- **Question:** (a) What does a `GFXID` tile value (`u16`, 0–52,685) select — which graphic, from which file, with which rotation/variant? This blocks drawing terrain in the M1.6 viewer. (b) Layout of the 6-byte items in `GELAENDE`, `PROD2`, `FLUESSE` and of `INFO` (12 bytes), `BERGWERK2`, `OCCUR`, `ANBAU`, `DISCOVER`, `KONTORID`, `DUERRE`, `LOCKED`, `NAME`, `HIRSCH`, `EVENTINSEL`, `STAEDTE`. (c) `HEIGHT` units (0–208) and `FRUCHTBAR` values (0–10).
- **What we know:** grids and block layout (P), `docs/formats/insel.md`. Rejected for (a), measured over all 1,133 islands on 2026-10-16: `GFXID >> 5` as a `FigurenHeader.dat` id (ids exist, but the figures are civilians, mowers, explosions); `GFXID` as an `Anlagen.dat` `ANLAGEN` id (0.26 M of 6.5 M non-zero tiles) or `GFXID >> 5` as one (2.5 M); `GFXID` inside `[BODY2 u32 0, + frame count)` of an `ANLAGEN` sprite set (1.7 M of 7.5 M; only 159 distinct bases, max end 2,795). Low 5 bits are mostly 0–11. `Anlagen.dat` holds 921 `ANLAGEN` entries (ids 1–3998) with `HAEUSER` sprite sets in the figure layout, and three `TEXTURES` pixel volumes (`u32 group`, `u32 9633`, RLE data), so the terrain graphics are most likely there (M1.4).
- **How to resolve:** decode `Anlagen.dat` `ANLAGEN`/`HEAD`/`BODY2`/`GFXDATA` (M1.4) and look for a field whose ranges cover the `GFXID` values; Ghidra: the island loader (`GetAnnoInselFileData` in `AnnoWelt.dll`) and where `GFXID` is used to pick a sprite.

## OQ-025: Frame rows that run past the frame width
- **Status:** resolved 2026-10-16 — the blitters never consult the frame width; overrunning pixels are drawn to the right of the frame box, clipped only by the viewport (`docs/re/annodisplay.md` §3). `decode_frame_clipped` drops them for fixed-size frame images; see `docs/formats/anlagen.md`.
- **Area:** formats / rendering
- **Question:** 51 distinct `Anlagen.dat` frame ranges (`BSH_RGBAZ` 26, `BSH_RGBZ` 19, `BSH_RGBZM` 6) have rows whose runs end 1–16 pixels beyond the frame `width`, although their row count and end marker are exact. Does the original clip those pixels, draw them past the frame edge (into the next sprite column on screen), or wrap them into the next row?
- **What we know:** grammar and counts (P), `docs/formats/anlagen.md`, `anlagen_corpus`. `figuren::decode_frame_clipped` drops them for now. No figure frame overruns.
- **How to resolve:** Ghidra: the RLE blitters in `AnnoDisplay.dll` (`tBrush2Screen…`), check whether they bound `x` by the frame width; or compare a rendered frame with an in-game screenshot.

## OQ-026: Isometric projection details not yet calibrated
- **Status:** open
- **Update 2026-11-03 (handedness, resolved):** the renderer drew the mirror image of the original. The camera (D: `AnnoFrame.dll` `0x100712c0` Ry = [[c, 0, −s], [0, 1, 0], [s, 0, c]] at a = 135° + 90° · view rotation, `0x10071240` Rx, `0x10071d70` Ry · Rx · S; `AnnoDisplay.dll` `0x10011e60` reads column 0, row vectors; `AnnoWelt.dll`'s terrain builder `0x1009b920` passes (tile x, h · 0.04, tile y), vertex at `0x1009bba5`–`0x1009bbf3`) gives screen x = 41.835 · (y − x) px at zoom 0: tile +x goes to the lower left, +y to the lower right, while the renderer had `(x − y) · tw/2`. Corroborated by the non-square sprites (P: 266 of 276 rotation blocks of 69 types fit their footprint only in this handedness, `tools/footprint_handedness.py`), by the live hovered-tile sweeps (`docs/re/view.md` §2.1, §2.5: one tile right = (x − 1, y + 1)) and visually (fences and hedges of `single32.sze` were combs); the hovered-tile sweeps are corroboration only (they assume the pair's first `u16` is x). Also open: the draw-order tie-break between objects of equal far-corner sum (now right to left on screen), and whether the enhanced water's relief light, which now mirrors with the world to the screen's top right, should be re-tuned to the top left (owner decision; a −y light axis failed the river motion check Q5; no test pins the GPU-only `fluid_shade` axis). Q5 needed a lower per-island bar with the kept −x light on one island, `D_256x256_0045_5B` (16 of 33 windows, 48.48 % against 55 %; 63.41 % of 41 before the fix): its river raster changed with the sprites' positions (`docs/render/iso.md`, "Handedness"), not a shading defect. **Decided (W4-MAIN-1 review D1, round R1):** a per-island floor of 0.45 for `D_256x256_0045_5B` in `river_flow_corpus_test.cpp`'s island table, one window below the measured value; every other island keeps 0.55, returning to 0.55 for `D_256x256_0045_5B` too as an acceptance item of the queued river rework. Fixed in every tile-to-screen and screen-to-tile mapping of the CPU and GPU paths (`docs/render/iso.md`, "Handedness"); the sim was right and is unchanged. Still open from this item: the exact screen rounding of 83.67 × 41.24 to 84 × 42, and how the original's view rotations 1–3 map the frames (this renderer shows view rotation 0 only).
- **Update 2026-11-04 (depth, W4-DEPTH-1; `docs/re/annodisplay.md` §9):** (b) and the depth part of (c) answered from code and live dumps of the original's screen-tile caches (Wine runner). u16 depth = ⌊65536 · (0.5 − 0.00023663 · (x + z) − 0.00018958 · up)⌋ at view rotation 0, plus each pixel's signed `z`. Static scenery (terrain, trees, buildings) is drawn into cached 128-px screen tiles with depth test and write; the sea, rivers, ships and figures are drawn every frame over them, depth-sorted far to near and test-only, except the coast pieces 2702–2704, 2708, 2709 (type class `0x163`), which write. The sea's anchor is 0.13 world units (1.28 + the sprite set's −1.15), and its frames' `z` put the water plane at about 26.5–27 `HEIGHT`: measured 26.25–28.25 over zoom groups 0–2 and view rotations 0–3. So the original's water covers the terrain up to about 27, not 16.5. Still open from (c): the order of static objects within a tile (the cache draws them in reverse insertion order) and the draw-order tie-break. Also open: which height the original passes as a road's (and other ground decals') depth anchor; this renderer uses the item's height byte, as for every object, so a road whose ground rises above that height is hidden there (`docs/render/depth.md` §2.1; the playtest list asks the owner).
- **Update 2026-11-04 (W4-DEPTH-1-CLOSE F4, `docs/re/annodisplay.md` §4, add object):** the sprite base "footprint centre at `h · 0.04`" holds for trees (215 fits, ids 105–117 and 405–415) and bushes (235 fits at zoom 0–1, ids 68–73) as for the start Kontor: anchor within 1–3 px, base exact (bushes +1 at most), world point within 0.06 tiles of the centre, over zoom 0–2 and view rotations 0–3. The height is the item's byte, not the terrain: coast stones whose byte lies below their ground (`1550`, `1551` at 16 on ground 24–48 in the zoom-2 dump) fit at the byte, and the original hides them where the slope covers them, as this renderer does (answered). Open: buildings other than the Kontor, because the dumped start views hold none (a Wine run that builds a road and a house would answer it), and the road question above (roads are 4.4 % of the low items of the 465 templates).
- **Update 2026-11-13 (DEPTH-INTEGRATE-1, owner decision):** depth on by default (the original's behaviour), and the
  sea at the original's measured plane, 26.5 (`--shore 16.5` gives the former water). At 26.5 the coarse sea-region
  rule (8×8-tile blocks) shows stepped water edges on wide beaches; a per-pixel sea edge is SHORE-2, queued, not
  this packet's.
- **Update 2026-11-13 (SHORE-2, trace, time-boxed to about one hour):** narrows, does not close, "how the per-chunk
  sea bit is set" (line 238 below). The writer is the chunk builder `0x1009ebf0` (`docs/re/annowelt.md`, new
  subsection under "Sea surface (open water)"): for a corner belonging to this island, the bit comes from a
  per-GFXID vtable query (slot `+0x13c`), not from the corner's own height; only a corner outside every island
  (tile-id byte `0xFF`) sets the bit from a height test (`0x100b5dc0`) against a constant near the sea anchor
  `0x100e3a1c`. Neither `0x100b5dc0`'s bound nor `+0x13c`'s predicate was resolved in the time-box, so this does not
  give an implementable rule; SHORE-2 uses a plane-derived approximation instead (chunk holds sea if any sampled
  corner height is below `Scene::shore_height`), labelled as one, not the fixed classifier 19.
- **Update 2026-10-25 (T15.B1c, `docs/re/view.md` §2.3/§3.2–3.3):** D, AnnoFrame scroll methods `0x10006850/0x100068d0/0x10006950/0x100069d0` change f32 negative tile-space x/z at tFrameGame base+0x1608/+0x1610; rotation byte+0x15f0, zoom scale+0x15f4, group+0x1604. Poller step is min(dt,50)/(zoom*10); Full skips scrolling when+0x16fc is not−1. HWND GWL_USERDATA anchors the base object (`0x100087d0`, getter `0x10007f2b`), but no module-global pointer chain was established. No module-only camera reader added. Three converter candidates end at a dynamic pair getter (`0x10004203/0x10004212`) and view geometry; pixel pitch/picking/rounding remain open. T15.B2 should calibrate the HWND-derived fields and record the hovered-pair frame.
- **Update 2026-10-25 (T15.B1b):** the literal cursor-key sweep in AnnoFrame/Game/Scene/Display/Welt yields37 compare sites, no minus0x25 index and no contiguous byte/u32 key table in .data/.rdata (`docs/re/view.md` §3.1). Candidate reads do not select four scroll branches; parsing, range and property-selector cases are recorded with addresses. Camera global/fields and converter remain unanchored; no memory reader added. T15.B2's live frame walk/minimap calibration remains the independent route. This negative pattern search does not establish the key encoding or exclude a remapped/strided/runtime table.
- **Update 2026-10-25 (T15.B1, `docs/re/view.md` §2.2–3):** no new projection constants confirmed. The proposed converter return address AnnoWelt `0x10023164` lies in building-list search `0x100230d0` (call `0x10023161`, virtual +0x58); `0x10023ca4` is BuildingIndex lookup `0x10023c80` calling `0x10023180`, while `0x10076829` is house goods-choice `0x10076670` calling supplier +0xc4. These addresses do not identify a pixel transform or camera. The live start-zoom mouse sweeps still imply approximately 40x20 pixels, but exact per-group constants, rotation and scroll units remain open. Resume from a validated hovered-pair writer/call stack or minimap calibration, not from assumed meaning of nearby stack words.
- **Update 2026-10-19 (river gaps):** the river height byte is the bed's lowest corner (`D_256x256_0045_5B`: 152 of 184 pieces; the banks lie 16 units higher), which makes the original's "terrain at most height + 10" test the painted bed's contour; enhanced rivers follow the painted bed (the sprites' own coverage) and an interpolating bed surface, tuned by `kBedEdge`, `kBedDepth`, `kRiverBankNoise` (`docs/render/iso.md`, "River gaps"). Open: whether the original's per-pixel `z` offsets make its bed contour differ from `height + 10` on the triangulated terrain; the stray single sprite pixels at a bed's rim that pass the depth test.
- **Update 2026-10-17 (rivers):** river sprites are now depth-tested against the terrain seen at each pixel; water shows where the terrain is at most the item height + 10 units, fitted to the painted riverbed. Open: the original's exact test (per-pixel `z` of `BSH_RGBWZ` frames) and the meaning of the per-item sub-offsets in the runtime chunk storage (`0x1009f870`: `pos = cell − (b & 7, (b >> 3) & 7)`).
- **Update 2026-11-03 (waterline, W4-OPENING-1):** the original (GOG, Wine runner) draws a Kontor's water-edge corners at
  exactly 16 as water (its piles stand in it): our `under < 16` draws them as sand. With 16 as water (shore at 16.5) the
  Kontor's water edge gains water, but in the original's start view the water reaches all its piles and in ours it still does
  not: the screen height of our water near the shore against the original's painted water is a candidate, not measured.
  The original does not change the heights when it places buildings (the runtime grid unchanged over 17 placements).
  Owner decision the same day: the shore at 16.5 is the default (`kShoreHeight`, `--shore 16` for the earlier look); on
  2026-11-04 the owner chose the original's measured plane, 26.5, as the default to try (`--shore 16.5` for the look
  before; update 2026-11-04 above). What
  still differs (the Kontor's poles and land side drawn over the water and the slope) is (c): the original depth-tests every
  sprite pixel (the Kontor's frames are `BSH_RGBAZ` with per-pixel offsets −70…+54, roads `BSH_RGBAH` decals) against the
  terrain triangles and the water, this renderer draws sprites whole on top.
  Evidence: `docs/orchestration/evidence/w4-opening-1/owner-playtest-2026-11-03-handover.md` section 4.
- **Update 2026-10-17 (waterline):** the visible waterline is at `HEIGHT` 16, not at the sprites' 32: the painted ground textures change from water to sand between 16 and 17 (P), the land classifier threshold is 19 (D), surf items lie at 0 or 16 (P). The renderer now clips the sea at 16 against the terrain point visible at each pixel (a reproduction of the depth test); this removed the sea over painted sand and most straight beach edges. Still open: how the original clips sprites drawn at 1.28 world units at the 16 contour (per-pixel `z` offsets of `BSH_RGBWZ`?), and what `2 ·` in `2 · 16 · 0.04` stands for.
- **Update 2026-10-17 (open sea, colleague feedback):** the sea is now drawn everywhere, on a world-coordinate lattice, from a periodic pre-rendered image (`crates/render/src/sea.rs`). Open water (texture 0) shows the sea checkerboard over the colour of the scene's most common deepest floor texture (`Meer_Meer02.bmp` in `Single_01.sze`); the result, RGB (24, 92, 140), is close to the original's (28, 89, 138), so the colour parameter `0xC0` may matter less than assumed. Each island's floor fades into open water over 8 tiles towards its border. Still unverified against the original: whether open water has a floor texture, whether the lattice uses world coordinates, and what the original shows between islands (needs screenshots). The gap fill that made rivers and coasts tile-blocky is gone; rivers still show hard tile diamonds and seams (see the river note below).
- **Update 2026-10-17 (reference video):** the sea's loop period in a History Edition gameplay video is ≈ 0.8 s, matching one animation step per `ANIM` ms (16 × 50 ms) — the current timing. The original's open sea is darker (RGB 28, 89, 138 vs ours 37, 107, 142); likely the unapplied colour parameter `0xC0` (`docs/render/iso.md`, "Reference").
- **Update 2026-10-16 (animation):** sea, rivers and surf animate from their `ANIM` records; the original's tick unit, per-object animation phase and the height at which water objects are drawn are not traced (approximations in `docs/render/iso.md`, "Water", "Animation and layers"). Rivers whose channel tiles are open water (texture 0) look tile-blocky because of the open-water fill approximation.
- **Update 2026-10-16 (b, water):** the open sea is drawn as animated sprites of `Anlagen.dat` entry 2801 on a staggered lattice at sea level 32 `HEIGHT` units (`docs/re/annowelt.md`, "Sea surface"); implemented in `iso::draw_water`. Still open: how the per-chunk sea bit is set, what shows under open water (texture 0), the animation tick unit, and surf/river objects (`FLUESSE`). Tile triangles (B–C diagonal) and 6 × 6 ground cells confirmed and implemented; per-corner light formula known, light vector not traced.
- **Update 2026-10-16:** (a) resolved by static analysis — heights per corner, one unit = 0.04 world units ≈ 2.06 px at zoom 0 (`docs/re/annowelt.md`, `docs/render/iso.md`); still open: triangle split and the per-corner light byte. (b) open water and ground textures 1–10 are not in the terrain mesh (`AnnoWelt.dll` `0x1009b920`); their drawing path is not found. (d) shadows = 5/8 brightness, depth-tested, not depth-writing (confirmed); default animation frame still open.
- **Area:** rendering
- **Question:** (a) How `HEIGHT` (0–208) raises the ground: pixels per unit, per-corner heights and slopes. (b) How open water (texture 0) is drawn. (c) Exact draw order for overlapping multi-tile objects and for objects vs. raised ground. (d) Which animation frame is shown at rest, and how shadows (`SHADOW` sets, `BSH_ALPHA`) are blended. (e) Whether the anchor rule holds for every footprint (castle 8 × 8: anchor + half diamond = 621 vs sprite height 616). (f) Draw order between the islands of a scenario (only matters where tall sprites rise into a neighbour's rectangle) and what the original shows between islands.
- **What we know:** tile size, tile placement, ground cell mapping and the anchor rule from sprite measurements and renders (`docs/render/iso.md`). Flat raised tiles with lift 1/2 or 1 px per unit show terraces and gaps, so (a) needs slopes.
- **How to resolve:** screenshots of the original at known camera positions (needs an x86 Windows/Wine host); Ghidra: the terrain and sprite blitters in `AnnoDisplay.dll`/`View.dll`.

## OQ-027: Scenario player and unit fields
- **Status:** mostly resolved 2026-10-17 — (a), (c), (d), (f) resolved; (b) likely; (e) partly
- **Update 2026-10-17 (d) resolved:** `attr` is the starting facing — ships 16 steps of 22.5°, soldiers 8 directions (D: `AnnoWelt.dll` `0x1001e01d`–`0x1001e041`, verified; `docs/re/fire-and-ships.md` §3.3). Open: how facing plus view rotation selects the sprite frame.
- **Update 2026-10-17 (`docs/re/annoscene.md`):** (a) the long header is a 24-bit length escape that the add-on writers reserve before knowing the length (D). (b) player 31 is skipped by every game-start loop; neutral/scripted owner likely. (c) `STADT2`, `CREW/ENTRY`, `ESEL` prefixes decoded (`docs/formats/sze.md`, "Nesting"). (d) `attr` is figure property `0x16`, used as a facing in 45° steps (soldiers likely; ships' 16 steps a guess). (f) colours are stored per player in `HEAD +0x4C` and assigned at game start (`sze.md`, "Players"). (e) `HEAD` fields decoded; `WAREN`, `PRIVAT`, `TASK`, `STADT2` contents open.
- **Area:** formats / scenarios
- **Question:** (a) Why `ANNOADDON1` files write every `STADT2` and `STADT2/PROD` record with the long header (`0xFF00` + `u16` length), even 22-byte ones, while `ANNO` files never do — a writer version flag, or a length that may exceed `u16` in the add-on's own saves? (b) What player 31 is (present in every scenario, last in the header series, missing from the state series in 22 of 23 `ANNO` files): nature/neutral, pirates, or the "no owner" slot? (c) The prefixes before nested records: `STADT2` 6 bytes (`u16` 0–8, then two `u16` that look like tile coordinates on the 1024 maps, e.g. 655, 476), `CREW/ENTRY` 6 bytes (looks like `u16 id`, `u16 figure`, `u8 owner`, `u8` — the start of a unit prefix), `ESEL` 8 bytes. (d) Unit `attr` (byte 0x05): ships 0–14, soldiers 0–7. Ship sprite sets have 16 frames per zoom group, soldiers' presumably 8 directions, so it may be the facing; unverified. (e) Contents of `HEAD`, `WAREN`, `PRIVAT`, `TASK`, `STADT2` and the `SCENE` children other than `SPIELER`/`INSEL5`/`INSELLNK`. (f) Player colours: ship entries carry only two colour tables (e.g. 1505: `MittleresHandelsschiff01.PCX` and `Schiffe\MittleresHandelsschiffKaputt01.pcx`, damaged), so sails and flags must be recoloured per owner at runtime; candidate: the one `Anlagen.dat` table with flag 4, `Flagge01_01.PCX` (OQ-022 a). **Update 2026-10-17 (f) traced:** the rule, the eight colours and which figures get them are confirmed (`docs/re/annodisplay.md` §8, `docs/re/annogame.md`) and implemented (`anno_assets::figure::recolour`). Still open: the colour the human picks on the colour-selection screen (the viewer uses the lowest free colour; the rest of the game-start assignment is traced, `docs/re/annoscene.md` §9, and implemented as `start_colours` — the earlier stand-in "player `p` → colour `p + 1`" is gone), the colour parameter of buildings (flags on `Anlagen.dat` table 109), and ships' flags (separate flag figures?). Earlier note: soldier palettes (figure entries 700–724) and flag palettes (`Turmflagge01`, `Schiffsflagge01_01`, `Ausschleusflagge01`, `Anlagen.dat` table 109 `Flagge01_01`) hold ramps of pure green `(0, g, 0)` (g = 255, 239, 222, … 107) at palette indices that differ per palette; drawn unchanged they show as neon-green sleeves, trousers, hat bands and flags (P, rendered at zoom 0–2). So the marker is the colour value, not an index range; the remap rule and the player colours themselves are not traced yet. Ship palettes have no pure green; a few smoke and grass palettes have isolated pure greens (g = 1, 8, 16, …) that are presumably not markers.
- **What we know:** layouts and counts (P), `docs/formats/sze.md`, `crates/formats/tests/scene_corpus.rs`.
- **How to resolve:** (a) look for the record writer in `AnnoScene.dll` (strings `STADT2`, `PROD`); (b)–(e) Ghidra on the scenario loader (`AnnoScene.dll` exports `AnnoScene`, `SaveGame`) and the unit classes; (d) also visually: draw ships with `attr` as facing and compare with screenshots of the scenario start.

## OQ-028: What an island link (`INSELLNK`) resolves to
- **Status:** resolved 2026-10-17
- **Update 2026-10-17:** a random real template of the same climate and size replaces each dummy at game start (`docs/formats/sze.md`, "Island links"; `docs/re/annoscene.md` §3–5). The viewer keeps a deterministic stand-in (no game seed).
- **Area:** formats / scenarios / rendering
- **Question:** Every `INSELLNK` names one of the 21 `INSEL4` `*_dummy.scp` templates of the same size (polar, tundra, nord, steppe, praerie, dschungel). Does the game place that dummy island, or pick a (random, seeded?) island template of the same climate and size at game start, as the "dummy" name and the endless-game scenarios (six of them have only links) suggest? If random, which seed and which candidate list?
- **What we know:** layout and corpus facts (P), `docs/formats/sze.md`, "Island links". The dummies are complete `INSEL4` islands, but flat grass squares without coast or objects (rendered 2026-10-17), so a replacement at game start is likely. Every climate/size pair used by a link has 6–80 real templates. Viewer stand-in until resolved: a real template of that climate and size chosen by island number (owner decision 2026-10-17; `docs/render/iso.md`, "Scene composition").
- **How to resolve:** Ghidra: who reads `INSELLNK` (`AnnoScene.dll`/`AnnoWelt.dll`, export `GetAnnoInselFileData`); compare two starts of the same endless scenario in the original (needs an x86 host).

## OQ-029: Record structure and meaning of the plain-text data files
- **Status:** open
- **Area:** formats / data / sim
- **Question:** (a) `BGruppen.dat`: which key starts a record in `[WAREN]`, `[BGRUPPE]`, `[BAUSTUFEN]`; units of `Preis`, `Menge`, `Priority`, `Force`, `Stufe`, `BauFirst`/`BauLast`, `Bonus`, `PreisLevel`, `Forsch`, `Wohnmax`. (b) `Wachstum.dat`: what the 6 × 6 `Proz` grid per ground texture `Id` means (growth chance per ground cell?), and `Klima`, `Bridge`. (c) `wegspeed.dat`: the `Ob`/`Un` pairs and the eight `Mask` bit rows (walkability per slope class, per the German comments). (d) `Highmap.dat` `Tab` rows per `Id`. (e) Does the game tolerate the `Felder.dat` line `Pos     0, 0` (no colon) or is the file build-only? Which of the `[FILE]/[COLOR]/[TEXTURE]` files are read at runtime at all, rather than by the texture build tool? (f) How the game addresses the plain `Texte.dat` lists (by position within the section?). (g) `Wachstum.dat` line 765 lacks a comma (`100, 100, 100   10,    20,  50`): does the original read six numbers (whitespace also separates), five, or stop?
- **What we know:** the line grammar, counts and record layouts (P), `docs/formats/data-text.md`, `crates/formats/tests/text_corpus.rs`; `[ANLAGEN]` maps `Anlagen.dat` ids to names (P); `Wachstum.dat` ids are `Felder.tex` texture ids and its 6 × 6 grids match the 6 × 6 ground cells per texture (P), which makes (b) a per-cell value.
- **How to resolve:** Ghidra: the text-file reader (strings `Preis`, `Proz`, `WALKMASK`, `BGRUPPE`, `[ANLAGEN]`, `SHIPS`) and its callers; differential saves (PLAN M2.1) for prices and growth.

## OQ-030: 16-bit colour of the original
- **Status:** resolved 2026-10-17 — owner decision: the 24-bit palette colours are the reference; the 16-bit quantisation is not reproduced.
- **Area:** rendering / fidelity
- **Question:** the original converts every palette colour to RGB565 (or RGB555) before drawing (`AnnoDisplay.dll`, `docs/re/annodisplay.md` §8): red and blue lose their lowest 3 bits, green its lowest 2, with rounding `(c + 4) >> 3` / `(g + 2) >> 2`. The rebuild draws the 24-bit palette colours, so it is slightly smoother than the original ever looked (differences of up to 4 per channel, visible as banding in gradients in the original). Should the faithful mode reproduce the 16-bit quantisation (an output-stage option), or is the 24-bit palette the reference?
- **What we know:** the conversion formulas (D). The palettes themselves are 24-bit (P).
- **How to resolve:** owner decision; then, if wanted, a `rules`/render option `colour_depth = 16 | 24` applied when palette colours are converted.

## OQ-031: Font header sizes and glyph levels
- **Status:** open (narrowed 2026-11-14, UI-INFO-1: on the info panel the three levels are drawn opaque as (255,255,255), (0,0,0) and (66,61,66) as the 16-bit frame shows them, 0 differing pixels on 15 shots; the HUD counters are not checked)
- **Area:** formats / fonts / UI
- **Question:** (a) what the two `u16` at the start of a `.zei` `HEAD` mean (`size_a` 10–31, `size_b` 13–31; the glyph row count equals `size_b` in four fonts and is 4–6 more in the others); (b) how the game draws the three pixel levels 1–3 (text colour, shadow, highlight? blended?); (c) why the two `Textures/Scape*.zei` have bytes after the NUL in their chunk name fields (`e0 e1 e2 e3`, `u32 16`) — a different tool version?
- **What we know:** layout and counts (P), `docs/formats/zei.md`.
- **How to resolve:** Ghidra: the font loader and text blitter (`AnnoDisplay.dll`/`AnnoFrame.dll`, strings `CHARSET`, `.zei`); screenshots of the original UI text.

## OQ-032: x87 precision when the original loads `Anlagen.dat`
- **Status:** open
- **Area:** simulation / determinism
- **Question:** which x87 precision control is in effect while `AnnoGame.dll` converts the `PROD3` floats (`0x10009627`–`0x10009717`): the MSVC default of 53 bits, or 24 bits if a Direct3D device was created earlier without `D3DCREATE_FPU_PRESERVE`?
- **What we know:** exact emulation over all 921 entries shows 53- and 64-bit precision give the same integers. 24-bit precision changes two of them: `need1` of 1010 (6 → 7) and 3979 (3 → 4) (`docs/sim/production.md`, "Load-time conversion"). The rebuild uses the 53-bit values.
- **How to resolve:** read the FPU control word at that point under a debugger (fixture F1 in `docs/re/production.md`), or check whether any `_control87` call or Direct3D device creation happens before the scenario load.
- **History Edition (RE-HE-PRODUCTION-1, 2026-11-17, D + exact emulation):** HE has no x87 question here. `AnnoGameAddOn.dll` (`0x10004111`-`0x10004209`) and the x64 `AnnoGame.dll` (`0x180002dab`-`0x180002e9e`) convert in SSE single precision. Over all 921 entries this gives exactly the 24-bit values: `need1` of 1010 is 7 and of 3979 is 4 in HE. The open part is GOG's precision control alone. The GOG listing also shows that `need1` uses `q1` stored as a 32-bit float (`fst` at `0x1000964f`) while `need0` uses `q0` at x87 precision (`docs/re/forestry.md` §8.4).

## OQ-033: Owner check before building status icons
- **Status:** resolved 2026-10-18 — owner slot `+0xc4(3)` returns the player's Volk (people) number (`player+0x7a`, world property `0x1c`); the icon path proceeds only for Volk 1, which human and computer-opponent seats (player kinds 8, 11, 12) have; natives, pirates and Venice have another. Rebuild: `StatusTracker::shows_icons` = owner Volk == 1, supplied by the player state (`docs/sim/state.md` §4.5, §7.1; `docs/sim/production.md`).
- **Area:** simulation / UI
- **Question:** `AnnoWelt.dll` `0x10073010` (status icon on/off) proceeds only if the building's city owner returns 1 from slot `+0xc4(3)` (`0x1007302f`). The same owner "value 3" appears in `docs/re/fire-and-ships.md`. What is it — human player, the local player, a difficulty setting? Without it, a building's status code is never cleared by production (`0x10072fb0` needs a shown icon).
- **What we know:** the control flow (D); `docs/sim/production.md`, `StatusTracker::shows_icons`.
- **How to resolve:** trace the owner class's slot `+0xc4`; observe icons on AI buildings in the original.

## OQ-034: Goods requirement of the weapons workshop lines
- **Status:** resolved 2026-10-18 — `b` is the goods record's `Forsch` research id (`BGruppen.dat` `[WAREN]`, research id kind `0x38`); the bit is bit 1 ("researched") of the player's research state byte (player `+0xb0` table, set by the FORSCH/ENTRY flag bit 0). Goods with `b ≠ 0`: SCHWERT and RUESTUNG 1, LANZE 3, BOGEN 4, AXT 6, ARMBRUST 9, MUSKETE 12, KANONESHIP 38. Rebuild: `WeaponsWorkshop::unlocked` = `Forsch == 0 || researched(owner, Forsch)` from the owner's research state (`docs/sim/state.md` §7.1, Appendix A).
- **Area:** simulation
- **Question:** the `HANDWERKWAFFEN` tick (`AnnoWelt.dll` `0x10069550`) lets line *j* produce only if a byte `b` for its output goods is 0 or the owner reports bit 1 for it. The byte is at offset `0x18 + 26·g` of the table returned by owner slot `+0x6c` → slot `+0x08`. The bit is from owner slot `+0xbc` → slot `+0x08(b)`. What are `b` and the bit — a research (Forschung) id and "researched", or something else? Which goods have `b ≠ 0`?
- **What we know:** the control flow (D, `docs/re/production.md` §4.1a). Every line of the three weapons workshops (bows, crossbows, muskets, ship cannon, axes, lances) is a weapon of the military tree. The rebuild takes the result as an input (`WeaponsWorkshop::unlocked`).
- **How to resolve:** trace who fills the per-goods table (26-byte records) and the owner's slot `+0xbc` object; observe in the original whether a newly built bow maker makes crossbows before research.

## OQ-035: Deposit depletion setting, reserve flag and start amounts
- **Status:** open (a) resolved 2026-10-18: world property 14 bit 1 is the `ANNOADDON1` edition flag (AnnoScene `0x1000265e`–`0x1000268a` sets it from the root name; AnnoWelt `0x10063686` reads it), so depletion exists only in the add-on edition and is not an owner option; residual doubt: `[deposit+8]` is the island. (b) and (c) remain open.
- **Area:** simulation
- **Question:** three things about ore deposits (`AnnoWelt.dll` class `0x100637a0`, `docs/re/production.md` §4.4):
  - (a) the deposit's extraction (`0x10063670`) uses anything up only if world setting 14 has bit 1 set (`deposit+8 → +0x18 → +0x74(0x0e) & 2`). Which game option is that (likely "resources run out"), and what is its default?
  - (b) the reserve flag `+0x30` is 1 when a deposit is created. Who clears it? While it is set, deep mines never use the deposit up.
  - (c) deposits start with 2,000 t (`0x7d000`). Do scenario or savegame records set other amounts, and how is a deposit's goods (iron, gold, salt, gems) stored?
- **What we know:** the extraction and lookup rules (D). The rebuild takes the setting as an input (`depletes`) and starts deposits at 2,000 t with the flag set.
- **How to resolve:** trace the writers of `+0x28`/`+0x30` (savegame load, island object factory `0x10094e00`) and world slot `+0x74`; observe in the original whether a deep ore mine ever runs out.

---

# Decisions for the owner (M3 state model)

Source: `docs/sim/state.md` §13 (rows D1..D18) and the decision-needed items of the four M3 reverse-engineering reports (building creation, group lists, world tick, command set, 2026-10-18). Rule (owner): a deviation is **fix** when it is obviously unintended (removed in the rebuild and documented, no switch) and **decision-needed** when it could change the feel of the game. For every decision-needed item below the **faithful behaviour is the implemented default**; the alternative is an opt-in field of the `Rules` config (`SimConfig`/`Rules` are hashed, so peers with different options diverge visibly at tick 0). Nothing here has been decided; each entry waits for the owner. Entry order = D1..D18 of the spec.

## OQ-036: Reuse of freed building-list slots (spec D1)
- **Status:** open, owner decides
- **Area:** simulation / economy order
- **What:** each city keeps its buildings in six lists. A freed slot is reused only when the wrap-around scan from the last stored slot + 1 reaches it (not the lowest free slot); lists never shrink or compact; the scheduler's `n` counts every hole (AnnoWelt `0x10026a00`, `0x10026b30`, `0x100255c0`, `0x10023780`-`0x10023a4d`).
- **Why it may change the feel:** the order in which buildings tick (who claims goods first, tie-breaks) depends on the whole create/remove history, so compaction or lowest-free reuse changes economy micro-timing.
- **Faithful default implemented:** replicated exactly (`SlotPolicy::Original`; `SlotList::insert` in `slot_list.hpp`, tested against a naive transliteration of the original's loop, M3 stage S2).
- **Rules option:** `Rules::slot_policy` (`LowestFree` opt-in; compaction is not offered).

## OQ-037: Order of rect queries and `FindNext` (spec D2; RE "creation")
- **Status:** open, owner decides
- **Area:** simulation / determinism
- **What:** the six spatial sets are sorted lazily with an unstable quicksort keyed only on y and removed by swap-with-last; rect queries and `FindNext` return that set order (`0x10027000` sort, `0x100255c0`/`0x10026c70` swap-remove, `0x10023380` query order, `0x10023f50` mask order 1, 4, 8, 0x10, 0x20, 2). Ties and post-removal order are implementation-defined.
- **Why it may change the feel:** if market catchment, service coverage or stall detaching iterate a rect query, the choice among candidates depends on this accidental order; no faithful order is reproducible without transcribing the quicksort and its lazy-sort timing.
- **Faithful default implemented:** not possible; the default is a canonical total order `(list in rect_order, y, x, id)`, a documented deviation. The original order is a reserved value.
- **Rules option:** `Rules::spatial_order` (`YXSlot` default; `Original0x10027000` reserved, rejected by `Rules::validate()` until someone transcribes the sort, spec O-7). The owner says whether that transcription is worth doing.

## OQ-038: Events enqueued in front of the saved next node (spec D3)
- **Status:** open, owner decides
- **Area:** simulation / events
- **What:** the timed-event pop loop saves the next node before dispatch, so an event a handler enqueues in front of it waits for the next advance, one behind it is seen at once (`0x100add90`).
- **Why it may change the feel:** timing of cleanup and damage events depends on queue order and step size.
- **Faithful default implemented:** replicated (including the saved-next quirk).
- **Rules option:** `Rules::events_drain_new` (process everything due, including new events).
- **Guard (fix, not a switch):** one pop handles at most `Rules::events_max_dispatch` events (default 2^20, a limit) and then stops and reports it; the rest stays queued for the next advance. Without a cap, `events_drain_new` with a handler that always enqueues a delay-0 event never ends (the default loop can be kept running the same way by enqueuing behind the saved node). Below the cap the behaviour is identical. Related entry: OQ-056 (cancel and unlink order).

## OQ-039: Delayed hits land one step late (spec D4)
- **Status:** open, owner decides
- **Area:** simulation / combat timing
- **What:** delayed hits are enqueued with delay 0 during the unit (figure) phase, after the queue was processed in that advance, so they land in the next advance: 5-20 ms later in multiplayer, up to 100 ms in single player (`0x1003593e`, `0x100add90`).
- **Why it may change the feel:** damage timing differs between SP and MP step sizes; a variable-step port changes results.
- **Faithful default implemented:** replicated.
- **Rules option:** `Rules::events_flush_after_figures` (second event pass after the figure phase).

## OQ-040: The 30 s monopoly refresh runs only once (spec D5)
- **Status:** open, owner decides
- **Area:** simulation / scenario goals
- **What:** the MONOPOL tracker refresh (`0x1009d2a0`) runs on the first advance only, because its accumulator (`world+0xe8`) advances only inside the gated body (`0x1009d2a0`-`0x1009d2ce`). Almost certainly meant to run every 30 s.
- **Why it may change the feel:** fixing it makes monopoly owners and acquisition times change during play; monopoly-based scenario goals or AI behaviour that read the table would behave differently.
- **Faithful default implemented:** the table is frozen after the first advance, as in the original.
- **Rules option:** `Rules::monopoly_every_30s`.

## OQ-041: Player table ticks a fraction of the players per advance (spec D6; RE "world-tick")
- **Status:** open, owner decides
- **Area:** simulation / economy timing
- **What:** `min(d*32/50 + 1, 32)` players are ticked per advance (`0x1009c4d0`), `d` in ticks of 2 ms: 2, 4 and 7 players per advance for the multiplayer steps of 5, 10 and 20 ms, all 32 only from d >= 49 (about 98 ms, a single-player step near its cap). The AI ticks every advance.
- **Why it may change the feel:** upkeep and bankruptcy timing per player depend on step size, so SP and MP differ.
- **Faithful default implemented:** replicated (the cursor schedule).
- **Rules option:** `Rules::player_table_full_tick` (all players every advance, or a fixed per-tick schedule).

## OQ-042: The 300 s drought event (spec D7; RE "world-tick")
- **Status:** open, owner decides
- **Area:** simulation / random events
- **What:** the 300 s gate draws one PRNG value per island per gate even for islands without climate or cities (`0x100939b5`), and the 300 s event's drought is always centred on the first market/Kontor-group building of the lowest-numbered city, never random (`0x10093a10`, single caller: the 300 s event). Scripted droughts from AnnoScene are a different path (see OQ-054, "scripted disasters").
- **Why it may change the feel:** the draw order must stay for determinism; randomising the centre or disabling droughts changes where and how often droughts hit.
- **Faithful default implemented:** replicated (draw kept, centre fixed).
- **Rules option:** `Rules::drought_random_centre` (position of the 300 s event only; the draw is kept).
- **Implementation status (stage S7):** the 300 s event, its one draw per island per gate and the faithful centre (the first building of the market list of the first city that has one, floored to the chunk edge) are implemented (`start_drought`, `scheduler.cpp`). The option is a **reserved value**: `Rules::validate` rejects `drought_random_centre == true` ("reserved: not implemented (OQ-042)", like `prng_mode == PerIsland`), because the spec does not say what a random centre is (which tiles, how many draws, which draw site, whether it must be on a city's land), and every answer changes the PRNG timeline. An accepted option that did nothing would let a host or a peer believe it changed the game (S7 review round). The owner decides before it is implemented; the rejection is lifted then. The drought machine itself (growth of the area, the plateau, the retreat) is stage S13; a drought the event starts keeps its start record until then. With more than 32 city slots no drought is started at all (spec O-55: the area's city mask is a `u32`). **Since stage S13 (2026-10-23):** the machine runs (`drought_tick`, read from `0x1008aeb0`: 11 200 ticks out, 120 000 of plateau, 11 200 back with the defaults), the city mask has `ceil(city_slots / 32)` words (O-55 closed), and the constructor floors the centre; what the drought does to the tiles and the cities is still a seam (OQ-140), so a drought changes no tile yet.

## OQ-043: Drag build continues after a failed record (spec D8; RE "commands")
- **Status:** open, owner decides
- **Area:** simulation / building UX
- **What:** op 6 (`0x64`) continues with the next record when one fails (not enough money or material, blocked tiles) and spends money and goods record by record, so a drag-placement can end partially built; op 9 (`0x87`, editor) stops at the first failure (`0x10058a6d`, `0x10058b3b`).
- **Why it may change the feel:** this is the feel of dragging a road or wall with insufficient funds.
- **Faithful default implemented:** build as many as can be paid, in stream order.
- **Rules option:** `Rules::build_atomic` (all-or-nothing).

## OQ-044: Demolish removes the whole city when it is empty (spec D9; RE "commands")
- **Status:** open, owner decides
- **Area:** simulation / building UX
- **What:** demolish removes the whole city (and its stock) from the island when city slot `+0x78` (`0x1002f7f0`, predicate unread) returns 0 after a tile was demolished, with no confirmation (`0x10058f80`). Probably the last Kontor/warehouse.
- **Why it may change the feel:** a gameplay-visible loss of a city; the owner may want a guard.
- **Faithful default implemented:** hook only; the predicate is unread, so by default no city is ever removed (`Seams::city_is_empty` = false). The faithful predicate must be transcribed first.
- **Rules option:** `Rules::keep_empty_city` (opt-out reserved).

## OQ-045: The 7.5 min accumulator discards its overshoot (spec D10)
- **Status:** open, owner decides
- **Area:** simulation / random events
- **What:** the event 7.5 min accumulator is reset to 0, so the overshoot is discarded (`0x100ae16e`, `0x100ae140`) and the schedule of its PRNG draws depends on step size.
- **Why it may change the feel:** under variable single-player steps the repair (`acc -= 450000`) shifts when the event's draws happen and therefore every later random outcome.
- **Faithful default implemented:** discard (`acc = 0`).
- **Rules option:** `Rules::event750_keep_overshoot`.

## OQ-046: One global PRNG versus per-island streams (spec D11)
- **Status:** open, owner decides
- **Area:** simulation / determinism / performance
- **What:** the original consumes one world PRNG in sequential island order (`0x100a1740`). Per-island streams over the shared table (cursor = splitmix64 mix of a seed and the island slot) would make island ticks pure and parallel without prediction.
- **Why it may change the feel:** it changes random outcomes (events, small-farm animal rolls); same distribution, different sequence.
- **Faithful default implemented:** one global stream. `PerIsland` is **design-only**: a reserved `Rules` value that `Rules::validate()` rejects until stage S16 builds the per-island cursor state (field list, hash scope, save entry, header seed).
- **Rules option:** `Rules::prng_mode` (reserved).

## OQ-047: Figures never return in the interim (spec D12, stand-in)
- **Status:** open, owner decides
- **Area:** simulation / economy pacing
- **What:** in the original, carriers, workers and animals walk and return; the trip length is unread (unit slot `+0x74`). Until figure movement is ported a spawned figure never returns, so its counter stays raised.
- **Why it may change the feel:** it directly limits how many carriers and workers a building can have out, and therefore economy pacing, until figures are ported.
- **Faithful default implemented:** never returns (stand-in; inert).
- **Rules option:** `Rules::interim_figure_return_ticks` (0 = never; N = return after N ticks).

## OQ-048: Figure positions as fixed point; floats on the wire (spec D13; RE "commands")
- **Status:** open, owner decides
- **Area:** simulation / determinism
- **What:** figure positions and speeds are x87 floats in the original (`0x10059220`), with no oracle; several commands carry f32 (`0x7a` speed, `0x6e` spawn x/y and scale; `0x1005e230`, `0x1005d510`). The port uses Q24.8 fixed point, integer speeds and a speed in integer percent.
- **Why it may change the feel:** path and arrival ties and speeds may differ from the original; the format is the owner's call before figures are ported.
- **Faithful default implemented:** not possible (floats cannot be in checksummed state); Q24.8 is the stand-in.
- **Rules option:** none (a fixed-point format choice, spec O-47).

## OQ-049: Original command encoding versus plain lists (spec D14; RE "commands")
- **Status:** open, owner decides
- **Area:** net / replays
- **What:** the `0x64` group codec makes followers inherit `rec+7` from the group head and merges records only on equal type and `rec+8`; followers are relative to the head, at most 15, |d| <= 127 (`0x1005c8cf`, `0x1005cc07`, `0x1005e230`). The port uses plain widened lists on the wire.
- **Why it may change the feel:** no game rule changes; it only decides whether original-format replay import is wanted.
- **Faithful default implemented:** plain lists; the original codec exists only as an optional replay-import decoder (`legacy::decode_0x64`).
- **Rules option:** none (a tool choice).

## OQ-050: Unported class tick bodies are inert (spec D15, stand-in)
- **Status:** open, owner decides
- **Area:** simulation / buildings
- **What:** houses, markets, public buildings, military, hunters, ships, doctors, schools and the castle do something after their gate in the original; the bodies are unread (`0x10076230`, `0x100702d0`, `0x10070c62` and the other class ticks). The gate periods (500, 2500 houses, 5000 stalls and the inn, 166 towers and cannon towers; the compare constants of every class tick are read, `docs/sim/state.md` Appendix C) are carried as data only; nothing invents a body.
- **Why it may change the feel:** the hashed `last` fields and the future timeline of those classes move once real bodies arrive.
- **Faithful default implemented:** inert (`TickKind::None`, `last` untouched).
- **Rules option:** `ClassInfo::tick` per class (data).

## OQ-051: Unported subsystems are inert hooks (spec D16, stand-in)
- **Status:** open, owner decides
- **Area:** simulation / determinism
- **What:** the city passes (including random events), the fauna sweep, the AI, the drought tile effects and the event handler bodies draw from the PRNG and mutate state in the original (`0x1002ba80`, `0x1009366f`, CompLogic, `0x1008aeb0`, `0x100adae0`, `0x100adb80`). They are inert hooks at the exact original call positions and the PRNG timeline is recorded as short (`kPrngTimelineVersion`, hashed, in the replay header).
- **Why it may change the feel:** random events, wildlife and computer opponents are absent until ported, and the PRNG cursor diverges from the original at the first would-be draw.
- **Faithful default implemented:** inert hooks.
- **Rules option:** `Seams::*` (named, hashed).

## OQ-052: Placement validity is a stand-in (spec D17, stand-in)
- **Status:** resolved for the supported classes and implemented (MAP-BUILD-1 packages B and C, 2026-11-02): `placement_rule` is the default of `Seams::placement_rule`; the D17 stand-in is only the named seam `stand_in_placement_seam()`. Since 2026-11-04 that seam stores the terrain's height for the records it accepts (`placement_rule`'s byte where that rule accepts, else, own design (N), the window's highest vertex; `ship-placement.md` §6), under the new name `stand_in_placement_terrain_height`; its verdict is unchanged. Open: the unsupported classes below.
- **Area:** simulation / building UX
- **What:** the island placement check is `0x1007c790` through island slot `+0x6c`, type slots `+0x6c` (`0x10008920`) and `+0x68` (`0x10008f90`). Now read and emulated (`docs/re/ship-placement.md`; contract `docs/sim/ship-placement.md`): for ordinary land (flag word `& 0x7017 == 0x0004`, 254 BuildCmd-reachable types) every vertex of the footprint window must be one multiple of 16 and at least 32, and that value is the height byte; the coast class (`& 0x7017 == 0x2007`, 19 reachable types) uses the shore rule of `ship-founding.md` 10.4. The apply path of the original skips the analysis and trusts the client's byte 8; the port derives it on the server.
- **Still open (explicit `Unsupported`, never a default accept):** class `0x3000` (8 `MINE`, 4 `STEINBRUCH`; helper `0x10008a80` reads the type's `HIGHMAP` table at `+0x234`), `0x400000` same-PRODTYPE replacement over a market/warehouse (`0x10027b62`), and an original-runtime capture of a real build click (NOT_RUN). Narrowed 2026-11-27: flag bit `0x10` (per-chunk coverage test `0x1007c955`-`0x1007cb3d`) is decoded and emulated (`docs/sim/salt-extraction.md` §18, 40,000 cases, 0 mismatches) and implemented in `placement.cpp` `coverage_rule`; class `0x3000` now places mines whose ware is salt or iron (with ore evidence) and quarries with their `HIGHMAP` table. Still `Unsupported`: gold and gem mines, other types with bit `0x10`, and `coverage_rule`'s own edge cases (footprint wider than a chunk, negative world coordinates).
- **Why it may change the feel:** mines and quarries cannot be built until the `0x3000` helper is read; building over a same-type market is refused.
- **Faithful default implemented:** the rule above (`placement.cpp`, `docs/sim/ship-placement.md` section 6); the stand-in is an explicit seam.
- **Rules option:** `Seams::placement_rule`.

## OQ-053: Deposit goods and amounts are placeholders (spec D18, stand-in)
- **Status:** open, owner decides
- **Area:** simulation / scenarios
- **What:** deposit goods and amounts are assigned by the scenario generator (`0x10078960` BERGWERK2, OQ-035 b/c). Default: scenario-given goods, 2000 t, reserve flag; depletion only in the add-on edition (OQ-035 a).
- **Why it may change the feel:** mine yields and run-out times in loaded scenarios are placeholders until the generator is read.
- **Faithful default implemented:** the placeholder values above.
- **Rules option:** `ScenarioSpec::DepositSpec` (data).

## OQ-054: Open research items from the M3 reverse-engineering reports (not blockers)
- **Status:** open (compact list; each item has an extension point or a default in `docs/sim/state.md` §12, listed there as O-n)
- **Area:** reverse engineering
- **Building creation (RE "creation")**
  - No direct caller of the building-index `Attach` (`0x100259c0`, vtable `0x100c2e48` slot `+0x28`) / `Detach` (`+0x2c`, `0x100260f0`) found: who passes an explicit slot (O-2).
  - Meaning of type slot `+0xd8` (32-bit mask feeding index counters `+6..+0x45`), type slot `+0xcc(2, x)` (running cost?), building slot `+0xc4(0x8e)` per class and building slot `+0x90` values other than 1 (O-9).
  - `RemoveAt` tail not read: PRODTYPE switch `0x10029540`, goods `0x51`-`0x56` handlers (`0x1002c740`, `0x1002cb20`, `0x1002c090`, `0x1002c9c0`, `0x1002d2a0`), message record for owner value `0x2c`, island slot `+0x7c` tile clearing, the third `RemoveAt` argument (O-5).
  - `Place` pre/post `Create` details: market/Kontor in-place replacement (`0x100279a0` branch `0x10027b62`, FindByTile mask 2, island slot `+0x150`, city slots `+0xc0/+0xbc`), land claim via island slot `+0xe8` for PRODTYPE `0x21`-`0x23`, well handler `0x1002cf60`, PRODTYPE `0x44/0x49/0x4e` hooks, tile-list fill for p `0x81/0x103`, island slot `+0x78` (O-4).
  - Meaning of record bytes `rec[7]`/`rec[9]`, building `+0x0f`, `+0x0e` (property `0x2b`, COMP chunk), `+0x0d` status bits beyond `docs/re/production.md`; bits 6-7 of `+0x0c` are never read (O-38).
  - City slot 0 (`0x1002f600`) increments byte `[city+0x17]`: user unknown; city byte `+0x16` and u32 `+4` only partly known (O-40).
  - Other building classes' `Load` slots (`+0x7c`): do they restore `+0x0a`/status time? Only the workshop `Load` (`0x10068640`) was read (O-39).
  - Whether island clear / city destroy compacts or rebuilds lists: only the list destructor `0x10023610` was found (O-48).
  - Unit/figure registry id allocation versus the cosmetic hook (island `+0x28` decor container): assumed separate.
  - The MP check that `tNetClientNet+0x10` is never set elsewhere relies on a scan of stores to `[reg+0x10]`; a store through an unusual addressing form could have been missed (O-50).
- **Group lists and placement (RE "groups")**
  - Which AnnoWelt/AnnoFrame/View code tests the type flag word (`+0x12` bits `0x2000` coast, `0x1000` mountain, `0x4000` road/bridge) and the per-tile WALKMASK/SHOTMASK/OWNMASK (`+0x88/+0xe8/+0x148`) against island terrain; the type-side helpers (`0x10008f90`, `0x10008920`) are read, their AnnoWelt callers are not (O-27).
  - Consumers of HEAD `[0x02]`, `[0x0b]`, `[0x0c]`, `[0x12]`, `[0x13]`, f32 `[0x14]`, `[0x1a/0x26/0x28/0x2a]`, `[0x20]`, `[0x24]/[0x25]/[0x2e]`, `[0x2f..0x30]`, `[0x32]` (looks like a text id, ~1600-1700, unverified) (O-21).
  - Where a building's research id (`+0xec`) gates placement or UI availability, and against which player state (only the deep-iron-mine use is known) (O-30).
  - Argument 2 of `PlaceBuilding` (city slot `+0xac`), i.e. the initial `last` of player-placed buildings: stored as time in `last`/status time, the dispatcher that supplies it was not traced (inferred: current tick); the command-to-`PlaceBuilding` path for `0x64`-`0x67`/`0x87` is open (`docs/re/tick-loop.md` names `0x1005c7f0`, which is a float helper).
  - Meaning of player slot `+0x9c(7)` (cost waiver in `PlaceBuilding`) and `+0x68` (assumed spend money); whether anything checks that the city can afford the goods before `PlaceBuilding` (O-9).
  - Source of deposit goods: who writes `[deposit+4]` and the mapping of the 9 ERZE kinds to goods ids 1-6 and others; amounts per deposit (OQ-035, O-37).
  - Consumers of the secondary per-group sets (`+0x178/+0x190/+0x130/+0x160/+0x148/+0x118`) and of the live counts at list `+8`; unread tick bodies: JAGDHAUS `0x10069f40`, WERFT `0x10074e90`, KANONENBAU/MILITAR `0x1006cc40`, WALFAENGER `0x10073720`, SCHLOSS `0x1006f1d0`, public buildings `0x1006b4e0/0x100755f0/0x100676b0/0x10067b50/0x10070c50/0x1006ab50`, MARKTKOMBI `0x1006c2e0`, houses `0x10076230` (O-23, OQ-050).
  - Whether the stream loader `0x100264a0` can be handed type ids of groups >= `0xc0` (it would create default-class objects in the production list; the rebuild refuses them).
- **World tick (RE "world-tick")**
  - CompLogic AI tick (profiler section 6, every advance from the player table update): PRNG draws, floats, determinism across peers (O-1; overlaps OQ-018).
  - Player group objects (class `0x1900`, 30 per player, tick `0x10062a40`): what they do after their 500-tick gate, where `[+0x330]` is updated, who creates them (O-20).
  - Consumers of the MONOPOL table (28 entries: 20 raw materials + 8 others; likely the BigBrother MONOPOL victory condition); dynamic check that `world+0xe8` never advances (O-24, O-16).
  - AnnoScene handler of message event `0x15a` (the 7.5 min event) and what gameplay it triggers (O-16).
  - Drought tile-level effects (object ids `0xe2/0xe3`, +2/-1, island slots `+0x140/+0x188`, message `0x17/0xce`) and chunk flag bit 1 consumers (O-15).
  - Island 15000-tick sweep `0x10093480`: spawn rules, table `0x100e34e8`, exact draw count; whether the 2000-tick growth `0x1008b5f0` draws via callees (O-12, O-13).
  - Island object manager traversal inside and across chunks (`0x10095770` bitmap scan, `0x10095ad0`) and each object's slot `+0x6c` tick (fire, plague, volcano, deposits), with PRNG order; the original is a do-while over a tile cursor (O-12).
  - **Island message manager** (`[island+0x30]`, `0x100793b0`): item tick bodies (slot `+0x60`, removal helper `0x10079270`) unread, so PRNG use and state writes are not established (O-52).
  - **Scripted disasters**: the drought-area constructor `0x10087280` (island slot `+0x15c`) is called by AnnoScene (`0x10013870`, `0x10013a1a`, handlers `0x100137d0`..`0x10013a2a`) with caller-supplied x, y and length (script disaster DROUGHT, corroborated by `docs/re/fire-and-ships.md` l.53); island files carry a DUERRE record; same family: the other script disasters (O-51).
  - Unit registry phase A (circular sector list, `0x10097f10`), unit slot `+0x74` (figure movement/jobs), destruction routine `0x10097520` (O-8, O-17).
  - Timed events: whether the enqueue `0x100adef0` is ever called with subtype 1 (payload: three `f32` at `+0x18`/`+0x1c`/`+0x20`, `0x100adf92`..`0x100adfa4`); the kind-0 sites (`0x10063cf1`, `0x100943d5`) pass 4 and the kind-1 site `0x1003593e` passes its subtype in a register (`ebx`), so its callers must be read. `TimedEvent` has no field for subtype 1; one is added if it is reachable (spec §4.10).
  - Meaning of world properties 0, 1, 2, 3, 11-13 (UI/AI side), property 6 bits 0, 4, 5, 6, 8-15, and property 5 (default true; SP toggle at AnnoFrame `0x10006fa0`) (O-29).
  - SKTIMER load (`0x1009cdd0`): does it restore the last-tick field; consumers of the countdown in scripts (O-31).
  - Building index `Add` (`0x100259c0`) free-slot hint update and `Remove` (`0x100260f0`) exact policy (O-2).
  - Player defeat processing `0x10020550` and who sets `[+0x295]`; meaning of player `+0x1ac` tables (slot `+0xc8`) and `+0x2e8/+0x308` blocks (O-22).
  - Exact saved layout of the ENTRY event records and how the kind-0 loader maps delta/value (`0x100ada30`) (O-32).
  - World `+0x69e0` dword (`0x640014` set by Reset) and the 32-dword table at `+0x6948` (zeroed in the ctor, no other use found) (O-33).
- **Commands (RE "commands")**
  - Controller / player list commands `0x80`-`0x86` and `0x90` (controller kinds 1..5 and 8/0xb: floats, u16 id lists, army/ship groups, patrol positions, computer-player input?); only dispatch and the ownership check in player slot `+0xd8` (`0x1001b090`) are read (O-42).
  - Exact semantics of `0x6c`, `0x6d`, `0x72`, `0x75` (kinds 3..11), `0x8c`, `0x8f`, `0x96`, `0x97`, `0x70` (kinds 1/2), `0x6f`; which building classes override slots `0xdc/0xe0` (`0x71`) and `0xc8` (`0x74`) (vtables `0x100c24e0`, `0x100c8848`, `0x100c9418`, `0x100c9598`) (O-42).
  - What `0x98` does in SP (city slot `+0xd0` = `0x1002c0e0`, building-at-tile fix-up), which UI action sends it, and whether it must exist in the C++ MP at all (O-43).
  - The UI veto hook `[client+0x124]/[client+0x128]` (ops 2, 6, 8, 9): who installs it, whether it is non-null when a remote turn is executed, whether a 0 return can differ between clients (potential desync source) (O-44).
  - Apply op 9 (`0x87`) in full (island slot `+0xa0`, `+0x80`, `+0x84`, city slot `+0xb0`): preview/blueprint versus editor auto-tiling; what op 2 (`0x65`, unit slot `+0xc0`) does for the object class it is aimed at (O-45).
  - City slot `+0xa0` branch details: the PRODTYPE `0x43/0x48` upgrade rule (helpers `0x1002c090/0x1002c740`), the `0x40000000` flag set by `0x100279a0`, what `[city+0x61c]` means (O-28, O-40).
  - Exact turn packet header in the client queue (5-byte header stripped before the ring), ring semantics of `0x1005b7a0` (release), the `+0xdea` recording/replay mode; whether the server stops forwarding when `Step` is paused (speed 0) (O-46).
  - Whether the factory `0x10024010` or building slot `+0x120` (called by `SetProperty 0x23`) does anything with `last` besides storing it; only the store of `(u16)now` is confirmed (O-50).
  - The 4-byte quantities in `0x6e` (float scale const `0x100893e0`, divisor `0x10089140`) and the unit-position fixed-point conversion (O-47).
  - UI call sites per command type were recovered only for placement/demolish (tCursorAbriss, tCursorAnlageDefaultEdit, tCursorFigur/StadtPos); the other mappings are inferred from the handlers.
  - `0x73` clear path (goods == 0) and the meaning of the u16 fields `@4/@6` (amount versus price/limit) in the Kontor trade-list entry (O-14).
  - The Kontor goods byte `city+12g+0x0b` is ONE signed byte, the trade-list index (read in the S6 review round: setter `0x1002dbd0`, getter `0x1002db53`, constructor `0x1002fa11`); still open: whether the value a player's UI sends to `0x7c` always equals the entry index, the range of the build-goods setting (`0x7c` mode 9, `[city+0x48c+8k]`) and how a Kontor level changes the warehouse capacity (`+0x624`) (O-14, O-57).
  - Whether the class `Load` that follows `Create` for a building of a saved game (`0x100264a0`) keeps a mine's saved deposit or searches again (O-58).
  - The derived 32-bit "service counter != 0" mask at building-index `+0x50` that the original recomputes on every counter change, and the u16 width of the counters at `+6+2b` (O-40).
  - What the type reader does with a `PROD3` record of another size than 68 bytes (branch `0x100094d2`-`0x1000972f` reads the 68-byte layout; every entry of Anlagen.dat has exactly 68), and with a `HEAD` record longer than the 56-byte buffer (`0x10009351`-`0x10009365`; none exists). The rebuild treats the first as "no production data" and the second as a cut, and refuses a ticking class without production data (state.md F25, F26).
- **How to resolve:** each item names the address to read; none blocks M3 (every one has a seam or an inert default in `docs/sim/state.md` §12).

## OQ-055: Small farm animal kind: `draw & 7` versus `draw % size` (spec D19)
- **Status:** open, owner decides
- **Area:** simulation / determinism / moddability
- **What:** the original picks the kind of a small farm's animal with `table[draw & 7]` from a table of 8 entries (AnnoWelt `0x1006f810`-`0x1006f838`, table `0x100c8d48`). The rebuild keeps the table as data and indexes it with `draw % kind_by_draw.size()`, so a modded table of any size works.
- **Why it may change the feel:** for the original table (8 entries, a power of two) the two are identical, so nothing changes in the faithful game. For a custom table whose size is not a power of two, a literal mask would leave entries unreachable or out of range; the modulus spreads the draw over all entries. Nothing in the original data can show a difference.
- **Faithful default implemented:** `draw % size()` (bit-identical to `& 7` for the 8 original entries). Always one draw per step with line 1 on and the farm not suspended.
- **Rules option:** `Rules::small_farm_kind_mask` (reserved: `Modulo` default; `Mask7` would use `draw & 7` and require a table of at least 8 entries), added only if the owner wants a literal mask for custom tables.

## OQ-056: Which timed event a cancel removes, and when the running one leaves the queue (spec D20)
- **Status:** open, owner decides
- **Area:** simulation / events
- **What:** (1) `cancel_tile` (`0x100ade40`) walks the queue in order and removes the first event whose kind and tile (two u16 words) match and whose stored subtype equals the argument, and only when the argument is 4 (`0x100ade79` `cmp ebx, 4 / jne`); with another subtype it never removes anything. No original caller uses another subtype. (2) `pop_due` (`0x100add90`) copies the payload to the stack (`0x100addb3`), saves the next node (`0x100addc4`), unlinks and frees the node (`0x100addd1`..`0x100addf5`) and only then calls the kind's handler (`0x100adae0` kind 0, `0x100adb80` kind 1; other kinds are dropped), so a handler that cancels its own tile finds nothing. Both were first tagged inferred in the S2 spec and are disassembled (the S2 review read them).
- **Why it may change the feel:** kind-0 subtype-4 events on one tile exist with delays 50 and 25 000 (hit/explosion cleanup and building destruction), so which of two equal-tile events a cancel removes (first, last, all) decides which rubble or cleanup timer survives; and a handler that wants to cancel its own tile only works if the event is still queued.
- **Faithful default implemented:** exactly the original: first match in queue order (kind, tile, subtype 4), the running event already out of the queue (`EventQueue::cancel_tile`, `pop_due`; tests pin both).
- **Rules option:** none reserved. Added only if the owner wants an alternative (cancel all matches, last match, any subtype, keep the running event queued until its handler returns).

## OQ-057: 32-bit arithmetic of the player tick: the statistics decay and the bankruptcy deadline (spec §1.1, F-time)
- **Status:** open, owner decides
- **Area:** simulation / players
- **What:** (1) every upkeep period the statistics `stat_a` and `stat_b` of a player become `u32(stat * 104) / 105` (AnnoWelt `0x1001b840`); the product is formed in 32 bits, so it wraps from `stat >= 41 297 763` (2³² / 104) and the statistic then falls to a fraction of its value (50 000 000 gives 8 619 359 instead of 49 523 809). What the two statistics measure, and whether they can reach that size, is unread (their consumers are not ported). (2) The bankruptcy deadline is `u32(t + 150000)` and the test is `t > deadline` (unsigned, `0x1001b900`): during the 150 000 ticks before tick 2³² (about 99 game days of play) the deadline wraps below `t`, so the player is declared bankrupt at the next visit, or onto 0, which is read as "not running" and set again.
- **Why it may change the feel:** (1) a wrapping statistic is a visible glitch if it is ever reached; widening the product to 64 bits would remove it but changes every statistic above the limit. (2) only after 99 game days; the same class as the 32-bit tick (F-time) that the gates keep.
- **Faithful default implemented:** both wrap exactly as the original's registers (tested: `player statistics decay by 104 over 105 in u32 once per upkeep period`, `player bankruptcy starts the grace period at the limit and ends it after`).
- **Rules option:** reserved (S4 review round, spec D21 and D22), both off by default and part of the header stream: `Rules::stat_decay_wide` (the decay product in 64 bits, capped at `0xFFFFFFFF`) and `Rules::bankrupt_deadline_wrap_safe` (the grace period over the u32 wrap: signed 32-bit difference, a deadline of exactly 2^32 stored as 1). Tests: `rules stat_decay_wide computes the decay in 64 bits and caps it`, `rules bankrupt_deadline_wrap_safe keeps the grace period across the u32 wrap`.

## OQ-058: The meaning of the player state byte (+0x28d): 1, 7 and 8 (spec §4.5)
- **Status:** open (evidence gap; no behaviour decision yet)
- **Area:** simulation / players
- **What:** the byte at player `+0x28d` is not a three-value enum in the original. The property setter (AnnoWelt `0x1001be0d..0x1001be1f`) stores any value and treats 8 as sticky (`cmp byte [edi+0x28d], 8` unless the new value is 7), the record loader (`0x1001d37a..0x1001d382`) stores the record byte and maps 7 to 8, and the player tick tests only "non-zero" (`0x1001b925`, `0x1001b927`). The rebuild names 0 (Alive), 2 (Bankrupt) and 3 (Defeated), keeps every other value as it is (read and written verbatim) and treats it as "not alive". What 1, 4 to 7 and 8 mean (scenario states such as "not yet started" or "left the game" are a guess) is unread; the scenario adapter (S14) and the setter will need it.
- **Why it may change the feel:** a scenario player in state 8 never goes bankrupt and its defeat flag stays set; the rebuild matches that, but it cannot yet say which scripted states exist.
- **Faithful default implemented:** exactly the above (tests: the open state bytes round-trip and every non-zero value skips bankruptcy and defeat).
- **Rules option:** none needed (no alternative behaviour is proposed).

## OQ-059: Constructor stores that the player model does not carry (spec §4.5)
- **Status:** open (evidence gap)
- **Area:** simulation / players
- **What:** the player constructor (AnnoWelt `0x10021600..0x10021836`) also stores `+0xa6 = 0xffff` and `+0x28c = 0x1f`, and the research object constructor (`0x10019190`) initialises `obj+0xc8` (a word, player `+0x178`) and 0x30 bytes of `0x80` at `obj+0xca..+0xfa` (player `+0x17a..+0x1aa`). None of them is in `Player` or `ResearchState`; their consumers are unread, so if they are queue or order state they are missing from the stream. The 65 initial research state bytes come from a table at `0x100e0bf6` (stride 8); it was read and is all zero, so "all entries zero" is correct. The player tick does not read any of the unmodelled fields. Also unmodelled: the player table tick (`0x1009c4d0`) brackets its AI call with two calls through `[esi+0x90]` (vtable `+0xb0`, then the object's vtable `+4` with argument 6 before and `+8` after; `0x1009c5a4..0x1009c5d5`), the same shape as the phase brackets of the world advance; read as a profiler or phase bracket with no state change, callee unread, so S8 must not lose them if they turn out to matter.
- **Why it may change the feel:** only if a consumer outside the player tick uses them (research queue, player colour mapping).
- **Faithful default implemented:** not modelled; `docs/re/players.md` has the addresses.
- **Rules option:** none.

## OQ-060: The shape of the island terrain (spec O-53)
- **Status:** open (evidence gap)
- **Area:** simulation / islands
- **What:** the rebuild's `Terrain` is three columns (`height` u8, `gfx` u16, `fertility` u8) kept as given, hashed by a digest and carried in the save frame. That shape is a stand-in, not a finding: which per-tile layers the original island object holds besides the 8-byte tile records, and how large they are, is not established (the placement check `0x1007c790` and the growth sweep read terrain, water and fertility facts; `docs/formats/insel.md` has the island file records they come from). No simulation code reads any of it yet, so nothing depends on the shape.
- **Why it may change the feel:** only once a consumer (placement S6/S10, growth S7) reads it; a wrong shape then changes which tiles accept a building or grow a crop.
- **Faithful default implemented:** the three columns as given, no required length; the scenario adapter (S14) decides what it fills them with.
- **Rules option:** none needed (no behaviour reads it).

- **2026-11-13, FISHER-RE-1c (narrowed):** the original corner-height buffer at island+0x14 is separate from both file HEIGHT and the eight-byte tile records. `AnnoWelt.dll 0x1008c18a`–`0x1008c1d3` allocates/zeroes (W+1)*(H+2) bytes; the logical grid is (W+1)*(H+1). HEIGHT load `0x10089150`–`0x1008922a` -> `0x10084870` copies file sample(x,y) unchanged to corner(x,y); the extra right/bottom corners stay zero. Saver `0x10089e01`–`0x10089f51` emits only the current W*H interior. This settles that terrain column's load shape, not all terrain layers or later setters (OQ-610); no engine shape changes here. [Addressed read and failed fish-water check](re/fisher.md#5-height-corner-grid-and-water-census-fisher-re-1c-2026-11-13).

## OQ-061: Island and city-ring members the model does not carry (spec O-54)
- **Status:** open (evidence gap)
- **Area:** simulation / islands
- **What:** the island property setter (AnnoWelt `0x10087b90`, jump table `0x10087c04`) stores key 8 at `+0xc1` (byte), key `0xb` at `+0xac` (dword), `0xe` at `+0xa6` (word), `0xf` at `+0xa8` (word), `0x10` at `+0xc3` (byte) and `0x11` at `+0xc6` (word, default 1); the reset zeroes `+0xb0..+0xbf`, `+0xc2` and `+0xc4`. The city ring also has `+0x40` (dword, the last added slot) and `+0x47` (signed byte, the highest used slot, initialised to `0xff`; `0x100967d0`, `0x100968b3`, `0x100969bb`), which are derivable from the city table. A fresh tile record is `word@0 = 0`, `byte@2 = 0`, `byte@3 = 0`, `dword@4 = 0x1e000200` (`0x1008c80d..0x1008c821`), so besides the owner nibble it carries bit `0x200` that `TileLayer::aux` (default 0) does not (spec O-11). No consumer of any of these was found.
- **Why it may change the feel:** only if a consumer outside the modelled sweeps uses them; unknown until read.
- **Faithful default implemented:** not modelled (zero or derived); kept out of the stream until a consumer is read, because every member added later is a stream version bump. The offsets are in `docs/re/islands.md`.
- **Rules option:** none.

## OQ-062: Which buildings a rect query returns (spec O-56, formerly D23)
- **Status:** closed (read in the S6 review round); only the result order stays a decision (OQ-037)
- **Area:** simulation / buildings
- **What:** the city's rect query (AnnoWelt `0x10023f50`, used for the market catchment, coverage and the drought centre) walks six y-sorted sets in a fixed list order (masks 1, 4, 8, 0x10, 0x20, 2) and calls `0x10023380` for each set. That function binary-searches the first building with `y >= rect.y - 8` (`0x100230d0`, `lea ebx, [edx - 8]`), walks while the building's y is not beyond `rect.y + rect.h - 1` and accepts a building iff `y + h > rect.y`, `x <= rect.x + rect.w - 1` and `x + w > rect.x`: the footprint overlaps the rectangle. The rebuild's `Island::rect_query` does exactly that (clipped to the island, once per building).
- **What differs from the original:** the result order (OQ-037, spec D2) and the 8-row start bound (a footprint taller than 8 rows whose top lies above `rect.y - 8` is missed by the original; the rebuild finds it, F3).
- **Faithful default implemented:** footprint overlap = the original. Test: `rect query canonical order and list masks`.
- **Rules option:** none for the membership; the place for the original's order is the reserved `Rules::spatial_order = Original0x10027000` (spec O-7, `Rules::validate` rejects it until it is implemented).

## OQ-063: What a building leaves behind on its tiles (spec O-5, D24)
- **Status:** open, owner decides (a stand-in until the original is read)
- **Area:** simulation / buildings / island tiles
- **What:** when a building is created the rebuild writes its type id into the `object` of every footprint tile, and when it is removed it writes 0 there, so whatever object the tile held before (a tree or crop of the growth sweep, an ore mark, scenery) is lost for good; after a demolition the tile is empty (object 0), not what it was before the building. The original keeps a building in its own tile record; what its `Create` and `RemoveAt` do with the tile object (island slot `+0x7c` tile clear, PRODTYPE switch `0x10029540`) is unread (O-5).
- **Why it may change the feel:** a demolished building could leave the growth sweep (stage S13) free to regrow trees on the tiles earlier than the original, or nothing at all where the original restores the old object; both are visible on the map.
- **Faithful default implemented:** object := type id on create, := 0 on remove (the stand-in; nothing else is known).
- **Rules option:** none added yet, because the original's behaviour is unknown; the reserved place is a rule that restores the previous object (it would need the object stored per footprint tile in the derived cache).

## OQ-064: The figure kind of a building without a figure id (spec O-8, O-59)
- **Status:** open, owner decides (a stand-in until the original is read)
- **Area:** simulation / buildings / figures
- **What:** when a workshop or farm step sends a figure, `consume` raises the home counter and queues a spawn whose kind is the first entry of the type's `figure_ids`. If the type has no entry (an empty list) or the entry is 0 (the file's "none"), the rebuild still raises the counter and spawns a figure of kind 0. What the original does for a building with no figure id is unread (the send path, the unit constructor and the job table, O-8).
- **Why it may change the feel:** a modded or damaged type table would make a building send an invisible kind-0 carrier that holds a counter for ever (until figures are ported, S12), and the building stalls at its `max_figures`; sending nothing would let the building keep working without a carrier.
- **Faithful default implemented:** the stand-in described above (counter raised, kind-0 figure spawned); the shipped Anlagen.dat has a figure id for every ticking class, so no original data reaches it.
- **Rules option:** none added yet. The reserved alternatives are to send nothing (no counter raised) or to reject a ticking class without a figure id at registry build time (`validate_against`); either would be a `Rules` option or a registry check, never a silent change.

---

# Decisions for the owner (rivers)

Source: `docs/render/rivers.md` §12 (rows D1..D16), the hydraulics stage S4 and the shading stage S5 (2026-10-19; OQ-071 to OQ-083 below the S4 entries cover the rows not listed before). Rule (owner): a deviation is **fix** when it is obviously unintended (removed, documented in `rivers.md`); **decision-needed** when it could change the look or feel: the default stated in `rivers.md` §12 is implemented behind an option and listed here. Every river speed is a model output ("plausible, not original"): the original data carries no discharge, no slope and no flow direction (`rivers.md` 1.2).

## OQ-065: River speed scale: reference speed, soft floor, cap, bank profile (rivers.md D1)
- **Owner look 2026-10-20:** the viewer (not the library) now defaults to `Reference::MedianCell` (`--river-speed median|fastest`), together with gain 4 (OQ-083); the owner called it "much better". Library defaults stay as above.
- **Status:** open, owner decides (visible since the shading stage S5, CPU path; GPU in S6)
- **Area:** render / rivers / flow
- **What:** the flow field is a model with tuning values `RiverConfig::out_speed` 0.9 tiles/s (0.63 m/s), `speed_floor` 0.12, `speed_cap` 3.0, `fall_speed` 2.5, bank roughness `bank_roughness` 4 and `bank_width_tiles` 0.30 (the margin runs at 0.2 of the core), bed smoothing `bed_sigma_tiles` 0.75, depth range 1.5-12 units. Measured on the 106 islands of the corpus (`river_qa --flow`): the median speed of an island is 0.12-0.48 (typically 0.21; the floor is 0.12, because most of a network is tributary where the speed grows with the area upstream), the 95th percentile 0.19-2.5 (typically 0.94), the falls 2.5, the mean 0.14-0.69.
- **What differs from rivers.md:** the Normalised discharge sets `out_speed` at the fastest cross-section that still passes half of the river's discharge (`RiverConfig::out_flux_share`), not at the sea faces: the original's mouth sprites are broad blobs (up to 15 tiles of sea face against a river 1.4 tiles wide), and measuring there made the river proper 2-3 times too fast and pinned half of all cells on the cap (first measurement, same island: median speed 2.8 tiles/s). A straight channel still has `out_speed` at its outlet.
- **Consequence of the default reference (review S4):** only the fastest cross-section that carries at least half of the discharge gets `out_speed`; everything upstream scales down with the area drained, so most of a network sits at or near the floor. Over the 106 islands the floor sets the speed of 17-90 % of the cells of an island (median island 38 %, 42 % of all wet cells; 23 islands above 50 %; `D_256x256_0045_5B`: 73.5 %, its median is exactly 0.12), the cap of at most 0.4 %. On a 20 px tile (zoom group 2) 0.12-0.33 tiles/s is 2.4-6.6 px/s (5-13 px/s at group 1): slow flow that compresses the contrast between narrows and wide shallows. Any pinch that passes half of the discharge and is at least 4 cells wide also sets the scale (rivers.md 14.2).
- **Option implemented:** `RiverConfig::reference = Reference::MedianCell` (viewer option follows with S8; `river_qa --flow --reference median [--median-speed T]`): the median cell of every river gets `median_speed` (0.4 tiles/s). Over the same 106 islands: the median island speed 0.40-0.66 (typically 0.43; 0.12-0.50 with the default), the 95th percentile 1.2-3.0 (median 1.8; 1.1), floor 15-41 % of the cells (median 20 %), cap up to 10.5 % (median 0.4 %; 7 islands above 5 %). Side-by-side contact sheets of the default and this option, same islands: `C:\Users\altin\Pictures\anno-rivers\S4\after_review` and `option_median_reference` (not in git); the S5/S6 sheets show both on the drawn river before the owner picks.
- **Seen on the drawn river (review of S5, the owner's window of `D_256x256_0045_5B` at group 1):** 55 % of the river samples are at the soft floor (speed under 0.15 tiles/s; median 0.138, p95 0.82, p99 1.34, none above 2 tiles/s), about 5 px/s at group 1, so most of the river drifts nearly still and the contrast of narrows against wide shallows lives in the 0.8-1.3 tiles/s tails. Together with the quiet default light (OQ-083: the temporal change of a river pixel is the legacy's, 1.9 levels per 250 ms) this does not read as "faster in narrows, slower in wide shallows" at the defaults. Review of S6 on the GPU frames of the same window: median screen speed 3.2 px/s, 86 % of the river pixels move under 6 px/s, so narrows and wide reaches hardly differ on screen. Not decided here: `Reference::MedianCell` (median cell 0.4 tiles/s) and `--river-gain 4` are the options to compare on the sheets (`C:\Users\altin\Pictures\anno-rivers\S5\sheets`, gain 4 at group 1).
- **Why it may change the feel:** rivers slower or faster overall; with the floor at 0.12 the slow tributaries still move.
- **Faithful default implemented:** the values above (`rivers.md` §2.4 defaults, `Reference::FastestSection`); there is no original behaviour to be faithful to.
- **Rules option:** `RiverConfig` (all fields); the viewer option follows with S8.

## OQ-066: Discharge model (rivers.md D2)
- **Status:** open, owner decides
- **Area:** render / rivers / flow
- **What:** `Normalised` (default: every river reaches `out_speed` at its reference section, so a creek and a large river look alike there and differ along their course), `Absolute` (a fixed lateral inflow `inflow_rate` 0.003 tiles/s per tile^2: long rivers are faster; the value is a first estimate that makes `D_256x256_0045_5B` reach about 0.9 at its main stem, not yet calibrated by contact sheets) and `Sourced` (inflow only at detected heads, `source_speed` 0.25 tiles/s times the cross-section; the heads are the local maxima of the distance to the outlets, so the divide of a braid also counts as a head: a limitation of the heuristic).
- **Why it may change the feel:** which rivers look fast; whether tributaries start slow or at a constant speed.
- **Faithful default implemented:** `Normalised`.
- **Rules option:** `RiverConfig::discharge`; contact sheets of the three on the same islands come with S5/S6 (rivers.md Q6).

## OQ-067: Rivers without sea contact: where they drain (rivers.md D14)
- **Status:** open, owner decides
- **Area:** render / rivers / flow
- **What:** a connected piece of river without a face to the sea (136 of the 257 rivers over the 106 islands of the corpus, 81 of 159 in the 72 island templates; `river_qa --flow` and the corpus test list every island) has no outlet. It gets a pseudo outlet at its lowest surface level, then lowest bed (cells of a river-mouth sprite win over both): the cell and its neighbours within two steps (5 cells in a channel one cell wide, up to 13 in an open reach); the direction of its flow is therefore a guess where the data has flat tiers (95 % of the pieces have the sea level height). Most of them are the pieces left over where the data itself breaks (below). The "flows down the distance to the outlets" figure of `river_qa --flow` is measured against that same guess for them, so it cannot show a wrong-way stretch; over the rivers with a sea face it is 86.5-100 % (median island 99.6 %, column "downstream sea %"). The visible risk, once S5 draws, is flow running towards the head on a third of the rivers. The list of all 257 rivers with bounding boxes and pseudo outlets (`river_qa --flow --flow-rivers FILE`): `C:\Users\altin\Pictures\anno-rivers\S4\rivers_all.md` (not in git); the pseudo outlets are magenta in the contact sheets.
- **Seen on the drawn river (review of S5):** in the owner's scene `D_256x256_0045_5B` the arrow picture of the sea-less pieces shows two streams flowing towards each other at a hidden junction (the left chain's lower stretch: the upstream part runs down to the left, the downstream part runs up towards it) and a dead-end pond that receives inflow from the bottom and turns towards its closed top; in the real frame this reads as water running into a wall. The sea-connected course elsewhere (a U-shaped meander in Tundra, an S-bend in Praerie, a hairpin in Steppe) follows one consistent line, so this is specific to the sea-less pieces. Crop of the left chain with the arrows: `C:\Users\altin\Pictures\anno-rivers\S5\owner_quiver_lower_left_chain.png` (the full window: `S5\light\gain1\owner_D0045_g1\D_256x256_0045_5B_g1_quiver.png`; the basin at the bottom right of the crop is OQ-070).
- **Seen on the GPU frames (review of S6, the same window):** at the three pseudo outlets the quiver shows arrows that point downstream upstream of the outlet and back against the course at it (a wrong-way stretch of one to two river widths), and these spots are the fastest water of the scene: 46 % of the pixels above 20 px/s sit in 8 of 44 coarse cells. The contrast of narrows against shallows that the owner asked for is therefore dominated by pseudo-outlet artefacts rather than geometry. At the default gain 1 they are hardly visible; they will show once the gain is raised (OQ-083). **The sea-less rivers of `D_256x256_0045_5B` (`river_qa --flow --flow-rivers`, tile coordinates; bounding box x, y, w, h and the pseudo outlet):** river 0, 122 cells, box 154.6, 53.5, 2.1 x 1.5, outlet 156.6, 53.8 (the cliff-ending reach near the middle left); river 4, 1652 cells, box 137.9, 111.4, 15.1 x 6.6, outlet 149.0, 115.8 (the left chain); river 5, 526 cells, box 154.0, 116.0, 5.0 x 3.6, outlet 154.9, 116.9 (bottom). **Do not raise the river gain by default before this is decided**; look at the sheets with `sea_less_speed_scale` 0 (still water) and 0.3 next to the default 1, together with OQ-083.
- **Why it may change the feel:** a stretch that flows the wrong way round (towards its head) next to a data gap.
- **Faithful default implemented:** lowest level, then lowest bed, mouths first (`RiverFlow::kPseudo` marks the cells).
- **Rules option:** `RiverConfig::sea_less_speed_scale` (1 = flow as solved, default; 0 = still water; every cell of such a river carries `RiverFlow::kSeaLess` so that a renderer can fade it). Before S5 shows the flow by default: review the list with the owner and consider showing flow only on sea-connected and fall-linked rivers until this and OQ-068 are decided. Further candidates, not implemented: join the piece to the nearest river within 1-2 tiles (see OQ-068), or choose the end nearest to a sea-connected river.

## OQ-068: Gaps in the river data (rivers.md D13)
- **Status:** open, owner decides
- **Area:** render / rivers / data
- **What:** where the painted bed of two river pieces does not touch (a few tiles apart, a cliff between them, or bed pieces at different tiers without a fall) the raster has two rivers. Fall and mouth pieces link the rivers that meet inside their footprint: a straight channel of at most `RiverConfig::bridge_tiles` 2 tiles, flagged `kBridge` (this is a **fix**, not a decision: "falls and mouths are the links of a river", rivers.md 1.2, the sprite alpha alone leaves the cliff foot disconnected; it only matters for the flow raster, the drawn water is unchanged). Gaps elsewhere are left as the data has them: `RiverMask::bridges` counts only the fall links and the rest shows up as separate rivers in the corpus table.
- **Why it may change the feel:** a river cut in two by a gap flows to two outlets; with a patch (`bridge_tiles` for every piece pair) it would flow as one river.
- **Faithful default implemented:** log and list, never patch (rivers.md D13) beyond the fall and mouth links.
- **Rules option:** `RiverConfig::bridge_tiles` (0 turns the fall links off too); a general patch is not implemented.
- **Owner look 2026-10-20 (fix + decision):** on the canyon island the visible gaps were not separate pieces but the one-corner-wide painted trench: corners at level + 1 (the original's depth test, `z + 10`) fail the stricter water test, so the water broke along touching pieces. `RiverConfig::gap_patch_tiles` (viewer `--river-gap-patch`, default 8; library default 0 = data as is) now (1) deepens every trench corner inside a piece to `level - kGapBedDepth` (5) in the water's own copy of the heights and (2) joins pieces up to that many tiles apart (Kruskal, shortest first; interpolated level, carved bed; only the 4 tier changes z80 to z32 of this island, 5.4 to 6 tiles apart, under cliffs). The owner: "looks good". Other islands still to be checked (`river_qa`).
- **Survey of all river islands 2026-10-20 (T6, docs/render/rivers.md 13.1):** 72 island templates have river pieces; patch 8 against 0 gives no regression (no island with more components, split, lost or gap pixels), gap pixels 94 -> 0 (group 0), components 363 -> 339 (group 1, 8 islands improve), but enhanced river water outside the painted bed grows from 5.8 % to 15.3 % of the original river pixels (a thin fringe at bends and a few-tile tail at open river ends, up to 19.5 % of an island's original river pixels; 0 of 444 scenes failed to load; the task text's 106 islands was not reproduced: 72 templates, or 112 islands placed in 36 of 50 scenarios). Owner decides: keep 8, a smaller value, or deepen only real gap cells. No default changed.
- **Owner decision 2026-10-20:** deepen only the real gap cells and join only facing bed pieces (no tails at open ends), as a new `RiverConfig` mode; the viewer keeps `--river-gap-patch 8` until that mode exists and matches patch 8's connectivity with patch 0's spill. Task T6c in `docs/orchestration/TASKS.md`.

## OQ-069: Ponds and lakes (rivers.md D7)
- **Status:** open, owner decides
- **Area:** render / rivers / flow
- **What:** water bodies of fewer than 12 cells (1/6 tile^2) are not solved: a static eddy of `pond_swirl` 0.03 tiles/s in a direction from smooth noise, so a pond is not frozen. Larger bodies are solved like rivers (a lake with a pseudo outlet).
- **Why it may change the feel:** tiny puddles move slightly; set 0 for still water.
- **Faithful default implemented:** swirl on, 0.03 tiles/s, threshold `pond_cells` 12.
- **Rules option:** `RiverConfig::pond_swirl`, `pond_cells`.

## OQ-070: Mouth-sprite basins in the flow raster (review S4)
- **Status:** open, owner decides (visible since the shading stage S5, CPU path; GPU in S6)
- **Area:** render / rivers / flow
- **What:** the original's river-mouth sprites are broad blobs (up to about 6 x 3 tiles; roughly 10 % of the wet cells of `N_256x256_0002_2B`), and most of that area lies behind cliffs and forest in the render, so it is never visible. The whole blob is a wet flow domain: it runs at fall speed where the surface slope calls for it (the level falls steeply over it), it counts in the discharge bands, and five islands have more than 5 % of their cells at 2.35-2.5 tiles/s only because of it. The two lobes of a mouth fan point at each other on the short sea-contact stretch.
- **Why it may change the feel:** fast, converging flow at every mouth, and the look of the mouth fan in the sea blend.
- **Faithful default implemented:** the blob is part of the domain, as drawn by the shipped enhanced water (the gap fix and the mouth look are unchanged); `transition_passes` softens the speed across it (fix).
- **Rules option:** none yet; candidates: limit the mouth-fan speed to the river speed, or drop wet cells that the depth test hides from the flow domain (raster only, nothing drawn changes). Decide with the S5/S6 sheets of `D_256x256_0045_5B` and the `Single_01` mouths in front of you.

The taste options D1b-D16 of `rivers.md` §12 that earlier stages did not list, and the decisions of stage S5 (2026-10-19). "Not built" means the feature itself comes with a later stage: its default is **off / the faithful behaviour**, so there is nothing to switch yet; the option is named here so the owner can decide before it is built.

## OQ-071: Picard refinement of the Manning form (rivers.md D1b)
- **Status:** open, owner decides (not built)
- **Area:** render / rivers / flow
- **What:** the solver uses the linear conveyance form (one SPD solve, `K ~ h^(5/3)`); the true Manning form `K = k_M h^(5/3) / (nu sqrt(|grad phi| + eps))` by Picard iteration (`RiverConfig::picard_iterations`, guarded, falls back per river) is ill-conditioned exactly where the data is flat.
- **Why it may change the feel:** slightly different speed split at braids and falls; at best a refinement of a model that has no original to compare with.
- **Faithful default implemented:** linear conveyance (`picard_iterations` 0). **Rules option:** `RiverConfig::picard_iterations`, to be built in S7.

## OQ-072: Standing waves at falls and fast reaches (rivers.md D3)
- **Status:** open, owner decides (not built, S7)
- **Area:** render / rivers / shading
- **What:** Froude-number light bands (E12, E13) where the flow is supercritical, i.e. at the foot of falls and rapids.
- **Why it may change the feel:** more visible structure at falls. **Faithful default:** off (`RiverConfig::standing_waves`, not built).

## OQ-073: Which objects are flow obstacles (rivers.md D4)
- **Status:** open, owner decides (not built, S7)
- **Area:** render / rivers / flow
- **What:** rocks and cliffs in the water would deflect the flow and shed a wake; the data has no object categories (`WALKMASK` meaning unknown), so the rule is a footprint test (<= 16 tiles, >= 50 % wet) AND a short id list (`RiverConfig::obstacle_ids`, candidates 1502-1508, 1549-1551, 1572-1577, 1580, 1581, unverified) to be reviewed on contact sheets.
- **Faithful default:** no obstacles until the list is reviewed.

## OQ-074: Whitewater at falls and rapids (rivers.md D5)
- **Status:** open, owner decides (partly built)
- **Area:** render / rivers / shading
- **What:** owner 2026-10-18: no foam on rivers. S5 keeps the legacy slope rule for the rapids (`smoothstep(5, 14, slope)`, brighter and livelier light, no foam, no white) and advects it along the flow; Froude-driven streaks and an aeration tint toward (0.62, 0.82, 0.90) come with S7.
- **Faithful default implemented:** no foam, never white. **Rules option:** the rapids layer is `LayerConfig::rapids` in `RiverConfig::layers` (amplitude, scale, period) and `RiverConfig::rapids_base`.
- **Owner reconfirmation, 2026-11-07:** while reviewing river-mouth screenshots against OQ-081 (sea-side disturbance at the mouth), the owner independently reconfirmed "no foam" — said before being shown this entry, not in response to it. No change to the decision above; recorded here only as a second, independent data point for it.

## OQ-075: River width and edge (rivers.md D6)
- **Status:** open, owner decides (not built; the shipped gap fix is the default)
- **Area:** render / rivers / mask
- **What:** the drawn river keeps the original's width (`kBedEdge` 0.5, see `iso.md` "River gaps"); a wider soft edge (`edge_threshold` 0.40: shallow lobes filled, rivers a little wider than the sprites) belongs to the per-piece mask of S3, which was not built (S4 reused the shipped mask).
- **Faithful default:** the original's width.

## OQ-076: After a zoom change: analytic waves, cross-fade, snap or hold (rivers.md D8)
- **Status:** decided 2026-10-21 (owner: "yes" to the cross-fade): a 250 ms cross-fade from the analytic waves into the simulated window after a group switch; built in T3 stage 3 (`TASKS.md`).
- **Area:** render / gpu / zoom
- **What:** see `docs/perf/README.md` "2026-10-19 — zoom stutter": for 0.1-0.4 s after a zoom change the coast shows the analytic waves; a 250 ms cross-fade (default of the design), a snap, or holding the previous window are the alternatives. Rivers are not affected: they never use the wave simulation window.
- **Faithful default:** analytic waves, no cross-fade yet.

## OQ-077: Missing chunks: open sea or a stand-in from the nearest built zoom group (rivers.md D9)
- **Status:** decided 2026-10-21 (owner: "confirm"): stand-ins stay on by default; open sea remains `ANNO_VIEW_STAND_INS=off`.
- **Area:** render / frame / gpu
- **What:** a chunk that is not built yet draws open sea; the design option is the nearest built group's chunk. A chunk that waits for a river flow already draws the legacy river look on the correct mask (S5), not open sea.
- **Implemented (T1):** a visible chunk that is not on the GPU yet (still being built, or waiting for its upload) draws the nearest zoom group's chunks that are, scaled by the compositor's shader to the tile size shown (`GpuLimits::stand_ins`, default on; viewer `ANNO_VIEW_STAND_INS=off`, `bench_frame --stand-ins off` for open sea). The ratio is derived from `kTile` per axis (2 between groups 0 and 1, 2.1 between 1 and 2), nearest neighbour at pixel centres, the same integer rule in `render::stand_in_source` (CPU reference, `FrameRenderer::stand_ins`, off by default so the digests stay) and in `gpu.wgsl` (`Piece`). Rivers on a stand-in use the legacy look on the stand-in's mask; sea, water objects and ships are drawn at the group shown as always. Details and limits: `docs/render/iso.md` "Stand-in chunks". Open for the owner: whether the scaled content (blurry when enlarged, aliased when shrunk) is preferred to open sea, and whether a cross-fade into the built chunk is wanted (not built). Where the nearest group lacks a source chunk, the next group fills that part (per part, `stand_in_cover`); only what no group covers is open sea.
- **Faithful default:** open sea (`stand_ins` off).

## OQ-078: Legacy shimmer or flow shading by default in Enhanced water (rivers.md D10)
- **Status:** confirmed 2026-10-21 (owner: "looks good, leave as is"): flow on by default.
- **Area:** render / rivers / viewer
- **What:** flow is the default of Enhanced water (`--river-flow flow`, key `R`); `--river-flow legacy` (also `bench_frame`) keeps the shimmer that slides along fixed axes, bit-identical to the previous renderer (test). Since stage S6 (2026-10-19) the GPU compositor, the viewer's default renderer, draws the flow as well (R key and `--river-flow legacy` switch to the old shimmer on both paths); how visible the flow is at the default strength is OQ-083.
- **Faithful default implemented:** flow on. **Rules option:** `--river-flow`, `Layers::river_flow`, `FrameRenderer::river_flow`.

## OQ-079: RiverQuality Low / Medium / High (rivers.md D11)
- **Status:** open, owner decides (built and measured in S6, `rivers.md` 16; the definitions of the tiers are OQ-086, what an adapter below the gate gets is OQ-085)
- **Area:** render / gpu / rivers
- **What:** High on a discrete adapter; on any other adapter the highest tier whose measured cost **added to the legacy shimmer** is <= 1.0 ms per 1 M river pixels (`GpuLimits::river_gate_ms_per_mpx`), else Low. Measured 2026-10-19 (synthetic 1 M pixels of pure river, group 1, shear-free = every layer active): RTX 4090 (Vulkan) adds 0.016 / 0.026 / 0.040 ms per Mpx for Low / Medium / High (legacy shimmer 0.041 in total); the Ryzen iGPU ("AMD Radeon(TM) Graphics", Vulkan) adds 2.30 / 4.03 / 6.06 on a legacy cost of 8.11, the same iGPU through DirectX 12 adds 2.05 / 3.77 / 5.82 on 9.52. So the automatic choice is High on the RTX 4090 and Low on the iGPU. Override: `GpuLimits::river_quality`, `bench_frame --river-quality`, the viewer's `ANNO_RIVER_QUALITY=auto|low|medium|high`.
- **Faithful default:** as stated.

## OQ-080: Thalweg shift in bends (rivers.md D12)
- **Status:** open, owner decides (not built, S7)
- **Area:** render / rivers / flow
- **What:** potential flow is fastest at the inner bank of a bend, the opposite of nature; the optional correction (E14, `thalweg_shift`) moves the maximum to the outer bank. **Faithful default:** off; the inner-bank maximum is documented and tested.

## OQ-081: River plume: momentum from mouths into the wave simulation (rivers.md D15)
- **Status:** decided 2026-11-07 (owner: wants this built for Enhanced water) — not yet built; stays `render-only`/off until a stage implements it.
- **Area:** render / rivers / sea
- **What:** the river would push the sea's wave simulation at its mouth. **Faithful default:** off (render-only). The mouth blend (`kRiverBlend`, `kb`) is unchanged, as the owner likes it.
- **Owner screenshots (OS, 2026-11-07) — new evidence tier, owner screenshot + pixel measurement:** the owner played the original (Anno 1503 History Edition, Steam) and took reference screenshots of river mouths specifically to check this against the real game. Pixel-level review (nearest-neighbour zoom 6-10x on the river-to-sea junction, RGB sampled with a local script, coordinates tied back to the original screenshot) found a patch of measurably different water immediately sea-side of the mouth in 3 of the 4 mouths examined: `Screenshot 2026-11-07 102404.png` and `102407.png` (the same river, two framings) and the pond-to-sea neck in `101529.png` (owner's `Pictures\Screenshots`, not in git). Baselines: plain open sea R=26-54/G=88-99/B=138-139 (three independent samples across two screenshots, B always the dominant channel); ordinary shallow water over a submerged rock shoal with no river nearby (same screenshot as one mouth) R=43/G=95/B=135 (mild lightening only, still blue-dominant). Mouth-adjacent patches: R=80-113/G=110-151/B=76-158 — markedly brighter than both baselines, and in two of the three positive cases also hue-shifted (B no longer the dominant channel, unlike plain sea or the plain shoal); the patches also showed a visibly denser, more regular checkerboard dither than the plain sea's irregular speckle noise. The fourth mouth (`102410.png`, a narrow direct channel with no intervening open water between river and sea) gave no isolable separate patch — reported as a negative result, not forced to fit. No foam/white colouring and no visible terrain-height ledge were found at any of the four mouths; the effect reads as a patch of differently-coloured/patterned water, not whitewater.
- **Owner decision, 2026-11-07:** build this for Enhanced water: a physical disturbance of the sea water in the area in front of (sea-side of) the waterfall/mouth. Explicitly **no foam** (reconfirms OQ-074's 2026-10-18 decision). No numeric parameters were given; scope (extent, strength, how it ties to `RiverFlow`/discharge) is still open for the implementing stage.
- **HE build cross-check, 2026-11-07 — HE build (Steam app 2820110), not the project's primary AD 2.0.0.5 evidence base, kept separate per owner instruction:** owner-authorised, read-only comparison of the Steam "Anno 1503 - History Edition" install against `game/app`; full method and numbers in `rivers.md` §6.2. Summary: entries 2701-2709 and the one FLUESSE-bearing island already used in this document (`D_256x256_0045_5B`) agree exactly between the two builds on everything relevant to this question (geometry, masks, animation frame counts, and for that island a byte-identical file); the only difference found anywhere in the check was a global, water-unrelated player-colour table size and one AD-only template island absent from HE. Nothing in that build raises or resolves anything new for this entry.

## OQ-082: Tier 1: a dynamic shallow-water window over the same lattice (rivers.md D16)
- **Status:** open, owner decides (not built, later)
- **Area:** render / rivers / flow
- **What:** a runtime Saint-Venant solver would overwrite the lattice; the contract (3.3) does not change. **Faithful default:** not built.

## OQ-083: Strength of the river light and cycle times (new, stage S5; rivers.md 2.8, 15)
- **Owner look 2026-10-20:** the viewer defaults to `--river-gain 4` (library `light_gain` stays 1); the owner called the result "much better" together with the median-cell speed (OQ-065). Further tuning is open.
- **Status:** decided 2026-10-21 (owner: "looks good, leave as is"): the default strength and cycle times stay.
- **Area:** render / rivers / shading
- **What:** the layer table is calibrated to the legacy shimmer's light variance (standard deviation 0.018, brightness +-1.8 %) for a uniform flow at full wave detail, so that the average river brightness does not change. On real rivers the glints fade with the zoom group's wave detail (by design, the legacy shimmer has no such fade) and the shear fade removes layers near the banks, so the default is **quieter than the legacy shimmer at groups 1 and 2**: the standard deviation of the river light, flow over legacy, is 0.78-0.98 at group 0 (mean 0.89), 0.51-0.59 at group 1 (0.56) and 0.42-0.50 at group 2 (0.45) on the five QA islands (corpus test "the light of the flow shading against the legacy shimmer on real rivers"); the mean change of a river pixel over 250 ms is the same for legacy and flow in the owner's window (1.88 against 1.91 levels, 2.28 at gain 4). The motion is there (features move with the solved velocity: Q5 flat stems median angle error 4-9 degrees, speed ratio 0.90-1.07; all windows: the prediction beats standing still in 83 %, 63 % in the owner's canyon where the shear fade has taken most of the light) but at the default the flow is hardly visible as flow (below), and at groups 1 and 2 rivers are calmer than before. **Since S6 the viewer's GPU renderer draws the same light; that the viewer draws the flow does not mean the owner sees it: the headline goal "visibly flowing rivers" is not met at the defaults.** Review of S6, GPU frames of the owner's window (`D_256x256_0045_5B`, group 1): S6 changes at most 9-14 levels of 255 per river pixel and before/after at 1:1 are indistinguishable; the flow light has a standard deviation of 1.09 levels (p99 3.1, max 5.5); the non-advected in-place animation of the sea pattern changes 3.7 levels rms per 250 ms, 5.6 times the temporal change of the flow light (0.66); the median screen speed is 3.2 px/s and 86 % of the river pixels move under 6 px/s; a feature drifts u*T = 0.22 tile (about 9 px) per phase cycle against a noise feature of about 0.87 tile (36 px), so the two-phase crossfade reads as boiling in place rather than as drift; even at gain 4 the structure is faint. Block matching on GPU frames over 250 ms: 81 % of 21 windows within 45 degrees of the solved direction, median angle error 22 degrees, speed ratio 0.54, 52 % beating standing still (over 300 ms: ratio 0.25, 63 % within 45 degrees). At group 2 the light sd is 0.85-0.9 levels, which posterises to +-1 level. **Candidates for the owner, none changes the default (nothing is built except the gain):** default gain 3-4 (but see OQ-067: do not raise it before the pseudo outlets are decided); `Reference::MedianCell` or a lower speed floor so that narrows and wide reaches differ on screen (OQ-065); damping the static sea-sprite animation inside river pixels; longer layer periods or a faster flow-to-feature ratio (more drift per cycle); for group 2 a larger amplitude. Contact sheets and sequences: `C:\Users\altin\Pictures\anno-rivers\S6` (`frames\` gain 1 and 4; `decision\` gain 1 / 3 / 4 side by side). `RiverConfig::light_gain` (`--river-gain x`, `river_qa --shade-gain x`) multiplies the ripple layers (not the rapids layer): 1 (default, calibrated), 4 shows the structure clearly (sheets show both). Candidates, not implemented: calibrate the amplitude per zoom group on real river pixels, or let it compensate the detail fade; a lattice stride of 2 px at group 2, whose 0.2 x 0.4 tile texels are as wide as the banks of a river one tile wide (the slow layers then fade across the whole river). The cycle times 2400 / 1600 / 800 / 640 ms are the design's (they divide the hour). The design's stretch of the layers along the flow is not built (it aliased, rivers.md 15.7).
- **Why it may change the feel:** how visible the flow is against how much the river's look changes from the original/legacy, and how calm distant rivers are.
- **Faithful default implemented:** `light_gain` 1 (calibrated table, no compensation of the fades). **Rules option:** `RiverConfig::light_gain`, `layers`, `lattice_stride`.

## OQ-084: Flow lattices on the GPU path before the GPU port (new, review of S5)
- **Status:** resolved in S6 (2026-10-19): the GPU compositor reads the lattice, so the bake is no longer waste; `GpuFrame` uploads a chunk again when it was rebuilt with its flow (`Chunk::serial`, `rivers.md` 16.2).
- **Area:** render / rivers / viewer
- **What:** until S6 the viewer's GPU renderer did not read the flow lattice, but the flow builders ran and every river chunk baked a lattice (+0.4-1.1 % of the chunk time, 100-180 ms of low-priority CPU at start, 13-19 MB for 3-4 river islands); a chunk built before its island's flow was built twice. Both ends are closed. The option "skip the bake while the GPU compositor is active" is moot and not built.

## OQ-085: What an adapter gets that cannot afford even RiverQuality::Low (new, stage S6; rivers.md D11, 16)
- **Status:** open, owner decides
- **Area:** render / gpu / rivers
- **What:** the gate of the automatic tier (OQ-079) is 1.0 ms per million river pixels added to the legacy shimmer. On the Ryzen iGPU even Low adds 2.3 ms per Mpx (2.05 through DirectX 12), so the automatic choice there is Low, the floor, which is above the gate. The whole sea pass of that iGPU is 7.3 ms at 2494 x 1355 (legacy look, group 1, the owner's canyon; 3.4 Mpx, 281,000 of them river), so the iGPU misses a 2 ms frame with or without the flow shading; the flow adds 0.9 / 1.5 / 2.1 ms (Low / Medium / High) in that view at group 1 and 1.3 / 2.2 / 3.3 ms at group 0 (`bench_frame --river-pass`). River pixels are 2-8 % of the views measured. Options: Low on such an adapter (default, implemented: the owner gets the flow everywhere), or a fourth outcome, the legacy shimmer (`RiverFlowMode::Legacy`) when even Low is over the gate. Not built: a mode that falls back by itself.
- **Why it may change the feel:** the rivers' look on weak GPUs (flow against the old sliding shimmer).
- **Faithful default implemented:** Low on an adapter that cannot afford it (the flow stays on); the legacy look stays one key away (`R`).

## OQ-086: What Medium and Low mean (new, stage S6; rivers.md D11, 16)
- **Status:** open, owner decides
- **Area:** render / gpu / rivers
- **What:** rivers.md 4 said "Low drops the light taps, Medium drops H (the whitewater streaks)". The streaks only exist where the surface falls steeply (falls and rapids), so dropping them saves nothing on an ordinary reach. Built: **Medium** drops every layer that fades with the zoom group's wave detail (the glints and the whitewater streaks: 2 of the 4 default layers; at group 2 they have no amplitude anyway, so Medium equals High there); **Low** is Medium with one noise tap per phase instead of two (the light is the noise scaled by `kLowTapGain` 1.8 and the layer scale instead of the noise's slope: the same standard deviation, measured within 3 % (0.97 of Medium's) and asserted within 12 % by the test, but a softer look without the emboss relief). Measured cost per Mpx on the RTX 4090 / the iGPU (Vulkan): High 0.040 / 6.06 ms above the legacy look, Medium 0.026 / 4.03, Low 0.016 / 2.30.
- **Why it may change the feel:** what a weak GPU shows (no glints, no relief), not what a strong one shows (High is the reference look and bit-identical to the CPU path within 2/255).
- **Faithful default implemented:** as built. **Rules option:** `RiverQuality`, `RiverParams::quality`, `kLowTapGain`.

## OQ-087: The CPU path rounds down, the GPU rounds to nearest (new, stage S6; rivers.md 16.3)
- **Status:** open, owner decides
- **Area:** render / rivers / parity
- **What:** `rivers.md` Q2 asks for river pixels within 2/255 of the CPU path on 99.9 %. The flow shading itself meets it exactly: GPU minus legacy against CPU minus legacy is within 2/255 on 100 % of the pure river pixels of all five QA islands, zoom groups, three times each (largest difference 2), and the synthetic shader test agrees within 1. The **whole** pixel agrees on roughly 99.1-99.97 % (99.44-99.97 % in the windows of the corpus test, 99.146 % on the Steppe island at group 1 in the review's own windows; largest difference 3) because the CPU path truncates after every step of the sea (`sea::unpremultiply`/`over`, `lerp4`, `shade_apply`'s `sat_cast`) where the GPU keeps floats and rounds once: a level or two on every sea pixel, the legacy river look and open water included (legacy mode of the same views: 99.28 %). Changing the CPU path to round changes every enhanced digest, and the original water if `lerp4` or `over` are touched, so S6 does not.
- **Why it may change the feel:** nothing visible (1-3 levels of 255); it is a tolerance question and a digest re-record.
- **Faithful default implemented:** unchanged; tests assert the flow shading alone at 99.9 % / max 4 and the whole pixel at 99 % / max 4 (measured 99.4-99.97 %, max 3); the statistic leaves out the river pixels with an object over them (38 % of the owner's canyon at group 1: 107,988 of 281,215), where the GPU sinks objects standing in water and the CPU path does not: the flow shading alone is compared there too (97.6-100 % within 2/255, largest difference 11; asserted at 97 % / 12), the whole pixel is not. **Alternative:** round in the enhanced paths of `shade_sea_flow` only (enhanced digests re-recorded once, original water untouched).

## OQ-088: Which GPU the viewer renders on (new, stage S6; rivers.md D11)
- **Status:** open, owner decides
- **Area:** viewer / gpu
- **What:** the viewer asks for the high-performance adapter compatible with its window (the RTX 4090), which presents across to the monitor on the iGPU; the river tier is then High (OQ-079). `ANNO_GPU_ADAPTER` (a number of `bench_frame --list-adapters`, or a part of the name) selects another adapter for the headless tools and tests only, because presentation support of a chosen adapter to the window is not checked. This machine lists: 0 RTX 4090 (Vulkan), 1 AMD Radeon(TM) Graphics (Vulkan, integrated), 2 RTX 4090 (DirectX 12), 3 the iGPU (DirectX 12), 4 Microsoft Basic Render Driver (software), 5 RTX 4090 (OpenGL).
- **Correction 2026-10-21 (owner: the 500 Hz monitor is physically connected to the RTX 4090; checked with `EnumDisplayDevices`):** both monitors are driven by the RTX 4090: `\\.\DISPLAY2` 2560x1440 @ 500 Hz, primary, at (0, 0), and `\\.\DISPLAY1` 1920x1080 @ 144 Hz at (-1920, 0); the Radeon iGPU drives no monitor. The earlier note came from `Win32_VideoController`, whose `CurrentRefreshRate` and resolution put the 500 Hz mode on the AMD entry: a WMI quirk, not the topology. So the viewer on the RTX 4090 presents to its own monitor: there is no cross-GPU copy, and rendering on the iGPU would be the case that copies.
- **Why it may change the feel:** frame pacing on the 500 Hz display, power use.
- **Faithful default implemented:** the high-performance adapter, as before S6. **Alternative:** a viewer option to render on the integrated GPU that drives the monitor (and the tier gate then picks Low).

## OQ-089: Run the GPU parity tests in CI (new, review of S6)
- **Status:** closed (T13, 2026-10-22; second executor)
- **Area:** ci / render / tests
- **What:** the GPU parity tests of `gpu_test.cpp` already ran on Linux CI before T13 (main run 39758843314, linux-gcc ran 79 GPU cases; the other cpp jobs run them too, on adapters not named in the logs), but only on whatever adapter each runner happened to have. What T13 changes is the `linux-gcc` job: it is pinned to Mesa's software Vulkan driver (lavapipe) so the tests run on a deterministic software adapter instead of skipping or depending on the runner's hardware, and `ANNO_REQUIRE_GPU=1` is set so a missing adapter fails the job instead of skipping. The other cpp jobs keep their existing warning-on-skip behaviour.
- **Answer:** CI installs Mesa's software Vulkan driver (lavapipe) in the `linux-gcc` job only (`mesa-vulkan-drivers`, `libvulkan1`, `vulkan-tools` for a `vulkaninfo --summary` line in the log), sets `WGPU_BACKEND=vulkan` and `VK_ICD_FILENAMES` to the lvp ICD (`/usr/share/vulkan/icd.d/lvp_icd.json`) so wgpu-native picks lavapipe, and sets `ANNO_REQUIRE_GPU=1` for that job's test step so a missing adapter fails instead of skipping. The "GPU tests need an adapter" step now fails on `linux-gcc` and keeps warning on the other jobs. The `macos-clang` job already runs the tests on Metal; its flaky automatic-tier test was made deterministic: the automatic choice runs with no wall-clock budget (`river_measure_budget_ms = 0`, unlimited) so it cannot run out after the baseline, and the tier is asserted as `choose_river_quality(frame's own river_costs(), gate)` plus `costs.size() >= 1` baseline-first. A new `choose_river_quality` unit test pins the rule on hand-made cost tables (gate -1 → Low, huge gate → High, mixed, empty, cut after baseline, Medium expected). No tolerance was loosened; a lavapipe parity difference is reported as BLOCKED/QUESTION, not renderer-fixed. Test time added: test step 75 s → 135 s, GPU case sum 62 s → 117 s, lavapipe install about 21 s (run 39753758943). See `.github/workflows/ci.yml`, `src/render/tests/gpu_test.cpp`, and `docs/testing/gpu-tests.md`.
- **Why it may change the feel:** nothing visible; build time and CI complexity (one extra package install on `linux-gcc`; the GPU parity tests now run there deterministically).
- **Faithful default implemented:** as above; the soft-adapter running note is in `docs/testing/gpu-tests.md`.
- **Follow-up (2026-10-23, orchestrator, owner's go):** the `windows-msvc` job no longer runs the GPU cases (`ctest -LE gpu`; the executable carries the label `gpu`). On the hosted Windows runner wgpu-native picks Microsoft's WARP software rasterizer, so the cases did not skip but ran one at a time at about 50 s each, 43 of the job's 54 minutes. linux-gcc on lavapipe stays the deterministic GPU parity job; the MSVC build of the GPU code is still checked; the owner's 4090 runs the cases locally. Details in `docs/testing/gpu-tests.md` "Test time".

## OQ-090: Flow lattice textures per river chunk and the plane pool (new, review of S6)
- **Status:** open, owner decides
- **Area:** render / gpu / perf
- **What:** a river chunk now creates 8 textures instead of 5 on the window thread when its planes are not pooled, and the plane pool grew from 120 to 192 planes (`kPoolPlanes` 8 x 24, up to about 72 MB more of pooled 1 MB planes). A/B runs (baseline build against the working tree, 2560 x 1369, `--zoom 6`, 9 pairs): p50 0.3 to 0.4 ms every time, p95 and p99 equal, max outliers of 8-20 ms in both builds (one 16.7 ms `create` for 2 chunks at a group change, the baseline has the same class of stall at 17.3 ms, so it cannot be attributed to S6). Whether to trade pool memory and pre-created lattice textures for fewer stalls is a tuning call.
- **Why it may change the feel:** nothing visible; occasional frame-time outliers at zoom changes versus memory.
- **Faithful default implemented:** as built (documented, within the budget). **Options:** pre-create a few flow lattice planes at startup, or lower the cap; re-measure with 20 or more repetitions first.

## OQ-091: Rivers on a stand-in: legacy look, scaled flow, or cross-fade (new, T1b step 3)
- **Status:** decided 2026-10-21 (owner: "leave"): legacy look on stand-ins stays.
- **Area:** render / gpu / frame / rivers
- **What:** a stand-in chunk draws its river with the legacy shimmer and flips to flow shading when the real chunk lands. Measured (`docs/perf/README.md`, T1b step 3) as small at the default river gain: the river pixels move by 2.5-8.6 summed over channels for 2-37 frames. Options: leave (default), sample the source chunk's flow lattice scaled (GPU one-line change in `sea_fs`, but the CPU reference `stand_in_chunk` then needs a scaled lattice too), or cross-fade the swap (needs a per-chunk arrival time).
- **Faithful default:** legacy look on stand-ins.

## OQ-092: What blocky stand-ins should look like (new, T1b step 3)
- **Status:** closed 2026-10-21 (owner: "seems resolved now, haven't seen any anymore in my last test", with the T1e dissolve and the continuous zoom of T3). Reopen if T11 changes the picture.
- **Area:** render / gpu
- **What:** stand-ins enlarge the nearest built group by nearest neighbour, so for 25-70 ms after a zoom into an unbuilt group (first visit, 2560x1440) they are blocky next to sharp built chunks. Options: keep (default), bilinear sampling of the source, or cross-fade into the built chunk (T2/T3 smoothing steps). Open sea instead of a stand-in is `ANNO_VIEW_STAND_INS=off`.
- **Faithful default:** nearest neighbour.

## OQ-093: Pre-created chunk planes: how many, and from what (new, T1b finalize)
- **Status:** decided 2026-10-21 (owner agrees): derive the pre-created planes from the view (visible chunks of the largest shown group times planes per chunk), bounded by a VRAM budget in `GpuLimits`; built in T3 stage 3 as its own commit.
- **Area:** render / gpu / perf
- **What:** `GpuLimits::prewarm_chunks` is 24 in `GpuLimits::interactive()` (about 96 MB of 512 x 512 textures kept ready by a background thread, tuned on a 2560 x 1369 view at one group). A larger view, a 4K window or a zoom range wider than three groups needs more; the shortfall falls back to texture creation on the window thread (1-13 ms each), as before. Nothing derives the number from the window size yet. Options: derive it from the view (visible chunks of the largest group x planes per chunk, bounded by a VRAM budget), or leave the fixed default and expose it in the viewer config.
- **Faithful default:** 24, a `GpuLimits` field, 0 outside the interactive limits.

## OQ-094: Frame hitches that are in the display path, not in the frame (new, T1b finalize)
- **Status:** open, needs the owner's machine
- **Area:** app / render / perf
- **What:** the owner's 26-39 ms busy frames did not reproduce in the development runs of this branch, and every step of `GpuFrame::render` is now named, so the window thread's own work is covered. What `bench_frame` cannot see is the surface acquire, SDL's present and the display itself (it has no window). The memory notes say the 500 Hz monitor is attached to the AMD iGPU while rendering runs on the RTX 4090, so every presented frame is copied across GPUs by the driver, a path that can stall for tens of milliseconds without any work in our code. The `frame hitch:` line separates it: "waiting for the display" (the acquire) against "busy" and the steps. If a hitch shows as a long wait for the display and a small busy time, the cause is outside the frame. Isolation for the owner: run the viewer once with the monitor on the 4090 (or the iGPU output unused) and once as now, and compare the hitch lines.
- **Two corrections (T1c).** (1) "busy" includes the `present` step (`vkQueuePresentKHR` / `wgpuSurfacePresent`). On NVIDIA Vulkan with the window composited on the iGPU, the copy and vsync wait can land inside that call instead of in the surface acquire, so a display stall can show as a large `present` step inside busy. A large `present` with small other steps is the display path, not our work. (2) The hitch line's own console write (and the periodic report's) happens on the window thread after the frame it describes, so its cost lands in the end-to-start gap of the next frame, not in any step. Since T1c nothing is printed per frame for received chunks (before, `zoom group N: k chunk(s) received` was written once per frame after present, outside every measured step, and is the reviewer's best explanation of the 26-39 ms frames: a synchronous console write on a loaded machine); the count is in the periodic report.
- **Correction 2026-10-21 (owner: the 500 Hz monitor is physically connected to the RTX 4090; checked with `EnumDisplayDevices`):** both monitors are driven by the RTX 4090: `\\.\DISPLAY2` 2560x1440 @ 500 Hz, primary, at (0, 0), and `\\.\DISPLAY1` 1920x1080 @ 144 Hz at (-1920, 0); the Radeon iGPU drives no monitor. The earlier note came from `Win32_VideoController`, whose `CurrentRefreshRate` and resolution put the 500 Hz mode on the AMD entry: a WMI quirk, not the topology. The cross-GPU copy this question supposed does not exist on this machine, so its isolation run is moot. Hitches with a long display wait and a small busy time are then the 4090's own present and vsync path (or the DWM with two monitors at 500 and 144 Hz): the next check is the viewer fullscreen or on the 500 Hz monitor alone, against the hitch lines as now.
- **Faithful default:** nothing changes in the code.

## OQ-095: Continuous zoom: default mode, speed and the reset key (new, owner proposal 2026-10-20)
- **Status:** items 1-3 decided 2026-10-21 (owner: "I agree with your recommendation"): continuous is the default, 1.1 per notch, 120 ms, `Home` / `0` back to group 1; stepped stays as `--zoom-mode stepped`. Item 5 decided 2026-10-21 (owner, on the T3 stage 3 fix 1 build, after comparing area, bilinear and the old nearest look: "bilinear works very well"): **bilinear** magnifies wherever the picture is enlarged (above group 0's tile width, or a finer level bridged while it loads); below scale 1 the picture is composed on the finer level and reduced by box (fix 1), so nearest is gone from the default path; `ANNO_VIEW_RESAMPLE` keeps the A/B. Item 4 open (minimum zoom; as built: the whole scene fits the window, `--min-zoom` overrides).
- **Area:** app / render (look and feel; no sim state)
- **What:** the owner proposed replacing the three instant zoom steps by a continuous zoom "with a lower, smoother zooming haptic and speed, with a key to return to default zoom level". The original game has three fixed zoom levels (`kTile` 84/42/20, keys and wheel step between them). Task T3 in `docs/orchestration/TASKS.md` implements a continuous scale drawn from the nearest built group, eased wheel zoom, a zoom-out range beyond group 2, and keeps a stepped mode.
- **Owner decides:** (1) default mode of the viewer: continuous or stepped (the original); (2) wheel factor per notch (T3 default 1.1) and easing time (default 120 ms); (3) the reset key (`Home` or `0`) and what "default zoom" is (group 1 scale proposed); (4) minimum zoom-out (whole scene fits the window proposed); (5) bilinear or nearest for scales above 1 (PNG pairs from T3). The owner picks after the first T3 build.
- **Owner look 2026-10-21 (T3 stages 1-2 build, canyon island, 4090):** "zoom feels very smooth. no artifacts at all now while zooming and moving." As built: wheel notch 1.1, 95 % of the way in 120 ms, `Home` / `0` back to group 1's width, groups switch at the geometric middle with 5 % hysteresis, nearest above scale 1 and box below, range half a group beyond groups 0 and 2 (more zoom-out is stage 3).
- **Orchestrator recommendation:** make `continuous` the viewer default with the values as built (1.1 / 120 ms / `Home` and `0` / group 1 as the default zoom), keep `--zoom-mode stepped` as the faithful option, decide item 5 (nearest vs bilinear above 1) on the PNG pairs stage 3 produces, and item 4 (minimum zoom) with stage 3's design note.
- **Faithful default:** the stepped mode reproduces the original's three levels; the faithful core (sim) is untouched either way.

## OQ-097: Recentred wave-simulation strips are uploaded in one step on the window thread (new, T3 follow-up)
- **Status:** open, a small change with a state question; the executor's measure is in docs/perf/README.md (2026-10-21, T3 follow-up)
- **Area:** render (enhanced water, GPU) / perf
- **What:** when the wave window moves (a pan, a zoom step inside a group), the cells that came into view are written by `FluidGpu::apply_job` in one call for all pieces: 1.3-1.9 ms on the window thread on the RTX 4090 at 2560 x 1369 (the owner's log: `fluid` 1.6-1.9 ms every few frames, 3.9 ms once). The whole-grid upload, the first window of a group, is already spread over frames (`upload_budget_ms`). Spreading the recentred strips the same way is a change of what the simulation sees: until every strip is written, the window's grid mixes cells of the old and the new window coordinates for a few frames at its edge.
- **Options:** (1) keep the single step and accept 1.3-1.9 ms in those frames (today); (2) spread the strips over frames and hold the window's origin at the old one until the last strip is in, so the sim is coherent throughout (the moving window then lags by the upload time); (3) write the strips from the job thread into a staging texture and copy on the window thread (a copy is cheap, the write is not). Option 3 has the least visible effect; it needs a staging buffer per strip size.
- **Owner decides:** nothing visible changes with (2) or (3) except the timing of the wave's first appearance at a new edge (about one frame). If it is wanted, the executor implements it as T14 item (iGPU compositor cost) or a separate small task.
- **Faithful default:** no sim change: the simulation is the enhanced water's, not the original's.

## OQ-098: A resize reconfigures the surface on the window thread (new, T3 follow-up)
- **Status:** open, measured; the fix is not small
- **Area:** app / render (resize)
- **What:** on a resize the viewer calls `wgpuSurfaceConfigure`, which rebuilds the swapchain in the driver: 9.5 ms on the RTX 4090 at 2560 x 1369 (`surface configure` in the frame log, the owner's resize frame of 8.35-11 ms). The composited targets are not part of that step (the `under` step of the resize frame is small, the grid's targets are made in `render`, and the offscreen targets have room for the larger window: `fits`). The planes for the larger window are pre-created (OQ-093), so the resize frame is no longer a plane upload.
- **Options:** (1) keep it: one frame of 10 ms per resize; (2) debounce the reconfigure while the window size changes (SDL resize events arrive in bursts): frames keep the old swapchain, drawn into a scaled picture, until the size is stable (about 100 ms); (3) configure from a background thread, if the driver allows it (wgpu-native does not promise it for a surface in use).
- **Owner decides:** (2) changes what the window shows during a live resize for about 100 ms (a scaled picture, not a blank); the owner's choice.
- **Faithful default:** no sim or look change.

## OQ-099: Offscreen targets at 4K in the zoomed-out view, and their return (new, T3 follow-up)
- **Status:** open, the owner decides on the memory budget
- **Area:** render (GPU memory; the iGPU shares system memory)
- **What:** the compositor's offscreen targets are made for the largest composed grid they have seen (2.77 x the window per axis, see iso.md "Derived levels in use"): measured 285 MB at 2560 x 1440 (`offscreen_bytes()`), computed about 640 MB at 3840 x 2160, when zoomed all the way out. **Measured 2026-10-21 (T3 follow-up):** re-growing those targets (the first zoom-out frame after a shrink, 2560 x 1440) costs **0.02 ms on the RTX 4090 and about 14 ms on the Radeon iGPU** (the iGPU allocates ~280 MB of shared-memory textures). 14 ms is over the 2 ms a frame can spare, so **`offscreen_shrink_ms` now defaults to 0 (never shrink):** the targets are kept at their largest. The `scene` grid is also never freed outright; if shrinking is enabled it floors at the window size (+25 %).
- **Options:** (1) keep the targets at their largest (today's default, 0): up to 285 MB at 2560 x 1440 held on the iGPU's shared memory; (2) a memory budget in `GpuLimits` (as OQ-096 does for the sprite atlas): above it the targets are made for the view and the grid is drawn at the level above; (3) enable `offscreen_shrink_ms` on the discrete adapter only (0.02 ms there), off on the iGPU; (4) cut the 2.77 x to the grid's real size (the +25 % of `ensure_under` is for a zoom that keeps widening).
- **Owner decides:** the budget (a number for 256 MB on an integrated adapter and 1 GiB on a discrete one, as the prewarm budget already uses) and whether the grid may be drawn one level up when the budget is full; or enabling the shrink per adapter class.
- **Faithful default:** no look change while the budget holds.

## OQ-096: GPU-built chunks: the sprite atlas budget (new, T11 stage 0, C3)
- **Status:** **decided by the owner 2026-11-17** (together with OQ-096b). Question asked: "Raise it
  to 384 MiB, one mipmap level on both cards (my recommendation), against keeping 256 MiB with no
  mips on the iGPU, or deciding later on a build." Owner's answer, verbatim: **"your
  recommendation."** `GpuLimits::atlas_budget_mb` is **384 MiB on the integrated adapter** (was the
  256 MiB proposed default), **512 MiB on the discrete adapter** (unchanged).
- **Area:** render (GPU memory)
- **What:** T11 keeps sprite frames resident on the GPU per scene (`docs/render/gpu-chunks.md` section 4). WebGPU reports no memory size, so the budget is a config value. Measured: every original scenario's frames for all three groups fit in 197 MiB (330 MiB estimated with enhanced water's smoothed copies); one chunk needs at most 7.8 MiB.
- **Decided default:** `GpuLimits::atlas_budget_mb` 512 on a discrete adapter, **384** on an integrated one, clamped to the device's texture array and buffer limits; above the budget the least recently used atlas layer is emptied, and a chunk whose frames cannot fit at all is built on the CPU and counted.
- **Faithful default:** no look-and-feel stake; the original keeps all sprites in system memory.

## OQ-096b: The direct renderer's resident atlas: a mip level, and the iGPU budget's adjacent-group pair (RENDER-DIRECT-1a, 2026-11-17; DECIDED)
- **Status:** **decided by the owner 2026-11-17**, together with OQ-096 (same question, same
  answer, quoted there): one mip level on **both** the RTX 4090 and the integrated adapter, with
  2 px padding; the integrated budget raised to 384 MiB (OQ-096) rather than kept at 256 MiB with
  no mips.
- **Area:** render (GPU memory), direct-rendering path (ADR 0007)
- **What:** ADR 0007 keeps all three zoom groups' static+water atlases resident at once and draws the finer groups minified with mips (decisions 2, 3). Measured (`docs/render/atlas.md` §3-4, `bench_frame --atlas-report`, 519 scenes): at 2 px padding only one mip level is valid (a level *n* needs 2ⁿ px of padding or atlas neighbours bleed in; a full chain needs far more padding than any candidate measured), costing +25% over the base. The RTX 4090 (512 MiB) holds all three groups with one level at every candidate measured (worst: 360 MiB). At the original 256 MiB proposed default the iGPU did **not** hold the adjacent pair a zoom crosses for the worst scene found, `Scenes/0010SingleEndlos/02_1024_easy_128.sze` groups 0+1: 272 MiB at the cheapest candidate (2048 px page, 2 px padding, no mips), 16 MiB over; with one mip level, 340 MiB — **fits the 384 MiB decided default**, with 44 MiB headroom. All three groups together, one level: 360 MiB at worst, fitting the 4090's 512 MiB with 152 MiB headroom.
- **Decided:** one mip level for the static+water atlas, on both adapters; the integrated budget raised to 384 MiB (OQ-096) rather than kept at 256 MiB with no mips, or decided later on a real build.
- **Faithful default:** no look-and-feel stake for the budget; the mip level affects only the enhanced, non-original direct-rendering path's own zoom quality.

## OQ-100: Up to 8 players: how the world grows above 4 players (new, owner decision 2026-10-22, PLAN §0.6 / M4.1)
- **Status:** **decided by the owner 2026-10-22** (all items: 1 as answered, 2-6 as recommended, 7 with a stricter floor of 99 %). Implementation: PLAN M4.1, spec `docs/sim/world-scaling.md`. The 99% floor is the later generator's rule. It is not the acceptance rule for the fixed-map ship starts (`fixed-map.md` §11, 2026-10-31).
- **Area:** sim (world setup), net (handshake), UI (game setup)
- **Evidence:**
  - The original has no world generator: an endless world is a scenario with a fixed size and fixed island links, and only the templates, raw materials, ores and treasures are drawn at start (`docs/re/annoscene.md` §3, §5).
  - Its nine endless worlds (`Scenes/0010SingleEndlos`) are 1024 × 1024 tiles (seven of them) or 800 × 800 (two), with 16–28 links covering 19–46 % of the area. They hold one human and 2–4 computer players, plus Venetians, pirates and the neutral player 31.
  - The multiplayer scenario folders are empty in this build (multiplayer never shipped, ISS-030, ISS-031; 2–8 players were planned, ISS-034).
  - `Single_24.sze` has eight parties (one human, seven computer players) on a 512 × 512 map.
  - Read on 2026-10-22 with `tools/sze.py` (header `HEAD` world size, `INSELLNK` links, `SPIELER/HEAD` player types).
- **Questions, each with the recommendation:**
  1. **Who counts as a player:** **DECIDED by the owner 2026-10-22: every competing party, human or computer** (not Venetians, pirates, natives or the neutral player). Note: the original's endless worlds already hold up to 5 competing parties (1 human + 4 computer) at 1024 tiles without growing; the owner's baseline of 4 is stricter, which is fine (more room per player).
  2. **World area (DECIDED as recommended):** grows in proportion to the player count above 4: area(n) = area(template) × n / 4, so the edge grows by √(n / 4). For the 1024 template that is about 1145, 1254, 1355 and 1448 tiles for 5-8 players, and 800 → 894 … 1131. *Recommended*, because it keeps the land per player of the 4-player world.
  3. **Island links (DECIDED as recommended):** added in proportion too (links(n) = links(template) × n / 4, rounded up), keeping the template's climate bands and its size mix (64, 80, 128 and 256 tiles). The original endless worlds lay the climates out north to south: the median island centre lies at 0.08 of the world height for polar, 0.21 tundra, 0.35 nord, 0.49 steppe, 0.52 prairie and 0.77 jungle. There is no desert link in them. Measured over their 229 links on 2026-10-22. *Recommended.* Alternative: keep the island count and only enlarge the gaps (not fair: same land, more players).
  4. **Layout (DECIDED: extend the template):** extend the template (keep the original links where they are, add bands of new links and new start regions around them) or generate a whole new layout. *Recommended: extend*, so a 5-player world still looks like the original world it came from, and the faithful 4-player world is literally its core.
  5. **Raw materials, ores, treasures (DECIDED as recommended)** (`ROHSTOFF`, `ERZE`, `SCHATZ`): scale with the number of links (the original distributes them per link). *Recommended.*
  6. **Natives, pirates, Venetians (DECIDED as recommended):** natives scale with islands (they live on islands); one pirate and one Venetian party stay as in the template. *Recommended*; the owner may want more pirates in a big world.
  7. **Fairness tolerance: DECIDED by the owner 2026-10-22: every player gets at least 99 % of the 4-player share** of land, resources and room. This applies to each measure separately: land by climate and size class, reachable raw materials and ores, and distance to the nearest rival and to free islands. My recommendation was 90 %.
     - The 4-player share is the template world's total divided by 4.
     - For whole-number measures (kinds of raw material or ore within reach), 99 % means not one fewer than the baseline.
     - The generator therefore needs a deterministic, bounded search: seeded retries with a stated limit. If no layout meets the floor, world setup fails with a message naming the measure that fell short; it never quietly hands out an unfair world.
     - The spec measures how far the original worlds themselves are from even (they are not symmetric), so the baseline is defined on the template, not on one player's corner of it.
- **Faithful default:** up to 4 players nothing changes. The scaling is a rule (PLAN §0.2) whose parameters are configuration; authored missions keep their own setup.

## OQ-101: What turns chapels into churches and schools into universities (new, tutorial series 2026-10-22)
- **Status:** open, RE
- **Area:** sim (buildings, needs)
- **Evidence:**
  - `Anlagen.dat` (P) has two chapel types and two school types, next to the big church 1325 and university 1379:
    - chapel 1320 (`WARE KAPELLE`, `INFRA_STUFE_1C`) and 1321 (same footprint and cost, `WARE KIRCHE`, `2F`);
    - school 1346 (`SCHULE`, `2B`) and 1347 (`HOCHSCHULE`, `3C`).
  - The community series (`docs/research/tutorial-videos.md` §3.2):
    - the chapels became churches the moment a church was built (V7 06:16);
    - the school took the university's look and function the moment the university was built, although the city had passed `3C` long before (V13 03:10);
    - later, a newly placed chapel served aristocrats as a church (V14 12:46).
- **Questions:**
  1. Is the swap 1320 → 1321 / 1346 → 1347 triggered by the stage, by the first 1325 / 1379 built, or by both?
  2. Does it apply to every chapel or school of the city, the island or the player?
  3. Does the chapel slot build 1321 directly once the trigger has happened?
  4. Where in `AnnoWelt` is it done? (A pass like the house upgrade, `population.md` §5?)
- **Faithful default:** whatever the original does; needed before public buildings enter the sim.
- **Update 2026-10-22 (community FAQ):** forum posters report that one university or church on the **island** upgrades every school or chapel there, whatever their coverage, and that demolishing it loses the upgrade; the cathedral counts as a church (`docs/research/community-faq.md` §4). That answers questions 1–2 as community evidence: the trigger is the big building, with island scope. Still to confirm in the code or by running the original.
- **Update 2026-10-22 (manual and in-game help):** both shipped documents say **service area**, not island: chapels in a church's service area become stone chapels that count as churches [H/Kapelle, H/Kirche], and schools in a university's service area can research everything [H/Forschung, M p. 50]. That contradicts the FAQ's island scope. T15 test: one chapel inside and one outside a new church's area. RE: the place-side-effect hooks (O-4) and the upgrade rewrite (O-28) (`manual-and-help.md` §2, §5).

## OQ-102: How houses get market-stand goods and infrastructure (new, tutorial series 2026-10-22)
- **Status:** Q1 and Q2 **answered** (T32.4, `population.md` §14); Q3 narrowed (public buildings share the walker; `+0xa4` for infra ids unread).
- **Area:** sim (supply)
- **Evidence:**
  - Market stands (PRODTYPE group 5, e.g. 1310 food and salt, 1314 cloth and leather) have action radius 4 (P).
  - The series:
    - residents walk to a stand and buy there (V2 01:45);
    - a stand with exits on all sides serves residents from all sides (V2 01:36);
    - the innkeeper walks to the market hall to fetch alcohol, so a tavern should stand next to one (V2 05:41, V11 05:15);
    - new districts need their own stands (V9 07:42);
    - a citizen house outside the church's drawn circle still had its church need met (V10 03:52).
- **Questions:**
  1. Is the house's walker task `0x35` the resident going to a stand? Is coverage the walker's reach, a footprint overlap or the drawn circle?
  2. Do stands and the tavern hold their own stock, refilled by their own walker from the city store, or do they draw on the city store directly?
  3. How do infrastructure needs (`0x4c`–`0x5a`) reach the house stock?
- **Faithful default:** the original's rule, once traced.
- **Update 2026-10-22 (community FAQ):** the house's reach counts, not the stall's radius. Stalls sell from the island store. The tavern keeper physically fetches alcohol within the tavern's radius. Reach at the edge is irregular, which suggests walker reach (`community-faq.md` §4).
- **Update 2026-10-25 (T32.4):** Q1 **yes** — house slot `+0x118` spawns job `0x35`; coverage is the house type's `HEAD[0x11]` centre-square plus a walk search on the figure's layer (P: 0), not the stall's drawn circle. Q2 — stands draw the city store directly (stall `+0xa4` = city stock, `+0xac` `take = 1`; stall `+0xc0` is the stub). Q3 — public buildings are in the same candidate mask `0x21`; how PublicService `+0xa4` treats ids `0x4c`–`0x5a` is the remainder.

## OQ-103: Which walkers need roads (new, tutorial series 2026-10-22)
- **Status:** **decided 2026-10-24 (owner): the rule comes from the original's code, analysed thoroughly to be 100 % sure (T30); the working rule of 2026-10-22 below is the hypothesis T30 checks clause by clause.** Was: open, RE **T30b.8: the layer tables now answer the questions statically (below); the running original confirms them in T30b.6.**
- **Update 2026-10-25 (T30b.8, `state.md` §5.9 clause 2):** statically, from the layer blocks: (i) the carrier (layer 0) enters open ground (code 2, cost 20) as well as roads (0) and building cells (4), so a sheep farm inside a weaver's radius needs no road; (ii) the market cart (layer 3) enters roads and building cells but **not** open ground (code 2: admission 0), so a producer must be joined to the market by roads (or building cells) — the forester "needs a road" for the cart that collects its goods; (iii) the goals are the type's **entrance points** (sub-cells, `0x10072be0` → `0x1000329d`), not any footprint edge, and a footprint tile is entered through its own mask geometry, so which edge a road must touch follows from the building's WALKMASK and entrance — the owner's rule of 2026-10-22 is consistent with this, the exact edge cases are T33's tests. Still to be seen in the running original (T30b.6 / T30b.7): the three clauses with a placed weaver, forester and road.
- **Area:** sim (transport, pathing)
- **Evidence:**
  - The market cart (job `0x34`) searches the road net (`production.md` §5.2, D).
  - The series:
    - sheep farms need no road inside a weaving hut's radius, because the weaver's carrier fetches the wool (V1 03:34);
    - the stonemason's worker walks up to the quarry without a road (V3 01:58);
    - the forester needs a road, "or nothing is collected" (V1 00:58);
    - aristocrat houses can do without roads (V14 31:05).
- **Questions:**
  1. Do the workshop carrier (job `0x33`) and the farm worker walk over open terrain within the building's radius?
  2. Which buildings need a road to the market hall (producers whose goods go to the city store)? Do houses need one at all?
  3. Are paved roads faster? (V14 34:46 calls them cosmetic; `wegspeed.dat` is not read, `production.md` §5.4.)
- **Faithful default:** the original's rule, once traced.
- **Update 2026-10-22 (owner, working rule):**
  - houses need roads connected to markets;
  - services must reach a house by road (the fire brigade, for example);
  - a road connects only at a building's **specific entrance tile**, not at any edge tile.

  The manual and the community FAQ agree on the entrance rule. FAQ posters from 2002–2004 claim that houses and the fire brigade need no roads; that **contradicts the owner** and may describe an older patch. The owner's rule is the working rule. T15 decides the mechanism with per-house reads, the same houses with and without a road to a market (PR #16 review). See `community-faq.md` §3.
- **Update 2026-10-23 (T24, what the code does):** the walk layer of a figure type is `LOGIC[0x10]` (D, `docs/re/transport.md` §3); the tables the layer selects are not read (OQ-160). The stand-in:
  - layer 3 walks on road tiles only (HEAD flag `0x4000`, P: 35 of the 921 types); P: the only figure type with layer 3 is the market cart 220;
  - every other layer walks on any tile that holds no building (roads included), among them the workshop carrier 203 and the native cart 390 (layer 0).

  So a producer feeds the market only when one of its footprint tiles touches the market's road net inside the market's area, and a workshop's carrier reaches its sources over open land. The goal is a footprint tile, not the entrance tile the owner's rule names (the entrance points are read, `BuildingType::entrances`, and used only for the spawn position; OQ-161). Houses, services and other walkers are not touched by T24. If the owner's rule differs (carriers on roads too, or the entrance tile as the only goal), the owner picks the default; the rule becomes a `Rules` option.
- **Update 2026-10-22 (in-game help):** entrances MUST face a street, or market wagons cannot pick up goods. A street connection "shortens the way" of inhabitants and workers, so they can also walk without one [H/Strassenanschluss]. Cobblestone is described as "considerably faster" for inhabitants and wagons [H/Pflasterstrasse]; that is the design intent against question 3. `wegspeed.dat` is a slope walk mask, not a speed table. Decide by timing a wagon round trip (`manual-and-help.md` §2, §4).

- **Owner's rule, extended (2026-10-25):** "the market stand acts like the market building: what the market building is for any production building (farm, mine, …), the market stand is for the settlement buildings, i.e. houses. For both, two requirements: (1) a road connection between the market stand / market building and the house / production building; (2) the building lies within the range of **any** of those market buildings, not necessarily the one it is connected to by road." **Against the decoded code (orchestrator, D for producers):** (1) holds — the cart's layer 3 admits roads and building cells, never open ground (`transport.md` §3.4.13, `state.md` §5.9 clause 2); (2) holds for the market whose cart searches (its candidates lie in its own footprint grown by its action radius, and the search closes every cell outside that area, §5.9 clause 5) — the clause "not necessarily the one it is connected to by road" is the case to test: a producer inside market A's range whose only road leads to market B outside B's range is served only if a road path from A to it stays inside A's area.
- **Update 2026-10-25 (T32.4, houses, `population.md` §14):** (a) **disagrees** — the resident walker is layer 0 (P: every figure id on house types 501–584; D: the searcher takes `LOGIC[0x10]`), so open ground is admitted and a road is not required. (b) **disagrees in whose radius** — the area is the **house** type's `HEAD[0x11]` centre-square, not the stand's radius (P: houses 24 / 16 / 20, stands 4). The stand is chosen by the highest house `+0xd4` score among reachable mask-`0x21` buildings in that rectangle, not "the connected one" vs "any whose radius covers the house". T30b.7 Wine case (a): a house inside stand A's drawn radius, road only to B whose radius does not cover it — both A and B are candidates if they lie in the house rectangle; layer 0 can reach either over ground; the highest `+0xd4` wins. Case (b) for producers is unchanged.

- **Checked in the running original (orchestrator, 2026-10-25 bf, Wine runner, P by running; script `E:\anno1503-move\wine_stand_check.py`, numbers in `E:\anno1503-move\stand_check.json`, nothing of the original in git):** a fresh Citizen game, the scripted opening (14 buildings), then a pioneer house (type 501, tile 641,465, 4×4; verified by its 16 tiles in the island records) and a food and salt stand (1310, tile 642,470) beside it; **no road tile within 2 tiles of the house** (the island records around it: open ground, trees, the stand, farm buildings). Over about 16 game minutes at 400 %: residents 5.5 → 8 (the pioneer maximum), the house's food stock rising in steps between its decays (2 168 → 2 101 → 2 521 → 2 432 → 2 886 → 2 795 → 2 870), the city's food store falling 12 800 → 12 514 (only the market stand takes food from it, OQ-186). **So a house is supplied by a market stand without any road** — the static reading of T32.4 holds (house radius, layer 0, open ground walkable). **Owner's clarification (2026-10-25):** houses still need roads, for other reasons: the fire brigade, healthcare and the other public services reach a house by road. That clause is not yet decoded (the service buildings' walkers and their layer; next: the jobs the public-service classes spawn and their figure types' `LOGIC[0x10]`).

## OQ-104: Player controls missing from the command list (new, tutorial series 2026-10-22)
- **Status:** open, spec (S8 command set and later)
- **Area:** sim (commands), net, UI
- **Evidence (series):**
  - lock building materials per city in the market hall's "?" panel, which stops all upgrades (V3 03:28, V10 06:33, V12 02:34);
  - stop and start a building (V10 09:13);
  - the "plant" button, which fills a farm's or forester's radius with fields or trees (V1 01:10), and also turns the small farm to alcohol (V2 02:52);
  - Kontor buy orders (good, amount, price limit) and sell orders (stock level to keep, minimum price) (V2 03:24, V6 01:30, V10 02:22);
  - automatic trade routes with load and unload per Kontor (V5 04:04);
  - trade treaty and alliance in the diplomacy page (V4 02:43, V14 27:39);
  - unloading a scout and sending it over the mountains to find deposits (V5 08:14);
  - choosing an aristocrat house's look by cycling the build preview (V14 22:39).
- **Questions:**
  1. Where does the original keep the material lock (savegame `STADT2` `BAUMAT`, `production.md` §5.3?), and how does the upgrade check read it?
  2. Which of these controls are commands in the original's turn stream (`tick-loop.md`, command numbers `0x64`–`0x97`)?
  3. How is a placed house's look chosen: by the client's preview, or by the simulation's PRNG when the command executes? In lockstep the preview must never decide it silently; the choice must travel in the command.
- **Faithful default:** every control the original has, as a command. The look is carried in the build command or drawn by the sim.
- **Update 2026-10-22 (community FAQ):** the material lock is per island. A house's look is cycled by clicking the build tool on unbuildable ground, so the client chooses it and the build command must carry it. The add-on's V key plants the active farm's fields (`community-faq.md` §4).

## OQ-105: Plague and the medicus (new, tutorial series 2026-10-22)
- **Status:** open, RE
- **Area:** sim (events)
- **Evidence:**
  - From our RE (`fire-and-ships.md` §2.4, D):
    - the outbreak chance grows with inhabitants above 500;
    - plague spreads within 2 tiles and cures itself with 25 % chance per 9-step cycle;
    - the house state SEUCHE is bit `0x10`.
  - House flag bits 4/5 force a bad mood; where they are set is open (`population.md` §4.1, "Open").
  - The series:
    - the first plague came after the 1,500-inhabitant message (V13 07:02);
    - the medicus' apothecary walks to the house and cures it (V13 07:17);
    - houses out of the medicus' reach fell (V14 20:50);
    - some downgraded houses "stay afloat as long as no plague comes" (V14 33:29).
- **Questions:**
  1. Is the plague bit the same as house flag bit 4 (forced mood −1)?
  2. How does the medicus (1337, radius 24, uses herbs) choose its targets, and how fast does it act?
  3. Does the "255 = never" table entry apply to plague as it does to fire? If so, the first outbreak needs ≥ 1,524 inhabitants.
- **Faithful default:** the original's rule once traced, behind the "disasters off" rule like fire.
- **Update 2026-10-22 (community FAQ):** the medicus cures only houses in its area and some residents die first; "fast healing" shortens that; bathhouses reportedly lower the plague chance (unchecked) (`community-faq.md` §4).
- **Update 2026-10-22 (in-game help):** fire causes are a volcano, a chance event, war, and "large, crowded settlements of wooden buildings"; dense pioneer and settler cities raise the fire danger. The doctor needs herbs; "faster healing" means more house calls at once. Bandits climb the walls and rob inhabitants, and a court reduces them. Riots come from a lasting lack of a good or long unhappiness. Earthquakes mostly damage houses (`manual-and-help.md` §2, §3).

## OQ-106: Wildlife and pastures (new, tutorial series 2026-10-22)
- **Status:** open, RE
- **Area:** sim (figures, production yield)
- **Evidence:**
  - The series:
    - game for the hunter appears only where there is forest (V1 02:05);
    - deer eat the sheep's grass, so pastures without forest yield more (V10 01:08).
  - The hunter (805, input `FLEISCHTIER`) and the sheep farm (807, input `GRAS`) are in `production.md` §2.1 and §4.2. How wild animals spawn and graze is not traced.
- **Questions:**
  1. Where and how often do wild animals spawn, and does it depend on forest tiles?
  2. Do wild animals use up `GRAS` objects, competing with the sheep?
  3. Which figures carry `PELZTIER` for the fur trapper? (The series names arctic foxes, hares and bears, V14 10:03.)
- **Faithful default:** the original's rule, once traced.
- **Update 2026-10-22 (community FAQ):** game comes from forests and grazes anywhere there is grass. The fur trapper takes white-furred animals, and leopards and tigers in the jungle at half yield (`community-faq.md` §4).

## OQ-107: Research and knowledge (new, tutorial series 2026-10-22)
- **Status:** open, RE (related to O-30 in `docs/sim/state.md`)
- **Area:** sim (research)
- **Evidence:**
  - Files and RE (P, D):
    - the player research table in `docs/sim/state.md`: 65 entries, researchable and researched bits, a `u16` progress each;
    - the `Wissen:` lines in `BGruppen.dat` `[BAUSTUFEN]`, which nothing reads yet (`2B` 20, `2E` 25, `3B` 50, `3D` 70, `4C` 90; `population.md` §1).
  - The series:
    - settlers who attend school earn knowledge points;
    - the well costs 5 knowledge, and after it the fire brigade costs 5 (V3 09:17);
    - the university offers civil and military research, for example the large ore mine (V14 03:59);
    - "fast healing" and the court can be researched (V14 33:38).
- **Questions:**
  1. How do schools and universities turn pupils into knowledge? At what rate, and what do the `Wissen` lines mean?
  2. Where are the research costs and their order (the well before the fire brigade) stored?
  3. Is research per player? It is sim state that must be checksummed if it gates building.
- **Faithful default:** the original's costs and order, as data.
- **Update 2026-10-22 (answers question 1 in part):** the `Wissen:` lines are the **knowledge cap** per stage. The FAQ's cap table (20 / 25 / 50 / 70 / 90 at 50 / 170 settlers, 200 / 600 citizens, 750 merchants) equals `BGruppen.dat` `2B`/`2E`/`3B`/`3D`/`4C` exactly (P). A library adds 10; the number of schools does not matter. Research costs per item are in the FAQ's research trees, not yet checked against the data (`community-faq.md` §2, §4).
- **Update 2026-10-22 (manual and in-game help):** starting research uses up **all** accumulated knowledge [H/Wissen]. One library raises the cap, more do not. Research costs knowledge and gold. Each area starts with one key technology. X fields are university-only [M p. 48-50]. The help lists about 36 items in four areas, the checklist for the 65 player research slots. A search of four DLLs for two FAQ cost pairs found no cost table (`manual-and-help.md` §2).

## OQ-108: Trade with the free trader and computer players (new, tutorial series 2026-10-22)
- **Status:** open, RE
- **Area:** sim (trade, AI), net
- **Evidence:**
  - Our RE (D):
    - the city's sell and buy lists `VK`/`EK` and the trade flag per good (`production.md` §5.3);
    - trade sales and purchases in city statistics 4 and 5 (`population.md` §8).
  - The series:
    - a Venetian ship fills a buy order for 40 tools at 52 (base price 60); 51 still works (V2 03:24, V3 02:21);
    - a sell order sells wood above 50 t at 5 (base 8), and salt above 100 t at 23 (base 30) (V6 01:30, V10 02:22);
    - computer players come and buy what is on sale. That lengthens the relations bar until an alliance can be offered (V9 02:02, V14 27:18);
    - trading with a computer player needs a trade treaty, which can be offered once its city is discovered (V4 02:43).
- **Questions:**
  1. How does the free trader choose which orders to fill, how often, and within which price bounds?
  2. How do computer players decide to buy from a human, and how does trade change relations?
  3. Which of this is simulation state? All of it, if it moves goods or money.
- **Faithful default:** the original's rules, once traced.
- **Update 2026-10-22 (community FAQ):**
  - Venetians always sell tools, and otherwise relay other players' orders; they sail a fixed circuit; a coastal warehouse is needed;
  - the AI trades only from its main island;
  - trade visits raise relations;
  - the slider sets the stock to keep.

  Stall prices in the FAQ match `BGruppen.dat` at tax index 2 (`community-faq.md` §2, §4).
- **Update 2026-10-22 (manual and in-game help):** the price slider's arrow is green, yellow or red [M p. 43, H/Verkauf_Waren], so the UI computes an acceptance band per good; its function in `AnnoFrame.dll` is the shortest way to the trader's limits. The Venetians refuse a buy price that is too low, a sell price that is too high, goods they cannot deliver, and goods they do not want. An alliance needs a trade treaty and grows with trade volume. Five scouts in a computer player's territory is the tolerated maximum (`manual-and-help.md` §3).

## OQ-109: Fixtures over time: the original's step size depends on the frame rate (new, T16 2026-10-22)
- **Status:** open, test design (orchestrator)
- **Area:** testing (fixtures, `anno-diff`), sim
- **Evidence:**
  - Single player advances the world once per frame by `min(trunc(dt · speed + 0.5), 100)` game ms (`tick-loop.md` §2).
  - The Wine runner renders at 380–405 fps, so its steps are 2–3 ms. The mix changes between runs: dt 3 ms 57 % / 2 ms 36 % at about 380 fps, but 2 ms 54 % / 3 ms 46 % / ≥ 4 ms 0.5 % at 405 fps (`t16-timing3`, 26,344 frames at 100 %; `docs/testing/original-wine.md` §3). Windows with dgVoodoo2 steps differently (fps not recorded in T15).
  - At 50 % the rate follows the frames exactly through the rounding (Σ steps = (Σ dt + odd frames) / 2). It was 611.8 game ms/s at 380 fps and 593.8 at 405 fps, against 523 on Windows.
  - Parts of the simulation depend on the step size, e.g. the island chunk sweep per call `min(chunks · Δtick / 2000 + 1, chunks)` (`tick-loop.md` §2) and the 50 % rounding.
  - New games are seeded from `GetTickCount` (`tick-loop.md` §3). The computer players' cities differed between Wine runs (capacities 90/70/50 t in one run, 70/70/70 t in another); only the player's start (50 t, tools 50, wood 50) was the same every time.
- **Question:** How should fixtures that compare state *over time* (production, population, trade) handle this?
  1. record every frame's step (the T16 timing poller already does) and feed the same steps to `src/sim` in the S9 replay;
  2. pin the original's frame rate (Wine has no DirectDraw frame limiter; a CPU quota is inexact; a hook would not be read-only);
  3. compare only quantities that do not depend on the step size.
  Starting from a fixed savegame instead of a new game removes the seed difference in any case.
- **How to resolve:** run the same opening from the same savegame twice in the Wine runner and once on Windows, and compare the sampler's per-minute city stores.

## OQ-110: The original's multiplayer: hosting from a savegame (new, T16 2026-10-22)
- **Status:** open, try
- **Area:** testing (fixtures F5, F7, F8 in `tick-loop.md`; OQ-T15-MP), net
- **Evidence (Wine runner, two instances on one host):**
  - `HKCU\Software\Max-Design\Anno1503` `MULTIPLAYER` = 1 (`REG_DWORD`) shows the hidden Multiplayer button (`community-landscape.md`). The string sits in `AnnoFrame.dll` next to the startup splash code.
  - The LAN client lists the LAN server's session ("NoName (Unknown)") and joins it ("Please wait …"); no virtual network was needed.
  - The host's New game list is empty (no multiplayer scenarios ship: `Scenes/0500MultiEndlos` and `0700Multi` are empty, ISS-030), and Load game is empty in a fresh copy.
- **Question:** Does the host's Load game accept a single-player save placed in its copy's `SaveGame` folder and start a two-player game? If yes, F5, F7 and F8 can be measured.
- **How to resolve:** seed a quicksave from an unattended run into the host's disposable copy and retry.

## OQ-111: Profile `user.dat`: volume order and scale, speech bits (new, T16 2026-10-22)
- **Status:** open
- **Area:** formats (`docs/formats/user-dat.md`), audio
- **Question:**
  1. Which of the two `VOLUME` values is music and which is speech? Both sliders were moved together.
  2. How does the slider value (0 … −250) map to DirectSound attenuation, and is −250 silence?
  3. Which `SPEECH` bit is which category?
  4. What does `HELPPLAYER` switch?
  5. Does the game choose the active profile from the registry value `HKCU\Software\Max-Design\Anno1503` `AKTPLAYER`? The first start wrote `"AKTPLAYER"="ANNOnymous"` to the prefix's `user.reg`, and the string sits next to the profile code's strings in `AnnoFrame.dll` and `1503Startup.exe` (`user-dat.md`); the reader is not traced.
- **How to resolve:** move one slider at a time and diff the file. For the scale, trace the reader of the `VOLUME` chunk. For `AKTPLAYER`, trace the references to the string in `AnnoFrame.dll` (`tFrameStartupProfile`), or set it to a second profile's name in a run's prefix and see which profile the game opens.
- **Update 2026-11-16 (UI-PANELS-PREP, D; `docs/re/ui-options-mainmenu.md` section 2.6; OQ-688, OQ-689):** item 2: the in-game music slider's handler `View.dll` 0x1007b9c0 calls 0x1007aa30(v), which passes 10 · v to the music object (`+0x64`(10 · v), then `+0x88`(10 · v, -2500), 0x1007aa52..0x1007aa77), so 0 .. -250 becomes 0 .. -2500, DirectSound hundredths of a dB (A); whether -2500 is silence and the speech slider's path (0x1007e313) are not traced. Items 1 and 4 stay open as before; OQ-688 and OQ-689 continue them for the options pages.

## OQ-112: `COMPPROFIL2` profile columns the hand-over does not use, and its doubled `SUSPEND` call (new, T18 2026-10-22)
- **Status:** open
- **Area:** formats (`.sze`), AI
- **Question:**
  1. What are `ENTRY` columns 0, 7, 14 and 15?
  2. Is column 13 really meant as `SUSPEND`, or as one of the two `CHEATLIMIT` values?
  3. Does any start path hand the static default profile to a computer player?
- **Evidence:**
  - *Hand-over (D):* the only code found that passes profile columns on is the game-start hand-over `AnnoFrame.dll` `0x10028d90`. It passes columns 1–6, 8–13, 16–18 as AI parameters (`docs/re/annoscene.md` §11.4). Column 0 (a byte, 1 in all records), 7 (0 in all) and 15 (3 or 60) are not passed, and no other reader was found.
  - *The last call (D):* it sends parameter 26 (`SUSPEND`) a second time with column 13 as the value and column 14 as a second value (`0x10028fc5`–`0x10028fe0`). This overrides column 18. The two-value shape is that of parameter 17 `CHEATLIMIT` (setter `CompLogic.dll` `0x10004768`).
  - *Shipped values (P):* columns 13, 14 and 18 are 0 in all twelve shipped profiles, so both readings behave the same.
  - *Two readings of the unused columns (guess):*
    - *Order:* every confirmed column follows the AI key reader's test order (`CompLogic.dll` `0x10040b79`–`0x10040d4e`). That would give 7 = `OPTIONAL`, 13 = `ZIELANZAHL`, 14–15 = `CHEATLIMIT`.
    - *Value:* column 15 (3/60) looks like the `OPTIONAL=3`/`=60` of the scenarios' `COMP` records. The files speak against it (P): in `02` player 3, `04` player 1 and `05` player 3 the `COMP` record copies the player's profile (Profil03) in every mapped key, yet has `OPTIONAL=3` where column 15 is 60. Every player that `DEF` gives a profile has `OPTIONAL=3` in the eight `0010` games, and `OPTIONAL` takes the values 2, 3, 6, 10 and 60 across the corpus.
  - *Independent support for the mapping (P):* the same three exact copies match the hand-over's columns 1, 3, 4, 5, 6, 9, 10, 11 and 12 to the keys `TYP`, `LAGER`, `HANDEL`, `TRANSPORT`, `PROZENTE`, `KAMPFTYP`, `HAUPTKLIMA`, `MAXSTADT`, `ZIELGRUPPE`.
  - *Against the slip reading (D):* the `COMP` key reader stores `CHEATLIMIT=a,b` as a at message `+0x14` and b at `+0x18` (`CompLogic.dll` `0x100016e8`, `0x10001703`), so the hand-over would carry column 14 = a and column 13 = b, against the column order. The key-order reading also puts `ZIELANZAHL` at 13.
  - *Default profile (D):* the global slots start as default profiles with a valid GUID (`AnnoFrame.dll` `0x100172d0`). The setup reader `0x1001e5d0` clears its own slots and ends by committing them to the global array (`0x1001ec26` → `0x1001fad0`), but not every game-start path was traced.
- **How to resolve:**
  - *The original's own tools:* look for a profile editor screen that edits these columns (the 1503 editor is not shipped; `AnnoScene.dll`'s editor class has no caller).
  - *Ghidra on Linux:* search `AnnoFrame.dll`/`AnnoGame.dll` for further readers of a 168-byte record.
  - *Differential run (T16 runner):* patch a copy of an endless scenario with distinct values in columns 7, 13, 14, 15, start it, save, and read the computer players' `COMP` records (`CHEATLIMIT=`, `OPTIONAL=`, `ZIELANZAHL=`, `SUSPEND=`).
- **Faithful default:** the reimplementation passes exactly what `0x10028d90` passes, including the second `SUSPEND` call from column 13.

## OQ-113: What the AI parameters steer (new, T18 2026-10-22)
- **Status:** open, RE
- **Area:** AI (`CompLogic.dll`), sim
- **Question:** What do the numbered AI parameters do inside the computer logic, beyond the field the setter writes?
  - `TYP` (time intervals 37,500–57,500 per type);
  - `FLAECHE`, `LAGER`, `HANDEL`, `PROZENTE` (factors 1 ± v/100), `OPTIONAL`, `TRANSPORT`, `HAUPTKLIMA` (stored as 4/16/20);
  - `MAXSTADT`, `ZIELGRUPPE`, `MINBAUMAT`, `MINEISEN`, `CHEATLIMIT`, `TRIBUTSPERRE`;
  - `FIXDIPLOMATIE` vs. `ADDDIPLOMATIE` (both call `0x10008690`);
  - `SETHELPANLAGE` (type 11 only), `BAULOGICOFF` (`0x10003750`);
  - the unnamed indices 15, 16, 19–21, 33–35.
- **Evidence (D, `docs/re/annoscene.md` §11.5–11.6):**
  - *Setter:* `CompLogic.dll` `0x10004550`, shared by all AI classes. Every index, its range check and its object field are known.
  - *Traced further:* `KAMPFTYP` (combat-task switches and caps, `0x10003680`, `0x10043233`, `0x10004df0`), `PIRATEATTACKALL` (the pirates skip their target check, `0x1005593f`) and `SUSPEND`.
  - *Hints:* the profile pages (`Profiles/Texte/Profil01..12.htm`) describe each archetype in words. They hint at meanings but are not evidence for a formula.
- **How to resolve:**
  - *Ghidra on Linux:* trace the readers of each field (`+0xa34` … `+0xafc`) with decompiled `CompLogic.dll`.
  - *Differential runs:* run one profile with one parameter changed and compare AI behaviour (T16 runner).

  This is the AI work of PLAN M5 and O-1 in `docs/sim/state.md`.

## OQ-114: Scenario `COMP` records spell `SETTRIBUTSPERRE`, which the AI ignores (new, T18 2026-10-22)
- **Status:** decided 2026-10-22 (owner: "faithful default for OQ-114, ignore the misspelt key")
- **Area:** formats (`.sze`), AI
- **Question:** Should the reimplementation honour the tribute-block values the scenario authors set, which the original drops?
- **Decision:** no. The reimplementation ignores `SETTRIBUTSPERRE` exactly as the original does; only `TRIBUTSPERRE` reaches parameter 25.
- **Evidence:**
  - *Who writes what (D):* the editor writes parameter 25 as `SETTRIBUTSPERRE` (`AnnoScene.dll` `0x100052b0`). The AI's readers know only `TRIBUTSPERRE` (`CompLogic.dll` `0x10001583`, `0x10040c41`). Unknown keys are skipped (`strncmp` up to the last `=`). `CompLogicClassic.dll` has no `SETTRIBUTSPERRE` string (S).
  - *Affected values (P):* 267 of the 276 shipped values are 0. `endless02` sets 18 for five native peoples, `S01_04_01` sets 1 for players 1–3, `S01_05_01` 1 for player 2. The original never applies them.
  - *Other routes:* a profile's column 8 still reaches the parameter at game start (0 in all profiles), and the AI's own saves use `TRIBUTSPERRE`.
  - *What honouring it would change (D + P, `annoscene.md` §11.6):* the AI tests the value only as zero / non-zero, in one gate (`CompLogic.dll` `0x100057a0`) called from the computer and pirate classes' code, not from the native class's.
    - Five of the six affected players are native peoples (type 14: endless02's five, S01_05_01's player 2), so for them it would most likely change nothing.
    - The other three are the computer opponents of `S01_04_01` (type 12: O'Reilly, Madrugada, Pelés). Honouring the key would stop their gated action, likely tribute demands. That mission's script handles tribute itself (`SETTRIBUTE`, `PAID_TRIBUTE_TO`).
- **How to resolve:** decided (above). What the parameter does is part of OQ-113.
- **Faithful default:** ignore the key (chosen).

## OQ-120: Precedence of `&&` and `||` in the scenario script (new, T17 2026-10-22)
- **Status:** resolved 2026-10-22 (T19). `&&` and `||` have equal rank and group to the right (D, AnnoScene condition parser `0x10022bf0`): the first connective takes the whole rest of the condition as its right operand, so `A && B || C` is `A && (B || C)`.
  - **Evaluation** (`0x10010290`): left operand first; `&&` skips its right operand when the left is false, `||` evaluates both. A top `&&` with a false left runs neither THEN nor ELSE.
  - **The 28 shipped conditions** are all `guard && … && alt1 || alt2 …`, so the guards cover every alternative. Each differs from the C reading, and the Single_01 rule does not fire again.
  - **Where:** `docs/re/annoscene.md` §12, `bigbrother.md` §3.4; `tools/bigbrother.py` `grouped`/`evaluate`/`branch`.
  - **Still open:** whether evaluating a condition changes state, which would make the skip observable (OQ-123 item 5).
- **Area:** formats (`docs/formats/bigbrother.md` §3.4), script engine
- **Evidence:** 28 of the 308 `IF` conditions in 10 shipped scripts mix `&&` and `||` in one group without parentheses (P), e.g. Single_01: `MISSION_FLAG == FALSE && (…) || PLAYER "HUMAN" INHABITANTCOUNT "BUERGER" > 2999`. The interpreter keeps `&&` and `||` in one delimiter table (`AnnoScene.dll` `0x1003d898`/`0x1003d89c`, S).
- **Question:** Does `&&` bind tighter than `||` (as in C), do both group left to right, or something else? The answer decides what these missions test; with C precedence the Single_01 rule fires again after the mission flag is set.
- **How to resolve:** read the condition parser around the delimiter table (AnnoScene, the script ops `0x10011ed0`–`0x10013dab`, O-16) with `tools/disasm.py`.

## OQ-121: Script statements without `;` (new, T17 2026-10-22)
- **Status:** resolved 2026-10-22 (T19). In a block, a statement is the text up to the next `;` anywhere in the kernel text (D, AnnoScene `0x1001cbca`, `strpbrk`). The action's reader ignores what follows its arguments, so every statement that starts before that `;` is lost. The reader resumes after the block's `}`, so a `;` past it loses nothing. A top-level `SET` does not look for `;` (`0x1001cf26`–`0x1001d16c`).
  - **Shipped cases** (P):
    - `SET_FOR_BUY(…)` in S01_09_01 swallows `MINIMAP_ALERT( 640, 950 );`: that alert never runs in the original;
    - the other three lose nothing (`SET_PROFILE` runs on to a commented-out `;`, `SET_DIPLOMACY` runs on past its `}`, `SET DEADEND_ABFRAGE` is top level).
  - `QUESTLOG_DRAW;` = `QUESTLOG_DRAW();` (`0x100180c9`).
  - **Where:** `docs/re/annoscene.md` §12, `bigbrother.md` §3.4; `tools/bigbrother.py` `read_on`.
  - **Owner decision 2026-10-23:** an opt-in `rules` option restores the lost alert; the default stays faithful (lost). The C++ script engine port implements both.
- **Area:** formats (`bigbrother.md` §3.4)
- **Evidence:** four shipped statements end without `;` (P):
  - `SET_PROFILE(…)` (S01_02_01);
  - `SET DEADEND_ABFRAGE = FALSE` (S01_08_01);
  - `SET_DIPLOMACY(…)` and `SET_FOR_BUY(…)` (S01_09_01).

  Each of the four ends its line. `QUESTLOG_DRAW;` has no parentheses (single42). All of them ship in the release; whether the missions play as intended was not checked.
- **Question:** Does the interpreter end a statement at the closing parenthesis or value, or does it read the next statement as part of it, losing or merging an action?
- **How to resolve:** the statement reader in AnnoScene (O-16 range); or play S01_09_01 in the Wine runner (T16) to the rule and check whether both actions take effect.

## OQ-122: Script define numbers, `[CAMARAPOS]`, the `STARTUP` section (new, T17 2026-10-22)
- **Status:** open
- **Area:** formats (`bigbrother.md` §3.1–3.6)
- **Evidence (P):**
  - `OBJECT_FIGUR "N" n` and `OBJECT_STADT "N" n` carry one number; `OBJECT_ANLAGE "N" x,y,t` three (t an `Anlagen.dat` type);
  - `[AREA_DEFINE]` lines carry four numbers in 0–1025 whose first pair is not always the smaller;
  - `[CAMARAPOS]` is `0,0` in every file and in seven quicksaves (T16).
- **Evidence (S):** the reader knows a seventh section `STARTUP` (`0x1003e628`) that no shipped script uses.
- **Question:**
  1. Is the figure number the unit id of the `SPIELER` record, and what is the city number?
  2. Are the area numbers two corners in tiles?
  3. What does `[CAMARAPOS]` hold? **Answered (UI-MINIMAP-1 F4, 2026-11-16):** `CAMERA_MEMORY`'s slot: read into the script object `+0x64`/`+0x68` (AnnoScene `0x10016f13`..`0x10016f50`), written by `CAMERA_MEMORY` from the frame's camera (`0x10015a00`), applied by `CAMERA_RECALL` as frame command 3 (`0x10015a50`), saved at `0x100161da`; not a start camera.
  4. What does `STARTUP` contain?
- **How to resolve:**
  - match `OBJECT_FIGUR` numbers against the unit ids in the same `.sze` (`tools/sze.py`);
  - match areas against the map;
  - trace the readers next to the section strings.

## OQ-123: What each script action and condition does (new, T17 2026-10-22)
- **Status:** open, RE
- **Area:** script engine, sim (lockstep), `bigbrother.md` §4–§6
- **Evidence:** the vocabulary, argument types and observed value ranges are in `bigbrother.md` (P). The split into state-changing and presentation actions is read from the names (likely). 62 of the 164 script names of the interpreter's tables are used by no shipped script (S).
- **Question:**
  1. Each handler's effect and the meaning of its numeric arguments (e.g. `WON`/`LOST`'s second number, `SET_DIPLOMACY`'s −128/−127/0/30);
  2. the role of every unused name (action or condition: read from the block it stands in);
  3. which conditions read state that is not synchronised in multiplayer (by its name, `SELECTED_CURSORCONSTRUCTION` likely asks about the local build cursor);
  4. ~~what `SCHUETTIINITSIG` marks~~ (T19, D: the first step runs the `INITBLOCK` while it is TRUE and then clears it, AnnoScene `0x10016b70`; `annoscene.md` §12). Still open: whether a savegame stores the variables' current values (the format strings suggest it; the quicksaves had no variables), and whether `[SIGNALS]` is applied before the first step;
  5. (T19) whether evaluating a condition changes state, for example consumes an event. If it does, `&&`'s skipped right operand and `||`'s always-evaluated one are observable (`0x10010290`). Also how many `IF`s one step evaluates: the step `0x10016b70` takes `min(count, (arg · count + 125) / 250)` per call, round-robin; what the argument is was not traced.
- **How to resolve:** walk the dispatch from the name tables to the handlers in AnnoScene (`0x10011ed0`–`0x10013dab`, O-16) and record each in `bigbrother.md`; the port of the engine (O-34) needs the list. For item 4, quick-save a mission with variables and an `INITBLOCK` in the Wine runner (T16).

## OQ-124: An intermittent crash in AnnoGame's table getter (new, T16 2026-10-22)
- **Status:** open
- **Area:** testing (Wine runner), RE (`AnnoGame.dll`)
- **Evidence:**
  - One of three long Wine runs died at about 4.45 game minutes with a read fault at `AnnoGame.dll 0x100037E4`. That is the getter `0x100037E0`, which returns `[this + 0x214 + 4·i]` (`docs/testing/original-wine.md` §2.6).
  - The run was a Citizen game: the scripted opening of `tools/orig/opening.py`, then the sampler.
  - The other two runs (12 and 30 minutes) were the same kind of game and did not crash.
- **Question:** Which caller passes the bad index or object, and is it a bug of the original (also on Windows) or of Wine?
- **How to resolve:**
  - list the callers of `0x100037E0` and find which could pass an index ≥ 4001 or a stale object;
  - repeat long runs to measure how often it happens, with a register dump (`WINEDEBUG=+seh` or winedbg's auto mode with a log);
  - on Windows, the same game under the T15 harness.

## OQ-125: Who the free-build cheat rule covers (spec F13, O-9; new, T9 S10 2026-10-23)
- **Status:** resolved 2026-10-23 by the owner: option (a), the rule stays session-wide as built (default off).
- **Area:** simulation / building UX (a cheat switch)
- **What:** in the original a client may set the free-build flag `0x2000000` in the flags word of a Build record (op 6 passes the payload's flags to Build/Place; AnnoFrame `0x1005c7f0`, `0x100589a0`), and the owner slot `+0x9c(7)` waives the cost inside Place (O-9). The rebuild carries no build flags on the wire (F13). Since S10:
  - `Rules::free_build_cheat` (hashed in the header, default **off**) waives the cost of every Build of the session, for every player: no affordability check, no charge, nothing counted as spent;
  - `Player::free_build` (state, default false; only a scenario or a save sets it) waives it for that player's own builds, with or without the rule.
- **Why it may change the feel:** with the rule on nobody pays for buildings; a narrower rule (only some players) is a different cheat.
- **Faithful default implemented:** off: every build costs what Anlagen.dat says, as for any client of the original that does not send the flag.
- **Options:** (a) keep the rule session-wide (as built); (b) let it waive only the costs of players whose `free_build` is set, so a host can grant it per player (then the rule would be "honour `Player::free_build`" and the owner's waiver of O-9 would need the rule); (c) drop the rule.

## OQ-126: Build and Demolish details the rebuild had to fill (new, T9 S10 2026-10-23)
- **Status:** open, RE (not blockers; each has a stand-in in `docs/sim/state.md` §15 "S10 as implemented")
- **Area:** simulation / commands
- **Questions:**
  1. The owner slot `+0x9c(7)` waiver: does it skip the affordability check (`0x100275d0`), the charge in Place (`0x100279a0`), or both? The rebuild skips both and counts nothing as spent (I: "cost waiver", O-9).
  2. City removal (D9: `0x10058f80` after city slot `+0x78` = `0x1002f7f0` reports empty; O-48): what happens to the removed city's tiles (the rebuild makes them neutral, so that every tile owner is a present city or neutral, §9.6), whether each building goes through `RemoveAt` (`0x10028fd0`, with its handlers and the market list's defeat flag; the rebuild runs `remove_building` per building without the Remove seam), and whether the predicate runs after every tile or only after a tile that removed something (the rebuild: after every tile while the city exists).
  3. A Demolish tile owned by the city with a building of another city on it (only a scenario can place one): the rebuild leaves it (`NoBuildingAtTile`) instead of clearing the tile object; what does the original's FindByTile / island slot `+0x7c` path do?
  4. The record head of the original's Demolish (`0x68`) in the compact multiplayer form: `docs/sim/state.md` §8.5 gives its run-length tile list `{u16 x, u16 y, u8 n, n bytes}` with signed nibbles but not what precedes it (flags, island, city?), so only `legacy::decode_0x64` exists. Read the packer next to `tNetClientNet` slot `+0x54` (`0x1005cae0`).
  5. Whether the Place and Remove handlers (O-4, O-5) draw from the PRNG when a command runs them between two advances (single player); the rebuild gives them a context at the clock's tick over the world PRNG.
  6. Two rules of the manual (`docs/research/playbook.md` §3) that S10 neither implements nor knows the home of: "dragging a frame [with the pickaxe] clears only plants and roads" [M 28], and "nothing can be built or demolished with enemy units near" [M 27]. The first may be the UI's (it decides which tiles go into the 0x68 command) or the sim's (RemoveAt skipping buildings on a multi-tile command); the second needs units (not ported) and is either a UI check or one in Place / RemoveAt. The rebuild's Demolish removes a building on every tile of a command, and Build has no unit check. Read the cursor code (`tCursorAbriss`) and the two functions.
  7. Figures whose home building was removed (Demolish, city removal) stay in the registry; their counters are gone with the building, so a release does nothing (§7.2) and §9.6 does not check the home. What the original's RemoveAt tail does with the units of a building (O-5) is unread.
- **How to resolve:** read the named functions; the Wine harness (`docs/testing/original-wine.md`) can confirm 1 and 2 by watching money, stock and the tile owners around a free build and the demolition of a last Kontor.

## OQ-127: Kontor trade-list entries: clear, append and the goods byte (new, T9 S10 2026-10-23; narrows O-14)
- **Status:** open, RE
- **Area:** simulation / trade
- **What the rebuild does until it is read (own design, N):**
  - `0x73` with goods 0 clears the entry in place (goods, amount and price 0; the list keeps its length);
  - `0x8a` (append, `kAppendIndex`) with goods 0 is refused (`BadValue`);
  - when an entry changes goods, the goods setting that named it for the old goods is unlinked (`list_index` = -1), as the original's entry removal writes `0xff` into the goods byte (`0x100285f4`, `0x10028655`);
  - `0x7c` modes 0 and 1 accept only -1 (`0xffffffff`) or the index of the entry of list `mode` that holds the goods (`BadValue` otherwise), because the loader refuses any other state (§9.6, `validate_trade`); the original stores the low byte of any value (`0x1002dbd0`).
- **Question:** does the original remove an entry (shifting the later entries and rewriting their goods bytes) or clear it in place; what `0x8a` with goods 0 does; whether the value the UI sends to `0x7c` is always the entry's index (O-57).
- **Also open (O-10):** the capacity of a list. The command layer has no limit: every accepted append grows the hashed and saved state by one entry, so a peer can grow it by one entry per command. If the original has a capacity, it becomes a `SimConfig` value with that default.
- **How to resolve:** read the `0x73` / `0x8a` handlers behind the dispatcher `0x1005ffd0` and the city methods they call, next to the removal paths above.

## OQ-128: What world property 5 does (new, T9 S11 2026-10-23; narrows O-29)
- **Status:** open, RE
- **Area:** simulation / island objects
- **What we know:** `docs/sim/state.md` §3 said property 5 is read "by the mine deposit search". It is not: the mine tick `0x1006def0` and the deposit search `0x100787c0` (read instruction by instruction, `docs/re/production.md` §4.4) do not read it. A scan of AnnoWelt for `push 5` followed by `call [reg+0x74]` (the world property getter, the same shape as the deposit's property-14 read at `0x1006368b`) finds 20 sites, among them three island-object methods next to the deposit class (`0x10063235`, `0x100634bc`, `0x100638f3`). Each of these first tests the bit of a player index (from slot `+0xd4` of the argument) in the object's mask `+0x2c`. When that bit is clear and property 5 is non-zero, it skips the rest. In `0x10063210..0x1006325f` the rest calls `0x10064250` only when the deposit's remaining amount `+0x28` or its reserve flag `+0x30` is non-zero. The setting is default true and an SP toggle at AnnoFrame `0x10006fa0` (O-29). Likely reading: something like "objects stay hidden until a player has discovered them". This reading is not verified.
- **What the rebuild does:** stores and hashes `WorldSettings::prop5`; nothing in the sim reads it (the mine needs no input from it).
- **How to resolve:** read the three methods and their callers (which vtable slot they are, who calls them per player), and the other 17 sites.

## OQ-129: Fur trappers send no trapper until the island has wildlife (new, T9 S11 2026-10-23; O-12, O-25)
- **Status:** resolved 2026-10-23 by the owner: "just stay idle until the animals are added". No stand-in; the trapper waits for the fauna port.
- **Area:** simulation / production
- **What the rebuild does (faithful):** the fur trapper's tick (`0x1006e5d0`) sends a trapper only with a target from the radius search `0x10071da0(8)`: the nearest animal of the input goods. Animals are wildlife island objects, which the sim does not create yet: their spawns come from the fauna sweep `0x10093480` (O-12, the unported `WildlifeSweep` draw site). So the search finds nothing, no trapper leaves, and a fur trapper produces only from the raw stock it starts with. In a played game, fur trappers therefore stay idle until the fauna is ported.
- **Question for the owner:** keep this until the fauna sweep is ported (the default; nothing is guessed), or add an opt-in `rules` stand-in before that (e.g. a trapper that always finds prey)? A stand-in would change the PRNG-free production numbers and is not the original.

## OQ-130: The wave simulation's far-zoom bound on a discrete adapter, and the iGPU's remaining cost (new, T14 stage 1 2026-10-23; OQ-128/129 left free for T9 S11, which ran in parallel)
- **Status:** decided 2026-10-23 for the bound (the stage 2 part below stays open). Owner, verbatim: "The option that scales best in dense late game game play on high player multiplayer matches". Orchestrator's reading: the bound on every adapter. Built in 587ca4c: `GpuLimits::fluid_max_cells_per_px` defaults to 0.25 on every adapter, 0 turns it off; the value stays 0.25.
- **Area:** render (enhanced water, the coastal wave simulation; `GpuLimits::fluid_max_cells_per_px`, `fluid::bounded_cells_per_tile`, iso.md "Wave simulation")
- **What:** the wave window covers the world area shown, so below scale 1 of the continuous zoom its cells grow about as 1 / scale² (3.7 x at the far end of a level for a 1280 x 800 window). T14 stage 1 bounds the cells per screen pixel: above 0.25 (the built groups have 0.19-0.20 at scale 1) the cells per tile are halved, i.e. one halving from scale 0.8 (0.76 for groups 0 and 1) down to the far end. On the Radeon iGPU this takes the simulation from 42 / 50 ms to 13.6 / 17.2 ms per frame at the far points at 1280 x 800 (93 / 106 to 41 / 53 ms at 2560 x 1440; docs/perf/README.md "T14 stage 1"). **What changes on screen:** only at coasts and in shallow water, where the run-up line and the relief are resolved by cells twice as large (as large on screen as group 2's cells at scale 1): up to 1.5 % of the pixels of a far-zoom frame differ by more than 8 levels (the open sea and the land are untouched; a rerun of the same build differs by under 0.1 %). Seen at 4 x magnification as slightly softer foam and shallows; at 1 x hardly. **At 2560 x 1440 also the corners:** there the unbounded window at the far points needs about 2500 cells per side and is cut to the 2048 cap, so the view's corners showed the analytic waves (straight swell lines, analytic surf); the bounded window covers the whole view, so on the iGPU the corners now show the simulated sea (`...\far\crops\a1_canyon_2560_L1_s0.452_corner.png`, left before, right after; full frames `C:\Users\altin\Pictures\anno-review\T14\before\a1\` and `...\after\a1\`, `*_2560x1440_enhanced_L1_s0.452.png` and `*_L2_s0.475.png`).
- **Default as first built (f7112b0, superseded by the decision):** automatic: the bound (0.25) on an adapter that is not discrete, where the unbounded window made a far-zoom frame 64-311 ms; **none on a discrete adapter** (the look as before; the RTX 4090 spends 0.2-2 ms on the unbounded simulation there).
- **PNGs (before = bound off, after = bound 0.25; ten `0200Single` scenarios and the canyon island, 1280 x 800, enhanced water, group 2 at 0.7 and 0.475, group 1 at 0.452, both adapters):** `C:\Users\altin\Pictures\anno-review\T14\far\a<adapter>\cells0\` (before) and `...\cells0.25\` (after); amplified differences in `...\far\diff\`, 4 x crops of the largest difference in `...\far\crops\` (`a1_Single_06_L1_s0.452_coast.png`, `a0_Single_06_L1_s0.452_coast.png`: left before, right after).
- **Owner decides:** (1) whether the discrete adapter takes the bound too (the cost there is small either way; one rule for all adapters is simpler and the far zoom then looks the same everywhere); (2) the value: 0.25 halves once and would halve again (1 cell per tile) only below scale 0.4, which the levels never reach; 0.2 would halve group 2 just below scale 1 and again below 0.5 (1 cell per tile at its far end).
- **Also for stage 2 (not decided here):** even bounded, the iGPU's frame at 1280 x 800 stays above 8 ms at every zoom with enhanced water: the simulation at scale 1 (11-14 ms at the bench's 16 ms per frame, 5.5-7 ms per step of 1/120 s), the deep-sea shading (about 9 ns per sea pixel on the iGPU: 25 ms on group 2 at 0.475, 36-40 ms on the derived levels) and the composed grid (up to 4.9 x the window's pixels). With a step costing 7-9 ms on the iGPU at the far points, about the 8.3 ms it simulates, the viewer's real-time frame there runs into the cap of 12 steps per frame (group 2 at 0.475: 34 + 12 x 8.9 = about 140 ms); the bench's fixed 16 ms per frame does not show that. These are the quality tiers of T14 stage 2.
- **Faithful default:** no stake (the wave simulation is not in the original).

## OQ-131: How a figure is removed: phase D's path and the unit destructor (new, T9 S12 2026-10-23; O-8, D12)
- **Status:** resolved by RE 2026-10-23 (T21, `docs/re/annowelt.md` "Unit registry: creation, removal and the figure destructor"); **fixed 2026-10-23 (T22)**: the four points below are built as the original's (`docs/sim/state.md` §15 "T22 as implemented", stream version 109). None of them was a feel question.
- **Area:** simulation / figures
- **What the original does (AnnoWelt.dll, all D):**
  - **The class.** Carriers, workers and small-farm animals are one unit class: constructor `0x1003b7c0`, vtable `0x100c4950`, `BEWOHNTYPE` codes `TRAEGER` 17, `MAEHER` 1, `WEIDETIER` 2 and `JAEGER` 3 through the factory `0x1009a110`.
  - **The destructor does not do the removal.** Slot `+8` (`0x10031db0` → `0x10054080` → `0x10050e00` + operator delete) frees only the unit itself. It does not null the registry entry, does not unlink the expiry or deferred list, and does not release the home building.
  - **Step 1, at the figure's end: release.**
    - The end behaviour `0x1003af00` calls slot `+0x110` = `0x1003b6e0`.
    - That calls `home→slot +0x2c(unit)` (workshop `0x100687b0`, weapons workshop `0x100692d0`, farm and fur trapper `0x1006f070`, small farm `0x1006fe40`). It nulls the building's pointer to the figure, which is the counter, and clears the unit's home `+0x78`. A second release changes nothing.
  - **Step 2: onto the expiry list.**
    - When the last step set by the end behaviour is used up, the tick `0x10034760` calls Remove(unit, 0) (registry slot `+4` = `0x100974b0`, at `0x10034844`).
    - Remove unlinks the unit from its sector cell (`0x10097d80`) and appends its vector entry to the expiry list `+0x48`.
    - The unit's stamp (property 0x23 = unit `+8`, written after every active step at `0x1003488e`) freezes at that tick.
  - **Step 3, 7500 ticks later: destroy.**
    - Phase C destroys the unit once `u16(t − stamp) ≥ 7500`.
    - `0x10097520` nulls the vector entry (index from the unit's u16 slot `+4`), calls the destructor and lowers the live count `+0x24`. The list node was unlinked by phase C.
    - The slot can be reused only after that.
  - **Phase D is never on this path.** `0x10097720` and phase D read the unit's slot `+0x40` as a record pointer, and this class returns its u16 slot index (`0x10035be0`). The deferred list holds the pooled sector records of registry slot `+0x38` (`0x10097560`), not figures.
  - **Twice on the deferred list:** possible by the code, never for a figure.
    - `0x10097720` with flag 0 appends with no membership test and without unlinking the record from its sector cell.
    - The list's append `0x10096f40` does not deduplicate; a second append leaves the record's links pointing to itself.
    - Who marks pooled records is not traced (OQ-134).
  - **When the home building is demolished.** The workshop, weapons workshop, farm and small farm destructors (`0x10068800`, `0x10069320`, `0x1006f0c0`, `0x1006fec0`) detach their figures, which **live on** without a home; their later release does nothing. Three other classes destroy their figures at once (`0x100713e0`, `0x10066f90`, `0x1006db40`, not production classes).
  - **Slot policy (A6).**
    - The free-slot search `0x10099130` is the building list's scan from hint + 1 with wrap.
    - Its minimum growth is **100** (`0x10099185`–`0x100991a1`), where the building list's is 10. A fresh registry holds one zero entry (`0x10098cd6`).
    - Slots marked in the reserved bitmap `+0x80` are skipped (OQ-134).
- **What the rebuild did (S12 stand-in), and the change (all four done in T22, 2026-10-23):**
  1. **Release at the end, not at the destroy.** *Done (T22: `end_figure`, `destroy_figure` without a release, `ReleaseCounter::figure`).* Before: `Scheduler::destroy_figure` releases the home counter in phases C and D, 7500 ticks after the end for an expiring figure. A seam that emits `ReleaseCounter` at the end is then released twice; `release_counter` stops at 0, so another figure of the same building would be under-counted.
     - **Change:** the release belongs to the figure's end (the D12 rule's or a seam's own `ReleaseCounter`, in the tick where the figure ends). `Figure::home` is cleared with it (the original clears `+0x78`), so a second release does nothing. `destroy_figure` stops releasing.
     - The counter invariant of `check_invariants` (§9.6) then counts only figures that still have a home.
  2. **The D12 interim return goes through the expiry list, not the deferred list.** *Done (T22; the deferred list, `marked_for_delete`, `mark_figure_for_delete` and phase D dropped).* Before: `mark_figure_for_delete` puts the figure on `deferred`, and phase D frees its slot in the same advance.
     - **Change:** at the return, release the counter (point 1), set the stamp to `u16(t)` and append the figure to `expiry`. Phase C frees the slot at the first advance with `u16(t' − stamp) ≥ 7500`.
     - The slot stays occupied for those 7500 ticks, which changes later slot numbers and the phase-B order. The goldens of tests that turn the rule on move.
     - No figure path appends to `deferred`. Keep the list empty for figures (`validate_figures` can require it) until the pooled sector objects are modelled (O-17), or drop it with `mark_figure_for_delete`.
  3. **The registry's minimum growth is 100.** *Done (T22: `SimConfig::figure_min_growth`).* Before: `add_figure` uses `SimConfig::list_min_growth` (10).
     - **Change:** a separate `SimConfig::figure_min_growth = 100` (data, the original's default; validated `>= 1`). It changes the vector length `n`, so the phase-B visit count `clamp(d·n/50, 1, n)` and the cursor wrap, and every golden with figures moves.
     - The scan itself (A6) is confirmed. So is `list_initial_size` 1 for the registry.
  4. **What the stamp means.** *Done (T22: renamed `expiry_stamp`, before the S15 freeze).* `Figure::created_stamp` held the tick of the figure's end in the original, the tick at which the frozen `+8` stops; it is not the spawn tick. The field works as specified (present = on `expiry`).
     - **Change:** rename it to `expiry_stamp` with S15's stream freeze. The bytes are unchanged; it is a documentation and API change only.
- **Confirmed as built:**
  - phase C's u16 test `≥ 7500` from the front of the list;
  - the stamp written after phase B, also when phase B is skipped;
  - a removed slot keeps the list's length, hint and cursor;
  - the id is never reused;
  - a release for a building that is gone does nothing (the homeless figure of a demolished production building);
  - the live count `+0x24` is derived.
- **Not modelled and not needed for figures:** the unit's u16 slot cap (65 536 slots in the original). The rebuild's wider slot type is the "no hardcoded limits" widening.

## OQ-132: Does the original's savegame keep the monopoly and 7.5 minute accumulators? (new, T9 S12 2026-10-23; D5, D10, F7)
- **Status:** RE answered 2026-10-23 (T21, `docs/re/annowelt.md` "World save and load: the accumulators"): **no, neither is saved**, and neither is the script timers' last tick nor the world clock. **Decided by the owner 2026-10-23** (asked: exact save/load as the default, with the original's load behaviour as an opt-in `rules` option, as T21 recommended; owner: "agreed"): the default stays exact save/load (the stream keeps the clock, both accumulators and the timers' last tick; resync snapshots and replays need it). This is a stated exception to the faithful-default rule of `docs/sim/state.md` §0, by the owner's decision. An opt-in `Rules` option that follows the original on loading a savegame (monopoly table recomputed on the first advance, the 7.5 minute schedule restarted, the timers' base and the tick re-set) is still to be built (S15, or the stage that implements savegame loading; OQ-135 decides whether the original always loads into a new world object).
- **Area:** simulation / save
- **What the original does (AnnoWelt.dll, all D):**
  - The world Save (`0x100ae700`) writes the chunks `WELT`, `MAIN`, `GUID`, `ALIASNAME`, `WARETYPE`, `SPIELER`, the islands, `COUNTDOWN`, `SKTIMER`, `MONOPOL2`, `LIMITS` and `K_DATA`. Load is `0x100ae270`.
  - **The monopoly accumulator, world `+0xe8`, is in no chunk.** `MONOPOL2` (`0x1009d130` and `0x1009d080`) carries only the 28 entries `{time, player}`. Load zeroes and refills those entries and leaves the accumulator as it was; only the world constructor zeroes it (`0x100a39a8`).
  - **The 7.5 minute accumulator, `+0x69e4`, is in no chunk.** `LIMITS` is the 4 bytes at `+0x69e0`. Clear (`0x100af28e`) and the constructor zero it; Load never sets it.
  - **SKTIMER saves the five active flags and counters** (`0x1009ce60`, `0x1009cdd0`), **not its last tick** `+4`. A new SKTIMER starts at 0.
  - **The world clock is not saved.** `MAIN` carries the game seconds, which Load puts into the offset `+0x69d4`, so property 7 continues. The tick itself restarts from the world object's value: 0 after the constructor or Clear. That is why the buildings' `last` is 0 after a load (F1).
  - **After a load into a new world object** (the case when AnnoScene creates the world, `0x10002e40`; whether every load does so is OQ-135):
    - the monopoly body runs once on the first advance, so the table is recomputed from the loaded state. An unchanged owner keeps its saved time; a changed owner gets the current game seconds. The original's rule is therefore "once per session", not "once per game";
    - the 7.5 minute event's schedule restarts: the first one 450 000 ms after the load;
    - the script timers continue with their saved counters.
  - **On a world object that is cleared and re-initialised instead:** the 7.5 minute schedule restarts as well, but the monopoly accumulator keeps the previous game's value.
- **What the rebuild does:** it saves and hashes all of them: `ids` gets `event750_acc` and `monopoly.acc`, `timers_monopoly` the `last_tick`, `clock_rng` the clock (`docs/sim/state.md` §9.3), as F7 saves both kinds of timed events. A save and load never changes the outcome, which the multiplayer resync snapshot and the replay rely on.
- **Asked of the owner (2026-10-23, answered in the status line above):** exact save/load as the default with the original's load behaviour as an opt-in `rules` option, or the original's behaviour as the default for savegames. The world tick does not need to restart either way (F1 covers the building stamps).
- **How to resolve:** implement the opt-in option (S15, or the savegame-loading stage, with OQ-135) and test both readings.

## OQ-133: Script timer 0: a countdown that overshoots 0 (spec F5) (new, T9 S12 2026-10-23)
- **Status:** resolved 2026-10-23 by the owner: "Stay on the original bug with optional fix". The default replicates the wrap; `Rules::timer0_clamp` (off by default) is the fix. Implemented in the S12 fix-up.
- **Area:** simulation / script
- **What the original does:** timer 0 of SKTIMER counts down by the ticks of each advance and stops only when the subtraction gives exactly 0 (`0x1009cd51` `sub` / `jne`). A step that overshoots (the counter left is smaller than the step: this depends on the step sizes, and single-player steps follow the frame time, so it can happen in any game; with exact 100 ms steps and a counter that is a multiple of 50 ticks it does not) wraps the u32 counter to about 4.29 billion ticks, so the timer runs on for about 99 days of game time and does not fire.
- **What the rebuild does (since the owner's decision):** by default the original's wrap (the timer stops, with a `TimerExpired` UI event, only on an exact landing); with `Rules::timer0_clamp` the F5 fix (clamp at 0, stop, `TimerExpired`). Nothing reads the timers before the script engine is ported (O-16, OQ-054), so today the difference is invisible. (Before the decision the code had the fix as the default, `docs/sim/state.md` §13 F5 tagged "fix".)
- **Asked of the owner (2026-10-23, answered above):** the F5 fix or the original wrap as the default.

## OQ-134: The unit registry's pooled path: who uses the deferred list and the reserved slots (new, T21 2026-10-23; O-17)
- **Status:** open, RE (no stand-in needed: no figure the rebuild models takes this path)
- **Area:** simulation / figures
- **What we know (AnnoWelt.dll, `docs/re/annowelt.md` "Unit registry"):**
  - Registry slot `+0x38` (`0x10097560`) creates pooled objects. They live in the phase-A sector cells only, not in the vector: their record comes from the pool `+0x68`, and their property 0x23 is the world tick. They are removed through slot `+0x40` (`0x10097720`): at once, or with flag 0 onto the deferred list `+0x58`, which phase D empties through `0x10097770`.
  - Read as written, the deferred path has two hazards:
    - `0x10097720` appends a record without a membership test and without unlinking it from its sector cell; a second mark makes its links point to itself;
    - deleting the **last** deferred record makes `0x10097770` treat registry `+0x50` (the expiry list's tail word) as an empty sector cell and overwrite it.
  - Registry slot `+0x58` (`0x100981d0`) sets bits in a 65 536-bit bitmap at `+0x80`; the creation path `0x10097250` skips those slots.
- **Open:**
  - which classes are created through slot `+0x38` (call sites `0x10038375`, `0x1003943f`, `0x10039497`, `0x10097aa3`, `0x10097b66`, `0x10097d47`, …);
  - who marks them with flag 0, and whether the two hazards are ever reached;
  - who reserves slots, and when (a load-time mechanism is likely: the saved registry length, `MAIN`, OQ-135).
- **How to resolve:** read the callers above and the indirect callers of registry slots `+0x40` and `+0x58`. This is needed when the ambient animals and effects (O-17) are modelled.

## OQ-135: Which world object a savegame load runs on, and where the unit registry's state goes in a save (new, T21 2026-10-23; OQ-132)
- **Status:** open, RE
- **Area:** simulation / save
- **What we know:**
  - **The world's functions.** Load (`0x100ae270`) writes neither the monopoly accumulator, the 7.5 minute accumulator, the clock nor the timers' last tick (OQ-132). Init (world slot `+0x50`, `0x100aa910`) builds a new SKTIMER, unit registry and player table. Clear (`+0x1c0`, `0x100af240`) zeroes the clock and the 7.5 minute accumulator but not the monopoly accumulator, which only the world constructor `0x100a3980` zeroes.
  - **AnnoScene.** `0x10002e40` creates a new world instance (`CreateAnnoWeltInstance`, `0x10002ea6`) only while the scene's flag `+0x164` is 0; otherwise it re-initialises the world it has. `0x100029f0` takes the world from its caller and sets the flag.
  - **The registry.** `MAIN` carries the unit registry's vector length, and Load resizes the vector to it (`0x100980e0`). The registry's stamp `+0x20`, cursor `+0x22` and expiry list were not found in the world's chunks. A registry made by Init starts with all three at 0 and empty. Load hands a `SCHIFF` chunk to registry slot `+0x18` (`0x100987a0`, not read).
- **Open:**
  - whether a savegame load always runs on a new world object. That decides whether the monopoly table is recomputed after a load (OQ-132).
  - where the units are saved (likely inside the island or `SPIELER` chunks), and whether a unit waiting on the expiry list is saved and comes back on it.
- **How to resolve:**
  - read the callers of world slots `+0x78` (Load), `+0x50` (Init) and `+0x1c0` (Clear) in AnnoScene and AnnoFrame (`0x100584a8` calls Clear), and the unit save inside the island and player chunks;
  - or one run of the original under the T16 harness, reading world `+0xe8` before and after a load.

## OQ-140: What a drought does to the tiles and the cities (spec O-15) (new, T9 S13 2026-10-23)
- **Status:** open, RE (the machine runs; its effects are a seam that does nothing)
- **Area:** simulation / disasters
- **What we know (AnnoWelt.dll `0x1008aeb0`, read in S13; `docs/sim/state.md` §5.8):** every strip of the drought visits the chunks of one side of its ring, and in each chunk the eight tiles `table[step .. step + 7]` of the 64 in-chunk offsets at `0x100ca0b8`. Expanding: at step 0 the chunk record's flag bit 2 is set and the owners of four sample tiles join the area's city mask (ported: the mask is real since S13); each city of the samples then gets an AI message 0x11 (when its player has an AI object, player property 44) and a world event 0x17 at the chunk; every tile with an object type is tested, a type of kind 0xe2 (the kind is the PRODTYPE: 226 ROHSTWACHS) first taken as the next type (`id + 1`): when the type's class (slot `+0xac(0)`) is in 0x38..0x44 and island slot `+0x140(x, y, type)` returns 1, the tile's object id goes up by 2 with event 0xce. Retreating: the flag bit is cleared, and only a tile of kind 0xe3 (227 ROHSTDUERR) goes back (type `id - 1`, twice while the kind stays 0xe3) when island slot `+0x140` returns 0, with event 0xce.
- **Open:** what island slot `+0x140` = `0x100817c0` tests (a placement or fertility check?), which object types have the class 0x38..0x44 in `Anlagen.dat` (the kinds 0xe2 / 0xe3 are known: AnnoGame 0x10007d20 returns the PRODTYPE, so they are the `ROHSTWACHS` / `ROHSTDUERR` objects such as 712..715; a field becomes its dry variant and back), what the AI does with message 0x11, and what event 0x17 shows (an alert or a minimap mark, like fire's 0x1c).
- **What the rebuild does (stand-in):** `Seams::drought_tiles` is called once per strip with the strip (rectangle, ring, phase, step, direction), default none; so a drought spreads, waits and retreats on schedule but changes no tile, sends no message and posts no UI event. The growth of fields goes on as if there were no drought.
- **Why it matters:** this is the gameplay effect of the drought (crops dry up and recover); until it is ported a drought is invisible. Faithful default once read: the original's rule; no owner decision is expected unless the reading shows a defect.
- **How to resolve:** read `0x100817c0` and the type kinds and classes of the growing objects in `Anlagen.dat` (`tools/` corpus), then implement the seam's default body with a differential fixture (T15) of a drought over a field.

## OQ-141: Where a scenario's buildings get their city, and where the island's tile owners and number come from (new, T9 S14 2026-10-23; O-36)
- **Status:** the buildings and the tile owners **resolved 2026-10-23 (T23, D)**; the island number stays likely (`+0x40` not followed). The pairs that do not match are OQ-144, the city records left are OQ-145.
- **Answered (T23, AnnoWelt, `docs/re/annowelt.md` "Scenario cities"):** the buildings come from the city's `PROD/ENTRY` (`0x100264a0`): each entry's island tile resolves through island `+0x84` = `0x10083a90` to the `PROD2` item whose footprint holds it, and `Create` (`0x10024010`) builds that type at that origin, then the class `Load` reads the entry's bytes. The tile owners come from the city's `ID3` (`0x1002e709`–`0x1002e7c5` → island `+0x100` = `0x10085620`: 8 × 8 chunks, optional row mask, unconditional) plus the footprint claim after each building (`0x10026685`, neutral tiles only). Implemented in T23 (`docs/sim/state.md` §10 "As implemented in T23").
- **Area:** simulation / scenario loading
- **What we know (AnnoWelt.dll):**
  - The island record loader `0x10089130` reads `PROD2` as a block of 6-byte items and hands each item, with the flag `0x4000000`, to island slot `+0x78` = `0x10082040` (`0x1008957d`–`0x10089676`): the item is written into the tile layer chunk by chunk. That function's branch on the object's class (`0x10082909`, tested with `0x40000000`) is not taken for this flag, and no city lookup or building creation was seen among its direct calls (its indirect calls `+0x19c`, `+0x188`, `+0xf8` and island `+0x16c`, called for object kind `0xc6` at `0x10082652`–`0x10082667`, were not all followed). **Likely:** `PROD2` places tile objects only, and the live building objects of a scenario come from the city's own records (`STADT2/PROD`, O-36; the stream loader `0x100264a0` calls `Create(rec, -1, 0)` per record, `docs/sim/state.md` §10).
  - No island record is decoded as tile owners (`STAEDTE`, `KONTORID` and the rest are sizes only, OQ-024).
  - A scenario's `INSEL5` is read by the world reader `0x100a2ea0` (reached from `0x100ae270` at `0x100ae6cb`): the head at `0x100a2efd`, the rectangle (x, y, x + w, y + h) at `0x100a2f12`–`0x100a2f4d`, `number & 0xFFFF` looked up in the island table (`0x100a2f38`–`0x100a2f5c`); a missing island is made by world `+0x88` = `0x100a24d0(0, &rect, number)` through island `+0x1c4(&rect, number)` (`0x100a2623`), which snaps the rectangle down to multiples of 8 (`0x100a253e`–`0x100a2586`), and `0x100a19a0`–`0x100a19d4` stores it at `+0x6530 + 4 · slot` with slot = the low byte of island slot `+0x40`. That `+0x40` returns the number given to `+0x1c4` is not followed. A second `INSEL5` with a number already in the table has its records read into that island. (`0x100a1ff2`, cited here first, is in the island *file* loader `0x100a1da0`, which does not use the head's position or number; corrected by the S14 review.)
- **What the rebuild did (stage 1 stand-in, replaced in T23):** a `PROD2` item of a building type became a `BuildingWithoutCity` warning (8 810 in the corpus) and was not placed; every tile was neutral (`TileOwnersUndecoded`). Still: the island slot is the head's `number` (P: unique per scenario, at most 101). Stated deviations: a second `INSEL5` with a number in use is refused (the original merges its records into the first; no scenario does it), and an island position that is not a multiple of 8 stays as written with an `UnalignedIsland` warning (the original snaps it down; none in the corpus).
- **Why it matters:** the shipped scenarios' towns (houses, production, markets) do not exist in the rebuild until this is answered, so their economies do not run.
- **How to resolve:** decode `STADT2/PROD` (the record the city's building list is read from: `0x100264a0`'s caller and the class `Load` per building) and the tile-owner storage (the island's tile records as `0x10082040` and the city creation write them); then map `PROD` entries to `BuildingSpec` with their payloads and the owners to `owner_runs`. A differential fixture (T15) of a loaded scenario's building lists would confirm the order.

## OQ-142: Which placed item a tile holds when items overlap, and which tiles a multi-tile object covers (new, T9 S14 2026-10-23; OQ-024, O-53)
- **Status:** open, RE
- **Area:** simulation / scenario loading
- **What we know:** `GELAENDE` footprints overlap on many tiles and exact duplicate items occur (insel.md "Placed objects"); in the 50 scenarios the adapter meets 3 956 items on a tile that already holds another (top-left tiles) and 50 784 exact duplicates (50 996 since T23, which counts the 212 second copies of `PROD2` building items on the same origin as duplicates too). `0x10082040` iterates the 8 × 8 chunks of an item's footprint and writes tile records under conditions that were not read instruction by instruction.
- **What the rebuild does (stand-in):** one `TileObjectSpec` per item on its top-left tile; the first item on a tile stays (`ObjectTileTaken` / `DuplicateObject` warnings for the later ones); the other tiles of a footprint carry nothing. The sim reads tile objects for growth (fields are 1 × 1), so the stand-in does not change what runs today.
- **How to resolve:** read `0x10082040`'s tile writes (which fields of the 8-byte tile record, which tiles of the footprint, the order rule for an occupied tile) and model the tile layer's object field accordingly (O-53).

## OQ-143: The people number of native, god and gang players (types 14 and 17) (new, T9 S14 2026-10-23)
- **Status:** **mapped 2026-10-24 (T26)**: the adapter maps a `VOLK` name through the 14-name table (`volk_name_index`) to `PlayerSpec::volk`, with `flags_a0 |= 0x19` and colour 0 for indices 2..12; the 173 corpus `UndecodedPeople` go to 0 (a name not in the table still warns). `docs/sim/state.md` §10 "As implemented in T26". Resolved (T25, D) below.
- **Answered (T25, `docs/re/annowelt.md` "Scenario cities" (i)):** the reader asks the game object for name kind `0x1c` (AnnoGame `0x100033c0` → `0x10013d80`, table `0x10024c50`): `0 GOTT`, `1 SPIELER`, `2 MAUREN`, `3 BEDUINEN`, `4 MONGOLEN`, `5 AFRIKANER`, `6 AZTEKEN`, `7 ESKIMOS`, `8 INDIANER`, `9 SUEDSEE`, `10 HOEHLEN`, `11 PIRATEN`, `12 VENECIA`, `13 BANDE`; indices 14–19 are null and never match. Types 8/11/12 → people 1, 15 → 11, 16 → 12 (with `+0xa0 |= 0x19`, colour 0); every other type → the index, with the bits and colour 0 for indices 2–12. P: all 373 corpus names match; type 14 gets 2–9 with the bits, type 17 `GOTT` 0 / `BANDE` 13 without, type 2 (player 31) `SPIELER` 1 / `GOTT` 0 without and `MAUREN`/`BEDUINEN`/`AZTEKEN` 2/3/6 with the bits. The colour is already 0 for every player that gets the bits; the bits add `0x19` to 6 players whose `HEAD` lacks it.
- **Area:** simulation / players
- **What we know:** the `VOLK` reader (AnnoWelt `0x1001d657`–`0x1001d753`, switch `0x1001e8f4`) sets people 1 for types 8, 11, 12, 11 for 15 and 12 for 16; for the other types it takes the index of the `VOLK` name in a 20-name list (`docs/re/annoscene.md` §6), and for people 2–12 also sets `+0xA0` bits `0x19` and colour 0. The list itself is not traced. The reader matches the name against the list first (`0x1001d69e`–`0x1001d6f7`) and sets nothing at all when it does not match, for every type; so even the people of types 8/11/12/15/16 depend on the name being in the list (P: the names with those types are `SPIELER`, `PIRATEN`, `VENECIA`; the adapter takes them as matching).
- **What the rebuild does:** an `UndecodedPeople` warning per such player (173 in the corpus); the people number stays 1 and the bits and colour as `HEAD` gave them.
- **How to resolve:** dump the 20-name table the reader indexes and map the names of the corpus (`AFRIKANER`, `AZTEKEN`, … `GOTT`, `BANDE`) to their indices; then set people, the bits and the colour as the reader does.

## OQ-144: City entries and `PROD2` items that do not pair: monuments, a tile without an item, items without an entry (new, T23 2026-10-23; OQ-141)
- **Status:** the monuments **RE'd 2026-10-23 (T25, D)** but **not mapped in T26 (blocked, see OQ-166)**: creating them as the production-list buildings T25 (j) describes would, done as `ListLayout` data, reclassify the >192 tile objects (`ROHSTWACHS` 226, `ROHSTDUERR` 227) as buildings and move the goldens; `EntryWithoutBuildingItem` stays ~34. The items without an entry and the tile without an item stay open (`0x10082040`, OQ-142). **T31 (2026-10-26, `docs/re/monuments.md`):** those 34 entries are unnamed `INFRA_EVER` scenery (ids 3207 and 3312), not the earned type 2553, and scenario `Create` does not set the earned bit (player stage bit 30). Still not created.
- **Answered (T25, `docs/re/annowelt.md` "Scenario cities" (j)):** `Create` (`0x10024010`) builds a PRODTYPE above `0xa1` (here 289) as the base class (`0x100734c0`, `0x18` bytes, vtable `0x100c92b8`, `0x10024612`) and puts every PRODTYPE above 192 (and 1–32) into the production list (BuildingIndex `+0xd8`, `0x10025014`); the base `Load` (`0x10031840`) skips the entry's bytes; the footprint claim runs, the counter step does not. So each of the 34 `DENKMAL` entries creates an object in the production list and raises its `n`. A layout rule for these (a list for PRODTYPE > 192, data in `ListLayout`) is a decision of the mapping task.
- **Area:** simulation / scenario loading
- **What we know (P, the 50 `.sze`):** of the 8 561 `PROD/ENTRY` records, 34 sit on a `PROD2` item of PRODTYPE 289 (`DENKMAL`; ids 3207 in 27 entries and 3312 in 7), a type outside the layout's building blocks 1..192 (`docs/sim/state.md` §10 step 1: such a type is not a building here), and one sits on a tile that no `PROD2` item covers. The original's entry loop (D `0x100264a0`) skips an entry only when the tile's type lookup fails (`0x10026599`); a `DENKMAL` type is known, so `Create` (`0x10024010`) runs on it. `docs/sim/state.md` §10 step 1 notes that a PRODTYPE above 192 makes the original create a default-class object in the production list (which changes that list's `n`); whether these 34 entries take that path is not confirmed. Of the 8 810 `PROD2` items of building types, 212 are second copies of an equal item on the same origin (the adapter drops them as `DuplicateObject`) and 72 are named by no entry: in the original they stay tile-layer items without a building object (likely; nothing else in the city reader creates buildings).
- **What the rebuild does:** an entry without a building item → `EntryWithoutBuildingItem` (the message names the PRODTYPE of a `PROD2` item on the tile), skipped; an item without an entry → `BuildingItemWithoutEntry`, not placed (neither as a building nor as a tile object).
- **Why it matters:** monuments are part of a town's look and possibly of its status; if the original keeps them as city objects, our towns lack them, and a tile-layer item without a building that we drop leaves its tiles empty.
- **How to resolve:** read `Create`'s factory branch for a PRODTYPE above 192 (the class and the list it uses for 289–291) and the tile placement of a `PROD2` item without an entry (`0x10082040`, OQ-142); then either give the layout a list for monuments (data, `ListLayout`) or place them as tile objects.

## OQ-145: The `STADT2` records T23 does not map, the house and market records, and the context bit (new, T23 2026-10-23; O-36)
- **Status:** **narrowed again 2026-10-26 (T31):** `city+0x628` is the monument streak (`docs/re/monuments.md` §8). The other `STAT2` counters and `+0x654` stay open. **Narrowed 2026-10-24 (T26)**: `BAUMAT` and `VK`/`EK` are now mapped into `City` (the `HEAD2` slot counts are read, not kept) (state.md §10 "As implemented in T26"); the house population, the market number and the statistics are read but not kept (no state field; OQ-165, OQ-158); `STAT2`/`STST2`/`STAT` and the city `VOLK` are consumed with their own warning kinds. Left: the context bit, the `SLICE`/`CREW`/one-byte entry records, and the meanings below. Split off: OQ-155 (trade-list naming), OQ-156 (the capacity recompute), OQ-157 (the research sub-object), OQ-158 (the market counter), OQ-165 (the house population state). Narrowed 2026-10-23 (T25): the records are read (D, byte maps in `docs/formats/sze.md` "Cities").
- **Answered (T25, `docs/re/annowelt.md` "Scenario cities" (f)–(h)):** house `Load` (residents, need count, version, one satisfaction byte per need; a reset rule that draws from the world sequence, never taken in the corpus) and market `Load` (`KONTID`); `HEAD2` (all 64 bytes), `HEAD`, `BAUMAT` (`BuildGoods::setting`), `VK`/`EK` (the two trade lists, `GoodsSetting`), `STAT2` (time counters, three of them not restored), `STST2` (a raw block, likely the statistics history), `STAT` (skipped), the city `VOLK` (ignored). The switch call: building slot `+0xc8(output goods i, bit)`; the bit is stored unchanged and the running-cost change is booked (the T23 reading through `+0xac` was wrong). The counter step gives a market with `KONTID` 0 the island's next number. The early exit makes the player reader return 0 (the rest of the block is not read); the `Load`s read here always return 1.
- **Left (T25):** the context byte `+0x400`; the `SLICE` (278), `CREW` (251) and one-byte (579) entry records and their classes; what the `STAT2` time counters `+0x628`…`+0x64c` time and `+0x654`/`+0x656` count; city `+0x620` (property 1) and the player mask `+0x61c` (O-40); what the `STST2` block holds sample by sample.
- **Area:** simulation / scenario loading
- **What we know (D AnnoWelt, `docs/re/annowelt.md` "Scenario cities"):** each class `Load` passes its switch bit through slot `+0xac` of the object at building `+0x14` before slot `+0xc8` stores it (the adapter takes the bit itself: likely); the entry loop `0x100264a0` also runs an object-in-rect pass (`0x100265ec`–`0x10026662`), a counter step (`0x1002668b`–`0x100266f5`) and ends early on a failed `Create` or `Load` (`0x10026732`), none modelled. The city reader `0x1002e170` also takes `HEAD`, `STAT2`, `VOLK`, `STST2`, `STAT`, `BAUMAT`, `VK` and `EK` (in the corpus: `BAUMAT`, `VK`, `EK` in all 272 cities, `STAT2` + `STST2` in 193, `STAT` in 79); `HEAD2` sets more city fields than the capacity (`+0xd8`, `+0x140`, `+0x328`, `+0x32c`, `+0x5fc`…`+0x620`); the house `Load` `0x10076e60` and the market `Load` `0x1006be00` were not read, nor the other classes with bytes (167 `UndecodedBuildingRecord` warnings in the corpus, once per scenario and class). The `STADT2` reader drops the prefix position when bit 0 of the load context byte `+0x400` is set (`0x1001e2c4`–`0x1001e2fd`); the context comes from the scene loader and is not traced (likely clear: with it set every city would be looked up at (0, 0), and all 272 prefix positions lie on island tiles, P).
- **What the rebuild does:** each such record → `UnknownRecord` once per scenario and name (scope `cities`); a building record of an unmapped class → `UndecodedBuildingRecord`, the class's default stays; the prefix position is always used.
- **Why it matters:** `VK`/`EK` are likely the town's sell and buy settings and `BAUMAT` its build goods (names only), `STAT*` its statistics; the house record likely holds residents and supply; a shipped town starts without them.
- **How to resolve:** read each record's handler in `0x1002e170` (the switch after the name pushes) and the two `Load`s, then map them to `City::goods`, `City::build_goods`, `City::trade_lists` and the house payload as each becomes part of the sim.

## OQ-150: The order of the island templates a scenario's links are resolved from (new, T9 S14 stage 2 2026-10-23; O-35) — decided
- **Status:** decided 2026-10-23 (owner): `Sorted` stays, tested against the original later (T15); `Cached` reserved (rejected by `validate`)
- **Area:** simulation / scenario loading
- **What we know (AnnoScene.dll, `docs/re/annoscene.md` §5 step 1, read instruction by instruction):** the selection takes the links' candidates in list order, and which candidate a draw picks depends on that order. A **single-player** game reads the list from `Scenes\Islands\InselCache.txt`, which the first game on a machine writes from a directory scan (`0x10007c50`, `FindFirstFileA`), so the order is the file system's enumeration order (on NTFS alphabetical by the upper-cased name, Microsoft's `FindFirstFileA` documentation; on FAT the order the files were written). A **network** game ignores the cache and takes a list built into `AnnoScene.dll` (`0x10008187`–`0x100082ad`, chosen by the 7th argument of `CreateAnnoSceneInstance`, which the game start passes as "a network client exists", `AnnoFrame` `0x1002a3e8`–`0x1002a3f8`): 428 templates in bytewise order of `<Folder>/<UPPER-CASE NAME>`. Compared entry by entry with this installation (P): the built-in list is the scan's 429 templates in that order minus `Dschungel/D_080X080_0015_2BA_SUEDSEE.SCP`.
- **What the rebuild does (default):** `Rules::island_candidate_order = Sorted`: the scan of the game directory, sorted bytewise by the upper-cased path below `Scenes/Islands` (`/`-separated). That is the network list's order, the single-player order on NTFS, and the same on every machine, so a network game needs no cache exchange. `Cached` (the machine's own `InselCache.txt` order) is a reserved value that `Rules::validate` rejects.
- **Consequence:** with the same seed the rebuild picks what the original's network game would pick only if the candidate set is the built-in one; here it holds the one template more (the SUEDSEE island), which shifts the picks of dschungel 80 × 80 links. The single-player original on NTFS uses the same 429 in the same order. Neither original choice is reproducible across installations (a FAT drive, a modded folder), so no differential fixture can pin it.
- **Decision (owner, 2026-10-23):** `Sorted` over the game directory stays; it is tested against the original later (T15). The options were: keep `Sorted` (default), or (a) drop the templates the network list does not have (reading the list from `AnnoScene.dll` at run time, never committing it), or (b) implement `Cached` for single-player fidelity on odd file systems.

## OQ-151: What the link placement does beyond placing the template: ores on mountains, native settlements, treasures (new, T9 S14 stage 2 2026-10-23; O-37)
- **Status:** open, RE
- **Area:** simulation / scenario loading
- **What we know (AnnoScene.dll `0x10008490`, `docs/re/annoscene.md` §5 step 10):** after placing a template the placement collects the island's objects (island `+0x28`) whose slot `+0x84` returns 1..6 and slot `+0x78(4)` returns 0 and puts each assigned ore kind 0..6 on one of them with a draw (`draw mod count`, linear probe), giving it the type the resolver slot `+0x6c` returns for the id table at `0x1003AF24` (`0x67D`, `0x619`, `0x61A`, `0x61B`, 0, `0x61C`, `0x618`); the deposits in a 15 × 15 rectangle around each such object are updated through `0x1007c0d0`. Native settlements of the template get a city and a player name drawn from `NATIVE_STADT` / `NATIVE_SPIELER`; a treasure flag creates object `0x60E` (or `0x60F`, one more draw on climates 4..6) at a spot `0x10008cc0` scans for (one more draw).
- **What the rebuild does:** the island is placed; the ores become `LinkOresUnplaced` warnings (189 in the corpus) and no deposit is made, the template's `SPIELER` blocks `LinkTemplatePlayers` (33), the treasures `LinkTreasureUnplaced` (102). The draws are the unported load sites `LinkOrePlace`, `LinkNativeName`, `LinkTreasureKind`, `LinkTreasurePlace` (PRNG timeline version 2), so the cursor after a load is short of the original's by them.
- **How to resolve:** read the object class behind slots `+0x84`/`+0x78`/`+0x28` (mountains by the shape) and `0x1007c0d0` (what a deposit takes from its mountain: the goods of `[deposit+4]` slot `+0x80`, O-37), map the ids of `0x1003AF24` to goods, read the native setup and `0x10008cc0`; then port the draws with a timeline bump.

## OQ-152: What island property 11 (the raw-material mask a link island gets) governs (new, T9 S14 stage 2 2026-10-23)
- **Status:** open, RE
- **Area:** simulation / islands
- **What we know:** the placement sets island property 11 = `0xF009` | (1 << k for each raw-material kind k the selection marked) (`0x100085a2`–`0x100085cf`); the 20 kinds and the climate masks of the selection (`0x10009010`) are the values of the monopoly masks (`SimConfig::monopoly_climate_mask`, AnnoWelt `0x1009d2a0`), so the kinds are the 20 raw materials of the monopoly table. Who reads property 11, and what an INSEL5 island of a scenario has there, is not traced.
- **What the rebuild does:** the marks are in the resolution (`ResolvedLink::raw_marks`, printed by `anno-sim-replay scenario`) and a `LinkRawMaterials` warning per placed link (229 in the corpus); the sim has no island field for them.
- **How to resolve:** find the readers of island property 11 (the planting rules or the fertility check, e.g. what a farm may grow on the island) and where an INSEL5 island's value comes from; then add the field with a stream bump.

## OQ-153: A city on a link island (new, T9 S14 stage 2 2026-10-23)
- **Status:** open, low priority (no case in the corpus)
- **Area:** simulation / scenario loading
- **What we know:** the original places the link islands while it reads the `ERZE` record (`0x1000a25c`), before the state series of `SPIELER` blocks, so a `STADT2` there could name a tile of a link island. The rebuild resolves and places the links after `load_scenario` has read the whole file, so such a city finds no island and becomes `CityOffIsland` (and is skipped).
- **What the rebuild does:** as said; P: 0 `CityOffIsland` warnings in the 50 scenarios (every `STADT2` lies on an `INSEL5` island).
- **How to resolve:** if a scenario needs it, let `place_island_links` re-run the `STADT2` lookup for the cities that found no island.

## OQ-154: Does anything draw between the scene's HEAD and ERZE, and when does the world reset run? (new, T9 S14 stage 2 2026-10-23; O-35)
- **Status:** open, RE
- **Area:** simulation / PRNG timeline
- **What we know:** the original creates the world at `HEAD` and sets its cursor to the seed (world property 8, `docs/re/annoscene.md` §4); the island selection draws at `ERZE` (`0x1000a25c`). Between them the file holds `WARETYPE`, `SKTIMER`, `MONOPOL`/`MONOPOL2`, `LIMITS`, `COMPPROFIL2`, the header-series `SPIELER` blocks and the `INSEL5` islands, which go to the world's chunk reader (world slot `+0x78`); their readers were not read for draws. One vtable call at slot `+0xb4` right after the player `HEAD` reader (AnnoWelt `0x1001d538`) is on the player object, so probably not the world draw, but it is not resolved. The world reset `0x100af240` sets the cursor to 0; when it runs relative to a scene load is open (§4). The template load inside the placement (world slot `+0x88`) is not traced for draws either.
- **What the rebuild does:** the selection's draws start at `spec.seed` mod the table length (`resolve_scenario_links`), as if nothing drew between `HEAD` and `ERZE`.
- **How to resolve:** read the readers of those records and `0x1001d538`'s target for `+0xb4` calls; find the callers of `0x100af240` around a game start (AnnoFrame `0x10029100`).

## OQ-155: The two trade lists: which is sale and which purchase, and the entry field `+4` (new, T25 2026-10-23; O-14, OQ-145)
- **Status:** open (the naming is likely; `+4` needs RE). **Note (round w, T27b):** 39 shipped cities carry `HEAD2` trade-list slot counts other than the constructor defaults 4/6 (per T26's corpus); T26 did not keep them (no `City` field), and today the list length happens to equal the entries read. A `City::trade_list_slot_counts` field (or a per-list slot-count byte) comes with the trade stage, not before (owner, 2026-10-24 w): one stream bump, together with the trade stage's other fields.
- **Area:** simulation / trade
- **What we know (D AnnoWelt, `docs/re/annowelt.md` "Scenario cities" (g)):** `VK` fills the list at city `+0xdc` (8 entries, slot count `+0x140`, default 4) and sets bit 0 of the goods record's `+0xa`; `EK` fills `+0x44` (12 entries, count `+0xd8`, default 6) and clears it; city slot `+0x68` returns `+0x44` for 0 and `+0xdc` otherwise, so the bit is the list number. Entry: `+4` u16 (`VK`/`EK` `[0]`), `+6` goods, `+8` u32 amount (8.8, lowered to the capacity by `0x10028400`). The loop index is not checked against the list's 8 or 12 entries.
- **The question:** `VK` is *Verkauf* (sale) and `EK` *Einkauf* (purchase) by name, so the rebuild's `GoodsSetting::buy` (true for bit 0 = 1) names the `VK` list: is `buy` the wrong way round? What does `+4` hold (the price, as `docs/sim/state.md` calls it; P: 1–136 in the 42 entries with a value), and what do the trade routines do with `+4` and `+8`?
- **What the rebuild does:** `trade_lists[0]`/`[1]` and `GoodsSetting::buy` as in `docs/sim/state.md` §4.7; the scenario lists are not loaded yet.
- **How to resolve:** read the Kontor trade function that uses the lists (`0x100ac360` books trade sales and purchases, `population.md` §8) and the UI's labels for the two lists; then rename the field (same bit, no behaviour change) and map `[0]` to `price` or its real name.
- **Update 2026-11-16 (UI-PANELS-PREP, D, View.dll; docs/re/ui-warehouse-trade.md section 0 item 3):** the city panel's "Sell goods" page (page id 0xa3d) sends and reads list 1 (the `VK` list at city +0xdc), the "Buy goods" page (0xa3e) list 0 (`EK`, +0x44). So `GoodsSetting::buy` (true for list 1) names the **sell** list: the naming question is answered by the UI code; renaming the sim field is a sim-lane decision. The entry field +4 is the amount (u16 tons) and +6 the price, from the 0x73 command record (same spec, section 0 item 4).

## OQ-156: When the warehouse capacity and the trade slot counts are recomputed from the markets (new, T25 2026-10-23; OQ-145)
- **Status:** open, RE
- **Area:** simulation / scenario loading, Kontor
- **What we know (D AnnoWelt, `docs/re/annowelt.md` "Scenario cities" (g)):** city slot `+0xbc` (`0x10028400`) counts the buildings of the list selected by `0x21` (likely the market list) and takes the highest type byte `+0x23` among them; capacity = the u16 table at `0x100dcc84`, entry min(count, 124), << 8 (0, 50, 70, 90, 110, …, 900 t); stocks and trade amounts are lowered when it shrinks, and the slot counts become (EK, VK) = (6, 4), (8, 6) or (8, 8) for `+0x23` < 4, < 11, else. The Build path calls it after `Create` (`0x10027c5d`); the scenario path (`0x1002e170`, `0x100264a0`, `Create`) does not. P: `HEAD2 [0x24]` equals the table entry for the number of `KONTID` records in 259 of the 272 cities; the 13 others hold 60, 70, 100, 120 or 190 t for 2–16 markets.
- **The question:** is slot `+0xbc` called after a scenario or savegame load (then `HEAD2`'s capacity and slot counts would be overwritten for those 13 cities), and what is type byte `+0x23` (which Anlagen field, which types have which value)?
- **Why it matters:** a loaded town's warehouse capacity and number of trade slots.
- **How to resolve:** find the callers of `0x10028400` (direct and through the vtable slot) on the load path; read where AnnoGame fills type `+0x23` (the `HEAD` loader `0x10009334`–`0x100094cd`).

## OQ-157: The city sub-object `+0x320`: research topic, points and the libraries (new, T25 2026-10-23; OQ-145)
- **Status:** open, RE (the reading is likely)
- **Area:** simulation / research
- **What we know (D AnnoWelt, `docs/re/annowelt.md` "Scenario cities" (g)):** the sub-object (vtable `0x100c2edc`, constructor `0x10027460`) holds a signed byte `+4` (city `+0x324`, `HEAD2 [0]`), a tick stamp `+6`, `+8` (city `+0x328`, `HEAD2 [0x34]` << 8), `+0xc` (city `+0x32c`, `HEAD2 [0x36]` << 8) and the owner at `+0x10`. Every 250 ticks, while `+4` ≠ 0, it calls slot 0 `(+4, 0x100)` of the owner's player slot `+0xbc` object and clears `+4` when that object's slot 8 returns bit value 2. Its slot 0 (`0x10027280`) starts a topic: two values from the owner object's slot `+0x10`, the first handed to player slot `+0x68`, the second subtracted from `+8`. City `+0x32c` is recomputed from the city's `BIBLIOTHEK` buildings (`0x1002d2fd`–`0x1002d33b`). P: `HEAD2 [0]` = 17 and `[0x34]` = `[0x36]` = 25 in one city each.
- **The question:** is player slot `+0xbc` the research object (the `FORSCH` records), `+4` a research id (kind `0x38`), `+8` research points and `+0xc` the libraries' rate? What do slot 0's two values and player slot `+0x68` mean?
- **How to resolve:** read the player slot `+0xbc` object and its slots 0, 8 and `+0x10`, the function ending at `0x1002d345` and its caller, and player slot `+0x68`.

## OQ-158: The island's market counter (property `0x11`) and loaded `KONTID` numbers (new, T25 2026-10-23; OQ-145)
- **Status:** open, RE
- **Area:** simulation / scenario loading
- **What we know (D AnnoWelt, `docs/re/annowelt.md` "Scenario cities" (f)):** a market whose `KONTID` is 0 after its `Load` gets the island's property `0x11`, and the property is raised by one (entry loop `0x100266a5`–`0x100266f5`, Build path `0x10027c63`–`0x10027c9d`); a loaded non-zero number does not touch the counter. P: every market of the corpus has a non-zero number, unique on its island.
- **The question:** where does the island's property `0x11` come from on a load (an island record such as `KONTORID`, OQ-024, or 0)? If it starts below the loaded numbers, the next market built gets a number already in use: does anything key on `KONTID` (the city function around `0x1002893b` reads property `0xe` of the buildings in a rectangle)?
- **How to resolve:** read island property `0x11` in the island's property getter and setter and in the island record loader `0x10089130`; read the consumer at `0x1002893b`.

## OQ-160: Which tiles a cart and a carrier may enter: the walking layers (new, T24 2026-10-23; OQ-103, O-8)
- **Status:** **decided 2026-10-24 (owner): the walk rule comes from the original's code, analysed thoroughly to be 100 % sure (T30: the static decode and a check in the running original); the stand-in stays until T33 implements the decoded rule.** Was: open, RE; the road rule is the owner's to confirm (OQ-103) **T30b.8 (2026-10-25): the rule is consolidated in `state.md` §5.9, FINAL where D; open: the shore and river tiles' exact values, the finer-route validation; T33 implements it.**
- **Update 2026-10-25 (T30b.8, `docs/sim/state.md` §5.9 "The walk rule for T33, consolidated", `docs/re/transport.md` §3.4.16):** the walk rule is written as one rule: cells per island (`mapper[mask] | byte << 16`, P-run), the layer block's admission and cost bytes by code, start cells (code 7, score 0, key nibble from a 3x3 sub-cell flood), reached cells (came-from code `0x80 | dir`, four special expansions, straight / turn costs, first discovery decides, no relaxation), goals (bit 10, a nine-bit sub-cell mask, an arrival-ordered callback, answer 1 / 0 / stop), the disc closure at chunk fill, the open list's order (lowest u16 score, equal scores first-in first-out; D `0x1000d4e0`, `0x10006f70`, `0x10007540`), the grid origin (`0x10002b80`) and island mode 1 (`0x10091ffe`). The cart (layer 3) enters roads and building cells, not open ground; the carrier (layer 0) roads, open ground and buildings. Open: the shore and river tiles (`0x10081f51`), the finer-route validation (`0x100054ef..0x100055d5`), island slot `+0x12c`, the Wine comparison of an observed route (T30b.5–7).
- **Update 2026-10-25 (T30b.3n, `docs/re/transport.md` §3.4.13):** object placement writes the code from the type HEAD pair and a rotated 3x3-subcell WALKMASK slice (AnnoGame `0x1000940b..0x1000942b`; AnnoWelt `0x100825b7`, `0x100825d9`). The 0x1000 roads2527/2505 and 0x4000 road2520 all predict code0, mask0 on flat dry ground, admitted by both layers0/3. Reset code2/mask0 and water mask additions are decoded; complete coast/river post-load values stop at `0x10081f51`. No simulation rule changes; runtime confirmation remains T30b.3h2.
- **Update 2026-10-25 (T30b.3m, AnnoWelt, `docs/re/transport.md` §3.4.12):** entry meaning D: `0x1000dd20` is also slot +0x80 of Y's installed +4 vtable (`0x100c1564`, installer `0x10006375`), so it writes `[Y+0x434] = 0x100d1140 + layer*0x1c00` (`0x1000dd36`). Default expansion reads admission `L[code]` (`0x10006ab0`) and cost `L[0x400+code*8+dir]` (`0x10006ab9`, `0x10006fa7`); code comes from the tile byte, not the mapper. Setup `0x10002b80` also has this=Y+4: its +0x434 write sets the island Y+0x438, while `0x10002b98` sets mode Y+0x2044 from argument2. Disc pass `0x10003780` closes cells outside the rounded allowed area with code7; L[7]=0 in all layers. Start nibble comes from the subcell flood in `0x10003aa0`, ORed at `0x10003f73`. The historical 3k "not the fill" line below is superseded by §3.4.11–12. Tile kinds/road bytes remain T30b.3n and the Wine compare remains T30b.3h2; no stand-in changed.
- **Area:** simulation / transport
- **What we know (AnnoWelt, `docs/re/transport.md` §3, D):**
  - the figure's searcher takes the walking layer from the figure type's byte `+0xff` (`LOGIC[0x10]`, AnnoGame `0x1000faf0`);
  - the layer selects the table `0x100d1140 + 0x1c00 · layer` (engine `+0x430`);
  - the cells come from the island's tiles through island slot `+0x128` in mode 0, which reads a 9-bit mask per tile (likely the `WALKMASK` of the tile's object; every `ANLAGEN` entry has one, P 921 of 921).

  P: figure 220 (the market cart) has layer 3, the only one; 287 figure types have layer 0, among them the carrier 203 and the native cart 390.
- **Update 2026-10-25 (T30b.3k, `docs/re/transport.md` §3.4.9):** island slot `+0x128` is `0x10091fa0` on vtable `0x100cac2c` (D). Mode 0 still calls `0x1008ff70`. That builder is **not** the fill of the search's 4×4 chunk: `[Y + 4]` slot 0 is a stub, and the `+0x128` sites in `AnnoWelt.dll` write stack dests or the world lookup. The tile-record writer remains open (stop at `0x10087b90` / `0x100878d0`).
- **Update 2026-10-23 (T27, `docs/re/transport.md` §3.1; corrected after the round v review 2026-10-24):** D: the layer tables lie in initialised `.data`, `0x1c00` bytes per layer, five used (the sixth block is zero, P); the setters are `0x1000dd20` (`[engine+0x430]`) and `0x1000f010` (`[+0x1030]` of an object with another vtable); the base-relocation table has exactly these two absolute references to the tables and none into them, so a run-time write could only go through the stored pointers (not searched: "not written at run time" is **likely**). The cell a tile gives the search is `table[mask] | byte << 16` (`0x1008ff70`, loop `0x10090050`–`0x1009007b`, the u16 table `0x100c1af8`). P: the blocks hold 42–87 distinct byte values each, so their entries are not plain flags and the `0xff` counts (316 / 409 / 561 / 75 / 613) do not rank the layers. Still **open:** the meaning of an entry. The search functions `0x10003d90` / `0x10004890` do not read `+0x430`; the reader is `0x1000daf0` (vtable `0x100c18b0`; its twin `0x1000ed40`, vtable `0x100c1a30`): the next addresses (T30 step 2).
- **What the rebuild does (stand-in, `transport.cpp` `walk_rule`):**
  - layer `kRoadLayer` = 3 walks on road tiles only (a tile whose object type has the HEAD flag `0x4000`);
  - every other layer walks on tiles without a building (no object, or an object whose type has no building list) and on roads;
  - the home's footprint and the candidates' footprints may always be entered.

  A tile is a whole tile; the original's 3 × 3 sub-cells and the walk masks are not used.
- **Terrain (T27 step 7; corrected after the round v review):** the stand-in ignores water and rivers. **Rivers are in the sim state:** the islands' `FLUESSE` items are tile objects (D: `scenario_formats.cpp`, the GELAENDE/FLUESSE/PROD2 item loop; `scenario.cpp` writes each `TileObjectSpec` with `set_object` on its footprint's top-left tile only); their types (2701.., P per the review: 2701–2707, no road flag) have no list, so their `walk_class` is 0 and an open-land walker crosses them. Open sea carries no tile object, so the state cannot tell it from open land. T27 step 7 had read "water carries object 0 like open land" for both, which is false for rivers. **Owner decision 2026-10-24:** no stand-in river rule; T30 step 5 reads how the original treats the river tiles (which footprint cells, bridges), T33 implements it with the decoded walk rule. See OQ-170.
- **Update 2026-10-24 (T30, partial, `docs/re/transport.md` §3.2–§3.5):** D: the reader `0x1000daf0` builds a 16-byte stack buffer from two tables (`[this + 0x430]` the primary layer table, `[this + 0x434]` a secondary) indexed by two u16s of the cell (`cell[0]` from the mapped 9-bit mask, `cell[2]` from the byte at bits 8–15), then calls a vtable method `[edx + 0xec]` on object `[this + 0x858]` with the buffer. The yes/no decision lives in that method — the **next address to read**, OQ-175. The relocation table confirms the five blocks have **no absolute reference inside** them, so run-time writes (if any) go through the stored pointer (`[engine + 0x430]` / `[+0x1030]`). Named-road PRODTYPEs: STRASSE, RAMPE/LOW/HIGH, BRUECKE, PIER; 11 of 37 named roads carry `0x1000` instead of `0x4000`, every named-road WALKMASK is 12 zero bytes. T30 step 7(a) (memory compare after a scenario loads) and the vtable method of §3.3 settle the mask semantics.
- **How to resolve:** read the vtable method `[edx + 0xec]` on `[this + 0x858]` named in §3.3 (next address); then compare the five layer blocks with the running game's memory (step 7(a), needs the figure-position reader of T30b for the full step 7 check). Until then the layer value and the rule stay in `transport.cpp` (`kRoadLayer`).
- **T29's top-15 frontier type ids (the first tiles for T30 step 5 to check):** `S01_07_01` — type 0 (no object; empty tiles), 69 / 355 / 2 / 409 (prodtype 225, flags 0x29, walk_class 0; likely trees/decorations), 2527 "Dirt road" / 2507 "Cobblestone street" / 2526 "Dirt road" (prodtype 193, flags 0x1186, walk_class 0 under the stand-in; this is OQ-171), 2550 "Marketplace" (prodtype 291, walk_class 0), 540 "Citizen's house" / 807 "Sheep farm" / 811 "Grain farm" / 1005 "Weaving mill" / 801 "Forester's hut" / 1379 "University" (flags 0x84, walk_class 2 buildings). `single36` — type 0, then 3100–3109 (native tribe tile objects, walk_class 2) with 2 and 71 / 368 (prodtype 225 trees) and 503 / 509 "Pioneer house". The top 15 of each run cover the frontier a cart meets most often: open tiles, trees/decorations, "road-like" tiles the stand-in classifies non-road, and building footprints. See REPORTS.md T29 for the counts.

## OQ-161: How the original's search expands, and which nodes are goals (new, T24 2026-10-23; O-8)
- **Status:** **answered for the engine by T30b.3i–3o and T30b.8 (`state.md` §5.9); open: the finer-route validation's inner rules.**
- **Update 2026-10-25 (T30b.8):** the open list pops the lowest u16 score, equal scores first-in first-out (`transport.md` §3.4.16 (a), D); goals are tested when a bit-10 cell is popped, per goal sub-cell in an arrival-dependent order, and the goal tile is expanded unless the callback stops the search (`0x10003220`, §3.4.16 (d)); the stand-in's footprint goal and its "no diagonal past a blocked neighbour" rule are replaced by entrance sub-cell goals and the cells' own geometry (`state.md` §5.9 clauses 4, 5, 7).
- **Update 2026-10-25 (T30b.3o, AnnoWelt, `docs/re/transport.md` §3.4.14):** all four reached-cell expansions are decoded to their returns: current low-u16 groups shifted0/3/6/9 select outgoing keys; straight cost is the destination orthogonal byte, turn cost its diagonal byte minus outgoing orthogonal byte, with u16 score wrap. The combined table is §3.4.10. Helper `0x10007540..0x1000775e` marks/enqueues with that turn difference. Constraint `0x10008230..0x1000851d` clears one directed transition bit (or start-nibble key); unsupported code pairs return0. Producer `0x10004c90`, called by `0x10005750` at `0x100057b1`, stores the stride12 array at `0x100056e1` for fn1 AND `0x10004737`; the proposed `0x10005890` producer relationship is corrected. These supersede the 3m cost/mask stops below. Remaining: live confirmation, finer-route validation/reconstruction and full figure integration; OQ-161 stays open.
- **Update 2026-10-25 (T30b.3m, AnnoWelt, `docs/re/transport.md` §3.4.12):** default neighbour order up/down/left/right and layer cost bytes are D (`0x10006a40..0x10006f27`); came-from marks replace high-u16 bits0..9 with 0x86 up / 0x82 down / 0x80 left / 0x84 right (`0x10006ae5`, `0x10006cc8`, `0x10006fc4`). Their functions omit the step back to the parent (table §3.4.10 corrected). Start nibble = start-position connectivity to the four edges in a 3x3 flood (`0x10003aa0..0x10003d81`); reached cells use mapped geometry directly, shifted0/3/6/9 (`0x10007b2e`, `0x100077ae`, `0x10007ed6`, `0x100071f3`). Thus the special expansions differ in bit selection and turn costs too; their full cost algebra stays open (example subtraction `0x1000723d..0x10007253`). The pre-loop constraint mask comes from `0x10008230` (`0x100056d7`, stored `0x100056e1`); its exact bit semantics remain open here. Goal bit10 survives all marks; no purpose assigned to preserved bits11..15.
- **Area:** simulation / transport
- **What we know (D, `docs/re/transport.md` §3):**
  - the search runs over 4 × 4-cell blocks made on demand;
  - its callback is called on a goal node (`0x10003d90`), its best score starts at 0 every run (`0x10003dbf`), and it stops when the callback answers 0 (`0x10003210`);
  - the goals are the candidates' entrance points (`0x10072be0`);
  - the path is a list of `{direction, count}` pairs in thirds of a tile (`0x10005890`).

  The node expansion of an ordinary cell is D (`transport.md` §3.4.8, T30b.3j): four orthogonal neighbours (no diagonal in `0x10006a40`), order up / down / left / right; a neighbour is admitted if its low u16 has the direction mask and `table[code] & nibble_bit`; the step cost is a byte at `[table + code*8 + 0x400 + dir]` added to `[node + 0x18]`; enqueue is a `0x1c` node on the score tree at `[Y + 0x41c]`, not fn2. The former full-read stops for the four special expansions and disc fill are superseded by T30b.3o §3.4.14 and T30b.3m §3.4.12 respectively. Ties follow the tree insert of `0x1000d4e0` / `0x10006f70` (compare `+0x18`, `jae` / `jb`).
- **What the rebuild does (stand-in, `transport.cpp` `search`):** a Dijkstra over the area's tiles (the candidate square cut to the island, the disc of `disc_half_widths`, D):
  - costs 5 straight and 7 diagonal;
  - neighbours in the order of the segment builder's direction codes (`0x1002ff20`);
  - ties in insertion order;
  - no diagonal past a blocked orthogonal neighbour;
  - the starts are the home's footprint tiles;
  - the goals are the candidates' footprint tiles (not their entrance points);
  - a goal is scored once per search (its other tiles score the same under the strict `<`) and never walked through.

  The work per search is bounded by the area: at most `(2r + 2)²` tiles, `r` the home type's action radius (P: at most 24, so 2 500 tiles); measured on `single36`: carts read 909 tiles per search on average, at most 2 046; carriers at most 237.
- **Consequence:** with several candidates at different distances the original may score them in another order than the stand-in, and so pick another source when the early stop fires; the route's tiles and length can differ.
- **How to resolve:** read the expansion of the engine at world `+0x6aa8` (vtable `0x100c1424`) and the entrance goals; then replace the stand-in with a stream and timeline bump.

## OQ-162: The walk in integers instead of the original's x87 floats (new, T24 2026-10-23; D13) — owner
- **Status:** **decided 2026-10-24 (owner): the float walk; the model per ADR 0002.** T34 stage 1 (2026-10-27) recorded the x87 sequence in `docs/re/transport.md` §4 and the soft-float model in ADR 0002 (53-bit mantissa, nearest even, x87 exponent range, binary32 at each `fstp dword`). The integer walk stays until T34 stage 2. OQ-195 is the one open question that would change the mantissa width before that code is written. Was: open, owner decision (the default is the integer walk; no float may enter hashed state)
- **Area:** simulation / transport
- **What the original does (D, `docs/re/transport.md` §4):** a figure's time is `u16(t − stamp) · 0.2f` in x87 floats; the walk moves `time · speed` along f32 segments of `count / 3` tiles (diagonals × `1.41421354f`); the rest of the time after an action goes on to the next in the same call; the position is three floats.
- **What the rebuild does (`transport.cpp` `walk`, `figure_type_from_entry`):**
  - the speed is precomputed per figure type as `round(f32 · 0.2f · 2^24)` in double precision (2^-24 tile per tick; the cart 53 687, the carrier 40 265);
  - a route is a list of tile centres in Q24.8;
  - a diagonal tile is 23 726 566 / 2^24 long;
  - the progress is integer;
  - the time left after an arrival is carried at a tick's resolution (`dist / speed`, rounded down);
  - the load wait is `round(f32 · 500)` ticks.
- **Consequence:** a trip's length in ticks can differ from the original's by rounding (a tick per action or less for these speeds), and a figure walks tile centre to tile centre, not along the original's sub-cell path (OQ-161). The hash stays platform independent.
- **Decision for the owner:** keep the integer walk (default), or ask for a fixed-point model of the x87 sequence once differential fixtures (T15) show the difference matters.

## OQ-165: The house population into the state — residents, stocks and the reset rule (new, T26 2026-10-24; OQ-145)
- **Status:** **answered** (T32.1, 2026-10-25, `docs/re/population.md` §11): the original keeps **both** at run time (per-house `+0x2c` / stocks / `E`, and the city's per-group i32s at `+0x2f0+8g`). What it **saves** is the house record (integer residents + `s_j`). After a load it **rebuilds** `E` and stocks from that record and **patches** the city counters from each house `Load` (`0x10076e60`). City totals and house counts (`BuildingIndex +0x46` = `city+0x18a`) are not an independent save channel (`0x1002ebb0`–`0x1002f264` never reads them; city `VOLK` unused). Rebuild: house residents and per-need stocks (or the saved `s_j`) are **state**; city group totals and house counts are **derived** (may be cached like the original, rebuilt on load). `E` is runtime state that does not round-trip (`Load` sets `residents<<7`). Implementation still waits for T32.2 / T32.3 / P1. Owner 2026-10-24: maybe both — settled from the files as above.
- **Area:** simulation / scenario loading, population
- **What we know:** a `STADT2` house record (D AnnoWelt `0x10076e60`, `docs/re/annowelt.md` "Scenario cities" (f), `docs/re/population.md` §2/§5) carries `[1]` residents, `[2]` need count `n`, `[3]` version, and per need a satisfaction byte `s_j` (version 2) or the second byte of a pair (version 1); the stock is `trunc(Menge_j · s_j · residents · 128 / 1536)` with `Menge_j` from the group's `BGRUPPE` record, and a reset rule (group above pioneers and residents below half the lower group's `Wohnmax`) draws from the world sequence.
- **Why T26 could not map it:** a house building in the rebuild is the `Inert` payload (`building.hpp`), with no resident or stock field; the sim holds no `BGruppen` group data (`Menge`, `Wohnmax`, the need table — the population model is not ported (no stage in `state.md` §15 yet; PLAN M3 orders it after transport)); and T26's rule is **no new state field** (a field is a stream bump the transport stage owns). The reset rule also cannot be evaluated without `Wohnmax`, so it cannot even emit a per-house warning.
- **What the rebuild does (T26):** the house record is read and consumed (so it is not `UndecodedBuildingRecord`), its residents counted for the economy diagnostic (`LoadedScenario::houses`/`houses_with_residents`/`resident_sum`), and a `HouseRecordNotModelled` warning emitted once per scenario. The `s_j → stock` formula (`house_need_stock`), the version-0/1/2 decode (`house_satisfaction`) and the reset predicate (`house_reset_applies`) are implemented and unit-tested as pure functions for the population stage. **Nothing is drawn** (the corpus PRNG timeline does not move); `World::create` does not draw for a non-pioneer house either (no `SetGroup`).
- **Update 2026-10-28 (P1):** the house payload holds the residents (`residents_64`), `E` and the stocks; the group table (`Menge`, `Wohnmax`, the tables) is registry data; the record is applied on import (`house_need_stock`, `house_satisfaction`), the reset predicate is warned (`HouseResetNotApplied`, not applied, no draw: OQ-451). `HouseRecordNotModelled` is gone. Our own save is exact (the runtime form). The catch-up after a load: OQ-450; the i16/u16 wrap: OQ-452. City group totals stay derived (P3/P4).
- **How to resolve:** T32.3 wrote the DRAFT (`state.md` §4.7c). P1 gives the house payload residents and stocks (hashed state) and the group table its `Menge`/`Wohnmax`, applies the T26 formula and the reset (draw site `HouseLoadReset` = a `kPrngTimelineVersion` bump when first drawn) and re-records the goldens. City counters stay derived / rebuilt on load. The only remaining save-path gap is who *calls* house slot `+0x80` (OQ-185); the record itself is D.

## OQ-166: Monuments (PRODTYPE > 192) as buildings without moving the goldens (new, T26 2026-10-24; OQ-144)
- **Status:** open for the sim, narrowed by T31 (2026-10-26, `docs/re/monuments.md`). The owner's example is corrected: the earned monument is player stage bit 30 after 1 200 000 ticks (40 minutes) with 30-second samples under 30 percent unhappy, total residents at least 300, and stage bit 11 already set (`AnnoWelt` `0x1002a5e0`, `0x1002ae4c`). It is not 30 minutes of satisfaction. The 34 corpus entries are a different thing (unnamed `INFRA_EVER` scenery). Option 1, a scenario-adapter-only path for those entries, is still waiting and is now T31b. No `src/` change in T31. OQ-180, OQ-181 and OQ-182 are what's left of the award.
- **Area:** simulation / scenario loading
- **What we know:** T25 (j) read that the scenario `PROD/ENTRY` loader's `Create` (`0x10024010`) builds a PRODTYPE > 192 (e.g. `DENKMAL` 289) as a base-class object in the production list, even though the interactive Place skips Create for ≥ 193 (`class_for_prodtype`, `0x10027b32`: those are tile objects — roads, walls, monuments, rocks, water, ruins). So >192 is a building **only on the scenario-load path**, not in general.
- **Why T26 could not do it as "ListLayout data":** `list_for`/`class_for_prodtype` return "not a building" for ≥ 193, and several >192 PRODTYPEs are genuine tile objects (`ROHSTWACHS` 226, `ROHSTDUERR` 227) that the synthetic goldens place as growing objects. Making `list_for(>192)` return the production list reclassifies those as buildings and moves the goldens; extending/altering `block_to_list` or `default_list` changes a hashed layout field and moves **all** goldens. Both break T26's rule that only `scenario_corpus.txt` is re-recorded.
- **What the rebuild does (T26):** a `DENKMAL`/>192 entry stays `EntryWithoutBuildingItem` (the ~34 corpus monuments are not created).
- **How to resolve:** a scenario-adapter-only monument path — `create_building` accepting a forced list for an entry whose PRODTYPE is a monument (the base class, `Inert`, tick `None`, footprint claimed) — so the general building classification and the tile-object goldens are untouched; or model the monuments as tile objects. Either way the corpus `create_hash` of the files with monuments moves, so it is re-recorded in that commit.

## OQ-171: How many of the stand-in's "unreached" are the "road-like" tile objects without `kRoadFlag` (new, T29 2026-10-24; OQ-160)
- **Status:** answered for the named road types (T30b.3n, 2026-10-25; `transport.md` §3.4.13): HEAD[0x2f]/[0x30], not flags 0x1000/0x4000, derive the code (AnnoGame `0x1000940b..0x1000942b`, `0x100091f0`, `0x10007dc0`). Types2527/2505/2520 write code0 and object mask0 (AnnoWelt `0x100825b7`, `0x100825d9`): low0xfff, L3/L0 admission0xff and four orthogonal base costs10. Terrain additions remain conditional; the live-cell check and full transport rule still await T30b.3h2/T33. (T30b.8: carried into `state.md` §5.9 clause 1.)
- **Update 2026-10-25 (T30b.8):** the code a road writes (0) and its mask (0) are clause 1 of the consolidated rule; the stand-in's `0x4000` test is replaced by the layer block's admission of code 0 (layers 0 and 3: admitted, cost 10).
- **Live note (orchestrator 2026-10-25 ax, `transport.md` §3.4.15):** one road tile (type 2524) in a matched search chunk carried record code 0 and the open low word `0xfff`, as §3.4.13 predicts for every named road; the cart's actual use of such tiles is T30b.6.
- **Area:** simulation / transport
- **Why:** T29 ran 150 000 ticks of `S01_07_01` and `single36` with every `choose_source` call classified; the top-15 frontier type ids include three "road-like" tile objects — `2507` "Cobblestone street", `2526` "Dirt road", `2527` "Dirt road" (all `prodtype=193`, `flags=0x1186`, `walk_class=0` under the stand-in). Their aggregate frontier count in `S01_07_01` is ~30 000 of 138 000 non-empty counts: a cart's search sees them as blocked, although their names say road. Either the game's `kRoadFlag` has an extra bit the T27 derivation does not read, or these tiles are not road per the engine (then players must still make an actual road), or the walking-layer tables (T30 step 4) admit them under their own rule, not through `kRoadFlag`.
- **Update 2026-10-25 (T30b.3k, `docs/re/transport.md` §3.4.9):** **D, chain stopped before the road bits.** `[Y + 4]` slot 0 is the stub `0x100b4a20` (`mov eax, 1; ret`); it is not a world fill. `0x1008ff70` still builds `table[mask] | byte << 16` from the island tile record, but its dest in `AnnoWelt.dll` is a stack buffer (`0x10003220` / `0x10003aa0`), not the Y-class 4×4 chunk. Who writes bits 16–24 and 8–15 of that record is not `0x10087b90` / `0x100878d0`.
- **Update 2026-10-24 (T30 step 5, `docs/re/transport.md` §3.2):** D: of 37 named-road entries in `Anlagen.dat`, **26 carry `0x4000` (kRoadFlag) and 11 carry `0x1000` instead** (bits 12 and 14 never set together across the 921 entries). Ids `2505–2508` (STRASSE Cobblestone street), `2517, 2536–2537` (BRUECKE Stone/Wooden bridge), `2525–2528` (STRASSE Dirt road) have flags `0x1186`/`0x1386`. All 37 named-road WALKMASK records are 12 zero bytes, so named-road walkability is not stored per cell on the type: it must come from the HEAD `flags_word` and/or the walking-layer tables. (counts corrected in T30b.1; T30 wrote 36 and 10) **Open:** whether `0x1000` marks a tile walkable or not for layer 3 in the real rule (T30 step 2's vtable call `[edx + 0xec]` on `[this + 0x858]` is the decision point, §3.3; T30 step 7(a) is a cheaper decider — compare the five 7168-byte blocks in the running game's memory with the DLL image).
- **How to resolve:** T30 step 4 (the per-layer rule from the engine blocks and masks) and T30 step 5 (the tile side: which bits each tile kind writes); if the walking-layer admits them, T33 inherits the behaviour; if not, the frontier count is a measurement of a game mechanic rather than a bug.
- The tool `tools/anlagen_roads.py` reproduces the table (T30b.1).

## OQ-172: `edge` counts in the stand-in search of `S01_07_01` (new, T29 2026-10-24; OQ-160)
- **Status:** open, measurement observation
- **Area:** simulation / transport
- **Why:** 1 594 of the 13 592 `unreached` cart/carrier searches in `S01_07_01`'s 150 000-tick run ended with reached tiles on the search grid's border (`edge` = 11.7 % of `unreached`). An "area cut" where the home's radius-8 disc stops before the candidate's road reaches it is therefore a minority cause. In `single36` it is 304 / 556 (`edge` = 54 %), so the share depends on the scenario (smaller towns, more carts that *could* reach a goal if the area were wider).
- **How to resolve:** T30 steps 2–6 settle whether the original's search uses the same area shape (the radius table of `0x10002a60`), the same stop test, and the same corner rule; if yes, "area too small for this town" is a feature; if the original walks further, the stand-in's area is a defect.

## OQ-173: The `corner` share: 32 525 corner refusals in 13 592 unreached searches of `S01_07_01` (new, T29 2026-10-24; OQ-161)
- **Status:** open, measurement observation
- **Area:** simulation / transport
- **Why:** the stand-in's rule "no diagonal passes a blocked orthogonal neighbour" refuses ~2.4 steps per `unreached` search in `S01_07_01` (781 refusals over 556 unreached in `single36`, ~1.4 per search). The step itself is own design — T27 added it as the common guard against corner cutting around buildings; the original's rule is open (OQ-161). The share is high enough that a different rule (e.g. "the diagonal is allowed if either orthogonal is passable") would reach some of the frontier.
- **How to resolve:** T30 step 2 (the engine's expansion rule in `0x10003d90` / `0x10004890`); T33 inherits.

## OQ-174: Senders and goals without a road 4-neighbour: a per-scenario minority (new, T29 2026-10-24; OQ-103)
- **Status:** open, measurement observation
- **Area:** simulation / transport
- **Why:** `home_no_road` 1 669 / 39 161 (4.3 %) and `goal_no_road` 4 219 (per candidate per search) in `S01_07_01`'s run; `home_no_road` 3 270 / 17 059 (19 %) and `goal_no_road` 7 585 in `single36`. The owner's rule (OQ-103) says a sender needs a road to a market; the stand-in enforces nothing of the sort (a cart that leaves the home footprint tile goes straight to the first road in the area, which may be nowhere). The counts show the senders in the shipped scenarios are mostly road-connected, so a strict "road-at-the-entrance" rule from T30 step 4 would narrow unreached, not widen it, if it comes with the original's road-reaching rule.
- **How to resolve:** T30 steps 2 and 7 (the engine's rule and the owner's three clauses); T33 inherits.

## OQ-175: What the layer-table reader's vtable method decides, and what the secondary table (`[this + 0x434]`) is (new, T30 2026-10-24; OQ-160)
- **Status:** **answered** (orchestrator 2026-10-25 ax, live check in the Wine runner, `transport.md` §3.4.15; static readings §3.4.7–3.4.14): the search cell is the island tile record's 9-bit mask through the mapper `0x100c1af8` (low u16) plus the record's code byte (high u16), filled on first use from the island's records; 155 chunks matched uniquely with every cell's low word and code as predicted (fresh = the record's byte; reached = `7` / `0x80 | dir`), no other value seen; chunk coordinates are island-relative. The rule for a step is the layer block's admission byte and costs by that code with the mask's geometry bits. Left for the running original: a figure's observed route against the rule (T30b.5–7, after T33).
- **The loop (T30b.3i, 2026-10-25, D, `transport.md` §3.4.7):** fn1 (`0x10003d90`, slot `+0x84` of `0x100c14e4`) has `this = Y + 4`. At `0x1000474f` `edi` is that `this` (loaded at `0x100046cf` from the prologue save `[esp + 0x10]`). The open list lives at `[Y + 0x41c]`. Per node: bit 10 set → `0x10003220(this = Y + 4, node)`; bit 10 clear or that call non-zero → expand through `0x10004868` with `this = Y + 8`. The only `ret` (`0x10004867`) returns `[Y + 0x43d]`. Start nodes come from the one fn2 call at `0x10003e8d`, fed by the float array at `[Y + 0x4f8]`. The pre-loop also **sets** bit 10 on some cells (`or byte [cell + 3], 4` at `0x10004068` and `0x10004256`). Expansion `[this + 0x42c]` is `[Y + 0x434]` — the byte table T30b.3j reads.
- **Area:** simulation / transport, pathing
- **What we know (D, `docs/re/transport.md` §3.3):** the reader `0x1000daf0` builds a 16-byte stack buffer of 4 dwords from two tables (`[this + 0x430]` primary, `[this + 0x434]` secondary; indexed by two u16s `p[0]` and `p[2]` of the cell, read 8 bytes apart on each table) and calls the vtable method `[edx + 0xec]` on object `[this + 0x858]` with five arguments, `([this + 0x85c], 0, &buffer, cell + 4, 8)` (corrected by the orchestrator 2026-10-24 aa: the first version listed four and `this + 0x85c`). The function returns `ret 4`, so it has one argument (the cell pointer); it does not itself decide walkability.
- **The question:**
  - who writes the pointer at `[this + 0x434]`, and what does it point to (another walking-layer, a shot-mask table, or a different structure)? `xref.py` finds no write to `[reg + 0x434]` that fits this object type.
  - what does the vtable method `[edx + 0xec]` do with the two 8-byte spans from each table — compare them, mask them, bool-combine them?
- **How to resolve:** disassemble each vtable at `[reg + 0x858]`'s class whose +0xec is unique; the engine at world `+0x6aa8` (vtable `0x100c1424` / its +4 vtable `0x100c14e4`) is one candidate; the other is the twin engine (vtable `0x100c1a3c`, used by `0x1000ed40` / `0x1000f010`'s `[+0x1030]`). Also read who constructs an object with `[+0x858]` set — `0x1000ebb0` installs the primary / secondary vtables but reads `[eax+0x858]` from an argument on the stack, so the caller supplies that engine. Then compare the found method against the mode-0 cell builder (`0x1008ff70`) to see how `p[0]` (mapped mask) and `p[2]` (the byte) index the layer blocks together.
- **Update 2026-10-24 (T30 round y, `docs/re/transport.md` §3.6):** deeper RE after the owner asked for a thorough investigation. (a) The reader is a **family of at least three variants** with different `this` layouts: `0x1000daf0` (vtable `0x100c18b0`, sub-obj at `+0x858`), `0x1000ed40` (`0x100c1a30`, sub-obj at `+0x434`), `0x1000f9d0` (sub-obj at `+0x1030`, +0x40 pair-delta, `·8` index stride). The twin engine (`0x100c1a30`) is **embedded at `+0x23a4` of a larger outer engine** (constructor `0x10012079`), with the sub-object field written as `[outer + 0x27d8] = arg`. (b) The u16 table `0x100c1af8` has **33 distinct outputs over 512 inputs** (counted); the outputs are **byte offsets into the 0x1c00 layer block, not aligned to 8 or 16 bytes** (`0x6c`, `0x82`, `0xee` are odd offsets). `0xfff` dominates with 123 of 512 masks mapping to it, likely "blocked / default". (c) The layer block is addressed by that mapped **cell-type offset**, not by raw mask or by uniform entry size; real data density is ≈ 33 × 8 = 264 bytes of 8-byte spans per 7168-byte block. (d) The second u16 `p[2]` is the byte at bits 8–15 of the tile record's second dword (the neighbourhood or orientation code), handed as a parallel index into a secondary table. **Still open:** the body of `[edx + 0xec]` (the yes/no), and no direct write to `[reg + 0x858]` was found in the sweep (likely set by a later init call on the engine, not its constructor); the sub-object's class is still open. Of the 76 `call [reg + 0xec]` sites in `AnnoWelt.dll`, four match this family's push-pattern (`0x1000db4a`, `0x1000ed9a`, `0x1000fa33`, `0x1000faed`); the others look like unrelated virtuals.

**T30b.2 update (2026-10-24).** Constructor tracing: xref.py displacement `0x858` finds exactly one hit — `1000db27` (`mov ecx, [eax + 0x858]` in `0x1000daf0`), a read only, no writes. An E8 opcode sweep finds exactly one direct caller of the constructor: `0x100aabfd: call 0x1000eb40` (the real start; `0x1000ebb0` is mid-instruction). The constructor installs vtable `0x100c18b4` at `[this + 0]`, vtable `0x100c18b0` at `[this + 4]`, stores `[this + 0x85c] = eax` (caller stack value at `[esp + 0x14]`, beyond the 8 `ret` bytes), and stores `[this + 0x14] = edx` — it does **not** write `[this + 0x858]`. Vtable check: `0x100c18b0` slot +0 = `0x1000daf0` (the reader), `0x100c18b4` slot +0 = `0x100b4a20` (not the reader). Since `0x1000daf0` is slot +0 of `0x100c18b0` at offset `+4`, the reader's `this` = `original_this + 4`, so `[reader_this + 0x858] = [original_this + 0x85c]` = the constructor's `eax`, an untraceable caller-stack value statically. The vtable on `[reader_this + 0x858]` is unknown, so the method at `vtable + 0xec` cannot be read. Chain stops at caller `0x100aabfd` → constructor `0x1000eb40`. Next address: the value at `[original_this + 0x85c]` at runtime (Wine memory read, T30b.4). Only one caller exists, so there are no further callers to try.
- 



- **Orchestrator update (2026-10-25 ao, `docs/re/transport.md` §3.4.11):** **D.** `[Y + 8]` holds the one-slot vtable `0x100c14e0` (constructor `0x1000637c`), slot 0 = `0x10003780`; `0x100064b0` runs with `this = Y + 8` (fn1's `lea ebp, [eax + 4]` at `0x10003e7a`), so its fill call `0x10006694` reaches `0x10003780`, which builds the chunk's 4×4 rect and calls island slot `+0x128` with `(mode = [Y + 0x2044], [Y + 0x2040], &rect, dest = chunk, width = 4)`; mode 0 → `0x1008ff70` stores one 4-byte cell per tile at stride 4 (`0x1008ffcd`, `0x1009001a`, loop `0x10090050..0x1009007b`). Fill-time cell: bits 0–11 the mapped mask, 16–23 the tile byte, the rest 0. The expansion marks write `0x80 | dir` into the high u16's code (`0x10006ae5`, `0x10006cc8`, `0x10006fc4`): the special expansions are the came-from cases. Open: the writer of `[Y + 0x434]` (`0x10002b9e`), `[Y + 0x2044]`, the top nibble, the tile-record writer.

- **T30b.3l update (2026-10-25, `docs/re/transport.md` §3.4.10):** **D.** `0x10003220` (`this = Y + 4`) is the goal test: float position vs `[Y + 0x57c]`, island `+0x128`, callback; returns 0 or a byte. Special expansions omit one neighbour: `0x80` no right, `0x82` no up, `0x84` no left, `0x86` no down. Kind of those codes is likely only.
- **T30b.3j update (2026-10-25, `docs/re/transport.md` §3.4.8):** **D (the default expansion).** `0x10006a40` to its last `ret 4` at `0x10006f27` (`this = Y + 8`; `[this + 0x42c]` = `[Y + 0x434]`). Four orthogonal neighbours only. Each needs a direction mask on the neighbour's low u16 (`0x2111` up, `0x8444` down, `0x4888` left, `0x1222` right) and `table[code] & nibble_bit` (`dl` = `0x40` / `0x04` / `0x01` / `0x10` from bits 3/1/0/2 of the current cell's top nibble). Chunk edges use `0x1000b850` / `0x10017510`, not `0x100064b0`. Cost is a byte at `[table + code*8 + 0x400 + dir]`, not an immediate. Enqueue is `0x10007180` + `0x1000d4e0` or `0x10006f70`, not fn2; `[Y + 0x448]` is not written here. **Next:** T30b.3k (the fill) and T30b.3l (the four special expansions).
- **T30b.3i update (2026-10-25, `docs/re/transport.md` §3.4.7):** **D (the loop, `this`, the node).** fn1's `this` = `Y + 4`; `edi` at `0x1000474f` is that `this`; expansions run as `Y + 8`. Absolute offsets: sentinel `Y + 0x41c`, open count `Y + 0x424`, free list `Y + 0x428` / `Y + 0x42c` / count `Y + 0x430`, continue byte `Y + 0x43c`, return byte `Y + 0x43d`, best score `Y + 0x448`, first array `Y + 0x4f4` / `Y + 0x4f8`. Node is `0x1c` bytes (`+0` flag, `+4/+8/+0xc` tree/list, `+0x10` chunk, `+0x14/+0x16` x/y, `+0x18` score). One `ret`, return = `[Y + 0x43d]`. Pre-loop: one fn2 site (start nodes); two sites set bit 10. Next: T30b.3j (`0x10006a40` to its `ret`, byte table at `[Y + 0x434]`).

- **T30b.3h update (2026-10-24, `docs/re/transport.md` §3.4.5):** **D (static, chain complete; the array behind `[esi + 0x10]` is identified).** Read fn1's loop-control (`0x10004749..0x10004854`), fn2's prologue (`0x10004890..0x10004907`) and the fn1 → fn2 call site (`0x10003e74..0x10003e8d`); dumped `0x100064b0` to its first chunk-read; `xref.py --reloc` on `0x100064b0`. **Three joined facts:** (a) fn2 is called from fn1 with `(ecx = &Y + 4, arg0 = chunk_ptr, arg1 = x_mod_4, arg2 = y_mod_4)`; its last writes `[new_node + 0x10] = arg0, [new_node + 0x14] = arg1, [new_node + 0x16] = arg2` — so the pointer at `[esi + 0x10]` in fn1's loop is **arg0 of fn2 at the time the node was pushed**, i.e. the chunk pointer the search had for that cell. (b) `arg0` of fn2 is the return value of `0x100064b0(this = &Y + 4, x_aligned, y_aligned)` at the call site `0x10003e7f`. `0x100064b0` has **zero `.rdata` references** (not a vtable method) and six direct callers inside `AnnoWelt.dll`, all in class Y's code; it reads `[(Y+4) + 4]` and `[(Y+4) + 8]` as integer chunk-grid dimensions (not pointers), computes super-block index `(y_chunk/8)*16 + (x_chunk/8)` (hard-coded super-row stride `*16` = 16 super-blocks = 512 tiles wide — a no-hard-coded-limits item for the port, see §3.4.5), and returns the pointer at `[(Y+4) + 0x14 + superblock*4]`. (c) fn2's `(v & 0xfc07) | 7` writeback hits the `u16` at byte +2 of a 4-byte entry inside the returned chunk; fn1's test `test byte [ecx + edx*4 + 3], 4` reads **byte +3 bit 2 = bit 10 of that same `u16`**. Bit 10 is PRESERVED by every search-side mark (`0x10003780` and `0x10004890` both use the `0xfc07` mask that preserves bit 10; the `0x1000dd60` mask with `0x8007` is on a DIFFERENT chunk layout, the X-class 8×8 chunks of §3.3.1, so irrelevant here). **Leading hypothesis (close to D):** bit 10 of the sub-cell `u16` IS the walkability flag — set outside the search path (chunk-fill at scenario-load, or the world's chunk-fetch handlers `0x100abdb0` / `0x100a52d0`), preserved by the search's two mark writes, read by fn1 as the walkability yes/no gate. Each Y-class chunk is 4×4 tiles of 4 bytes each (64 bytes); the search's open/closed list is a circular doubly-linked list at `[Y + 0x418]` with nodes carrying `(chunk_ptr, x_mod_4, y_mod_4, u16_score)` at `(+0x10, +0x14, +0x16, +0x18)`. `0x10004784`'s `[edi + 0x438]` byte flag is at `world + 0x6ae0` — a search-engine state flag on class Y, not on the world; the §3.4.3 "near world pointer" characterization was off by the class Y offset. **OQ-175 moved from "narrowed" to "answered subject to Wine confirmation":** the static chain is complete end-to-end; a one-shot Wine break at `0x1000476e` to confirm bit 10 is set on walkable tiles and clear on blocked ones is the only remaining step. **Next addresses:** (1) a small Wine confirmation subtask (break at `0x1000476e`, snapshot `[esi+0x10]`, compare bit 10 on known walkable vs blocked tiles — maps directly to the existing Wine runner `tools/orig/`), and (2) **T30b.3g** (now relevant: who SETS bit 10 — the chunk-fill side, likely the world's chunk-fetch handlers `0x100abdb0` / `0x100a52d0` or scenario load from `Welt.dat`). The §3.4.4 "strongest candidate" from T30b.3f is confirmed by the structural read: the chunk-data interpretation (§3.4.3's option 1) holds.

- **T30b.3f update (2026-10-24, `docs/re/transport.md` §3.4.4):** D (deeper read of the three search-core functions). Full disassembly of `0x10003d90` (~2776 bytes, vtable method via `.rdata` `0x100c1568` = slot `+0x84` of the second interface vtable `0x100c14e4` on class Y), `0x10004890` (~480 bytes, called ONLY from inside `0x10003d90` at `0x10003e8d`; a static helper, not a vtable method), and `0x10005890` (~697 bytes, slot `+0xa4` of the primary vtable `0x100c1424` on class Y / `world + 0x6aa8`). Widened test-family grep across all three bodies (`test/cmp (byte|word) ptr`, `movzx`, `bt/btr/bts`, `and|or reg, imm`) finds **ONE** true byte-mask bit test in the entire 3850-byte trio: **`0x1000476e  test byte ptr [ecx + edx*4 + 3], 4`** inside `0x10003d90`, 91 % through the function. The surrounding loop walks a linked list of records with shape `(ptr at +0x10, u16 at +0x14, u16 at +0x16)`, combines the two u16s into `cx + dx*4` (consistent with a 4-wide sub-grid index), and tests bit 2 of the high byte of a 4-byte-stride entry in the array at `[record + 0x10]`. On "bit set" it calls a ~290-byte helper `0x10003220` and tests a byte flag at `[edi + 0x438]` on class Y (8 bytes past the known `[+0x430]` world pointer). **The strongest walkability-test candidate found yet — but the array at `[record + 0x10]` has NOT been identified**; it may be the chunk-data pointer (option 1 of §3.4.3), a type-property table, or something else. `0x10005890` is a clean miss (its only `cmp byte ptr [ebx], dl` is a backward byte-run compare inside a `dec/jl` string-match loop; the function is dominated by float-to-tile coordinate conversion via `fdiv [0x100c1138]; fisub [edi+0x4ec]; __ftol; idiv 3`, then dispatches via `call [eax + 0xac]`). `0x10004890` is a graph edge-helper (three `cmp byte ptr [reg], 0` sites are reads of a 0/1 visited flag at offset 0 of two neighbouring nodes, followed by `mov byte [eax], 1` / `mov byte [ecx], 1` writes). **No `movzx` + mask on a sub-cell `u16`, no `bt/btr/bts` anywhere in the trio.** OQ-175 **further narrowed, not closed.** Side note: §3.4.3 said vtable `0x100c1424` has "47 slots"; the raw dump has 48 code slots (indices 0..47) — §3.4.4 flags the correction. **Next address — T30b.3h (new, named round al 2026-10-24):** identify the array at `[esi + 0x10]` in the record list `0x10003d90` walks — (a) STATIC: find callers of `0x10003d90` via `[this+4][+0x84]` sweep on class Y across AnnoWelt and the game DLLs; or (b) RUN-TIME: Wine break-and-read at `0x1000476e` during a running cart search, dump `[esi+0x10]` and compare to the chunk-data layout `0x10003780` writes. **Fallback T30b.3g** (world chunk-fetch handlers `0x100abdb0` / `0x100a52d0`) stays READY.

- **T30b.3e update (2026-10-24, `docs/re/transport.md` §3.4.3):** D (vtable identified, installer found) + partial narrow. The search engine on `world + 0x6aa8` has vtable `0x100c1424`, 47 slots, installed by the big-class constructor `0x10006344` at `0x10006401` (`xref.py --reloc`). **The search engine IS class Y** (same object as T30b.3b's class Y, same constructor). Slot `+0xbc` is `0x10003780` — the chunk-cache mark function from §3.3.2 is DIRECTLY one of the search engine's methods. **A grep for `and reg, 7` / `test reg, 7` across all non-stub slots** finds two hits (`0x10010923` in slot `+0x6c`, `0x1000580a` in slot `+0x84`), both MSVC's signed `mod 8` for coordinates (not sub-cell bit tests). The three "search core" functions (`0x10003d90`, `0x10004890`, `0x10005890` = slot `+0xa4`) similarly show no `test word` / `and word` on the sub-cell u16 the mark function sets. **The simple sub-cell-bit-test theory did not pan out in this grep.** Leading alternative: the chunk-fetch handlers (`0x100abdb0` / `0x100a52d0` on the world) may filter cells by walkability BEFORE the mark function sees them, in which case bits 0..2 of the sub-cell are a "visited" tag used by the search for pruning, not a walkability flag. Next address: read `0x10005890`'s body in full and `0x10003d90`/`0x10004890` — or look at the chunk-fetch handlers. OQ-175 further narrowed; T30b.3f named.

- **T30b.4 update (2026-10-24, `docs/re/transport.md` §3.4.2):** **D (Wine run).** Memory-compared the five 7168-byte blocks at `annowelt_base + 0xd1140 + 0x1c00·L` to the DLL image on disk, in two passes: right after the new game (game-ms 1548) and after ≈ 10 game minutes (game-ms 601 792, +600 244 advanced). **All ten cells equal — every byte at every offset matches the DLL image.** The dead-data hypothesis is confirmed by direct run-time memory read: the walking-layer tables at `0x100d1140` are not written at run time, and §3.3–§3.3.2 already showed nothing reads the pointer `[X + 0x430]` as data. The walkability yes/no must live elsewhere; the remaining candidate is a reader that tests the **sub-cell bit layout** the three chunk-fetch readers (§3.3.1, §3.3.2) set with `(v & 0x8007 or 0xfc07) | 7`. T30b.3e (search engine on `world + 0x6aa8` vtable `0x100c1424`) is the next task.

- **T30b.3d update (2026-10-24, `docs/re/transport.md` §3.4.1):** D. Cross-module `tools/xref.py --reloc` sweep over the whole range `0x100d1140 .. 0x100d9d40` across all eight game DLLs (AnnoGame, AnnoScene, AnnoDisplay, AnnoFrame, CompLogic, CompLogicClassic, View, FileGame) returns **ZERO hits** in each. A code sweep for each of the five base addresses `0x100d1140 + 0x1c00·L` across the same DLLs is also ZERO. The only references to the layer-table base are the two inside `AnnoWelt.dll`'s setter and its twin (`0x1000dd32`, `0x1000f022`). **Leading hypothesis: the layer tables at `0x100d1140` are dead data in the shipped build.** The walkability yes/no is likely in the SUB-CELL BIT LAYOUT the three chunk-fetch readers (`0x1000daf0`, `0x10003780`, `0x100011c0`) set with `(v & 0x8007 or 0xfc07) | 7`, and in a reader that tests bits 0..2 somewhere in the search engine (`world + 0x6aa8` vtable `0x100c1424`, OQ-161). T30b.4 (memory compare at run time) decides it cheaply: if the blocks don't change, dead; if they do, trace the writer through the pointer.

- **T30b.3c update (2026-10-24, `docs/re/transport.md` §3.3.2 end):** D. Read `0x100011c0` to its `ret 4` at `0x1000123d`. The function reads `[ecx + 0x430]` and `[ecx + 0x434]` as **integer origin coordinates** (not object pointers): the add `0x100011e2  add edx, [ecx + 0x430]` combines `floor(p[0] / 3) + [ecx + 0x430]` as a tile coordinate (the `imul 0x55555556` is MSVC's signed divide-by-3). The round-af subagent catch about "two pointer-reads" was slightly loose: `0x100011c0`'s `[+0x430]` is a value, not a pointer. The function's VIRTUAL CALL is on `[ecx + 0x454]`, slot `+0x128`, with pushes `(6, p + 4, &buffer, 0, [ecx + 0x458])` — the SAME chunk-fetch call shape as `0x1000daf0` and `0x10003780`, with kind = 6 (not 8). `0x100011c0` is slot `+0` of vtable `0x100c129c`, the SECONDARY base vtable of **class W** (primary vtable `0x100c12a0`, constructor at ~`0x10002830`), yet another class in the same family as class X and class Y. Three readers now, three different classes, same chunk-fetch pattern; **none is the walkability yes/no**. Open: `[W + 0x458]` writer (likely world), and whether class W is a sub-component of the bigger class (ctor `0x10006344`).

- **T30b.3b update (2026-10-24, `docs/re/transport.md` §3.3.2):** D. Read `0x10003780` to its `ret`. Phase 1: it builds the same `(ox+x+4, ox+x, oy+y+4, oy+y)` 4-dword buffer as `0x1000daf0` and calls `[eax + 0x128]` on `[Y + 0x430]`; that method is **the world's vtable `0x100ccdd8` slot `+0x128` = `0x100a52d0`** (reads `[world + 0xec]` and `[world + 0x130 + chunk_idx]`), the same chunk-fetch family as `0x100abdb0` for a different kind code. **So `[Y + 0x430]` is a world pointer, not a layer table** (verified: dword at every `0x100d1140 + 0x1c00·L` block start is `0xffffffff`-ish image data, not a valid vtable). Phase 2: `0x10003780` then sweeps a rectangular range of sub-cells writing `(v & 0xfc07) | 7` into each — the **same reservation / claim pattern as `0x1000dd60`** with a wider preserved bit field. **Both family readers (`0x1000dd60` and `0x10003780`) are reservation marks, not walkability yes/no.** The walking-layer table at `0x100d1140 + 0x1c00·L` is **not consumed by any `AnnoWelt.dll` method** the T30/T30b sweeps found. Three places to look next: (1) the pathfinder's node expander on world `+0x6aa8` vtable `0x100c1424` (OQ-161), (2) the sub-cell bit semantics — bit 15 preserved by both marks, bits 10..14 preserved by the wider mark — read **`0x100011c0`** (the other `[reg + 0x430]` consumer, found by the subagent's sweep catch in round af), (3) a cross-module `xref.py --reloc` on `AnnoGame.dll` / `AnnoScene.dll` / `AnnoDisplay.dll` for `0x100d1140..0x100d9d40` to see if the layer tables are consumed outside `AnnoWelt.dll` at all. OQ-175 **narrowed, not closed**: the "yes/no" is somewhere in those three.

- **T30b.3 update (2026-10-24, `docs/re/transport.md` §3.3.1):** D. `0x1000dd60` (slot `+0x68` of `0x100c18b4`) does **not** consume the layer table `[X + 0x430]`: it is a position-based chunk cache / reservation. It converts the two float args to tile coords via `[X + 0x434]`/`[X + 0x438]` (origin) and the constant `0x100c15a8` (which is **`1.0f`**, not a tile-size as the orchestrator's note guessed), rejects out-of-window positions, finds or allocates a chunk, calls the block-fetch `0x1000daf0` (slot `+0` of the secondary vtable `0x100c18b0` at `[X + 4]`) to fill the chunk with 8 × 8 tile records, then **writes `(byte & 0x8007) | 7` into the sub-cell u16 at `chunk + 4 + (y_mod8*8 + x_mod8)*2`** and enqueues the mark on a list at `[X + 0x414..0x42c]`. The 47 slots of `0x100c18b4` were dumped and read for first instructions (table in §3.3.1): **none** of them dereferences `[X + 0x430]`. A whole-DLL sweep of `mov reg, [reg + 0x430]` finds four matches, of which the only register-load that treats the field as a pointer is `0x100037cb` inside `0x10003780` (slot `+0` of vtable `0x100c14e0`), a method of a **different class** whose constructor is `0x10006344` (vtables `[+4] = 0x100c14e4`, `[+8] = 0x100c14e0 → 0x100c14dc`, `[+0x2048] = 0x100c14dc`). That is the next address: `0x10003780` to its `ret`, then the virtual call `[eax + 0x128]` on the pointer at `[X + 0x430]`. OQ-175 stays **open** with these two addresses named.

**Orchestrator's update (2026-10-24 ae, `transport.md` §3.3 "Orchestrator's read after T30b.2"):** the chain does not stop. `[esp + 0x14]` at `0x1000eb91` is the constructor's second argument (three pushes are live), and the only caller, the world's `Init` at `0x100aabfd`, passes `esi` = **the world object**. The method is the world's vtable `0x100ccdd8` slot `+0xec` = `0x100abdb0`: a five-argument dispatcher on the kind code `[X + 0x860]` (9, 10, 11 → `0x100abd10`, `0x100abc60`, `0x100abaa0`) that copies an 8×8 block of a per-tile map layer into `arg + 4` and returns 1. **`0x1000daf0` is a block fetch, not a layer-table reader, and the method is not the yes/no.** The reader's `this` is `X + 4`, so its `[this + 0x430]` / `[this + 0x434]` are the window origin `[X + 0x434]` / `[X + 0x438]`, not tables. The layer table `[X + 0x430]` (setter `0x1000dd20`, slot `+0x80`) is consumed elsewhere in class X: the candidate is slot `+0x68` = `0x1000dd60`, a float-position test against the window (T30b.3). The question of this OQ is therefore reworded: **which class-X method reads `[X + 0x430]`, and how does it turn a tile's record and the table into yes/no.**

## OQ-176: What `eax` holds at constructor `0x1000eb40` (`0x1000eb91`) (new, T30b.2)
- **Status:** resolved (orchestrator, 2026-10-24 ae): the constructor's second argument, which its only caller (the world's `Init`, `0x100aabfd`: `push esi; push edi; call`) passes as `esi` = the world object; `[esp + 0x14]` is in the argument area because three pushes (`ebx`, `esi`, the `0x1c` of the allocation call) are live at `0x1000eb91`. `[X + 0x85c]` = the world.
- **Area:** simulation / transport, pathing
- **The question:** at `0x1000eb91` the constructor does `mov eax, [esp + 0x14]`, which reads beyond its 8 `ret` argument bytes into the caller's stack frame at `0x100aabfd`. This `eax` is stored at `[original_this + 0x85c]` = `[reader_this + 0x858]` and is therefore the sub-object pointer for the yes/no vtable call. Its value cannot be determined statically. Dynamic analysis (Wine memory read at the `0x100aabfd` call context, or memory-compare of the object after construction in T30b.4) would resolve it.

## OQ-177: The vtable on `[reader_this + 0x858]` and the yes/no method at `vtable + 0xec` (new, T30b.2)
- **Status:** resolved (orchestrator, 2026-10-24 ae): the world's vtable `0x100ccdd8`, slot `+0xec` = `0x100abdb0`, a map-block copy dispatcher (kinds 9 / 10 / 11), not the yes/no; see OQ-175's update and `transport.md` §3.3.
- **Area:** simulation / transport, pathing
- **The question:** once `eax_value` (= `[reader_this + 0x858]`) is known from OQ-176, what is the vtable at `[eax_value]`, and what method does `vtable + 0xec` point to? That method is the yes/no walkability decision (OQ-175). Candidate vtables to check: the twin engine's vtable `0x100c1a3c` and the world engine's `0x100c1424`/`0x100c14e4`, but the correct one depends on `eax_value`.

## OQ-178: Whether readers 2 and 3 are separate classes or `this` adjustments (new, T30b.2)
- **Status:** narrowed (orchestrator, 2026-10-24 ae): reader 2 (`0x1000ed40`) is the same block fetch on the world's `+0x6aac` object (constructor `0x10012030`, size `0x27e0`, the same field shape `0x424` lower); reader 3 (`0x1000f9d0`) fetches 64-byte rows for another kind. Which kind each object requests (the `arg + 2` of `0x1000db60`'s counterpart) is T30b.3's step 4.
- **Area:** simulation / transport, pathing
- **The question:** readers 2 (`0x1000ed40`, sub-object at `+0x434`, sub-arg at `+0x438`) and 3 (`0x1000f9d0`, sub-object at `+0x1030`, sub-args at `+0x2394`/`+0x2398`, `·8` stride, `+0x40` pair delta) have different argument patterns and `this` offsets from reader 1 (`+0x858`/`+0x85c`). Are they genuinely different classes with different vtables, or `this` adjustments of the same class? The shared `call [reg + 0xec]` pattern suggests a common base class; the vtable at `+0xec` on each sub-object's class determines whether the yes/no method is shared.

## OQ-170: Where the transport walk could learn water, river and mountain from (new, T27 2026-10-23; OQ-160, O-53)
- **Status:** narrowed, terrain/load chain open (T30b.3n, 2026-10-25; `transport.md` §3.4.13): reset writes code2/mask0 (`AnnoWelt 0x1008c821`); water pass can OR mask0x1ff (`0x10092c4d`), yielding mapper0 even though L0[2]=0xff. There is no universal all-layer-zero water/river admission code. Mixed coast and final river masks stop at the height sampler/global comparison `0x10081f51` and load order; river2701 contributes code4/mask0 before those terrain additions.
- **Area:** simulation / transport, terrain
- **Why:** the T27 stand-in walk rule (OQ-160) classifies a tile only by its object type's walk class (road, building, or nothing). River pieces are tile objects in the state (`FLUESSE`, OQ-160 "Terrain") but their types have no list and no road flag, so they count as open land and a carrier crosses them; open sea has no object at all, so the state cannot tell it from land. How often this changes a trip in the shipped scenarios was not measured.
- **The candidates for the information, in order of fidelity:**
  1. The original's own answer: the walking-layer cells (OQ-160): `table[mask] | byte << 16` per tile, looked up in the layer's block. How water, shore and mountain tiles come out there is **open** until the reader `0x1000daf0` is read (T30 steps 2 and 5).
  2. For rivers, the state already has the tile objects (`FLUESSE`, with the type's footprint); which of a piece's footprint cells block which layer is the original's rule (T30 step 5). For the sea and other terrain: the island tile record's terrain bits (`docs/re/islands.md`, the tile record's second dword), mapped to a sim terrain class.
  3. A derived per-tile terrain class in the sim state built at load from the island's `gfx`/`height` (a new field → a `kStateHashVersion` bump; only if 1 and 2 cannot be read).
- **What the rebuild does meanwhile:** nothing — the walk ignores terrain (stated in OQ-160); by the owner's decision of 2026-10-24 no stand-in rule is added; T33 implements what T30 reads.
- **How to resolve:** T30 steps 2 and 5, then T33; decide then whether a sim terrain field is still needed for the sea.

## OQ-180: Who sets stage bit 29, the triumphal arch (new, T31 2026-10-26)
- **Status:** open. OQ-180–184 were free on `main` at `631e206`; 180, 181 and 182 are used here. OQ-260 and OQ-270 were not used.
- **Area:** simulation / population
- **What we know:** the name table `AnnoGame` `0x10024bd0` puts `INFRA_STUFE_TRIUMPH` at slot 29 and `INFRA_STUFE_DENKMAL` at slot 30 (`docs/re/monuments.md` §3). Both `Stufe` counts are 65000 aristocrats, so the ordinary check `AnnoWelt` `0x10029610` can set either bit (`population.md` §7). The mood award `0x1002a5e0` ORs `0x40000000` (bit 30) into player property `0x21` and does not OR `0x20000000`. A sweep of `AnnoWelt` for that immediate did not find a defeat path. The help (`Triumphbogen.htm`) says the arch comes after totally defeating an enemy, only if the capital has reached Citizens, and that defeating a culture does not count.
- **How to resolve:** find the writer of bit 29 other than `0x10029610`. Next: the same immediate sweep in `AnnoScene.dll` and `AnnoGame.dll`, then the defeat path.

## OQ-181: What clears player stage bit 30, and whether property `0x21` is saved (new, T31 2026-10-26)
- **Status:** open.
- **Area:** simulation / population
- **What we know:** the award sets bit 30 and does not clear it (`0x1002ae4c`). The help says a reward building can be built once, and again when the requirement is met again. The streak dword `city+0x628` is restored from `STAT2`; the 30-second timer `+0x644` is not (`annowelt.md` (g)). Whether the player property itself is in a save was not read.
- **How to resolve:** a writer that clears bit 30 (an `and` with the complement of `0x40000000`, or a `btr`), and the player save of property `0x21`.

## OQ-182: The monument message, the build-menu test, and demolition (new, T31 2026-10-26)
- **Status:** open.
- **Area:** simulation / UI
- **What we know:** after the bit is set, `0x1002a5e0` calls virtual `+0xd0` on the object from `city+0x1c` slot `+0x18`, with `0x20` among the arguments (`0x1002ae17`–`0x1002ae2c`). That call was not followed. `INFRAMIN` is a byte at type `+0x23` (`AnnoGame` `0x100098fe`–`0x10009905`); who tests it against the stage mask was not found. Place skips `Create` for PRODTYPE ≥ 193 (`0x10027b32`). No score write was found in the award function. Flag word `0x0084` (bits 2 and 7) is unnamed.
- **How to resolve:** the function at that `+0xd0`, the readers of type `+0x23`, and the pickaxe path.

## OQ-185: Who calls house Save slot `+0x80` on a world save (new, T32.1 2026-10-25; OQ-165; T32.2 re-check)
- **Status:** open, narrowed (T32.5 S9a, `population.md` §15.7). The Save body is D. World save `0x100ae700`–`0x100ae7ea` has no `call [reg+0x80]`. `--reloc` of `0x10077130` is still `0x100c99d8` only. The list walk `0x10023470` is the city load path (`0x100264a0`), not the save. Next: player writer `0x1001e920` / city writer `0x1002ec00`.
- **Area:** simulation / save, population
- **Why:** T32.1 needs the original's save channel to classify house residents and stocks as state. The record layout is enough for that classification; the dispatcher that actually invokes slot `+0x80` is not named.
- **How to resolve:** T32.5 S9a (`population.md` §15.7) read world save `0x100ae700`–`0x100ae7ea`: no `call [reg+0x80]`. `--reloc` of `0x10077130` is still `0x100c99d8` only. The list walk `0x10023470` (`0x10023582` = element slot `+0x80`) is called only from city reader `0x100264a0` (load / Create). Next address: player writer `0x1001e920` and city writer `0x1002ec00` for a `call [reg+0x80]` whose `this` is a house (vtable `0x100c9958`).

## OQ-186: Who takes consumer goods from the city store (new, T32.2 2026-10-25)
- **Status:** **answered** (T32.3, 2026-10-25, `population.md` §13). The `take = 1` wrapper is **MarketStall** building slot `+0xac` = `0x100702f0` (ctor `0x10070730`, vtable `0x100c8fe0`, reloc of the method = `0x100c908c` only). PublicService `+0xac` = `0x1006b520` and School `+0xac` = `0x10070120` bill with `take = 0`. House and Market `+0xac` are the 3-arg stub `0x100a3950`. Nothing moves store → house in one step: stall billing **takes** from `CityStock`; house stocks are filled by delivery `+0xc0` = `0x10076610` (job `0x35` step C `0x10057d70`; cart/carrier unload is `0x10057bd0`). The house tick still never takes. Who *calls* stall `+0xac` is OQ-187 (**answered** T32.4).
- **Orchestrator detail (2026-10-25 bd, the same answer reached independently):** answered for the take (orchestrator 2026-10-25 bd, static, AnnoWelt): goods leave the city store through the **market stand** (`MARKTSTAND`, PRODTYPE 161). The three direct callers of the city billing slot `+0x88` (`0x1002dac0`) are each slot `+0xac` of a building class: **`0x100702f0`** pushes `take = 1` (`0x100702f9`) — vtable `0x100c8fe0`, installed by the constructor `0x10070730` (base `0x100734c0`), which the building factory `0x10024010` creates only in the case for PRODTYPE 161 (`0x10024324..0x10024347`; the factory switches on `PRODTYPE − 1`, `0x10024079`, table `0x1002528c` / `0x1002521c`); `0x1006b520` (`take = 0`, `0x1006b52e`; vtable `0x100c8588`, constructor `0x1006b550`, factory cases PRODTYPE 67/68 KAPELLE/KIRCHE and 69/70/78/79 BADEHAUS/THEATER/BIBLIOTHEK/PAVILLION) and `0x10070120` (`take = 0`; vtable `0x100c8ea0`, constructor `0x10070160`, PRODTYPE 72/73 SCHULE/HOCHSCHULE) bill without removing anything. This matches the manual (`game-mechanics.md` §3: inhabitants buy their needs at market stands, one stand per goods type). **T32.4 closed the remainder:** job `0x35` step B calls stall `+0xac`; step C calls house `+0xc0` (`population.md` §14, OQ-187).
- **Area:** simulation, population / market
- **Why:** T32.2 step 5 asked for "consumption from the city store" in the house tick. That take is not there. T32.3 / P1 must not subtract city stock inside the house update.
- **How to resolve:** answered for the class and for the caller (OQ-187).

## OQ-187: Who calls MarketStall billing slot `+0xac` (new, T32.3 2026-10-25; OQ-186)
- **Status:** **answered** (T32.4, 2026-10-25, `population.md` §14). Caller = job `0x35` (resident walker) step B arrival `0x10056480` at `0x100565fe` and `0x100566ad`. `this` = the building of city-query mask `0x21` at the step's tile; for type 161 MARKTSTAND that is vtable `0x100c8fe0` → `0x100702f0`, `take = 1`. Three stack args: goods, amount, third (figure-type related); the wrapper still hardcodes take. Reloc of `0x100702f0` remains `0x100c908c` only. `0x1005ac10` is a cart callback (`+0xa4`/`+0xc0`), not a stand caller. House delivery is step C `0x10057d70` (`home +0xc0`), not cart unload `0x10057bd0`.
- **Area:** simulation, population / market / figures
- **Why:** P5 (and G7's tax assert after stalls bill) needs the caller that supplies `(goods, amount, ·)` to the stall. P1–P4 do not call it.
- **How to resolve:** answered. Remainder: the third stack arg; PublicService `+0xa4` for infrastructure (OQ-102 Q3).

## OQ-200: File HEIGHT to the runtime water-test corner grid (T33.2, 2026-10-25)
- **Status:** open, water sub-step stopped as instructed.
- **D (AnnoWelt):** initialization0x1008fea0..0x1008feb2 then0x1008ff00..0x1008ff0e gives default threshold32; whole-tile closure0x10092b40..0x10092c94 compares the mean of four unsigned corners using width+1 stride. `transport.md` section3.4.13 records the chain.
- **Gap:** sim `Terrain::height` retains width*height file bytes. Establish how the original loader produces the width+1 runtime border before using it as four corners; OQ-060 is not enough to assume that mapping.
- **T33.2 deviation:** empty tiles code2/mask0, no water closure and no coast pass. Do not infer water from GFXID or invent a height threshold.
- **Separate placement stop, owner 2026-10-25:** closed by T33.4 F5 (2026-10-26). The object id stays on the origin tile. `TileObjectSpec::rotation` (insel item `id` bits 14–15, AnnoWelt `0x1008964e`) is applied at load by `write_walk_record`, which stores `walk_code` and `walk_mask` on every tile of the rotated footprint. Buildings are written afterwards and overwrite scenery. The search reads those columns. It no longer returns `supported = false` for a tile-only object. OQ-200 and OQ-170 are unchanged.

- **2026-11-13, FISHER-RE-1c (load-side mapping ANSWERED):** initializer `AnnoWelt.dll 0x1008c090`, allocation/zeroing `0x1008c18a`–`0x1008c1d3`, and HEIGHT setter `0x10084870`–`0x10084a2b` establish C(cx,cy)=F[cy*W+cx] for cx<W/cy<H; otherwise the logical right/bottom border is zero. Physical allocation includes one further zero padding row. There is no averaging/scale or neighbour copy at load. Serializer `0x10089e01`–`0x10089f51` reads current interior values into W*H HEIGHT blocks; borders are omitted and zero-initialized on reload. See [fisher.md §5](re/fisher.md#5-height-corner-grid-and-water-census-fisher-re-1c-2026-11-13). This answers the original fresh-load water-grid dependency, not external/editor setter reachability (OQ-610). The opt-in assertion that all2473 file tile11 placements are water instead fails2473/2473 (OQ-609); do not alter the decoded mapping to hide that finding.

## OQ-201: What a demolished or cleared footprint's walk record becomes (T33.4 F5, 2026-10-26)
- **Status:** stage 3 (T33.5, 2026-10-26, `transport.md` §3.4.17) read the tile. Island slot `+0x94` (`0x1008cad0`) indexes the tile record from the `(x, y)` it is given and calls `[island+0x1c]` slot `+0x70` with that record's u16 id. It does not search the city's building lists. A null return still jumps to `0x1002945c` and never calls island slot `+0x7c`. A non-null return, including a scenery or mountain type, reaches the clear. RemoveAt passes its own `(x, y)` and 0 (`0x100292d8..0x100292ef`); `0x1008ee70` then calls `0x10082c30` with those coordinates, so the id on that tile is the one cleared. Demolish mode 6 (AnnoFrame `0x10058f7a`) passes the command record's two u16. The city removal is city slot `+0x78` with no arguments (`0x10058f80`); when it returns 0, island `+0xfc` (`0x10086320`) calls RemoveAt with building `+6` and `+8`, the placement origin. A mine whose origin still holds a mountain id therefore clears the mountain. The sim keeps that as the default: `remove_building` clears the origin, and `demolish` clears the named tile. `Rules::removal_clear_tile` (off by default, F37) clears a tile that holds the building's id instead. The clear arm is unchanged (id 0, offset 0, rotation 0, anchor 0, code 2, mask 0, phase kept). The replacement arm (`0x10082e43..0x10082efc`) is not modelled. The non-building command path is still open, and the demolish branch that finds no building still uses the clear arm as a stand-in. Who is stored at `island+0x1c` remains the open in OQ-202; if it is the catalogue, slot `+0x70` is AnnoGame `0x100037e0`. The key is the tile id either way. Stage 1 had narrowed the write: a building's footprint is found from any of its tiles through byte 2, and each matching tile is either cleared (height and bits 25–31 kept — not the reset dword `0x1e000200`) or rewritten from a type selected by the high nibble of the byte grid at island `+0x18`. No saved pre-placement walk record was found in the range read.
- **Area:** simulation / transport, placement.
- **The question:** when the original demolishes a building or clears a tile object, does the footprint's walk record become the reset (code 2, mask 0), or the scenery that was on those tiles before the placement? `remove_building` and the clear-tile branch of `demolish` (`apply.cpp`) both reset. That is the behaviour already used for the object id.
- **What T33.5 stage 1 read.** `RemoveAt` `0x10028fd0` calls `[city+0x1c]` slot `+0x7c` (`0x1008ee70`) only when the building lookup is non-null, and that call passes a third argument 0, so `0x1008ee70` calls `0x10082c30`. The clear arm (`0x10082f00`) and the replacement arm (`0x10082e43..0x10082efc`) are the two writes. The range `0x100835f1..0x10083807` of `0x10082c30` was not read. The low-byte rewrite calls type slot `+0x68` = `0x10008f90`, which was not read. The byte grid at island `+0x18` was not identified, and its writer was not found. The non-building command path was not followed to a tile store: next addresses AnnoFrame `0x10058e11` (after the return of world slot `+0x8c` = `0x100a2660` is identified) and `0x1005913f` (the non-6 arm of `0x10058e90`).
- **What the clear-tile command could reach before T33.5, from the code, not from a guessed rotation.** This paragraph is the pre-F1 behaviour. `demolish` walks `cmd.tiles`. A tile off the island is `OutOfIsland`. A tile the city does not own is `TileNotOwned`. If `building_at` finds a building, `remove_building` resets that building's whole footprint, because a building stores its type and its rotation. Otherwise, if the tile holds no building and `object(idx) != 0`, only that clicked tile is reset (object 0, walk code 2, walk mask 0). The object id of a tile object is stored only on the origin tile (`build_island`). The other tiles of its footprint have object 0, so clicking one of them is `NoBuildingAtTile` and does not reset the walk record written there at load. The placement rotation is not kept in the tile state after load. A footprint with `width != height` cannot be named from the stored state without inventing that rotation. F5 does not add a rotation column and does not invent one. The question beside this OQ is whether those other tiles should be reset, and from which record, once the original's cleared-footprint write is known.

## OQ-202: Whether growth rewrites the tile's walk record (T33.4 F5, 2026-10-26)
- **Status:** answered (a) (T33.5 stage 1, 2026-10-26, `transport.md` §3.4.17). Growth `0x1008b5f0` writes byte 3 and, on the successor, increments the id word. It does not write byte 2 or the second dword, so the walk code and the mask stay as placement wrote them. The five calls on that path do not write them either, for the functions at the named slots: catalogue slot `+0x70` = `0x100037e0` (if island `+0x1c` has one of the four catalogue vtables), type slots `+0xe8` / `+0x80` / `+0x7c` = `0x1000a570` / `0x10007db0` / `0x10007da0`, and island slot `+0x188` = `0x1008f2d0` with kind `0xce`, which only increments a chunk-record byte. `island_tick.cpp` `grow_chunk` was not changed. The pointer store into island `+0x1c` and the store of the type pointer into the catalogue array were not read; a different vtable at island `+0x1c` would make the `+0x70` target a different function. Next address: the store to `[island+0x1c]`.
- **Area:** simulation / transport, growth.
- **What was compared.** `Anlagen.dat` through `TypeRegistry::build`. Every type `find_growing` returns (111 types; `has_prod` and `BuildingClass::GrowingItem`) against `find(id + 1)`, which is the object `grow` stores (`production.cpp`, object += 1, O-13). `walk_code` and `walk_mask` at rotations 0–3 and every footprint tile, and the footprint size. No pair differed in footprint size. 73 pairs matched. 38 did not. The samples below are rotation 0 unless a rotation changes the numbers.
- **The pairs that differ:**
  - mask, all four rotations the same: 112→113 (16 vs 186); 201→202, 203→204, 205→206, 207→208, 209→210, 211→212, 213→214, 215→216, 217→218, 219→220, 221→222, 223→224, 225→226, 256→257, 739→740 (0 vs 16); 242→243 (186 vs 16); 751→752 (16 vs 0); 715→716 and 719→720 (0 vs 325).
  - mask, the successor depends on rotation: 244→245, source 186 at every rotation, successor 18 / 24 / 144 / 48 at rotations 0 / 1 / 2 / 3.
  - code and mask, all four rotations the same: 258→259 (code 2 vs 4, mask 186 vs 0).
  - code only, all four rotations the same, 2 vs 3: 700→701, 704→705, 708→709, 712→713, 716→717, 720→721, 724→725, 728→729, 732→733, 736→737, 740→741, 744→745, 748→749, 752→753, 756→757.
  - successor id absent from the registry: 759→760.
- **The question:** when a growing item advances, does the original leave the walk record that placement wrote, or write the successor's code and mask? The successor's record still needs a rotation, and the tile state does not store one. F5 does not guess that rotation and does not tune the samples.

## OQ-203: What byte 3 bit 7 of the tile record means (T33.5 stage 1, 2026-10-26)
- **Status:** answered (T33.5 F1, 2026-10-26, `transport.md` §3.4.17). It is the 8×8 block-anchor flag. Placement sets it on the first footprint tile it writes in each world-aligned 8×8 block (`mov bl, 1` at `0x1008213b`; ordinary clear `0x100824c8`; overlay clear only after a written tile, `0x10082289`). A footprint whose edge is at most 8 therefore has at most four anchors.
- **Area:** simulation / tile record.
- **Readers.** The overlay path skips a first-dword write when the tile's id is non-zero, that type has HEAD flag `0x10`, and this bit is set (`0x10082208`). The same function tests it at `0x10082a0c` and, on a matching id and origin, sets second-dword bit 31 (`0x10082a46`). `0x10083bbd` tests it and compares the dx bits with `x` mod 8. A same-shaped skip and store, pointer at the record base, sit at `0x1008defe` / `0x1008df21`; that function's entry was not named. `0x1009b47f` is `test byte [esi+3], 0x80` choosing two virtual calls; the window does not show that `esi` is a tile record, so it is not claimed as a reader of this field. The out-record reader `0x10083a90` still masks the bit off.
- **What stage 1 had.** The stores were already read. The skip test was missed, and the cell was left open.

## OQ-204: What bits 29–31 of the tile record's second dword are (T33.5 stage 1, 2026-10-26)
- **Status:** open. Not marked unused: the clear arm keeps them.
- **Area:** simulation / tile record.
- **What was read.** Placement's ordinary path clears **bits 30–31 and keeps bit 29** (`and 0x3fffffff` at `0x100824a7`; corrected in MAP-ECON-1 E2.0, this line earlier said it clears all three); the overlay path does the same at `0x1008227b`. Bit 29 is answered: it is the harvest claim (`0x10087880` mode 0, `docs/re/forestry.md` §2.7); the question stays open for bits 30–31. The reset dword `0x1e000200` leaves them 0. The clear arm of `0x10082c30` keeps them (`0xfe0002ff` at `0x10082f05`). T33.5 F1 found one nonzero store: `or dword [record+4], 0x80000000` at `0x10082a46` sets bit 31 on an anchor tile whose id and byte-2 origin match the placement record, after compares with `0x45` and `0x46` (`0x1008299d`, `0x100829a6`) and a nonzero return from `[island+0x20]` slot `+0x74` with argument 5 (`0x100829b6`). No reader of the bit was found in that pass.
- **How to resolve:** bit 29 is resolved (`0x10087880`, `docs/re/forestry.md` §2.7). For bits 30–31: find any store of a nonzero value besides the bit-31 store at `0x10082a46`, and its readers.

## OQ-205: Who supplies the 4-bit field in bits 25–28, and who reads it (T33.5 stage 1, 2026-10-26)
- **Status:** open. The field itself is read: reset writes 15 (`0x1e000200` at `0x1008c80d..0x1008c821`), and `0x100854ca` replaces it when the current value is 15. The sim's name "owner" is not proved by this pass.
- **Area:** simulation / tile record.
- **What was read.** `0x100853b0..0x100854ca`. The new value is the low 4 bits of `cl` shifted by 25. `cl` comes from `[esp+0x20]` at `0x10085481`, and that stack slot was not traced to an argument. `0x10083a90` and the cell fill `0x1008ff70` do not read these bits.
- **How to resolve:** the instruction that writes `[esp+0x20]` in `0x100853b0`, then a test of mask `0x1e000000`.

## OQ-215: Three figure-class units with another layout (T30b.5, 2026-10-26)
- **Status:** open. Found by running; harmless for the reader, which leaves them out.
- **Area:** original harness / unit registry.
- **What was seen.** In a fresh Citizen game in the Wine runner, registry slots 1, 2 and 9 hold units whose vtable's class getter (slot `+0x14`) is `0x10031da0`, the figure class `0x1500`. But their figure-type pointer (`+0x14`) does not read, x is 0, z is 0.96 and the rate is about 1e-37 (`docs/re/transport.md` §3.5). So they share the class getter and not the layout.
- **How to resolve:** read their vtable values in the next Wine run (the reader's `vt` field before the type check), then find that vtable's installer and the factory code that builds it (`0x1009a110`).

## OQ-216: The market cart's action at rate 0.001 (T30b.6, 2026-10-26)
- **Status:** open. Found by running.
- **Area:** original harness / transport.
- **What was seen.** In the T30b.6 Wine run (`docs/re/transport.md` §3.7), every market cart (220) with a non-zero rate stood on its market's or warehouse's edge subcell with rate `0.001`. The start wait of §1.1 runs at `0.01` (`0x10035260`, `0x3c23d70a`). No cart left its building in five game minutes.
- **How to resolve:** find a store of `0x3a83126f` (0.001f) into figure `+0x40` (the rate) among the figure's action setters (§4, `0x10035260` and its siblings). Then repeat the run with a road-connected producer (T30b.7) and see whether the cart walks after that action.

## OQ-220: The three addon endless pages do not state the six levels (T36, 2026-10-26)

- **Status:** open.
- **Area:** scenario data / game setup.
- **What was read.** `AUFTRAGText_Endless_01.htm`, `_02.htm` and `_03.htm` in `Scenes/0011SingleEndlosAddon`, and the `AUFTRAGTEXT` record of `endless01.sze`, `endless02.sze` and `endless03.sze`, which names those files. The pages have no bullet list for island quantity, island size, ores, fertility, pirates or money. The heading inside `_03.htm` is Expertenmaske. `HEAD` was read (`docs/formats/endless-presets.md`): `prop2` is 0, 2 and 3, which is not a clean easy / medium / heavy scale (O-29), and `prop6` does not separate the pirate words.
- **Options:** (a) those three worlds are fixed scenarios, not the base slider levels; (b) the levels live in a field that was recorded and not equated, or in a `COMP` key that was not compared for the non-pirate parties.
- **How to resolve:** the owner picks (a), or a disassembly shows which field the menu reads for these three.

## OQ-221: A money bullet is not one human starting amount (T36, 2026-10-26)

- **Status:** open. `StartMoney` uses the four bullets. The amounts stay beside them.
- **Area:** scenario data / game setup.
- **What was read.** Human `HEAD+0x04` (`sze.md`) against the bullet on the nine base pages. "More than enough" is 500000 (`00` only). "Lots" is 50000 (`01`) and 45000 (`02`). "Sufficient" is 30000 (`03`, `04`, `05`). "Little" is 25000 (`06`) and 20000 (`07`, `08`). Addon human amounts, with no money bullet: 10000000, 300000, 23000.
- **Options:** (a) four enumerators, the four bullets, which is what `StartMoney` is; (b) one enumerator per distinct human amount (nine).
- **How to resolve:** the owner picks the menu's mapping, or a disassembly of the start-money control shows one amount per step.

## OQ-222: Pirate COMP TYP is not the three description words (T36, 2026-10-26)

- **Status:** open. `PirateLevel` is the three words.
- **Area:** scenario data / game setup.
- **What was read.** State-series `COMP` of every kind-15 party (`annoscene.md` §6, column 0). `00` and `endless01` have none. `TYP` is 2 on both "not very aggressive" pages (`01`, `02`), then 3 (`03`), 4 (`04`, `05`), 5 (`06`, `08`), 6 (`07`) on pages that all say "aggressive", 7 on `endless02`, and 2 plus 6 on `endless03`. `prop6` is 38 on the no-pirate page and on both "not very aggressive" pages.
- **Options:** (a) the page's three words are the level, which is what `PirateLevel` is; (b) `TYP` 0..7 is the level and the words are a coarser label.
- **How to resolve:** the owner picks (a) or (b), or a disassembly shows which value the pirate slider writes.

## OQ-230: Which `COMP TYP` a pirate level selects (T37, 2026-10-26)
- **Status:** open. The world generator does not set `TYP`. It only decides whether a kind-15 party exists (`docs/sim/world-scaling.md` §10).
- **Area:** simulation / world generator / AI parameters.
- **What was read.** The eight `0010SingleEndlos` presets that have a pirate each have one kind-15 player, no ship and no city. Their `COMP` strings were split on NUL. `KAMPFTYP` is 0 on all eight. `TYP` is 2 on `01_1024_easy_256` and `02_1024_easy_128` (the two whose description level is "not very aggressive"), and 3, 4, 4, 5, 6, 5 on `03`, `04`, `05`, `06`, `07`, `08` (all "aggressive"). `docs/re/annoscene.md` §11.6 reads `TYP` as a time-interval parameter of the computer class. Easyentry has no kind-15 player. The three addon files are authored parties, not this preset pattern (`endless02` has `TYP` 7; `endless03` has two pirates, `TYP` 2 and 6).
- **How to resolve:** W7 / T38, whether the pirate class reads the same `TYP` parameter as the computer class, and which of 3, 4, 5, 6 the single "aggressive" level should use. Not a map-geometry question.

## OQ-231: `endless02.sze` `ERZE` bytes are 205 with no links (T37, 2026-10-26)
- **Status:** open. Not used by the generator. Recorded so 205 is not taken as a deposit budget.
- **Area:** formats / scenarios.
- **What was read.** `Scenes/0011SingleEndlosAddon/endless02.sze` has an empty `INSELLNK` list, so island selection returns at AnnoScene `0x10009562` before the ore distribution. The `ERZE` record's six consumed kind bytes are each 205 (0xCD), and the special-count byte is 0. `ROHSTOFF` and `SCHATZ` are 0. The file has 30 authored `INSEL5` islands, including one 400×400, and a `BERGWERK2` chunk of 30 records (6432 bytes). No eligible `Scenes/Islands` template is 400×400 (`tools/world_measure.py inventory`).
- **How to resolve:** the `BERGWERK2` layout, which is OQ-024, read from this file's 30 records. Until that lands, 205 stays unread.

## OQ-240: Which function calls the AI on each advance (T38, 2026-10-26)
- **Status:** answered (T40, 2026-10-26). `docs/re/complogic.md` §4. `Advance` `AnnoWelt.dll` `0x100ae0f5` calls holder slot `+0x24` (`0x1009c4d0`) with the world tick. That function calls manager slot `+0x14` once, when holder `+0x94` is not null. Holder slot `+0x18` (`0x1009c740`) only returns `+0x94`.
- **Area:** simulation / AI.
- **What was read.** `AnnoWelt.dll` `0x100ae040..0x100ae134`, `0x1009c4d0..0x1009c5e1`, `0x1009c740..0x1009c746`. `CompLogic.dll` `0x1003d880..0x1003d8d0`. The load path and the factory stay as T38 read them, with the property-9 gate added in §2.
- **Left open:** what the nine kind slots write (OQ-271), the manager loop's return (OQ-270), and calls on the object at world `+0x110` (OQ-272).

## OQ-241: Which CompLogic `call [reg+0xb4]` sites are the world PRNG (T38, narrowed T44, corrected T44 F1, 2026-10-27)
- **Status:** narrowed. Not closed. `docs/re/complogic.md` §5.
- **Area:** simulation / AI / determinism.
- **What was read.** 43 instructions in `CompLogic.dll` and 39 in `CompLogicClassic.dll`, each one a real instruction. World slot `+0xb4` is `AnnoWelt.dll` `0x100a1740` (`ret`, no stack argument). `0x100692d0` and Classic `0x10066248` are the world, and `0x1000e809` / `0x1000d029` call that function and discard `eax` by a later full write. T44 F1: after three pushes in `0x10021610`, `[esp+0x14]` is argument 2. The factory `0x1003de49..0x1003de4b` pushes the mask, the world (`[manager+0x20]`) and manager `+0x24`, with `this` = `object+4`, so the world is stored at `[object+4]` (`0x1002161f`) and manager `+0x24` at `[object+8]` (`0x10021621`). `0x100011d3`, `0x10002622` and `0x100217eb` call `0x100a1740`. The classification of the first and third as `AnnoGame.dll` `0x100023a0` is withdrawn. Eight of the eleven unmasked calls push three arguments and are not `0x100a1740`. A mask is not evidence of the receiver. `mov al, 1` does not by itself discard the return (OQ-291).
- **How to resolve:** OQ-290 for the remaining masked sites. T46 read the two upper-bit pushes as bytes (`docs/re/complogic.md` §9). The live store of field `+0x4c` is OQ-310. No gameplay name until that producer is proved.

## OQ-250: Which UDP port the LAN session binds (T39, 2026-10-26)
- **Status:** open. No default is set in ADR 0003.
- **Area:** network.
- **What was checked.** `docs/re/tick-loop.md` §4–§5 records the socket thread, the 100 ms `select` timeout, keep-alives and the turn period. It does not record a port number. No other number was invented for the bind.
- **How to resolve:** the owner picks `net.port`. Until it is set, the host refuses to open a socket (ADR 0003 §5).

## OQ-251: Root-hash time and snapshot size on S01_07_01 (T39, 2026-10-26)
- **Status:** closed (T41, 2026-10-26). ADR 0003 stays Proposed until the owner approves it.
- **Area:** network / budgets.
- **What was measured.** `anno-sim-replay measure` after 30 000 ticks, 50 repetitions, on `Scenes\0100Kampagne01\S01_07_01.sze`. Every chunk was still dirty (`dirty_chunks_unprepared` 6480 of 6480): `state_hash()` median 7920 µs, p95 8591 µs. After `prepare_hash`: median 342 µs, p95 438 µs. `save()` is 11 474 169 bytes. The same command on `endless02.sze` and `03_1024_med_256.sze` is in ADR 0003 §13. The earlier 13 ms create time was not a hash.
- **How to resolve:** done. The numbers are §13.

## OQ-280: Snapshot transfer against the 60 s turn buffer (T41 F1, 2026-10-27)
- **Status:** narrowed (T43, 2026-10-27). ADR 0003 stays Proposed. The recommendation is recorded. The owner still approves the ADR.
- **Area:** network / budgets.
- **What is known.** A fragment carries 1188 save bytes. The measured saves need 9 659, 17 130 and 10 865 fragments (`S01_07_01` 11 474 169 bytes, `endless02` 20 349 454, `03_1024_med_256` 12 906 633). `fragment_max` 4096 admits 4 866 048 bytes, so those snapshots are not transferable at that cap. The proposed cap is 17 130 fragments, 20 350 440 bytes. In an ideal full window of 32 fragments, `endless02` takes 80.3 s at 150 ms RTT and 160.6 s if 150 ms is one-way delay. `turn_buffer` holds 600 turns, 60 s. A live join does not pause the table. §7 stores a snapshot every 10 minutes and does not send it. The T43 model (`tools/snapshot_catchup.py`) keeps those fluid figures and adds a discrete clock: `endless02` completes in 160 650 ms with no loss at a 300 ms round trip. Seed 1 at 2% data loss transfers `endless02` in 198 750 ms and the replayed cursor meets the host at 220 830 ms on turn 2 208. The same seed meets the host for `03_1024_med_256` at 141 160 ms on turn 1 411. One 1 188-byte fragment meets the host at 160 ms on turn 1. The reserved admission bound is a separate number. The allocation total is 96 948 576 bytes, which includes each joiner's received-turn backlog (9 830 400) and the channel-0 flight window (4 416). A 599-turn-old `endless02` save is inside the rolling log at the ask and is not a join success; the rolling join refuses it because the tail expires during the transfer. Transfer slots and the tail are global across generations. The 2% rows drop data only. Those are model results. OQ-281 and OQ-282 are narrowed by T45: this host's `World::load` and `run_turn` times, and three encoded workloads, are in ADR 0003 §13. The defaults are unchanged. Other machines and real-play turn sizes are still open. T47 (2026-10-27) keeps that fluid equality as the optimistic comparison. The proposed readiness boundary is the receivable prefix in ADR 0003 §8.6: turn 1, produced at 100 ms, arrives at 250 ms on a 150 ms one-way link, and the one-fragment join enables input at 1160 ms on turn 10 while the host is on turn 11. The three measured saves reach that boundary inside the existing caps. The table is not paused. OQ-320 is the unmodeled shared link.
- **Recommendation.** A fresh `World::save()` at the ask, turn index `S`, first replayed turn `S+1`, and a pin of every later turn until the joiner reaches the host or a cap trips. The 60 s log stays the short-outage buffer. The periodic image is not the join payload. A mismatch may pause, and the image it sends is taken after the pause, so that tail is empty. A rolling log alone refuses `endless02` at the acceptance round trip. Pausing the table for a join is not offered: it fails the no-pause requirement on its own. When a cap trips, only the joiner is refused or restarted. The table is not paused, and a turn another running pin still needs is not evicted. Round bt: `Table.advance` enforces the tail count, the tail bytes and each joiner's own deadline before the new turn is retained. When an older generation makes the union overflow, that generation's running joiners restart and every younger pin that still fits stays. T47: "reaches the host" in the sentence above is the fluid comparison. The proposed boundary is the receivable prefix, and input waits for the next hash. The pin still ends only that joiner when a cap trips.
- **Still for the owner.** The proposed defaults: `tail_turns_max` 4096, `catchup_ms` 600000, `concurrent_transfers` 2, `snapshot_age_ms` 60000, `loss_scale` 2, and `resend_ms` 300 on the 300 ms round-trip case (the LAN default stays 50). OQ-281 and OQ-282 are narrowed, and their defaults are still for the owner. OQ-283 through OQ-289 were not used.
- **How to resolve:** the owner accepts or changes those defaults by approving ADR 0003. Until then the ADR stays Proposed and no `net` code is written.

## OQ-281: Joiner load time and replay rate (T43, 2026-10-27)
- **Status:** narrowed (T45, 2026-10-27). The defaults stay `load_ms` 0 and `replay_turns_per_s` 100. ADR 0003 stays Proposed.
- **Area:** network / budgets.
- **What was needed.** The wall time of `World::load` on the three measured saves, and how many `run_turn` calls a joiner can apply per second while the host keeps playing at 10 turns/s.
- **What was measured.** `anno-sim-replay join` on this host (AMD Ryzen 7 9800X3D, 8 cores, 16 logical processors, MSVC 19.51 Release), stream 114, age 30 000 ticks. `World::load` of the in-memory save, 20 samples after 2 warm-up loads: the ceil of the median is 27 ms, 47 ms and 28 ms for `S01_07_01`, `endless02` and `03_1024_med_256`. `run_turn` is 10 steps of 10 game ms, 150 samples. The scripted sequence rates are 1 317, 1 915 and 4 245 turns/s. The slowest measured turn is 2 278 µs on the empty `endless02` workload, 438 turns/s. `proposed_budgets()` was not edited. A labeled `replace()` of each pair still admits, and the admission turn gap is unchanged. The numbers and the paths are ADR 0003 §13.
- **What remains open.** Other machines. The owner has not replaced the two defaults. This is not an end-to-end join time. A8 stays the fluid comparison. A14 is the causal clock and is not a measured network. A12 stays data-only on the 2% rows.
- **How to resolve:** the owner keeps or replaces the two defaults when approving ADR 0003. A slower machine would be another labeled row, not a silent edit of the defaults.

## OQ-282: Bytes charged for one retained turn (T43, 2026-10-27)
- **Status:** narrowed (T45, 2026-10-27). `turn_store_cap` stays 1200. ADR 0003 stays Proposed.
- **Area:** network / budgets.
- **What was needed.** The distribution of turn payload sizes during play, so the pin's byte charge is a measured size rather than a cap.
- **What was measured.** The same three runs. The empty command stream is 0 bytes. That is not the ADR empty datagram of 16 bytes. One scripted `SetSpeed` is 16 bytes on every turn, and all 30 were accepted. A synthetic burst of 76 accepted `SetSpeed` records is 1 216 bytes, over the 1200 cap. The `std::vector` capacity of that burst was 1 228 bytes on this MSVC build. That capacity is not the payload. No packet format was added. Detail is ADR 0003 §13.
- **What remains open.** The distribution of encoded turn sizes during play. The cap is not a measured play size, and the burst shows it is not a universal bound.
- **How to resolve:** a recorded play session's encoded turn sizes. Until then the allocation bound keeps 1200.

## OQ-195: Whether DirectDraw changes the x87 control word (T34 stage 1, 2026-10-27)
- **Status:** open. ADR 0002 uses the word the game's own startup writes (53-bit mantissa, rounding left unchanged). Stage 2 does not treat a 24-bit mantissa as the model while this is open.
- **Area:** simulation / the float walk.
- **What was needed:** the mantissa precision and the rounding mode while `0x10057ae0` and its callees run.
- **What was checked.** `1503Startup.exe` `0x004021b2` (pointer in `.data` at `0x0040ec44`) calls `0x0040330d`, which calls `_controlfp` with new value `0x10000` and mask `0x30000`. The translator at `0x00405943` maps that to a 53-bit mantissa and does not write the rounding field. `fldcw` is at `0x00405869`. AnnoWelt's copy is `0x100b5f30` → `0x100b6e12` → `fldcw` at `0x100ba3ed`. `_fpreset` (`0x00405887`, `fninit` then the same setter) has no relative call and no relocation. An aligned sweep found no `fldcw` in the walk ranges (`docs/re/transport.md` §4.1). AnnoDisplay's two `SetCooperativeLevel` calls pass flags `8` (`0x1002c03e`) and `8` or `0x13` (`0x1000ca62`, `0x1000caa0`, call at `0x1000cafb`). Neither includes `DDSCL_FPUSETUP` (`0x1000`) or `DDSCL_FPUPRESERVE` (`0x2000`). No game module pushes an immediate that combines those bits with a cooperative-level constant. `IDirect3D7::CreateDevice` at `0x1002c0fb` takes three pointers and no numeric flag. `DDRAW.dll` itself was not disassembled: the system copy on this host is not the 2002 library.
- **Options:** (a) the word stays 53-bit, nearest even, which is ADR 0002; (b) the DirectDraw of that era sets a 24-bit mantissa when neither FPU flag is present, and the mantissa width in ADR 0002 changes before stage 2.
- **How to resolve:** a recorded control word from the sim thread after the display is created, or a disassembly of the DirectDraw build the game shipped with. Not a guess from the current Windows `ddraw.dll`.

## OQ-196: The height `0x10084e10` leaves on the x87 stack (T34 stage 1, 2026-10-27)
- **Status:** open. The walk's use of the value is read. The occupied-tile formula is not.
- **Area:** simulation / the float walk.
- **What was needed:** the value island slot `+0xa4` returns, because the piece installer divides `(that − height) / time` and stores the binary32 to the height velocity.
- **What was checked.** `0x10084e10`–`0x10085050` (ret 8). The empty-tile arm, taken when the tile's object is null or its kind is `0xe1` or `0x141`, returns +0.0 (`fld` of a dword set to the integer 0 at `0x10084f6e`, returned at `0x10085045`). The other arm returns at `0x10084f2d` by adding a stack value to whatever slot `+0x9c` of the tile object left in st0. That arm also loads the table at `0x100e2d90` and calls `0x100b5390`. Neither return stores to binary32 before `ret`. Trip time does not read the result (`docs/re/transport.md` §4.6).
- **Options:** (a) stage 2 takes the returned register as an input of the walk test and leaves the formula unread; (b) a later reading reduces the occupied-tile arm to operations, including whether st0 is still wider than binary32 at the `ret`.
- **How to resolve:** (b) if a bit-exact height is required. (a) is enough for the arithmetic tests in ADR 0002.

## OQ-290: Which AI class owns each remaining `call [reg+0xb4]` (T44, corrected T44 F1, 2026-10-27)
- **Status:** open. OQ-292..299 were not used.
- **Area:** simulation / AI / determinism.
- **What was read.** Both stores write the world at `[object+4]`. `0x10021e38` writes manager `+0x20`. `0x1002161f` writes the same field; `0x10021621` writes manager `+0x24` at `[object+8]`. A later `call [reg+0xb4]` on `[object+4]` is `0x100a1740`. T44 F1 moves `0x100011d3`, `0x10002622` and `0x100217eb` to that function. The masked sites in `docs/re/complogic.md` §5 other than those three load `[reg+4]`, `[reg]`, or a further field, and the register was not walked to either writer.
- **How to resolve:** at each open row, the function's `this` walked to `0x10021e20` or `0x10021610`, or to a different writer. Not a guess from the mask.

## OQ-291: What object the 3-argument `+0xb4` calls, and who reads the upper bits after `mov al, 1` (T44, corrected T44 F1, 2026-10-27)
- **Status:** narrowed (T46, 2026-10-27). The two pushes have callees and the first reads are bytes. The live store of field `+0x4c` is OQ-310. OQ-292..309 were not used. OQ-311..319 were not used.
- **Area:** simulation / AI.
- **What was read.** `0x1002e3f3` calls slot `+0xb4` on the return of slot `+0xf8`, and that call's `this` is `[reg+0x4c]` at `0x1001c726` / `0x1001c831`. `0x10034471` is a 0-argument call on `[this]` of the same `+0x4c` pointer (`0x10010f53`) and pushes the result into slot `+0x7c`. The other 3-argument sites in §5 are the `+0xf8` return or an unread stack slot. None of them is `0x100a1740`. The writer of `+0x4c` was not read, and `0x100aae00` (world slot `+0xf8`, `ret 4`) was not reduced to the vtable of its return.
- **T44 F1, the return.** `mov al, 1` at `0x1002e3f9`, `0x1002e502`, `0x1002e646` and `0x100357e4` writes AL only. `0x1002e4f9`'s caller tests AL and then clears EAX (`0x1001be05`). `0x1002e63d`'s caller replaces EAX with no read (`0x100109e7`). Five callers of `0x10035710` do the same. Two do not: `0x10010792` and `0x10011300` push EAX after a further `mov al`. `0x1002e3f3`'s EAX is returned through `0x1001c72f` / `0x1001c83a` and again through `0x10005239` / `0x1000529c`. The code sweep of `0x10005180..0x10005294` found only local jumps, and that range has no relocation of those two entries. What the next reader does with bits 8..31 is unread. Classic `0x1002bb69`, `0x1002bc72`, `0x1002bdb6` and `0x10032f44` are the same partial write; their callers were not read.
- **T44 F2, the same bytes.** Re-read 2026-10-27 from `CompLogic.dll`, `CompLogicClassic.dll` and `AnnoWelt.dll` `0x100a1740..0x100a1770`. The four `mov al, 1` sites and the four Classic copies are still the AL form. `0x10010788` is `mov al, [esi+0x64]` and `0x10010792` is `push eax`; `0x100112f6` is `mov al, [edi+0x68]` and `0x10011300` is `push eax`. The full discards named above are `mov eax, mem` or `xor eax, eax`, with no read of the return in between. `AnnoWelt.dll` `0x100a1740` is not one of those `mov al, 1` sites; it still ends by writing AX and returning, as §5 already says. The scratch listing that called the AL writes `OVERWRITE` is retired. The callee of the two pushes, and the next reader of bits 8..31 after `0x10005239` / `0x1000529c`, stay unread.
- **T46, the bytes again.** `0x1001c726` and `0x1001c831` are `call 0x1002e3b0`, not the loads. The loads are `0x1001c718` `mov ecx, [esi+0x4c]` and `0x1001c82c` `mov ecx, [edi+0x4c]`. `0x1002e3b4` `mov ecx, [ecx]` is the object of slot `+0x20`. Slot `+0xf8` is called on that call's return (`0x1002e3d4`). Constructor `0x10016950` writes vtable `0x100633d0` at `0x100169f0` and stores 0 at `[esi+0x4c]` (`xor ebx, ebx` at `0x1001695e`, store at `0x10016a0f`). The 32 slots were read through the `ret` that is followed by `0xcc` or `0x90`. Their stores of displacement `0x4c` use a register other than `this`. `0x100aae00` was not entered. The push at `0x10010792` is the fifth argument of `0x10034100` (`ret 0x18`); the first read is `mov cl, byte ptr [esp+0xcc]` at `0x1003415e`. The push at `0x10011300` is the fifth argument of `0x10034220` (`ret 0x18`); the first read is `mov al, byte ptr [esp+0x628]` at `0x10034298`, then `test al, 1`. Bits 8..31 are not those bytes. The ledger is `docs/re/complogic.md` §9.
- **What remains.** OQ-310 is answered (`docs/re/complogic.md` §10). OQ-330 is the object slot `+0xf8` is called on. The caller of the function that returns at `0x10005239` / `0x1000529c`. The four Classic `mov al, 1` callers. OQ-290 and OQ-270..272 were not closed.
- **How to resolve:** OQ-310. Not a guess that the zeroed field is the world.

## OQ-310: Which interface is stored in the base-initialized AI field `+0x4c` (T46, resolved T48, 2026-10-27)
- **Status:** resolved. The stored value is `&player+4`, and that subobject's first dword is the world. The ledger is `docs/re/complogic.md` §10. OQ-311..319 were not used. The object slot `+0xf8` is then called on is OQ-330, not this field.
- **Area:** simulation / AI.
- **What was read.** Constructor `0x10016950` writes `[esi] = 0x100633d0` at `0x100169f0` and `[esi+0x4c] = 0` at `0x10016a0f`. `0x1005135f`, in type-11 slot `+0x5c` (`0x100511b0`, vtable `0x100637f0`), stores `edi ? ebp : 0`. `0x100511e2` is `mov edi, ecx` and `0x100511f0` is `lea ebp, [edi + 4]`. A `push edx` at `0x1005135a` sits between `sbb eax, eax` and `and eax, ebp`; it does not change the value. `0x10051378` publishes the object at `[player+0x9b8]`. The derived constructor `0x1000f980` calls `0x10016950` and then installs `0x100632e8`. Its caller, type-12 slot `+0x5c` (`0x100410f0`), stores the same `&player+4` at `0x100413d9` and publishes at `0x100414b0`. Factory `0x1003dd79` passes `&player+4` to `0x10021e20`, which stores manager `+0x20` at `[player+4]`. That manager field is the first argument of slot `+0xc`, which the holder loader pushes from `[holder+0x90]`, which world `Init` (`0x100aa910`) stored as its `this`.
- **What remains elsewhere.** The two callers of `0x1002e3b0` run only when `[player+0xa18]` is 12. They consume the derived node, not the type-11 node. `0x10010f53` is inside derived slot `+0x70` (`0x10010d80`). World slot `+0x20` (`AnnoWelt.dll` `0x100aee00`) returns `[world + byte*4 + 0x6530]` for key `0x1300`. That return's vtable is OQ-330. The no-argument world slot `+0xb4` is `0x100a1740`.

## OQ-270: What the call after the AI list walk does (T40/T60, 2026-10-29)
- **Status:** narrowed; returned-value half answered for both variants, post-list transitive effects remain open.
- **Area:** simulation / AI.
- **What was read.** CompLogic `0x1003e1c0..0x1003e2a9` and Classic `0x1003b660..0x1003b749` are eight-index dispatchers over manager `+0x2c`; their tables and transitions are in `docs/re/complogic.md` §4. The later functions at `0x1003e2d0` / `0x1003b770` are not dispatch edges. State 0's caller always writes manager `+0x30`, writes `+0x2c=1` and `+0x28` only on a selector result other than `0xffff`, and otherwise increments global `0x100692d8` / `0x10066250`. The direct dispatcher ranges have no world/PRNG write, but their selector virtual calls and state helpers are not all resolved. The per-object helpers return before clearing their argument-1 pointee when either early gate fails; otherwise they clear/accumulate through the second-argument tick slot, may relink records and decrement a selected record's `+0x10`. Neither writes the first argument. `0x10003a20` and `0x10002320` return that unchanged first argument (the quotient) at `0x10003ad2` / `0x100023d2`. The tick slot and returned quotient are distinct.
- **How to resolve the remaining half.** Follow selector `0x1003e130` / `0x1003b5d0` virtual targets, the exact state helpers named in §4, and helper cleanup calls to classify world/command writes and PRNG calls. The return-value half does not need further address work unless a kind target is shown to alias the caller's first stack argument; the inspected calls receive records, not that slot.

## OQ-271: Whether a kind slot calls a city command slot (T40, 2026-10-26)
- **Status:** open. The entry chain does not (`docs/re/complogic.md` §4).
- **Area:** simulation / AI / network.
- **What was read.** `0x10003a20` calls nine slots of the player object for kinds 0..8. The computer targets are `0x10041860`, `0x10006790`, `0x1004a150`, `0x10006d30`, `0x100497c0`, `0x10043aa0`, `0x100444c0`, `0x10008080`, `0x10045bb0`. None of those functions was entered. `AnnoFrame.dll` `0x100589a0` and `0x10058e90`, and city slots `+0xa0`, `+0xac`, `+0xb4` and `+0xc0`, are not called by the functions §4 read to their `ret`.
- **How to resolve:** `0x10041860`, then the other eight. A call of one of those city slots, or of the two `AnnoFrame` functions, is a command-path write. No such call means the AI changes the world by some other slot, which still has to be named.

## OQ-272: What the AI calls on the object at world `+0x110` (T40, 2026-10-26)
- **Status:** open.
- **Area:** simulation / AI.
- **What was read.** `AnnoWelt.dll` `0x1009d848` stores `Init`'s third argument at world `+0x110`. `AnnoScene.dll` `0x10002e4e..0x10002e67`, taken when scene byte `+0x164` is not 0, passes scene `+0x154`. `AnnoGame.dll` `0x10007663` stores vtable `0x100215a4` in the object `CreateAnnoServerInstance` builds for kind `0x101`. The loader passes that pointer as the second argument of manager slot `+0xc`, which stores it at manager `+0x24` (`CompLogic.dll` `0x1003df37`) and later passes it to `0x1003d8e0` (`0x1003df7d`). The tick `0x1003d880` does not load `+0x24`. Other `call [reg+0x50]` sites in `AnnoScene.dll` were not walked (`0x10001232` is the first).
- **How to resolve:** `0x1003d8e0`. A call through the stored pointer names the slot. If a start path other than `0x10002e4e` writes a different pointer, that caller is the next read after `0x10001232`.

## OQ-320: Whether one link delays channel 0 behind the snapshot (T47, 2026-10-27)
- **Status:** narrowed (T58, 2026-10-27), still open: opt-in shared-link serialization, exact datagram accounting, a finite queue and independent link validator (ADR 0003 §8.8); jitter, a real network and any adoption of the proposed limits are open. Earlier: narrowed (T52 F7, 2026-10-27), still open. F7 made the turn-count and byte caps independent for the retained union (a healthy peer is not dropped for obsolete rolling entries), rejects impossible configurations, and gave incomplete logical messages a reassembly owner of their own with explicit acquire/release evidence and limits. F6 made the epoch a `u16` wire field of every data and ACK-only datagram (ADR 0003 §3: header 27 bytes), repaired the lifecycle of a dropped peer that rejoins, capped every operational owner (finite policy when nothing can be restarted), enforced `max_generations` with unique identities and made the retention check fragment-aware. F5 adds a transport epoch that retires both endpoints' channel state on a re-ask, the retained-turn and byte contract enforced at every advance, and retention / current-outage / epoch validators with mutants. T52 F3 added independent trace validators, the stale-grant, grant-boundary, late-selection, seat-exclusivity and same-peer-restart fixes, and a mutant table (ADR 0003 §8.7). T52 F4 added seated-peer outages with a logged state and a bounded drop path, log-backed send cursors, the `JoinGrant` and the snapshot as channel-1 datagrams, the `concurrent_transfers` refusal and receive-backlog cap, seated upstream traffic and per-channel ACK counts. Still not validated: jitter, link serialization, selective fast resend, and a real link. OQ-321..329 were not used. ADR 0003 stays Proposed. The T52 F1 "all MET" acceptance and its worked rows (1 310 / 1 460 / 1 560 ms and the like) are **superseded**: they chose each message's arrival time independently, which an ordered channel does not allow.
- **Area:** network / join.
- **What is known.** ADR 0003 §8.6 gives each turn its own one-way delay (a model clock). Channel 1 keeps the window of 32. At 100 Mbit/s that window serializes in 3072 µs and one 69-byte turn datagram in 6 µs, so the model clock omits both. `command_delay` stays 2.
- **What T52 F2 added.** `tools/join_activation.py` drives one event queue: integer milliseconds, a documented tie order, sequences per directed pair and channel, first sends and resends with an attempt number, ACK-only datagrams with the 32-sequence window, ordered channel-0 delivery, and replay steps that count only when complete. Roots are symbolic. Losses are listed by (message, direction, sequence, attempt). 30 tests in `tools/test_join_activation.py` include the six round-cb counterexamples as regressions, which fail under `rules="F1"`. Rows in ADR §8.7 come from it: normal (accept 1 610 ms, `A` 18, input 2 260 ms), lost watermark, lost checkpoint, a report that blocks the later watermark, the exact-deadline millisecond (3 000 does not accept, 2 999 does), a turn lost after `H`, a turn missing at or before `H`, all control lost, `endless02` (first candidate H = 1 770 at 178 500 ms), two joins on one and on two generations, and a cancel with a restart from a snapshot before `A`. The queue bound is the 32-sequence window, not time: a 1 216-byte burst every turn wants 48 sequences in 24 periods and uses 32.
- **Still not validated.** The checker has a fixed 150 ms one-way delay, no jitter and no link serialization, and no selective fast resend (the resend timer is the only trigger). Its message sizes and the ACK-only wire form are design assumptions (OQ-372). Its limits are design limits (OQ-373). It is a protocol oracle, not a measured join and not production networking. `tools/snapshot_catchup.py` is unchanged and its 1 160 ms / 179 160 ms rows are model comparisons, not acceptance targets.
- **Open in the checker (T58 F5 review, 2026-10-28).** `Sim.drop_peer` sets `dead` only on the channels of the dropped pair that exist at the drop; `Sim.recv_state` creates any other receive channel open. A first datagram on an unused channel of a dropped pair, before the next `epoch_bump`, would be accepted, and the link validator's V8 would flag that record (ADR 0003 §8.8). No scenario, row or test reaches the path, and it is not proved unreachable. Closing it is a simulator change: close the pair's receive sides at the drop, or keep a pair-level closed flag.
- **How to resolve:** `netsim` case 4 on a shared link with jitter and loss, or a measured join between two machines. Not a production transport while ADR 0003 is Proposed. The checker does not close this.

## OQ-330: Which object world slot `+0x20` returns for key `0x1300` (T48, 2026-10-27)
- **Status:** answered for a non-null slot (T49, 2026-10-27). OQ-331..339 were not used.
- **Area:** simulation / AI.
- **What was read.** `CompLogic.dll` `0x1002e3b4` loads the first dword of the `+0x4c` pointer. §10 shows that dword is the world. `0x1002e3c4` calls its slot `+0x20` with `0x1300` and a masked byte. The slot is `AnnoWelt.dll` `0x100aee00` (vtable `0x100ccdd8`, the dword at `0x100ccdf8`, `ret 8`). The `0x1300` case, `0x100aee1b`, returns `[world + byte*4 + 0x6530]`. `0x1002e3d6` calls slot `+0xf8` on that pointer with the masked byte. `0x1002e3f3` calls slot `+0xb4` on the `+0xf8` return with three arguments. `0x100aae00` was not entered. The no-argument world slot `+0xb4` (`0x100a1740`) is a different call.
- **Resolution (T49).** `0x100a19d4` stores the object passed to `0x100a19a0`. The callers that construct it use world slot `+0x1c4` (`0x100aed70`), which calls `0x10094c60`. That function writes vtable `0x100cac2c`. A null allocation is not stored. Slot `+0xf8` of that vtable is `0x100863e0`, returning `[island + byte*4 + 0x38]`. Island slot `+0xf4` (`0x100861c0`) publishes there, through `lea ecx, [island + 0x38]` and `call 0x100967e0`. `0x100968a4` stores the pointer `0x1002f990` returns, and `0x1002fa36` has written vtable `0x100c2f40` on it. Slot `+0xb4` of that vtable is `0x10028fd0`, RemoveAt. The argument ledger is `docs/re/complogic.md` §11. The `0x1300` case does not test the slot before `0x1002e3cb` loads its first dword.

- **Review evidence (round bw):** reuse `state.md` island insertion evidence at `0x100a19a0`; the store is `0x100a19d4`. Fresh island vtable `0x100cac2c` slot `+0xf8` is `0x100863e0`, returning `[island + argument*4 + 0x38]`. City vtable `0x100c2f40` slot `+0xb4` is `0x10028fd0`, RemoveAt (`transport.md` §3.4.17). T49 ties the AI lookup to those creation paths and to the three arguments.

## OQ-340: Source and validity of the type-12 node's island/city index pair (T49, 2026-10-27)
- **Status:** open, narrowed by T59 (round cg: the arm's target object and its helpers are read, with Y's two calls unresolved) and by T57 (round cf): the cache refresh `0x10014090` is read to concrete getters. Its two helpers (`0x10014010` word rectangles, `0x10013f80` dword origin/extent) scan a rectangle row-major, ask the island for each cell's owner field (bits 25..28 of the tile record, `0x100860c0`, no bounds check), look the city up in the island table (`0x100863e0`) and cache the low 16 bits of the owning player's number (`0xffff` if none) in the node; the four concrete getters contain no store; under the documented city/player publication and vtable paths, valid coordinates/counts and arithmetic conditions, the refresh writes cached words in the node. A non-null owner alone does not prove the target or purity of slot +0x40. Other AI classes' slot `+0x10`, `0x10056bb0` / `0x10056b40` / `0x10006340`, the node array writers and table lifetime stay open; no live-index claim. Earlier: narrowed by T56 (round ce): the word-2 path is read. The manager finds an AI-side node by the island byte `R + 0x14` only (the observed init loop attempts one node per non-null island, keyed by the low byte of the island number; later construction is unresolved); no node means no dispatch. With a node it recomputes node-side cached words (`0x10014090`) and forwards R to every AI object; the type-12 word-2 arm only reads `R + 0x14` and, on a match with an object's byte at `+0x5c`, clears that object's pair `+0x5c` / `+0x5d` to `0xff`. the read type-12 arm does not directly write or forward R; preservation of `R + 0x14` / `R + 0x15` through the entire dispatch remains conditional on the unread callees and other recipients; other classes' slot `+0x10` and the targets read by `0x10014010` are unread. No check anywhere makes the bytes a live island/city; `0xff` is not excluded. Earlier: narrowed by T55 (round cd). The producer is found: the two city building-add functions (`AnnoWelt.dll` `0x100279a0`, `0x10027f70`) build the record; byte `+0x14` is the low byte of the island number `[island + 0x98]`, byte `+0x15` is `[city + 4]`, the city's slot in the island table. Word 2 goes through manager slot `+0x24`, word 4 goes straight to the owner's AI object. Validity is proved only as far as the producer's construction (an existing city on an existing, inserted island); no check between producer and consumer; the city index is bounded by 16 only if the caller's index is. Earlier text: narrowed by T51. The stored bytes are still record `+0x14` and `+0x15` on the word-4 arm. The caller of slot `+0x10` forwards that record and does not write the bytes. OQ-342..349 were not used. OQ-350..369 were not used.
- **Area:** simulation / AI.
- **What was read.** The constructor in `complogic.md` §10 writes `0xff` at `[node + 0x120]` and `[node + 0x121]`. §11 shows the AI path uses bits 0..7 of that word as the island-table index and bits 8..15 as the city-ring index. Review found `CompLogic.dll` `0x10041329`, which stores the low 16 bits of type-12 slot `+0x5c` (`0x100410f0`)'s first argument at `[node + 0x120]`, before publication at `0x100414b0`. The load at `0x1004131a` and its stack ledger are in §11's review addendum. T50: that function's only reloc is `0x100635ac`. The caller is the word-4 arm of `0x10004e60` (`0x10004e93`), slot `+0x10` of vtable `0x10063550` (the dword at `0x10063560`). The arm writes record bytes `+0x14` and `+0x15` over the low half of the record-pointer slot and pushes that dword as argument 1. `0x10041329` stores `AX`, so those two bytes are the pair. The high half of the record pointer is not stored. There is no compare with an island count or with 16. `0x100208c0` masks the low byte with `0xff`, calls world slot `+0x20` key `0x1300`, and dereferences the return with no null test. `[this + 0x9b4] >= 8` returns 0. A duplicate node does not create another. A null allocation returns 0. Readers re-checked: `0x1001c71c` and `0x1001c823`.
- **What T51 added.** `0x1003d81f` pushes the record and `0x1003d822` calls slot `+0x10`. `0x1003d86c` pushes the record and `0x1003d86d` calls slot `+0x10`. Both forward the record argument of manager slot `+0x24` (`0x1003d7c0`). Word 4 reaches the second call through `push edi` at `0x1003d7d5` and `call 0x1003d840` at `0x1003d7d6`. `mov si, [player + 0xa30]` is `0x1003d851`. Neither function writes `+0x14` or `+0x15`. The caller of slot `+0x24` was not read, so it is not shown to be the writer. The details are in `complogic.md` §11.
- **What T59 added.** `complogic.md` §11 "T59". The object that `0x1000bdc0` returns is an AI-owned 0x78-byte target (pool of 40 at `[AI + 0xb04]`, added by type-12 slot `+0x98` `0x1003edf0`, constructor `0x10056530`), selected by state byte `[+0x64]` in `0xa..0xc`; the arm's compare is a byte compare of `[R + 0x14]` with `[target + 0x5c]`. `0x10056bb0` and `0x10056b40` reach `[[target + 0x68]] = [AI + 4]` (the world), world slot `+0xa0` = `AnnoWelt.dll` `0x100a34d0` (`[world + 0x114]` = X), X slot `+8` = `0x100980a0` (16-byte record `[target + 0]`, field `+0xc` = Y, no bounds check), then `Y.slot(+0xdc)()` and `Y.slot(+0x4c)(0x2b, &buffer)` on an object of unidentified class; `0x10006340` is a pure AI-list operation (node key 1, `0x188` bytes, `[AI + 0x1a8a] = 1` on creation, one world tick read). Proved AI-side writes: target `+0x5c`, `+0x5d` (the arm's stores), `+0x64` (always, by `0x10056b40` before its lookup), `+0x14` (only when Y is non-null, by `0x10056bb0`), the list node, `[AI + 0x1a8a]`; `0x10056b40` packs `(u8[+0x5f] << 16) | (u8[+0x5e] << 8) | u32[+0x60] | u8[+0x64]` with the dword at `+0x60` kept in full for the Y call, which a null Y skips. Open: the record table `[X + 0x14]` and Y's class, so the arm cannot be called world-pure and no record-preservation or live-index claim is made; callers of slot `+0x98` and the source of `[target + 0]` / `[target + 0x5c]`; the publisher `0x1003edf0` calls `0x10057670` and `0x10057830` or `0x100579e0` before storing the target pointer (`0x1003eea3`) and none of them was read, so target-field values at the arm are conditional on those calls; the one non-null store of `[world + 0x114]` found by a displacement sweep (`AnnoWelt.dll` `0x100aaa15`) is not claimed to be the only writer (zero stores `0x100a38a7`, `0x100a3a6f`, `0x100af311` are read or bounded in complogic §11 T59). The arm's call to `0x10006340` is at `0x10005176`. OQ-341 is unchanged and outside this entry (open, narrowed on main).
- **What T57 added.** `complogic.md` §11 "T57". Helper layouts and bounds kept apart; island slots `+0xec` (args x, y; `ret 8`) and `+0xf8` (`ret 4`) identical on the three read island vtables; returned object chain city `+0x1c` (owner player, no null test) then player `+0x40` (`[player + 4]`), conditional on the T54 publication/registration path; stores only at `[entry + 0xe]` / `[entry + 0x32]`. Next links: writers of `[node + 0x34..0x40]` and the entries' rectangles, other island classes behind world slot `+0x20`, `0x10056bb0` / `0x10056b40` / `0x10006340`, other classes' slot `+0x10`.
- **What T56 added.** `complogic.md` §11 "T56". Word-2 argument is a zero-extended byte; `0x1003e110` matches `[node + 4]` (island number low byte, set by `0x10012b30` from island slot `+0x40`); `0x10014090` directly writes node-side words, with its callees' effects still open; type-12 word-2 arm `0x1000511f` clears `[object + 0x5c]` / `[object + 0x5d]`; the caller overwrites only the word at `R + 0` before the direct word-4 send. Next links: slots `+0xec` / `+0xf8` read by `0x10014010`, `0x10056b40` / `0x10056bb0` / `0x10006340`, other classes' slot `+0x10`, later node creation, the object returned by `0x1000bdc0`.
- **What T55 added.** `complogic.md` §11 "T55". The two callers of manager slot `+0x24` are inside city slots `+0xac` (`0x100279a0`, site `0x10027e49`) and `+0xb0` (`0x10027f70`, site `0x100282d8`), reached for PRODTYPE `0x21`..`0x23`. The receiver chain is city `+0x1c` island, island slot `+0x18` (`[island + 0x20]`, the world, stored at `0x1008c0de`), world slot `+0xa4` (the holder), holder slot `+0x18` (the manager). The record base holds word 2, the entry words, the owner's player number at `+0xc`, and the two bytes. Not excluded: a caller that gets the manager as an argument, and `CompLogicClassic.dll`. Next links: `CompLogic.dll` `0x1003e110`, the callers of city slots `+0xac` / `+0xb0`, other writers of `[city + 4]`, island-table removal. (Old resolve text follows.) **Old:** the caller of manager slot `+0x24` (`CompLogic.dll` `0x1003d7c0`, vtable `0x100634f8`, the dword at `0x1006351c`). That caller may itself forward a record. `0x1003d7c0` has no direct call. The virtual `call [reg + 0x24]` sites were not tied to this vtable. Do not treat the byte mask as proof that the pair is valid.

- **Review (round ce):** T55 is accepted as bounded producer evidence. Byte +0x15 is a truncated index, not an unconditional proof of a valid slot; neither copied low byte is proved to exclude `0xff`. The manager's word-2 call lies between these writes and the subsequent word-4 send, so its checks/effects cannot be dismissed. T56 follows `0x1003e110`, `0x10014090`, and the reached word-2 dispatch before claiming that the later consumer receives unchanged, valid bytes. The constructor and insertion provenance remains conditional on table lifetime and the named callers; OQ-340 stays open.

- **Review (round cf):** T56 accepted with the direct-store / whole-call distinction and initialization limits in complogic §11. T57 follows both `0x10014010` and `0x10013f80`: the known island vtable supplies `+0xec = AnnoWelt.dll 0x100860c0`, `+0xf8 = 0x100863e0`; non-null paths also call through returned objects' `+0x1c` then `+0x40`. Record immutability through all recipients, live-index validity and table lifetime remain unresolved. OQ-410..419 were not used.

## OQ-341: Whether RemoveAt reads its third argument (T49, 2026-10-27)
- **Status:** open, narrowed by T54 (2026-10-27). The owner registration is proved on the `STADT2` path: `[city + 0x20]` is the player (vtable `0x100c2238`), so the call at `0x1002920d` is player slot `+0x48` (`0x10020a00`, `ret 8`). On the PRODTYPE `0x41` path `[esp + 0x2f8]` at `0x10029409` is argument 3 (bypass branch, or fall-through when the AI object is the type-12 object), and no fixed-offset operand in `0x1002d090` addresses that stack slot; the indexed operands remain conditional on unproved buffer bounds. RemoveAt reads argument 3 at one more instruction, `0x10029430` (PRODTYPE `0x21`..`0x40`), and forwards it to city slot `+0xb8` (`0x100286c0`). **T54 F1 (round cc) corrects the earlier statement that `0x100286c0` does not address it:** `0x10028e3a` reads it (`D = 0x2948`, `[esp + 0x2954]`) and pushes it as argument 3 of `call [edx + 0xb4]` at `0x10028e5b`, on `edi` = an entry of the island table at `island + 0x38 + 4 * index` (island slot `+0xf8` = `0x100863e0`). For entries written at `0x100968a4` that is a city with vtable `0x100c2f40`, whose slot `+0xb4` is RemoveAt `0x10028fd0`: a nested RemoveAt with the same tick. Inside the set {RemoveAt, `0x1002d090`, `0x100286c0`} the tick is only forwarded, recursion included, on the conditions in `complogic.md` §11 "T54 F1"; outside that set (other writers of the table, other callees) nothing is claimed. The T53 sentences above stay: the island pointer is `[city + 0x1c]`.
- **Area:** simulation / AI.
- **What was read.** On the AI path the third argument is the dword Advance stores at world `+0x10c` (`complogic.md` §11). The clear at `0x100292e4` pushes a literal 0, then the second argument, then the first. `0x10028fd0` also reads `[esp + 0x2f8]` at `0x100290cb`, `0x1002922e`, `0x100292ba` and `0x10029409`. T50 measured the calls up to `0x100290cb` on the nonzero-`ebx` path when type slot `+0x5c` is AnnoGame `0x10007d20` (`ret`) and building slot `+0x104` is `0x10072cf0` (`ret 4`). After `push 1` and the push of argument 2, `[esp + 0x2f8]` there is argument 1, passed to island slot `+0x150`. The measured prefix does not read argument 3. `0x1002922e` and `0x100292ba` are behind `call [edx + 0x48]` at `0x1002920d` on `[city + 0x20]` (the `ebx == 0` path) or behind island slot `+0x150` at `0x100290d3` (the other path). `0x10029409` is further down. The constructor stores 0 at `[city + 0x20]` (`0x1002fa40`). The later writer, and the `ret` of slot `+0x48` and of slot `+0x150`, were not read.
- **Reviewer narrowing (round by):** `complogic.md` §11 records the fresh common return of island `+0x150` (`0x10086e0f`, `ret 0xc`) and the concrete `[city + 0x20]` writer `0x1002f416` in city slot `+0x28` (`0x1002f3d0`). It stores argument 1 when that object's slot `+0x14` returns `0x1000`; the `0x1300` arm stores the island at `+0x1c` instead. Existing city notes already identify `+0x20` as the owner. The initialization caller and concrete `+0x48` target still need proof.
- **What T51 F1 added.** `0x1009689e` pushes `[island + 0x80]` into city slot `+0x28`. The store at `0x1002f416` keeps it only when slot `+0x14` returns `0x1000`. `0x10020990` (`mov eax, 0x1000`; `ret`) is player slot `+0x14`, and slot `+0x48` is `0x10020a00` (`ret 8` through `0x10020c07`). T51 had not read the writer of `[island + 0x80]`, so that vtable was conditional. When it does hold, `0x1002922e` is argument 2 and `0x100292ba` is argument 1 on the `ebx == 0` fall-through, which stops at `0x100292d5`. Inside `0x1002d090`, after `sub esp, 0xc28` and four register saves, `[esp + 0xc3c]` is argument 1 and `[esp + 0xc44]` is argument 3. The word and byte reads are argument 1. The PRODTYPE `0x41` path is net 0 through `0x10029201` under the vtables in `complogic.md` §11 and stops at `0x1002920d`.
- **What T53 added.** The nonzero writer is `0x100967b7` (`mov [esi + 0x48], ecx`) in `0x100967b0`. Island slots `+0x180` (`0x1008c090`) and `+0x178` (`0x1008c740`), on vtables `0x100ca19c`, `0x100ca530` and `0x100cac2c`, each push the island and call it with `this = island + 0x38`. The constructor zero is `0x10096db8`. Slot `+0x14` of those vtables is `0x1008c670` (`mov eax, 0x1300`; `ret`), so `0x1002f406` stores the island at `[city + 0x1c]`. City slot `+0x18` (`0x1001af30`) returns that field. The `0x1000` arm is not this pointer. `0x1002f3d0` has no direct call; the virtual caller that passes a `0x1000` object was not read. OQ-380..389 were not used.
- **What T54 added.** `complogic.md` §11, T54. `AnnoWelt.dll` `0x1001c5e0` is player slot `+0x8c` (the only relocation, `0x100c22c4`; no direct call). Its kind-2 arm (argument 2 = 2) links a 12-byte node, calls slot 0 of its third argument, city slots `+0xc8` (`ret 4`) and `+0xc4` (`ret 8`, twice), then pushes the player (`0x1001c695`) and calls `[edx + 0x28]` (`0x1001c698`, `ret 4`): city `0x1002f3d0`. Island slot `+0xf4` (`0x100861c0`) calls it at `0x1008620f` with the city that `0x100967e0` just built with `0x1002f990` (vtable `0x100c2f40`, the constructor has no other caller) and with the player that the `STADT2` reader (`0x1001d240`, slot `+0x54` of `0x100c2238`, its only relocation) passes at `0x1001e339`. Player slot `+0x14` is `0x10020990`, which returns `0x1000`, so `0x1002f416` stores the player at `[city + 0x20]`. Two other callers of slot `+0x8c` with kind 2 exist (`0x1002e260`, `0x100a8672`); their receivers were not proved. Player slot `+0x48` key `0x2c` returns 1 and writes `[player + 0xc]` (the AI object, set by player slot `+0x4c` from `0x1009c969` and `0x1009ca38`); a null object bypasses to `0x100292d8`, a non-null one calls its slot `+0x10` at `0x100292d5` (`0x10004e60`, all `ret 4`, for the type-12 object only). With `D = 0x2ec` kept, `0x10029409` reads argument 3 and the fixed-offset reads of `0x1002d090` (`ret 0xc` at `0x1002d29c`) address arguments 1 and 2. Its indexed-buffer bounds and some virtual cleanups remain assumptions in the whole-function ledger. At `0x10029430` RemoveAt reads argument 3 again and pushes it as argument 3 of city slot `+0xb8` (`0x100286c0`, `ret 0x10`). **Superseded by T54 F1:** that function does read its argument 3, at `0x10028e3a`, and forwards it into a nested RemoveAt; the earlier words "addresses only its arguments 1 and 2" were wrong for it.
- **How to resolve:** the virtual caller of city slot `+0x28` (`0x1002f3d0`, reloc only at `0x100c2f68`) that passes an object whose slot `+0x14` returns `0x1000`, then whether that object's slot `+0x48` on the PRODTYPE `0x41` path leaves `[esp + 0x2f8]` at `0x10029409` still equal to RemoveAt's third argument. The object at `0x100292d5` (`call [edx + 0x10]` on the pointer from `[esp + 0x50]`) remains the stop on the conditional `ebx == 0` fall-through. Do not close this from the clear's literal 0, do not treat `[island + 0x80]` as that player, and do not treat the rectangle reads as a use of the tick.
- **Next unread links (T54).** (1) A receiver proof for `0x1002e260` (the `HEAD` arm) and `0x100a8672` (world slot `+0x1b0`), and the second city creator `0x10096a60`, which does not call player slot `+0x8c` itself. (2) Slot `+0x10` of the AI object for classes other than the type-12 object, for the fall-through at `0x100292d5`. (3) The PRODTYPE `0x21`..`0x40` path to `0x10029425` (first switch `ebx` 2). (4) Superseded by T54 F1: the hand table of the three bodies lists the argument-3 reads (`0x10029409`, `0x10029430`, `0x10028e3a`). The open links are the other writers of the island table at `island + 0x38 + 4 * index`, and whether the PRODTYPE `0x21`..`0x40` path is feasible from the first switch. None of this retraces OQ-340.
- **Review (round ca):** T51 F1 corrects the callee and incompatible-path claims from round bz and is accepted as bounded RE. OQ-340/341 remain open; T53 follows the actual owner/record producers. No tick-pointer or unused-tick conclusion is adopted.

- **Review (round cb):** T53 is accepted as bounded provenance. The separate owner-registration candidate is AnnoWelt player slot `+0x8c` (`0x1001c5e0`), kind-2 call `0x1001c698`, which passes the player `this` to slot `+0x28` of its third argument. `complogic.md` §11 records the read prefix; the caller's city argument/vtable and all required cleanup remain for T54. OQ-341 stays open.

- **Review (round cd):** T54 F1 is integrated as bounded provenance and a corrected forwarding chain. The locally anchored `0x10028e3a` read, island `+0x8c` cleanup and city `+0xb4` target stand. The broad "only forwarded" conclusion is conditional on unproved virtual cleanups and indexed-buffer bounds, now explicit in complogic §11. Equal assumed stack depths at joins/returns do not prove the cleanup assumptions, and a small displacement does not bound an indexed address. The executor's complete-closure wording is narrowed, not adopted as an unused-tick result. OQ-341 remains open. OQ-340 is the next AI research task; no sim change follows from this review.

## OQ-370: Activation turn for a joiner (T52, 2026-10-27)
- **Status:** narrowed by T52 F2 (2026-10-27), still open as part of approving ADR 0003. The ADR stays Proposed.
- **Area:** network / join.
- **What is proposed.** `A = H + command_delay` stays withdrawn. The host sets `A = C + command_delay` at the millisecond it accepts the matching report, `C` being the last turn the host has produced and enqueued (T52 F3; `t // turn_ms` named a turn not yet sent when a watermark was delivered on a turn boundary); `command_delay` stays 2. F2 changes what happens at `A`: ownership of the seat changes by an event inside turn `A` of the retained turn stream, so every peer, the other joiner and a restarted joiner included, replays it. The joiner's input is a separate step. It opens after an `InputGrant` / `InputReq` / `InputGo` exchange (T52 F3): the joiner checks the highest turn in its transport buffer against its applied turn at the end of the delivery batch (`input_lag_max` 6, a design limit, OQ-373), the host bounds its own turn minus the joiner's applied turn, and the joiner bounds the exchange's elapsed time with its own clock. A restart or cancel after `A` was published restores the seat's previous owner (empty stays empty, AI returns to the AI) by a second event at `current + command_delay`.
- **How to resolve:** the owner accepts the future-turn rule, the event-in-turn design and the release event by approving ADR 0003. The clock does not leave `A = H + command_delay` as a second option.

## OQ-371: Jitter on the shared link (T52, 2026-10-27)
- **Status:** open, narrowed by T58 and T61 (2026-10-29), and by the T61 F2 study validated on 2026-10-30. Serialization and deterministic data/ACK propagation jitter are opt-in checker assumptions (ADR 0003 §8.8, §15). The 72-row synthetic matrix plus the repeat and asymmetric diagnostics validated at code head `eb6da43` (`valid: 72 primary rows, 2 diagnostics`). No real LAN distribution or policy value is measured, and no timer is adopted. OQ-372 and OQ-373 are from T52 F2; OQ-374..379 and OQ-440..449 were not used.
- **Area:** network / join.
- **What is known.** T61 adds reproducible integer-ms post-service jitter with zero default; data attempts and ACK ordinals have distinct immutable keyed samples, and the checker rebuilds samples and arrivals from raw trace/config. The 72 matched synthetic rows compare zero, two `[0,25]` seeds and `[0,100]`; they are sensitivity evidence only. The §8.7 rows remain un-serialized comparisons (zero jitter, fixed 150 ms one-way delay); §8.8 serializes every datagram through one egress and one ingress queue at the host (100 Mbit/s and a 1 Mbit/s stress rate). `resend_ms` remains 300 for acceptance rows; 400 and 500 are study candidates only. The 2026-10-30 study kept every validator-clean outcome, including four restarts for reason 4 on `endless02` at 1 Mbit/s and `resend_ms` 300 (5 475, 5 215, 11 187 and 6 031 ms; 54, 42, 169 and 54 queue rejects). The zero-jitter cell matches the §8.8 figure. Jitter changes that restart's time and reject count and does not remove the restart. The repeat diagnostic matches its primary hashes. The asymmetric diagnostic hits its one 100 ms script entry; its hashes differ from the zero primary, whose input time stays 2 565 ms.
- **How to resolve:** a `netsim` schedule calibrated by a measurement between two machines, then the owner's decision. Synthetic checker results neither measure LAN behavior nor adopt a default.

## OQ-372: Wire form of ACK-only datagrams and encoded size of the join messages (T52 F2, 2026-10-27)
- **Status:** open. Design assumption, not a wire commitment. ADR 0003 stays Proposed.
- **Area:** network / join.
- **What is assumed.** An ACK-only datagram has `payload_len` 0, consumes no sequence number, is unreliable and is never acknowledged. Its `sequence` field repeats the next sequence the sender will use. The join messages have the payload sizes in ADR §8.7 (15, 22, 22, 22, 14, 6, 8 and 6 bytes) and an ownership `TurnEntry` is 14 bytes. `kCommandWireVersion` and the stream version are not changed by this.
- **How to resolve:** the owner, or the first `net` implementation, fixes the wire form; the checker's sizes are then updated from it.

## OQ-373: Design limits of the join protocol (T52 F2, extended by T52 F3, 2026-10-27)
- **Status:** open. None is adopted as an engine default. OQ-374..379 were not used in F3, F4, F5 or F6.
- **Area:** network / join.
- **Limits and reasons.** `input_lag_max` 6 turns: the host's grant is one one-way delay old when it arrives, so a joiner may be about two turns behind it plus the command lead of 2. `max_outstanding_wm` 4: a chase at 100 turns/s offers 10 hash turns a second and the round trip is 300 ms, so 3 are in flight; fewer would skip candidates. `max_root_pins` 2: one pin for the watermark in flight and one for the answered one. `wait_cap` 64 datagrams per pair: 32 two-fragment burst turns, 3.2 s. `input_ready_ms` 20 000: the chase plus a few hash intervals. Each needs a `netsim` run or the owner. T52 F3 adds: `input_host_lag_max` 6 turns plus one round trip of turns, the host's bound on its own turn minus the joiner's applied turn at an `InputReq`; `select_margin_ms` 100 and `deadline_rtts` 2, so a checkpoint is offered only when its report can return before a deadline that is two hash periods plus two measured round trips after the host produced that turn; `rtt_initial_ms` 1 000 until the first ACK sample; `seated_lag_max` 20 turns for validator (iv). **Two domains the checker found (design limits to record, not adopted):** (1) `endless02` (a 1 606-turn backlog at the end of a 160 650 ms snapshot) completes at replay steps up to 73 ms per 100 ms turn; slower replay ends in the join-only catch-up restart (reason 6) at `catchup_ms` 600 000, because the backlog closes at `1/step - 1/100` turns per ms. (2) The normal row completes at one-way delays from 0 to 1 500 ms; at 2 000 ms the 32-datagram window (about a 3.2 s round trip at 10 turns per second) overflows the waiting queue and the joiner is restarted for reason 7. The old 500 ms ceiling came from a fixed 2 000 ms deadline and is gone. (F4: with log-backed sending the 2 000 ms case no longer overflows a queue; the joiner falls behind at 8 turns a second against 10 and ends in the catch-up restart, reason 6.) T58 adds (proposals, none adopted): `link_bps` (0 = off; 100 Mbit/s and 1 Mbit/s rows) and `link_queue_bytes` 131 072 per direction; the finding that `resend_ms` equal to the round trip doubles the load under serialization. T58 F1: matched 300/400/500 ms rows at 100 Mbit/s and 1 Mbit/s (ADR 0003 §8.8) show 400 and 500 ms remove the loss-free retries at 100 Mbit/s, but at 1 Mbit/s 400 ms still retransmits 21.97 MB on `endless02` (input at 391 967 ms against 194 767 ms at 500 ms); an analysed candidate comparison, no policy adopted, 300 ms default unchanged. T52 F7 adds: `reassembly_fragments_max` 4 096 (channel 0; a design limit, not an engine default) and `fragment_max` 17 130 (channel 1, ADR §4); overflow drops a seated peer (`reassembly cap`) or aborts a joiner (reason 12); `Cfg.validate` rejects a configuration that cannot hold the encoded empty turn or nominal charge; an irreducible ownership-event turn rejects the scenario before application. Completed joiners use the seated-peer overflow/drop path, and dead attempts cannot reacquire fragments before the next epoch. These are checker policies, not adopted engine defaults. T52 F6 adds: `max_generations` 2 enforced (reason 14), the `u16` epoch field (2 bytes per datagram, 880 kbit/s ACK bound for both channels), and the cap policy (rolling window shrinks, then the oldest consumer is restarted or dropped, an oversized turn rejects its commands). T52 F5 adds: `turn_buffer` 600, `tail_turns_max` 4 096, `turn_store_cap` 1 200 and `tail_bytes` 4 915 200 (the ADR §10 values, now enforced), `max_generations` 2; **the replay domain on `endless02` is now 1–60 ms per turn** (the pin cap, reason 13, at 409 700 ms, replaces the 73 ms catch-up limit), and the 2 000 ms-latency case ends in reason 13. T52 F4 adds: `wait_ms` 2 000 and `grace_ms` 60 000 (ADR 10), `outage_resend_ms` 1 000 (one keep-alive), `concurrent_transfers` 2, `receive_backlog_turns` 4 096 (`tail_turns_max`), `max_outstanding_reports` 2, `max_outstanding_req` 2 and the configurable `seated_cmd_bytes` (0 by default, 40 in the S6 test).
- **How to resolve:** `netsim` cases, then the owner's choice with the ADR approval.

## OQ-450: How loading our own save reproduces the catch-up after a load (owner question 1) (new, P1 2026-10-28; OQ-165)
- **Status:** open, for P2.
- **Area:** simulation / population.
- **What we know:** the original's house `Load` does not write `last` (`population.md` §11.2); after a load the first tick of a house runs from whatever `last` the constructor and property `0x23` left, so a house catches up the updates it missed (`population.md` §10, owner question 1 of `state.md` §4.7c). P1 keeps `last` as a plain `u16` in the House payload: the constructor value 0, not stamped at creation, and nothing reads it (the House tick does nothing). Our own save is the runtime form (P1 decision 4), so a save then load keeps `last` exactly; that is the faithful "a save and load must not change the game" (OQ-132) and it is also what a resync snapshot needs.
- **What is open:** whether a load of our own save should reproduce the original's catch-up (reset `last` the way the original's load leaves it) or keep it, and where the creation stamp (property `0x23`, `0x100733ac`) is written for a house created in play and by the scenario loader. P2, the first reader of `last`, decides with the owner's answer to question 1.
- **How to resolve:** the owner's choice (a rules option if it changes the feel), then the P2 test.

## OQ-451: The place of the house-reset draw in the load-phase order (new, P1 2026-10-28; OQ-165)
- **Status:** open.
- **Area:** simulation / scenario loading, PRNG timeline.
- **What we know:** a house record whose group is above the pioneers and whose residents are below half the lower group's `Wohnmax` (`house_reset_applies`, `0x10076e9e`-`0x10076ecb`) sets the residents to `Wohnmax` and draws once per forced need from the world sequence (`0x10077079`-`0x1007709c`, `population.md` §13.1; the planned draw site `HouseLoadReset`, `state.md` §4.7c). The shipped scenarios never enter the branch (the P1 corpus counts `HouseResetNotApplied` 0 in all 50 files).
- **What P1 does:** detects the predicate, adds the warning `HouseResetNotApplied` once per record and loads the record as stored, with no draw (the `ComputerNameNotDrawn` precedent): the loader has no draw source here, and the position of this draw among the other load-time draws (island links, computer names) is unread.
- **How to resolve:** read the order of the load phases in the scenario loader (`AnnoScene`/`AnnoWelt` city load against the island-link draws, T-series RE), then add the draw site with a `kPrngTimelineVersion` bump and a crafted-record test.

## OQ-452: Is the original's i16/u16 wrap of the house fields observable (new, P1 2026-10-28; OQ-165)
- **Status:** open, low priority.
- **Area:** simulation / population.
- **What we know:** the original keeps `residents * 64` as an i16 (`+0x2c`), `E` as a u16 (`+0x2e`) and the stocks as u16 (`+0x30 + 2j`); the rebuild widens them (`i32`, `u32`, `u32`) because CLAUDE.md requires widening when data enters the engine. With the shipped data they are not expected to reach the limits (the board's reading: `Wohnmax` is small; the P1 tests read 8, 15 and 28 residents for the first three groups). `residents * 64` fits an i16 up to 511 residents and `E = residents * 128` a u16 up to 511 residents; a modded `Wohnmax` above 511 would wrap in the original.
- **What is open:** whether any shipped or modded input reaches the wrap, and whether the original's wrap (rather than the saturation or the widening) should be an option. The P1 corpus runs (3 283 houses, 43 162 residents, five simulated minutes each) raised no invariant failure; the wrap itself was not tested.
- **How to resolve:** a Wine fixture with a house at a large `Wohnmax` (a modded `BGruppen.dat`), only if a mod needs it.

## OQ-460: The extra OR into player `+0x90` at `0x1001bda3` (T32.5, 2026-10-29)
- **Status:** open. T32.5 named the store; the case and the bit index are unread.
- **Area:** simulation / population / players.
- **What is known (D, AnnoWelt):** jump-table case `0x1001bcbd` (dword at `0x1001be74`) can reach `0x1001bda3`. `edi` is the player. `0x1001bd0a` calls some object's slot `+0x64`; if that return is not `0x1f`, `0x1001bda3`–`0x1001bdb4` does `[player + 0x90] |= (1 << eax)` with `eax` that return. This is not `SetProperty` case `0x21` (`0x10020d51`) and not the `0x1001be0d` state-byte case.
- **Why:** `player +0x90` is the reached-stage mask P2 tests. An OR of an unknown bit would change decay. The house tick and the stage unlock do not take this path.
- **How to resolve:** read the switch that indexes `0x1001be74` (function start before case `0x1001bcbd`); name the property id and the object of slot `+0x64`. Next address: that switch.

## OQ-461: Constructor / load value of the stage-unlock stamp `city +0x10` (T32.5, 2026-10-29)
- **Status:** open.
- **Area:** simulation / population / cities.
- **What is known (D, AnnoWelt):** unlock `0x10029610` uses the word at `city +0x10` as `last` and, after a pass, stores the current tick there (`0x10029908`). City constructor `0x1002f990`–`0x1002fada` does not store `+0x10`. `+0x618` is not saved; whether `+0x10` is saved was not found in the city save sweep for `0x618`.
- **Why:** the gate is `(u16)(tick − last) ≥ 2500`, not `tick ≥ 2500`. With `last = 0`, tick 2500 runs and tick 65536 does not (difference 0). Constructor / load of `city +0x10` is unread, so first-visit catch-up after load is not guaranteed. A leftover non-zero stamp would change when the first pass runs. This stamp is not the house `last += 2500` at `house +0x0a`.
- **How to resolve:** sweep stores of `city +0x10` (this-adjustment: city vtable `0x100c2f40`) in the constructor, the city reader `0x1002e170`, and the city save `0x1002ebb0`. Next address: those stores.

## OQ-462: Who sets house flag bits 4/5 (`+0x0c & 0x30`) (T32.5 S9b, 2026-10-29)
- **Status:** open.
- **Area:** simulation / population / houses.
- **What is known (D, AnnoWelt):** mood treats `[house+0x0c] & 0x30` as a forced −1/−2 (`population.md` §4.1). City events `0x1002ba80` (`this` = city) run every 12500 ticks (`[city+0xe]`). They call `0x1002b700` (picks a kind-`0x61` house) and `0x1002b840`. No immediate `0x10`/`0x20`/`0x30` store to `[reg+0x0c]` in `0x1002ba80`–`0x1002bc09` or in `0x1002b700`–`0x1002b7ed` / `0x1002b840`–`0x1002b882`. A module scan for those immediates into `+0x0c` was empty.
- **Why:** P1's default is flags stay 0 (`state.md` §4.7c owner Q7). Who sets them decides whether P2 must model fire/plague/riot mood.
- **How to resolve:** finish `0x1002b700` and `0x1002b840` for a house `+0x0c` write or a slot that writes it; then the fire path `0x10072a60`. Next address: those remaining ranges.

## OQ-490: Kontor territory radius at game start (MAP.1, 2026-10-29)
- **Status:** open. The developer start gives the whole start island to the city. The original's radius is unread.
- **Area:** simulation / placement / cities.
- **Question:** how far from a starting Kontor does the original claim tiles, and does that claim stop at the island edge?
- **What is known:** nothing in the sim derives territory from a Kontor (`docs/sim/fixed-map.md`). Tiles get an owner only from `IslandSpec::owner_runs`. A player can build only on tiles their city owns (`footprint_owner_rule`, `placement.hpp`). The load-time building path does not read the coast flag (OQ-052). MAP.1 therefore writes one owner run over every tile of a seated start island so the developer start can build.
- **How to resolve:** find the game-start claim that walks out from the Kontor (AnnoWelt, the city or island init after a warehouse is placed) and name the radius and the stop condition. Do not copy this into OQ-027 or OQ-052.

## OQ-535: Resolutions the original offers, and which ToolGfx set each uses (UI.1)
- **Status:** open (list captured F1.6; set-per-mode and in-game shots at other modes not done).
- **Area:** UI / original.
- **Question:** Which `ToolGfx` set (plain vs `*8`) each Options mode loads, and what are the HUD / construction rectangles at 800 × 600, 1152 × 864, 1280 × 960 and 1280 × 1024?
- **What we know:** Main-menu Options (`f16_options_graphics`, frame 800 × 600) lists 800 × 600, 1024 × 768 (tick), 1152 × 864, 1280 × 960, 1280 × 1024 (`docs/re/ui.md` §5). Wine-runner desktop is fixed 1024 × 768; the agent notes the game never switches display modes there. In-game at Citizen is 1024 × 768 with the plain sizes (status bar 746 × 35, chrome 245). Paired `*8` files sit at 800/1024 = 0.78125. `TEXTURE/HEAD.unknown_06` is 8 on both sets. Clicks on the Options planks did not move the tick (`f16_opt_click_*`).
- **How to resolve:** the Windows harness (owner desktop, out of this packet) or a runner that can change the game mode; then one HUD and one open-construction shot per mode, compared to plain vs `8` texture sizes.

## OQ-536: Two `STATUSBAR` sources (`fenster.tex` vs `statusbar.tex`) (UI.1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Which graphic is the in-game info bar: `Data/statusbar.dat` ACCESS `STATUSBAR` in `toolgfx\statusbar.tex` (746 × 35, plus `STATUSBAR02` 873 × 35 and `STATUSBAR03` 1001 × 35), or `ToolGfx/fenster.inc` ACCESS `STATUSBAR` (texture id 6 in `fenster.tex`)? When is each of the three bar widths used? Is `fenster.inc` `WELTKARTE` (id 2, 245 × 248) the minimap frame?
- **What we know:** both ACCESS names exist; `fenster.tex` has 1 606 textures; `fenster.inc` names 218 of them; `statusbar.tex` has 60 textures. First-pass minimap box is ~205 × 154 px, smaller than 245 × 248. Wine pass 2 `hud_idle_running.png`: the drawn bar is **746 × 35 at (0, 733)**, matching `Data/statusbar.dat` `STATUSBAR`, not `fenster.inc` `STATUSBAR` 780 × 43 (that candidate would start at y=725). Right chrome starts at x=779 (1024−245). `WELTKARTE` 245 × 248 still larger than the painted minimap.
- **How to resolve:** `--compare` the remaining candidate (`fenster` STATUSBAR at y=725) against the shot; bind `WELTKARTE` vs the painted map by overlay. The 746 × 35 bar is the one drawn at 1024 × 768.

## OQ-537: Construction-menu cell → Anlagen type, and tooltip section → category banner (UI.1)
- **Status:** resolved (F1.2, 2026-10-30). 148 cell ids from `View.dll` 8-byte tables (`0x1002c650`); category tooltip/thumbnail pairs from the same module; lock field `INFRAMIN` → type `+0x23` (`AnnoGame` `0x10009871`, slot `+0x64` = `0x10007d70`). Remaining: OQ-539.
- **Area:** UI / original.
- **Question:** For every construction-menu cell, what is the Anlagen type id, and which `Texte.dat` `TOOLTIP:BAUMENU_*` section is the banner/tooltip for each of the eight categories? What field and value draw a `?` lock (working hypothesis: `INFRAMIN` vs city stage)?
- **What we know:** eight categories in order (`playbook.md` §1, `tools/orig/screens.json`, 2026-10-25). Occupancy at the Citizen start is in `data/ui/construction.txt` (grey-`?` signature on `r2_construction_*`). Eight cells are typed: 501 (pioneer house, info panel + OQ-103), and the seven `opening.json` ids 801, 805, 807, 1001, 1023, 1301, 2520 with costs equal to `Anlagen.dat`. Remaining unlocked cells (public stall, farms row 1 extras, two coastal) are icon-only. Mines / military / ornamental are all locked. `fenster.inc` names eight non-addon 50 × 50 thumbs (`THUMBNAILLANDWIRTSCHAFT`, `THUMBNAILDIVERSES`, `THUMBNAILWEG`, `THUMBNAILHANDWERK`, `THUMBNAILSEEFAHRT`, `THUMBNAILBERGBAU`, `THUMBNAILMILITAR`, `THUMBNAILZIERDE`) plus `THUMBNAILZIERDE_ADDON`. File order is not the category-column order. No ACCESS name encodes “public buildings”. Tooltip section → banner still unbound. Second settlement stage not reached.
- **How to resolve:** info-panel capture of every remaining unlocked cell; a second stage for the lock rule; bind `THUMBNAIL*` and `TOOLTIP:BAUMENU_*` by capture or disassembly.

## OQ-538: Four `STATUSBAR_BAUMAT` segments and marble on the info bar (UI.1)
- **Status:** resolved (F1.3, 2026-10-30). Segments 0..3 = tools, wood, bricks, marble at (132,192,252,312), y=735, 30 x 30, `statusbar.tex` ids 36-39, mean 7.4-9.1 on `r2_construction_public`. Marble digit is 0 at Citizen. `STATUSBAR_ROSHTOFFE` ids 40-51 are not on this bar.
- **Area:** UI / original.
- **Question:** Which four building-material icons are `STATUSBAR_BAUMAT` segments 0..3, and does the 1024 × 768 info bar show marble as the manual says ([M 15])? First pass and `screens.json` list gold, tools, wood, bricks, civilians, soldiers, help — no marble.
- **What we know:** `Data/statusbar.dat` `STATUSBAR_BAUMAT` Size 30 × 30, Segments 4, 1; `STATUSBAR_ROSHTOFFE` (file spelling) Segments 12, 1; `STATUSBAR_GELDSYMBOL`; `STATUSBAR_EINWOHNER`. On `hud_idle_running` the bar shows gold and the four portrait slots; tools/wood/bricks digits are absent. On `r2_construction_public` those three material digits appear (tools 30, wood 30, bricks 0). Marble as a numbered slot was not observed at the Citizen start with the construction menu open.
- **How to resolve:** select a marble-cost building (none unlocked at Citizen); map the four `BAUMAT` segments by overlaying `statusbar.tex` on the bar.

## OQ-539: Construction lock at a later stage, and BAUMENUTAB line order (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Does a later city stage mask (for example `INFRA_STUFE_1A` = 30 pioneers) change occupancy from `?` to icon for cells whose `INFRAMIN` is that stage? Which of the eight `TOOLTIP:BAUMENUTAB` / `TOOLTIP:BAUMENU_EX` lines is the tooltip of which category button?
- **What we know:** at Citizen start, occupancy U iff `INFRAMIN = INFRA_EVER` for all 148 non-empty View.dll cells (`docs/re/ui.md` section 3.2). `View.dll` `0x1002c260` reads type slot `+0x64` (the stage index) when creating a cell. TAB and EX are 8 identical lines; `View.dll` `0x1002bb42` / `0x1002c08f` with `VIEWBAUTAB`. Second stage not reached; no hover shot of the category column.
- **How to resolve:** an original savegame or a grown city in the Wine runner; hover each category button and match the tooltip line index.

## OQ-540: Category-column graphic ACCESS (UI.1.F1)
- **Status:** resolved (F2.1, 2026-10-30). The column is `VIEWBAUTAB` (fenster.inc id 16, 42 x 46). `View.dll` `0x1002bb4f` copies that ACCESS, creates eight gadgets of class `0xb0d`, size 42 x 46, `add esi, 2` per button (idle + pressed). Id 16 decodes as the public house-in-circle. `THUMBNAIL*` is the **cell** icon range, not the column (`0x1002c360` gadget `0xb0c` 50 x 50). `PLANKEGROSS` id 1019 is the banner (gadget `0xb17`, 241 x 48 at (783, 252), mean 38.75). Opaque SAD of the 42 x 46 frames onto the 29 px drawn strip stays >110 (the gadget is clipped); the column mask remains. `B_Baumenue.tex` 60 x 63 is a different house glyph.
- **Area:** UI / original.
- **Question:** Which ACCESS / tex id is the drawn 8-icon category column? `View.dll` pushes `THUMBNAIL*` next to each category, but those 50 x 50 sprites do not SAD-match the column (mean >140). `VIEWBAUTAB` 42 x 46 ids 16-31 also miss (mean >110). Click centres in `construction.txt` still hit.
- **What we know:** column sits left of the grid origin (808, 305); chrome starts at x=779 (29 px gap). Banner text is the `TOOLTIP:BAUMENU_*` bind from F1.2.
- **How to resolve:** overlay candidate frames (including `B_Baumenue.tex`) with a colour-key, or read the gadget create at `View.dll` `0x1002c360`.

## OQ-541: HUD tooltip line indices other than military (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Which `TOOLTIP:CONTROLFELD` index (8 lines) is each of the four tabs, and which `TOOLTIP:STATUSBAR` / `STATUSBARICON` / `ABRISS` lines are the gold, BAUMAT, portraits, `?` and pickaxe tooltips?
- **What we know:** military tab is `TOOLTIP:CONTROLFELD` 2 and 3 (F1.1, 11-byte match). Hover shots `f13_hover_tab_*` and `f13_hover_pickaxe` exist; strings are not stored. `TOOLTIP:STATUSBAR` has 346 lines.
- **How to resolve:** measure the tooltip box on those shots and match rendered `MainSmall.zei` line lengths, or a Wine memory read of the gadget text id.

## OQ-542: Zoom-minus ACCESS and `KARTEPLUS` frame 44 (UI.1.F1)
- **Status:** resolved (F2.1, 2026-10-30). `View.dll` `0x10034388` looks up `KARTEPLUS` (id 40) and creates six gadgets of class `0xb09` (`cmp edi, 6`). Each gadget takes two consecutive textures (`add esi, 2`). Idle plus is id 44 at (959, 7) mean 2.885; idle minus is id 46 at (982, 19) mean 1.915 (right of +, not left). There is no `KARTEMINUS` ACCESS name; minus is a frame of the `KARTEPLUS` group. Pressed frames are 45 and 47.
- **Area:** UI / original.
- **Question:** Why is the drawn zoom + `fenster.tex` id 44 (mean 2.9 at 959,7) rather than ACCESS `KARTEPLUS` id 40? Which id is zoom minus (visible left of +; ids 40-45 do not SAD-match there, best mean 93)? There is no `KARTEMINUS` ACCESS name.
- **What we know:** ids 40-45 are all 19 x 21. Plus unpressed is 44.
- **How to resolve:** hover/pressed shots of + and - scored against 40-45; gadget create near the minimap.

## OQ-543: `LUPE` and compass rectangles (UI.1.F1)
- **Status:** resolved (F2.1, 2026-10-30). `LUPE` id 7 at (805, 132) 42 x 45, mean 51.6 opaque / 38.4 grey-key (halo). Compass is not `KARTE_NORDUNG` (256 x 133, ids 52-55): it is `KARTEPLUS` group ids 48 and 50 (19 x 31 chevrons) at (965, 140) and (986, 140), means 3.088 and 3.652, created with the six `0xb09` gadgets at `View.dll` `0x10034500`. Parent strip gadget `0xb02` is 244 x 63 (`0x1003457e`).
- **Area:** UI / original.
- **Question:** Pixel rectangle of the magnifying glass and of the small compass below the parchment. `LUPE` id 7 42 x 45 does not SAD-match (mean >150). `KARTE_NORDUNG` 256 x 133 does not fit in the 245 px chrome.
- **What we know:** both controls are visible under the parchment and above the tabs on `hud_idle_running` / `f13_hover_lupe_guess`.
- **How to resolve:** edge the wood plates on the shot; try `LUPE` composited onto a plate from `MAINUNTERGRUND`.

## OQ-544: Pressed gadget frames (UI.1.F1)
- **Status:** resolved for the frame index (F2.1, 2026-10-30); press not pixel-captured. `View.dll` gadget creates that look up an ACCESS then `add esi, 2` (`0xb09` minimap at `0x10034436`, `0xb0d` category at `0x1002bc88`) assign two consecutive textures per gadget: idle = ACCESS id (or the measured idle frame), pressed = id+1. Cell gadgets `0xb0c` use **three** consecutive textures (`THUMBNAIL` base + 3*record_index, +0 idle / +1 hover / +2 pressed). `NO_KLICK` 56/57 and `ABRISSICON` 659/660 fit the two-frame rule. `MAINTAB` stays the 8-11 / 12-15 selected group from F1.3 (not +1). Hover vs press was not separated: the runner has no held mouse-down command.
- **Area:** UI / original.
- **Question:** Which of the consecutive `tGadKlickGfx` frames is hover vs pressed vs disabled for `MAINTAB`, `ABRISSICON`, `INFOEXIT`, `INFOROTPFEIL`, `NO_KLICK`?
- **What we know:** the Wine agent has `move` (hover shots taken) but no held mouse-down command; `key` down/up is one call. Selected vs unselected `MAINTAB` is ids 8-11 vs 12-15. `ABRISSICON` 659 vs 660 (menu vs demolish). `NO_KLICK` 56 vs 57 unused.
- **How to resolve:** an agent command that screenshots between mousedown and mouseup, or disassembly of the gadget frame index.

## OQ-545: Status-bar portrait x positions (UI.1.F1)
- **Status:** resolved (F2.1, 2026-10-30). F1's "four portrait slots" were one population head plus three goods icons. `STATUSBAR_EINWOHNER` id 53 38 x 35 at **(401, 733)**, mean **4.74** on `r2_construction_public` / `f13_hud_cursor_map` (absent from pass-2 `hud_idle_running`). `STATUSBAR_ROSHTOFFE` ids **46, 48, 51** (segments 6, 8, 11 of ACCESS id 40) at **(547, 735), (587, 735), (627, 735)**, grey-key means 14.70 / 11.38 / 18.48. `STATUSBAR_ICON` id 3 is a fire glyph; `Einwohner.tex` 58 x 35 is a different face (mean 14.7 at x=399, worse than id 53). The 346 px portraits mask is reduced to `einwohner_digits` (439, 733) 108 x 35.
- **Area:** UI / original.
- **Question:** Exact x of each of the four civ-level portraits on the 746 x 35 bar, and which file/ACCESS they are (not `STATUSBAR_ICON`).
- **What we know:** they sit right of marble (x=312) and left of `?` (x=746). Id 3 did not SAD-match a 40 px grid. A fifth pixel-run at x=401-445 appears between pass-2 idle and construction.
- **How to resolve:** a figure-palette or player-colour remap before SAD, or a Wine memory read of the statusbar gadget.

## OQ-546: CTRL-align capture (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Pixel evidence of holding CTRL while placing (entrance snaps to a street, manual p15).
- **What we know:** runner `key` cannot hold a modifier across a later `click`.
- **How to resolve:** a combined keydown+click in one xdotool sequence, or an owner desktop capture.

## OQ-547: Kontor buy/sell sliders (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Pixel rectangles and ACCESS of the Kontor/settlement buy and sell sliders (upper stock-limit / keep, lower price; `screens.json` `panels.kontor`).
- **What we know:** click Kontor at (0.38, 0.47) opens the goods column (`f15_kontor`, `r2_hud_kontor`). `TOOLTIP:INFOSTADT_WAREN_EIN-VERKAUF` has 6 lines. Four clicks at (820, 870, 920, 970), y=680, did not change the panel (`f15_kontor_btn_*`). `VIEWINFOSTADTTAB` id 661 is 42 x 46.
- **How to resolve:** sprite-sad `VIEWINFOSTADTTAB` frames on `f15_kontor`; click those centres; or a hover tooltip bind.
- **Update 2026-11-16 (UI-PANELS-PREP, D + M-GOG; docs/re/ui-warehouse-trade.md section 0 item 2):** the sliders are on the city panel's third and fourth tabs ("Sell goods" 0xa3d, "Buy goods" 0xa3e), not on its first page; the four clicks at y=680 hit the first page's "Deny building material" toggle (on in `f15_kontor_btn_b`, off in `btn_c`). Where the sliders are is answered; their pixel rectangles still need a capture (OQ-650).

## OQ-548: Help page on a placed building (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** What does the help/info-mode cursor open when clicking a placed building? Which `help/*.htm` or `TOOLTIP:HELPMAIN` line is it?
- **What we know:** help tab selects `MAINTAB` frame 14 (`r2_tab_help`, `f15_help_tab`). Clicking the Kontor afterwards opened `MAX_PIC`, not a help page (`f15_help_on_kontor`). `TOOLTIP:HELPMAIN` has 7 lines. Instant help is `InstantHelpLinks.txt`.
- **How to resolve:** enter info mode, click a house (`f15_selected_house` is the selected-house panel, not help mode); or read the gadget on `tCursorInfo`.

## OQ-549: Options statistics, quit confirm, and unused option icons (UI.1.F1)
- **Status:** open.
- **Area:** UI / original.
- **Question:** Which options-tab icons open the full-frame statistics (`STATISTIK_UNTERGRUND` is already bound to key **Q**, mean 23.41 on `f15_rating`), the quit `MESSAGEBOX`, and the right-side book/crest on `f15_options_tab`?
- **What we know:** column x=800 opens load/save/music/speech at y=360/410/460/510. `OPTION_EXIT` id 1492 is (927, 660) 92 x 100 mean 11.23 on `r2_options`; a click there while speech was open did nothing (`f15_options_exit`). `OPTION_BILANZ` id 1486 69 x 61 best mean 66 on `r2_options`.
- **How to resolve:** click the orange graph, the book, the green crest, and `OPTION_EXIT` from the main options list (`f15_options_tab`) without a leftover submenu.

## OQ-525: CPU reference blends truncate; the GPU rounds (W4.3 round eb)
- **Status:** open (cause established; the reference decision is open).
- **Area:** render / fidelity (CPU reference against the GPU compositor).
- **Question:** Which rounding is the reference for straight-alpha compositing and the sea's blend towards its filled colour: the CPU path's truncation, or round to nearest as the GPU's fixed-function blend and its shaders produce?
- **What we know:**
  - **Reproducer:** `src/render/tests/picture_gpu_test.cpp`, "picture GPU, water parity: the reproducer …". It uses `data/maps/lan5.txt` at tick 0, a 128 × 96 view at scene (4107, 4526), zoom group 2, time 0 and original water.
  - **Pixels:** four pixels differ by 2 on Metal (Apple M5 Max). (4171, 4572) CPU 38,56,72, GPU 38,57,74; (4171, 4574) 29,51,67 against 30,52,69; (4175, 4574) 34,51,62 against 34,52,64; (4171, 4576) 44,56,62 against 46,56,62.
  - **Sprite and layer:** each pixel lies under one water object below the waterline, Anlagen 2708 frame 54 (frame box at 4124, 4552, 72 × 34), not a shadow, with the sea shaded over it.
  - **The CPU chain at these pixels:** `render::over` (`iso.cpp`, `num / out_a`) blends the object over the ground, `over` again blends the sea pattern sprite, and `sea::lerp4` (`/ scale`) blends towards the filled colour. Each step truncates.
  - **The GPU chain:** it blends in float and rounds when it writes (the `under` target, then the sea pass).
  - **Experiment (not committed):** round to nearest in `over` only gives max 1; in `lerp4` only, max 1; in both, 0 on this view (`cache/eb-runs/p4-experiment-*`).
  - **Elsewhere:** docs/render/iso.md records the same effect on enhanced rivers ("the CPU path rounds down at each step of the sea", within 2/255). The ≤ 1 bound of "GPU frames match the CPU path" was measured on views without water objects on the per-frame sprite path.
- **How to resolve:** decide the reference from the original where it applies. The original's 8-bit blends (the shadow `dst/2 + dst/8`, AnnoDisplay.dll 0x10019f80) truncate, but its sea and straight-alpha sprites are this project's model, not traced. Then either make both CPU steps round to nearest and re-baseline the CPU digests and river bounds, or keep truncation and state a per-stage bound for the GPU. Until then, GPU/CPU visual parity is not accepted for views with water objects below the waterline.

## OQ-550: The height a command-built building is drawn at (W4.4 round ee)
- **Status:** open.
- **Area:** sim / app (the building's height byte, the placement preview).
- **Question:** At which height does the original draw a building the player places? The terrain height under its origin tile, or 0?
- **What we know:**
  - A building made by a Build command gets `byte0f = 0` (`src/sim/src/apply.cpp`, `create.cpp`). The play picture draws a building at its height byte (`SceneBuilding::height`, `loader.cpp`).
  - The developer tool's preview stands at the ground height under its origin tile (`make_preview`, `dev_feedback.hpp`). On lan5's developer island that is height 40 at the first city building's tile, so a placed building is drawn lower than its preview was.
  - Buildings loaded from a scenario keep their file's height byte.
- **How to resolve:** trace where the original sets the height byte of a building it creates (AnnoGame.dll, the build command's apply). Then set it in the sim, under the rules config if it is not the original's, and make the preview use the same value. Until then the preview discloses that it stands on the ground (`docs/app/game-shell.md`).
- **Update (2026-10-31 readiness):** Kontor 1302's action radius byte is 24, and that byte is the market-search radius (`docs/re/transport.md` §1.1). The help text says the warehouse service area marks city limits. The founding click's commit callee was not opened (`docs/re/ship-founding.md` §3.3), so 24 is still not the city-claim radius.
- **Correction (2026-10-31):** the unread callee is the Kontor handler's `0x10049340` (`docs/re/ship-founding.md` §3.5). Section 3.3 is the mine cursor and is not the city-claim walk. Radius 24 remains the market-search radius.

## OQ-515: Equal land and equal distance as map acceptance (MAP.2, 2026-10-31)
- **Status:** superseded 2026-10-31. Natural asymmetry is the settled rule. This is not a request to pick a wider tolerance.
- **Area:** simulation / fixed map.
- **What was asked:** whether ±10% large-island land and ±5% fairness were gates for `map2-proposed-v1`.
- **What stands:** that profile's measurements remain historical failures of those gates (nord land worst 79 permille, dschungel 52). They are not passes. The active profile `map2-ship-start-v2` does not use those gates (`docs/sim/fixed-map.md` §11).

## OQ-516: Filler density against ten large islands (MAP.2, 2026-10-31)
- **Status:** open. The edge stays 1431 and the ten 256² islands stay.
- **Area:** simulation / fixed map.
- **Question:** should filler follow the coverage-matched reading (~45.5% rectangle share) or the denser reading that keeps more of the scaled 64/80/128 counts (~52–53%)?
- **What is known:** ten 256² islands are 32.0% of 1431². Four 256² islands are 25% of 1024². Scaling 03's mix gives eight 256² islands and 46.3% rectangle share. Adding the owner's two extra large islands on top of the proportional filler is 52.7%. Shrinking the filler to hold the share near 45.6% is 40 islands and 45.5%. `lan5-a` and `lan5-b` are the second of those, measured at 45.5% with a slightly different 64/80 split (6 and 14, not 7 and 13) because the generator splits by the 03 climate×size weights. `lan5-c` is the denser reading, measured at 52.2%. Rectangle share is not buildable land.
- **How to resolve:** the owner picks a density. Both are generated. Neither enlarges the world.

## OQ-517: What a tool route is worth (MAP.2, 2026-10-31)
- **Status:** open. Equality of those lengths is no longer the question (OQ-515 superseded).
- **Area:** simulation / fixed map.
- **Question:** which original movement, founding, fertility and deposit rules would replace the tool's geometric sea grid?
- **What is known:** `map2-proposed-v1` used straight-line Kontor distances and nearest-Kontor reach. Those are retired as acceptance. The version-1 ship checker (rectangle route, origin-only obstacles, island-wide maximum component) is also withdrawn. `map2-ship-start-v2` uses a 4-connected route on water that reaches the world boundary, ending beside one 4×4, blocks ANLAGEN `HEAD` footprints, and counts that site's own component. The 256-tile figure is a geometric proxy. `raw` and `ore` are still not applied. None of this is the original's movement or a legal warehouse.
- **How to resolve:** trace founding and ship movement (W6.1) before treating a tool route as engine certification.
- **Update (2026-10-31 readiness):** exterior-4 stays the tool model. The ship replan at `AnnoWelt.dll` `0x1003de40` begins with a float test (`0x10030100`); the open-water planner is still unread, so diagonal passage and hull clearance stay unknown (`docs/re/ship-navigation.md`). The founding click's traced predicates are in `docs/re/ship-founding.md`. Neither replaces this checker.

## OQ-518: Pairing a seat with a southern island (MAP.2, 2026-10-31)
- **Status:** superseded 2026-10-31. Ship starts have no compulsory southern partner and no home island.
- **Area:** simulation / fixed map.
- **What stands:** `min-spread-lex` can prefer five equal long routes (sum 500) over a short cycle (sum 150). That objective is retired. The historical `lan5-a/b/c` files still record the pairing they used. A diagnostic matching of seats to distinct islands in `map2-ship-start-v2` is a witness that independent settlement is possible. It is not an assignment.

## OQ-519: Which height counts as land for fairness (MAP.2, 2026-10-31)
- **Status:** open. The profile uses one threshold and records the others.
- **Area:** simulation / fixed map.
- **Question:** should large-island land be `HEIGHT >= 16`, `HEIGHT > 0`, or the original classifier (average above 19)?
- **What is known:** `HEIGHT >= 16` is the fixed-map land count and `kWaterline`. `HEIGHT > 0` counts tiles that are not buildable. The classifier is documented in `docs/render/iso.md` and is not what this lane counted. The 79 and 52 permille figures are the `>= 16` counts.
- **How to resolve:** if a different threshold is required, remeasure the pools before judging the quintuples. Do not treat the three definitions as the same number.

## OQ-520: Which way a founded Kontor faces (MAP.2, 2026-10-31)
- **Status:** open, and narrowed. There is no preplaced starting Kontor to orient.
- **Area:** simulation / fixed map.
- **Question:** when a player founds the first warehouse, which way does its door face, and does the square 4×4 footprint depend on that facing?
- **What is known:** the historical candidates stored rotation 0 because the footprint is square. The original door is unread. Ship-start manifests store a ship facing, which is the figure's facing at sea, not a warehouse door.
- **How to resolve:** read the founding placement (W6.1). Do not invent a door direction in the manifest.
- **Update (2026-10-31 readiness):** the click test reads a rotation byte in 0..3 and swaps the footprint axes (`AnnoFrame.dll` `0x1004638d`). Kontor 1302's `ENTRANCE` stores two points, `(2.5, 13/6)` and `(11/6, 0.5)`. The writer that chooses the rotation for a click was not found, so the manifest still does not store a door. Ship facing 0..3 remains the figure's cardinal heading (`docs/re/ship-navigation.md` §4).
- **Correction (2026-10-31):** `0x1004638d` is inside `tCursorAnlageBergwerk`, not the warehouse handler. The Kontor handler is `AnnoFrame.dll` `0x10048e60`, and it was not shown to read a rotation. The two entrance points remain file data for type 1302. The door a founding click writes is still unread (`docs/re/ship-founding.md` §3.5).
- **Update (2026-11-03, W4-OPENING-1):** the orchestrator's review traced the turn: the Kontor cursor's footprint helper returns the cursor's rotation byte `+0x46` (AnnoFrame `0x10049340`), the first of the four trials, written by the property-5 setter `0x10049166`. The opening now carries the cursor's turn (`T`/`.` on, `,` back). Still open: whether the original keeps or recreates its Kontor cursor between foundings, the byte's first value (ours: 0, kept between foundings), whether it shares the ordinary cursor's turn, which way `.` and `,` turn, and that they reach the cursor while founding (Wine runner).
- **Update (2026-11-04, W4-OPENING-1-CLOSE, D, Wine runner):** checked in the first campaign mission (Nova Fora), the ship's warehouse button, the live Kontor cursor found by its vtable (`AnnoFrame.dll` RVA `0x88548`, the constructor `0x10049400`'s last store; the object's word `+0x44` = 1302): `.` and `,` reach it while founding; `.` turns back (byte `+0x46`: 0 → 3 → 2), `,` turns on (2 → 3 → 0 → 1). Its first value was 0. Esc closed founding and the button opened it again on the same object with the byte kept (1). The opening's keys follow: `,` (and `T`) on, `.` back. Still open: whether the ordinary cursor shares the turn. Run: `cache/orig/w4close-keys/d91-20261104-102540/` in the main checkout (not in git). Two side findings: the warehouse button stayed disabled on an island next to the Citizen game's start Kontor (cause not read), and in the silent runner a ship order with the ship-notification speech on crashed Wine's `dmime.dll` (the first run, `d91-20261104-102225`); with speech off it sailed.
- **Update (2026-11-04, building tool, D static):** every placement cursor keeps its turn in the same byte `+0x46` (property-5 setters: base `0x100442df`, ordinary cursor `0x10047e5d`, Kontor `0x10049166`; the mine cursor uses the base); the turn handlers (View.dll `0x100190b3`, `0x10030440`/`0x10030480`) add −1 or +1 to the active cursor's byte. View.dll `0x1002b150` picks the cursor per PRODTYPE: 3 MINE and 13 STEINBRUCH get `tCursorAnlageBergwerk`, which builds with the nearest deposit record's turn (`0x10046300`, `0x10046715`; the records' source is open, OQ-024); the ordinary cursor tries the four turns from its own for 6 FISCHER, 7 WERFT, 15 WALFAENGER and 35 KONTOR (`0x100473cf`–`0x1004744c`). The building tool follows (`docs/app/game-shell.md`). Not checked in the Wine runner: whether a type change keeps the ordinary cursor's byte and which way `.` turns on screen (the manual says clockwise; by the pier frames +1 is clockwise and `.` is −1).

## OQ-521: Clustered or dispersed ship spawns (MAP.2, 2026-10-31)
- **Status:** open. The ship start itself does not choose this.
- **Area:** simulation / fixed map.
- **Question:** do the five human ships start in one cluster, or at separated authored positions?
- **What is known:** original endless presets store party ship coordinates. On `03_1024_med_256` the pairwise straight-line gaps are about 126 to 447 tiles. Other presets differ (`01` about 39, `04` about 236). Those are stored coordinates, not sailing routes. The ship-start proposals use separated authored positions and a fixed seat order. That is a proposal, not this decision.
- **How to resolve:** the owner chooses the spawn policy before a candidate is installed. OQ-522 through OQ-524 were reserved for MAP.2 and are unused.

## OQ-NAVC-1: Ship routes near the east and south edge of a world that is not a multiple of 64 (MAP-NAV-2 package C, 2026-11-02)
- **Status:** open. The port takes the conservative reading and pins it with a regression test.
- **Area:** simulation / ship navigation (`docs/sim/ship-route-engine.md` deviation 3).
- **Question:** what does the original's route engine do with the tiles and coarse cells that lie between the world edge and the end of the last 64-tile sector (a 1431-tile world ends 17 tiles into a sector)?
- **What is known:** the coarse exporter fills a null sector with open water 0xfff and the kind-10 tile export of an empty region with water (8); both read past the world edge. The window is clipped to the world (`SetWindow` x1 = min(x1, width)) but the last coarse cell and block keep their full 8 and 64 tile extent. So the original MAY let a ship plan through water that exists only beyond the edge. Not run: no emulation with a world width that is not a multiple of 8.
- **Port:** tiles outside the world are land and cells outside are mask 0; a cell that straddles the edge is packed with the outside as land (`route_unit_test.cpp`, "route partial cells": identical to the same world padded with explicit land). The 15 candidate witnesses end at x <= 1200, z <= 1146 of a 1431 world (more than 200 tiles from the edge), so none is in the affected zone; the seat ships start at least 100 tiles from it.
- **How to resolve:** extend `tools/ship_nav_emulate.py` with a fake world of width 70 or 1431 and compare routes along the last column and row; or capture a ship route along the south coast of a 1431 map in the running game.

## OQ-NAVC-2: Item height byte written by island growth (MAP-NAV-3 N3, 2026-11-02)

- **Status:** resolved for the growth visit (D, bounded), MAP-BUILD-1 package B.
- **Answer:** `AnnoWelt.dll 0x1008b5f0` replaces the object **in place** (`inc word [tile]`, `0x1008b6c6`), toggles bit 6 and rewrites the phase in tile byte 3 (`0x1008b681`, `0x1008b6a6`, `0x1008b6ca`) and notifies island slot `+0x188` (code `0xce`, `0x1008f2d0`: `inc byte [chunk_record + 5]`). Nothing stores to the second tile dword; **the item height byte remains**. No separate replacement callee exists. `grow_chunk` already behaves so.
- **Residual:** only the visit and its notification were read; other tick passes (fauna sweep, drought) were not searched for tile `+4` stores. `docs/sim/ship-navigation.md` 12.13 limitation (1) should be restated by the owner of that file; see `docs/re/ship-placement.md` §6.

## OQ-NAVC-3: Height byte of a command-built building (MAP-NAV-3 N3 review, 2026-11-02)

- **Status:** resolved and implemented for the supported classes (MAP-BUILD-1 C): a command-built building stores the derived height in `byte0f` and every footprint tile; see `docs/sim/ship-placement.md` section 6 and `route_objects_test.cpp`.
- **Answer:** the original's UI preview computes `rec[8]` (the height `v` of the footprint window) and sends it; the apply call (`flags | 0x1000000`) skips the analysis and stores the wire byte as the building's `byte0f` and the tile height. The port computes the same `v` on the server from validated terrain and never reads the client byte (so a client cannot build on sea, which the original allows). Ordinary land: `v` (all window vertices equal, multiple of 16, `>= 32`); coast: `max & 0xf0`.
- **Open:** nothing for the supported classes; the unsupported classes are in OQ-052.

## OQ-CARGO-1: Does the original disable the unload tab for a moving or otherwise busy ship? (MAP-CARGO-1 U1, 2026-11-02)

- **Status:** open, **not a blocker**. The authoritative path has no such test, so the contract adds none.
- **Area:** simulation / ship cargo (`docs/sim/ship-cargo.md` P3).
- **Question:** the ship view's "Load/unload ship" tab (`View.dll`, builders at `0x1004ab80` and `0x1005e5xx`, refresh `0x1005d9e0`) may grey out the goods buttons while the ship moves, turns, is damaged, or no own warehouse is in range. Does it?
- **What is known:** `AnnoWelt.dll 0x100ac360` (the transfer) and `0x1003f200` (the range test) read no state word, no hit points, no order and no parent (`docs/re/ship-cargo.md` section 8). The click handler `0x1005a7f0` passes the city from `0x1005d8c0` without testing it for null, which suggests the buttons are inert when no warehouse is found (shape only).
- **Port:** a moving ship unloads at its apply-tick position if that position is in range; nothing else is checked. A rule such as "the ship must be stopped" would be a gameplay policy for the owner, not an original fact.
- **How to resolve:** read the tab's enabling code (the property writers for the hold controls around `0x1005a650`), or watch the running original with a ship under way next to its warehouse.

## OQ-CARGO-2: Consumers of the stock words `+6`/`+8` and of the foreign trade notifications (MAP-CARGO-1 U1, 2026-11-02)

- **Status:** open, **not a blocker**.
- **Area:** simulation / ship cargo and the balance sheet.
- **Question:** city stock add/remove increment the u16 words `+6` ("added") and `+8` ("removed") of the 12-byte goods record (`0x1002da81`, `0x1002daaa`). Which code reads them (the balance sheet, a statistics page, an AI)? The foreign-owner arm of `0x100ac360` also posts `0xd` records to the property-`0x2c` listeners of the ship and the city (`0x100acc06`-`0x100accbc`); who listens?
- **What is known:** the same-owner arm writes the words through add/remove and posts nothing. The rebuild's `CityStock` has no such words (`docs/sim/state.md` line 667 keeps them out of the stream). The words wrap at 65536 and are not part of stock.
- **How to resolve:** list readers of `city + 0x334 + 12*g + 6/8` (and the `0x2c` property consumers) with the sweep used in `docs/re/ship-founding.md` 14.

## OQ-CARGO-3: The cannon arm, the two-figure transfer `0x6b` and the foreign arm (MAP-CARGO-1 U1, 2026-11-02)

- **Status:** open, excluded from MAP-CARGO-1 by the owner's scope.
- **Area:** simulation / ship cargo.
- **What is known:** the same function has an arm for `rec[6] == 1` (decrement a ship counter, add one ton of goods `rec[0]` to a city with no ownership test), an arm for owners that differ (relation 3, gold, notifications) and a load arm; multiplayer command `0x6b` is a different two-figure transfer (`docs/re/ship-cargo.md` sections 4, 7). None is reachable from the single-player view for the same-owner unload, except that a modified multiplayer client can set `rec[6]` and forge the city.
- **Port:** none of them is accepted by the rebuild's `UnloadCmd`; the cannon arm in particular is a goods source without a ledger and must not be ported as written.
- **How to resolve:** a separate package when loading, trading or cannons enter the scope.

## OQ-CARGO-4: Where do the warehouse set and the dock disc live? (MAP-CARGO-1 U2, 2026-11-02) - CLOSED

- **Status:** closed 2026-11-02 (coordinator decision).
- **Area:** simulation / ship cargo / rules.
- **Resolution:** `CargoRules { warehouse_prodtypes = {35}, dock_half_widths = {5,5,5,4,3,2} }` is a hashed, saved member of `Rules` from stream version 124, validated on create and load; the eligibility test uses it (no dependence on `founding_types`). See docs/sim/state.md (stream 124) and docs/sim/ship-cargo.md section 11.

## OQ-551: How the original draws a scenery object whose anchor tile a building did not cover (W4-OPENING-1, 2026-11-03)
- **Status:** open.
- **Area:** app (the play picture) / render.
- **Question:** A building is written over every tile of its footprint (AnnoWelt.dll `0x100823ed`). A multi-tile scenery object
  (a 2 x 2 rock) whose anchor tile lies outside the footprint keeps its other tiles' object words outside, and loses the ones
  inside. Does the original draw it whole, in part, or not at all?
- **What we know:** the play picture drops a scenery item whose anchor tile lies under a building and keeps the others whole
  (`scenery_under_building`, `loader.cpp`). The shipped scenarios store four Kontors with a 2 x 2 `STEIN`/`FELSEN` (1550, 1574,
  1595) whose anchor lies outside and one column inside (e.g. `single34.sze`, island 18): the files keep such objects. The
  chunk drawer positions an object from its tile's cell minus the footprint sub-offset (`docs/re/annowelt.md`), which suggests
  it draws from the tile layer, but that is not traced to the end.
- **How to resolve:** trace the chunk drawer `0x1009f870` for a tile whose anchor bit is clear, or capture the original drawing
  `single34.sze` island 18 and compare the rock.
## OQ-CARGO-5: Which goods does the load list show, and when is the load button inert? (MAP-CARGO-2 L1, 2026-11-02)

- **Status:** open, **not a blocker** for the command. The world arm has no goods class test, ban list or bound (`docs/re/ship-cargo.md` 11.4), so the contract bounds the goods only by the city's stock table.
- **Area:** simulation / ship cargo (load), UI.
- **Question:** the ship view's "Load goods" click (`View.dll 0x1005a8d0`) sends the goods byte of the selected entry of the city goods list (`0x1005b2c0`, object `[view+0x634]`). Which goods does that list offer (all 56, only goods with stock, the four categories of `[TOOLTIP:SCHIFF_HANDELEIGEN]`)? Is the button inert for a moving ship or when `0x1005d8c0` finds no city (the handler passes a null city on, and the world arm dereferences it at `0x100ac5b7`)? This is the load-side twin of OQ-CARGO-1.
- **What is known:** the click needs a non-zero selected goods (`0x1005a8e4`); the hold hint avoids a hold with other goods when an empty one exists (`0x1005a92b`-`0x1005a98a`); the arm itself is state-free.
- **Port:** the command accepts any goods in the table for which the city holds at least one whole ton; a UI that offers fewer goods is a presentation choice, not an original rule. A restriction would be a gameplay policy for the owner.
- **How to resolve:** read the writers of the list control's property `0x1bf` (the builder around `0x1005e5xx`) and the enabling code of the tab, or watch the running original.

## OQ-522: A farm-family harvest home without an input goods (MAP-ECON-1 E3, 2026-11-03)
- **Status:** open (no shipped data reaches it).
- **Area:** simulation / harvest worker.
- **What was read.** The farm tick sets the new worker's cargo goods to the type's input 0 (AnnoWelt `0x1006ee06`). A data-defined Farm whose type has no input gives cargo goods 0; the harvest candidate test then compares tile types' WARE[0] with 0, and step C hands nothing over (the arrival needs goods != 0, `0x10057bd0`). Every shipped PLANTAGE/UNIVERSAL harvest home has an input.
- **How to resolve:** decide whether the registry seal should refuse a Farm-class type with a harvest-route figure and no input (a mod error), or whether the original's behaviour (a worker that may cut tiles whose WARE[0] is UNUSED and then drops the cargo) is to be kept; read the original's goods-0 handling in `0x10092320` first.

## OQ-463: Stands on mapper-0 tiles are never reached by the ported resident search (MAP-POP-CLOSE-2 K0, 2026-11-04)
Stand 1314 (STOFFE/LEDER, the only seller of both) has WALKMASK rows `05/02/05`, blocked mask9 `0x155`; the original table `0x100c1af8` maps `0x155` to 0 (as the full block `0x1ff`; 21 of 512 masks map to 0). The tile entry rule `(dest.low & geometry(dir)) != 0` (`0x10006a81`; `walk_search.cpp` `expand`) and the goal test at pop time mean such a tile cannot be entered. 0 of 1198 houses in the 28 stock-qualifying towns reach a LEDER/STOFFE stand; eight 1314 stands built on open land are not reached either. This is the ported rule, not a conversion bug. Other families with free-cell mapper-0 tiles: stands 1313-1318, 3311, 3980; houses and workshops (PIONIER 503/505/509, SIEDLER 522, ...). Unknown: how the original reaches goals on them. Candidates: (a) the omitted finer-route stage `0x100054ef`..`0x100055d5`; (b) a goal callback in `0x10054240`/`0x1005a900`; (c) the stand's tile record not being the raw WALKMASK mapper input. Next: the stand placement writer feeding the walk mask (`0x10082ca5` family), the goal test `0x10003220` and callbacks, then `0x100054ef`..`0x100055d5`. Evidence: `docs/sim/population-live.md` section 22.3.

**Closed by MAP-POP-CLOSE-2 K2 (2026-11-04):** the original ORs the 0x10003aa0 key nibble into each GOAL cell (`0x1000414b`), as for start cells; ported in `mark_goals`; see `docs/re/population.md` section 19 and `docs/sim/population-live.md` section 24. Still unread: the finer-route stage `0x100054ef`..`0x100055d5` (the exact end point of a walk).

## OQ-464: Where the original enforces INFRAMIN (the stage a building needs) (MAP-POP-CLOSE-2 K0, 2026-11-04)
The engine's `BuildCmd` does not check a type's INFRAMIN record (the Inn is `INFRA_STUFE_1B`, the chapel's goods stage is 1C). Unread: whether the original enforces it in the build UI only or also in `City::Place` (`0x100279a0`) and the apply modes. Matters for any run that builds an Inn or a chapel in a town whose player mask lacks the stage.

**MAP-BOOTSTRAP-1 update (2026-11-05):** the per-player override/stage/research
query and its menu consumer are now independently traced in
[build-availability.md](re/build-availability.md). The inspected built-in command
path lacks that query; an external callback remains unread. Runtime facts and
the pure query are implemented in the isolated candidate. Authoritative
BuildCmd enforcement remains **blocked by the owner** until ANLTRG and scenario
script permissions have a separate implementation contract. This does not
retroactively make locked public builds legal or close the integration gap.

## OQ-465: The original's walker timing for the house figures (MAP-POP-CLOSE-2 K0, 2026-11-04)
The 4,650-tick walk of the first delivery on endless03 is the engine's integer move model for a 12-point route at the figure's speed (0.010 or 0.012, figures 298-301; capacity 3 t except figure 301, 1 t). The original's speed in ticks per tile, the exact `last` stamp of a house built in play (`+0x0a`), and the variant draw have not been observed. The stall wait is a read only in its float (`[type+0x30]` via `0x1000fd10`, rate 0.01 at `0x10035260`); the 500 ticks per unit is the cart precedent (`transport.md` 4.7). Also unread/model: the IdSec raise of the house choice (`0x10076960`, called at `0x100767cf`/`0x100768ca`, chain `0x100769b4`) and the residents-growth increments in `gate_check.py`, which are FITTED to the engine's run (32, 32, 32, then 12 per update), not derived from VermehrTab.

## OQ-491: Where the potato objects of a scenario come from (MAP-SUPPLY-1 S1, 2026-11-05)
The small farm 809's worker finds tile objects whose type has `WARE[0] = KARTOFFEL` (709), and the cut only turns a ripe object into its young predecessor (708); no writer was found that creates a potato object on an island that has none. 2 388 ripe potato objects (type 709; 218 young 708 more) are placed in 16 scenario files (docs/sim/small-farm-supply.md section 1); grass objects (12 types) are everywhere. Unread: any planting by a player action or a building (the island `ANBAU` record is undecoded, OQ-024), and the world draw/fertility consumers named open in `docs/re/production.md` 4.3. Consequence: the alcohol line can run only where potatoes are placed; a claim of sustained supply needs the regrowth (150 000 ticks per tile) shown, not assumed.

**Status 2026-11-05 (MAP-SUPPLY-1 S6, repaired in CLOSE).** OQ-491 stays open: over all 515 scenario and island files (0 load failures) the 2 388 placed potato objects (709) lie on 26 islands, 2 384 of them inside a city's territory and 4 on neutral land; of 460 357 free 3 x 3 positions on those islands none has a potato object in the search square of a small farm there (`docs/sim/small-farm-supply.md` section 12), so no currently neutral, object-free 3 x 3 footprint in the scanned interior of those islands (a rim of two to four tiles at each border was not scanned) has a potato object in reach. No matching site was found among the 460,357 examined interior footprints. Border sites and founding-territory effects remain untested; ship-founded alcohol feasibility is unresolved. The first S6 scan was unsound and is withdrawn. OQ-464 (where the original enforces INFRAMIN) is unchanged: the S5 rebuild of farm 809 (INFRA_EVER) was accepted by `BuildCmd`, which does not check INFRAMIN, and no test depends on it.

## OQ-560: Is a true submitted-but-unapplied pending command wanted across save/resume (W4-EXPAND-LIVE-1 D3, W4-MAIN-2 review D finding 2, 2026-11-07)
- **Status:** open.
- **Area:** app / opening.
- **Question:** The app layer's `World::apply` is synchronous: every command (`LoadCmd` included) is fully applied before control returns, and `OpeningSave`/`load_opening` round-trip only already-applied `World` state. The review found that `opening_test.cpp`'s "pending Load" case actually tested "an applied Load survives save and resume", not a command that is submitted but not yet applied when the save happens. Is a genuine async/queued pending-command concept (one the UI could submit and the sim would apply only on its own next tick, surviving an intervening save in the not-yet-applied state) wanted for the Load/Unload/Build/Demolish command family, or is "every command applies synchronously before any save can see it" the intended and sufficient model?
- **What we know:** no such queuing mechanism exists today in `src/app` or `src/sim`; `command_queue.hpp`'s `pending_` is a same-turn batching buffer, not a cross-save queue. Renaming the test to describe what it actually proves (done 2026-11-07, this checkpoint) avoids the false claim without inventing new sim behaviour, which this packet's rules forbid without a QUESTION.
- **How to resolve:** an owner/orchestrator decision on whether QoL UX ever needs a command to outlive a save before it applies; if yes, design it as a `rules`-gated feature, never a silent default change.

## OQ-562: D6 recipe replay through the app's command path diverges from manual-expansion.md's exact tick/money/wood figures (W4-EXPAND-LIVE-1 D6, 2026-11-07)
- **Status:** open.
- **Area:** sim / app command path.
- **Question:** Replaying `docs/testing/manual-expansion.md`'s exact command sequence through `sim::World::apply` (the app's own command path, `src/app/tests/opening_test.cpp`'s D6 test) reproduces every cost, every `transferred_88`, the `CannotAfford` refusal, the relative-timing production checkpoint (448 raw 37500 ticks after founding, retaining 192 after a 1 t load — both exact), the final destination wood (512, exact) and the final cargo holds (26/10/37/30 t, exact) — but three things do not match the card's literal numbers: (1) each sailing leg takes measurably longer than documented (leg 1: 90000 ticks vs the card's 86000; the gap widens to 15000 ticks by leg 4); (2) the first `FoundCmd` cost 351 gold, not the card's 350 (the second founding, on a different island, cost exactly 350 — so this is specific to the first founding, not a general rule); (3) by the time the ship returns to the source dock for the second `LoadCmd`, source wood stock was 1984 raw, not the 2880 the card's final-figure arithmetic implies, leaving final source wood at 1472 (not 2368) and final money at 28853 (not 28863, a 10-gold gap consistent with extra upkeep from the longer overall session).
- **What we know:** the manual-expansion.md card was originally measured through MAP-EXPAND-1's sim-level test harness (Second Mac executor), not through this app layer's `PlayRunner`/`OpeningView`/`world.apply()` path — this D6 test is the first time this exact recipe has been driven through the app's own command entry point. The command *logic* (costs, transfers, refusals) is fully correct wherever checked via same-tick or relative-tick deltas (94 of 97 assertions pass); only sailing duration, one founding's cost, and production accumulated during the extra sailing time diverge from the card's absolute figures.
- **How to resolve:** compare this app-path ship's pathfinding/speed for the exact same route against the original MAP-EXPAND-1 sim-level harness's measurement (same manifest, same seed) to find why this app-driven run's legs run longer; check whether `FoundCmd`'s cost has a one-time first-founding-of-the-session component (terrain/height charge?) that the recipe's text doesn't mention; and re-derive the production formula's dependence on elapsed real ticks vs. some other state to explain why 1984 raw, not >=2880, was on hand by the second load despite more total ticks having passed.

## OQ-561: The info panel's gold cost icon (`B_Baukosten`) cannot be pixel-bound to a position (UI.1.F2.1, 2026-11-07)
- **Status:** closed 2026-11-14 (UI-INFO-1): no separate icon is drawn. `INFOUNTERGRUND` id 33 carries every cost and upkeep icon; the panel alone matches the GOG shots exactly there after the RGB565 reduction, and blitting `B_Betriebskosten` on top makes 1477 of 1478 pixels differ (docs/re/ui.md 2.5).
- **Area:** UI / original.
- **Question:** Where on the building info/placement panel does the original draw `toolgfx/B_Baukosten.tex` id 1 (the gold-coin cost icon), at a position a grey-key sprite-SAD compare can confirm?
- **What we know:** the sprite decodes cleanly (32 x 29, 925/928 opaque pixels, 792 of those non-grey — a well-defined, colourful sprite, not a decode failure). An exhaustive grey-key SAD search of the whole panel area (x 800-1010, y 300-730) against nine info-panel shots of different building types (`r2_info_pioneer_house`, `info_forester_801`, `r2_info_forester_801`, `r2_info_market_1301`, `r2_info_weaver_1001`, `r2_info_sheep_807`, `f12_info_stall_1310`, `f12_info_stall_1314`, `f12_info_farm_809`) finds no position better than mean SAD ~120 in any of them — far above the ~12-ish means that correctly-bound panel elements such as `betriebskosten` (upkeep, mean 12.76) get. Section 2.5's existing note ("Opaque SAD on the panel is >100 because those sprites carry a grey fill") already flagged the same symptom before this search; this independently reproduces it rather than discovering something new. `data/ui/hud.txt`'s `baukosten` element is therefore left at `method inc-size` (name/size checked, not pixel-positioned) deliberately, not as an oversight.
- **How to resolve:** either the original draws this icon with a grey/translucent overlay the raw decoded texture does not have (so grey-key SAD against the raw decode will never match well regardless of position), or the icon sits outside the searched region, or it is not drawn at all when gold cost is paid from a source other than the always-drawn `STATUSBAR_BAUMAT`/gold counters. A hover/zoom capture of the real cost row, or a disassembly read of the panel's gadget-build function (parallel to the `View.dll` `0x1002c360`/`0x1002bb4f` addresses already used for the category column and banner), would settle it.
- **Corroborating observation (W4-UI-2 C1/C6, 2026-11-08):** drawing just `info_panel` (`INFOUNTERGRUND` tex_id 33, the one already-bound panel background) live, with nothing else positioned on top, already shows a hammer/pickaxe, wood, bricks and parchment icon in a plausible cost-row layout, each next to an empty number slot - the background texture itself appears to carry these icons as baked-in art, not as separately drawn sprites. This would explain why no separate `B_Baukosten` position was ever found: the gold-coin icon may be baked into the panel background the same way, with only the *numbers* (not the icon) drawn as a separate, genuinely positioned element - still unconfirmed, and not itself evidence for where any number is drawn, but it narrows "which icon's position is actually missing."

## OQ-563: The construction-menu info panel has no live source for a type's upkeep figure (W4-UI-2 C3, 2026-11-08)
- **Status:** resolved 2026-11-14 (UI-INFO-1): the panel shows PROD3 column 1 (active) = `BuildingType::running_cost[1]`. View.dll 0x1003026b asks the type for kind 2, column 1; 15 of 15 GOG shots show that value, 11 where column 0 differs (807, 805, 801, 809, 1023, 1001, 810, 1301, 1302, 1310, 1314). The 501 "5" below was a misreading (glyph-exact 0).
- **Area:** sim / app command path.
- **Question:** The dispatch's C3 asks for "the upkeep, where the snapshot carries it; otherwise blank, with an OQ." `ConstructionMenu::cell_info` (`src/app/src/construction_menu.cpp`) reads `BuildingType::cost_gold`/`cost_goods` live from the registry for the cost row (no ambiguity there), but leaves `upkeep` at `nullopt` always: what should a menu entry for a type that has **no built instance yet** show as its upkeep, and where does that number come from?
- **What we know:** `docs/re/ui.md` section 2.5 records the original's panel showing type 501 (the pioneer house)'s upkeep as **5**, while that type's own `PROD3` u16 is **0** - so upkeep is not simply "PROD3 slot 0" for every type. `BuildingType::running_cost` (`src/sim/include/anno/sim/types.hpp`) holds PROD3's two u16 slots verbatim, with its own comment stating "which of them applies per instance is its verified financial selector (0 inactive, 1 active), independent of blocked status" (`docs/economy-booking.md` B1b) - i.e. which of the two numbers is "the" upkeep is a fact about a *built, running* instance (its active/blocked state), not a static fact of the type alone. A menu cell being considered for placement has no instance, so there is nothing yet to select 0 or 1 from. `data/ui/construction.txt`'s own `upkeep` column (RE evidence, matches the original's panel exactly for every captured U cell, including 501's 5) is not itself a counterexample: it is a snapshot of what the *original* shows for its own fixed build, not a formula this project's live registry/sim can evaluate for an arbitrary not-yet-built type.
- **How to resolve:** read the original's upkeep-display code path (disassembly, `View.dll`'s panel-build function, parallel to the already-RE'd `0x1002c360`/`0x1002bb4f` addresses) to find the formula it actually evaluates before a building exists (a default/first-instance assumption, a separate static field this project's `BuildingType` does not yet carry, or a per-type constant in `Anlagen.dat`/`BGruppen.dat` not yet mapped into the registry); then either add that field to `BuildingType` (and, if it needs the city's own state, publish it the same way `PlaySnapshot::eligibility` publishes eligibility - never a direct cross-thread `World` read) or confirm the original estimates a default instance state and record which one.

## OQ-564: HUD digit baseline/alignment within the measured mask rectangles (W4-UI-2 H2, 2026-11-08)
- **Status:** open.
- **Area:** UI / rendering.
- **Question:** `data/ui/masks.txt`'s `gold_digits` (34, 733) 96 x 35 and the four `baumat_*_d` rectangles, each 28 x 35 at y 733, were measured as *exclusion* rectangles for the F2.1 pixel compare (sprite-sad over real screenshots, the same method the project's other HUD rectangles were measured by) - they bound where the original draws live digits, but F2.1's own method (masking what it cannot model) never recorded *where inside that rectangle* the original actually starts the text, nor its baseline. `draw_live_screen_xrgb` (`ui_mock.cpp`) draws left-aligned at the rectangle's own left edge, vertically centred by the font's own glyph height (25 px in a 35 px band) - a reasoned default (the rectangle is itself real evidence; the alignment inside it is not), not confirmed against a real screenshot.
- **What we know:** a live capture of the Citizen-start developer resources (10,000,000 gold; 190 tons each of tools/wood/bricks/marble) renders legibly inside every measured rectangle with this default, with no visible clipping (checked by hand, W4-UI-2 H2 checkpoint). This is a plausibility check, not a position proof: no original screenshot with a *known* digit value has been pixel-compared against this draw yet.
- **How to resolve:** a Wine-runner screenshot of the original at a known gold/goods value (matching this project's established evidence-capture method, `docs/re/ui.md` section 1.3's own shot process), sprite-sad-compared against this rendering the same way the chrome rectangles themselves were measured; or disassembly of the panel's text-draw call (parallel to OQ-031's own resolution path).

## OQ-565: MAX_PIC's exact trigger and whether it persists, vs. the ordinary idle default (W4-NEXT-1 part U, 2026-11-10)
- **Status:** open.
- **Area:** UI / rendering.
- **Question:** ADR 0004's screen table (row 19, "Deselected right panel") and `docs/re/ui.md` section
  9.8 both describe `MAX_PIC` (fenster.inc id 5, 245 x 524, the same size/file/slot as
  `MAINUNTERGRUND` id 4) as what the right panel shows "after ESC from Kontor, or a miss-click" -
  a *transition*-triggered state, not the general default. But `docs/re/ui.md` line 659 also
  says "Default new-game idle is the settlement view with military tab frame 13, not `MAX_PIC`",
  and line 138's own measurement cites `MAINUNTERGRUND`'s sprite-sad match specifically on the
  `hud_idle_running` shot - the ordinary running-idle screenshot shows `MAINUNTERGRUND`, not
  `MAX_PIC`. So "nothing selected" is not one state with one picture: plain idle (never opened
  anything) shows `MAINUNTERGRUND`; having just closed a panel (Kontor) or missed a click shows
  `MAX_PIC`. Two things are unresolved: (a) what exactly counts as a "miss-click" (any click that
  resolves to nothing - empty ground, water, UI chrome - or only a click that was aimed at a
  specific target class, e.g. a ship, and missed, as `f15_ship_guess_0..3`'s own description
  suggests)? (b) does `MAX_PIC` persist indefinitely once shown (until another panel opens), or
  is it itself transient (reverting to `MAINUNTERGRUND` after some condition - a frame, a
  timeout, the next render where nothing is still selected)? Without both answers, "draw MAX_PIC
  whenever nothing is selected" (the literal, simplest reading of row 19's one-line summary)
  would be a guess that contradicts the `hud_idle_running` evidence already on file.
- **What we know:** the asset entry itself is unambiguous and added (`data/ui/hud.txt`
  `max_pic`, pos 779 244 size 245 524, `toolgfx/fenster.tex` tex_id 5 - the same measured
  position as `mainuntergrund`, since both are the same size in the same fenster.inc slot). No
  draw-path or input-routing code reads it yet; `draw_live_screen_xrgb`/`draw_live_screen_rgba`
  (`ui_mock.cpp`) still only draw `mainuntergrund` unconditionally whenever the construction menu
  is closed, which is correct for the plain-idle case and simply incomplete for the
  miss-click/post-Kontor case, not wrong for either case on its own.
- **How to resolve:** either RE evidence (disassembly of the deselect/ESC/miss-click handler
  that would show what state it sets and for how long) or a fresh, targeted Wine-runner capture
  sequence specifically isolating a miss-click's *next* frame and the frame after some idle time,
  the same capture method `docs/re/ui.md` section 1.3 already uses. Until then, part U's row 19
  stops at the data-layer entry; no `UiMockScreen`/live-window state or draw call is added on a
  guessed trigger.
- **W4-NEXT-2 part W (2026-11-11), new captures and a partial answer to (a):** a fresh Wine-runner
  session (`cache/orig/w4next2-ui-captures/`, a new Citizen game) tried every transition in turn
  from the already-selected Kontor panel ("ANNOnymous", the default view at game start - a
  player-summary panel, not literally `f15_kontor`, see OQ-567's own update below): **Escape alone
  changed nothing** (`after_esc_from_kontor.png`, identical panel, confirmed twice - once from the
  "ANNOnymous" panel, once from the "Plantau" settlement panel reached by clicking the Kontor
  building itself); **a click on water changed nothing** either (`after_missclick_water.png`); but
  **a click on ordinary forest/grass terrain (no building, not water) showed a different, generic
  grey panel with no nameplate** (`missclick_forest.png`) - visually a castle/tower illustration,
  matching the project's own existing note that this content "is the castle-illustration content
  of `f15_ship_guess_0`" (OQ-567's predecessor text). This answers (a) more precisely than before:
  the trigger is specifically a click that resolves to **no building and no water** (not Escape,
  not a water click) - "miss-click" in the original note meant a land miss, not any click that
  finds nothing. (b) (whether `MAX_PIC` is itself transient) is still untried.
  - A sprite-sad attempt (ad hoc, not the project's documented tool) at `fenster.tex` id 5 against
    `missclick_forest.png` gave best mean 58.7 at (779, 242) (stride-4 sampling, no grey-key, a
    sliding search over x 765-795/y 230-260) - inside the same elevated range this project's own
    `docs/re/ui.md` line 138 records for `MAINUNTERGRUND` itself under heavy foreground content
    (mean 82 on `hud_idle_running`, "tabs sit on it"), so this is supportive, not conclusive,
    evidence, and should not be read against the clean-overlay bar (<15) the method's own
    definition states. A rigorous pass (the project's own stated sprite-sad definition, `docs/re/
    ui.md` line 132: minimum mean on opaque pixels in a stated search box, no masking caveat
    needed here since MAX_PIC's own box is not otherwise covered) is still owed; this update only
    adds a strong visual match plus a supportive (not decisive) number.
  - Shots kept under `cache/orig/w4next2-ui-captures/d91-20261111-100242/shots/` (not in git):
    `initial_view.png`, `after_esc_from_kontor.png`, `after_missclick_water.png`,
    `click_kontor_building.png`, `after_esc_from_settlement.png`, `missclick_forest.png`.
  - **H4 (2026-11-12, after the part H review): the two figures this OQ cites, measured with the
    calibrated plain method (per pixel, alpha ≥ 8, every pixel, no stride), replacing the earlier
    ad hoc/uncalibrated numbers below.** Every search keeps the sprite fully on screen.
    - Replaces **58.7** (`fenster.tex` id 5, `MAX_PIC`, 245×524, ad hoc stride-4 on
      `missclick_forest.png`): full search over x 765–795/y 230–260 (the box this update's own
      predecessor text states), clamped to the only on-screen-valid range for this sprite (x
      0–779, y 0–244, since 1024−245=779 and 768−524=244) gives **59.51** at (779, 242), on the
      edge of both that box and the on-screen-valid range - widening the box further changes
      nothing, since x=779/y=244 is already the sprite's own screen-edge placement. **Calibrated**
      (per pixel, full search, on-screen). Does not decide the OQ: 59.51 is well above the
      clean-match bar (<15) and above the atlas-under-content range (40–50) `docs/re/ui.md` §2
      states, so it stays supportive, not conclusive, as before - only the number itself moves
      (58.7 → 59.51, same position (779, 242)).
    - Replaces **82** (`fenster.tex` id 4, `MAINUNTERGRUND`, 245×524, committed, `hud_idle_running`
      at its own fixed (779, 244), no search): measured at that exact position gives **82.40**,
      reproducing the committed figure (**calibrated**). Unchanged conclusion: `MAINUNTERGRUND`'s
      own mean under the same heavy-foreground conditions this document already notes (`docs/re/
      ui.md` §2.1, the right-chrome row) is in this same elevated range, so 59.51/82.40 together
      remain only a supportive match for `MAX_PIC`, not a decisive one.
    - Script: `cache/h4-sprite-sad-measure.py` on `task/W4-docs-h`, sha256 in this part's REPORTS
      entry (H4).

## OQ-566: Demolish mode's OS cursor and land highlight are not drawn yet (W4-NEXT-1 part U row 5, 2026-11-10)
- **Status:** open (scoped follow-up, not a defect in what row 5 did fix).
- **Area:** UI / rendering.
- **Question:** `docs/re/ui.md` line 213/430 records two more pieces of demolish-mode chrome
  beyond the pickaxe icon's own active frame (660, now wired - see this entry's own commit):
  the mouse cursor becomes `tCursorAbriss`/`Abreissen_Gebaeude.tex` (73 x 65), confirmed to be a
  hardware/OS cursor overlay, not a blit into the frame ("that cursor did not SAD-match a 200x200
  corner of r2_demolish, mean 171"); and the land tile under the cursor is highlighted
  yellow-green ("r2_demolish shows a yellow-green tile"). Neither is implemented: this project
  has no existing cursor-swap mechanism anywhere (`SDL_SetCursor`/`SDL_Cursor` do not appear in
  `src/app/src/*.cpp`) and no tile-highlight overlay precedent (checked `viewer.cpp`,
  `render/src/*.cpp`).
- **What we know:** the texture (`Abreissen_Gebaeude.tex`) and cursor class name are on record;
  decoding it as a cursor needs the same `.tex`-to-RGBA path `ui_mock.cpp`'s `TexCache` already
  uses, then an SDL `SDL_CreateColorCursor`/`SDL_SetCursor` call (SDL3, matching this project's
  own SDL3 dependency) - a new, small piece of platform code, not yet written or verified
  pixel-for-pixel against a captured cursor image. The land highlight's exact tint, extent (one
  tile vs. a footprint) and whether it follows demolish-mode's own hover tile or the dev tool's
  existing hover state are not pinned down from the one-line doc note alone.
- **How to resolve:** a fresh Wine/native capture of demolish mode active over a known tile,
  isolating the cursor image (SAD against `Abreissen_Gebaeude.tex`'s own decoded RGBA) and the
  highlighted tile's RGB value (sampled against the terrain's own known colour at that tile, to
  get the tint as a delta, not a guessed colour); or disassembly of the demolish-mode draw path
  for the highlight's exact rule. Until then this is explicitly NOT drawn, not silently assumed
  equivalent to the existing placement-preview highlight (which this project does have, for a
  different mode, with a different, unverified-here tint).
- **W4-NEXT-2 part W (2026-11-11): re-examined the existing `r2_demolish` shot** (`E:\anno1503-
  worktrees\anno1503-UI-1\cache\orig\ui-1\shots\r2_demolish.png`) at higher zoom instead of
  re-capturing (the shot already has demolish mode active over a tile):
  - **The highlight is one tile, not a footprint** - confirmed visually (a single isometric
    diamond, `cache/w4-next-2/demolish_highlight_crop.png`), and **a second, thinner yellow
    diamond *outline*** sits within/near the filled highlight, not previously documented - either
    a separate element (a precise hover-cell border distinct from the filled tint) or an artefact
    of the fill's own edge; not resolved further here.
  - **Approximate tint, from real pixel averages** (not a guess): the highlighted tile's average
    RGB over a representative patch is (158, 199, 50); two clear, same-lighting-band normal-grass
    patches in the same shot average (84, 125, 26) and (119, 158, 36) - a per-channel ratio of
    roughly 1.6-1.9x. A rough alpha-blend fit (base·(1−a) + overlay·a) lands near a=0.35 with an
    overlay close to (255, 255, 80) (yellow, not pure RGB yellow) - a starting point for
    implementation, explicitly not a precise measurement (no paired before/after shot of the exact
    same tile exists to isolate the tint from the terrain's own texture noise).
  - **The OS cursor cannot be verified from this harness's screenshots at all, and this is now a
    settled fact, not an open question of method:** `tools/orig/wine/agent.py`'s `screenshot`
    (and `grab()`) calls `PIL.ImageGrab.grab(xdisplay=...)`, which reads the X11 drawable via
    `XGetImage` - this never composites the X server's hardware cursor (that is drawn by the X
    server/compositor at scan-out, not present in the window/root pixmap content `XGetImage`
    reads). The earlier "cursor did not SAD-match a 200×200 corner, mean 171" finding is explained
    by this: the cursor was never in the captured pixels at all, at any position, not just the one
    corner tried. Verifying `Abreissen_Gebaeude.tex` as the actual cursor image needs a capture
    method that composites the cursor (e.g. `XFixesGetCursorImage`, or a Windows-harness run with
    an explicit cursor-capture step) - out of reach of the current Wine pipeline as built.

## OQ-567: Kontor panel (row 2) has no measured background position/texture id (W4-NEXT-1 part U row 2, 2026-11-10)
- **Status:** open (blocks row 2's CPU/GPU draw; this entry replaces a guess).
- **Area:** UI / RE evidence.
- **Question:** `docs/re/ui.md` section 9.1 records clicking the Kontor (`f15_kontor`/`r2_hud_kontor`)
  and the text families it shows, but explicitly found no background match: "`INFOUNTERGRUND` id
  33 does not SAD-match this panel (best mean 78.7)" - i.e. the one texture id tried for this
  panel's plate was ruled out, and no replacement was found. Unlike row 18 (`VIEWINFOPIONIERMAIN_BK`
  id 974 at (783, 252), `WOHNHAUS_PLATTE` id 883 at (779, 244) - both measured, section 9.7), row 2
  has zero measured sprite-sad position for its own plate, nameplate, or goods column - only bare
  `inc.txt` ACCESS names (`VIEWINFOSTADTTAB`, `VIEWINFOSTADTAUSBAUSTOP`, no position/size recorded
  for either) and the ruled-out id 33. `data/ui/hud.txt`/`construction.txt` have no `kontor`
  entries at all.
- **What we know:** a plausible but unverified lead: `inc.txt` has `FREMDERKONTOR_UNTERGRUND` id
  1511, 245 x 468 (`inc.txt:2278`) - a size within one pixel of row 18's own right-panel plate
  (`VIEWINFOPIONIERMAIN_BK`, 245 x 467) - which would fit the same right-panel slot and was never
  tried against `r2_hud_kontor`/`f15_kontor` in the section 9.1 pass. "Foreign Kontor" in its name
  is also a plausible non-match (a different player's Kontor panel, not the player's own) -
  nothing here distinguishes the two without a measurement. The panel's live data (stock levels,
  buy/sell flags) is already sim-side (`SetTradeFlagCmd`/`SetTradeSlotCmd`, line 595), so row 2 is
  blocked only on the chrome, not on data plumbing.
- **How to resolve:** a fresh Wine/native capture of `r2_hud_kontor`, SAD-measuring id 1511 (and,
  if that misses, a broader sprite-sad search as `UI.1.F2.1` ran for `B_Baukosten`) against the
  right-panel region; until then row 2 draws no chrome - see `docs/orchestration/REPORTS.md`'s
  Part U entry for this packet's own disposition (data-only, not a guessed layout).
- **W4-NEXT-2 part W (2026-11-11): still open; two distinct panels found, neither matched, and the
  id 1511 lead tried and not confirmed.** A fresh Citizen game's default view at game start shows
  a player-summary panel (nameplate "ANNOnymous", the profile name; `initial_view.png`) that is
  **not the same panel** as the one shown after clicking the Kontor building itself (nameplate the
  settlement's own name, e.g. "Plantau", with more rows - stock/goods-style entries;
  `click_kontor_building.png`). `docs/re/ui.md` section 9.1's `r2_hud_kontor`/`f15_kontor` likely
  names the second (settlement) one, not the first - worth confirming when section 9.1 is next
  revisited, since this changes which shot the plate search should target.
  - Tried against `click_kontor_building.png` (ad hoc sprite-sad, not the project's documented
    tool, stride-4/6, search box roughly x 750-830/y 210-290): `FREMDERKONTOR_UNTERGRUND` id 1511
    best mean 91.2 (779/794, 241/258 depending on search width); also tried on the same shot and
    similarly not a clean match: `STADT_BILANZ_BK` id 677 ("city balance", 245×468, 87.5),
    `SPIELER_BILANZ_BK` id 1128 ("player balance", 245×468, tried against `initial_view.png`
    instead since it fits that panel's own semantics, 79.9-86.8), `NIX_BK` id 1023 ("nothing
    background", 245×465, ~81-86), `MAINUNTERGRUND` id 4 itself (245×524, 84.8). None stands out
    as a clear winner.
  - **A methodology caveat, found while sanity-checking this pass:** re-running the same ad hoc
    search for the *already-confirmed* `VIEWINFOPIONIERMAIN_BK` id 974 against
    `f15_selected_house.png` at its own documented position (783, 252) gave mean 96.2 here - far
    above the committed `data/ui/hud.txt`/`docs/re/ui.md` figure of 17.8 for the same pair. The
    difference is very likely that this ad hoc script does not mask out the live content drawn
    over a plate (the portrait, text, icons) the way the project's established sprite-sad passes
    evidently do (`docs/re/ui.md` line 132's own stated method - minimum mean on *opaque pixels of
    the sprite itself*, which should already exclude the plate's own transparent corners, but not
    content some *other* sprite later draws on top of it in the live shot). **None of this entry's
    91.2/87.5/79.9-86.8/84.8 numbers should be read as a confident rule-out or a confirmation
    against the stated <15 (clean) / 40-50 (atlas under light content) bar** - they are only
    relative, suggestive evidence from an uncalibrated tool. A trustworthy measurement still needs
    either the actual masked methodology behind the existing 17.8/82/etc. figures (not identified
    in this pass), or a search box tight enough to avoid the overlaid banner/rows entirely.
  - Shots kept under `cache/orig/w4next2-ui-captures/d91-20261111-100242/shots/` (not in git);
    see OQ-565's update above for the full list.
  - **F6 (2026-11-11), calibration attempted and not reached - the uncalibrated numbers above
    stay marked as such, none promoted to calibrated.** Wrote a fresh script (not the ad hoc one
    above) against the same `f15_selected_house.png` this packet already has
    (`E:\anno1503-worktrees\anno1503-UI-1\cache\orig\ui-1\d91-20261030-132532\shots\
    f15_selected_house.png`), decoding `VIEWINFOPIONIERMAIN_BK` id 974 from this PC's own
    `toolgfx/fenster.tex` (245 x 467, matching `data/ui/hud.txt`) and comparing it to the shot at
    its committed (783, 252): plain opaque-pixel mean **32.20** (112,547 px) - not 17.8. Excluding
    the two sub-sprites this packet's own K step draws over the same plate
    (`house_portrait`/`need_icon_0`'s rects) only moves it to **30.57** (99,247 px) - most of the
    gap is not those two overlays. Several "grey-key" readings (excluding opaque pixels whose R/G/B
    spread is within 5/10/15/20/30 of each other, i.e. desaturated/grey) barely move it either
    (32.19 down to 31.89 at the widest threshold tried) - so "grey-key" is very likely not a
    desaturation filter, and nothing in `tools/ui_layout.py` or `docs/re/ui.md` spells out what it
    is instead. **Conclusion: "grey-key" is not calibratable from what is committed** - it is a
    term this project's own docs use (`docs/re/ui.md` lines 155/174-176/206/251/655) but never
    define in code or prose beyond the name itself, and no artifact on this PC reproduces 17.8 for
    the one pair the review asked to calibrate against first. The id 1511/677/1128/1023/4 numbers
    for this OQ therefore stay exactly as the previous update left them: uncalibrated, non-decisive,
    not a rule-out of any candidate. **New QUESTION for the owner, since this blocks closing OQ-565
    and OQ-567 on sprite-sad evidence at all:** what "grey-key" means precisely (a specific key
    colour range, a per-sprite matte value read from the file, something else) - without that,
    future attempts will keep landing in the same uncalibrated place this one did.
  - **G6 (2026-11-11 fix review, finding 7): F6's QUESTION above is withdrawn - the fix review
    answers it with evidence, not a guess.** Grey-key is a desaturation key after all, exactly as
    F6's own 32.19-31.89 readings already suggested at a spread of 10-15: skip sprite pixels with
    alpha < 8, skip sprite pixels with |R-G| < 12 **and** |G-B| < 12, mean the rest's |ΔR|+|ΔG|+|ΔB|
    over 3 (the exact rule is now in `docs/re/ui.md` section 2, copied from a git-ignored reference
    script the fix review cites, not committed itself). Run with this rule, id 974 at (783, 252)
    gives **32.07** on both `f15_selected_house` and a second, independent shot
    (`f22b_help_house`) - matching the fix review's own figure to the second decimal, so this
    session's own implementation of the *rule* is faithful. **What still fails is the 17.8 itself:
    no kept artifact on this PC reproduces it**, and a calibration check against two *other*
    committed figures (plain sprite-sad, not grey-key: zoom_plus id 44 and compass_w id 48, both on
    `hud_idle_running`) also fails - this session's method gives 0.962 and 1.029 against the
    committed 2.885 and 3.088. The gap is therefore not specific to grey-key, to id 974, or to this
    one shot; it is some broader difference between this measuring method and whatever produced the
    committed figures (not identified here). Per the fix review's own instruction: an OQ closes only
    on a calibrated number, and this method is not shown calibrated, so OQ-565/567's own candidate
    numbers stay exactly as uncalibrated as before - this update supplies the grey-key
    *definition* (now written down, closing F6's open QUESTION about what the term means) without
    closing either OQ.
  - **H1 (2026-11-11, docs follow-up after the acceptance, finding 1): G6's calibration check
    above divided the wrong figures by 3, and the corrected check closes nothing but does narrow
    the gap.** The plain (non-grey-key) sprite-sad method is **per pixel** (|ΔR|+|ΔG|+|ΔB|, summed,
    not divided by 3); grey-key alone divides by 3. G6's 0.962/1.029 were the committed 2.885/3.088
    divided by 3 regardless, which only grey-key should be. Measured in the plain method's own
    unit, on both kept copies of `hud_idle_running`
    (`E:\anno1503-worktrees\anno1503-UI-1-F2\cache\orig\ui-1\shots\` and
    `...\d91-20261030-112532\shots\`): zoom + (`fenster.tex` id 44 at (959, 7)) gives **2.885**,
    compass west (id 48 at (965, 140)) gives **3.088** - both **calibrated**, reproducing the
    committed figures exactly on both copies. So the plain sprite-sad method is trustworthy for a
    new measurement after all; **the gap is specific to grey-key, to id 974, or to this one panel**
    - not a general problem with this session's tooling, as G6 concluded. The grey-key figure
    itself is unchanged and still **uncalibrated**: id 974 at (783, 252) measures 32.07 per channel
    (96.21 per pixel), not the committed 17.8, on both kept copies of `f15_selected_house`; the
    portrait (`Pioniere.tex` id 1 at (812, 355)) measures 45.52 per channel (136.56 per pixel), not
    the committed 34.2, also on both copies. Script: `cache/h1-sprite-sad-measure.py` on
    `task/W4-docs-h` (sha256 in this part's REPORTS entry). **This OQ stays open**: the id
    1511/677/1128/1023/4 candidates for row 2's own plate are untouched by this correction, and the
    row-18 grey-key figure (974, this entry's own subject) is still not reproduced by any kept
    artifact - closing either waits for the orchestrator's review, per this part's own rule.
  - **H4 (2026-11-12, after the part H review): F6's unit, and the id 1511/677/1128/1023/4/33
    candidates measured with the calibrated plain method (per pixel, alpha ≥ 8, every pixel, no
    stride, every search kept fully on screen).** Replaces the ad hoc/uncalibrated numbers below
    with calibrated ones; none decides this OQ.
    - **F6's unit.** F6's "plain opaque-pixel mean 32.20 (112,547 px)" and "30.57 (99,247 px)"
      above are **per channel**, not unitless: id 974 at (783, 252) on `f15_selected_house`,
      plain (no grey-key), measures **96.60 per pixel / 32.20 per channel**, n = 112,547
      (reproducing F6's own count and figure exactly). Excluding the `house_portrait`
      ((812, 355) 100×108) and `need_icon_0` ((794, 480) 50×50) rects, as F6 did, measures
      **91.70 per pixel / 30.57 per channel**, n = 99,247 (also reproducing F6's own count and
      figure). Both **calibrated**.
    - Replaces **78.7** (`fenster.tex` id 33, `INFOUNTERGRUND`, 220×466, committed, `docs/re/ui.md`
      §9.1, no position given): full search over x 765–800/y 220–300 (this entry's own earlier box)
      on `f15_kontor.png` and `r2_hud_kontor.png` gives **93.28** at (800, 299) on both shots, on
      the edge of that box but *inside* the on-screen-valid range (x 0–804, y 0–302); widened to
      x 745–804/y 200–302 (clamped to stay on screen) gives **92.61** at (801, 298) on both shots,
      **inside** the widened box. **Calibrated.** Does not decide the OQ: 92.61 is far above the
      clean-match bar.
    - Replaces **91.2** (id 1511, `FREMDERKONTOR_UNTERGRUND`, 245×468, `click_kontor_building.png`,
      ad hoc stride-4/6): the OQ's stated box (x 750–830/y 210–290) places part of this candidate
      off screen (x=830 would put 51 of the sprite's 245 px past the 1024-wide screen), so the
      on-screen-valid range for this sprite is x 0–779/y 0–300. Clamped to that range, the box
      gives **85.99** at (779, 289), on the edge of the valid range; widening (still clamped)
      gives **72.35** at (779, 300), the **true boundary** - no on-screen position exists further
      out. **Calibrated.** Differs from the part H review's own 83.38 at (800, 289): that position
      is 21 px off screen, which this search does not allow.
    - Replaces **87.5** (id 677, `STADT_BILANZ_BK`, 245×468, same shot): on-screen-valid range
      x 0–779/y 0–300. The stated box gives **88.57** at (779, 290) - matches the part H review's
      own figure exactly. Widened (clamped) gives **61.56** at (779, 300), the **true boundary**.
      **Calibrated.** 61.56 is a materially better match than 87.5/88.57 (closer to, but still
      above, the atlas-under-content range 40–50 `docs/re/ui.md` §2 states) - worth a second look,
      though it does not meet the clean-match bar and the review's own table did not search this
      widened box.
    - Replaces **79.9–86.8** (id 1128, `SPIELER_BILANZ_BK`, 245×468, `initial_view.png`): same
      on-screen-valid range. The stated box gives **78.22** at (779, 290) - matches the review's
      own figure exactly. Widened (clamped) gives **53.33** at (779, 300), the **true boundary**.
      **Calibrated.** Same note as id 677: 53.33 is close to the atlas-under-content range (40–50)
      and the strongest of the six candidates measured here, but still above it, and the widened
      box was not in the review's own table.
    - Replaces **~81–86** (id 1023, `NIX_BK`, 245×465, `click_kontor_building.png`): on-screen-valid
      range x 0–779/y 0–303. The stated box gives **93.32** at (779, 290), differing from the
      review's own 86.63 at (830, 290) (51 px off screen there, not allowed here). Widened (clamped)
      gives **88.08** at (779, 303), the **true boundary**. **Calibrated.**
    - Replaces **84.8** (id 4, `MAINUNTERGRUND`, 245×524, same shot): on-screen-valid range
      x 0–779/y 0–244 (this sprite is taller, so the valid range is smaller). The stated box gives
      **90.47** at (779, 244), differing from the review's own 85.11 at (830, 290) (both off the
      valid range there: x=830 is 51 px off screen, and y=290 would also put the sprite 46 px past
      the bottom of a 768-tall screen). Widening changes nothing - (779, 244) is already the
      sprite's own screen-edge placement. **Calibrated.**
    - **None of these seven figures decides OQ-567.** The two closest (id 677's 61.56, id 1128's
      53.33) are both on the true on-screen boundary, meaning no fully-on-screen placement of these
      sprites fits any better at this shot's own camera position - they are a materially stronger
      lead than the uncalibrated 87.5/79.9–86.8 suggested, but still above the clean-match bar
      `docs/re/ui.md` §2 states, so row 2's own plate search stays open; closing it waits for the
      orchestrator's review.
    - Script: `cache/h4-sprite-sad-measure.py` on `task/W4-docs-h`, sha256 in this part's REPORTS
      entry (H4). Independently reviewed: see the REPORTS entry for the verdict.
  - **Orchestrator, H4 review (2026-11-12): two leads for the next look, measured, not decisive**
    ([review](orchestration/reviews/2026-11-12-w4-next-2-part-h-review.md), round H4).
    - **Bottom-aligned placement.** The Kontor candidates' minima at (779, 300) and (779, 303) put the plate at the
      screen's bottom-right corner. `MAINUNTERGRUND` id 4 sits the same way at (779, 244), since 244 + 524 = 768. So
      that boundary is plausibly the plate's real draw position, not a search cut short.
    - **Id 974's committed (783, 252)** puts 4 of its 245 columns past the 1024-wide screen's right edge. On
      `f15_selected_house`, grey-key at (779, 252) gives 31.69 per channel. A grey-key full search over x 740–779,
      y 200–301 finds **23.15 per channel at (778, 300)**, bottom-aligned again. Neither is the committed 17.8.

## OQ-568: PlayRunner::one_turn() interrupted by stop() mid-delay drops the turn's queued commands (W4-NEXT-2 P, 2026-11-11)
- **Status:** open (QUESTION, not changed; re-review of `3f3dd4d8` on the Windows host).
- **Area:** `src/app/src/play.cpp`, `PlayRunner::one_turn()`/`stop()`.
- **Question:** `one_turn()` sleeps out `delay_ms_` in `poll`-sized slices, checking `stop_` each
  slice, and returns immediately once `stop_` is set - *before* it drains `queue_.take()` (the
  window's posted commands) or the script's commands for that turn index. A command posted while
  `delay_ms_ > 0` and resolved by a concurrent `stop()` during that sleep therefore never becomes
  part of any turn: it stays in the queue, which is destroyed with the runner, so its result is
  silently "lost" rather than ever reaching `Applied`/`Rejected`. `set_turn_delay()` is called only
  from tests (`play_test.cpp`, 40/1500/1000 ms; `grep` found no production caller, so `delay_ms_`
  defaults to and stays 0 in ordinary play and in `--play`'s own wiring) - so this is reachable only
  when a test or a future feature deliberately sets a nonzero delay and stop() races it mid-sleep.
  The W4-NEXT-2 K/M review-fix commit (`3f3dd4d8`) worked around the same underlying gap in the
  command-boundary test by switching it to `run_n()` (synchronous, bypassing `loop()`/`delay_ms_`
  entirely) instead of fixing or documenting this path.
- **What we know:** by itself this cannot regress ordinary single-process play (delay is always
  0 there); it only matters to a caller that (a) sets an artificial delay and (b) needs every
  posted command to reach a terminal, observable outcome before teardown - which might matter to
  a future lockstep/resync path that reuses `PlayRunner` with deliberate latency injection.
- **How to resolve, options:**
  - **(a) Leave as is: stop() means "abandon in-flight work", intended.** A session that is
    stopping does not owe outstanding posts a resolution; the artificial delay is a test knob, and
    tests that need every command's outcome already avoid this by using `run_n()` directly (as
    `3f3dd4d8` now does). **Recommended**: smallest, matches "stop() is teardown", and nothing in
    `CommandQueue`'s own contract documents or tests a stronger guarantee today.
  - **(b) Drain the queue once more after the delay loop exits on `stop_`,** before returning, so a
    command posted before `stop()` still gets applied in the turn that was already underway. Changes
    observable behaviour (a stopped runner can still mutate world state once more) - would need its
    own test and a note in `play.hpp`'s contract comment.
  - **(c) Document the gap explicitly** in `PlayRunner::stop()`'s doc comment and `CommandQueue`'s,
    without changing behaviour, so a future caller of `set_turn_delay` knows not to rely on
    draining. Can combine with (a).
  - No option has been implemented; this entry only records the question per the W4-NEXT-2 packet's
    instruction not to change runner behaviour silently.

## OQ-569: Row 18's need-icon row — only icon 0 measured, the per-good index formula is open (W4-NEXT-2 K, 2026-11-11)
- **Status:** open (blocks drawing icons 1/2 of the need-icon row).
- **Area:** UI / RE evidence, `data/ui/hud.txt`.
- **Question:** `f15_selected_house` shows three 50x50 goods icons below the portrait (food,
  leather, a third brown/wood good), the house's "needs". `WARENICONS_BEDARF` id 727 (`fenster.tex`,
  `inc.txt` line 2110) sprite-sad matches the first one: mean 39.3 at (794, 480) - in this
  project's established good-match range. The other two are the same size in the same row but no
  second or third tex id was tried against them yet; `inc.txt` lists only one `WARENICONS_BEDARF`
  id and one `_GREY` variant (741, for the unmet-need state - itself not verified against a shot
  where a need is unmet), not a per-good array the way `construction.txt`'s
  `cell_icon_tex_id = THUMBNAIL* + 3*record_index` formula gives the 148 unlocked-cell icons their
  own ids. Whether the three need icons come from three separate, as-yet-unidentified ids, or from
  one id selected by the house's configured need-goods list at a stride not yet found in `inc.txt`,
  is unresolved.
- **How to resolve:** a fresh Wine/native capture isolating each of the three icons (ideally a
  scenario where the goods differ from `f15_selected_house`'s, to see which ids change), or
  disassembly of the house-info panel's draw path for the need-icon-to-tex-id mapping. Until then
  only `need_icon_0` (id 727) is in `data/ui/hud.txt`; icons 1 and 2 are not drawn.

## OQ-570: Row 18's "tab" (VIEWINFOPIONIER_TAB, id 975) does not sprite-sad match its visible position; no close button exists in this capture (W4-NEXT-2 K, 2026-11-11)
- **Status:** open (the tab is not drawn; the close button is resolved as "none exists here", not
  open).
- **Area:** UI / RE evidence, `data/ui/hud.txt`.
- **Question (tab):** `VIEWINFOPIONIER_TAB` id 975 (`fenster.tex`, `inc.txt` line 2165, 42 x 46)
  decodes to a grey/stone-carved "?" glyph in its own idle colouring (saved at
  `cache/w4-next-2/tab975.png`). The live capture `f15_selected_house` shows the same "?" icon's
  position (visually at about x=904-939, y=185-230, the third of four tab icons under the minimap)
  rendered **gold/lit**, not grey - the currently-active info tab is apparently tinted or uses a
  separate asset for its lit state. Sprite-sad against id 975 at that position gives mean 116.7
  (worst tried: (911,186)) - far outside this project's established good-match range (contrast
  `pionier_bk`'s 17.8, `need_icon_0`'s 39.3) - because colour, not position, is the mismatch.
  `cache/w4-next-2/sad_search.py`'s full-row and full-column searches found no better position
  either. No second "lit" tex id for this icon has been found in `inc.txt` yet.
- **What we know:** the icon's *position* (that it is the third of the four top tabs, under the
  minimap) is visually unambiguous from the shot; only the colour-state asset id is unresolved, so
  this is not a guessed layout - sprite-sad cannot currently confirm the position because it
  compares raw colour, not shape/alpha.
- **Close button:** not found anywhere in `f15_selected_house` - the panel's visible chrome ends
  at the need-icon row (y <~ 530); the region around `INFOEXIT` id 38's own measured position
  (984, 725, for the *different* `r2_info_pioneer_house` screen) is bare terrain in this shot
  (`cache/w4-next-2/infoexit_region.png`). Row 18's own panel has no dedicated close widget in
  this capture; dismissal is Escape or a click elsewhere, which K-1/K-3 already decided and
  implemented. This is a negative result, not an open question: no close-button element is added.
- **How to resolve (tab only):** a fresh Wine/native capture with construction-menu docs' own
  tab-highlight conventions in mind (`docs/re/ui.md` may already record a lit/gold variant id for
  another tab in the same four-icon row - not checked yet), or disassembly of the tab-highlight
  draw call. Until then the tab is not drawn.

## OQ-571: 01_1024_easy_256's growth under our sim depends on Rules::house_updates, and its shape still differs from the co-developer's own numbers (W4-NEXT-2 X, 2026-11-11; corrected by F6, 2026-11-11)
- **Status:** open.
- **Area:** sim / population, production.
- **Note:** this number continues from `task/W4-ui-4`'s OQ-568/569/570 in this packet; renumber at
  merge if the branches collide.
- **Question:** the co-developer's shared test list (`docs/research/shared-test-list.md`) gives his
  own code's numbers for `01_1024_easy_256` - the only one of the five shared scenarios that loads
  in our sim at all (the other four each refuse with their own already-known unsupported-feature
  reason): residents 230/230/276/322 and a town-store change from the 10-second mark. Our sim
  (`anno-sim-replay population`, headless, no player action, every town counted), **re-measured at
  the play mode's own step (10 ms, `sim::multiplayer_step_ms(100)`) after the 2026-11-11 review
  found the first pass used 100 ms:**
  - **`Rules::house_updates` off (this engine's default; the House tick is an exact no-op by
    rule, `config.hpp`'s own comment):** residents flat at 230, store flat at 150 tons, at every
    one of the four checkpoints (0/10/30/60s). Expected under this rule setting, not itself a
    finding.
  - **`Rules::house_updates` on:** residents 230/230/230/**332** - growth happens, but only
    between the 30s and 60s checkpoints, not from the first 10-second mark as the co-developer's
    own numbers show. Town store 150/150/149/147 - a small decline, not the rise his own numbers
    show either.

  Neither of our two readings, nor the co-developer's, is the reference (the original's own
  column is NOT_RUN - see the same doc, section 3), so this is a difference between two
  reimplementations (now three readings, counting both rule settings), not yet known to be a
  defect in any of them.
- **What we know:** the scenario loads and runs clean (`check_invariants clean` at every
  checkpoint, **now actually confirmed by `cmd_population` itself**, not just `cmd_scenario` - the
  2026-11-11 review's finding 3 was that `cmd_population` never called it before this
  correction). The co-developer's own numbers are explicitly "what Open1503 gives today... the
  thing to check, not the reference" (his own note), so a difference does not by itself say which
  side (if either) matches the original.
- **How to resolve:** the original's own number for this row (the Wine-runner navigation to load
  a *named* scenario file, not the random "New game", is itself not found yet - see
  `shared-test-list.md` section 3); or RE/sim-side investigation of whether this scenario's 46
  houses should show population growth in the first 60 seconds at all, and if so on what timing
  (a scenario-specific script/seed effect, not necessarily a general population-tick gap; the
  30s-to-60s jump under `house_updates` on is itself a lead for where to look). Not diagnosed or
  changed here - measurement only, per this packet's own instruction for part X.

## OQ-552: The original's placement predicate for a mine ("with deposits") (MAP-EXTRACT-1, 2026-11-06; SETTLED 2026-11-07)
- **Settled (owner decision option 1, byte evidence).** The original has NO deposit test at mine placement. The player path (AnnoFrame cursor `0x10047170` slot, City::Build `0x100276a0`, island slot `+0x6c` = `AnnoWelt 0x1007c790`, AnnoGame `0x10008920` / `0x10008f90` / `0x10009199` to `0x10008a80`) reads the type's HIGHMAP table (`type +0x234`), the island's terrain and objects and the coverage chunks, and no ore object and no deposit container; the lookup `0x100787c0` is reached only from `0x1006ddf0` (the mine's attach `0x1006e299`, discarded result, and its production step `0x1006dfb4`). The unicorn run of the placement code accepts class-0x3000 sites on an island that has no ore at all (`placement_emulate.py mountain 3000 7`: 1,080 accepted, 0 mismatches). Evidence table: `docs/sim/salt-extraction.md` section 22. The sim therefore accepts, charges and creates such a mine unbound and idle (policy B, which refused it, is replaced).
- **Still true:** the help texts of both editions say a mine can only be built on mountains with deposits; they describe the intent, the shipped GOG 2.0.0.5 code does not enforce it at placement. The History Edition files were NOT FOUND on this machine, so GOG-versus-HE is NOT_RUN and the HE statements are help-text-only.
- **Known UI-only refusal our emulator does not cover:** the cursor consults island slot `+0x64` (`0x1008b950`, an overlay-height check) for the footprint; it is part of the UI cursor, not of the command path, and is not modelled.
- **The AI:** `CompLogic.dll 0x1002352a` and `0x100302a5` call the same deposit container slot and test the result, but they sit in functions (around `0x10023480` and `0x10030238`) that first fetch an existing object and return early if it is null, then return a number: they look like evaluators of an existing mine. Their use before placement is **unread (U)**; no claim is made that the AI checks for a deposit before it places a mine.
- **Also UI-only and unidentified:** `AnnoFrame 0x10044f90` (reached from the cursor) calls island slot `+0x118` (the `+0x28` object container) over the footprint rectangle and queries each result; what it checks is unknown. Next to the `+0x64` overlay check above.

<!-- OQ-553 caveat 2 closed in section 24.3 of docs/sim/salt-extraction.md: ore slots +0x88 and +0x8c and the finder do not read +0x2c. -->
## OQ-553: Discovery of a deposit: does an undiscovered deposit refuse the placement or only stop production? (2026-11-06; SETTLED for code paths 2026-11-07)
- **Settled for code paths.** The deposit lookup `0x100787c0` does not read the discovery mask (`ore object +0x2c`): it matches by goods, reach and remaining amount only. The mask is read by the reveal / claim loops and the draw gate `0x10063490` (a dead stub); mining needs no mask. The "must be discovered first" sentence of the help text is not enforced by any path read. Policy: the sim does not consult discovery (unchanged). History Edition not available here (NOT_RUN). Caveat: this rests on one DLL set (GOG) and on the lookup code itself not reading the mask; that the object's +0x88 getter ignores the mask is unverified, and the reveal / claim / stub statements are from the research agent only.

## OQ-555: Load order of ore objects against mine records, and the saved-city location (MAP-EXTRACT-2 part A, 2026-11-07; OPEN)
- **Known** (`docs/sim/salt-extraction.md` section 24.2): ore objects (`OCCUR`) and cities (`STAEDTE`, whose `PROD` chunk holds the mine records) are both read by Y's chunk reader `0x10089130`, in file order. The checked scenarios have OCCUR and no STAEDTE; the Y writer does not write STAEDTE.
- **Open (U):** where saved cities live, the savegame chunk order, and what creates scenario mines (candidate: the `PROD2` handler `0x1008957d`). If OCCUR came after PROD, every mine would load unbound and idle. No save file exists on this machine to test.

## OQ-554: The quarry's "any mountain" rule (2026-11-06; PARTLY SETTLED 2026-11-07)
- **Settled:** quarries share the class-0x3000 placement path with the mines (their own HIGHMAP table in the type record) and no deposit lookup runs at placement.
- **Open:** how stone and marble reach the quarry worker (the quarry's production source); island slot `+0x64` / `0x1008b950` (the overlay-height check in the cursor); `AnnoFrame 0x10044f90` (cursor; island slot `+0x118`, the `+0x28` container, over the footprint; what it checks is unidentified); the caller of deposit slot `+0x80`. Quarries stay `Unsupported` in the sim.

## OQ-572: Can wildlife candidate collisions exhaust the draw modulus? (WILDLIFE-RE-1a, 2026-11-12; OPEN)
- **D:** `AnnoWelt.dll 0x1009366f` draws modulo remaining candidates; `0x100936c5` decrements that count before the category-0 collision lookup, and `0x100936e6` retries without an explicit zero check.
- **U:** whether valid shipped chunk lists guarantee a free candidate before count reaches zero. Future port needs the content/list invariant or an explicit disposition, not a guessed retry. See [wildlife.md](re/wildlife.md).

## OQ-573: Which animal path releases its occupied HIRSCH spawn record? (WILDLIFE-RE-1a, 2026-11-12; OPEN, 1b)
- **D:** `AnnoWelt.dll 0x1009384f` stores the created figure id; `0x1009385c` sets spawn byte +8 bit 0x40. The sweep counts and retains occupied records without terrain reevaluation.
- **U:** exact movement/death/removal callback that clears occupancy, and whether stale ids can leave permanent occupied records. Read with the animal classes in 1b; do not infer a global living-animal cap from this record count.

- **2026-11-12, WILDLIFE-RE-1b (D, settled for inspected paths):** animal cleanup +0x110 (`AnnoWelt.dll 0x10050d70`, `0x10052b40`) calls island +0x148 (`0x1008bc80`–`0x1008bde5`). It finds category 0 by the saved home rectangle and clears byte +8 bit 0x40 at `0x1008bdd9`, without comparing or clearing id +0xc. HP death calls cleanup immediately (`0x10034a82`); movement across chunks does not. Immediate manager deletion skips this cleanup (`0x100974b0`–`0x10097553`), so a still-attached victim can leave an occupied record; ordinary-game reachability is OQ-579. The hunter's ended-victim path follows prior HP cleanup. See [wildlife.md §6](re/wildlife.md#6-spawn-release-oq-573).

## OQ-574: What happens when a wildlife cave has no entrance? (WILDLIFE-RE-1a, 2026-11-12; OPEN)
- **D:** creation helper `AnnoWelt.dll 0x10092d1f`-`0x10092d21` skips position initialization when type slot +0x98 returns zero, then reaches species selection and creation.
- **U:** whether original data guarantees an entrance for every admitted TIERHOEHLE or a caller prevents the case. No fallback coordinate is evidenced. Check content before implementing the later port's behavior.

## OQ-575: Do animal creation and attach add transitive draws? (WILDLIFE-RE-1a, 2026-11-12; OPEN, 1b)
- **D:** helper's direct draws are `AnnoWelt.dll 0x10092d8b` (non-cave position) and `0x10092e96` (species). Manager creation at `0x10092f5b`, property +0x2f at `0x10092fe2`, operation 0x45 at `0x10092ff9` and island attach at `0x10093002` invoke downstream figure behavior.
- **U:** extra world draws or state effects in those animal constructors/handlers. The table in wildlife.md is a complete direct-call inventory for the three read paths, not a lifecycle total. Audit in 1b before reference vectors claim the total.

- **2026-11-12, WILDLIFE-RE-1b (D/U, narrowed):** manager slot 0 is `AnnoWelt.dll 0x10097250`; kinds 49/51 choose WildTierNew through `0x1009a4a1` → `0x10052c10`. Its handlers save home coordinates (`0x10052aa0`), set carried goods to 0x45 (`0x1002ff40`) and attach island (`0x10035c10`). Constructor quantity 0x200 is an addition, not a capacity (`0x1002ff50`). No further direct world draw occurs in these selected bodies; action-start draws occur later. Transitive type/search/callback closure is explicitly NOT certified: OQ-578 retains it before lifecycle reference vectors. See [wildlife.md §5](re/wildlife.md#5-construction-and-attach-oq-575).

## OQ-576: What player-facing mode controls loaded wildlife goods filtering? (WILDLIFE-RE-1a, 2026-11-12; OPEN)
- **D:** HIRSCH loader `AnnoWelt.dll 0x100947d3`-`0x100947ef` queries world +0x10c(-1). Getter `0x100a3790` reads bit 0 at world +0x69cc. Set means replace entry goods by sentinel 0x00ff; clear preserves entry u16 +6.
- **U:** the mode's named gameplay meaning and its initialization/writers. Retain the exact branch without labelling it a scenario/editor/multiplayer setting until those writers are read.

## OQ-577: Unassigned HIRSCH entry/object bits and bytes (WILDLIFE-RE-1a, 2026-11-12; OPEN)
- **D:** loader `AnnoWelt.dll 0x100946c0`-`0x10094873` consumes entry coordinates, entry byte 4 bit 0 and entry u16 +6. Its sixteen-byte allocation initializes category +0xa, packs position, clears occupancy, and writes timestamp/goods; it does not initialize byte +0xb or figure-id +0xc. Packed-position bit 7 is preserved.
- **U:** meaning of entry byte 4's other bits, byte 5, object bit 7 and byte +0xb; initialization invariants outside these reads. Do not manufacture serialized fields from allocator leftovers. Resolve only when a consumer/writer is found.

## OQ-556: A hemmed-in stand whose start sub-cells are dead pockets for the forward walk home (MAP-EXTRACT-2 T3-Q2, 2026-11-09; SETTLED 2026-11-11)
**Verdict: the sim matches the original.** Read-only disassembly of GOG `AnnoWelt.dll`, SHA-256 `f220a878510f740c4cfb7224ade0a260e9a0fd7e99113e1201e7a37c0dfa6ae2`, shows that each original start-flood call at `0x10003aa0`-`0x10003d81` seeds one selected, quantized sub-cell, including a selected cell whose own walk-mask bit is blocked (`0x10003b68`-`0x10003b98`), then expands cardinally at `0x10003ba2`-`0x10003cb6` and writes the edge keys at `0x10003cbc`-`0x10003d75`. The four cardinal admissions are `0x2111` at `0x10006a81`, `0x8444` at `0x10006c69`, `0x4888` at `0x10006dd0` and `0x1222` at `0x10006e8c`.

For the real `endless02` island-12 object 3110 at tile (322,770), walk code 4 and mask `0x139`, the nine derived keys are: `(0,0)=d000`, `(1,0)=c000`, `(2,0)=c000`; `(0,1)=3000` (blocked), `(1,1)=f000`, `(2,1)=c000`; `(0,2)=3000` (free), `(1,2)=3000` (free), `(2,2)=7000`. The original start set includes all three questioned seeds `(0,1)`, `(0,2)` and `(1,2)`, including blocked `(0,1)`. For each of the three affected homes it finds no goal from those three seeds and reaches a goal from each of the other six sub-cells. The homes are: 51539607568, type 3107, origin (337,766), entrance (338,767):(1,0); 51539607576, type 3103, origin (336,770), entrances (337,771):(0,2) and (337,770):(1,1); and 51539607579, type 3107, origin (334,758), entrance (334,759):(2,1).

Goal setup is `0x10003f91`-`0x1000415f`, with the goal mark at `0x10004065`-`0x10004070` and the key helper call/store at `0x10004137`-`0x1000414b`. The search pop loop at `0x10004749`-`0x10004794` calls the goal-test dispatcher `0x10003220`; the dispatcher loop is `0x10003708`-`0x1000373d`, whose indirect call at `0x10003737` invokes the installed callback. The home entrances and callback are installed at `0x10057ae0`-`0x10057bbe`; the installed first-goal stop callback is `0x10054240`. A no-path result takes the original failure branch at `0x10053d20` / `0x10053f50`. The former reverse-route workaround is therefore non-original: the original also performs this forward search and accepts the same ~1.5 % no-path result. No behaviour change follows from this answer. Evidence and the unchanged measured counts: `docs/sim/population-live.md` section 27.2.

## OQ-578: Wildlife's transitive world-draw closure and runtime type interfaces (WILDLIFE-RE-1b, 2026-11-12; OPEN)
- **D:** animal creation handlers and the two animal/route control models have an addressed direct-draw inventory in [wildlife.md §7](re/wildlife.md#7-routes-stand-selection-and-exact-walk-draws). Selected manager creation is `AnnoWelt.dll 0x10097250`; New's searcher comes from `0x10035d50` (world class query 0xc00), path conversion is `0x10052640`, resource completion calls island +0x110 at `0x10032f68`, and motion-storage release calls manager +0x50 through `0x10030030`. These are indirect-call boundaries, not evidence of zero further draws.
- **D/U:** AnnoGame.dll figure-type tables `0x10021d10`/`0x10021e8c`/`0x10021f58` have HP getter `0x1000fce0` and single-argument float getter `0x1000fd10` at +0x64. AnnoWelt's duration calls at `0x100513e0` and `0x10032ef0` use a different argument profile. The actual runtime receiver bindings/adapter must be established before treating equal offsets as identical APIs.
- **Acceptance:** bind those receivers from their construction/query path; follow the selected type, search, resource and storage-release callees, record every world +0xb4 call or prove its absence on that closure. Then supersede the U row of the draw table. The six candidate draws per ordinary walk are settled; a complete creation-to-removal transitive total is not. Do not make zero-filled reference vectors for the unresolved calls.

- **2026-11-12, WILDLIFE-RE-1c (D, narrowed, still OPEN):** hunter JAEGER figure table `AnnoWelt.dll 0x100c4950` resolves pursuit slots +0xe8/+0xd0/+0xc8/+0xcc to `0x100354b0`/`0x100a3930`/`0x1003acc0`/`0x10034df0`. The selected +0xd0 is a null stub. World target eligibility `0x100a6b70`, geometry `0x100a65e0`, path callback `0x100575d0`, firing `0x10035570`, queue `0x100adef0` and figure-hit arm `0x100adb80` contain no direct world draw. Trapper and hunter use the same route 13; their ticks/nearest-goods search add no direct world draw. Wolf overrides add completion draws at `0x100534bb` (parity) and `0x100534e4` (%7), plus inherited walk/idle draws; prey choice itself is nearest with id filtering. Actual projectile/type/search/storage callback closure and arbitrary external configuration remain outside this packet. See [wildlife.md §§8–10](re/wildlife.md#8-hunter-approach-and-the-resource-walk-class-label); this is not a claim to close OQ-578.

## OQ-579: Can ordinary gameplay immediately delete an unended attached animal? (WILDLIFE-RE-1b, 2026-11-12; OPEN)
- **D:** manager `AnnoWelt.dll 0x100974b0` with flag 1 goes through `0x10097520` to the deleting destructor, without figure +0x110; animal destructor paths `0x10050e00` and `0x10053810` free storage without island +0x148. An already HP-ended hunter victim has released occupancy earlier (`0x10034a82`).
- **U:** which normal gameplay callers, if any, pass an unended, still-island-attached animal to that deletion path. Prove a reachable caller/state or establish a caller invariant before claiming the path-level occupied-record leak occurs in an ordinary game. No automatic sweep repair is evidenced.

## OQ-580: Reachability of Old WildTier and final route/job name correspondence (WILDLIFE-RE-1b, 2026-11-12; OPEN)
- **D:** kinds 49/51 use New (`AnnoWelt.dll 0x1009a4a1`); Old constructor `0x10050db0` installs `0x100c653c`. Its route factory `0x10050c10` builds table `0x100c646c`, based on `0x100c7348`; generic factory `0x1003b0e0` returns null for route 62. Ten-slot tables `0x100c64ec` and `0x100c64c4` implement random walking and wildlife idle completion; their structural labels are tJobWalkRandom and tJobSteheWildTier.
- **U:** a runtime construction/load path for Old, and an HE body/profile confirmation of these newly located route/job names. HE is NOT_RUN on this Mac. Preserve the addressed GOG behavior independently of the labels; do not run Old route randomness and New state randomness for the same figure in a later port.

## OQ-581: Which external callers activate New animal behavior/herd configurations? (WILDLIFE-RE-1b, 2026-11-12; OPEN)
- **D:** default constructor `AnnoWelt.dll 0x10052c10` sets behavior 4/configuration 4. Setters `0x10052440`, `0x100525e0` and property handler `0x10052aa0` handle target/configuration/herd fields. Behavior copy 7 adds the conditional pre-walk draw (`0x10051515` %6); behavior 5 can center walking on a target and filter habitat candidates (`0x100514b6`, `0x1005121d`). Configuration bit 0x10 chooses current-position rather than home bounds (`0x10052270`, `0x1005158b`).
- **U:** which ordinary callers set those values, and their ordering relative to tick, death and follower changes. Predator-specific control belongs to 1c. The 1b table retains the conditional draw without inventing a chance that default behavior changes to 7.

## OQ-582: Exact original floating walk vectors across reference hosts (WILDLIFE-RE-1b, 2026-11-12; OPEN, reference 1d)
- **D:** `AnnoWelt.dll 0x10050fb0` and `0x100541f0` construct float sine tables using accumulated x87 angles and fsin, then copy entries 384..511 to 512..639 (source = destination minus 0x200 bytes), not a periodic first-quarter wrap. `0x10058360` combines them with radius draws and stored float results; the facing shift wraps as a byte before the 511 mask. The moduli/order and hand-derived radius/index controls are in wildlife.md.
- **U:** the exact reference rounding/precision needed to reproduce the original vectors on the later script's host. Reading this algorithm does not prove Python/libm or a new fixed-point approximation bit-equivalent. Before vector acceptance, choose the evidence-backed original evaluation/rounding contract; keep any adaptation separate and explicit. No reference script is introduced in 1b.

## OQ-583: Fresh cross-edition confirmation of the wildlife resource-walk class name (WILDLIFE-RE-1c, 2026-11-12; OPEN)
- **D:** GOG AnnoWelt.dll table `0x100c6514` has ten slots and only its start differs from the production-resource table `0x100c44c0` (9/10 equal); start `0x100594b0` uses the animal search rectangle/goods, while `0x10058ae0` uses its home building. Old animal factory `0x10050c70` installs `0x100c6514`. This is a resource walk in the animal's route, not the hunter route's pursuit step `0x100c7060` / `0x10057690`.
- **U:** HE86 `0x10148c84` is the supplied tJobWalkRohstWild name/base tJobWalkRohstProd label, not a fresh body-level equivalence proof. Other GOG kind-7 tables inherit the same nine slots. HE reading is NOT_RUN on this Mac. Re-check the cross-edition start profile or runtime type identity before treating the structural name as RTTI proof; the addressed GOG behavior is retained independently.

## OQ-584: Target-id reuse between pursuit/attack/corpse steps (WILDLIFE-RE-1c, 2026-11-12; OPEN)
- **D:** hunter route `AnnoWelt.dll 0x1005c610` and wolf actions store u16 target ids and repeatedly call manager +8. Hunter take `0x100547e0` / wolf take `0x10033030` award only when that lookup returns an ending, non-removal-guard victim. An absent id awards nothing. The later calls do not compare a generation token or re-run the initial goods/species filter (`0x10054ce0`, `0x10056b10`, `0x100531e0`).
- **U:** whether normal manager allocation/tick/event ordering can reuse the same id before a delayed hit or later step rechecks it, and whether a different object can then satisfy the later predicate. Trace that ordering or run a controlled original case before claiming a lifetime-wide exactly-once target identity guarantee. Do not invent a generation check as an original rule.

## OQ-585: Zero-HP prey type130 and predator corpse progression (WILDLIFE-RE-1c, 2026-11-12; OPEN)
- **D/P:** extended prey table `AnnoWelt.dll 0x100c68b8` includes type130; FigurenHeader.dat type130 is HIRSCH with LOGIC maximum HP0. Wolf attack completion `0x100531e0` tests HP<=0 after damage, but shared setter `0x100349c8`–`0x100349d2` skips a nonpositive write when old HP is already nonpositive. It therefore does not newly set ending bit2. Corpse consumption `0x10033030` removes/adds quantity only when ending bit2 is set.
- **U:** which original creation/load path admits a living, targetable type130, and the resulting whole state-machine progression. The common positive-HP lethal-hit result does not settle that case. Preserve the observed predicates; do not add a zero-HP death/consume fallback without evidence.

## OQ-586: Paused prey when a wolf's attack is interrupted (WILDLIFE-RE-1c, 2026-11-12; OPEN)
- **D:** wolf attack start `AnnoWelt.dll 0x10053154` calls prey +0x88(4,1), stopping New-prey motion through `0x100524ae`. Wolf cancellation `0x100533a0` selects target release `0x10053260` for current state30, and claim release for26, but not attack state31. Target release +0x88(4,0) can restart stopped New prey (`0x100524db`–`0x1005250e`).
- **U:** whether another cleanup/continuation path restores a still-living paused prey when the attacker is removed or interrupted in31, and which original ordering reaches this. Follow that lifetime path before implementing recovery; the local cancellation body alone does not authorize an invented unconditional unpause.

## OQ-591: Fresh HE-name confirmation of the five whaling classes (WHALE-RE-1a, 2026-11-13; OPEN)
- **D:** GOG AnnoWelt.dll factories/constructors establish whaler building `0x100c9418` (`0x100746a0`), whale figure `0x100c5f98` (`0x1004f410`), whale route `0x100c7218` (`0x1005d9d0`), whaler route `0x100c72a8` (`0x1005df70`) and WALSYMBOL occurrence `0x100c7e70` (`0x10066f20`). Sizes, slot comparisons and call roles are in [whaler.md §2](re/whaler.md#2-gog-class-identities-and-confidence). GOG RTTI names are absent in analysis/pe_symbols.json.
- **U:** the supplied HE labels tProdWalfang/tBewohnerWal/tRouteWal/tRouteWalfaenger/tOccurrenceWal have not been checked against the Windows-only HE86 module this run. These are strong functional/structural GOG matches, not a fresh cross-edition slot-profile proof. Re-check the HE tables when available; the addressed GOG behavior does not depend on guessing their spelling.

## OQ-592: Whale-source placement and island property16 policy (WHALE-RE-1a, 2026-11-13; OPEN)
- **D:** occurrence factory `AnnoWelt.dll 0x10094e00` selects tOccurrenceWal for WALSYMBOL kind147. Create `0x10095100` installs the supplied source position; WHALE loader `0x10066c00` skips reconstruction when island property16 is nonzero (getter `0x10087c30`, island byte+0xc3). Replenishment `0x10066e50` itself has no corresponding property test and uses the occurrence centre. Whale creation `0x10067000` requires 1<=x<world.width-1 and 1<=z<world.height-1, without a local sea-depth or random-ocean-position test.
- **U:** the named purpose/writers of byte+0xc3, its outer scheduling effects, and the upstream source-placement/terrain policy that makes the supplied centres legal sea positions. Do not label this a global wildlife-disable switch or invent random sea placement from these local bounds. Read the actual source-creation callers/record inputs and policy writers before closing this point.

## OQ-593: Whaler boat-request command, charging and recovery contract (WHALE-RE-1a, 2026-11-13; OPEN)
- **D:** enqueue `AnnoWelt.dll 0x10073b40` limits the request count to1, initializes active/progress/sequence and charges through ship type/owning interfaces. Tick `0x10073720` advances active progress by853 toward25600, resolves1511 and consumes the queue head even if launch returns null. Launch `0x10073d50` refuses when selected boat index!=-1; a deterministic candidate search is a preference, not an unconditional success prerequisite, since the initialized base vector remains the fallback.
- **U:** the complete public command/UI caller contract, legal enqueue conditions, cancellation/refund behavior and recovery after failed creation or an existing selected boat. The literal tick does not authorize a modern automatic-free-boat rule, silent refund, or retry queue. Read those callers before implementing the requested-boat flow; unchanged original costs alone do not prove it.

- **2026-11-13, WHALE-RE-1b, D/U:** AnnoFrame command0x71 (`0x1005d890`, dispatcher `0x100600be`, handler `0x1005d810`) reaches production helper `0x10059bb0`, which checks +0xdc before enqueue +0xe0 at `0x10059bd5`. The inspected four-module call inventory identifies no other whaler enqueue caller. `AnnoWelt 0x10073c10` checks money/goods; `0x10073b40` checks count>=1 before debit. Original1511 costs600 gold,12 wood,7 rope (AnnoGame `0x1000fca0`/`0x1000fd20`, LOGIC+0x16/+0x20/+0x21 and BAUWARE). No automatic replacement in the whaler tick or boat/home detach (`0x10043c80`, `0x100745a0`); a paid request can still fail at launch and be consumed without retry/refund there. Public command and these refusal/recovery paths are settled; cancellation/refunds outside this flow and external AI command policy remain unread. See [whaler §§8–9](re/whaler.md#8-boat-request-callers-charge-and-recovery-oq-593).

## OQ-594: Whaling indirect draw and float closure before complete reference vectors (WHALE-RE-1a, 2026-11-13; OPEN)
- **D:** direct bodies `AnnoWelt.dll 0x10066c00`, `0x10066e50`, `0x10067000`, `0x10073720`, `0x10073d50`, `0x10074880`, route preparation `0x1005d9d0`/`0x1005df70` and return credit `0x1005deb1` have no direct world+0xb4 draw. Whale route installation `0x100334f0` only stores its pointer. Whaler route45 shares the four hunter pursuit/take jobs but uses ship movement and its kind8 return job `0x10056870`.
- **U:** the complete selected sea-search/movement, type/animation, projectile/event and nested-load callback closure, and exact cross-host original float/path evaluation needed for full vectors. This is the whaling-specific continuation of OQ-578, not evidence that every indirect call draws zero. Keep the direct ledger and unresolved transitive total separate; whale life after creation is the next read, not silently simulated here.

- **2026-11-13, WHALE-RE-1b, D/U:** Direct motion/return bodies on ship table `0x100c4fc0` are enumerated with address ranges in [whaler §9](re/whaler.md#9-route45-movement-callbacks-and-extended-draw-ledger-oq-594): return start `0x10056870` and goal callback `0x10054270` have no direct world draw. Ship attack `0x1003d450` draws at `0x1003d615` for firing-position index (modulus1 for original1511), unlike the land hunter callback. Whale walk `0x10058680` consumes five draws, including discarded `0x100587c8`; route transitions `0x1005d920`/`0x1005d950` draw none. Sea-search receiver world+0x6ab0 is identified. OQ-594 remains OPEN for complete expansion/ties, island geometry, activation/projectile/type/nested-load callbacks and float closure; direct absence is not transitive absence. OQ-595 isolates sea legality.

## OQ-595: Sea-navigation legality and complete search closure (WHALE-RE-1b, 2026-11-13; OPEN)
- **D:** whale rectangle `AnnoWelt 0x1004ed00` is centered on current position with radius30, world clipping; walk goals `0x10058680` use a nearby figure or saved source home. Whale and boat configure world interface0xc00/index2 with code9 (`0x1004eda0`, `0x10043b60`), selected through `0x100aee00` from world+0x6ab0, constructor `0x10012030`, primary table `0x100c197c`. Fine navigation-mask retrieval `0x1000fa50` increments setup code9 at `0x1000fae5`, then calls world+0xec with selector10; dispatch `0x100abddb` reaches `0x100abc60` and island classification `0x10090350`–`0x10090550` (no-island fill8; terrain/object-height comparisons can write9). The fine flood traverses8. No direct draw in those bodies; object-type height callback remains part of closure.
- **U:** the physical units/writers of global threshold `[0x100e34d0]/[0x100ca6fc]`, the complete selected object-height graph, exact minimum depth and complete expansion/tie/callee draw closure. Neither a numeric depth threshold nor an island/source-centered leash is established by those call arguments. Read the actual navigation construction and full selected search graph before portable full-path vectors; retain OQ-594 for the broader whaling callback/float boundary.

## OQ-603: Exact fisher shore, mode-3 route and float continuation contract (FISHER-RE-1a, 2026-11-13; OPEN)
- **D/P:** figure142 is FISCHER kind4, created by `AnnoWelt.dll 0x1009a36b` with table `0x100cb4d8`; its route45 is the worker route `0x100c4340`, not whaler `0x100c72a8`. Special creation `0x10067e60` uses the first rotated entrance vector; search `0x10038ad0` selects island cell mode3 with figure layer2. Cell builder `0x10090560`–`0x100906df` and goal-mask arm `0x1009226b`–`0x100922df` admit four-corner integer mean below32, with equality refused. Movement `0x10038730`–`0x10038a85` keeps the segment Y and sets vertical velocity0. The addressed call order, initialization constants and data identities are in [fisher.md §3](re/fisher.md#3-figure142-actual-route45-target-and-return).
- **U:** exact cross-host reproduction of the original x87 shore-offset/route-segment continuation, including a chosen rounding/serialization contract and original-runtime evidence for stranded or malformed entrance recovery. The local no-path result is known; it does not establish an unconditional no-sea spawn refusal or authorize relocation. Main's land-worker cells and sailing-ship motion must not silently substitute for the specialized fisher path. This packet adds no state/identity change or engine adaptation.

- **2026-11-16, FISHER-RE-3 (NARROWED):** [fisher.md §10](re/fisher.md#10-all-entrances-on-land-fisher-re-3-2026-11-16) proves that AnnoGame `0x10008ea0` coast placement does not require an open entrance. For figure 142 outside an all-closed home, goal keys do not override layer-2 code-7 admission (`0x10006aab`–`0x10006ab3`); failed home kind 4 takes null fallback (`0x1005e280`) without raw credit, then releases the worker. The inside-footprint bypass remains. This narrows the stranded rule, not x87 motion, original temporary-worker save survival or HE frame parity. The capture candidate is Tutorial/02Trade01, type 810 at (242,217), rotation 1, entrance means 32/48; live HE and enabled viewer capture remain NOT_RUN.

## OQ-604: Transitive world-draw closure on the fisher's creation-to-release path (FISHER-RE-1a, 2026-11-13; OPEN)
- **D:** eligible Farm dispatch `AnnoWelt.dll 0x1006ee06` consumes one world+0xb4 draw, discards the result and then selects figure-list element(0,0). Failed worker creation still follows that draw. The fisher launch `0x10067e60`–`0x10067f61`, resource-search start `0x10059210`–`0x10059398`, search setup `0x10038ad0`–`0x10038cc5`, mode3 cell/goal bodies, route arrival `0x1005c260`, movement `0x10038730` and return credit `0x10057bd0` contain no direct world draw. Shared tile-query/cut/return behavior is cited rather than re-decoded; [fisher.md's ledger](re/fisher.md#draw-ledger) identifies the body scopes.
- **U:** the complete selected manager/attach, type-animation `+0x64`, search/conversion, event and persistence callback closure, continuing the distinction in OQ-578/594 for this different figure class. Absence of a direct draw is not a zero transitive total. Resolve the actual selected callees before calling full fisher reference vectors complete; do not borrow whaler projectile/target draws or invent a random fish/species choice. No original-runtime draw capture was run in this documents-only packet.

## OQ-609: Serialized tile11 placements all fail the fisher water test (FISHER-RE-1c, 2026-11-13; OPEN)
- **D/P/A:** the addressed HEIGHT copy/zero-border mapping in [fisher.md §5](re/fisher.md#5-height-corner-grid-and-water-census-fisher-re-1c-2026-11-13) classifies all2473 serialized tile11 placements in50 scenarios as closed (mean>=32), with zero water passes. Single_06 island12 local(69,66) has mean32; its adjacent tile(70,66) has mean18 and is open. This is not a failed parser or an all-closed-island artifact. The opt-in `fisher_ref.py --check-fish-water GAME_DIR` emits every exception and exits1.
- **D/U:** island helper `AnnoWelt.dll 0x100928a0` skips existing nonzero objects at `0x10092976`, but can create type11 on empty ground with mean<16 (`0x10092a61`–`0x10092adb`). The raw-placement census therefore cannot certify the complete runtime fish-resource set. The original meaning/lifetime/reachability of the closed serialized placements and the complete post-load initialization/resource-generation path need a separate read or original-runtime proof before a real fisher canary or a complete source-import claim. Do not lower heights, relax threshold32, relocate placements or silently invent replacement sources.

- **2026-11-13, fix round1 (NARROWED):** the premise above was incorrect: `AnnoWelt.dll 0x10090689`–`0x10090697` admits walking cells below32, whereas `0x1009226b`–`0x100922df` supplies goal mask511 at/above32. All2473 serialized placements are therefore valid goals; closed-to-walking is expected, not a source contradiction. The corrected explicit eight-neighbour local check finds619 with adjacent water and1854 without, with no non-goals. All1854 exceptions remain in `cache/fisher-re-1c/fix1-corpus-02.log`; see [corrected census](re/fisher.md#corrected-shoreline-census--2026-11-13-fix-round1). The remaining question is the original searcher's approach/goal radius or initialization explaining those1854 local-neighbourhood misses; they are not proven globally unreachable. Single_06's worked fish goal has an east water neighbour and passes. Keep the runtime-fish lead above; no new runtime reachability claim.

## OQ-610: Later callers and logical-edge writes of the corner-height setter (FISHER-RE-1c, 2026-11-13; OPEN)
- **D:** `AnnoWelt.dll 0x10084870` is the bulk corner-grid writer, not merely a constructor helper; its rectangle is clipped to W+1/H+1, so an explicitly expanded call can reach the logical last row/column. Shipped W*H HEIGHT records do not reach them. The inspected ordinary placement/clear height getter `AnnoGame.dll 0x10008f90`–`0x100091ce` reads supplied corner heights and returns a separate item-height result; derived normals `AnnoWelt.dll 0x1008e3d0` write a different output. Save HEIGHT blocks omit logical borders (`0x10089e01`–`0x10089f51`), and reload initializes those corners to zero.
- **U:** the full cross-module normal-game/editor/terrain-change caller set of bulk setter+0xac and whether a supported later operation writes logical edges. This read establishes the fresh-load mapping and the selected ordinary placement distinction, not lifetime-wide grid immutability or lossless persistence of hypothetical nonzero edge edits. Establish those callers before extending a faithful port to dynamic terrain mutation; no such operation is enabled here.

- **2026-11-15, FISHER-RE-2 (D, NARROWED):** the complete load-time empty-cell fill `AnnoWelt.dll 0x100928a0`–`0x10092b32`, world wrapper `0x100a1810`–`0x100a183c`, and area-clear tail `0x1008376e`–`0x100837a6` create type-11 resources below mean 16 without writing the corner grid. They explain usable runtime fish independently of the 2,473 blocked embedded records. HEIGHT setter `0x10084870` remains a mutator; full external/editor caller closure and later logical-edge writes are still OPEN. See [fisher.md §6](re/fisher.md#6-runtime-fish-fill-and-the-real-map-boundary-fisher-re-2-2026-11-15).

## OQ-612: The info panel preview for scaled sprites and the stalls (UI-INFO-1, 2026-11-14; OPEN)
- **Question:** how the original builds the 135 x 135 preview (View.dll gadget 0xb17, 0x1002fb30) for sprites larger than the box, and for the 1 x 1 stalls 1310/1314.
- **What we know:** for unscaled sprites (2520, 104, 708) sprite set 0, group 0, frame 0, centred, with a (66,65,66) silhouette at (+5, +10), matches the whole box exactly. Larger sprites are fitted to 135 (Kontor 346 x 306 to about 135 x 119, forester 240 x 135 to about 135 x 76) and centred, but no tested scaler (nearest, bilinear, box) reproduces more than 0.7 % of the pixels; the original also composes more than set 0 (the forester's fenced garden, the Kontor's flags), draws green entrance arrows, and draws past the box onto its frame (up to x 982, y 503). The stalls sit 14 px left of centre (best 97.5 % at (855, 386) for 1310) - the centring rule is not the frame box there. The rebuild draws nearest-neighbour, set 0 only, no arrows, clipped to the box, every decoded pixel opaque (a flagged default); differing pixels per type are in docs/re/ui.md 2.5. Rotation: wired in UI-INFO-2 (rotation block r of the set; docs/re/ui.md 2.5). **Update (UI-INFO-2):** View.dll 0x1001d760 scales by `max(1, W/135, H/135)` where W x H is the largest screen rectangle of the parts over all four turns (one scale for every turn), and composes into a W x H canvas before the box (OQ-624); the placeholder still fits each turn's own frame, so a scaled type's preview size can change with the turn where the original's does not.
- **Update (UI-INFO-2b, 2026-11-17):** the stalls are settled and the scaled size is read. The picture is the building plus its green entrance arrows (Anlagen `OBJECTPOS`/`CONPO2`, FigurenHeader entry 1573), composed in one canvas sized over all four turns (OQ-624); the stalls sat left because the arrow on their right widens that canvas. With it `f12_info_stall_1310` and `f12_info_stall_1314` match the whole box exactly (0 px), shadow included (the silhouette is the whole canvas, arrows too). A canvas larger than the box is drawn at (trunc(W / s), trunc(H / s)), s = max(1, W / 135, H / 135) kept as f32 (View.dll 0x1001db7f..0x1001dbfc), placed at trunc((135 - size) / 2) (gadget properties 0x19a/0x19b, 0x1001e3b5..0x1001e478). Still open: the scaler's pixel method (the placeholder samples nearest), and the other part lists the canvas holds (OQ-712). Every scaled GOG shot got closer (docs/re/ui.md 2.5).
- **How to resolve:** read the 0xb17 gadget's draw path (AnnoFrame/AnnoDisplay) statically; capture the original's preview for a rotated and an animated type.

## OQ-613: The History Edition's info panel code (UI-INFO-1, 2026-11-14; OPEN)
- **Question:** where HE builds the info panel, and whether its layout, fonts or colours differ from GOG.
- **What we know:** HE `View.dll` is PE32+ x86-64 (machine 0x8664, optional-header magic 0x20b), so the GOG 32-bit byte sequences of the panel builder (0x1002fb30-0x10030138) and update (0x10030140) cannot occur in it - their absence says nothing about the layout (fix round F, F6). HE data agrees with GOG for this panel: `INFOUNTERGRUND`/`INFOROTPFEIL`/`INFOEXIT` decode pixel-identical (ids +5 in HE), `B_Baukosten`/`B_Betriebskosten` identical, `Languages/Eng` fonts glyph-identical, `[ANLAGEN]` names identical, HEAD and PROD3 identical for the 15 Citizen-start types. No HE info-panel screenshot is on disk.
- **How to resolve:** HE `View.dll` contains the bytes `INFOUNTERGRUND` twice (once as the exact NUL-delimited name, once inside a longer name) and the float 135.0f (`00 00 07 43`) 21 times, so a static string cross-reference to the panel builder is possible (x86-64 RIP-relative `lea`), then read its gadget sizes and update calls; and an HE capture of the forester and Kontor panels at 1024 x 768.

## OQ-614: The status bar at widths the original has no graphic for (UI-WINDOW-1, 2026-11-14; OPEN)
- **Question:** how the status bar should fill [0, W - 279) at a layer width other than 1024, 1152 or 1280, and whether the question mark's x at 1152/1280 is exactly the bar's end.
- **What we know:** GOG `AnnoFrame.dll` 0x10063125..0x10063153 picks the bar graphic by display width: 1152 -> id 0x38, 1280 -> id 0x39, every other width -> id 0 (`statusbaraddon.tex`; STATUSBAR 746, STATUSBAR02 873, STATUSBAR03 1001 pixels wide; `statusbar.tex` ids 0/55/56 decode byte-identical). 873 = 1152 - 245 - 34 and 1001 = 1280 - 245 - 34, so at those widths the bar plus the 34-pixel question mark end exactly at the panel; at 1024 the bar is one pixel longer (746 + 34 = 780). The question mark's x is taken as the bar's end (746 at 1024, measured); the setup computes a bar-plus-mark width at 0x10063168..0x10063198, but the draw call that places the mark was not read. The History Edition at 2542 x 1351 puts the mark at 2263 = W - 279 (sprite-sad 0.0 on `he_s10_hud_idle_win.png`) and draws its own tileable bar (`fenster.tex` `BOTTOM_BAR_TILEABLE` 895 x 35, `BOTTOM_BAR_END` 2 x 35, HE-only). The rebuild (rebuild adaptation): at a listed width the original's graphic once; otherwise the widest GOG bar that fits, repeated from x 0 with its last copy ending at W - 279 - the seams between copies are not the original's or HE's picture.
- **How to resolve:** read the mark's placement after 0x10063198 (`[esi+0x94]`, `[esi+0x98]` users) for the 1152/1280 modes; a GOG capture at 1152 x 864 or 1280 x 1024; decide with the owner whether the HE tile graphics may be used when an HE install is present.

## OQ-615: The panel column below row 768 when its height is not 96, 192 or 256 (UI-WINDOW-1, 2026-11-14; OPEN)
- **Question:** what fills the right column under the 768-row panel when the layer is taller than the original's 864/960/1024-line modes allow for.
- **What we know:** GOG `AnnoFrame.dll` 0x10063304..0x1006331f picks a filler only at width 1152 (FUELLER02, 96 rows) or 1280 (FUELLER01 192 rows at 960 lines, else FUELLER03 256 rows); FUELLER01/02 decode to FUELLER03's own top 192/96 rows. So at the original's modes the filler exactly fills the gap. HE at 2542 x 1351 draws FUELLER03 at (W - 245, H - 256) (sprite-sad 0.0) and fills rows 768..H-257 with its own stone (`SIDE_BAR_TOP` 245 x 6, `SIDE_BAR_TILEABLE` 245 x 681, HE-only; neither `MAINUNTERGRUND`, `MAX_PIC` nor `WELTKARTE` match there, mean abs 17-22). The rebuild (rebuild adaptation): a gap up to 256 rows shows FUELLER03's top rows from row 768 (the original's pixels at its modes); a taller gap puts FUELLER03 at the bottom and repeats `MAINUNTERGRUND` above it.
- **How to resolve:** with the owner, whether HE's own stone graphic should be used when present; otherwise keep the adaptation.

## OQ-616: The UI in a window smaller than 1024 x 768 (UI-WINDOW-1, 2026-11-14; OPEN)
- **Question:** what the original rule should do below 1024 x 768.
- **What we know:** the original only offered display modes of at least 1024 x 768 for this HUD (800 x 600 uses the separate `8` graphics, `ui.md` 5, OQ-535). HE clamps its layers up to 1024 x 768 (`AnnoDisplay` 0x2cdb4..0x2cdca) and fits them uniformly into the client (0x5a961..0x5aab1) - the game layer too, which the rebuild does not scale (its map is drawn at the window's size). The rebuild draws the UI layer at 1024 x 768 and fits it with HE's formula, bilinear; the map is not scaled with it, so the map shows in the letterbox bars around the UI.
- **How to resolve:** owner decision whether a small window should scale the UI (as now), letterbox the whole picture as HE does, or use the 800 x 600 graphics.

## OQ-617: Which height HE's 1200-line rule reads (UI-WINDOW-1, 2026-11-14; NARROWED in fix round R1)
- **Question:** whether `UpdateGameSettings` (HE `AnnoDisplay` 0x2d943) compares the window's client height or the display mode chosen in the options list.
- **What we know (R1):** a listed mode. 0x2d943 is `cmp dword ptr [rax + r14*8 + 4], 0x4b0` with `rax = [rdi+0x568]` (0x2d931) and `r14 = movsxd [settings+0xd8]` (0x2d910): the height of entry r14 of an 8-byte {w, h} list (tDisplay::GetResolutions, `vector<Resolution>`), the options' chosen mode. What that index points at in a windowed HE session (the desktop mode? the last fullscreen choice?) is not known. The rebuild has no mode list in a window; its `--ui-scale` reads the window's client height, the windowed counterpart of the chosen mode's height (`ui_transform.hpp`).
- **How to resolve:** read who sets settings+0xd8 in windowed mode; or an HE windowed run at a client height of 1200 or less with a listed mode above 1200.

## OQ-618: Pop-ups (the pause parchment, `MESSAGEBOX_*`) at other window sizes (UI-WINDOW-1, 2026-11-14; OPEN)
- **Question:** where the original and HE place pop-up windows when the screen is larger than 1024 x 768.
- **What we know:** the pause parchment and its button are measured only at 1024 x 768 (222, 191) and (286, 500) (`hud.txt`, shot `f15_pause`). HE `View.dll` 0x1f3d4 keeps windows inside width `Sizex` and height `min(Sizey, 768)` (he-ui-scale.md 3, inferred), which suggests pop-ups stay in the top 768 UI rows. The rebuild keeps the 1024 x 768 position (top-left anchored) at every size; a click on the parchment while paused is taken by the UI.
- **How to resolve:** read GOG `View.dll`'s message-box placement (the parchment's caller) and HE's 0x1f3d4 callers; an HE or GOG capture of the pause parchment at a larger mode.

## OQ-619: The HE UI's draw and click mappings differ by up to a pixel (UI-WINDOW-1 fix round R1, 2026-11-14; OPEN)
- **Question:** whether a click on the last pixel row/column of a stretched HE UI lands on the UI pixel drawn there.
- **What we know:** HE draws the layer per axis onto `Texture::InitTexture`'s quad (AnnoDisplay 0x5c9dd..0x5cb2a; at 2542 x 1351, 2.0: 2542 / 1495 by 1351 / 794), while clicks divide by the uniform k of `UpdateResolutionAndClipping` 0x5a961 (1.70033443; AnnoFrame 0x22a26). At client row 1350 the draw samples layer row 793.2 and the click maps to 793; because the two factors differ by 0.07 %, a client pixel's drawn layer pixel and its clicked layer pixel differ by at most one. The rebuild keeps both as HE has them (draw per axis, click by k); hit rectangles are much larger than a pixel.
- **How to resolve:** an HE run clicking the bottom row's last pixels of a button at 2.0; or accept as is.

## OQ-620: The original's status bar content at 1152 and 1280 wide modes (UI-WINDOW-1 fix round R1, 2026-11-14; OPEN)
- **Question:** where the original places the status bar's counters and icons at its wider modes.
- **What we know:** GOG `AnnoFrame.dll` 0x10063000 / 0x10063013 set a width factor `[esi+0xa4]` of 1.18 (0x3f970a3d, width 1152) or 1.3 (0x3fa66666, width 1280); it multiplies base widths 400.0 (0x1008bcf4, at 0x100636e3) and 436.0 (0x1008bcf0, at 0x10063725) of status-bar sub-windows. So the bar's content is laid out wider at those modes; the 1024 x 768 positions in `hud.txt` are not the original's at 1152/1280. The rebuild keeps the 1024 x 768 x positions of the icons and counters at every width (bottom-anchored only). Not implemented.
- **How to resolve:** read the sub-window setup after 0x100636e3 / 0x10063725 (which gadgets, their x); a GOG capture at 1152 x 864 or 1280 x 1024.

## OQ-621: The tab switches and their panels beyond the four shots (UI-WINDOW-1 fix round R2, 2026-11-14; OPEN)
- **Question:** what a click on the already-selected tab does; where Esc from the construction menu returns to; whether the "?" tab has a key; which sub-panel the player tab opens on a click (the shots show the start panel and the list); the player list's background; the per-player crest index; how the diplomacy cluster and the list rows are drawn.
- **What we know:** the start state shows the player tab selected with the player overview (`hud_idle_running`: SPIELER_BILANZ_BK 1128 at (779, 301), sub-tab VIEWINFOPIELERTAB 1185 selected); the bust tab and key D show the player list (`r2_tab_military`, `r2_player_menu`: sub-tab 1187 selected, scroll arrows 1007/1143, list rows DIPLISTE_UNTERGRUND 1137/1139 differing per row, DIPACTIONS_* matching only half their pixels, background not identified among the 245-wide fenster.tex panels: best mean abs 22 per channel); "?" shows the info panel (`r2_tab_help`: STADT_BILANZ_BK 677, VIEWINFOSTADTTAB 662..675, AUSBAUSTOP 678; the settlement emblem at about (965, 245) not found in fenster.tex); the gears tab and key O show the main menu (`r2_options`: OPTION_BACKGROUND 1475, OPTION_TABS 1477..1484, statistics 1580, help 1488, balance 1486, exit 1492). The crest is GRPLAYERSCHILDER 1403 + 4 on both player shots (one player). The rebuild: a click on the selected tab changes nothing, except the bust from the overview, which opens the list (shot `r2_player_menu`); a second bust click (on the list) is open; Esc from construction returns to the panel shown before; the bust tab opens the list; no "?" key; the list background, rows, diplomacy cluster and the emblem are not drawn; the crest is drawn as 1407 for every player. No GOG code was read for the tab handling.
- **How to resolve:** read View.dll's tab gadget handlers (MAINTAB, the four ids 8..15) and the player panel's sub-tab switch; GOG captures: a second click on each tab, Esc from construction, the player tab after its list.
- **Code read (UI-TABS-1, 2026-11-16; docs/re/ui.md 5.4):** a main-tab click shows its view with the sub-tab that view showed last (View.dll `0x10034ab0` -> `0x100335d0`; the views are persistent, `0x100194c0`); a click on the selected tab re-shows the same. The rule "the bust from the overview opens the list" does not hold: `r2_tab_military` was taken after key D had selected the list (`actions.jsonl` of run `d91-20261030-112532`: O, Esc, D, Esc, "?", Esc, bust). Esc from the construction grid gives the overview (AnnoFrame `0x1000bd43`, View `0x100333e3`; with a selection the "?" view, OQ-643). No "?" key in the key switch (`0x1000bfc4`). The rebuild follows the code since UI-TABS-1; the list's background, the crest index, the rows and the diplomacy cluster stay open here.

## OQ-622: Which city's stock the status bar shows (UI-WINDOW-1 fix round R2, 2026-11-14; PARTLY ANSWERED 2026-11-17)
- **Question:** the original's rule for the status bar's materials and residents: which point counts as "the view's centre", when the counters update, and what they show over open sea and over an island with only another player's city (or several cities of one player on one island).
- **What we know:** on the GOG shots the five counters are absent before the first founding (`hud_idle_running`, gold 500000) and present on every screen after it (`r2_player_menu`, `r2_tab_military`, `r2_construction_military`, with or without the construction menu); HE shows them with the player panel open (`he_s10_hud_idle_win.png`). The owner states first-hand that they always show the stock of the island the view is centred on. No shot is taken over open sea or over a foreign island; the GOG status bar update (AnnoFrame.dll around 0x10063000..0x10064850) was not read. The rebuild (owner decision 2026-11-14, "Always show my city", fix round R4; it replaces R2's rule, which hid the counters away from the city's island): the world tile at sea level under the drawable's centre (render::pick_ray at kSeaLevel, from the last frame drawn); the local player's first city on the island whose tile rectangle holds it, otherwise the player's first city in (island, city) order; hidden only before the first founding. Updated every frame from the newest snapshot. The original's own rule over open sea and foreign islands stays open as evidence; the rebuild's default is the owner's.
- **How to resolve:** read AnnoFrame's status bar update for the city it asks; GOG captures centred over open sea and over an AI's island after founding.
- **2026-11-17, UI-STATUS-1 stage A (code read, `docs/re/ui.md` 5.6):** the point is not the view's centre. It is the map tile of the frame's cursor object, re-read every frame (`AnnoFrame.dll` `0x10005a10` -> `0x100052a0` -> `tStadtInfo` `0x10009920` / `0x10009770`). The counters follow the city whose **territory** holds that tile (tile owner nibble, island slot `+0xec`):
  - an own city shows the materials and residents;
  - a foreign city shows only the residents, and only when the city's property-0 mask has the local player;
  - no city (open sea, sea inside an island's chunks, or island land outside every territory) shows gold only;
  - with a building armed, the building's corners select an own city.
  Two own cities on one island: the territory's city. The fertility row is separate: any island the player has discovered (island word `+0xa6`).
- **Still open:** whether the cursor keeps its last map tile over the panel (OQ-700); the writers of `+0xa6` (OQ-701); the bars' source (OQ-702); the owner's choice where the code differs from his 2026-11-17 statement, which replaces "Always show my city" (OQ-703).

## OQ-623: Which way `.` and `,` turn an ordinary building (UI-INFO-2, 2026-11-14; RESOLVED by the owner 2026-11-15)
- **Question:** do the original's keys `.` and `,` turn the ordinary placement cursor on (+1) or back (−1), and why does that differ from the Kontor cursor in the campaign (OQ-520)?
- **What we know:** GOG Wine runner, Citizen game, pioneer house 501 armed from the construction menu: from rotation block 0, `.` shows block 1 and a second `.` block 2; `,` then shows 1 and 0 (`u2_501_dot1`, `dot2`, `comma1`, `comma2`; the 2026-10-30 run's `f13_place_rot_dot` also shows block 1). The preview and the map ghost show the same block, and the arrows (View.dll 0x10030440 −1, 0x10030480 +1 on cursor property 5) give left 3, 2, 1, 0 and right 1, 2, 3, 0 in the same run, so block = property 5 and `.` = +1 there. OQ-520's run (Nova Fora, the Kontor cursor found by its vtable, byte `+0x46`) read `.` as −1 (0 → 3 → 2). `AnnoFrame.dll` changes the byte for commands 0xf (−1) and 0x10 (+1) (0x1000798a, 0x100079ba); the key-to-command table was not found. The rebuild's developer tool keeps OQ-520's direction (`,`/T on, `.` back) for every type; the arrows follow the original (left −1, right +1), so on screen the rebuild's `.` turns the other way than the original's for an ordinary building. Not changed in UI-INFO-2 (a key change is the owner's call).
- **Resolution (owner, 2026-11-15, "Like original"):** the building tool's `.` turns on (+1, like the right arrow) and `,` back (−1), as the GOG captures show for the ordinary cursor; T stays this window's own key and turns on (UI-INFO-2c, `sdl_input.cpp`, test "tool keys" in `dev_tool_test.cpp`). The ship-start founding mode keeps OQ-520's Kontor direction (`,` on, `.` back; `opening_key_from_sdl`), which that run measured on the original's Kontor cursor.
- **Still open as evidence (not blocking):** the key → command mapping (a table or `WM_KEYDOWN` handler feeding the jump table at `AnnoFrame.dll` 0x10007d14), which would explain why the campaign's Kontor cursor read the other way; whether a Kontor armed in the building tool after the first founding turns like the ordinary cursor (no capture).

## OQ-624: Where the preview sits at rotations 1-3 when the four turns differ in size (UI-INFO-2, 2026-11-14; RESOLVED UI-INFO-2b, view term open)
- **Question:** the original's exact placement of the preview at a rotation whose sprite is smaller than the largest of the type's four turns, and the view-turn term.
- **What we know:** View.dll 0x1001d760 measures the parts' screen rectangle for all four turns, draws into a canvas of the largest width and height with the current turn's rectangle centred in it (integer halving toward zero, 0x1001da40..0x1001da82), and scales by `max(1, W/135, H/135)` of that largest extent (0x1001db7f..0x1001dbd9). How the canvas goes into the 135 x 135 box was not read. The rebuild centres each turn's frame in the box directly (UI-INFO-1's rule); for the dirt road 2520 (84/82 x 41/40) that is exact at all four turns on the GOG shots (`info_panel_rotation_gog_compare`). Two-stage centring can differ from one-stage by one pixel when the parities of (135 − W) and (W − w) differ; no evidenced type shows it yet. The preview turn is `(view turn + cursor turn) & 3` (0x100302c0); the rebuild has no view turn, so its term is 0 (flagged default). For scaled types the single scale over all four turns is input for OQ-612.
- **Resolved (UI-INFO-2b, 2026-11-17):** the canvas-to-box step is read: the drawn size (sw, sh) = (trunc(W / s), trunc(H / s)) goes to the gadget's position properties 0x19a = trunc((135 - sw) * 0.5) and 0x19b = trunc((135 - sh) * 0.5) (View.dll 0x1001e3b5..0x1001e478, 0.5 at 0x1009a1f0). So the placement is two-stage: the turn's rectangle centred in the W x H canvas (halving toward zero), the canvas centred in the box. The canvas includes the entrance arrows, which is what moves the stalls. The rebuild does exactly that (`info_preview::compose`); exact on both stalls at turn 0. Still open: no shot shows an unscaled type with arrows at turns 1-3 (a capture recipe is in the UI-INFO-2b report), and the view-turn term stays 0.
- **How to resolve:** read the canvas-to-box blit after 0x1001dc30; capture an unscaled type whose four turns differ in width parity (e.g. a 1 x 1 stall, once OQ-612's stall offset is known).

## OQ-625: S01_02_01 normal-session canary and script object definitions (FISHER-RE-2, 2026-11-15; OPEN)
- **T/P:** normal `load_scenario` imports the original map's 27 islands, but `World::create` refuses `script offset 0: unsupported object definitions`. `src/sim/src/script.cpp` rejects nonempty parsed object definitions explicitly. No geometry-only ActorFreeComponent projection or script suppression was used for this prerequisite measurement.
- **D/P:** original load-time fish fill `AnnoWelt.dll 0x100928a0`–`0x10092b32` is a loaded-data transformation; projected S01_02_01 has 179,016 usable runtime fish cells, including 28 and 64 candidates inside its two fisheries' search rectangles. This does not repair the script refusal or prove an actual trip.
- **QUESTION / options:** (1) implement the missing script-object contract in a separately sized packet, then retain the normal-session canary (recommended for its requested claim); (2) explicitly authorize a script-free component canary with a narrower claim, while leaving normal-session acceptance open. Supporting or suppressing these definitions is outside the state-free fish derivation. No cost in state numbers is inferred; sizing requires the script owner to inventory the definitions and their uses.
- **Evidence:** [fisher.md §6](re/fisher.md#6-runtime-fish-fill-and-the-real-map-boundary-fisher-re-2-2026-11-15), ignored `cache/fisher-re-2/preflight-01.log`; no original script bytes committed.
- **2026-11-15, FISHER-1d / owner option 1:** the owner chose script-object inventory and a sized SCRIPT-OBJECTS-1 proposal, retaining normal-session acceptance. [fisher.md §8](re/fisher.md#8-script-object-inventory-and-proposed-next-packet-2026-11-15) inventories both OBJECT_STADT definitions (operands 4/18) and their only KILLED uses. Numeric namespace and KILLED lifetime remain unread. The same script also needs five PLAYER queries and 11 currently unsupported action names, so object bindings alone cannot unblock the unchanged session. No script suppression or narrower gameplay canary was substituted. Runtime fish fill is implemented behind the existing flag; the normal-session question remains open.

- **2026-11-15, SO-1a / owner option 1a, review pending:** [script-objects.md](re/script-objects.md) traces AnnoScene `0x10023642`–`0x100236c5`, `0x10011898`–`0x100118dd`, and AnnoWelt `0x100a3820` / `0x100863e0`. The operand is a packed low-word pair (low byte island registry index, high byte city slot); city KILLED reads that slot live and tests null, without a binding/death latch. Absent city on an existing island is true even on the first query. A null island is unguarded in the original; SO-1b needs an explicit safe disposition. Other script-language and normal-canary dependencies remain open; no engine implementation is included.

## OQ-626: ESC and the right click in the construction menu's placement and demolish modes (UI-PLACE-1, 2026-11-15; RESOLVED by the owner 2026-11-15)
- **Question:** should the rebuild's ESC and right click leave the placement or demolish mode back to the grid, as the original's do, and how does a right click coexist with the right-button pan?
- **What we know:** GOG Wine runner (docs/re/ui.md 2.6, UI-PLACE-1): ESC in placement or demolish mode returns to the grid with nothing armed and the menu open (`p1_c_after_esc`, `p2_esc1`, `p2_demolish_esc`); a second ESC closes the menu (`p2_esc2`); a right click on the map in placement returns to the grid with nothing armed (`p1_d_after_right`). The rebuild's ESC closes the whole menu at once (`Viewer::construction_close`), and a right click does nothing to the mode (the right button pans the map here). The 2026-10-30 pass 1 note "ESC after a cell closed the construction menu" (section 7) conflicts with `p2_esc1`; that pass ran paused (key P), which may be the difference - not checked. Changing ESC changes several viewer wiring scripts that press it after arming (`construction_menu_arm`, `ui_menu_close_disarms`, `ui_dynamic_draw_check`).
- **How to resolve:** the owner decides whether to follow the original (proposed packet UI-PLACE-2: ESC one step back, a right click without a drag leaves the mode, a right drag still pans); capture whether the original's right drag pans at all.
- **Resolution (owner, 2026-11-15, "Yes, like original"; UI-PLACE-2):** three more Wine-runner passes (docs/re/ui.md 2.6, second table) gave the full rule, now in `Viewer::construction_step_back` and `construction_right_click`: ESC goes one step back (info panel → grid with nothing armed; demolish → off, an armed building stays; grid → the menu closes to the player overview, the armed building with it); a right click on the map or the info panel puts away everything the pointer carries and shows the grid; a right click on the grid closes the menu. A held ESC acts once. A right drag stays this window's pan (press and release within 4 px is a click). The pass 1 conflict is explained: the right click / ESC rule depends on the state, and B never toggles the menu (`p5_b_again`).
- **Still open as evidence (not blocking):** a right click on chrome other than a grid cell, or on the grid with a building armed or the demolish mode on (the rebuild closes the menu, inferred from ESC and `p5_right_on_cell`); whether the original's right drag pans (the runner's `drag` is left-button only).

## OQ-627: The armed building's frame on the grid, and a map click while demolishing with a building armed (UI-PLACE-1, 2026-11-15; OPEN)
- **Question:** which graphic draws the orange frame the original's grid puts on the armed building's cell after the cancel-X, and what a map click does while the demolish mode is on with a building still armed under it.
- **What we know:** after the cancel-X the original's grid shows the armed cell (pioneer house, (0, 0)) in an orange frame, kept while the pickaxe toggles (`p1_a_after_x`, `p1_b_demolish`, `p1_b_after_x`, `p1_b_pickaxe_third`); ESC and the right click remove it with the armed building (`p1_c_after_esc`, `p1_d_after_right`, `p5_after_x_right`) - except a right click while demolishing over the armed house, after which the frame stayed though the ghost was gone (`p4_armed_demolish_right`; so the frame may mark the last chosen cell rather than the armed one). The rebuild draws no frame. With the house armed and the pickaxe on, the original shows the house's ghost and the yellow demolish outline together (`p1_b_demolish`); which of the two a map click does was not captured. The rebuild demolishes then (`DevInput`'s demolish mode decides a release).
- **How to resolve:** find the frame sprite (`baumenu`/`fenster` gadget states next to the cell images) and measure it on `p1_a_after_x`; capture one map click on a placed building in that state.

## OQ-628: The minimap's exact pixels at 1024 x 768 (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** where exactly do the parchment quad, the map quad, the 1 px box lines and the marker squares land on screen?
- **What we know:** `AnnoFrame` gives the rectangle (767, 10)-(1023, 138) after its +2/-2 shift (`0x10031a40`..`0x10031ef1`); the parchment strip uses x0..x0 + W' and y0..y0 + H' with W' = x1 - x0 + 2 and H' = y1 - y0 + 2 (`0x10031ef1`..`0x10031f1d`) and v up to 133/256. A best fit of `KARTE_NORDUNG` 52 on GOG `hud_idle_running` puts a 256 x 128 copy at (768, 11) (median abs RGB diff 20 in the chrome hole, islands on top; docs/re/ui.md 2.9). Direct3D 7 rasterisation rules, texture filtering and the 16-bit frame are not modelled; the map quad's UV table per turn (`0x100317e0`) was not transcribed.
- **How to resolve:** transcribe the four parchment and map vertices (`0x10031f1d`..`0x10032bb9`, `0x100317e0`..`0x100319f8`) and compare a CPU rendering with the GOG shots and the HE frames (step A.2/B).
- **Rebuild default (UI-MINIMAP-1 B1, 2026-11-16):** both quads (parchment and map) land at the rectangle + (1, 1) (`data/ui/minimap.txt` `quad_offset`): the parchment against the GOG shot `hud_idle_running` gives a median of 17 sum-RGB at that offset against 34-41 one pixel off, 13 after the RGB565 reduction, 18 % of the pixels exact; the tutorial's islands against the History Edition capture (`ui_5.mp4`, frame 60 s) fit best at that offset too (overlap 0.61 against 0.52-0.60 at the neighbours). The parchment's 133 rows go to 128 by a linear filter between two rows (nearest gave a median of 20, linear 13 after the reduction); not exact, so the original's filter and texel offsets are still unknown. The map samples the nearest cell at each pixel's integer coordinates. Colours as the RGB565 frame shows them: red and blue `(v * 255 + 15) / 31`, green as 6 bits `(g << 1) | (g >> 4)` - the GOG shot's land colours (58, 40, 0), (107, 105, 0), (115, 113, 0), (132, 121, 0) are palette entries (9, 2), (9, 3), (9, 4), (9, 6) exactly that way; odd 6-bit greens in the shot (107, 109, 0) are not palette entries (filtering?). The view box is not shifted; its pixels are `floor(x + 0.5)` with both ends drawn.
- **Fix round (UI-MINIMAP-1 F2, 2026-11-16):** the History Edition's parchment is the code's strip, (767, 10) 258 x 130 bilinear (mean 8.3 sum-RGB on its lossless capture against 12.3 for the GOG fit), and its colours are 8-bit (palette channels floor(c * (k + 16) / 31), exact). Data: `parchment_quad 0 0 2 2`, `colour_depth 32` (defaults); the GOG fit stays selectable (`parchment_quad 1 1 1 1`, `colour_depth 16`). Still open: the map quad (the code fills it from the parchment's positions, so probably 258 x 130 too; kept at B1's geometry), the GOG D3D7 frame's own rasterisation, the box and marker pixels.

## OQ-629: Which player each minimap colour belongs to, and what hides a settlement (UI-MINIMAP-1, 2026-11-16; MOSTLY RESOLVED by B2)
- **Question:** which player index (settlement vfunc `+0xc8`(2)) uses which of the ten minimap base colours, and what the mask from `+0xc8`(0) means.
- **What we know:** `AnnoWelt` `0x100a3ed7`..`0x100a40bb` writes owner × 16 + shade into the 256 x 256 image; owner = 9 (olive b2ab00) unless the tile's settlement exists and its `+0xc8`(0) mask has bit (1 << world vfunc `+0x114`) set, or world vfunc `+0x74`(5) returns 0 (mask all ones). The palette (`AnnoFrame` `0x100338c0`) is e6aa10, 00bbff, ff4400, fff40a, 00e6ce, ff9e00, 15e015, f839ff, fafafa, b2ab00. Whether these match the in-game player colours and whether the mask means "discovered by" or "allied with" was not read.
- **How to resolve:** read settlement `+0xc8` (vtable from `0x100863e0`'s result) for arguments 0 and 2, and world `+0x74` case 5 (`0x100a3380`); check one own and one AI settlement on a capture.
- **Rebuild default (UI-MINIMAP-1 B1, 2026-11-16):** no owners yet: every cell is `no_owner` (9, olive). The History Edition capture of the tutorial `02Trade01` shows a teal patch at the player's settlement next to the view box, so the owner colours are live there; B2 brings them from the sim (the tile owner per island, the city's player) and needs this question for the colour index.
- **Read (UI-MINIMAP-1 B2, 2026-11-16; docs/re/ui.md 2.9 Q2):** the settlement is the island's city (vtable `0x100c2f40`); `+0xc8`(0) (`0x1002df80`) is city `+0x61c`, the players that know the city (the sim's `City::player_mask`); `+0xc8`(2) is the city's colour byte `+0x16`, written from the owner's colour slot (player property 11 = `+0xa8`, `0x10020b2f`) when the city gets its owner (`0x1002f42b`) and on every recolour (`0x1001cdf0` → city property 0xb, `0x1002f5e7`), 0xff stored as 0. So the palette index is the owner's colour slot (HEAD +0x4C; 1-8 humans and computers, 0 natives and pirates), the mask means "known to the viewer", the viewer is `[world + 0xf8]` (the local player, AnnoFrame `SetPlayer`), and world property 5 (`[world + 0x69cd] == 0`, `0x100a33ce`) is 1 after a world reset (`0x100a3a93`), so the mask applies by default. Checked on the History Edition tutorial capture: the human (player 2, HEAD colour 4 = 00e6ce) is teal; the computer's (colour 2) and the natives' (colour 0) cities, whose masks lack player 2, are olive.
- **Still open:** (a) property 11 for a player whose `+0xa8` is 0xff returns 0xff (stored 0) or `+0xa9` depending on the first dword of an uninitialised stack buffer at `0x1002f424`; the game start (`0x10029100`) assigns every such player but player 31 and removed human slots, so it matters only for those. (b) The rebuild's viewer for a scenario `--play` without a ship start is the first human slot (the original's local player at a new single-player game), not the app's developer player 1 (player 1 is the natives in the tutorial); a session that commands another player sees that player's HUD but the human's minimap. Since UI-MINIMAP-1 C a `--play` with `--player` (FISHER-VIEW-1) shows that player's minimap, the runner's local player; without it the first human slot stays the default. (c) The sim keeps HEAD +0x4C in `Player::default_colour` (named `+0xa9`) and never sets `colour_slot` (`+0xa8`): OQ-639.

## OQ-630: Which figures the minimap marks, and when other players' are shown (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** what the player's figure lists 1 and 0 hold (ships? land units?), what flag 0x10 (white) and flags & 0xc0 = 0x80 (skipped) mean, and when world query `+0x48`(0xe) returns GUID {a2414664-1a42-4f88-aae8-c0b27db939f5}, which turns on red markers for the other players' list-1 figures.
- **What we know:** `AnnoFrame` `0x10002e48`..`0x100030cd`; colours own list 1 = 0x00d000, own list 0 = 0x00ff00, flag 0x10 = 0xffffff, others = 0xff3000. The owner's HE capture shows a green ship dot.
- **How to resolve:** read the player vfunc `+0x84` list builder and the figure vfunc `+0x8c`(0) flags; find the implementer of world `+0x48` for 0xe; capture own ships, own soldiers, a selected ship and an AI ship in view.
- **Read (UI-MINIMAP-1 B2, 2026-11-16; docs/re/ui.md 2.9 Q5):** list 0 holds the player's `SOLDAT` units (`0x1001ddfd`), list 1 its `SCHIFF` units (`0x1001e06f`), list 2 its cities; so own ships are dark green 0x00d000 (the GOG shot `construction_open` shows a 3 x 3 outline in (0, 210, 0)) and own soldiers green. The world query is world `GetProperty` 0xe = the 16 bytes at world `+0x6938` (`0x100aef99`); their writer was not read. The History Edition's ship marker reads brighter (peak (82, 240, 86) in the 0.75-scale video, chroma-subsampled), between 0x00d000 and 0x00ff00: not decisive. Still open: flag 0x10 (white), flags & 0xc0 = 0x80, vfunc `+0x8c`(4), and who writes world `+0x6938`.
- **Rebuild default (B2):** the snapshot's ships (`PlaySnapshot::map_figures`, list 1) as own (0x00d000) markers; the rebuild's figures carry no flag word (flags 0, never white) and the sim has no soldier figures (no list-0 markers); the others' ships stay hidden (`marker_others 0`), the rebuild's world has no id.

## OQ-631: Which mouse button jumps the camera on the minimap (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** the frame's mouse handlers (`AnnoFrame` `0x10006c60`, `0x1000b5c2`) jump the camera on events 1 and 3 and do nothing on a move while captured; which of 1 and 3 is the left and which the right button?
- **What we know:** events 1 and 3 share one branch (`0x10006d19`, `0x1000b971`), 2 and 4 another (release), 0 is the move. The usual order (1 left down, 2 left up, 3 right down, 4 right up) is not proven: the caller that turns window messages into these numbers was not read. If it holds, both buttons jump the camera and a drag does not scroll.
- **How to resolve:** read the caller of frame vfunc `+0x60` (the message pump), or capture a right click on the minimap (owner recipe step 3).
- **Rebuild default (UI-MINIMAP-1 C, 2026-11-16):** the left button jumps the camera (on the press; no drag). The right button is left as it was: the window's own handling (a right drag pans, a right click with the construction menu open is its step back), so a right press on the minimap does not jump the camera. If the owner's History Edition recording shows a right click jumping it too, the right press joins the left one in `Viewer::minimap_press`.

## OQ-632: Which way the minimap's chevrons turn the view (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** commands 0xc ((turn - 1) & 3, left chevron, id 48) and 0xd ((turn + 1) & 3, right chevron, id 50) change the camera's turn byte; which is clockwise on screen, and which `KARTE_NORDUNG` frame (52 + turn) shows for each turn?
- **What we know:** `AnnoFrame` `0x100077ad`, `0x10007819`; the minimap angle is 45° - 90°·turn (`0x10030860`..`0x1003087f`). The rebuild has no camera turn yet (UI-INFO-2's view-turn term is 0).
- **How to resolve:** capture each chevron once (owner recipe step 2) and match the parchment's "N".
- **Rebuild (UI-MINIMAP-1 C, 2026-11-16):** both chevrons are taken by the UI and do nothing (`Viewer::minimap_press`, hud.txt `compass_w` / `compass_e`); the view turn, the parchment frame 52 + turn, the rotated map quad and the turned click inverse are the render lane's packet VIEW-TURN-1.

## OQ-633: The minimap alert sprite and its time unit (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** which file and frames are graphic group 0x655 (16 frames, `AnnoFrame` `0x1000a36c`..`0x1000a3b5`), and in which unit the alert's time t grows (drawn while t mod 1000 < 500, removed at t ≥ 50 000).
- **What we know:** `MINIMAP_ALERT x y` → `AnnoScene` `0x10015980` → frame vfunc `+0xb4` `0x10002ac0` → `0x10033bb0`; t grows by the draw call's argument (`0x10003471`..`0x10003488`). Milliseconds would give a 1 s blink and a 50 s life; not proven.
- **How to resolve:** trace the argument of `0x100030f0` from its callers (`0x10005beb`, `0x1000b317`) and the gfx object behind `+0x6c`(0x655); a scenario with `MINIMAP_ALERT` on the Wine runner.
- **Rebuild (UI-MINIMAP-1 B2, 2026-11-16):** not drawn. The snapshot carries no alerts: the scenario script's `MINIMAP_ALERT` action is not an event the sim or the play runner publishes. Needed: the script action as a published event (position, time of the call), the sprite group 0x655 and the time unit. The slot count is data (`alerts 8`). The route line (Q5) is not drawn either: the snapshot has no selection and no trade routes.

## OQ-634: When the world refreshes the minimap image (UI-MINIMAP-1, 2026-11-16; OPEN)
- **Question:** who calls `tKarteObject::Update` (`AnnoWelt` `0x100a3cc0`, flags bit 1 owners, bit 2 heights, a world rectangle) and when (game start, a new settlement, terrain change, discovery)?
- **What we know:** the frame rebuilds its texture only when the object's counter changes (`AnnoFrame` `0x100030f9`..`0x10003125`). The callers of slot `+0xc` of vtable `0x100ccd40` were not searched.
- **How to resolve:** find calls through world `+0x120` / `+0xbc` followed by vfunc `+0xc` in `AnnoWelt` and `AnnoGame`.
- **Rebuild default (UI-MINIMAP-1 B1, 2026-11-16):** the image is built once when the window opens (1.0 ms for the 512 x 512 tutorial world) from the scene's island heights; nothing refreshes it yet (B2 with the owners).
- **Rebuild default (UI-MINIMAP-1 B2, 2026-11-16):** the owners come with every snapshot (`PlaySnapshot::territory`, 35 µs per turn on the sim thread for the tutorial's 39,168 island tiles); the runner republishes the same object while the content is equal and raises its `version` when it differs; the window rebuilds the image only when the version changes (1.1-2.9 ms), as the original's frame does on its counter. The heights are still read once at load (no terrain change is published).

## OQ-635: Which world axis is the minimap's u (UI-MINIMAP-1 B1, 2026-11-16; OPEN)
- **Question:** the original's transform (`AnnoFrame` `0x100306f0`) names map axes u, v; the world image is row = world y, its rows mirrored left-right on upload (`0x10031000`..`0x10031418`), the map quad's UV table per turn (`0x100317e0`..`0x100319f8`) was not transcribed, and the wrapper passes the camera "negated and swapped" (`0x10002990`). Which world axis is u?
- **What we know:** the rebuild takes u = world y, v = world x, so the minimap shows the world in the main view's handedness (`docs/render/iso.md`: tile x runs left-down, y right-down). On the History Edition capture of the tutorial `02Trade01` (`ui_5.mp4`) both islands lie where this choice draws them, shapes included (inner lagoon of the lower island): land overlap 0.62 as drawn, 0.00 for the mirror choice (u = world x), which reflects the map across the diamond's vertical axis. So the choice holds for turn 0; the code path that makes it so is unread.
- **How to resolve:** transcribe the UV table at `0x100317e0` and the row mirror together (VIEW-TURN-1 needs it for turns 1-3).
- **More evidence (UI-MINIMAP-1 B2, 2026-11-16):** the markers pass a figure's vfunc `+0x5c` as the transform's first coordinate and `+0x54` as the second (`AnnoFrame` `0x10002e85`..`0x10002eae`); `+0x54` is the figure's x and `+0x5c` its other horizontal coordinate (docs/re/transport.md, docs/re/ship-founding.md). So u = world y in the original's own call, as the rebuild chose; the ship marker lands where the History Edition draws it (within 1 px). The UV table is still untranscribed (turns 1-3).

## OQ-636: The minimap shade's float rounding and the height it reads (UI-MINIMAP-1 B1, 2026-11-16; OPEN)
- **Question:** the original sums `height * 0.04` (a float table filled at `AnnoWelt` `0x1007c760`, via island `+0x98` = `0x10084c20`) in float, divides by `sx * sy * 4` and by 0.04 again and truncates (`0x100a3e38`..`0x100a3e6e`). Where does that differ from the integer sum the rebuild divides once? And is the byte island `+0x98` returns the island's HEIGHT grid byte at that tile (the rebuild's reading)?
- **What we know:** the rebuild computes `trunc(sum of HEIGHT bytes / (sx * sy * 4))` with sx, sy as float32 (exact for the original's sizes); a mean just below a multiple of 16 minus 8 could fall one shade lower in the original through the float round trip. The tutorial's island outlines agree with the History Edition capture.
- **How to resolve:** read the table fill at `0x1007c760` and `0x10084c20`; compare the image byte for byte with a dump of the original's `tKarteObject` (+0x14) from a running game.

## OQ-637: Which point the minimap's view box is centred on (UI-MINIMAP-1 B1, 2026-11-16; OPEN)
- **Question:** the box is built around the minimap centre c, which follows the frame's camera values `+0x1608`/`+0x1610` (`AnnoFrame` `0x10002990`, `0x10033ad0`), shifted by `332.8 / (W / 2)` map units on both axes (`0x1002ffd3`; 5.2 tiles whatever W). Is that camera value the point under the view's centre, so the shift centres the box on something else, or is it a point the shift moves to the view's centre?
- **What we know:** the rebuild passes the world point at sea level under the view's centre (its whole window, the chrome included) and applies the shift as read; at the tutorial's 512-tile world that moves the box about 1.3 px down on the minimap. The rebuild's continuous zoom scales the box by the closest level's tile width over the shown one (2^level at the three original levels) - an extension, not the original.
- **How to resolve:** read how `+0x1608`/`+0x1610` are set from the 3D camera (`0x10003be0`), or measure the box against the view on History Edition frames at each zoom level (owner recipe step 4).
- **Size checked (UI-MINIMAP-1 B2, 2026-11-16):** the box's size agrees with the History Edition at levels 0 and 1 (docs/re/ui.md 2.9 B2: 5.85 x 5.43 and 11.7 x 10.9 px by the formula, 5.3 x 6.7 and 12.0 x 10.7 px measured at 0.75 scale). Its position could not be compared: the rebuild's start camera and the History Edition's view in the capture differ (OQ-638).

## OQ-638: The original's start zoom level and start camera (UI-MINIMAP-1 B2, 2026-11-16; OPEN)
- **Question:** at which main-view zoom level (frame view object `+0x4c`, vfuncs `+0x10`/`+0x14`, commands 8, 9, 0xa at `AnnoFrame` `0x1000755d`, `0x10007692`, `0x10007710`) and at which camera point does a game start?
- **What we know:** the rebuild's `--play` window opens at zoom group 2 (`main.cpp` `args->group.value_or(2)`, a viewer default, not read from the original), so its minimap box starts at level 2 (23.4 x 21.7 px for a 512-tile world), four times the History Edition's level-0 box in the owner's recording `ui_5.mp4` (which also shows level 1 at 30-33 s). The recording does not show the first frame of the game, so HE's start level is not known either. The rebuild's start camera puts the tutorial's box about 6 px below the human's settlement; HE's box sat on it in the frames measured (the owner had moved the view).
- **How to resolve:** read the view object's constructor and the game start's camera set-up in AnnoFrame (`0x10003be0` and its callers), or record the first frames of a new game in GOG and HE.
- **Fix round (UI-MINIMAP-1 F4, 2026-11-16):** not `[CAMARAPOS]` (OQ-122: `CAMERA_MEMORY`'s slot, `0,0` everywhere). The recording `ui_5.mp4` does show the start (first game frame about 28.5 s): zoom level 1 and the view box on the player's ship marker (within about 2 minimap pixels). The rebuild opens `--play` at group 2 at the scene's centre (2.1 times farther out). The reader of the original's start camera is still unread.

## OQ-639: The sim's player colour fields (UI-MINIMAP-1 B2, 2026-11-16; OPEN, sim lane)
- **Question:** the original keeps the colour slot at player `+0xa8` (property 11, HEAD +0x4C, the game start's assignment) and a default at `+0xa9` (property 60, constructor 0xff; docs/re/annoscene.md 6, 9). The sim's `Player` stores HEAD +0x4C in `default_colour` (commented as `+0xa9`) and leaves `colour_slot` (`+0xa8`) at the constructor's 0 on every load path; no game-start assignment is modelled. Which field should hold HEAD +0x4C, and should the game start's pool (`0x10029100`) be part of the load?
- **What we know:** the app assigns start colours itself (`assets::unit::start_colours`) for the units and, since UI-MINIMAP-1 B2, for the minimap's owner colours (`play.hpp` `minimap_owner_rule`), falling back to `default_colour`; nothing in the sim reads either field for a rule.
- **How to resolve:** the sim lane checks `0x1001d2b9`..`0x1001d430` (HEAD +0x4C → `+0xa8`) against `src/sim/src/scenario.cpp` and decides whether the start assignment belongs in `World::create`.

## OQ-640: What a press on the minimap outside its diamond does, and where the magnifier's buttons sit (UI-MINIMAP-1 C, 2026-11-16; OPEN)
- **Question:** (a) the frame's mouse handler gives a press on the minimap rectangle that misses the diamond to the map's input (`AnnoFrame` `0x10006db7` → `0x10002340`, capture state 1; the same at `0x1000ba31`). Does the View.dll chrome in front (the `WELTKARTE` frame, x >= 779) take such a press first, and what does a press on the parchment left of the chrome (x 765..778 at 1024, outside the diamond) do in the original: select, scroll, nothing? (b) The six `KARTEPLUS` gadgets' rectangles come from a position lookup (View.dll vfunc `+0x24`, `0x100343fd`) that was not read; the magnifier's + and - were measured instead.
- **What we know:** (a) inside the diamond the press jumps the camera (docs/re/ui.md 2.9 Q6). (b) Sprite-SAD on GOG `hud_idle_running`: id 40 at (796, 135) mean 1.81, id 42 at (826, 153) mean 1.19, 19 x 21; ids 44, 46, 48, 50 as section 2.2 measured them.
- **How to resolve:** (a) read whether View.dll's root gadget consumes presses on drawn chrome before the frame's handler (`0x10006c60` caller), or click the parchment outside the diamond in the owner's History Edition recording; (b) read the lookup behind vfunc `+0x24` for gadget ids 1..6.
- **Rebuild default (UI-MINIMAP-1 C):** the packet's choice (orchestrator, 2026-11-16): every press in `minimap_click_area` (the drawn raster and the wrapper rectangle together, x 765..1023, y 10..139 at 1024; x 765..1024 since the fix round's 258-pixel parchment quad) is the UI's, so none reaches the map; only one inside the diamond moves the camera. The buttons use the measured rectangles in `data/ui/hud.txt`.
- **Fix round (UI-MINIMAP-1 F1, 2026-11-16):** the scroll's rolled left end (`fenster.tex` id 3 at (745, 49), `hud.txt` `minimap_curl`) is drawn now and its rectangle is chrome under the same choice: a press there does nothing.

## OQ-650: Pixel layout of the Sell / Buy pages (tabs 2 and 3) (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / original.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** Rectangles of the two sliders (track, knob travel), the four plus/minus buttons, the
  two value texts, the goods grid and its cells, the Add and Delete buttons, the stock bar; text
  format of the values; how an empty list and an empty cell look.
- **What we know:** sizes, textures, tooltips and handlers (D, section 2.4); the background
  `VKEK_HINTERGRUND` should sit at (781, 301) on GOG 1024 x 768 (A). No capture of either edition.
- **How to resolve:** HE recording R2 and R3 (packet), then sprite-sad of each texture on the frames.

## OQ-651: Where View.dll's gadget positions come from (UI-PANELS-PREP, 2026-11-16; PARTLY ANSWERED 2026-11-17)
- **Status:** partly answered (UI-TABS-1 stage B, `docs/re/ui.md` section 5.5): for the player overview and the
  city status page, each page's layout function (vtable slot 29; city `0x1006c4c0`, overview `0x1007fcf0`)
  places the children with gadget slot `+0x5c` `(x, y)` at (page x + 35, page y + C - 244) from float
  constants. Open: whether every other View.dll page uses the same layout slot (check per panel packet).
- **Area:** UI / original code.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** The View.dll builders set size, image, tooltip and handler but no position; where is
  each child's (x, y) defined (slot index + a table, a parent layout pass, the gadget base class)?
- **What we know:** AnnoFrame builders set positions with gadget slot +0x5c `(x, y)` (0x1001ef47);
  View.dll builders add children with slot +0x24 `(gadget, index)` only; page backgrounds are placed by
  `[obj+8](x, y)` in the draw slot (0x1006c7cb, 0x1002130b). Slot +0x24 is 0x10019830 in the city
  panel's and the options view's vtables: it grows the child vector at `+0x5e0` to the index and
  stores the gadget pointer (0x10019883..0x1001991d), so the index selects no rectangle table
  (orchestrator's review 2026-11-16; re-read for this note).
- **How to resolve:** read the gadget base class (0x100188c0 constructor, 0x10018b90 message
  handler) and the gadgets' own default sizes and positions; search the panel's later layout or
  draw pass for writes to the children's position fields.

## OQ-652: Confirm that the HE videos show the plain set at 0.75 (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open, narrowed 2026-11-16 by the orchestrator's review (related: OQ-535).
- **Area:** UI / HE.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** Do the owner's HE videos show the city panel in the plain graphic set at UI scale
  1.0, recorded at 0.75 (2542 x 1351 client in a 1920 x 1080 video)?
- **What we know:** 0.75 x the plain-set positions fits the tab, plank and deny button within 2 px
  (section 3); this prep's first reading ("the `8` set at 1920 x 1080") compared the 0.78125-size
  `8` set with the unscaled plain set and is retracted. `he-ui-scale.md`: UI scale 1.0 at 1200
  lines or fewer, chrome at x = W - 245.
- **How to resolve:** match the 0.75-scaled plain set on `ui_5.mp4` 405 s and `HE_UI_1.mp4` 91 s
  (expected: at least as good as the `8` set's means); or measure a lossless recording made at the
  common set-up (`docs/orchestration/tasks/ui-panels-he-recording.md`), where the plain set must
  match 1:1.

## OQ-653: Add-goods flow and the goods-to-list link (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / original code.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** After "Add goods" and a choice in the chooser (id 0xa0c), which command is sent (0x73
  at the free index, or 0x8a append through sender slot +0xd0)? Does the UI send 0x7c mode 0/1, or does
  the 0x73 handler set the goods record itself? What goods value does Delete send?
- **What we know:** 0x10025790 opens the chooser for the first empty cell; the chooser callback region
  0x10023480..0x1002369b calls helper 0x100249f0 and city slot +0x78; no slot +0xd0 call was found in
  0x10021290..0x10025a00.
- **How to resolve:** read 0x100249f0 and the chooser's selection handler; read AnnoWelt's 0x73
  apply for the goods-setting write.

## OQ-654: Slider units and the property 0x1a2 (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / original code.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** What does property 0x1a2 (0 on the amount slider, 2 on the price slider) select
  (step, display as percent, gold)? Is the price slider's 0..150 a gold price per ton or a percentage
  of the base price (`Preis` in `BGruppen.dat`)? What do the two "00" texts print?
- **What we know:** ranges (0, 100.0) and (0, 150.0) (D); the amount range is later set from the
  capacity (D, likely); corpus prices 1..136 (`annowelt.md`).
- **How to resolve:** read the slider class (factory 0xb17 → 0x1000fa60) property handler and the
  formatter 0x10025110; HE recording R2 with narration of the numbers shown.

## OQ-655: The city-status rows' sources and period (UI-PANELS-PREP, 2026-11-16; PARTLY ANSWERED 2026-11-17)
- **Status:** partly answered (UI-TABS-1 stage B, `docs/re/ui.md` section 5.5, update `0x1006c0f0`): sources
  and signs are read. Row 1 = city statistic 0, row 2 = 1 + 2, row 3 = 4, row 4 = 5, row 5 = 2, row 6 =
  row 1 - row 2 - row 3 + row 4 - row 5 (statistic 2, military, enters twice), row 7 = city `+0x64` ->
  `+0x20` / 256. Open: the period of the statistics (the sim's decay, `SimConfig::stat_decay_den`, is
  the rebuild's reading, not checked against a recording), the labels of statistics 4 and 5 (OQ-693)
  and the knowledge source (OQ-695).
- **Area:** UI / simulation.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** Which city field (and which period: per minute, running, last cycle) does each of rows
  1-5 show, where does row 7 "knowledge" come from, and with which sign does each of rows 3-5
  (purchase costs, sales revenue, military costs) enter the balance (row 6)?
- **What we know:** `CityAccounts` holds the five money statistics (ECON-BOOK-1); HE 6:45 shows
  91 / 248 for a 120-inhabitant town (one sample). Both captures (GOG `f15_kontor`, HE `ui_5` 6:45)
  show row 6 = row 1 - row 2 with rows 3-5 at 0; the guess "- row 3 + row 4 - row 5" from the
  row names is not evidence. The page update functions (slots +0x9c / +0xa0 of
  vtable 0x100a0a70: 0x1006bfe0, 0x1006c070) were not read.
- **How to resolve:** read those update functions (the balance sum among them); HE recording R1
  holding the panel open for 60 s, ideally in a city with trade and military costs (rows 3-5 not 0).

## OQ-656: What "Deny building material" does to the sim (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** simulation.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** The toggle sends 0x7c mode 9 for goods 0x29 (tools) only, value 0x7fff00. Does the
  original's mode-9 handler (AnnoWelt 0x1002dbd0) apply it to the other build goods, and how does a
  reserve of 32 767 t on tools stop house upgrades (population-live.md section 5)?
- **What we know:** D section 2.3; the sim stores `build_goods[g - first].setting` for the one goods.
- **How to resolve:** read 0x1002dbd0's mode-9 branch and the upgrade check; HE recording R4.

## OQ-657: The crest at the right end of the city name plank (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / original.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** Which texture is drawn in the 42 x 55 gadget at the plank's right (a house picture on
  `f15_kontor`), and what selects its frame (settlement stage, player)?
- **What we know:** the builder sets `GRNATIVESCHILDER` first (0x1006aa06); no frame of
  `GRNATIVESCHILDER`, `GRPLAYERSCHILDER` or `KLPLAYERSCHILDER` matches (best 43.9).
- **How to resolve:** read the city panel's update for property 0x198 on that gadget; search other
  `ToolGfx` files for the picture.

## OQ-658: Foreign Kontor panel and ship trade at a Kontor (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / original, simulation.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** When is panel 0xa36 shown instead of the city panel? Which of its grids is
  "Purchase" and which "Sales"; what do the cells and the price texts show? Which ship pages (0xa51,
  0xa53-0xa58, 0xa6e) appear at an own vs a foreign Kontor, and which commands do they send?
- **What we know:** inventory in section 2.7 (D).
- **How to resolve:** HE recording R5 (another player's or a trader's Kontor, ship docked there);
  read the right-panel host's selection switch around 0x1003a7d6.

## OQ-659: Which goods each stock page lists (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open.
- **Area:** UI / data.
- **Spec:** [`docs/re/ui-warehouse-trade.md`](re/ui-warehouse-trade.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-warehouse-1.md`.
- **Question:** The membership and order of goods on tabs 4-7 and in the chooser (raw 21, building 4,
  consumer 14, weapons 8 icon frames) and the goods → icon frame map (`LinkTO_GetWarenGfxid`,
  0x10088220 / 0x100881c0).
- **What we know:** D section 2.6; the raw page special-cases `STEINE`, `MAMORSTEIN`.
- **How to resolve:** read 0x10088220 and the category builders' loops; HE recording R3 (each tab
  held 3 s with a known stock).

## OQ-660: Ship view host and selection (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** Under which main tab does the ship view sit, and how is a ship selected and deselected? Does a single click select; does a ship-list row click select and centre (key **J** "jump to active object", C p4); what does Esc or a deselect do; does selecting a ship switch away from the bust or construction tab?
- **What we know:** HE shows the ship view under the "?" main tab (highlighted while a ship is selected) and selects by a drag rectangle (M-HE `HE_UI_1.mp4` 00:46.0-00:57); clicking empty sea leaves the "?" tab with `MAX_PIC` (00:50.0). The GOG runner never reached a selected ship (`ui.md` section 1).
- **How to resolve:** the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, steps on selection and lists); read the GOG view switch from the `[view+0x9c]` callers.

## OQ-661: Exact rectangles and disabled drawing of the ship and player views (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** Where exactly does every element of the ship tabs and the player tabs sit; where does the disabled (hatched) overlay come from; where are the cannon slot and the second separator?
- **What we know:** HE positions are measured ±2 px on a compressed 0.75 video; GOG has no ship-view shot. The builders set only sizes (gadget slot `+0x50`); the position source is unread (OQ-651). Disabled treaty buttons and action tabs draw at rms 27-42 against their frames on GOG and hatched on HE (section 3). The player info's seventh row is not open: the code builds seven text gadgets (`View.dll` 0x100800c7, section 2.10).
- **How to resolve:** lossless HE frames at the common recording set-up (`docs/orchestration/tasks/ui-panels-he-recording.md`) of every ship tab and the player tabs; read the position source (OQ-651) and the disabled draw.

## OQ-662: Load/unload tab layout (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** Where do the hold slots, arrows, amount balls, category tabs and the city goods list of the ship's load/unload tab sit, and which goods does a category show (`ship-cargo.md` OQ-CARGO-5)?
- **What we know:** Never captured (greyed before a Kontor in HE; unreached in GOG). Builder D `0x10059d00..0x1005a5c0`; the click chain and the amount buttons 1/5/10/50 are in `ship-cargo.md` sections 2 and 11.
- **How to resolve:** the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, load/unload step); sizes from the builder.

## OQ-663: Behaviour verbs (stop, sink, flag, patrol, boarding) (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** What records stand behind net client `+0x88` (MP `0x75`) and `+0xc0` (MP `0x84`) for stop, sink, flag and patrol; what does the orange X mark (state off, or not allowed); how does the patrol-point pick mode work; how is a boarding target chosen; which world functions apply them?
- **What we know:** Behaviour tab builder D `0x100603b1..0x10060878`; patrol mode `0x1005fc00` with `[view+0x634]`; boarding handler `0x10060960`; sink = client `+0x88(0xb, ...)` (section 4, commands table). The rebuild has none of these commands.
- **How to resolve:** read the AnnoFrame packers of `0x75` and `0x84` and the AnnoWelt functions they reach; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, behaviour step).

## OQ-664: Treaty button state and the partner list (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** How is a treaty button's state (property `0x1cc`, 0..3) computed from both players' `Player::relations` and pending offers; when are the buttons disabled (natives, pirates, an undiscovered "Unknown" partner, no trade agreement for an alliance, C p19); what rule and colours does the mood bar `STIMMUNG_PLAYER` (44 frames) follow; why does the HE list show five cultures although C p18 says natives are not listed; in which order are partners listed?
- **What we know:** The three handlers read `0x1cc`, send and write the new state (state machine of section 2.11, D `0x10084a80`, `0x10084b20`, `0x10084bc0`); the send path ends in AnnoWelt `0x100ad280` (single player) or MP type `0x6f`. The partner rows choose player or culture shields by kind (D `0x10085100..0x100854ad`). The rebuild keeps `Player::relations` but no offer record.
- **How to resolve:** read where the diplomacy page writes `0x1cc` on update and the world side of `0x100ad280`; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, diplomacy-after-contact step).

## OQ-665: Tribute (demand and pay) (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** What is the field layout of the `0x70` record, what are the slider ranges, which world function applies it, how is a goods tribute fulfilled by unloading (C p20), and how does the AI answer?
- **What we know:** `0x70` is 9 bytes, packed by AnnoFrame `0x1005dc40` from net client slot `+0xac` (two call shapes, `0x10080d84`, `0x10080dc7`); this prep read it only in outline (goods, bit-packed mode/flags, u32 amount, two player ids). The pay action `0x10084080` reads the partner's demand (partner slot `+0xa4`) and sends it back with flag 1.
- **How to resolve:** read `0x1005dc40` field by field and the world function behind slot `+0xac`; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, tribute step).

## OQ-666: Diplomatic messages (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code; sim or net (lane decision)
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** What does a `0x7b` message (five canned messages) do to the receiving player or AI, how is it displayed, and does it belong to the sim (AI mood) or only to the net layer?
- **What we know:** Send `0x100830d0`: net client slot `+0xb0`(0x14, message index, partner, local) → MP `0x1005e460` type `0x7b` (D); texts `DIPLOMATIEMESSAGES` 0-4 (line 5 "Reserved"); icons `MELDUNGS_ICONS` 12 frames 27 × 28; `state.md` lists `0x7b` with chat.
- **How to resolve:** read the receiving side of `0x7b` in AnnoFrame and AnnoWelt; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, messages step, say whether the player answers).

## OQ-667: Selling and buying ships (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** What are the price slider's range and step and the `SCHIFFVERKAUFFLIP` states; who buys an offered ship and when (AI, Venetians); where does the purchase list come from, at which price; what are the two commands' records?
- **What we know:** Sell tab D `0x10064451..0x10064cb8`; offer / withdraw `0x10064f20`, `0x10064f30..0x10065040`; buy `0x10061770`; the HE purchase list was empty (`HE_UI_1.mp4` 01:01.0).
- **How to resolve:** read those handlers to their packers and the world side; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, sell/buy step).

## OQ-668: Ship list rows and ship names (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** Which row text colour (HE: red), what do `SCHIFF_ROUTE` frame 0 (32 × 28) and frame 1 (34 × 25) mean (on route / idle), is the `SCHIFF_LISTENENERGY` height the health share, in which order and which ships (own only?) are listed, what does a row click do, and how does a new ship get its name from `SHIPS` (107 lines)?
- **What we know:** List builder D `0x10061f21..0x100622d8`; GOG `f15_ship_list`, HE `HE_UI_1.mp4` 01:44.5 and 02:18; the bar meaning is S. The rebuild's `Figure` has no name.
- **How to resolve:** read the row update and the ship-naming code; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, lists step).

## OQ-669: Trade-route editor mapping (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-ships-diplomacy.md`](re/ui-ships-diplomacy.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-ships-diplomacy-1.md`.
- **Question:** What do "Load I / Load II / Unload I / Unload II" (`SCHIFF_ROUTETAB`) select; how do the route-point list, the four goods slots, `VERLADEPFEILE`, the amounts and `ROUTEAKTIV` map onto the original route nodes and onto `FreightStop` / `FreightAction` / `FreightControl`; where is a route point set (a map click on a warehouse?); what are the 16 text gadgets (`cmp esi, 0x10` at `0x100286ea`)?
- **What we know:** Gadgets and handlers in section 2.8; route node fields `+0xc` goods, `+0xe` direction, `+0xa` tons (`ship-trade-routes.md`).
- **How to resolve:** read the route handlers (`0x10028bf0`, `0x10028c90`, `0x1002ac90` / `0x1002aca0`, `0x1002acb0`) to the node writes; the ships packet's HE recording (`ui-ships-diplomacy-1.md` section R, trade-route step).

## OQ-670: Does the player statistics screen pause the game, and how? (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Does game time stop while `tFrameSpielerStatistik` is open; by which mechanism (a frame flag or a speed command); does multiplayer differ?
- **What we know:** HE: no game time seemed to pass while it was open (boat timing, the wood line ends at the opening; `ui_5-report.md` section 2): **inferred**, not decoded. GOG: no pause call found in the frame.
- **How to resolve:** read the frame's slot 19 `0x10013cb0` message table (cases at `0x10013d38`) and the frame manager; the statistics packet's HE recording (`ui-statistics-1.md`, pause-check step).

## OQ-671: Which key closes the player statistics screen (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Which key closes it: ESC, `-` again, or any key?
- **What we know:** HE 8:50.45 closed with the mouse resting still (no click). The exit button `0x10014dd0` → `0x100147f0` sets the close flag `+8`.
- **How to resolve:** read the frame's key path (slot 19, the frame manager); the statistics packet's HE recording (`ui-statistics-1.md`, first step).

## OQ-672: Supply series colours and meaning (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Which supply row (production or demand) is drawn in which colour, how is `0xfaf023` interpreted, and did the HE change it?
- **What we know:** Code: two polylines per goods, colours `0xfaf023` and `0xfffff0` (`0x100147a6`, `0x100147c7`); HE shows one yellow dashed line at about 1 t on food and beer; the stocks colour table reads as `0x00BBGGRR`.
- **How to resolve:** read the supply draw `0x10014410` in full; the statistics packet's HE recording (`ui-statistics-1.md`, overview step).

## OQ-673: Axis label placement and font of the statistics charts (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** By which rule are the axis labels placed (count from the width? a per-label offset?), and in which `.zei` font?
- **What we know:** Labels 20…280 (step 20) and 30…270 (step 40) do not sit on the 10-s ticks: "20" is centred on the 10-s tick, "280" on 280 s (HE `s_006`, `s_130`).
- **How to resolve:** read the chart class `tDrawLayerDiagramm` in `AnnoDisplay.dll` (not opened yet).

## OQ-674: Goods icon hover and tooltips on the statistics screen (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Which states (idle, hover, pressed, disabled) do the goods icons' three texture messages (`0x198`, `0x199`, `0x19c`) select, and where does the tooltip's goods name come from (the game's name lookup kind `0x20`, or the `WARE_*` sections)?
- **What we know:** The icons get a tooltip and the three messages (D `0x10012cbb..0x10012d41`); the lookup kind `0x20` gives the internal name; `ui_5` has no hover.
- **How to resolve:** read the icon builder's messages and the tooltip binding; the statistics packet's HE recording (`ui-statistics-1.md`, hover step).

## OQ-675: Statistics memory slots: meaning (ownership decided by the owner) (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open for the meaning; **ownership decided by the owner 2026-11-16**
- **Area:** simulation / save format
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Are `SEL_0`…`SEL_7` (player `+0x370`, `+0x37c`) exactly the statistics memories, and what does the record's flag u16 hold besides 0 and 1?
- **What we know:** Player slots `+0x130..+0x13c` (`0x10018870..0x10018900`) hold a selected city entry and a vector of `{u16 goods, u16 flag}` per memory; saved as `SEL_%d` (writer `0x1001ec62`); the match with the memories is likely from shape and slot count. **Owner decision 2026-11-16:** the memories are saved game state, as in the original: player state, saved and loaded with the game, synchronised in multiplayer (the rebuild keeps them in the hashed sim state, changed by `SetStatsGoods` / `SetStatsCity`, section 5.2).
- **How to resolve:** read the `SEL_n` loader in AnnoWelt and survey the corpus values with the `tools/` readers.

## OQ-676: Productivity inputs of the statistics sampler (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** simulation / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** What do the rate getters `+0x94` of the farm (`0x1006ef30`), the mine (`0x1006e2f0`) and the base class (`0x10025410`) return; what is the second argument of type `+0xc8(j, 0)`; which building list does city slot `+0x60` → `+0x24(1)` enumerate; what are the unwritten block byte `+0x0001` and the bytes `+0x30bc` / `+0x30bd`?
- **What we know:** The workshop getter `0x100684e0` = `u16 +0x20 · 60 >> 10`; the productivity rule is in section 3.1; the productivity rows themselves are fully written (row 59 at `[city + 0x28de + g]`, g = 0..69, `0x1002d615..0x1002d64b`).
- **How to resolve:** read the three getters and city slot `+0x60` in AnnoWelt.

## OQ-677: Rating screen data (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, simulation
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Which player and world values and which score formulas fill the rows of `tFrameGameStatistik` (`STATISTIK` lines 3-16: villages, subjects, satisfaction, capital, islands, soldiers defeated/died, ships sunk/lost, enemies, bonus, summary); what is the player record `STATIS` (12 bytes); why does the HE's `HISCORE_UNTERGRUND` differ?
- **What we know:** Init `0x1000f5e0`; `ui.md` section 9.5 has the screen; out of the statistics packet's first steps.
- **How to resolve:** a read of its own: the init, the row fill and the `STATIS` writer.

## OQ-678: HE presentation of full-screen frames (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / HE
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Where does the grape-vine pillarbox art come from; does a full-screen frame follow `UI_SCALE` or always fit the window height; how is the stretched frame filtered?
- **What we know:** HE draws the 1024 × 768 frame stretched to the client height (×1.3229 in the `ui_5` capture) and centred, with the border left and right (M-HE); `he-ui-scale.md` covers the in-game UI, not full frames.
- **How to resolve:** find the border art in the HE files; a recording at the common set-up (client 1024 × 768, where the frame is 1:1) and one at another window size or UI scale.

## OQ-679: City list semantics on the statistics screen (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-statistics.md`](re/ui-statistics.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-statistics-1.md`.
- **Question:** Confirm that "Alle anzeigen" shows the average over the player's cities and the y-max quirk; is the red text the selected entry; in which order are cities listed (player list or (island, city)); how does the list scroll with more than about 25 cities?
- **What we know:** Average: D `0x10014350..0x10014371`; y max: `if (ymax < cap_i) ymax += cap_i` over the cities, then divided by their count (`0x1001402e..0x10014091`); the first entry is drawn red on HE.
- **How to resolve:** the statistics packet's HE recording (`ui-statistics-1.md`, city-list steps) with two or more cities.

## OQ-680: HE main-menu "Optionen" and the GOG multiplayer switch (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / HE, original code
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Does the HE main menu's "Optionen" open the original resolution list (section 2.4) or the HE settings overlay, and where is the interface-scale slider `he-ui-scale.md` mentions? Which gadget does the GOG `MULTIPLAYER` value show or hide, and does the HE bypass the check?
- **What we know:** Not in any HE capture; `he-ui-scale.md` speaks of "the main-menu slider" (A: probably HE settings). GOG reads `MULTIPLAYER` at 0x10028860 and writes `value != 0` to a gadget attribute (0x1002887f..0x100288b1); the HE shows "Mehrspieler" without a registry change.
- **How to resolve:** the options packet's HE recording (`ui-options-mainmenu-1.md`, R1 main-menu options step); trace 0x10028860's caller in GOG.

## OQ-681: GOG main-menu Options: DETAILS and the supported modes (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** What does `DETAILS` change in play, and which stored value means "on"? Are the modes other than 1024 × 768 disabled on the Wine desktop by the support check?
- **What we know:** The init 0x10025b60 flips the flag once through 0x10025c10, which ties the stored value to the shown line; the support check is display `+0x90`(w, h); seven clicks did not move the tick on the Wine runner (`f16_opt_click_0..6`).
- **How to resolve:** trace the `DETAILS` reader (AnnoFrame 0x1000cc9f); a Windows-harness check (owner's call).

## OQ-682: In-game load and save details (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, app
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** In which order are saves listed; what default name is in the plank; how long may a name be; when does `MESSAGEBOX` 17 show; does delete ask first; does saving over a selected row reuse its GUID file?
- **What we know:** The list is the profile's `*.sav` files (`FindFirstFileA`, 0x1007c617), each named by its `ALIASNAME` (0x1007c44d..0x1007c4c8); `CompareFileTime` is used near 0x1007c54a; a new save gets a GUID name (0x1007c209, 0x1007c286); `MESSAGEBOX` 17 "Overwriting of savegames in Singleplayer only!" exists (P).
- **How to resolve:** read around 0x1007c54a and the save and delete handlers (refs 0x1007ced3, 0x1007ce33); the options packet's HE recording (`ui-options-mainmenu-1.md`, R2 load and save steps).

## OQ-683: The options exit door (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** What does frame call `+0x58`(0x10) do (a confirm box, `MESSAGEBOX` 21-23?); does it return to the main menu or end the program; does it write `Lastgame.sav`?
- **What we know:** Handler 0x1007a370 calls frame `+0x58`(0x10) (D). Overlaps `ui.md` OQ-549.
- **How to resolve:** read the frame's `+0x58` handler for 0x10; the options packet's HE recording (`ui-options-mainmenu-1.md`, R2 door steps).

## OQ-684: The pause box texts and which screens pause (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open (the texts sub-question is now ANSWERED, UI-PAUSE-2a, 2026-11-29: see below)
- **Area:** UI / original code
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Which texts does the pause box use — **confirmed by UI-PAUSE-2a (2026-11-29): `MESSAGEBOX` 24 / 16**,
  not an assumption; does the gear tab or any options page pause the game; does P work while a menu page is open?
- **What we know:** The box is `MESSAGEBOX_BK` at (222, 191) with one `MESSAGEBOX_BUTTONS` button at (286, 500) (`ui.md` 9.4, `f15_pause`); texts 24 "Pause!" and 16 "Continue game" exist (P, confirmed against the owner's game folder's `Texte.dat` and glyph-matched against `f15_pause.png`, UI-PAUSE-2a); `data/ui/hud.txt`'s `pause_text`/`pause_label` previously pointed at the wrong indices 27/19 (a miscount, not a different rule), fixed by UI-PAUSE-2a; the statistics screen appears to pause, inferred from `ui_5` only (OQ-670).
- **How to resolve:** read the pause box builder; the options packet's HE recording (`ui-options-mainmenu-1.md`, R2 pause step).

## OQ-685: Choose game: folders, headings and icons (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, data
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Which `Scenes` folder feeds which heading (`SZ_AUSWAHL` 4..9); in which order are rows listed; what do the `SCENARIOB_*` icons mean and in which column; why does GOG list five endless rows (Citizen..Marquess) under heading 8 while `0011SingleEndlosAddon` holds three `.sze`?
- **What we know:** Folder names are not in `AnnoFrame.dll`; paths are formatted from `%s\Scenes\%s`, `%s\scenes\%s%s`, `SaveGame` (0x10095424..0x10095454, P); icons `SCENARIOB_SPIELDAUER`, `_SCHWIERIGKEIT`, `_SPIELERMIN` / `MAX` (P); the GOG list on `x_choose_game` (M-GOG).
- **How to resolve:** read the list fill of the choose-game frame (0x1002e2c0 and its helpers); the options packet's HE recording (`ui-options-mainmenu-1.md`, R1 new-game step).

## OQ-686: The HE settings overlay: items and where values persist (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / HE
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Which items does the HE "Spieleinstellungen" overlay have (is there a sound page); do `MUSIC_VOLUME` / `SOUND_VOLUME` in the HE registry replace or mirror the profile `VOLUME`; what does "Bestätigen" apply; where do the values persist?
- **What we know:** One frame (`overlay_146.6.png`): sections Grafikeinstellungen and Steuerung, a greyed "Bestätigen", X, a keyboard icon; code in `AnnoDisplay.dll` (`onlineoverlay::Anno2GameSettings`, `CSettings*`, `SoundSettingsList`, P strings); `he-ui-scale.md` section 1: the registry is not the whole story.
- **How to resolve:** the options packet's HE recording (`ui-options-mainmenu-1.md`, R1 options step); read `OnGameSettingsApplied`'s writes.

## OQ-687: How the HE fits the 800 x 600 menus to the window (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / HE
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** What exact scale and filter does the HE use for the menus; where does it place `RESOLUTION_BORDER_*` at other aspect ratios; is a wide but short client ever width-limited?
- **What we know:** 2.25 screen px per menu px at a 1351-px client (A, `he_29.5.png` at 1.69 video px); border textures HE `Startup.tex` ids 21..24 (P). The owner declined the HE fit as the rebuild's default (options packet, decision 2: a design study instead), so this is reference only.
- **How to resolve:** the options packet's HE recording (`ui-options-mainmenu-1.md`, optional R1 sizes step); read `OnResize(false)` in HE `AnnoDisplay.dll`.

## OQ-688: Music and speech volume, song names (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / original code, formats
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Which `VOLUME` i32 is music; does a slider move write `user.dat` at once; how are song names made from file names?
- **What we know:** Overlaps main's OQ-111 items 1 and 2. The music slider's path is 0x1007b9c0 → 0x1007aa30, which passes 10 · v (0 .. -2500, DirectSound hundredths of a dB, A); the speech path at 0x1007e313 is not traced; both sliders were seen to write at once (`user-dat.md`); the HE shows "Capturetrip" for `Music\normal\Capture-trip.WAV`.
- **How to resolve:** trace 0x1007e313; move one slider at a time and diff `user.dat` (OQ-111).

## OQ-689: The HE sixth options line and HELPPLAYER (UI-PANELS-PREP, 2026-11-16; OPEN)
- **Status:** open
- **Area:** UI / HE, formats
- **Spec:** [`docs/re/ui-options-mainmenu.md`](re/ui-options-mainmenu.md) (section numbers in this entry are that spec's); draft packet `docs/orchestration/tasks/ui-options-mainmenu-1.md`.
- **Question:** Is the HE's sixth `TOOLTIP:OPTION` / `OPTIONSUBS_TEXTE` line "Options" a hidden sixth page or the gears page's banner? Is profile `HELPPLAYER` the active-help toggle?
- **What we know:** Only five sub-tabs are visible in HE (M-HE); `HELPPLAYER` matches the toggle by name only (A); the second half is main's OQ-111 item 4.
- **How to resolve:** the options packet's HE recording (`ui-options-mainmenu-1.md`, R2 first steps: the gears overlay's banner, active help on and off with a `user.dat` diff).

## OQ-641: Why the History Edition's bust showed the ship list after a ship's own tabs (UI-TABS-1, 2026-11-16; OPEN)
- **Question:** in the owner's History Edition run `HE_UI_1.mp4` the player view showed sub-tab 0 (the overview) at 00:44.0-00:46.0 and was not shown again until the bust click at 01:44.25, which showed sub-tab 3 (the ship list, "Sanata"). In between the owner had used the ship view's sub-tabs under "?", among them its tab 5, the same ship list (00:59.9). What set the player view's column to 3?
- **What we know:** the GOG code (View.dll) shows the player view again with its column's own selection (`0x10034ab0` -> `0x100335d0`(1) -> message 1 -> `0x1007e9c0` -> `0x1007f600`, which reads property `0x1b3` of the column `[view+0x5d4]+0xc`); only a click on that column (`0x1007f730`) or the HUD message 0x10 with param 4..7 (keys, `0x10033485` -> table `0x1007ea3c`) change it. No key was pressed in the recording as far as the frames show. GOG's own runner never showed the ship view (docs/re/ui.md 1). Possibilities: the ship list page is shared by both views and its activation updates the player column; the History Edition differs; an unseen key.
- **Rebuild default (UI-TABS-1):** the GOG code's rule: a view shows the sub-tab it showed last, the bust from the overview stays on the overview.
- **How to resolve:** read the ship view's tab 5 page activation (`0x10061f21..0x100622d8`) for a message to the player view, or record in the History Edition: start, ship view tab 5, bust; and start, bust, without the ship view.

## OQ-642: What the "?" tab shows with nothing or something else selected, and whether its sub-tab is kept per city (UI-TABS-1, 2026-11-16; OPEN)
- **Question:** the "?" main tab's view (`[hud+0x5e4][2]`, View.dll `0x100335d0` case 2, which also calls the view's vfunc `+0x8c`(-1)) shows the city view with eight sub-tabs on GOG `r2_tab_help` (taken after the runner clicked the Kontor), but only the castle background (`MAX_PIC`) in the History Edition with nothing selected (`HE_UI_1.mp4` 00:50.0, 02:22.7) and the ship view while a ship is selected (00:46.2). Which object decides, and does the city view keep its sub-tab across "?" visits and across cities?
- **What we know:** the city view's activation re-shows its column's selection (message 1, `0x1006a439` -> `0x1006af30`), so one city view object keeps its sub-tab; whether the "?" host keeps one object per kind or per selection was not read.
- **Rebuild default (UI-TABS-1):** "?" always shows the city view (UI-WINDOW-1 R2's panel), which keeps its sub-tab like the other views. Selection-dependent content is the warehouse / ship packets' (`ui-warehouse-1.md`, `ui-ships-diplomacy-1.md`).
- **How to resolve:** read the "?" view's factory and its vfunc `+0x8c` / `[+0x5f8]` (`0x100191a0`), or capture GOG: "?" before any selection, after a Kontor click, after a second city.

## OQ-643: Esc from the construction menu with something selected, and the switch's side messages (UI-TABS-1, 2026-11-16; OPEN)
- **Question:** (a) Esc sends the HUD message 0x10 param 2 (AnnoFrame.dll `0x1000bd43`); with the construction tab showing and no info panel / demolish flag, View.dll `0x1003337c..0x100333a3` asks the selection holder `[hud+0x618]` (vfunc `+0xc8`, then `+0x28`) and sends param 3 (the "?" view) when something is selected, else param 4 (the player overview). The rebuild always gives the overview. (b) Every sub-tab switch first sends message 6 to sub-page 1 of the player view (`0x1007f62a`) and to sub-pages 2 and 3 of the city view (`0x1006af5e`, `0x1006af75`); its meaning is not read. (c) Lower-case key k sends the same param 2 as Esc (`0x1000c256`).
- **Rebuild default (UI-TABS-1):** Esc on the construction grid gives the player view at sub-tab 0 (unchanged from UI-PLACE-2); message 6 and key k are not modelled.
- **How to resolve:** read vfunc `+0xc8` / `+0x28` of the selection holder and the pages' handlers for message 6; capture GOG: select a house, open the construction menu, Esc.

## OQ-644: The bodies' backgrounds of the sub-pages not yet built (UI-TABS-1, 2026-11-16; OPEN)
- **Question:** which plate each sub-page draws under its content: the player view's city list, ship list and ships for purchase (GOG `f15_city_list`, `f15_ship_list`: not `SPIELER_BILANZ_BK`, 0.01 of its pixels exact), the city view's sub-tabs 1-7 (no shot), the options pages 1-4 (`OPTION_BACKGROUND` 18-36 % of its pixels exact on `f15_options_y360..y510`, the rest covered by the page).
- **What we know:** the overview's `SPIELER_BILANZ_BK` (0.94 exact on `hud_idle_running`), the city view's `STADT_BILANZ_BK` and the options main page's icons are sub-tab 0's own (0.00-0.03 exact on the other pages); the crest `GRPLAYERSCHILDER` 1407 is the player view's on every page (1.00 on `f15_ship_list` and `f15_city_list`).
- **Rebuild default (UI-TABS-1):** a placeholder page draws its view's column and crest and, in the options view, `OPTION_BACKGROUND`; nothing else (data/ui/hud.txt, `body` names the packet that fills it).
- **How to resolve:** each page's builder (`ui-ships-diplomacy.md` 2.6-2.7, `ui-warehouse-trade.md`, `ui-options-mainmenu.md` 2.6) and its GOG shot.

## OQ-690: Whether any static (Anlagen.dat) object is ever drawn in its owner's colour (RENDER-DIRECT-1a, 2026-11-17; OPEN)
- **Question:** OQ-022 already confirms the COLORS record's `flag` 4 means `EffectsMulti`, a player-colour-variant palette kind, and names `Flagge01_01.PCX` (Anlagen.dat colour-table id 109) as a user of it. Today's code path never applies it to a placed object: `assets::building::to_rgba` (the static-frame decoder `iso.cpp`'s `SpriteCache::get` calls) has no colour parameter at all, and `assets::figure::player_coloured`/`recolour` are called only from `assets/src/unit.cpp` (live ships/soldiers), never from the static draw path. Does the *original* ever draw a static object (a flag, say) tinted by its owner's colour, or is `EffectsMulti` on `Flagge01_01.PCX` unused by placement (e.g. only reached through a UI icon, not a placed ANLAGEN object)? A decoder-level test (RENDER-DIRECT-1a's own `static_player_colour_eligibility`, `bench_frame/main.cpp`) found 40.6% of static frames have at least one pixel matching the green-dominance test `recolour` uses — but that test cannot distinguish ordinary green content (grass, trees, foliage) from a genuine player-colour marking, so it does not answer this question either way.
- **What we know:** OQ-022's own kind=4/`Flagge01_01.PCX` finding (D: `AnnoGame.dll` `0x10004e60`); the static decode path's lack of a colour parameter (C: `iso.cpp:322`, `building.hpp`, `iso.hpp:276-277`).
- **How to resolve:** check whether any `ANLAGEN` entry's `palette_ids` references colour table id 109 (or another `EffectsMulti`-kind table); if so, check whether the original ever renders that entry recoloured (Ghidra on the building-frame decoder/blitter in `AnnoDisplay.dll`, or a capture of a placed flag object across players in the original/History Edition).

## OQ-691: Which city the "?" view's city status page shows (UI-TABS-1 stage B, 2026-11-17; OPEN)
- **Question:** which city the city status page (the "?" view's sub-tab 0) shows in each state: after a click on an own Kontor or marketplace, after a click on a foreign one, with nothing selected, and after a main-tab press.
- **What we know:** the page's update `0x1006c0f0` reads the city at `[page+0x634]`, which the message handler `0x1006c030` stores from a message object whose kind (slot `+0x14`) is `0x1a00` (slot `+0x18` gives the city); a click on the own Kontor (GOG `f15_kontor`) or marketplace (HE `ui_5.mp4` 6:41) opens it. HE with nothing selected shows only the castle background (OQ-642).
- **Rebuild default (UI-TABS-1 B):** the page shows the status bar's city (docs/re/ui.md 5.2: the city on the island the view is centred on, else the player's first), because no Kontor click opens it yet; the fact `hud.counters.city` names it.
- **How to resolve:** read who sends message `0x1a00` (the Kontor/market click path in View.dll and AnnoFrame.dll) and capture the page after clicks on two different own cities.

## OQ-692: The balance rows' text placement rule, cut and refresh (UI-TABS-1 stage B, 2026-11-17; OPEN)
- **Question:** why the text of a 195 x 15 text gadget (class `0xb1c`, alignment `0x1c6` = 1) starts 3 rows above the gadget, whether the gadget also cuts at its bottom and at its left edge, and how often the original refreshes the figures.
- **What we know:** measured, not read: right edge on the gadget's right edge, top at gadget y - 3, the glyph rows above the gadget not drawn (glyph-match on `hud_idle_running`, `f15_kontor`, `r2_tab_help`, 0 differing pixels; the '1' and '5' lose their top outline row); digits never reach the bottom (glyph rows 2..16 of 25). The update functions run from vtable slot 40 (`0x1006c070`: every call, the deny toggle only after a 1000 ms stamp; overview `0x1007f8d0`); what calls slot 40 and how often is not read.
- **Rebuild default (UI-TABS-1 B):** `text_dy -3`, `clip box` (cut to the whole gadget), figures refreshed every frame from the latest snapshot.
- **How to resolve:** the text gadget's draw method (class `0xb1c`, View.dll factory `0x10019d60`) and its caller chain; a shot with a figure wider than the gadget.

## OQ-693: The names of the city statistics 4 and 5 (UI-TABS-1 stage B, 2026-11-17; OPEN)
- **Question:** which of the city statistics 4 (`+0x5fc`) and 5 (`+0x600`) holds the city's trade sales and which its trade purchases.
- **What we know:** the sim names index 4 `trade_sales` and index 5 `trade_purchases` (`docs/re/population.md` section 8, HEAD2 0x38 / 0x3c in `scenario_formats.cpp`). The city status page prints index 4 on row 3 ("Purchase costs" / "Einkaufskosten", tooltip `TOOLTIP:INFOSTADT_STADTMAIN`) and subtracts it, index 5 on row 4 ("Sales revenue" / "Verkaufserlöse") and adds it (View.dll `0x1006c234`, `0x1006c275`, `0x1006c2ef..0x1006c2fd`); the overview does the same with the player's `+0x80` / `+0x84`. So either the sim's names are swapped or the page's labels name the other side of the trade.
- **Rebuild default (UI-TABS-1 B):** the rows follow the original's index (row 3 = `trade_sales`, row 4 = `trade_purchases`); no sim field is renamed. Both are 0 until the sim trades (no trade stage yet).
- **How to resolve:** the trade function `0x100ac360` (AnnoWelt), which adds to them: which one grows when a city sells.

## OQ-694: The player's own terms of the overview's rows 3-5 (UI-TABS-1 stage B, 2026-11-17; OPEN)
- **Question:** what feeds the player's statistics `+0x80` / `+0x84` and the unit upkeep sums `+0x88` / `+0x8c`, which the overview adds to the cities' purchase costs (row 3), sales revenue (row 4) and military costs (row 5).
- **What we know:** player getter `+0x9c` (`0x1001c0f0`): 2 `+0x88`, 3 `+0x8c`, 4 `+0x80`, 5 `+0x84`, raw; the overview adds them at `0x1007f921..0x1007f96d`. The sim holds them (`Player::upkeep_a/b`, `stat_a/b`) and books and decays them (`player.cpp`), but nothing adds to them: no unit upkeep is charged for ships or soldiers, and the writers of `+0x80` / `+0x84` are not read. HE on the ship start shows 17 in row 5 (`HE_UI_1.mp4` 44.5 s), GOG `hud_idle_running` 16.
- **Rebuild default (UI-TABS-1 B):** overview rows 3, 4, 5 and the balance row 6 stay empty.
- **How to resolve:** the writers of player `+0x80..+0x8c` (figure creation and removal, the trade function), then a sim rule that feeds them.

## OQ-695: The city's knowledge on the city status page (UI-TABS-1 stage B, 2026-11-17; OPEN)
- **Question:** what the "Knowledge in city" figure (row 7) counts.
- **What we know:** row 7 = city slot `+0x64` (`0x1002dfd0`: the object at city `+0x320`), its slot `+0x20`, divided by 256 toward zero (View.dll `0x1006c145..0x1006c167`); GOG `f15_kontor` 0, HE `ui_5.mp4` 6:45 9. The sim has no research sub-object for a city (OQ-157).
- **Rebuild default (UI-TABS-1 B):** row 7 stays empty.
- **How to resolve:** the object at city `+0x320` and its slot `+0x20` (AnnoWelt), with OQ-157.

## OQ-700: Does the status bar keep the last map tile while the mouse is over the panel or the bar? (UI-STATUS-1, 2026-11-17; OPEN)
- **Question:** the status bar reads the tile of the frame's cursor object every frame (`docs/re/ui.md` 5.6). When the mouse leaves the map for the right panel or the bar, does the cursor keep its last map tile? Or is the cursor cleared (`tViewedInfo` slot `+0x1c` then returns 0, and the island/city bytes keep their last value anyway)? Or does it move to some other tile?
- **What we know:** D: `AnnoFrame.dll` `0x100052a0` updates the island/city bytes only when `tViewedInfo` `+0x1c` (`0x100041f0`) returns 1, from the cursor's slot `+0x68`/`+0x6c`. The cursor's own position update (for example `tCursorInfo`, vtable `0x10088b30`, x at sub-object `−0x94` via `0x10050100`) was not read. P: the HE gap 01:43.5-02:03.25 (cursor mostly on the panel, counters hidden, fertility shown) fits "keeps the last map tile".
- **How to resolve:** the HE recipe in `ui.md` 5.6, steps 1-2; or read where the cursors write their tile word (`0x10050000..0x10051d70`) and the View.dll mouse handler that feeds them.
- **2026-11-17, UI-STATUS-1 B (rebuild default):** the status bar keeps the last map tile while the pointer is on chrome or outside the window (`Viewer::update_status_bar`), as the HE frames suggest.

## OQ-701: Which events set an island's discovery word +0xa6 besides founding? (UI-STATUS-1, 2026-11-17; ANSWERED 2026-11-17 (stage C, corrected))
- **Question:** the status bar's fertility row shows only when bit (local player) is set in island property `0xe`, word `+0xa6` (`AnnoFrame.dll` `0x10009797`-`0x100097c2`). Which events write it?
- **What we know:** D: founding registration ORs the founder's bit (`0x100862c5`-`0x100862dd`). The island reveal `0x10080c10` (island slot `+0x130`) stores the word directly (`ship-founding.md`). The `DISCOVER` record loads it. The world's slot `+0xcc` (`0x1009d9b0`) walks the islands of a chunk region and calls island slot `+0x130`. Its callers were not separated from other `+0xcc` calls: about 30 sites in AnnoWelt, AnnoGame and AnnoFrame, receivers not identified. The rebuild (`Island::players_present`) writes the word only at founding and on load. If ships reveal islands in the original, the rebuild would hide the fertility row over islands the player has only sailed past. P: HE shows the row over islands before the first founding (00:52.75-01:41.5). That fits either a ship reveal or non-zero `DISCOVER` words in the scenario.
- **How to resolve:** identify the world-receiver callers of slot `+0xcc` (ship movement candidates); dump the `DISCOVER` words of the start scenario used in `HE_UI_1.mp4` and of the GOG shots' scenario; HE recipe step 3 in `ui.md` 5.6.

- **2026-11-17, UI-STATUS-1 C (PARTLY ANSWERED, `docs/re/ui.md` 5.6 stage C):** the writers of `+0xa6` are the constructor, the `DISCOVER` loader (`0x100899b6`), founding registration (`0x100862c5`), a city's owner change (`0x1002e283`-`0x1002e2a1`) and the reveal with flag 4 (`0x10080c1d`-`0x10080c58`), reached only through world slot `+0xcc` (`0x1009d9b0`). Founding passes flags 1 (no write). The flag-4 caller is not found (OQ-704); the manual and the HE frames say a ship's approach shows the row.
- **2026-11-17, stage C corrected (UI lane check, `docs/re/ui.md` 5.6 stage C, `annowelt.md`):** writers are the constructor, `DISCOVER` load, founding, two owner-change paths (`0x1002e283`, `0x100a869d`), a **moving ship** (radius 14, flags 5, `0x10042273`) and the **scout** (radius 8, flags 7, `0x100365dc`). Land units and founding pass no flag 4. Only OR-ed during play; AnnoScene clears one bit at map set-up (`0x1000898f`). Still open: the start-of-game state (OQ-704).

## OQ-702: The fertility bar's 50 and 100, and where the rebuild gets island property 11 (UI-STATUS-1, 2026-11-17; ANSWERED 2026-11-17 (stage C, corrected))
- **Question:** what does the half bar mean in play? And where should stage B take island property 11 (`+0xac`) from for islands that come from scenario, map or save files?
- **What we know:** D: the status bar shows the crops possible in the island's climate (mask `0x10009904`, the same values as `SimConfig::raw_climate_mask`). The bar is 100 when the island's property 11 has the crop's bit, else 50 (`0x100098cb`-`0x100098da`). Property 11 is set at map placement to `0xF009 | raw marks` (`annoscene.md` §5 step 10). The sim has no field for it (`scenario_formats.hpp` `LinkRawMaterials`: "the sim has no field for it yet"). Islands loaded from files (for example the `ANBAU` save record, or island templates) were not traced. "Half bar = the crop grows here at a reduced rate, or not at all" is a guess: the production rule for non-fertile crops was not read here.
- **How to resolve:** a sim field for property 11 (a separate sim packet; stage B must not invent it, so with no source it draws no bars and raises a QUESTION); read the farm's fertility test; a GOG or HE capture of an island with a half bar.
- **2026-11-17, UI-STATUS-1 B:** the rebuild draws the icons without bars: a named placeholder (`data/ui/hud.txt` comment above `rosh_0`, `data/ui/masks.txt` `balken_0..3` with reason `fertility-bar-not-drawn`).

- **2026-11-17, UI-STATUS-1 C (answered in part):** two levels, 100 = the crop bit is in property 11, 50 = not; no 0 % in the bar (a crop the climate forbids has no icon). Property 11 comes from the `ANBAU` record (loader `0x10089871`; every shipped template lists every crop) and, in a new game, from the link placement (`0xF009 | raw marks`). The crop-growth test (island slot `+0x140` = `0x100817c0`) halves the tile's fertility value for a crop missing from property 11 (`0x1008197f`-`0x10081997`); the effect on a farm is OQ-706. The sim still has no field: stage D.
- **2026-11-17, stage C corrected:** 100 / 50 = the island's property-11 crop bit set / not; no 0 %. The source is `ANBAU` (base `0xF009` OR the listed crops; 6 templates lack herbs) or, on INSELLNK links only, `0xF009 | random raw marks`. The segments come from the raw-climate table, not the crops' own climate masks (OQ-707). The farm effect is OQ-706. Still open: the sim field (stage D1).

## OQ-703: Owner decision: what the status bar shows over islands and cities that are not his (UI-STATUS-1, 2026-11-17; RESOLVED by the owner 2026-11-17)
- **Question:** the original's code (`docs/re/ui.md` 5.6) differs from the owner's 2026-11-17 statement in three places. Which default does the rebuild take?
  1. Goods and citizens over his island: the code shows them only inside his city's territory, and gold and fertility elsewhere on the island; the owner said "island".
  2. Fertility icons over another island, with or without a city: the code shows them on every island the player has discovered; the owner said "only gold".
  3. Residents over another player's city that knows him (city property 0): the code shows the residents figure; the owner said "only gold".
- **What we know:** the code read is D; HE frames agree with points 1 and 2 (`ui.md` 5.6 HE table). Point 3 has no capture (HE recipe step 4).
- **How to resolve:** owner choice per point; any departure from the code becomes a `rules` option with the original as the faithful behaviour (owner rule: bugs vs feeling changes).
- **Answer (owner, 2026-11-17, asked in the UI lane's session with the code read and the HE frames in front of him):** "Like original" on all three points. (1) Goods and citizens only while the cursor tile is inside the local player's city's territory; gold and the fertility row elsewhere on the island. (2) The fertility row over every island the local player has discovered, with or without a city; an undiscovered island shows gold only. (3) Over another player's city whose player knows him, its residents figure; never its goods. No `rules` option: the rebuild's default is the original's rule, and it replaces the 2026-11-14 "Always show my city" default (OQ-622). UI-STATUS-1 stage B builds it.

## OQ-704: Which game action reveals an island to a player (the reveal with flag 4)? (UI-STATUS-1 C, 2026-11-17; ANSWERED 2026-11-17, partly open)
- **Question:** who calls world slot `+0xcc` (AnnoWelt `0x1009d9b0`: x, y, radius, flags, player) with flag bit 4, the only path that ORs a player into an island's discovery word `+0xa6` (island slot `+0x130`, `0x10080c1d`-`0x10080c58`) besides founding, ownership change and loading? Ship movement (which ships, what radius, how often), the scout, the start?
- **What we know:** D: founding calls the island reveal directly with flags 1. A sweep of every module for `call [reg+0xcc]` with five pushed arguments finds only the event handler `0x1007f960`'s two calls (`0x1008041f`, `0x100804ca`), with flags 0 and a radius of an object's slot `+0xf0` value × 60/100 or × 30/100. The flag argument may come from a register or a struct not caught by the sweep. P: the manual (p. 11) says the bar shows the climate and the crops as the ship nears an island; HE shows the row over islands before any founding.
- **How to resolve:** read the ship's tick and the scout's actions for a world `+0xcc` call (a register-held flag); the HE recipe in `docs/re/ui.md` 5.6 stage C steps 1, 2 and 5.

- **Answer (2026-11-17, UI lane check, verified):** ships: ship slot `+0x17c` = `0x10042210`, while `(state & 7) == 1`, world `+0xcc` at `0x10042273` with radius 14 and flags 5, every movement step. Scout: `0x10036570`, island `+0x130` at `0x100365dc`, radius 8, flags 7, its own island. Land units: flags 1 only. The earlier "two calls with flags 0" were island SetHitPoints calls, not world calls. **Still open:** the exact reach edge (chunk-map builder world `+0x130` = `0x100a59f0` not read; about 14-21 tiles); which islands are discovered at tick 0 of a new game (HE recipe step 1); what the scout's deposit pass (flag 2) shows.

## OQ-705: What a click on an undiscovered island shows (UI-STATUS-1 C, 2026-11-17; ANSWERED 2026-11-17, partly open)
- **Question:** does a left click on an island the player has not discovered show anything in the status bar or the right panel?
- **What we know:** the status bar is hover-driven and its fertility row tests the discovery word (`0x10009797`); the click's panel path was not read. The owner remembers "nothing".
- **How to resolve:** HE recipe step 3 (`docs/re/ui.md` 5.6 stage C); read the island click handler.

- **Answer (2026-11-17):** nothing island-specific. No click path tests the discovery bit; island id `0x1300` has no "?" page (`0x10039ae0`); bare land selects nothing (`0x1001ae10`, `0x1001977e`, `0x100197eb`): the "?" tab shows its empty page `0x1a`, any other tab stays (View `0x1003388a`-`0x10033899`); the status bar shows gold only. **Still open:** what a click on a foreign building on an undiscovered island shows.

## OQ-706: What the crop-growth test's answer does to a farm (UI-STATUS-1 C, 2026-11-17; ANSWERED 2026-11-17, partly open)
- **Question:** island slot `+0x140` (`0x100817c0`) answers "1" on a fraction of tiles that falls with the tile's fertility (all 32 of 32 dither cells at 0 %, 16 at 50 %, none at 100 %), and a crop missing from island property 11 has its fertility halved. Does "1" mean the plant does not grow (or withers) on that sweep, and how does that translate into a farm's output?
- **What we know:** D: the arithmetic and the table `0x100c9c28` (`docs/re/production.md` 4.3). On "1" the field sweep (`0x1008b359`) adds 2 to a counter word and posts redraw 0xce; the counter's meaning and the two scaling flag cases (× 2/3, × 55/128) were not read. P/L: the owner's 1602 memory, 50 % = clearly less efficient.
- **How to resolve:** read the sweep around `0x1008b2f0`-`0x1008b3a0` and the counter's reader; HE recipe step 4.
- **Answer (2026-11-17):** "1" = the tile's crop is or becomes the dry variant (712 → 714, 713 → 715; never harvested). Callers: placement, AI, auto-plant, the drought tick `0x1008aeb0` (the "+2" is the object id), a well change, EVENTINSEL. Healthy crops grow at normal speed (the growth visit `0x1008b5f0` never calls the test). Modifiers: well × 133/100, well + drought × 2/3 × 133/100, drought × 55/128; table index `[L][(y − y0) & 3][(x − x0) & 7]`. **Still open:** the farm-output loss (harvest cycle, production.md 4.5); a farm built after a well (well bitmap); the other crop objects 749/753/757.

## OQ-707: The status bar shows wine on desert islands that cannot grow it (UI-STATUS-1 C, 2026-11-17; OPEN)
- **Question:** on a WUESTE island the fertility row shows spices and wine (AnnoFrame climate table `0x10009904`, WUESTE `0xf04d` includes bit 6), but wine's own climate mask (HEAD[0x13] of 716/717 and plantation 822 = 0x2c: NORD, PRAERIE, STEPPE) excludes WUESTE, so the crop test gives v = 0 and every wine field is dry. Is that what the original shows and does, and can a wine plantation be built there at all?
- **What we know:** D: both tables (`docs/re/ui.md` 5.6 stage C); every other shown crop/climate pair agrees. The placement check against HEAD[0x13] was not read. Other crop objects 749 (KRÄUTER 0x7e), 753 (TABAKBAUM 0x7c), 757 (GEWUERZBAUM 0x7f) carry other masks and no plantation plants them (purpose not read).
- **How to resolve:** HE recipe step 5 (`docs/re/ui.md` 5.6 stage C); read the plantation placement test for HEAD[0x13].

## OQ-708: How the original loads a malformed ANBAU record (ISLAND-CROPS-1 1a, 2026-11-17; MOSTLY ANSWERED 1b)
- **Update 2026-11-17 (ISLAND-CROPS-1 1b, AnnoWelt read):** the loader `0x10089871`-`0x10089965` stops at the payload's end (`0x100898d2`) or after 13 names (`0x10089954`, unknown and empty names counted); an unknown name is skipped silently (`0x10089931` -> `0x10089943`); a second record re-stores the base at `0x1008988f`/`0x10089897` and ORs its own names, so the last record wins (D). An empty name matches no ware and is skipped (L: no ware name is empty); a payload without a final `0x00` makes the inline compare (`0x100898fe`-`0x10089920`) and `repne scasb` (`0x1008994a`) read past the payload into the stack buffer at `esp+0xdc` (L, undefined). The rebuild keeps refusing all three as an ADAPTATION (`docs/sim/state.md` §3.2), since the corpus shows none. Open: only the exact bytes an unterminated payload would read.
- **Question:** what does the AnnoWelt `ANBAU` loader (`0x10089871`-`0x1008995f`) do with a payload whose last byte is not `0x00`, with an empty name (two `0x00` in a row, or a leading `0x00`), with more than 13 names, and with a second `ANBAU` record on the same island?
- **What we know:** the corpus shows none of these: all 1,133 islands have exactly one record, every payload ends with `0x00`, no empty name, at most 13 names (P, `insel_corpus` "ANBAU corpus"). The loader looks names up among wares `0x38..0x44` and stops after 13 (D, task/UI-STATUS-1 `0ee20000`, `docs/re/ui.md` 5.6 stage C); how it splits the payload was not read instruction by instruction.
- **Rebuild default (`anno::formats::insel::CropList`, `Island::crops`):** refuse the first three with "name not terminated", "empty name", "twice"; an empty payload is an empty list; no limit on the name count in `formats` (the 13-name cap of the loader, if it matters, is the sim's, from config).
- **How to resolve:** read the loader's split loop at `0x10089871`-`0x1008995f` (GOG AnnoWelt.dll) and, if it accepts these cases, load them like the original instead of refusing.

## OQ-709: What the readers of island property 11 make of bits 13-31 (ISLAND-CROPS-1 1b, 2026-11-17; OPEN)
- **Question:** island property 11 (`+0xac`) is a dword; bit b is goods `0x38 + b`. The ANBAU loader names only bits 0-12 (GETREIDE..KARTOFFEL, wares `0x38..0x44`), but the base `0xF009` sets bits 13-15 (goods `0x45..0x47`: GRAS, BAUM, FISCH by the goods table), the island constructor stores `0xFFFFFFFF` (bits 16-31 too, goods `0x48..0x57`, several of them UNUSED), and an INSELLNK raw mark k sets bit k for k up to 19 (`0x100085c3`, `cmp ecx, 0x14`; the polar raw climate mask `0x18000` has bits 15 and 16, i.e. FISCH and EISFISCH). Which of these bits does any reader test, and as what?
- **What we know:** readers are the status bar (AnnoFrame `0x100097ef`, `0x100098cb`-`0x100098da`: one bar per crop), the crop test (AnnoWelt `0x10081986`-`0x10081997`, the crop object's class `0x38..0x44`) and ten places in CompLogic/CompLogicClassic (purpose not read). Whether the raw-material kinds are the same goods as the bits (kind k = goods `0x38 + k`) is L from the shift.
- **Rebuild default (ISLAND-CROPS-1 1b):** `Island::crops` keeps every set bit as goods id `crops.mask_first_goods + b` (the faithful value); `CropTables::base_goods` lists `0x45..0x47` as goods ids from config. Readers decide: the status bar (D2) draws no bar for a goods it cannot name.
- **How to resolve:** read the CompLogic readers and the status bar's loop bounds; check whether any rule tests bits 13-19 (fish, grass, trees) on an island.

## OQ-710: Whether the History Edition's single-precision figure tick ends waits and walks at other ticks than GOG's x87 one (RE-HE-PRODUCTION-1, 2026-11-17; OPEN)
- **Area:** simulation / editions.
- **Question:** GOG's figure tick (`AnnoWelt.dll` `0x10034760`, `docs/re/transport.md` §4.3) does its time and remaining-amount arithmetic on the x87 (13 `fld`, 5 `fmul`, 4 `fcomp`). HE's (`AnnoWeltAddOn.dll` `0x10007d20`, figure class slot `+0x74`; the x64 module likewise) uses SSE single precision (`movss`, `mulss`, `subss`, `comiss`). Does a wait such as the forester's 13.0 at rate 0.01, or a walk, end in the same figure visit in both editions for every advance pattern, or can the last-bit difference move it by one visit?
- **What we know:** the production, worker and cart logic around it is identical (`docs/re/forestry.md` §8.2). The tick's only float constant read from memory, the 0.2 per tick, is the same in both. The wait's duration and rate come from the identical step B start. The GOG x87 precision control is itself open (OQ-032). The rebuild models waits as integer ticks (6 500 for 13.0; `docs/sim/forestry.md`), so it follows neither float path exactly.
- **Guess (not stated as fact):** with the advance lengths a game uses, the sums are exact or nearly so, and the visit rarely or never changes. This is not checked.
- **How to resolve:** emulate both bodies (`tools/emu_forester.py` style: GOG with unicorn's x87, HE86 with SSE) over a sweep of advance patterns and compare the visit at which `remaining` reaches 0. Or measure a forester's cut tick in both editions on the runner (HE for live behaviour, owner rule 2026-11-16). OQ-711..719 were not used.

## OQ-711: How many view directions the entrance-arrow figure has (UI-INFO-2b, 2026-11-17; RESOLVED BUILDINGS-REF-1)
- **Question:** the arrow figure (FigurenHeader 1573, `Strassenanschluss01`, 8 frames of one step each) picks its frame by `((dir16 >> shift) & mask) * frames_per_direction` (AnnoDisplay.dll tHausFigur slot +0x6c 0x100055b0); mask = directions - 1 and shift come from a property setter (0x100052c7: shift 0 for 16 or more directions, 1 for 8..15, 2 below). Where the direction count of this figure is set was not traced.
- **What we know:** the rebuild takes directions = the frame count (8): direction d gives frame 2d, the arrows point out of their side (frame 0 up-right for side 0, -x). Both stall shots are exact with it (one arrow each side for 1314, frames 0, 2, 4, 6).
- **Resolved (BUILDINGS-REF-1, BUILDINGSOBJECTS part C 5, recorded in UI-INFO-2d):** 8 directions, the `tHausFigur` constructor default (AnnoDisplay.dll `0x10005cb0`: mask `+0x19` = 7, shift `+0x1a` = 1; frames per direction `+0x18` = 1 from the base `0x10005390`). Frame for arrow direction d = 2d, what the rebuild draws.
- **How to resolve:** trace the property 0x13x writes for figure sets (the ANIM/BODY2 records) into tHausFigur.

## OQ-712: The preview's other parts - further sprite sets, the a4 list and the type height (UI-INFO-2b, 2026-11-17; RESOLVED UI-INFO-2d, offsets: OQ-750)
- **Question:** View.dll 0x1001d000 walks three part lists of the type: slot 0xa0 and 0xa4 (AnnoGame 0x1000b8c0 / 0x1000ba10: the type's up to four sprite sets at +0x244, split by the set object's slot 0x60, each at the footprint centre plus the set prefix's (x, height, y) offset at prefix bytes 4..15, height plus the type's +0x288) and 0xa8 (the arrows). The rebuild draws set 0 and the arrows only.
- **What we know:** among the GOG shots, 1301 and 1302 (a flag, set kind 9), 1023 (kind 9) and 801 (a second kind-2 set) have more sets; all four are scaled (OQ-612), so no exact check exists yet. Whether set 0 is always in the 0xa0 list and what +0x288 holds was not read.
- **Resolved (UI-INFO-2d, 2026-11-17):** the slots, the split into 0xa0 (still) and 0xa4 (animated: the display object's slot 0x60, tHausAnim 0x100046f0) and the turn of the offsets are read (docs/re/ui.md 2.5); the 'type height' is the point's own height (0x1000b9b2 adds the caller's point y, 0 in the picture), not a type field. The rebuild composes every set. Which file bytes are the offsets is OQ-750.
- **How to resolve:** read slot 0x60 of tHausGebaude/tHausAnim and the writer of type +0x288; compose the extra sets and compare the scaled shots once OQ-612's sampler is known, or capture an unscaled type with a second set.

## OQ-713: Whether the map ghost draws the same entrance arrows (UI-INFO-2b, 2026-11-17; CLOSED BUILDINGS-REF-1: no)
- **Question:** the HE video (`he_01`, 3:32-4:21, `s3_market.png`, `s4_ghost_times.png`) shows green arrows on the placement ghost that turn with it. Does the ghost use the same type slot 0xa8 list (CONPO2, figure 1573) as the preview?
- **What we know:** the preview's path is read (docs/re/ui.md 2.5); the ghost's draw path was not read in UI-INFO-2b, so the rebuild draws no arrows on the ghost.
- **Closed (BUILDINGS-REF-1, BUILDINGSOBJECTS part C 2, recorded in UI-INFO-2d):** the map ghost draws **no** arrows, in GOG and HE. The only producer of arrow parts (AnnoGame `0x1000bb60`, type slot `0xa8`) is consumed only by View `0x1001d000`, the info-picture composer (D, a sweep of all modules); a GOG market ghost and HE tanner and market ghosts show no green arrows (P). Every building picture made by `0x1001d760` carries them (part C 4). The rebuild draws none on the ghost.
- **How to resolve:** find the callers of type slot 0xa8 in AnnoWelt/AnnoFrame (the cursor's draw) and compare with 0x1001d000.

## OQ-714: The category column's hit width over grid column 0 (UI-INFO-2b, 2026-11-17; OPEN)
- **Question:** the eight `VIEWBAUTAB` gadgets (class 0xb0d, 42 x 46 at x 779, View.dll 0x1002bb4f: `push 0x2e; push 0x2a`) are drawn clipped to the 29 px column (779..807), but the rebuild hits them over the whole 42 px (779..820), so a click on grid column 0's first 13 px (808..820) switches the category instead of arming the cell (UI-INFO-2 QUESTION 2). Does the original's gadget hit test use the clipped rectangle?
- **What we know:** only the gadget size and the drawn clip; the gadget class's hit test and the parent's clip were not read in UI-INFO-2b (time went to the entrance arrows). The rebuild is unchanged.
- **How to resolve:** read class 0xb0d's hit-test slot and how the parent window clips child gadgets; or capture the original after a left click at (815, y) on grid column 0 of the public tab (a Wine-runner recipe is in the UI-INFO-2b report).

## OQ-715: What the rebuild draws for the fertility indicator before the sim can answer its two tile tests (UI-PRODBAR-1, 2026-11-17; OPEN, orchestrator/owner)
- **Question:** the bar over a farm's ghost (`docs/re/ui.md` 4.1) counts tiles with two sim rules the rebuild does not have yet: the crop test (`0x100817c0`, which needs the fertility nibble grid from `Wachstum.dat`, island property 11 and the well bits) and the placement predicate for single-quad tile objects (flag word `0x29`, `Unsupported` in `placement.cpp`). Should stage B draw nothing until those exist, or draw a named stand-in?
- **What we know:** D: the whole rule (`ui.md` 4.1). The sprite (figure 1557) and the area are app-side reads. A stand-in made of the raw `FRUCHTBAR` column plus a height ≥ 32 test would show a bar that is not the original's value. The evidence contract asks for an explicit adaptation, never a silent one.
- **Dependencies:** island property 11 comes from ISLAND-CROPS-1 1b (in flight), not a new packet. The full draw gates stage B must reproduce: `B+0x2e4` (preview valid), `[B+0x48] < [B+0x50]`, the registry lookup non-null, and the projection non-zero (`ui.md` 4.1).
- **Moved:** when the original rebuilds the fertility nibble grid (`0x10084370`) is now OQ-726.
- **How to resolve:** orchestrator: schedule the sim queries (REPORTS entry, UI-PRODBAR-1 stage A: the split); owner: decide whether a marked stand-in may show in the meantime. Default proposal: stage B draws no bar and records the named placeholder `fertility-indicator-needs-sim` until the sim queries land.

## OQ-716: The exact HE values at known tiles (UI-PRODBAR-1, 2026-11-17; OPEN)
- **Question:** the rule explains 10/10 inland and 6/10 near the coast in `he_01.mp4` only qualitatively: the map of that game is not known. Which exact values does the HE show at tiles of a map the rebuild loads?
- **What we know:** D: value = trunc(10 · good / N) over the radius disc. P: `Wachstum.dat` Proz for meadow (99-100) and beach (0-47) textures.
- **How to resolve:** the HE recipe below. Stage B's test computes the same spots from the scenario file and must agree segment by segment.
- **HE recipe (owner, about 10 minutes, video only):** (1) Start a shipped scenario or endless map whose `.sze` the rebuild reads (for example the one used for the fixed map), on the same island as the founding tests; game speed slow. (2) Found the Kontor as usual, open Farms, arm the **forester** (801). (3) Without clicking, hold the ghost still for 2 s at each of: an inland meadow tile in the middle of the island; a tile 2 tiles from the beach; a tile touching the beach; a spot half in a forest. Say each spot's position aloud (or hover the minimap). (4) Repeat steps 2-3 with the **grain farm** (811, r = 3) and the **sheep farm** (807, object 1). (5) If an island shows a crop at 50 % in the status bar, arm that crop's plantation there and hold it on an inland meadow. Expected about 4-6/10: up to 6/10 for grain or herbs (r = 3), 4-5/10 for r 4 plantations. As a control, hold a halved r = 4 plantation on the same spot. Record at the HE's native window size, zoom step unchanged. Send the video and the map name.

## OQ-717: Do the farms harvest in the same disc that the indicator counts? (UI-PRODBAR-1, 2026-11-17; OPEN)
- **Question:** the indicator counts a midpoint-circle disc of radius HEAD[0x11] around the footprint (`ui.md` 4.1). The forester's worker searches an 11 × 11 square (`forestry.md` §1.1). Which area do the grain farm, the plantations and the sheep and cattle farms harvest and plant in?
- **What we know:** D: the indicator's disc (`0x10047a5b`-`0x10047d1a`, emulated in `cache/prodbar/disc.py`); r = 5 drops the square's 24 corner tiles. The other farms' field search was not read.
- **How to resolve:** read the farm worker's target search (farm family `0x1006ea90` dispatch, the worker job's search routine) for the area shape. If one routine draws this disc, the sim can share it with the indicator.

## OQ-718: The bar's exact screen offset and the drawer's arguments (UI-PRODBAR-1, 2026-11-17; OPEN)
- **Question:** figure 1557's slot `+0x7c`(&point, 0, 0, &record) and the drawer's slot `+0xbc`(record, 0, frame, `0xc0`, …) were not read. What do `0xc0` and the record carry (alpha, layer, screen offset), and where exactly does the 54 × 12 sprite land relative to the ghost at each zoom step?
- **What we know:** D: the world point (footprint centre at height byte 8 × 0.04 + HEAD f32 [0x14]) and that the value is the drawer's third argument; that the drawer uses it as the frame index is unread. The bar is drawn only if the projection returns non-zero (`0x10047de0`). P: the sprite anchor (27, 12), the same size in all three zoom groups; HE shows the bar over the roof.
- **How to resolve:** read the two slots (AnnoGame figure type vtable, AnnoDisplay drawer). Or measure stage B's first draw against `c4_bar_a.png` / `c4_bar_b.png` (scaled HE crops) and a GOG capture at 1024 × 768.

## OQ-719: The pasture object 1 for the sheep farm, the cattle farm and the small farm (UI-PRODBAR-1, 2026-11-17; OPEN)
- **Question:** 807 sheep, 820 cattle and 809 small farm name object 1 (`ROHSTWACHS`, climate mask `0xfe`) as their crop object. The small farm's input is `KARTOFFEL`, but its indicator tests object 1 / `GRAS`, not a potato field. Is that what the original shows? And on a POLAR island (climate 0, not in `0xfe`), is the bar always 0?
- **What we know:** D: registry slot `+0x7c` returns object 1 unchanged (its next id 2 yields `GRAS`, not `BAUM`); the crop test sets v = 0 when the object's climate mask lacks the climate. P: `Anlagen.dat` HEAD[0x28] = 1 for 807, 809 and 820. The small farm's own field object and its planting were not read (`production.md` 4.5).
- **Partly answered (fix round 1, D):** on a POLAR island (climate 0) object 1's mask `0xfe` gives v = 0, L = 0, and table row 0 has no healthy cell (`cache/wf/tbl.py`), so the sheep, cattle and small-farm bars read 0/10 there. The forester on a polar island is halved when the island was loaded from `ANBAU` (property 11 starts at 0 for climate 0 and cannot list `BAUM`), and not halved when it was link-placed (`0xF009 | marks`). Only the HE confirmation is open.
- **How to resolve:** HE: arm the small farm on a meadow (expected the same bar as the sheep farm). Read the small farm's planting routine for the object it places.

## OQ-720: What the "no road" tests `0x10071f40` and `0x10072390` check (UI-HARVEST-ICON-1, 2026-11-17; NARROWED by stage C, OPEN)
- **Question:** when a "raw material missing" report falls due for a building whose input is not a crop or an animal, `AnnoWelt` `0x10072ed0` calls `0x10071f40(input, 0)`; for "storage full" it calls `0x10072390(input, 0)`. A zero result turns the status into code 3 and shows figure 1571 `KeineStrasse` instead (`docs/re/ui.md` §11.2). What exactly do the two functions test?
- **What we know (D):** `0x10071f40` returns 1 when the building has no such input (`0x10071f61`-`0x10071f76`). Otherwise it builds the building's work rectangle from its footprint, rotation (`+0x0c & 3`, jump table `0x100722bc`) and the type's radius (slot `+0x78`), and runs the city's enumerator (city slot `+0x60` → slot `+4`, kind `0xa`, callback `0x10071ee0`) with the goods; when nothing is found it returns `-1` (non-zero: the status stays code 1, `0x100720cf`-`0x100720de`). The rest (`0x100720e1`-`0x10072382`) and all of `0x10072390` are unread. The figure name and the help page (`help/IH_Betrieb_Strasse_Fehlt.htm`: a workshop "has no connection to a road, or an incorrect one") make "a supplier or a store exists but cannot be reached by road" **likely**.
- **Rebuild default:** none in stage B: code 3 is not modelled (`docs/sim/production.md` "Not modelled"), so the rebuild shows icon 1 or 2 where the original might show the road icon.
- **Stage C (2026-11-17, D):** both functions are read (`docs/re/ui.md` §11.6). Code 1: candidates in the type's radius are the PRODTYPE 33-64 block and buildings whose input 0 or 1 is the missing input (callback `0x100722d0`); none → the code stays 1; else one land walk search with the building's carrier figure from its entrances to every candidate's entrance goals; no path → code 3. Code 2: candidates within 24 tiles are the 33-64 block and the consumers of the output, nearest first; a search from each candidate's entrances (its own carrier) to this building's goals; none reaches it → code 3. The enumerator (`0x1002dfc0` → `0x10023ea0`, kind `0xa` = the production and market lists) returns the calling building too, and in the code-1 test it matches its own input. Remaining: (a) whether the searcher reports a path when a start is also a goal (if so, a due code 1 never becomes code 3); (b) which PRODTYPEs 36-64 exist as buildings.
- **How to resolve:** the searcher's handling of a start on a goal (`docs/sim/state.md` §5.9, engine `world+0x6aa8`, or the ported `sim::search`); P: the PRODTYPEs of `Anlagen.dat` in 33-64; then an HE check: a weaver with sheep farms but no road between them.

## OQ-721: The height of a status icon: type float `+0x8` and building byte `+0x0f` (UI-HARVEST-ICON-1, 2026-11-17; OPEN)
- **Question:** `0x10073010` places the icon at height `type.slot+0x58()` + building `+0x0f` · 0.04. Slot `+0x58` is `AnnoGame` `0x10007d50` (`fld [ecx+8]`), a float at type `+0x8`. Who writes type `+0x8` (the `Anlagen.dat` loader `0x10001d10` or a `HEAD` field), and what does building byte `+0x0f` hold?
- **What we know:** 0.04 is the factor that turns an island item's height byte into world height (`docs/re/annowelt.md`, "Drawing"), so `+0x0f` is **likely** the building's ground height byte, and type `+0x8` **likely** the height of the building's picture above it.
- **Rebuild default (stage B):** anchor the icon at the footprint centre on the ground and lift it by the building's sprite height (its frame's anchor-to-top distance at that zoom); mark the lift as an adaptation until this closes.
- **How to resolve:** find the writer of type `+0x8` (stores to `[reg+8]` in `AnnoGame` `0x10001d10`-`0x1000a860` near the type constructor) and the writers of building `+0x0f`; check with an HE crop of a small and a tall building with an icon at the same zoom.

## OQ-722: How fast the status icon turns, and whether its turn restarts every production step (UI-HARVEST-ICON-1, 2026-11-17; OPEN)
- **Question:** the icon figures' `ANIM` field is (0, 16, 80): 16 frames, 80 read as ms. The object draw picks frame `tick / (ANIM_ms / 2) + phase` (`docs/re/annowelt.md`), and while a status is due the icon object is removed and re-created at every production step (`0x10073059`-`0x100730a3`, every ≥ 500 t). Is one turn 16 × 40 ticks long, in which unit, and does a new object start at frame 0 (a visible jump about once a second) or at the global phase (no jump)?
- **What we know:** the tick unit of the object draw is open (`annowelt.md` "Tick unit"). HE `c5_icon.png` shows two different phases 4 s apart (8:52 and 8:56), too few to measure.
- **Rebuild default (stage B):** frame = (game ms / 40) mod 16 from the global clock, no restart: the original's confirmed divisor `ANIM_ms / 2` with the tick read as a game millisecond (0.64 s per turn). The tick unit and the no-restart choice are adaptations until this closes.
- **How to resolve:** the HE recipe in REPORTS (UI-HARVEST-ICON-1 stage A): record an icon at 60 fps for 10 s and count frames per turn and look for jumps.

## OQ-723: Who sees a building's status icon (UI-HARVEST-ICON-1, 2026-11-17; RESOLVED by the owner 2026-11-17)
- **Question:** the icon is an island object, created whenever the building's owner has Volk 1 (human and computer seats, OQ-033). Does the original draw it for every viewer, so a player sees the icons on a computer opponent's or another human's buildings, or does the draw path filter by the local player?
- **What we know:** `0x10073010` checks only the building's owner; no viewer test was found in it. The draw path of these island objects was not read for an owner filter.
- **Rebuild default (stage B):** show icons on the local player's buildings only (the case the owner saw), and record the choice as provisional.
- **Resolution (owner, 2026-11-17, relayed by the orchestrator):** asked "Show only your own buildings' status icons (original), or add an option to see all?", the owner answered "Own only". Stage B keeps the owner gate (local player's buildings, owner Volk 1) with no `rules` option. Whether the original filters by viewer in its draw path stays unread; the owner's answer settles the rebuild's behaviour.
- **How to resolve:** HE: a game with a computer opponent; look at its farms early (lack of raw material is common) at the closest zoom. Or read the object pass in `AnnoWelt` `0x1009f870` and the figure draw for an owner or visibility test.

## OQ-724: Whether status icons survive a save and load (UI-HARVEST-ICON-1, 2026-11-17; OPEN)
- **Question:** after loading a game, does the original re-create the icon objects from building byte `+0x0d`, save them as island objects, or show nothing until the next raise (at most one production step later for a due status, at once for a switch-on)?
- **What we know:** the bits are part of the building (`+0x0d`); the sim saves `StatusTracker`. Whether a building's `Load` calls `0x10073010` was not checked (the three direct callers of `0x10073010` are the switch helper, the status helper and the clear; none is a loader).
- **Rebuild default (stage B):** derive the icons from the saved state each frame, so they show at once after a load (the icon is display only; no sim state depends on the object).
- **How to resolve:** HE: save with a Zzz icon on a building and load; and read whether the island object loader keeps objects with `BEWOHNTYPE` `PRODSYMBOL`.

## OQ-726: When the original rebuilds the fertility nibble grid (UI-PRODBAR-1, 2026-11-17; OPEN)
- **Question:** the island's fertility nibble grid (`+0x18`, 0..10) is rebuilt by `0x10084370` (`production.md` 4.3). When does that run? Only at load, or also when a raw object changes (planting, felling, a well)?
- **What we know:** D: `0x10084370` has no direct caller. It is reached only through vtables: island vtable `0x100cac2c` slot `+0x1a4`, data refs at `0x100cadd0`, `0x100ca340` and `0x100ca6d4`. The fertility indicator (`ui.md` 4.1) and the crop test read the grid. The sim split's S2b ("rebuilt on load and when a raw object changes") rests on an assumption, not on D. Moved here from OQ-715.
- **How to resolve:** find the virtual call sites of island slot `+0x1a4` (`call [reg + 0x1a4]` with an island `this`) in AnnoWelt, AnnoScene and AnnoFrame, and read what triggers each one.

## OQ-727: Whether the Radeon iGPU's 384 MiB integrated atlas budget (OQ-096b, DECIDED) needs a smaller default, given a real single-resource allocation ceiling well under that figure (RENDER-DIRECT-1d, 2026-11-17; OPEN)
- **Question:** OQ-096b decided the non-discrete atlas budget default at 384 MiB (`atlas_budget_bytes_before_sprite`, `gpu.hpp`) on the facts known at the time (CPU-side packed-page byte counts only). RENDER-DIRECT-1c review F1/F2 then found that a real, in-budget allocation (`endless02.sze`'s resident pair, 356,515,840 bytes, under the 402,653,184-byte budget with the sprite atlas's own footprint subtracted) was refused by the real Radeon device anyway. RENDER-DIRECT-1d measured why, on this PC's Radeon: (1) it is a **single-resource allocation ceiling**, not the heap's total capacity - splitting `endless02.sze`'s pair into two separate per-group textures let one of them (the smaller, 83,886,080 bytes) allocate while the other (293,601,280 bytes) still refused on its own; (2) bisecting the layer count of a single 2048×2048 texture array found the real ceiling at **12 layers (251,658,240 bytes, 240.0 MiB) allocating, 13 layers (272,629,760 bytes, 260.0 MiB) refused** - well under even DXGI's own `DedicatedVideoMemory` figure for this adapter (3); (3) DXGI's own `DXGI_ADAPTER_DESC` for this Radeon reports `DedicatedVideoMemory` 488,390,656 bytes (465.8 MiB), `DedicatedSystemMemory` 0, `SharedSystemMemory` 16,704,471,040 bytes (15,930.6 MiB) - the 240 MiB single-resource ceiling found is about **52% of the reported dedicated VRAM**, not the whole of it, and far below `SharedSystemMemory`. **(4) A follow-up (orchestrator, same day):** does splitting under the per-resource ceiling actually hold the real worst case's full bytes, and where does the TOTAL heap stop? `endless02.sze`'s real 17-layer pair split 12+5 (an arbitrary layer boundary, not either group's own layer count) **both allocated, both held resident at once, both byte-exact** (356,515,840 bytes/340.0 MiB total); adding more 12-layer (240 MiB) dummy blocks on top found **29 more fit** before a further whole block refused (and a further partial block found 0 more layers fit) - **the largest total found: 7,654,604,800 bytes (≈7.3 GiB)**, far above both `DedicatedVideoMemory` and even approaching half of `SharedSystemMemory`. Does OQ-096b's 384 MiB default need lowering for non-discrete adapters (to under the real per-resource ceiling, which may itself vary by adapter/driver), or does the upload path need to split any single resident set above some size into multiple texture resources (a stage 2/3 upload-granularity design, not touched by RENDER-DIRECT-1c/1d), or both? Question 4's own finding favours keeping the 384 MiB total and splitting at the per-resource level, since the total heap was nowhere close to binding. Prepared, not decided (RENDER-DIRECT-1d's own scope: "don't change the default").
- **What we know:** the exact numbers above, all measured on this PC's AMD Radeon(TM) Graphics iGPU (Vulkan backend, wgpu-native) in the `msvc` Release build (`src/render/tests/atlas_upload_test.cpp`'s `worst_pair_scene`, `src/render/tests/adapter_memory_diag_test.cpp`'s four cases). The RTX 4090 (discrete) uploaded `endless02.sze`'s full 18-layer, 360 MiB all-three-group set with no issue - this finding is Radeon/integrated-specific, consistent with OQ-096b's own 384 MiB default already being integrated-specific. The 240 MiB per-resource ceiling and the ≈7.3 GiB total-heap figure are both specific to this PC's driver/Vulkan version at the time of measurement (2026-11-17) and may not transfer to another Radeon iGPU or driver update unchanged - RENDER-DIRECT-1d's own bisection method (`layers_allocate`/`try_hold_another`, binary search with the error scope RENDER-DIRECT-1c added) is the reusable part, not the specific numbers.
- **How to resolve:** the owner decides whether to (a) **keep the 384 MiB non-discrete default as the total budget, and split any single resident set above a configured per-resource size (around the measured ~240 MiB ceiling, with a safety margin) into multiple textures at upload time** (the option question 4's own finding has the least evidence against, since the total heap has enormous headroom above 384 MiB), (b) lower the non-discrete default itself below the real per-resource ceiling instead (question 4 suggests this is not necessary on the total-capacity evidence alone), (c) measure the per-resource ceiling at runtime per-adapter (bisect once at startup/cache) rather than hardcode a guessed number that may not hold on other hardware, or (d) some combination. None of these is implemented here; this entry exists to carry the numbers to that decision.

## OQ-728: Does the build menu arm tCursorAnlageBergwerk (kind 0xe) for MINE and STEINBRUCH (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Does the build menu arm `tCursorAnlageBergwerk` (kind `0xe`) for `MINE` and `STEINBRUCH`? If it does, a player mine can only stand on a site record whose mask holds its ore bit (`0x10046300`). That is a UI-level deposit restriction OQ-552 did not consider, because OQ-552 read the Default cursor `0x10047170`. Next: the View.dll cell callback (from `0x1002c260`) and the source of the 6-byte records (island `+0x24`, object slot `+0xc`).
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-729: Which kind arms which cell: the per-cell rule in View.dll (PRODTYPE, flag class, or a table) (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Which kind arms which cell: the per-cell rule in View.dll (PRODTYPE, flag class, or a table). Also which cursor places bridges, ramps and piers.
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-730: The writer of the draw-context byte +0x140c (the blink phase) and its period (BUILDINGS-REF-1, 2026-11-17; ANSWERED by UI-GHOST-1, 2026-11-17)
- **Question:** The writer of the draw-context byte `+0x140c` (the blink phase) and its period. Not in AnnoWelt, AnnoFrame, AnnoGame, View, AnnoScene or AnnoDisplay by direct offset; likely a struct copy or an indexed store.
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.
- **Answer (D + P):** the draw list is embedded at view frame `+0x14`, so the writer addresses `+0x1420`: AnnoFrame `0x100038c8`-`0x100038f2` (in `0x100037f0`, reached from `tFrameGameFull` slot `+0x6c`) adds the frame's milliseconds to the u16 at `+0x1422`. Above 699 it subtracts 699 and flips the phase byte. Phase 1 hides the unaffordable ghost. HE `ui_9` measures 0.700 s shown and 0.700 s hidden (56 frames each at 80 fps, 17 cycles). Details: `docs/BUILDINGSOBJECTS.md` part B §5.1 (1).

## OQ-731: The neighbour table of the road/wall autotiler 0x1007cc40 (ids 2500-2537, 2672/2673, PRODTYPE 0x181, flag 0x80 (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** The neighbour table of the road/wall autotiler `0x1007cc40` (ids 2500-2537, 2672/2673, PRODTYPE `0x181`, flag `0x800`).
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-732: The meaning of event codes 1, 2 and 4 and of flag bit 8 in the cursor input handlers (L: press, release, right (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** The meaning of event codes 1, 2 and 4 and of flag bit 8 in the cursor input handlers (L: press, release, right click, CTRL). One Wine capture would settle it.
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-733: The dry-tile swap in the field commit: what type slot +0xf8(3) returns (dry variant), and whether a tree on a  (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** The dry-tile swap in the field commit: what type slot `+0xf8(3)` returns (dry variant), and whether a tree on a dry tile is really dropped (id 0, `0x1004ab61`-`0x1004ab68`).
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-734: Whether a multi-record Default drag can overspend: each record is checked against the live stock at release, b (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Whether a multi-record Default drag can overspend: each record is checked against the live stock at release, before the earlier records are applied.
- **Where:** `docs/BUILDINGSOBJECTS.md` part B (placement rules); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-735: the Ctrl auto-align (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** the Ctrl auto-align. Which routine turns the cursor building to meet a street, and what does it test: ENTRANCE plus walk mask, or CONPO2? CONPO2 is ruled out (1.3), so it must use ENTRANCE/WALKMASK or the road layer. Resolve: find the key-state path in the cursor's input handler (`tCursorAnlageDefault` slots `0x5c` `0x10047010`, `0x60` `0x10047e40`, `0x6c` `0x10047470`); no `GetKeyState` import use in AnnoFrame/AnnoWelt, so the flag arrives with the input message.
- **Where:** `docs/BUILDINGSOBJECTS.md` part C (entrance/exit arrows); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-736: which 0x1001d760 caller is which info gadget (placed production panel, market, house, ...) and whether any of  (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** which `0x1001d760` caller is which info gadget (placed production panel, market, house, ...) and whether any of them hides the arrows by its own drawing. Resolve: RTTI of the classes owning `0x1003e475` ... `0x10074b03`, plus a GOG capture of a placed producer's panel.
- **Where:** `docs/BUILDINGSOBJECTS.md` part C (entrance/exit arrows); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-737: the ghost's own draw path (the object that renders the building at the cursor, its tint, and the blink when un (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** the ghost's own draw path (the object that renders the building at the cursor, its tint, and the blink when unaffordable in HE; GOG not checked). Part B.
- **Where:** `docs/BUILDINGSOBJECTS.md` part C (entrance/exit arrows); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-738: the owner's "mine 1 front + 2 back" (ui_9 4:31-4:50) was spoken over the whaler panel (821, 4 arrows) and just (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** the owner's "mine 1 front + 2 back" (`ui_9` 4:31-4:50) was spoken over the whaler panel (821, 4 arrows) and just before the salt mine panel (1203, 3 arrows). Resolve: confirm with the owner; the data fit 1203.
- **Where:** `docs/BUILDINGSOBJECTS.md` part C (entrance/exit arrows); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-739: the semantics of the four edge scans in 0x1000d2a0 (0x1000cf80/d000/d080/d190), for an exact statement "arrow  (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** the semantics of the four edge scans in `0x1000d2a0` (`0x1000cf80`/`d000`/`d080`/`d190`), for an exact statement "arrow = border cell of the entrance's walkable region". Only needed if the rebuild ever regenerates arrows; the game uses the stored data.
- **Where:** `docs/BUILDINGSOBJECTS.md` part C (entrance/exit arrows); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-740: city-creation.md E12 says the Kontor counter runs "only for PRODTYPE exactly 0x21"; 0x10027b32–0x10027b62 comp (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** `city-creation.md` E12 says the Kontor counter runs "only for PRODTYPE exactly 0x21"; `0x10027b32`–`0x10027b62` compares the **group** (`((p-1)&~0x1f)+1`), so every market-block building (33..64, including markets 1301…) takes a KONTID and bumps the counter. Re-check and correct the contract.
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-741: Building slot +0x108 = 0x10071d10 with argument 0 leaves flag bit 3 set and posts island +0x168: is a new prod (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Building slot `+0x108` = `0x10071d10` with argument 0 leaves flag bit 3 set and posts island `+0x168`: is a new production/military building really "blocked" until its first step, and what clears it? (read the class ticks' `+0x108` callers; one capture in the original of a fresh workshop's status).
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-742: Well hooks 0x1002cf60 / 0x1002d090 → island slot +0x138: which tile bits does +0x138 write (the crop test's we (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Well hooks `0x1002cf60` / `0x1002d090` → island slot `+0x138`: which tile bits does `+0x138` write (the crop test's well bit), and with which radius (farm radius `type+0x78(1)`)?
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-743: City slot +0xb8 = 0x100286c0 after a market-block removal: which tiles revert to neutral, which objects are re (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** City slot `+0xb8` = `0x100286c0` after a market-block removal: which tiles revert to neutral, which objects are removed by the nested RemoveAt, and are other cities' buildings affected?
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-744: Island slot +0x80 (0x1007cc40) with {id 1} records: what the tower/gate fill (flags 0x10) and the demolish bor (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Island slot `+0x80` (`0x1007cc40`) with `{id 1}` records: what the tower/gate fill (flags `0x10`) and the demolish border strip (flags `0xe`) write — wall/road variant re-fit?
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-745: RemoveAt R9 for 197/257/258: figure slot +0x9c(slot+0x90(3,0)) — what happens to units on a removed wall or pi (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** RemoveAt R9 for 197/257/258: figure slot `+0x9c(slot+0x90(3,0))` — what happens to units on a removed wall or pier?
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-746: Hooks P8c (0x1002c920, 0x1002ca80, 0x1002d2a0) and R6 handlers: what state they keep (L: research/infrastructu (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Hooks P8c (`0x1002c920`, `0x1002ca80`, `0x1002d2a0`) and R6 handlers: what state they keep (L: research/infrastructure counters for goods `0x51..0x56`).
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-747: The player "plant" action (fields/trees around a farm): which cursor and records it sends (tCursorAnlageRohsto (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** The player "plant" action (fields/trees around a farm): which cursor and records it sends (`tCursorAnlageRohstoff`?), and whether the apply path is mode 6 Build/Place (charge, footprint claim) as the code allows.
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-748: The demolish callback [tNetClient+0x124]: who installs it and is it the "enemy units near" rule (M 27) (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** The demolish callback `[tNetClient+0x124]`: who installs it and is it the "enemy units near" rule (M 27)? It aborts the whole remaining command.
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-749: Type property 0x479 played by AnnoFrame 0x10046020: confirm it is BAUSAMPLE and whether demolish has its own s (BUILDINGS-REF-1, 2026-11-17; OPEN)
- **Question:** Type property `0x479` played by `AnnoFrame 0x10046020`: confirm it is `BAUSAMPLE` and whether demolish has its own sample.
- **Where:** `docs/BUILDINGSOBJECTS.md` part D (what placing does to the world); raised by the owner-requested buildings reference.
- **How to resolve:** as the question states; code reads by address in the GOG DLLs, HE pixels for behaviour.

## OQ-727: Whether the Radeon iGPU's 384 MiB integrated atlas budget (OQ-096b, DECIDED) needs a smaller default, given a real single-resource allocation ceiling well under that figure (RENDER-DIRECT-1d, 2026-11-17; OPEN)
- **Question:** OQ-096b decided the non-discrete atlas budget default at 384 MiB (`atlas_budget_bytes_before_sprite`, `gpu.hpp`) on the facts known at the time (CPU-side packed-page byte counts only). RENDER-DIRECT-1c review F1/F2 then found that a real, in-budget allocation (`endless02.sze`'s resident pair, 356,515,840 bytes, under the 402,653,184-byte budget with the sprite atlas's own footprint subtracted) was refused by the real Radeon device anyway. RENDER-DIRECT-1d measured why, on this PC's Radeon: (1) it is a **single-resource allocation ceiling**, not the heap's total capacity - splitting `endless02.sze`'s pair into two separate per-group textures let one of them (the smaller, 83,886,080 bytes) allocate while the other (293,601,280 bytes) still refused on its own; (2) bisecting the layer count of a single 2048×2048 texture array found the real ceiling at **12 layers (251,658,240 bytes, 240.0 MiB) allocating, 13 layers (272,629,760 bytes, 260.0 MiB) refused** - well under even DXGI's own `DedicatedVideoMemory` figure for this adapter (3); (3) DXGI's own `DXGI_ADAPTER_DESC` for this Radeon reports `DedicatedVideoMemory` 488,390,656 bytes (465.8 MiB), `DedicatedSystemMemory` 0, `SharedSystemMemory` 16,704,471,040 bytes (15,930.6 MiB) - the 240 MiB single-resource ceiling found is about **52% of the reported dedicated VRAM**, not the whole of it, and far below `SharedSystemMemory`. **(4) A follow-up (orchestrator, same day):** does splitting under the per-resource ceiling actually hold the real worst case's full bytes, and where does the TOTAL heap stop? `endless02.sze`'s real 17-layer pair split 12+5 (an arbitrary layer boundary, not either group's own layer count) **both allocated, both held resident at once, both byte-exact** (356,515,840 bytes/340.0 MiB total); adding more 12-layer (240 MiB) dummy blocks on top found **29 more fit** before a further whole block refused (and a further partial block found 0 more layers fit) - **the largest total found: 7,654,604,800 bytes (≈7.3 GiB)**, far above both `DedicatedVideoMemory` and even approaching half of `SharedSystemMemory`. Does OQ-096b's 384 MiB default need lowering for non-discrete adapters (to under the real per-resource ceiling, which may itself vary by adapter/driver), or does the upload path need to split any single resident set above some size into multiple texture resources (a stage 2/3 upload-granularity design, not touched by RENDER-DIRECT-1c/1d), or both? Question 4's own finding favours keeping the 384 MiB total and splitting at the per-resource level, since the total heap was nowhere close to binding. Prepared, not decided (RENDER-DIRECT-1d's own scope: "don't change the default").
- **What we know:** the exact numbers above, all measured on this PC's AMD Radeon(TM) Graphics iGPU (Vulkan backend, wgpu-native) in the `msvc` Release build (`src/render/tests/atlas_upload_test.cpp`'s `worst_pair_scene`, `src/render/tests/adapter_memory_diag_test.cpp`'s four cases). The RTX 4090 (discrete) uploaded `endless02.sze`'s full 18-layer, 360 MiB all-three-group set with no issue - this finding is Radeon/integrated-specific, consistent with OQ-096b's own 384 MiB default already being integrated-specific. The 240 MiB per-resource ceiling and the ≈7.3 GiB total-heap figure are both specific to this PC's driver/Vulkan version at the time of measurement (2026-11-17) and may not transfer to another Radeon iGPU or driver update unchanged - RENDER-DIRECT-1d's own bisection method (`layers_allocate`/`try_hold_another`, binary search with the error scope RENDER-DIRECT-1c added) is the reusable part, not the specific numbers.
- **How to resolve:** the owner decides whether to (a) **keep the 384 MiB non-discrete default as the total budget, and split any single resident set above a configured per-resource size (around the measured ~240 MiB ceiling, with a safety margin) into multiple textures at upload time** (the option question 4's own finding has the least evidence against, since the total heap has enormous headroom above 384 MiB), (b) lower the non-discrete default itself below the real per-resource ceiling instead (question 4 suggests this is not necessary on the total-capacity evidence alone), (c) measure the per-resource ceiling at runtime per-adapter (bisect once at startup/cache) rather than hardcode a guessed number that may not hold on other hardware, or (d) some combination. None of these is implemented here; this entry exists to carry the numbers to that decision.

## OQ-750: Where a sprite set's offset in the picture comes from (UI-INFO-2d, 2026-11-17; OPEN)
- **Question:** the type's set slots hold (display object, x, height, y) (AnnoGame property 0x17, 0x1000c13b); who sends property 0x17 when Anlagen.dat is loaded, and from which bytes?
- **What we know:** the set prefix's f32 at bytes 4, 8, 12 read as (x, height, y) gives the fewest differing pixels against the GOG preview shots of 801, 1301, 1302 and 1023 among eight orders and signs (27 417 px against 28 266 for the next); the prefix's bytes 0-1 are the set index and byte 2 the display kind (docs/re/annodisplay.md 7). The rebuild uses that reading (P, measured). The loader path from the prefix to property 0x17 was not read.
- **How to resolve:** find the senders of property 0x17 (`push 0x17` before a type slot call) in AnnoGame's HAEUSER loader; or an unscaled GOG capture of a type with a second set.

## OQ-751: The consumers of the figure-type fields whose meanings are only inferred (UNITS-REF-1, 2026-11-17; OPEN)
- **Area:** figures / combat / economy.
- **Question:** which code reads each of these, and what does it do with them?
  - the type fields filled from `LOGIC`: `[0x12]`/`[0x27]` → `+0x14`/`+0x18` (reach), `[0x13]`/`[0x14]`/`[0x26]` → `+0xf6..+0xf8`, `[0x15]` → `+0x101`, `[0x16]` → `+0xf4`, `[0x18]` → `+0xe4` (flags; why bit 10 is cleared), `[0x1c]` → `+0xec`, `[0x1e]` → `+0xea`, `[0x20..0x22]` → `+0xf9..+0xfb`, `[0x24]` → `+0x1c`, `[0x29]` → `+0x103`, and the f32 `[0]`, `[8]`, `[0xc]`;
  - the `HEAD` fields: f32 `[0]`, `[0x08]`, and `[0x10]` where it holds `0xCCCCCCCC`.
- **What we know:** the loader and the getters are read (D, `docs/UNITS.md` Part B). The value patterns over all 368 types suggest maximum hit points (`[0x1e]`), attack strength (`[0x1c]`), reach and minimum reach (`[0x12]`, `[0x24]`, in eighths of a tile), gold price (`[0x16]`) and the `BAUWARE` tons (`[0x20..0x22]`). These are L, not stated as fact. Some are read already: the scout's hit-point reader `0x100498e0` and the founding range from `[0x25]`.
- **How to resolve:** callers of the type getters `+0x68`, `+0x88`, `+0x90`, `+0x94`, `+0x9c`, `+0xb0` (AnnoGame vtable `0x10021d10`) in `AnnoWelt.dll`, first in the soldier class (`0x100c561c`) and the ship class (`0x100c4da4`).

## OQ-752: The bird perch on ships: the ship state bits and the bird's action length (UNITS-REF-1, 2026-11-17; OPEN)
- **Area:** figures / view.
- **Question:** a type-513 bird lets go of its ship when the ship's slot `+0x8c(0)` has bit 1 or 2 set (`0x1004cb87`). What are those bits: moving, fighting, loading? How long does one bird action last, given that each new decision drops the perch? And why does only type 513 perch, of the eight VOGEL types?
- **What we know:** the search, the 1-in-10 draw and the follow are read (D, `docs/UNITS.md` Part D8). HE86 has the same constants and branches (S). The logic uses CRT `rand()`, so it is cosmetic.
- **How to resolve:** read the ship class's slot `+0x8c` (`0x100c4da4`) and the bird's action setter in `0x1004cf20` after `0x1004d2d2`. Or observe a bird on an idle ship in HE.

## OQ-753: The land army's command path and tick (UNITS-REF-1, 2026-11-17; OPEN)
- **Area:** figures / combat / UI / AI.
- **Question:** how does a player's (or the AI's) order become a walk, an attack, healing or theft for the `tBewohnerSoldat` family (codes 98-111 and 19)? This covers selection and group commands, formation, the soldier tick (vtable `0x100c561c` and its subclasses `0x100c59e8`, `0x100c5bd8`, `0x100c5804`), attack and damage, death, and boarding a ship.
- **What we know:** the classes and the data are in `docs/UNITS.md` Parts C and D2-D3. Every military type has `ROUTETYPE UNUSED`, so orders do not come from a data job. Scenario `SOLDAT` records place them (`docs/formats/sze.md`).
- **How to resolve:** the soldier vtable's overridden slots against `tBewohnerBoden` (`0x100c35a8`), the command handlers in `AnnoFrame.dll`, and `CompLogic.dll`'s army code. HE86 names: `tBewohnerSoldat*`, `tRouteFight`, `tJobFightBewohner`, `tJobWalkFightBewohner`.

## OQ-754: How free traders', pirates' and natives' ships and figures are created and controlled (UNITS-REF-1, 2026-11-17; OPEN)
- **Area:** figures / AI.
- **Question:** these sides are AI players (player kinds 14-16), not figure types. Which ships do they get and when (the pirate hulls 1507/1508; the trader's ship), what orders do they give, and do natives have any moving figure? Code 129 VERKAEUFER has a name but no class and no data entry.
- **What we know:** `docs/re/complogic-ai-behavior.md` part B (the pirate class `0x10063a00`, its attack walk `0x10055a30`), `docs/re/annoscene.md` (player kinds), and `docs/UNITS.md` D11.
- **How to resolve:** CompLogic's pirate and trader state machines, and the scenario player records of HE's multiplayer maps.

## OQ-756: The radius outline's exact vertex walk and the radius-0 case (UI-GHOST-1, 2026-11-17; OPEN)
- **Question:** Does `AnnoFrame 0x100443c0` (`0x10044477`-`0x10044f79`) outline exactly the cells `cx ± w[i]` of rows `cy ± i` (half-width table in `docs/BUILDINGSOBJECTS.md` part B §5.1 (3))? What does a radius-0 type (141 types with `HEAD[0x11]` = 0, mostly `DENKMAL`/`ZIERDE`) show? There is no radius > 0 test.
- **Where:** `docs/BUILDINGSOBJECTS.md` part B §5.1 (3).
- **How to resolve:** a GOG Wine capture of an armed ornamental (for example 2564 flower bed) and of a radius-4 type, compared with the table.

## OQ-757: GOG ghost with the pointer on the panel (UI-GHOST-1, 2026-11-17; OPEN)
- **Question:** In GOG, with a building armed and the pointer moved from the map onto the build panel, is the ghost (and its radius outline) hidden as in HE, or does it stay at the last map tile? Nothing in the cursor draw `0x10048450` tests the pointer; the input handler only skips the preview (`0x1004748a`).
- **Where:** `docs/BUILDINGSOBJECTS.md` part B §5.1 (4); follows OQ-700 (answered for HE).
- **How to resolve:** a Wine capture that arms a building, moves to the map, then onto the panel, and screenshots without moving back.

## OQ-758: HE colour of the refused-site footprint outline (UI-GHOST-1, 2026-11-17; OPEN)
- **Question:** GOG draws the refused footprint in `0xffff00`; HE draws the radius outline green. Which colour does HE use for the refused footprint?
- **Where:** `docs/BUILDINGSOBJECTS.md` part B §5.1 (2).
- **How to resolve:** a frame of a refused HE ghost (over water or another building) from an owner recording.

## OQ-759: Where the category column's position and stride come from (UI-BUILDCAT-1, 2026-11-17; OPEN)
- **Question:** View.dll `0x1002bb4f` creates the eight `VIEWBAUTAB` gadgets (class `0xb0d`, 42 x 46) without a position in that loop. Which code or resource places tab k at (762, 303 + 46k), and does the gadget class's hit test use the full gadget rectangle?
- **What we know:** the positions are measured, sprite-565 exact on nine GOG shots (docs/re/ui.md 2.4); the other views' sub-tab columns sit at the same place (section 5.4), so a shared tab-column parent probably stacks them. The rebuild's hit area is the drawn rectangle; every GOG shot is consistent with it, and OQ-714's overlap with grid column 0 is gone because the tabs end at x 803.
- **How to resolve:** read class `0xb0d`'s layout and hit-test slots (the parent passed at `0x1002bba3`, `[ecx]+0x7c`), or a GOG capture of a press at (805, 330).

## OQ-760: The ghost over open sea outside the city's island rectangle (UI-GHOST-1, 2026-11-17; RESOLVED by UI-GHOST-1 R1, 2026-11-17)
- **Question:** The rebuild hides the placement ghost over open sea outside the city's island rectangle, because the developer tool picks no tile there (`DevTool::pick`). The original draws the refused footprint anywhere on the map (`AnnoFrame 0x10041050` has no island test; GOG `f13_place_water`). When does the ghost's pick reach every map tile?
- **Where:** `docs/BUILDINGSOBJECTS.md` part B §5.1 ("What the rebuild draws", row "Off the island") and gap 7.
- **How to resolve:** the follow-up "pick over the whole map" (packet `docs/orchestration/tasks/ui-ghost-1.md`, "Follow-up"): a pick for the ghost over every map tile; the click still builds only on the island.
- **Answer (fix round R1):** `DevTool::ghost_hover` names the tile under the pointer anywhere on the map (`pick_point`: any island's ground, else the sea-level tile). Off the city's island the sim's verdict is OutOfIsland and the refused footprint shows; a click there is sent and refused by the sim with the same reject (`viewer_wiring_ui_ghost_world`). The adaptation is gone.

## OQ-764: The exact road reshaper `AnnoWelt 0x1007cc40` (BUILDINGS-REF-2, 2026-11-19; NARROWED ROADS-2a)
- **Update (ROADS-2a, 2026-11-27, `docs/re/annowelt.md`):** the classifier `0x1007ef60` and the table `0x100c9d90` are read: only road ids connect, a one-neighbour tile is an end cap, the table equals the scenario-derived one. Against the 50 shipped `.sze`, 94.4 % of 40,939 tiles agree; the gap by class: road ends shipped straight 1,060 (1,046 in line with the neighbour), T without a third road arm 824, straight->T 126, straight->corner 57, cross->T 51, T->corner 50, others about 90. These look like editor-placed data (L); a GOG capture of a laid road's end confirms the end cap. Still unread: `0x1007cc40`'s mode byte, flag `0x10`, the output order `0x1007ece0`, the slope variants (ROADS-5).
- **Question:** When is a one-neighbour tile an end piece (2508/2528) and when does it stay a straight piece (the corpus has both), which neighbour rewrites does the reshaper emit, and what do its mode byte and flag `0x10` do?
- **What we know:** `docs/BUILDINGSOBJECTS.md` part B 10.1 items 7-8: the structure is read (four neighbours by `0x1007e8b0`, classification `0x1007ef60`, output `0x1007ece0`); the id/rotation table is derived from 42,000 shipped tiles (P), 90-100 % per id.
- **How to resolve:** Decode `0x1007cc40`, `0x1007e8b0`, `0x1007ece0`, `0x1007ef60`, `0x1007f960`, `0x10080610`, `0x1008bae0` (packet RE-ROADS-2, 3 h) or emulate the function on the corpus.

## OQ-765: Is a reshaped slope-class road piece refused on water at commit? (BUILDINGS-REF-2; OPEN)
- **Question:** The corner, T, cross and end pieces are class `0x1186` and need `rec[8] >= 32`, so they cannot stand on water while the flat straight piece can. Does the kind-9 apply re-check the reshaped records, and what does the ghost show?
- **What we know:** Part B 10.1 items 6-7: the per-tile cursor check has no terrain test; the dry reshaper call only computes the record list.
- **How to resolve:** Read the kind-9 apply in `0x100589a0` and the ghost write with flag `0x80000000`, or one Wine capture of a road dragged into the sea with a turn in it.
- **ROADS-2b (2026-11-27):** ADAPTATION until read: the shaped piece goes through the ordinary placement rule, so it is refused at that tile, and the kind-9 prefix commit stops there; the ghost shows the same verdict (`check_build_path` runs the same records).

## OQ-766: Bridges: the 20-tile scan and which cursor places them (BUILDINGS-REF-2; OPEN)
- **Question:** Which cursor places 2516, 2517, 2536 and 2537 (the menu arms only the grand bridge 2518), and what does the scan of up to 20 tiles in `0x1007d917`-`0x1007dc52` do?
- **What we know:** Part B 10.1 item 7: bridge ids get their own pass in the reshaper; the road cursor checks 2518/2519 as 2500.
- **How to resolve:** Read the bridge pass and the view cell callback (OQ-729).

## OQ-767: Who darkens the map outside the range in road mode? (BUILDINGS-REF-2; ANSWERED IN PART UI-RANGE-1 A)
- **Update 2 (GOG capture, OQ-795):** GOG darkens too, so it is the original's behaviour, not an HE addition; the drawing layer is still unread.
- **Update 2026-11-27 (UI-RANGE-1 A, `docs/re/ui.md` 12):** HE darkens every island tile (sea tiles inside the island rectangle included) whose owner is not the selected or armed building's city, for a selected Kontor/market, an armed territory-bound building and an armed road (H). In GOG neither cursor draw does it, and no display module (`AnnoDisplay`, `View`, `AnnoFrame`) tests the owner nibble; every `AnnoWelt` owner test found is sim or bitfield code (D). Either GOG reaches the owner through an accessor not yet found, or the darkening is an HE addition: decided by OQ-795.
- **Question:** HE darkens everything outside the Kontor/market range while a road is armed (`ui_10` 10:48-11:13). Which layer does it, and does GOG do the same?
- **What we know:** No instruction in `tCursorAnlageStrasse` input `0x1004b290` or draw `0x1004b7f0` does it (part B 10.1).
- **How to resolve:** Search the chunk draw for an owner-mask test keyed on the armed cursor, or compare a GOG capture with a road armed.

## OQ-768: Does a demolished footprint get anything back? (BUILDINGS-REF-2; OPEN)
- **Question:** The clear arm of `0x10082c30` leaves bare ground; the replacement arm (high nibble of the `island +0x18` grid) is unread. Could it restore a tree or ground?
- **What we know:** Part B 10.2 and part D 3.1 (R8): HE shows trees reappearing only outside the footprint after placing, nothing about demolish.
- **How to resolve:** Read `0x100835f1`-`0x10083807` and the writer of the `+0x18` grid (road-placement U-R5, OQ-201), or watch demolish in HE.

## OQ-769: The Kontor's footprint against its sprite in the owner's session (BUILDINGS-REF-2; OPEN)
- **Question:** Which 16 tiles does the placed Kontor occupy, relative to its drawn sprite, in the session where the sheep farm was refused beside it?
- **What we know:** Part B 10.2: all refusals reproduced in a fresh session are building footprints; frame 4:52 shows the refused rectangle inside the Kontor's 4x4 footprint (L).
- **How to resolve:** Dump the city's building footprints from the owner's command log, or add the occupied-footprint outline (UI-GHOST-2).

## OQ-770: Where is the yellow highlight of a selected building drawn? (BUILDINGS-REF-2; OPEN)
- **Question:** HE draws a selected building in yellow with its panel (`ui_10` 7:14). Which code draws it in GOG, and what is its exact look (colour, width, footprint or sprite outline)?
- **What we know:** Part B 10.3: the unit rubber band is yellow `0xffff00` (`0x1004f430`); `tCursorInfo`'s draw `0x10050190` draws order markers only.
- **How to resolve:** Follow the tile-object selection's hand-off `0x10077730` and the selection kind 4 in the view/scene, or zoom the HE frames.

## OQ-771: The pick masks of the Info cursor (BUILDINGS-REF-2; OPEN)
- **Question:** What do the masks `0x4000` (move) and `0xc0000` (click) of `AnnoFrame 0x10050030` select, and what does the pick return for a click over a building versus the ground under it?
- **What we know:** Part B 10.3 item 2: hit classes by the top nibble (`0x1004f7e0`).
- **How to resolve:** Read the view's pick slots `+0x90`/`+0x94`.

## OQ-772: Tile-object selection: kind 5 and the panel hand-off (BUILDINGS-REF-2; OPEN)
- **Question:** What does selecting several tile objects (kind 5, `AnnoWelt` vtable `0x100c20f4`) do, how does `0x10077730` open the panel, and what does the unit pick `0x10050b90` do for ships?
- **What we know:** Part B 10.3 items 3-4: kinds 2, 3, 4, 5 and the validity rule (PRODTYPE group at most `0xa0`).
- **How to resolve:** Read `0x10019c20`, `0x10077730` and `0x10050b90`.

## OQ-773: Where the info panel's gadget group goes when a category tab is clicked (UI-CATNAV-1, 2026-11-19; OPEN)
- **Question:** View.dll `0x1002bf90` (the tab strip's handler, registered at `0x1002bb23`; the tab index is property `0x1b3`) removes the gadget groups in the vector at `[this+0x5e4]` from the container `[this+0x56c]`, adds the clicked tab's group, stores the index at `[this+0x5f0]` and sends the tab a message (`vfunc 0x9c`). Is the placement/info panel one of those groups, or a separate layer a later message hides?
- **What we know:** the handler touches no cursor (AnnoFrame) code and posts no cancel message, so an armed type stays armed (read, GOG). That the grid then shows instead of the info panel is HE-observed (ui_10 10:03-10:13, "switch to roads": the road grid on the right, the building still armed); the GOG panel switch itself was not read to its end.
- **Rebuild:** `after_category_click` (`construction_menu.cpp`) shows the grid and leaves the armed type alone.
- **How to resolve:** read the message sent at `0x1002c0d9` and the panel's handler for it; or a GOG capture with a house armed and a tab clicked.

## OQ-774: A click on the category tab that is already open, with a building armed (UI-CATNAV-1, 2026-11-19; OPEN)
- **Question:** With the info panel showing for a building of category X, does a click on tab X show X's grid?
- **What we know:** the handler `0x1002bf90` has no comparison with the stored index `[this+0x5f0]` (read), so the second click takes the same path as any other. HE was only observed switching to another category.
- **Rebuild:** the grid shows (the same path), the type stays armed.
- **How to resolve:** a HE or GOG capture of that click.

## OQ-775: `patch_submerged_fs` gives no sea over submerged pixels inside a placement ghost, in enhanced water (CAND12-PATCH-SUB-1; DEFERRED to RENDER-DIRECT-3)
- **Question:** Can the ghost-patch pass (`patch_submerged_fs`, gpu.wgsl) shade submerged pixels inside its rect the same way the chunk pass (`sea_submerged_fs`) does in enhanced water, within the patch pipeline's texture budget?
- **What we know:** the patch pipeline's bind-group layouts already total 14 sampled textures (patch-frame 2 + chunk 9 + patch 3, src/render/src/gpu.cpp:3167-3180), matching the "<= 14" ceiling at gpu.wgsl:930 (no further rationale for that number found in history; the ordinary chunk pipeline already uses 15, so the real device ceiling is at least that, likely WebGPU's spec default of 16, unconfirmed by an explicit `requiredLimits` override). `sea_shade(pos, true)`, the chunk pass's enhanced-water colour, statically reaches: `sea_filled` (group 0 binding 3, gpu.wgsl:827, unconditional), `fluid_tex`/`fluid_depth` (group 0 bindings 5/6, via `fluid_inside`/`fluid_sample`), the `river` uniform (group 0 binding 7, gpu.wgsl:858), and the `piece` uniform (group 2 binding 1, via `piece.transparent`/`piece.kind`/`chunk_local`) - `patch_layout` has no binding 1 today, by UI-GHOST-2's own design (`shade_object_in_water` takes explicit parameters instead, precisely to avoid this). Extending the patch frame group would cost 14 -> 17 textures (3 over the documented ceiling, likely over the real device ceiling too), plus wiring real per-draw `piece`/`river` data the patch draw path does not have.
- **Options costed, 2026-11-27:** (A) a dedicated pipeline layout for `patch_submerged_pipe` alone, dropping `patch_objects`/`patch_base` from its own group 2 (full `frame_layout` 6 + `chunk_layout` 9 + a 1-texture group 2 = 16 textures) - sits exactly at the likely spec default with zero headroom on every adapter (Radeon, GL downlevel included), plus the same `piece` wiring gap. (B) raise the device's required `maxSampledTexturesPerShaderStage` to fit 17+ - a device requirement change across every adapter.
- **Decision (orchestrator ORCH III, 2026-11-27):** neither A nor B; deferred. The gap only shows while a placement ghost overlaps submerged pixels in enhanced water, only while the ghost is shown - both options cost more than the glitch is worth, and RENDER-DIRECT-3 (ADR 0007) replaces these chunk passes with the direct object/ground passes anyway, so the real fix belongs there. Changes no original behaviour and no owner default.
- **How to resolve:** fixed as part of RENDER-DIRECT-3's direct passes (ADR 0007, `docs/render/atlas.md`); no separate action needed before then.
- **Scope check (ROAD-WATER-ORDER-1, 2026-11-28):** this pass is the building-ghost overlay (`patch_submerged_fs`,
  the `placement_ghost.cpp`/UI-GHOST-2 path, never written into the sim's island data). A road's armed-and-answered
  ghost is a different mechanism (`docs/BUILDINGSOBJECTS.md` 10.1 item 9: written into the island as a flagged tile
  object, drawn by the ordinary `ScenePicture` -> `apply_island_buildings` -> `PROD2` path, the same one a committed
  road uses), so it is covered by the ordinary `Chunk::submerged` pass (`depth.md` §2.3), not this one. A scripted
  single-tile hover ghost on a sea tile inside island 1's rectangle (orchestrator review: whether that tile is also
  inside the player's territory was not checked), given 5 frames for the sim's road-probe answer to settle
  (`cache/egm/road_water_ghost_probe.script`, uncommitted), is fully hidden in Enhanced water and only faintly shows
  through Original's checkerboard - the expected coverage, not this gap. This OQ stays scoped to building ghosts;
  road-ghost visibility while the answer is unsettled is report finding 13(a)'s likely cause, tracked as the UI
  lane's existing road-ghost flicker finding (report rows 2, 3), not this OQ.
- **Correction (orchestrator, 2026-11-28):** the scope check above describes the original's road ghost (10.1 item 9 is
  D, `AnnoFrame`). In the rebuild the road ghost is **not** written into the island: `Viewer::road_ghost_previews`
  puts it into the frame's `overlay` sprite list with the building ghost (`src/app/src/viewer.cpp` 4476-4482;
  `blend_preview` on the CPU path, 4898-4905). So this OQ may apply to road ghosts too. ROAD-GHOST-FLICKER-1 step 5
  decides it: a sea patch that stays after the unshaped frames are gone is this gap.
- **13(a)'s own outcome (ROAD-GHOST-FLICKER-1, 2026-11-29; that fix was rejected by the owner and replaced by
  ROAD-GHOST-RCA-1, which shapes the ghost in the window, BUILDINGSOBJECTS 10.1 item 9, so the "lag, now fixed" reading
  below refers to the rejected build):** with the hold-last-shaped fix and the running-loop answer in, a shore-to-sea
  road drag on `lan5`'s own territory boundary (1060,442)->(1042,442) shows no
  sand-coloured patch in either Enhanced or Original water (pixel check, `tools/test/road_ghost_flicker_pixel_check.py`:
  mean-RGB distance to the sand reference ~75, well above the 30-"patch" cutoff, in both styles) -- consistent
  with 13(a) being the probe-answer lag, now fixed, so this OQ's deferral stands unchanged (road ghosts were
  never the issue; this pass is still the building-ghost overlay only). **Caveat, named not smoothed over:** this
  drag's own ghost state at and past (1048,442) is itself `refused` (the sim refuses a plain dirt road there,
  matching gap-5/OQ-909's already-documented pier-gate, not a new finding), not the **valid** ghost finding
  13(a)'s own wording describes; a cleaner reproduction would need a tile confirmed `valid` on sea (a drag near an
  existing dock/Kontor, not attempted here given the packet's time budget), so this result supports but does not
  conclusively prove the fix for the exact valid-ghost case the owner saw.

## OQ-776: Picture ids above kPictureAnlageIds (4095) - deferred to RENDER-DIRECT-3 (PICTURE-IDS-1, 2026-11-27; DEFERRED)
- **Question:** Can the picture draw an Anlagen/sim type id above 4095 (the 12-bit field a PROD2 item's id occupies, `formats::insel::PlacedObject::parse`'s own mask, the original file layout) without widening a PROD2-shaped object source?
- **What we know:** the measured real max `Entry::id` is 3998 in every Anlagen.dat dataset checked - GOG (921 entries) and the History Edition's `Anlagen.dat` (909), `.classic` (894) and `.addon` (921) - all below `kPictureAnlageIds`. No original or shipped type is refused today; every `static_cast<std::uint16_t>` of an Anlagen id in `loader.cpp`/`dev_feedback.cpp`/`scene_picture.cpp` is already preceded by a `>= kPictureAnlageIds` refusal-with-note (`apply_world_buildings`'s own filter, or an identical check right there), so none of them can wrap a wide id into a different, real, drawn type (`play_test.cpp`'s existing `SceneBuilding.type = 0x10000` case already proves this for the PROD2-writing path). A mod's type above 4095 is built by the sim (`TypeId` is u32) but not drawn by the picture - refused with a note, not truncated.
- **Decision (orchestrator ORCH III, 2026-11-27):** not worth a second, non-PROD2 object source now - RENDER-DIRECT-3's per-chunk instance lists already carry the type id as u32, with no PROD2 encoding at all, so that is where ids above 4095 get drawn once it exists. The `kPictureAnlageIds`-sized classification arrays (`main.cpp`'s `building_classes`/`tile_object_classes`, `scene_picture.cpp`'s `table`/`tile_table`) stay sized at the constant rather than the real max `Entry::id`: they classify ids from the sim's own type registry (`play->world`), which can hold a mod's type with no Anlagen.dat entry at all, so resizing only the purely Anlagen-sourced ones (`road_table`) and not these would be an inconsistent bound across the same classification job.
- **How to resolve:** fixed as part of RENDER-DIRECT-3 (ADR 0007); no separate action needed before then.

## OQ-795: Does GOG darken the map outside a city's range at all? (UI-RANGE-1 A, 2026-11-27; ANSWERED: yes)
- **Answer (2026-11-27, GOG Wine capture, `docs/re/ui.md` 12.2):** yes, as HE: a selected Kontor, an armed market and an armed dirt road all darken every island tile outside the city's territory, the sea inside the island rectangle included; nothing selected, nothing dark. The drawing code is still unread (no direct owner test found; an accessor in the ground draw).
- **Question:** HE darkens every island tile not owned by the selected/armed city (`docs/re/ui.md` 12.1). Does the GOG build do the same, or is it a History Edition addition?
- **What we know:** no owner test in GOG's display modules or cursor draws (`ui.md` 12.2). The GOG captures at hand are at the closest zoom, entirely inside the 24-tile range, so they cannot show it (P).
- **How to resolve:** one GOG Wine capture at the farthest zoom with a Kontor selected near the edge of its range, and one with a market armed (pre-authorized Wine run). If GOG darkens, find the accessor in the ground draw; if not, the darkening is an HE feature, and whether the rebuild shows it is an owner decision (the original UI is the base).

## OQ-796: How strong is the HE darkening, and how is it applied? (UI-RANGE-1 A, 2026-11-27; NARROWED)
- **Update (GOG capture):** about 5/8 per channel (0.625 fits 27,022 sampled pixels, 0.75 15,135), the shadow brush's factor, not bit-exact through the capture; the multiply-vs-shadow-overlay form and the multi-city choice stay open.
- **Question:** the factor of the darkening, whether it is a multiply, a blend towards black or a palette shift, and whether the objects on dark tiles (trees, buildings) use the same factor as the ground. Also which city an armed tool uses when the player owns several cities on one island (L: the one under the pointer).
- **What we know:** HE frames show the ground and the trees outside the range darker, the sea inside the island rectangle too (`ui.md` 12.1 rows 1, 2, 7).
- **How to resolve:** compare pixel pairs of the same tile lit and dark in `he_01` (3:28 vs 4:19) at full resolution, per channel; stage B fits its factor to that.

## OQ-797: Does every armed building darken the map outside the range, or only the territory-bound ones? (UI-RANGE-1 B1, 2026-11-27; OPEN)
- **Question:** GOG darkens while a market or a road is armed (`docs/re/ui.md` 12.2). Does an armed pioneer house (or any building) darken too? And which city is lit when the pointer is on a neutral tile or on another city's tile?
- **What we know:** the GOG capture `p1_a_armed` (pioneer house) is at the closest zoom, entirely inside the range, so it cannot show it (P). B1's trigger list (`RangeTriggers`, `range_view.hpp`) lists only the evidenced cases (PRODTYPE 33-35 armed, the road), and a neutral pointer tile lights nothing (L).
- **How to resolve:** one far-zoom GOG Wine capture with a pioneer house armed, the pointer on the city, then on a neutral tile (pre-authorized; ORCH III: when a quiet slot comes).

## OQ-900: The order of the reshaper's neighbour rewrites (ROADS-2a, 2026-11-27; OPEN)
- **Question:** when two path tiles share an existing neighbour, in which order does `AnnoWelt 0x1007ece0` append the rewritten neighbours, and is a neighbour appended once or per touching path tile?
- **What we know:** the rebuild appends each changed neighbour once, in first-touch order after the path (`reshape_road_path`, L). The order changes only the record order, not the pieces placed.
- **How to resolve:** read `0x1007ece0` and the loop of `0x1007cc40` that calls it.

## OQ-901: Does a re-shaped straight keep its cosmetic variant? (ROADS-2a, 2026-11-27; OPEN)
- **Question:** the classifier remembers a straight's variant (`0x1007efd9`-`0x1007efee`, 2501-2504 folded to 2500). When the reshaper writes a straight back, does it restore that variant or the table's base id 2500/2520?
- **What we know:** the rebuild keeps the tile's own straight id when the piece stays straight (L); a piece that becomes straight takes the base id.
- **How to resolve:** follow the remembered variant byte (`[esp+0x13]`) to the output in `0x1007f2e0`-`0x1007f33c`.

## OQ-902: When exactly does the forester's "no raw material" icon clear? (UI-HARVEST-ICON-1 R1, 2026-11-27; OPEN)
- **Question:** the original clears icon 1 (KeinRohstoff) through `0x10072fb0(0x0e)` (`0x10072ff1`) on the first production step that makes wood (`docs/re/ui.md` 11.2). The rebuild's sim clears it one turn after the first wood reaches the raw stock (measured: wood at turn 698, icon off at 699, `viewer_wiring_status_icon_zoom_gpu`). Are those the same moment, or does the original keep the icon until the raw stock reaches a production step's need (forester: 16 of 32)?
- **What we know:** the clear itself is evidenced (D); the owner's report of the icon vanishing after zooming back in 1-2 minutes later is this clear, about 5 s after the icon appeared at --speed 200.
- **How to resolve:** read the callers of `0x10072fb0` in the farm tick (`0x1006ea90`) for the condition of the step that calls it, or watch the icon and the stock in HE.

## OQ-903: Do the reshaper's neighbour rewrites count towards the 40-tile drag cap? (ROADS-2b, 2026-11-27; OPEN)
- **Question:** The road drag caps a path at 40 tiles. When the reshaper appends re-lay records for existing neighbours, does the original count them towards the cap (so a 40-tile path beside existing roads loses its neighbour rewrites)?
- **What we know:** Nothing read. ROADS-2b counts only the drag's own records (`apply.cpp`, kind-9 loop), an inference (L): the cap limits dragged tiles, and the neighbours are not dragged.
- **How to resolve:** Read where the kind-9 apply (`0x100589a0`) or the road cursor (`0x1004b290`) enforces the 40-tile limit, relative to the reshaper call `0x1007cc40`; or drag a 40-tile road beside an existing one in the original and look at the neighbour.

## OQ-777: patch_chunk_instances' cost (RENDER-DIRECT-2c, 2026-11-27; OPEN)
- **Question:** is `patch_chunk_instances`' measured cost (one building change) acceptable once it is on the viewer's frame path?
- **What we know:** 5.7 ms, provisional (owner's viewer open at measurement time, not a quiet PC), on Single_01.sze island 0 group 1 (23,706 objects) - dominated by re-sorting the whole `other` list twice (both `std::set_difference` calls' own sort, `sorted_keys`), not by resolving the one changed object. A patch runs once per building change, not once per frame, so this was accepted as-is for RENDER-DIRECT-2c (orchestrator ORCH III, 2026-11-27).
- **Option, not built:** a maintained key-sorted index (kept sorted incrementally as changes land, instead of re-sorting the whole list fresh per patch) would turn the cost into roughly the size of the change, not the size of the island.
- **How to resolve:** decided when RENDER-DIRECT-3 hooks the patch into the viewer and measures its real frame-time impact (a building change mid-frame, not a synthetic call).

Note (OQ-775/OQ-776 numbering): CAND12-PATCH-SUB-1 and PICTURE-IDS-1 each already used OQ-775/OQ-776
on their own branches (neither merged into this one yet) - used OQ-777 here instead of OQ-776 to
avoid a collision once all three stack.

## OQ-904: Which panel message re-sets the banner text from the selected tab? (UI-PLANK-1 A, 2026-11-27; OPEN)
- **Question:** `View.dll` `0x1002ad8e` (a case of the construction panel's message switch, table `0x1002af14`/`0x1002af2c`) calls `0x1001cbe0`, `0x1002b0a0` and the tab handler `0x1002bf90`, which re-sets the plank text from the selected tab. Which message is it (the panel opening, a refresh), and which tab is selected when the panel first opens?
- **What we know:** the handler reads the tab group's property `0x1b3`; `[this+0x5f0]` is set to -1 at `0x1002bf71`'s neighbourhood (a reset). The text never shows the initial `"00"` in any capture (L).
- **How to resolve:** map the switch index at `0x1002ad72` (`cmp ebp, 0xf`) to its message numbers, or open the construction panel in the GOG Wine runner and read the plank before any tab click.

## OQ-905: Which font draws the banner text? (UI-PLANK-1 A, 2026-11-27; ANSWERED)
- **Answer (UI-PLANK-1 B, P):** the info names' font, `MainSmall.zei` (byte-identical to `MainMedium`/`HelpNormal` in GOG), centred in the gadget's 241 px at x 783, text top y 261 (the first white row 264 minus the font's 3): the live screen's 441 white glyph pixels equal the GOG shot `r2_construction_public`'s, same box; no new capture was needed.
- **Question:** the text gadget sets property `0x1c6` = 2 like the info panel's centred names, which glyph-match `MainSmall.zei` (GOG `MainSmall`, `MainMedium` and `HelpNormal.zei` are byte-identical). Is the plank's font the same, and where is the text's baseline inside the 39-px gadget on the 48-px plank?
- **What we know:** HE `he_01` `c7` shows the plank text at about the size of the name box below it (not measured; HE is scaled).
- **How to resolve:** glyph-match the GOG `r2_construction_public` shot (the oracle's mask (800, 258) 200 × 22) with `MainSmall.zei` by the `render_text` rule, as UI-INFO-1 did (stage B).

## OQ-907: Is the range darkening per pixel or per object anchor? (UI-RANGE-1 B2 note, 2026-11-27; ANSWERED: per object)
- **Answer (2026-11-27, P, the existing GOG capture, no new run):** per object. In UI-RANGE-1 A's silent Wine run (`r1_overview_zoom3` nothing selected vs `r2_kontor_selected`, the same view, private `cache/orig/ui-range-1/`), the map of pixels darkened by about 5/8 against those unchanged has its boundary along the **tree crowns' outlines**, not along tile edges: trees on lit tiles keep their whole sprite lit where their crowns hang over dark ground behind them. So an object is lit or dark as a whole, by the tile it stands on. A building can never straddle the edge (its footprint must lie in its own city's range), so for buildings the anchor tile and the footprint give the same answer.
- **Question:** a building whose footprint straddles the edge of the lit city's range: is it darkened as a whole by its anchor tile, per tile of its footprint, or per pixel by the tile under each pixel?
- **What we know:** B1's rule darkens objects "anchored" on a dark tile (L). RENDER-DIRECT-3 stage 3d (ORCH III, 2026-11-27) applies the multiply per instance by its world tile; per pixel is possible there too.
- **How to resolve:** one GOG Wine capture at the farthest zoom of a large building straddling the range edge (with OQ-796's), after "PC free".

## OQ-908: How does P reach the pause, and what does the pause box's button do? (UI-KEYS-1, UI-PAUSE-1, 2026-11-27; OPEN)
- **Question:** How does P stop the game and show the pause box? What does the box's "Continue game" button do,
  on the press or on the release? Is the box modal, so that a press elsewhere on it is swallowed?
- **What we know:**
  - `docs/orchestration/tasks/ui-keys-1-draft.md` (on `task/UI-KEYS-1`) names P as case `0x10007441` of the kind-0
    key switch, posting cmd `0x15` with argument `0x80`. Cmd `0x15` (`0x1000772e`) XORs that argument into
    `[frame+0x16ec]` and marks a redraw (`0x10004290`) (D).
  - **That attribution is now doubtful (UI-PAUSE-1 step 1):** bit `0x80` of `[frame+0x16ec]` gates the draw
    `0x100054a0` (tested at `0x10005c02` and `0x1000b293`), which reads the cursor's tile and draws per tile. It
    shows no box and calls no SetSpeed (D). Either case `0x10007441` is not P, or P's pause runs elsewhere.
    UI-KEYS-1's behaviour (P pauses, the box shows) still matches the GOG shot `f15_pause` (P).
  - The generic message box is read (`docs/re/ui.md` §9.4): shown by `0x1000c6a0` (mode 6), closed by `0x1000c8c0`.
  - The box's strings (UI-PAUSE-1 B, P; **corrected UI-PAUSE-2a, 2026-11-29: `MESSAGEBOX` 24 "Pause!" and 16
    "Continue game", not 27/19 — UI-PAUSE-1 B miscounted the section**), glyph-exact on `f15_pause`. Which code
    builds the pause box's descriptor was not found: no code or data stores 27 next to 19, the pair UI-PAUSE-1 B
    searched for by mistake; that search was not repeated for 24 next to 16 (open, UI-PAUSE-2a).
    The button's own press handler, inside the box object, was not found within the step's 1-hour limit.
  - **Rebuild (assumption, L):** the button resumes on the press, as P does, and every other press while paused is
    swallowed (`viewer.cpp`, UI-PAUSE-1 A).
- **How to resolve:**
  - P: read the kind-0 key switch's index table (the jump table at `0x10007cc4`/`0x10007c98`, key − `0x2c`) in
    Ghidra under WSL or Linux, or make one Wine run that presses P and reads `[frame+0x16ec]` and `[frame+0x16f8]`.
  - The button: read the box object's input methods, near `0x1003b450` and its vtable.

## OQ-909: Which code substitutes pier pieces for a road dragged down a declining shore? (ROAD-WATER-ORDER-1, 2026-11-28; OPEN)
- **Question:** In HE, dragging a road from flat land down a declining shore to the waterline lays wooden pier pieces
  (planks on piles) instead of the ordinary dirt/cobblestone road, reverting to the ordinary road once the ground is
  flat again. Which step makes the substitution (the reshaper `0x1007cc40`, `City::Build`, the per-tile cursor check,
  or something else), and by what rule (a slope threshold, the same class-`0x1186` test that already gates the
  corner/T/cross/end pieces, OQ-765's water refusal, or its own)?
- **What we know:** report row 14 (`road_sea_dock-report.md`): HE sheet `he_road_to_dock_472_478_484_489.png`
  (472 s ghost with green outline, 478 s placed pier pieces joining the Kontor's dock, 484 s dirt road resuming
  inland); the owner's narration, "as soon as the ground ... starts declining towards the shore, the regular road
  turns into a dock ... one wood per dock" (cost not checked against files). This is a different mechanism from
  `docs/re/road-placement.md` U-R4 (a road built **over** an existing pier piece, by the overlap rule): here the
  drag creates the pier piece itself, over terrain that had no pier before. `docs/BUILDINGSOBJECTS.md` gap 5 and
  10.1 item 6 record the finding; piers are `Unsupported` in the rebuild (gap 5, item 8 "ramps/slope junction" row),
  so this packet made no render or sim change for it (ROAD-WATER-ORDER-1 closes finding 13(b) as this gap, not a
  coverage bug).
- **How to resolve:** read the reshaper's slope-junction branch (`0x1007e182`, 10.1 item 8) for a pier substitution,
  or capture an HE/GOG Wine drag down a shore at a few tile heights to find the threshold; this is row 14's own
  research and its own future packet (piers are gap 5/G8 in the implementation plan), not re-opened here.

## OQ-910: A rock disappears under a road ghost that is Refused, not just an active valid ghost (owner video `pier01.mp4`, 2026-11-28; OPEN, suspected defect not RE'd)
- **Question:** `Viewer::ghost_update_patch` (`src/app/src/viewer.cpp:3153`, doc comment ~line 914) says it suppresses
  flag-`0x20` (overlappable) objects "under an active valid / phase-0 unaffordable ghost" — but its early-return
  guard at line 3159 excludes only `GhostState::Hidden`, not `GhostState::Refused`. Rocks (FELSEN) have flag `0x20`
  clear (`docs/BUILDINGSOBJECTS.md` 10.2), so `collect_suppressed_object_indices`
  (`src/app/src/placement_ghost.cpp:246-298`, filters on `flags & 0x20`) should never select one. Is the missing
  `Refused` exclusion the actual mechanism hiding the rock, or is a separate sprite/depth-sort occlusion the real
  cause?
- **What we know:** the owner's recording `E:\1503_test_videos\pier01.mp4` (narrated; title-bar read frame by
  frame) shows a dirt-road ghost held still over/near a rock's tile (tick 32550→32600, hover tile 1280.564
  unchanged) whose verdict flips valid→`refused: TerrainRefused` with no cursor movement — itself the already-known
  one-turn road-probe lag (`road_sea_dock-report.md` findings #2/#3) — and the rock visually disappears from the
  scene while the ghost (now Refused) sits there, with no commit (money unchanged). HE's own footage
  (`he_road_to_dock_472_478_484_489.png`, frame 1) shows a rock staying fully visible beside a **valid** ghost, but
  not in the exact same on-a-rock's-tile scenario, so it supports but does not nail down that this is a genuine
  rebuild defect.
- **How to resolve:** add `ghost_ == GhostState::Refused` to the line-3159 guard (or otherwise gate the suppression
  pass to only valid/phase-0-unaffordable ghosts, per the doc comment) and re-run the same hover against a rock
  tile to confirm the rock stays visible; if it still disappears, the cause is elsewhere (sprite depth-sort) and
  this OQ should be re-scoped there.
- **Orchestrator review (2026-11-28):** the suggested guard fix cannot be the mechanism by this OQ's own premise:
  rocks have bit `0x20` clear, so `collect_suppressed_object_indices` never selects one, whatever the ghost state.
  Check first: (1) the road path, not the building patch: a road ghost is written into the island as tile objects
  (`docs/BUILDINGSOBJECTS.md` 10.1 item 9) and the picture diffs road objects and cleared tick-0 scenery markers
  (PICTURE-OBJECTS-1, 10.1 row ROADS-0), so a probe write on the rock's tile may drop it from the picture; (2) whether
  the hidden object really is a bit-`0x10` rock (`FELSEN`) or bit-`0x20` scenery, read from the tile's object id.

## OQ-911: Which file does the History Edition draw its status bar from? (DOC-EVIDENCE-1, 2026-11-29; OPEN)
- **Question:** GOG draws the 1024 × 768 bar from `ToolGfx/statusbar.tex` id 0 (`Data/statusbar.dat` `STATUSBAR`,
  `docs/re/ui.md` §2.3). In HE, `ToolGfx/statusbar.tex` and `statusbar.inc` are empty (0 textures, 0 ACCESS names),
  while HE `Data/statusbar.dat` still names `"toolgfx\statusbar.tex"`. Does HE load `statusbaraddon.tex` (its ids are
  GOG `statusbar.inc` +1 from `STATUSBAR_BAUMAT` on) or the new `fenster.inc` `BOTTOM_BAR_*` textures instead?
- **What we know (P):** the file facts above, checked by `tools/doc_evidence_check.py` (`ui.md` §0.10).
- **How to resolve:** find the string `statusbar` / `statusbaraddon` / `BOTTOM_BAR` references in HE's x64
  `AnnoFrame.dll` or `View.dll` and the loader that opens them, or compare an HE capture of the bar with each file.

