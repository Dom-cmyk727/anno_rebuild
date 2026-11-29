// Where a Build command may place a building (spec: docs/sim/state.md §8.4 steps 2
// and 3, §12 O-27, §13 D17; stage S10).
//
// Two rules, both read-only over one island (MAP-BUILD-1 C: the second is now the contract of
// docs/sim/ship-placement.md; the stand-in is only an explicit, named test seam whose verdict
// ignores the terrain and whose height is the terrain's):
//  - the footprint owner rule of the command layer (D: AnnoFrame.dll 0x10058890, op 6
//    of the apply function 0x100589a0): the footprint lies on the island and its tiles
//    belong to the target city or to nobody, at least one of them to the city;
//  - the placement rule (AnnoWelt.dll 0x1007c790 through island slot +0x6c: bounds,
//    overlap, terrain class, height; docs/re/ship-placement.md): placement_rule below.
//    Seams::placement_rule replaces it; its default (a null function) IS this rule.
// Neither prices a building or touches state; create_building (create.hpp) keeps its
// own consistency checks (F32).
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

#include <anno/sim/building.hpp>
#include <anno/sim/command.hpp>
#include <anno/sim/config.hpp>
#include <anno/sim/ids.hpp>
#include <anno/sim/island.hpp>
#include <anno/sim/production.hpp>
#include <anno/sim/reject.hpp>
#include <anno/sim/road_shape.hpp>
#include <anno/sim/seams.hpp>
#include <anno/sim/types.hpp>

