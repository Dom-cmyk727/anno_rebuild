# UI completion queue (orchestrator, 2026-11-28)

The owner's goal (2026-11-28): every menu, sidebar panel, submenu and function of the in-game UI, every building and
all placement behaviour, as in the original. This file orders the remaining work into packets. It comes from an
inventory of origin/main `f3d3bd3d` (docs only, not the code; "done" means what the docs say). The UI spec is
`docs/re/ui.md`; its §8 status table (line 1280) is stale and should be refreshed by the first UI packet that touches it.

**How it runs:** one packet at a time per lane, ~2-4 h each. Every packet is drafted by the orchestrator and released
only after the owner's `/egm:egm-review`. Implementation runs on the Windows executor (the UI lane is offline); RE
that needs Ghidra runs on the Mac lane (Ghidra rejects 32-bit PE on this Windows host) or the Wine runner. A feature
whose rules are unread gets its RE packet first; no feature is built from a guess.

## Track W: implementation, in order

| # | Packet | What | Blocked on | Draft |
|---|---|---|---|---|
| W1 | ROAD-GHOST-FLICKER-1 | road ghost: no unshaped frames, no sea patch (rows 2, 3, 13a) | **rejected by the owner (2026-11-29)**; replaced by ROAD-GHOST-RCA-1 (landed `521d1066`) and ROAD-LONE-ROT-1 (landed `dfc36582`) | `tasks/road-ghost-flicker-1.md` |
| W1b | GHOST-HIDE-1 | every ghost hides its footprint plus the trees in a 2-tile ring (D, GOG = HE), rocks never, no pop at release, OQ-910 | owner EGM review | `tasks/ghost-hide-1.md` |
| W2 | UI-PAUSE-2a, 2b, 3 | pause box: text and label (2a), centring (2b), button look (3, step 1 first) | owner EGM review of each | `tasks/ui-pause-2a.md`, `ui-pause-2b.md`, `ui-pause-3.md` |
| W3 | UI-WAREHOUSE-1 | Kontor/market panel opens on click: goods, trade flags and slots (gap #20) | building→city map, account rows (spec l.235-241); OQ-547, 650, 653-659 for the parts not read | `tasks/ui-warehouse-1.md` |
| W4 | UI-SELECT-1 | yellow selection footprint on a placed building | RE-SELECT | none |
| W5 | UI-BUILDINFO-1 | info panel per placed building type (gadgets), "no road" status icon | RE-INFO (OQ-736, 720) | none |
| W6 | PLACE-DRAG-1 | drag placement of ordinary buildings (up to 64), random house variants (`0x32`) | OQ-734 | none |
| W7 | PLACE-CTRL-1 | CTRL auto-align (gap #13) | RE-CTRL | none |
| W8 | DEMOLISH-2 | demolish cursor and land highlight, veto, removal hooks R4-R10, area cap check | RE-DEMOLISH | none |
| W9 | FIELDS-1 | fields and trees: rectangle drag, dry-variant swap (gap #4) | RE-FIELDS | none |
| W10 | WALLS-1 | walls, gates, towers: run planner P9, figure reset R9 (gap #5) | RE-WALLS | none |
| W11 | PIER-1 | piers, including the road-to-pier substitution on a declining shore | RE-PIER | none |
| W12 | BRIDGE-1 | bridges and ramps (G8, ROADS-5) | RE-BRIDGE | none |
| W13 | ORNAMENT-1 | plazas, fences, ornamentals, monuments (building list) | OQ-166, 182 | none |
| W14 | MINES-2 | gold and gem mines, snap to deposits (gap #9) | RE-MINES | none |
| W15 | MARKET-2 | market/second Kontor: territory claim, storage recount, in-place upgrade (gaps #1-3, P2, P3, P8) | OQ-740 | none |
| W16 | UI-OPTIONS-MAINMENU-1 | main menu, pre-game screens, options pages, named saves, load/save | owner "menu fit" decision; RE-MENUS | `tasks/ui-options-mainmenu-1.md` |
| W17 | UI-SHIPS-DIPLOMACY-1 | player view lists, diplomacy, treaties, messages | ship fields in sim; RE-SHIPS | `tasks/ui-ships-diplomacy-1.md` |
| W18 | UI-STATISTICS-1 | statistics screen and rating | sim samplers; RE-STATS | `tasks/ui-statistics-1.md` |
| W19 | UI-POLISH-1 | tooltips, header plank per view, pressed frames, orange armed-cell frame, construction lock rule | OQ-541, 627, 539, 904 | none |
| W20 | UI-HELP-1 | help on a building, "?" view content | OQ-548, 642 | none |

Later, outside the UI alone: the military tab needs a military sim first; range darkening B2 is in RENDER-DIRECT-3.

## Track M: RE first (Mac lane or Wine runner)

Each bundles the OQs one feature needs; each ends in a spec section, not code.

| Packet | OQs | Unblocks |
|---|---|---|
| RE-SELECT | 770-772 | W4 |
| RE-INFO | 736, 720 | W5 |
| RE-CTRL | 546, 735 | W7 |
| RE-DEMOLISH | 566, 743, 748, 768 | W8 |
| RE-FIELDS | 733, 747 | W9 |
| RE-WALLS | 744, 745 | W10 |
| RE-PIER (with PIER-COST-RE-1) | 909, 729 | W11 |
| RE-BRIDGE | 766 | W12 |
| RE-MINES | 728 | W14 |
| RE-MENUS | 549, 680-689, 683 | W16 |
| RE-TRADE | 547, 650, 653-659 | W3's unread parts |
| RE-SHIPS | 660-669 | W17 |
| RE-STATS | 670-679 | W18 |
| TREE-HIDE-RE-1 (queued) | report row 6a | ghost tree hiding |

## Owner decisions waiting

- Row 2: a lone road tile takes the original's rotation 3, or the panel's rotation as a rules option.
- Menu fit (W16): HE scaling or the original's placement.
- MH2-006 scenario; the water level (report row 11).