namespace anno::sim {

/// The footprint owner rule of Build (§8.4 step 2; D 0x10058890). The footprint is
/// `footprint(type, rec.rotation)` from the north-west tile (rec.x, rec.y). Returns:
/// OutOfIsland when a footprint tile is not on the island; TileNotOwned when a tile
/// belongs to a city other than `city`, when the tiles that belong to a city belong to
/// two different ones, or when every tile is neutral (SimConfig::neutral_owner: the
/// original resolves an all-neutral footprint to the city numbered neutral_owner,
/// which does not exist); None otherwise.
[[nodiscard]] Reject footprint_owner_rule(const Island& island, const SimConfig& cfg,
                                          const BuildingType& type, const PlacementRecord& rec,
                                          CityNo city);

/// Per-tile territory rule for road drags (AnnoFrame 0x1004af90): every tile of the
/// footprint must lie on `island`, have owner != `cfg.neutral_owner`, and belong to `city`.
[[nodiscard]] Reject footprint_all_owned_rule(const Island& island, const SimConfig& cfg,
                                              const BuildingType& type, const PlacementRecord& rec,
                                              CityNo city);

/// The decision and the authoritative item height of one record (docs/sim/ship-placement.md
/// section 3). Read-only, total, O(footprint + vertex window).
struct PlacementResult {
    /// None = accepted.
    Reject reject = Reject::None;
    /// Record byte 8 = Building::byte0f = the aux low byte of every footprint tile; 0 unless
    /// accepted.
    std::uint8_t height = 0;
    friend bool operator==(const PlacementResult&, const PlacementResult&) = default;
};

/// The data of the placement rule, with the original's values as defaults (nothing here is a
/// limit of the engine; a mod or a rules profile can pass another). Path to configurability: a
/// SimConfig/Rules field of the same name would feed this struct; it is a parameter of the rule
/// now so that no hashed state moves with it (docs/sim/ship-placement.md section 3, "Registry
/// facts").
struct PlacementParams {
    /// The smallest accepted terrain level of an ordinary land type and of a single-quad tile
    /// object: ftol(1.28f / 0.04f) = 32 (AnnoWelt 0x1007cbeb-0x1007cc03; the 1.28f is the runtime
    /// global 0x100e339c that the module initialisers 0x1007b340 (0.04f * 16.0f = 0.64f at
    /// 0x100e2d88) and 0x1007b3a0 (0.64f + 0.64f) store; 0.04f is the constant 0x100c9c20).
    std::uint32_t min_level = 32;
    /// The class bits (flag word & 0x7000) the island function's level test skips (AnnoWelt
    /// 0x1007cbc2-0x1007cbd6: 0x4000 and 0x2000 accept at once, before the group test of
    /// exempt_group). Read by the single-quad tile-object class (FERTILITY-1 1a); the ordinary
    /// class has class bits 0, and the coast and road classes keep their own documented paths.
    std::vector<std::uint32_t> level_exempt_classes = {0x4000, 0x2000};
    /// The vertex values of a flat window are multiples of this (the 0xf0 quantisation of
    /// AnnoGame 0x10008f90: `v & 0xf0`, whose equality with the maximum needs a multiple of 16).
    std::uint32_t level_quantum = 16;
    /// PRODTYPE group exempt from min_level (0x1007cbe4: the group 0x141, PRODTYPE 321..352).
    std::uint32_t exempt_group = 0x141;
    /// Ordinary land: the flag word without ignored_flag_bits equals this (bit 4: the height class
    /// test runs; AnnoGame 0x10008f90, 0x1000911-0x10009116) ...
    std::uint32_t ordinary_class = 0x0004;
    /// ... and the bit the rule does not read (0x80; seen in the shipped words 0x0084 and 0x0004).
    std::uint32_t ignored_flag_bits = 0x0080;
    /// The flag bit that selects the coverage test (0x1007c955-0x1007cb3d,
    /// docs/sim/salt-extraction.md section 18); implemented for the mountain class only, every
    /// other type with the bit stays Unsupported.
    std::uint32_t coverage_flag = 0x10;
    /// log2 of the coverage chunk edge: the original's 8 x 8 world-aligned chunks (and its 2 x 2
    /// mark array, so a footprint above one chunk edge is Unsupported). The original's value is the
    /// default; a footprint of at most one chunk edge touches at most 2 x 2 chunks for any edge, so
    /// the rule's mark array stays 2 x 2.
    std::uint32_t coverage_chunk_shift = 3;
    /// Stream 135: the class bits (flag word & 0x7000) of the mountain class (mines, quarries;
    /// AnnoGame 0x100091a1). Only a MINE type with its HIGHMAP table, a supported ware and ore
    /// evidence in the registry is placeable (stream 137: deep or shallow); see classify().
    std::uint32_t mountain_class = 0x3000;
    /// The output wares of the mountain-class mines this build places (docs/sim/iron-tools.md
    /// T1.3): salt (stream 135) and iron ore (stream 137), the wares whose chains are proved. A
    /// mine of another ware (gold, gems) stays typed Unsupported; a ware is added here by data once
    /// its chain is proved. Goods NAMES, not type ids: any mine type of the class with that ware
    /// places, provided the registry holds ore evidence for it (an ore symbol figure type of that
    /// WARE).
    std::vector<std::string> mountain_wares = {"SALZSTEIN", "EISENERZ"};
    /// Part Q (stream 137): quarry types of the mountain class place too (their table, no ware).
    /// False restores the typed Unsupported answer (OQ-554's earlier state).
    bool quarries = true;
    /// MAP-ROAD-CLOSE-1: the enhanced road choices (Rules::road_require_land_level and
    /// Rules::road_preserve_nonroad_pieces), false = the original predicates. The world passes its
    /// Rules values; a direct caller states them.
    bool road_require_land_level = false;
    bool road_preserve_nonroad_pieces = false;
    /// MAP-ROAD-CLOSE-2: the latest object per island-local tile index (y * width + x) that earlier
    /// records of an atomic dry run write (a land road replaces the tile's object), or null. The
    /// occupancy step reads it BEFORE the physical layer, so the dry run sees the same latest
    /// object the live run reads from the tile it wrote. The pointee must outlive the call.
    const std::map<std::uint64_t, TypeId>* object_overlay = nullptr;
};

/// The facts that make a type an ordinary land road (docs/sim/road-placement.md section 2). A
/// default argument like PlacementParams: no hashed state moves, and a data-defined type with
/// these facts is a road without an engine edit.
struct RoadParams {
    /// PRODTYPE of the land roads (STRASSE; types.cpp name table, Named{193}).
    std::uint32_t prodtype = 193;
    /// PRODTYPE group of roads/ramps/piers (0xc1 = 193..224).
    std::uint32_t road_group = 0xc1;
    /// PRODTYPE of bridges (BRUECKE; types.cpp name table, Named{198}); bridges are in neither
    /// surface family and always pay.
    std::uint32_t bridge_prodtype = 198;
    /// Flag word bit identifying road/ramp/bridge family pieces (0x100, AnnoFrame 0x1004b11b).
    std::uint32_t road_family_flag = 0x100;
    /// The class bits (flag word & 0x7000) of a land road: the road class (accepted at once by the
    /// original) and the slope class (mx - lo > 0x10 refused; AnnoGame 0x10008f90).
    std::uint32_t road_class = 0x4000;
    std::uint32_t slope_class = 0x1000;
    /// The slope limit of the slope class.
    std::uint32_t slope_limit = 0x10;
};

/// Whether `t` is an ordinary land road: PRODTYPE `params.prodtype`, a 16-bit flag word whose class
/// bits are the road or the slope class, no coverage bit 0x10, a mode other than the single-quad
/// average (flag word & 3 != 1) and a non-empty footprint. Facts of the parsed type only.
[[nodiscard]] bool is_land_road(const BuildingType& t, const RoadParams& params = {});

/// ROADS-2b: a road drag's records after the original's reshaper (road_shape.hpp; AnnoWelt
/// 0x1007cc40, table 0x100c9d90), the objects already on the island given by `existing`. The road
/// records (land roads whose id the reshaper places) form the path in record order; each gets its
/// shaped id and rotation, and every existing road beside the path whose piece changes is appended
/// as a re-lay record (a copy of the first road record with the new id, tile and rotation). Other
/// records are kept. A pure function: the sim's commit and probe (World::shape_road_path) and the
/// window's road preview (ROAD-GHOST-RCA-1, the original reshapes the ghost in the cursor's own
/// input call, BUILDINGSOBJECTS 10.1 item 9) run this same code.
[[nodiscard]] std::vector<PlacementWire>
shape_road_placements(const TypeRegistry& types, std::span<const PlacementWire> records,
                      const RoadAt& existing);

/// Whether `t` belongs to a non-bridge road surface family (group `params.road_group`, not
/// `params.bridge_prodtype`, and `params.road_family_flag` set).
[[nodiscard]] bool is_road_family(const BuildingType& t, const RoadParams& params = {});

/// Whether `a` and `b` are in the same non-bridge road surface family (free re-lay, AnnoFrame
/// 0x1004b1ac-0x1004b278). Bridges are in neither family and always return false.
[[nodiscard]] bool same_road_family(const BuildingType& a, const BuildingType& b,
                                    const RoadParams& params = {});

/// Whether placing `placed` over `existing` is a downgrade (e.g. dirt over cobblestone, AnnoFrame
/// 0x1004b11b-0x1004b141): both are non-bridge road-family types and `placed` has strictly lower
/// gold cost than `existing`.
[[nodiscard]] bool is_road_downgrade(const BuildingType& existing, const BuildingType& placed,
                                     const RoadParams& params = {});

/// The placement rule of a normal Build record for the EFFECTIVE type (after any upgrade
/// rewrite), docs/sim/ship-placement.md section 2 (R1-R6); oracle tools/placement_ref.py
/// (engine_place). Order: the class gate (R3: ordinary land `(F & ~0x80) == 0x4`, coast
/// `(F & 0x7017) == 0x2007`, the single-quad tile object `F & 3 == 1`, the land road and the
/// mountain class; anything else, bit 0x10 or a zero footprint is Unsupported, as is a
/// flag word above 16 bits and a rotation above 3), bounds in 64 bits (R1, OutOfIsland), the
/// objects under the footprint through site::overlap_with_existing (R2: Occupied; an object id the
/// registry does not know is Unsupported), then the vertex window of VertexGrid (R4 ordinary:
/// one common multiple of 16, at least min_level unless the type's group is exempt, else
/// TerrainRefused; R5 coast: site::coast_height_rule, no level test). A grid that cannot answer
/// (no terrain, placeholder, absent or wrong-sized column, an unreadable vertex) is Unsupported:
/// never an accept and never a height of 0. Building tiles carry the building's type id, so a
/// building under the footprint is answered by R2 (or, when the types are replaceable, by the
/// F32 check of create_building).
/// A single-quad tile object (flag word & 3 == 1 without bit 0x10: the 0x29 fields, trees and
/// scenery; FERTILITY-1 1a, docs/sim/ship-placement.md section 2a) has its own branch: bounds and
/// occupancy as above (the overlap row of type slot +0x6c: an existing object whose flag word has
/// bit 0x20 shares the tile, every other existing object refuses for the shipped placed group
/// 0xe1), then the height byte floor((V00 + V10 + V01 + V11) / 4) of the four vertices of the
/// record's tile (AnnoGame 0x10008fa1-0x10008fd9; rotation turns the footprint, never the quad),
/// accepted when its class bits are in params.level_exempt_classes or its group is
/// params.exempt_group, else when the byte is at least params.min_level (AnnoWelt
/// 0x1007cbc2-0x1007cc06). A land road (is_land_road) is a tile object and goes the road way of
/// docs/sim/road-placement.md section 3: occupancy with the extra refusal of an existing group-0xc1
/// piece that is no land road (R-A3), then the window result by the flag word's mode (0 max, 2 min,
/// 3 window max of the cell minima), the slope test of the slope class, and the level floor
/// `params.min_level` (R-A2).
[[nodiscard]] PlacementResult placement_rule(const Island& island, const TypeRegistry& types,
                                             const BuildingType& effective,
                                             const PlacementRecord& rec,
                                             const PlacementParams& params = {});

/// The D17 stand-in's verdict: Occupied when a tile of the footprint carries a non-zero object,
/// None otherwise. It reads neither the flag word nor the terrain (OQ-052). Kept for the explicit,
/// named test seam kStandInPlacementSeamName; it is NOT the default of Seams::placement_rule.
[[nodiscard]] Reject stand_in_placement_rule(const Island& island, const BuildingType& type,
                                             const PlacementRecord& rec);

/// The item height the stand-in stores for a record it accepts (docs/sim/ship-placement.md
/// section 6, "The stand-in's height"): placement_rule's height whenever placement_rule accepts the
/// record (the R4 window level for ordinary land, the R5 byte for the coast class); otherwise
/// (own design, N) the highest vertex of the footprint's (fw + 1) x (fh + 1) window that VertexGrid
/// can read, 0 when it can read none (no terrain). Read-only, O(footprint + window).
[[nodiscard]] std::uint8_t stand_in_placement_height(const Island& island,
                                                     const TypeRegistry& types,
                                                     const BuildingType& type,
                                                     const PlacementRecord& rec);

/// The seam name of the stand-in: the identity the header hash sees. A name is unique per version
/// of a seam's behaviour (docs/sim/state.md §3), so the stand-in that stored height 0 under
/// "stand_in_placement" was retired with its name when the height became the terrain's.
inline constexpr const char* kStandInPlacementSeamName = "stand_in_placement_terrain_height";

/// Seams::PlacementRuleFn form of the stand-in (ctx unused): the verdict of
/// stand_in_placement_rule and, when it accepts, the height of stand_in_placement_height.
[[nodiscard]] PlacementResult stand_in_placement_seam_fn(void* ctx, const Island& island,
                                                         const TypeRegistry& types,
                                                         const BuildingType& type,
                                                         const PlacementRecord& rec);

/// The stand-in installed deliberately: `s.placement_rule = stand_in_placement_seam();`. For suites
/// that isolate another subsystem from terrain; the name keeps the choice visible in the header
/// hash. Never the default.
[[nodiscard]] inline Seam<Seams::PlacementRuleFn> stand_in_placement_seam() {
    return {kStandInPlacementSeamName, &stand_in_placement_seam_fn, nullptr};
}

} // namespace anno::sim
