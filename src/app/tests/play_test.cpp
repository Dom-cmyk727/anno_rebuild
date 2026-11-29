// Play mode (docs/app/game-shell.md). Cases that need the original files skip
// when ANNO1503_GAME_DIR is unset.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <doctest/doctest.h>

#include <anno/app/cli.hpp>
#include <anno/app/commands_file.hpp>
#include <anno/app/construction_menu.hpp>
#include <anno/app/play.hpp>
#include <anno/app/ui_layout.hpp>
#include <anno/formats/fixed_map.hpp>
#include <anno/render/iso.hpp>
#include <anno/sim/clock.hpp>
#include <anno/sim/command.hpp>
#include <anno/sim/reject.hpp>
#include <anno/sim/replay.hpp>
#include <anno/sim/scenario.hpp>
#include <anno/sim/types.hpp>
#include <anno/sim_load/fixed_map.hpp>
#include <anno/sim_load/original_registry.hpp>
#include <anno/sim_load/scenario_load.hpp>
#include <anno/test/game_dir.hpp>

#include "play_component.hpp"

namespace fs = std::filesystem;

namespace {

std::string upper_copy(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return s;
}

fs::path supported_endless(const fs::path& dir) {
    return dir / "Scenes/0011SingleEndlosAddon/endless01.sze";
}

using anno::test::load_scene_component;

void expect_play_islands(const std::string& label, const anno::app::LoadedScene& scene,
                         const std::vector<anno::app::PlayIsland>& sim_islands) {
    const auto& islands = scene.scene->islands;
    REQUIRE_MESSAGE(islands.size() == sim_islands.size(), label);
    REQUIRE_MESSAGE(scene.island_sources.size() == islands.size(), label);
    std::map<std::uint32_t, const anno::app::PlayIsland*> by_slot;
    for (const auto& island : sim_islands) {
        by_slot[island.slot] = &island;
    }
    for (std::size_t i = 0; i < islands.size(); ++i) {
        const auto& drawn = islands[i];
        // The island table slot is the link number's low 16 bits
        // (IslandLinkSpec, D AnnoScene 0x10008503).
        const auto it = by_slot.find(drawn.number & 0xFFFFu);
        REQUIRE_MESSAGE(it != by_slot.end(), label << " island " << drawn.number);
        const anno::app::PlayIsland& sim = *it->second;
        CHECK(drawn.x == sim.x);
        CHECK(drawn.y == sim.y);
        CHECK(drawn.width == sim.w);
        CHECK(drawn.height == sim.h);
        if (sim.template_key == "embedded") {
            CHECK(scene.island_sources[i].empty());
        } else {
            const std::string source =
                upper_copy(fs::path(scene.island_sources[i]).generic_string());
            CHECK_MESSAGE(source.find(upper_copy(sim.template_key)) != std::string::npos,
                          label << " " << sim.template_key);
        }
    }
}

anno::app::SceneObjects objects_of(const anno::sim::World& world,
                                   const std::vector<anno::app::SceneBuilding>& buildings) {
    anno::app::SceneObjects objects;
    objects.is_building = [&](std::uint16_t id) {
        return anno::app::anlage_is_building(world, id);
    };
    objects.buildings = buildings;
    return objects;
}

} // namespace

TEST_CASE("play: --play parses and --view does not") {
    const auto play = anno::app::parse_args({"--play", "Scenes/0200Single/Single_01.sze"});
    REQUIRE(play);
    CHECK(play->play);
    CHECK(play->file.filename() == "Single_01.sze");
    const auto view = anno::app::parse_args({"--view", "x.sze"});
    REQUIRE(view);
    CHECK_FALSE(view->play);
    const auto fast = anno::app::parse_args({"--play", "x.sze", "--speed", "200"});
    REQUIRE(fast);
    CHECK(fast->play_speed == 200);
    CHECK_FALSE(anno::app::parse_args({"--play", "x.sze", "--speed", "75"}));
}

TEST_CASE("play component: all original islands are the ones the sim placed" *
          doctest::test_suite("heavy")) {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const auto files = anno::test::files_with_ext(*dir / "Scenes", "sze");
    if (files.empty()) {
        MESSAGE("skipping: no scenario files");
        return;
    }
    bool any_link = false;
    // ANNO_TEST_PROGRESS=1: one stderr line per scenario with the elapsed time, to tell a slow
    // corpus (each scenario costs its own seconds, more under a sanitizer) from a stuck one
    // (W4-WIN-CLOSE C3; nothing is asserted on it).
    const bool progress = std::getenv("ANNO_TEST_PROGRESS") != nullptr;
    const auto started = std::chrono::steady_clock::now();
    std::size_t done = 0;
    for (const fs::path& file : files) {
        const std::string label = fs::relative(file, *dir / "Scenes").generic_string();
        auto opened = load_scene_component(*dir, file);
        if (!opened) {
            const std::string err = opened.error();
            REQUIRE_MESSAGE(false, label << ": " << err);
        }
        bool file_link = false;
        for (const auto& island : opened.value().islands) {
            file_link = file_link || island.template_key != "embedded";
        }
        any_link = any_link || file_link;
        const auto buildings = anno::app::play_buildings(opened.value().world);
        auto objects = objects_of(opened.value().world, buildings);
        auto scene = anno::app::load_scene(*dir, file, opened.value().links, &objects);
        if (!scene) {
            const std::string err = scene.error();
            REQUIRE_MESSAGE(false, label << ": " << err);
        }
        if (file_link) {
            const bool noted = std::any_of(
                scene.value().notes.begin(), scene.value().notes.end(), [](const std::string& n) {
                    return n.find("templates the sim placed") != std::string::npos;
                });
            CHECK_MESSAGE(noted, label);
        }
        expect_play_islands(label, scene.value(), opened.value().islands);
        if (progress) {
            std::fprintf(
                stderr, "[progress] play islands %zu/%zu %s %.1f s\n", ++done, files.size(),
                label.c_str(),
                std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
        }
    }
    CHECK(any_link);
    MESSAGE(files.size() << " scenarios");
}

TEST_CASE("play: lan5 islands are the ones the sim placed") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path path =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        const std::string shown = path.string();
        REQUIRE_MESSAGE(false, "cannot read " << shown);
    }
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    auto parsed = anno::formats::fixed_map::parse(bytes);
    if (!parsed) {
        const std::string err = parsed.error().message;
        REQUIRE_MESSAGE(false, path.filename().string() << ": " << err);
    }
    const auto registry =
        anno::sim_load::load_original_registry(*dir, anno::sim_load::FigureEntries::Required);
    REQUIRE_MESSAGE(registry.types, registry.error);
    auto loaded = anno::sim_load::load_fixed_map(
        parsed.value(),
        std::vector<anno::sim::Seat>{anno::sim::Seat{anno::sim::SeatKind::Human, "P0", 0, 0},
                                     anno::sim::Seat{anno::sim::SeatKind::Human, "P1", 1, 0}},
        *dir, *registry.types, {});
    if (!loaded) {
        const std::string err = loaded.error();
        REQUIRE_MESSAGE(false, err);
    }
    auto created = anno::sim::World::create(loaded.value().spec, registry.types);
    if (!created) {
        const std::string err = created.error();
        REQUIRE_MESSAGE(false, err);
    }

    const anno::sim_load::IslandTemplates templates = anno::sim_load::scan_island_templates(*dir);
    std::map<std::string, std::size_t> by_name;
    for (std::size_t i = 0; i < templates.summaries.size(); ++i) {
        by_name.emplace(templates.summaries[i].name, i);
    }
    std::vector<anno::app::PlacedIsland> placed;
    std::map<std::uint32_t, std::string> key_by_slot;
    for (const anno::sim::IslandLinkSpec& link : loaded.value().links) {
        const auto found = by_name.find(upper_copy(link.path));
        REQUIRE_MESSAGE(found != by_name.end(), link.path);
        anno::app::PlacedIsland item;
        item.number = link.number;
        item.x = static_cast<std::int32_t>(link.x);
        item.y = static_cast<std::int32_t>(link.y);
        item.file = templates.files[found->second];
        placed.push_back(std::move(item));
        key_by_slot.emplace(link.number & 0xFFFFu, link.path);
    }
    auto scene = anno::app::load_placed_scene(*dir, "lan5", placed, nullptr);
    if (!scene) {
        const std::string err = scene.error();
        REQUIRE_MESSAGE(false, err);
    }

    std::vector<anno::app::PlayIsland> sim_islands;
    for (const auto& island : created.value().islands()) {
        if (!island) {
            continue;
        }
        anno::app::PlayIsland row;
        row.slot = island->index.v;
        row.x = island->rect().x0;
        row.y = island->rect().y0;
        row.w = island->rect().w;
        row.h = island->rect().h;
        const auto key = key_by_slot.find(row.slot);
        row.template_key = key == key_by_slot.end() ? "embedded" : key->second;
        sim_islands.push_back(std::move(row));
    }
    expect_play_islands("lan5", scene.value(), sim_islands);
    CHECK_FALSE(sim_islands.empty());
}

TEST_CASE("play: without --rules, and with --rules original, each start keeps the old rules "
          "(PLAY-LIVE-1a Proof 1)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path lan5 =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    const fs::path trade = *dir / "Scenes/Tutorial/02Trade01.sze";
    REQUIRE(fs::exists(trade));
    // The reference every start's World::create got before this packet: sim::Rules{}, built the
    // old way, not a digest this packet's own code printed.
    const anno::sim::Rules expected;
    for (const fs::path& file : {lan5, trade}) {
        anno::app::FixedPlayOptions fixed; // rules defaults to {}: no --rules at all
        auto implicit_original = anno::app::load_play(*dir, file, fixed);
        REQUIRE_MESSAGE(implicit_original.ok(), file.filename().string()
                                                    << ": " << implicit_original.error());
        CHECK(implicit_original.value().world.rules().digest() == expected.digest());
        fixed.rules = anno::app::apply_rules_profile({}, anno::app::RulesProfile::Original);
        auto explicit_original = anno::app::load_play(*dir, file, fixed);
        REQUIRE(explicit_original.ok());
        CHECK(explicit_original.value().world.rules().digest() == expected.digest());
    }
}

TEST_CASE("play: --rules living is each start's own rules with exactly house_updates and "
          "city_booking set (PLAY-LIVE-1a Proof 2)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path lan5 =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    const fs::path trade = *dir / "Scenes/Tutorial/02Trade01.sze";
    REQUIRE(fs::exists(trade));
    // The expected whole struct: the start's own rules ({} for --play) with exactly these two
    // fields set, built independently of apply_rules_profile.
    anno::sim::Rules expected;
    expected.house_updates = true;
    expected.city_booking = true;
    for (const fs::path& file : {lan5, trade}) {
        anno::app::FixedPlayOptions fixed;
        fixed.rules = anno::app::apply_rules_profile({}, anno::app::RulesProfile::Living);
        CHECK(fixed.rules.house_updates);
        CHECK(fixed.rules.city_booking);
        auto living = anno::app::load_play(*dir, file, fixed);
        REQUIRE_MESSAGE(living.ok(), file.filename().string() << ": " << living.error());
        CHECK(living.value().world.rules().house_updates);
        CHECK(living.value().world.rules().city_booking);
        CHECK(living.value().world.rules().digest() == expected.digest());
    }
}

namespace {

/// Per-house (type, residents_64), keyed by (island slot, city number, x, y): a snapshot to
/// diff before/after stepping, for PLAY-LIVE-1a Proof 4.
std::map<std::tuple<std::uint32_t, std::uint32_t, std::int32_t, std::int32_t>,
         std::pair<std::uint32_t, std::int32_t>>
house_snapshot(const anno::sim::World& world) {
    std::map<std::tuple<std::uint32_t, std::uint32_t, std::int32_t, std::int32_t>,
             std::pair<std::uint32_t, std::int32_t>>
        out;
    const auto& islands = world.islands();
    for (std::size_t i = 0; i < islands.size(); ++i) {
        if (!islands[i]) {
            continue;
        }
        for (const std::optional<anno::sim::City>& city : islands[i]->cities) {
            if (!city) {
                continue;
            }
            for (const anno::sim::BuildingList& list : city->index.lists) {
                for (const std::optional<anno::sim::Building>& building : list.slots) {
                    if (!building) {
                        continue;
                    }
                    const auto* house = std::get_if<anno::sim::House>(&building->payload);
                    if (house == nullptr) {
                        continue;
                    }
                    out[{static_cast<std::uint32_t>(i), city->number.v, building->x, building->y}] =
                        {building->type.v, house->residents_64};
                }
            }
        }
    }
    return out;
}

/// Every CityAccounts field summed over every city: 0 exactly when nothing has been booked.
std::uint64_t accounts_total(const anno::sim::World& world) {
    std::uint64_t total = 0;
    for (const auto& island : world.islands()) {
        if (!island) {
            continue;
        }
        for (const std::optional<anno::sim::City>& city : island->cities) {
            if (!city) {
                continue;
            }
            total += city->accounts.sales + city->accounts.trade_sales +
                     city->accounts.trade_purchases + city->accounts.civil_cost +
                     city->accounts.military_cost;
        }
    }
    return total;
}

} // namespace

TEST_CASE("play: a living town grows and books, the original town does not (PLAY-LIVE-1a Proof "
          "4)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = *dir / "Scenes/Tutorial/02Trade01.sze";
    REQUIRE(fs::exists(file));
    // 3000 turns at 100 ms game time per turn (play_test.cpp's own "turn cost" convention,
    // Timing{}.mp_steps_per_turn steps of mp_step_real_ms each) is 5 game-minutes.
    constexpr int kTurns = 3000;
    constexpr std::uint32_t kStepMs = 10;
    const auto step_world = [&](anno::sim::World& world) {
        anno::sim::Turn turn;
        turn.step_ms = kStepMs;
        for (int i = 0; i < kTurns; ++i) {
            turn.index = static_cast<std::uint64_t>(i);
            const std::string err =
                anno::sim::run_turn(world, nullptr, turn, anno::sim::Timing{}.mp_steps_per_turn);
            REQUIRE_MESSAGE(err.empty(), err);
        }
    };
    {
        anno::app::FixedPlayOptions fixed;
        fixed.rules = anno::app::apply_rules_profile({}, anno::app::RulesProfile::Living);
        auto opened = anno::app::load_play(*dir, file, fixed);
        REQUIRE_MESSAGE(opened.ok(), opened.error());
        anno::sim::World& world = opened.value().world;
        const auto before_houses = house_snapshot(world);
        const auto before_accounts = accounts_total(world);
        step_world(world);
        const auto after_houses = house_snapshot(world);
        std::size_t changed = 0;
        for (const auto& [key, before] : before_houses) {
            const auto it = after_houses.find(key);
            if (it != after_houses.end() && it->second != before) {
                ++changed;
            }
        }
        MESSAGE("living, " << kTurns << " turns: " << changed << "/" << before_houses.size()
                           << " houses changed, accounts total " << before_accounts << " -> "
                           << accounts_total(world));
        CHECK(changed > 0);
        CHECK(accounts_total(world) > before_accounts);
    }
    {
        anno::app::FixedPlayOptions fixed; // original: rules{}
        auto opened = anno::app::load_play(*dir, file, fixed);
        REQUIRE_MESSAGE(opened.ok(), opened.error());
        anno::sim::World& world = opened.value().world;
        const auto before_houses = house_snapshot(world);
        const auto before_accounts = accounts_total(world);
        step_world(world);
        const auto after_houses = house_snapshot(world);
        std::size_t changed = 0;
        for (const auto& [key, before] : before_houses) {
            const auto it = after_houses.find(key);
            if (it != after_houses.end() && it->second != before) {
                ++changed;
            }
        }
        MESSAGE("original, " << kTurns << " turns: " << changed << " houses changed, accounts "
                             << before_accounts << " -> " << accounts_total(world));
        CHECK(changed == 0);
        CHECK(accounts_total(world) == before_accounts);
    }
}

TEST_CASE("play: ms per 100 ms turn, original vs living, measured (PLAY-LIVE-1a Do item 6, "
          "opt-in measure)") {
    // Review F1/F2: asserts nothing (it reports timing, not a pass/fail condition) and took 61 s
    // in the WSL app lane; opt-in like the project's other measurements (founding_assets_test.cpp,
    // iron_chain_test.cpp), not run by default.
    if (std::getenv("ANNO_PLAY_LIVE_TIMING") == nullptr) {
        MESSAGE("skipping: opt-in measurement; set ANNO_PLAY_LIVE_TIMING=1");
        return;
    }
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path lan5 =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    const fs::path trade = *dir / "Scenes/Tutorial/02Trade01.sze";
    REQUIRE(fs::exists(trade));
    constexpr int kTurns = 1000;
    const auto measure = [&](const std::string& label, const fs::path& file,
                             anno::app::RulesProfile profile) {
        anno::app::FixedPlayOptions fixed;
        fixed.rules = anno::app::apply_rules_profile({}, profile);
        auto opened = anno::app::load_play(*dir, file, fixed);
        REQUIRE_MESSAGE(opened.ok(), opened.error());
        anno::app::PlayRunner runner(std::move(opened.value().world));
        REQUIRE(runner.step_ms() == 10);
        std::vector<double> ms;
        ms.reserve(kTurns);
        for (int i = 0; i < kTurns; ++i) {
            const auto t0 = std::chrono::steady_clock::now();
            runner.run_n(1);
            ms.push_back(
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
                    .count());
        }
        std::sort(ms.begin(), ms.end());
        const auto at = [&](std::size_t numer, std::size_t denom) {
            std::size_t i = (ms.size() * numer + denom - 1) / denom;
            if (i == 0) {
                i = 1;
            }
            return ms[std::min(ms.size(), i) - 1];
        };
        MESSAGE(label << ", " << kTurns << " turns: p50 " << at(1, 2) << " ms, p95 " << at(95, 100)
                      << " ms");
    };
    measure("fixed map, original", lan5, anno::app::RulesProfile::Original);
    measure("fixed map, living", lan5, anno::app::RulesProfile::Living);
    measure("02Trade01.sze, original", trade, anno::app::RulesProfile::Original);
    measure("02Trade01.sze, living", trade, anno::app::RulesProfile::Living);
}

TEST_CASE("play: runner turns match run_turn and ignore the wall clock") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = supported_endless(*dir);
    if (!fs::exists(file)) {
        MESSAGE("skipping: endless01.sze is not in this game directory");
        return;
    }
    auto through = anno::app::load_play(*dir, file);
    auto direct = anno::app::load_play(*dir, file);
    REQUIRE(through);
    REQUIRE(direct);
    anno::app::PlayRunner runner(std::move(through.value().world));
    CHECK(runner.step_ms() == 10);
    constexpr std::uint32_t kTurns = 3;
    runner.run_n(kTurns);
    anno::sim::Turn turn;
    turn.step_ms = runner.step_ms();
    for (std::uint32_t i = 0; i < kTurns; ++i) {
        turn.index = i;
        anno::sim::run_turn(direct.value().world, nullptr, turn,
                            anno::sim::Timing{}.mp_steps_per_turn);
    }
    CHECK(runner.state_hash() == direct.value().world.state_hash());
    CHECK(runner.snapshot()->game_ms > 0);
    CHECK_FALSE(runner.snapshot()->paused);

    auto delayed = anno::app::load_play(*dir, file);
    auto plain = anno::app::load_play(*dir, file);
    REQUIRE(delayed);
    REQUIRE(plain);
    anno::app::PlayRunner slow(std::move(delayed.value().world));
    slow.set_turn_delay(std::chrono::milliseconds(40));
    slow.run_n(1);
    anno::sim::Turn one;
    one.step_ms = slow.step_ms();
    anno::sim::run_turn(plain.value().world, nullptr, one, anno::sim::Timing{}.mp_steps_per_turn);
    CHECK(slow.state_hash() == plain.value().world.state_hash());

    auto double_speed = anno::app::load_play(*dir, file);
    REQUIRE(double_speed);
    anno::app::PlayRunner fast(std::move(double_speed.value().world), 200);
    CHECK(fast.step_ms() == 20);
}

TEST_CASE("play: a slow turn does not block a frame reading the snapshot") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = supported_endless(*dir);
    if (!fs::exists(file)) {
        MESSAGE("skipping: endless01.sze is not in this game directory");
        return;
    }
    auto opened = anno::app::load_play(*dir, file);
    REQUIRE(opened);
    anno::app::PlayRunner runner(std::move(opened.value().world));
    runner.set_turn_delay(std::chrono::milliseconds(1500));
    runner.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const auto started = std::chrono::steady_clock::now();
    const auto snap = runner.snapshot();
    const auto title = runner.title_line();
    const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started);
    runner.stop();
    CHECK(waited.count() < 50);
    REQUIRE(snap);
    CHECK(snap->tick == 0);
    CHECK(title.find("tick 0") != std::string::npos);
}

TEST_CASE("play component: demolish before the scene drops that building") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = *dir / "Scenes/Tutorial/02Trade01.sze";
    REQUIRE(fs::exists(file));
    auto kept = load_scene_component(*dir, file);
    auto edited = load_scene_component(*dir, file);
    REQUIRE(kept);
    REQUIRE(edited);
    const anno::app::PlayIsland* origin = nullptr;
    anno::app::SceneBuilding target{};
    bool demolished = false;
    std::string last_reject;
    std::size_t city_count = 0;
    std::size_t building_count = 0;
    const auto& islands = edited.value().world.islands();
    for (std::size_t i = 0; i < islands.size() && !demolished; ++i) {
        if (!islands[i]) {
            continue;
        }
        for (const std::optional<anno::sim::City>& city : islands[i]->cities) {
            if (!city || demolished) {
                continue;
            }
            ++city_count;
            for (const anno::sim::BuildingList& list : city->index.lists) {
                for (const std::optional<anno::sim::Building>& building : list.slots) {
                    if (!building) {
                        continue;
                    }
                    ++building_count;
                    anno::sim::Command cmd;
                    cmd.issuer = city->owner;
                    cmd.body = anno::sim::DemolishCmd{
                        anno::sim::CityRef{anno::sim::IslandId{static_cast<std::uint32_t>(i)},
                                           city->number},
                        {anno::sim::TileXY{building->x, building->y}}};
                    const auto target_x = building->x;
                    const auto target_y = building->y;
                    const auto target_type = building->type;
                    const anno::sim::ApplyResult applied = edited.value().world.apply(cmd);
                    if (!applied.ok()) {
                        last_reject = std::string(anno::sim::reject_name(applied.status));
                        continue;
                    }
                    const std::int32_t local_x = target_x - islands[i]->tiles.x0();
                    const std::int32_t local_y = target_y - islands[i]->tiles.y0();
                    target.island = static_cast<std::uint32_t>(i);
                    target.type = static_cast<std::uint16_t>(target_type.v);
                    target.x = static_cast<std::uint16_t>(local_x);
                    target.y = static_cast<std::uint16_t>(local_y);
                    demolished = true;
                    break;
                }
                if (demolished) {
                    break;
                }
            }
        }
    }
    REQUIRE_MESSAGE(demolished, "cities " << city_count << " buildings " << building_count
                                          << " reject " << last_reject);
    for (const auto& island : edited.value().islands) {
        if (island.slot == target.island) {
            origin = &island;
        }
    }
    REQUIRE(origin != nullptr);
    const auto after = anno::app::play_buildings(edited.value().world);
    const auto still =
        std::find_if(after.begin(), after.end(), [&](const anno::app::SceneBuilding& b) {
            return b.island == target.island && b.type == target.type && b.x == target.x &&
                   b.y == target.y;
        });
    CHECK(still == after.end());

    const auto kept_buildings = anno::app::play_buildings(kept.value().world);
    auto kept_objects = objects_of(kept.value().world, kept_buildings);
    auto edited_buildings = anno::app::play_buildings(edited.value().world);
    auto edited_objects = objects_of(edited.value().world, edited_buildings);
    auto kept_scene = anno::app::load_scene(*dir, file, kept.value().links, &kept_objects);
    auto edited_scene = anno::app::load_scene(*dir, file, edited.value().links, &edited_objects);
    REQUIRE(kept_scene);
    REQUIRE(edited_scene);
    const bool listed =
        std::any_of(edited_scene.value().omitted.begin(), edited_scene.value().omitted.end(),
                    [&](const anno::app::OmittedObject& o) {
                        return o.island == target.island && o.type == target.type &&
                               o.x == target.x && o.y == target.y;
                    });
    REQUIRE_MESSAGE(listed, "target island " << target.island << " type " << target.type << " at "
                                             << target.x << "," << target.y << " omitted "
                                             << edited_scene.value().omitted.size());

    const auto [ax, ay] = anno::render::tile_top(origin->x + target.x, origin->y + target.y, 2);
    const anno::render::Rect box{ax - 96, ay - 48, 220, 180};
    anno::render::Layers layers = anno::render::Layers::all();
    const auto [kept_px, kept_stats] = kept_scene.value().scene->render(box, 2, layers);
    const auto [edited_px, edited_stats] = edited_scene.value().scene->render(box, 2, layers);
    (void)kept_stats;
    (void)edited_stats;
    REQUIRE(kept_px.pixels.size() == edited_px.pixels.size());
    CHECK(kept_px.pixels != edited_px.pixels);
}

namespace {

bool screen_in(const anno::render::Rect& r, int x, int y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

/// Pixels of `play` that differ from `view` and sit outside the omitted-object
/// boxes. Equal canvases return 0 without a scan.
std::size_t diffs_outside(const anno::render::Canvas& play, const anno::render::Canvas& view,
                          const anno::render::Rect& rect,
                          const std::vector<anno::render::Rect>& boxes) {
    if (play.pixels == view.pixels) {
        return 0;
    }
    std::size_t outside = 0;
    for (std::size_t p = 0; p < play.pixels.size(); p += 4) {
        if (std::memcmp(play.pixels.data() + p, view.pixels.data() + p, 4) == 0) {
            continue;
        }
        const int x = rect.x + static_cast<int>((p / 4) % play.width);
        const int y = rect.y + static_cast<int>((p / 4) / play.width);
        const bool inside =
            std::any_of(boxes.begin(), boxes.end(),
                        [&](const anno::render::Rect& b) { return screen_in(b, x, y); });
        if (!inside) {
            ++outside;
        }
    }
    return outside;
}

} // namespace

TEST_CASE("play component: tick 0 matches the viewer except objects the sim did not place" *
          doctest::test_suite("heavy")) {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const auto files = anno::test::files_with_ext(*dir / "Scenes" / "0200Single", "sze");
    // The ten campaign scenarios. A short directory is a missing install, not a pass.
    REQUIRE(files.size() == 10);
    // One window is 512² RGBA, 1 MiB. A full 0200Single frame is far larger, which
    // is why the previous check kept a 640×360 corner. Test bound only: the windows
    // tile each island, so raising this constant compares the same pixels in fewer
    // pieces.
    constexpr int kWin = 512;
    anno::render::Layers layers = anno::render::Layers::all();
    std::size_t windows = 0;
    std::size_t building_count = 0;
    for (const fs::path& file : files) {
        auto play = load_scene_component(*dir, file);
        REQUIRE(play);
        const auto buildings = anno::app::play_buildings(play.value().world);
        auto objects = objects_of(play.value().world, buildings);
        auto played = anno::app::load_scene(*dir, file, play.value().links, &objects);
        auto viewed = anno::app::load_scene(*dir, file);
        REQUIRE(played);
        REQUIRE(viewed);
        const auto& scene = *played.value().scene;
        const auto& layout = scene.layouts[2];
        REQUIRE(layout.size() == scene.islands.size());
        std::vector<anno::render::Rect> boxes;
        for (const auto& o : played.value().omitted) {
            const auto [ax, ay] = anno::render::tile_top(static_cast<int>(o.origin_x) + o.x,
                                                         static_cast<int>(o.origin_y) + o.y, 2);
            boxes.push_back({ax - 160, ay - 80, 360, 280});
        }
        std::vector<anno::render::Rect> compared;
        auto compare_window = [&](anno::render::Rect rect) {
            if (rect.w <= 0 || rect.h <= 0) {
                return;
            }
            const auto [play_px, play_st] = scene.render(rect, 2, layers);
            const auto [view_px, view_st] = viewed.value().scene->render(rect, 2, layers);
            (void)play_st;
            (void)view_st;
            REQUIRE(play_px.pixels.size() == view_px.pixels.size());
            const std::size_t outside = diffs_outside(play_px, view_px, rect, boxes);
            CHECK_MESSAGE(outside == 0, file.filename().string()
                                            << " " << outside
                                            << " pixels outside omitted objects at " << rect.x
                                            << "," << rect.y);
            compared.push_back(rect);
            ++windows;
        };
        auto tile = [&](const anno::render::Rect& area) {
            for (int y = area.y; y < area.y + area.h; y += kWin) {
                for (int x = area.x; x < area.x + area.w; x += kWin) {
                    const int w = std::min(kWin, area.x + area.w - x);
                    const int h = std::min(kWin, area.y + area.h - y);
                    compare_window({x, y, w, h});
                }
            }
        };
        for (const anno::render::Placement& place : layout) {
            CHECK(place.bounds.w > 0);
            CHECK(place.bounds.h > 0);
            tile(place.bounds);
        }
        auto covered = [&](int x, int y) {
            return std::any_of(compared.begin(), compared.end(),
                               [&](const anno::render::Rect& r) { return screen_in(r, x, y); });
        };
        for (const anno::app::SceneBuilding& b : buildings) {
            ++building_count;
            const auto host =
                std::find_if(scene.islands.begin(), scene.islands.end(), [&](const auto& island) {
                    return (island.number & 0xFFFFu) == b.island;
                });
            REQUIRE_MESSAGE(host != scene.islands.end(), file.filename().string()
                                                             << " building island " << b.island);
            const auto [sx, sy] = anno::render::tile_top(static_cast<int>(host->x) + b.x,
                                                         static_cast<int>(host->y) + b.y, 2);
            if (!covered(sx, sy)) {
                compare_window({sx - kWin / 2, sy - kWin / 2, kWin, kWin});
            }
            CHECK_MESSAGE(covered(sx, sy), file.filename().string()
                                               << " building " << b.type << " at " << sx << ","
                                               << sy << " is outside the compared windows");
        }
        for (const anno::app::OmittedObject& o : played.value().omitted) {
            const auto [sx, sy] = anno::render::tile_top(static_cast<int>(o.origin_x) + o.x,
                                                         static_cast<int>(o.origin_y) + o.y, 2);
            if (!covered(sx, sy)) {
                compare_window({sx - kWin / 2, sy - kWin / 2, kWin, kWin});
            }
            CHECK_MESSAGE(covered(sx, sy), file.filename().string()
                                               << " omitted " << o.type << " at " << sx << "," << sy
                                               << " is outside the compared windows");
        }
    }
    CHECK(windows > 0);
    CHECK(building_count > 0);
    MESSAGE(files.size() << " scenarios, " << windows << " windows, " << building_count
                         << " buildings");
}

std::vector<std::uint8_t> prod2_bytes(const anno::render::Scene& scene) {
    std::vector<std::uint8_t> out;
    for (const auto& island : scene.islands) {
        for (const auto& rec : island.records) {
            if (rec.name() != "PROD2") {
                continue;
            }
            const auto payload = rec.payload;
            out.insert(out.end(), payload.begin(), payload.end());
        }
    }
    return out;
}

TEST_CASE("play: an id that does not fit PROD2 is refused") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = *dir / "Scenes" / "0200Single" / "Single_01.sze";
    if (!fs::exists(file)) {
        MESSAGE("skipping: Single_01.sze is not in this game directory");
        return;
    }
    auto plain = anno::app::load_scene(*dir, file);
    REQUIRE(plain);
    REQUIRE_FALSE(plain.value().scene->islands.empty());
    const auto& host = plain.value().scene->islands.front();
    REQUIRE(host.width >= 2);
    REQUIRE(host.height >= 2);
    REQUIRE(host.number <= 0xFFFF);

    // 0x10000 masked to 16 bits is 0. The scene must keep the full id in the note
    // and leave the PROD2 records unchanged.
    anno::app::SceneBuilding wide;
    wide.island = host.number;
    wide.type = 0x10000;
    wide.x = 1;
    wide.y = 1;
    std::vector<anno::app::SceneBuilding> buildings{wide};
    anno::app::SceneObjects objects;
    objects.is_building = [](std::uint16_t) { return false; };
    objects.buildings = buildings;
    auto played = anno::app::load_scene(*dir, file, {}, &objects);
    REQUIRE(played);
    const auto id_noted = std::any_of(
        played.value().notes.begin(), played.value().notes.end(), [](const std::string& note) {
            return note.find("Anlagen id 65536") != std::string::npos &&
                   note.find("does not fit a PROD2 item") != std::string::npos;
        });
    CHECK(id_noted);
    CHECK(prod2_bytes(*played.value().scene) == prod2_bytes(*plain.value().scene));

    const anno::sim_load::IslandTemplates templates = anno::sim_load::scan_island_templates(*dir);
    REQUIRE_FALSE(templates.files.empty());
    anno::app::PlacedIsland item;
    item.number = 0x10000;
    item.x = 100;
    item.y = 100;
    item.file = templates.files.front();
    const std::vector<anno::app::PlacedIsland> placed_islands{item};
    auto base = anno::app::load_placed_scene(*dir, "wide-island", placed_islands, nullptr);
    REQUIRE(base);
    REQUIRE_FALSE(base.value().scene->islands.empty());
    REQUIRE(base.value().scene->islands.front().width >= 2);
    REQUIRE(base.value().scene->islands.front().height >= 2);
    anno::app::SceneBuilding on_slot_zero;
    on_slot_zero.island = 0;
    on_slot_zero.type = 1;
    on_slot_zero.x = 1;
    on_slot_zero.y = 1;
    buildings = {on_slot_zero};
    objects.buildings = buildings;
    auto wide_island = anno::app::load_placed_scene(*dir, "wide-island", placed_islands, &objects);
    REQUIRE(wide_island);
    const auto number_noted =
        std::any_of(wide_island.value().notes.begin(), wide_island.value().notes.end(),
                    [](const std::string& note) {
                        return note.find("island number 65536") != std::string::npos &&
                               note.find("does not fit a PROD2 item") != std::string::npos;
                    });
    CHECK(number_noted);
    CHECK(prod2_bytes(*wide_island.value().scene) == prod2_bytes(*base.value().scene));
}

/// Virtual clock. `sleep_until` and `sleep_for` both wake `overshoot` late, which
/// is the Windows timer missing a short sleep. Absolute deadlines absorb that;
/// a sleep aimed at now + period accumulates it. Sleeps are counted so the test
/// can release one and wait for the next without missing a fast thread.
class ManualClock final : public anno::app::PlaySchedule {
  public:
    explicit ManualClock(std::chrono::milliseconds overshoot) : overshoot_(overshoot) {}

    time_point now() const override {
        std::lock_guard lock(mu_);
        return cur_;
    }

    void sleep_until(time_point deadline) override { block(deadline); }

    void sleep_for(duration d) override {
        time_point target;
        {
            std::lock_guard lock(mu_);
            target = cur_ + d;
        }
        block(target);
    }

    void wake() override {
        std::lock_guard lock(mu_);
        abort_ = true;
        cv_.notify_all();
    }

    [[nodiscard]] bool wait_until_sleeping(std::chrono::milliseconds budget) {
        std::unique_lock lock(mu_);
        return cv_.wait_for(lock, budget, [&] { return entered_ > released_ || abort_; });
    }

    /// Lets the sim thread leave its current sleep, then waits until it blocks
    /// in the next one. Returns false on abort or timeout.
    [[nodiscard]] bool release_and_wait(std::chrono::milliseconds budget) {
        std::unique_lock lock(mu_);
        if (entered_ <= released_ &&
            !cv_.wait_for(lock, budget, [&] { return entered_ > released_ || abort_; })) {
            return false;
        }
        if (abort_) {
            return false;
        }
        const auto generation = entered_;
        released_ = generation;
        cv_.notify_all();
        if (!cv_.wait_for(lock, budget, [&] { return completed_ >= generation || abort_; })) {
            return false;
        }
        if (abort_) {
            return false;
        }
        return cv_.wait_for(lock, budget, [&] { return entered_ > generation || abort_; });
    }

    [[nodiscard]] std::int64_t millis() const {
        std::lock_guard lock(mu_);
        return std::chrono::duration_cast<std::chrono::milliseconds>(cur_.time_since_epoch())
            .count();
    }

  private:
    void block(time_point target) {
        std::unique_lock lock(mu_);
        if (abort_) {
            return;
        }
        const auto generation = ++entered_;
        cv_.notify_all();
        cv_.wait(lock, [&] { return released_ >= generation || abort_; });
        if (!abort_) {
            if (cur_ < target) {
                cur_ = target;
            }
            cur_ += overshoot_;
        }
        completed_ = generation;
        cv_.notify_all();
    }

    mutable std::mutex mu_;
    std::condition_variable cv_;
    time_point cur_{};
    duration overshoot_{};
    std::uint64_t entered_ = 0;
    std::uint64_t released_ = 0;
    std::uint64_t completed_ = 0;
    bool abort_ = false;
};

anno::sim::World empty_world() {
    auto made =
        anno::sim::World::create(anno::sim::ScenarioSpec{}, anno::sim::TypeRegistry::empty());
    REQUIRE(made);
    return std::move(made).value();
}

TEST_CASE("play: absolute deadlines do not accumulate sleep overshoot") {
    // 5 ms is the size of the drift the orchestrator measured (~4.7 ms/turn).
    constexpr int kOvershootMs = 5;
    constexpr std::uint64_t kEarlyTurn = 100;
    constexpr std::uint64_t kLateTurn = 600;
    const auto period = static_cast<std::uint64_t>(anno::sim::Timing{}.mp_turn_real_ms);
    const auto budget = std::chrono::seconds(2);
    for (const unsigned speed : {50u, 100u, 200u}) {
        ManualClock clock{std::chrono::milliseconds(kOvershootMs)};
        anno::app::PlayRunner runner(empty_world(), speed, &clock);
        const auto per_turn = static_cast<std::uint64_t>(runner.step_ms()) *
                              static_cast<std::uint64_t>(anno::sim::Timing{}.mp_steps_per_turn);
        REQUIRE(per_turn > 0);
        runner.start();
        REQUIRE_MESSAGE(clock.wait_until_sleeping(budget), "speed " << speed << " never slept");
        auto turns_of = [&] { return runner.snapshot()->game_ms / per_turn; };
        auto lateness = [&](std::uint64_t turns) {
            const auto scheduled = (turns - 1) * period;
            const auto stamp = clock.millis();
            if (stamp <= 0) {
                return std::uint64_t{0};
            }
            const auto real = static_cast<std::uint64_t>(stamp);
            return real > scheduled ? real - scheduled : std::uint64_t{0};
        };
        std::uint64_t seen = turns_of();
        std::uint64_t max_late = seen == 0 ? 0 : lateness(seen);
        struct Mark {
            bool set = false;
            std::uint64_t real = 0;
            std::uint64_t game = 0;
        };
        Mark early;
        Mark late;
        auto note = [&](std::uint64_t turns) {
            const auto game = runner.snapshot()->game_ms;
            const auto stamp = clock.millis();
            const auto real = stamp > 0 ? static_cast<std::uint64_t>(stamp) : std::uint64_t{0};
            if (!early.set && turns >= kEarlyTurn) {
                early = {true, real, game};
            }
            if (!late.set && turns >= kLateTurn) {
                late = {true, real, game};
            }
        };
        note(seen);
        int pumps = 0;
        while (seen < kLateTurn) {
            REQUIRE_MESSAGE(clock.release_and_wait(budget), "speed " << speed << " stalled");
            const auto now_turns = turns_of();
            if (now_turns != seen) {
                seen = now_turns;
                max_late = std::max(max_late, lateness(seen));
                note(seen);
            }
            REQUIRE_MESSAGE(++pumps < 20000, "speed " << speed << " did not reach " << kLateTurn
                                                      << " turns (" << seen << ")");
        }
        const auto snap = runner.snapshot();
        CHECK_MESSAGE(max_late <= static_cast<std::uint64_t>(kOvershootMs),
                      "speed " << speed << " lateness " << max_late << " ms");
        CHECK_MESSAGE(snap->behind_ms == 0, "speed " << speed << " behind " << snap->behind_ms);
        REQUIRE(early.set);
        REQUIRE(late.set);
        REQUIRE(late.real > early.real);
        const auto delta_game = late.game - early.game;
        const auto delta_real = late.real - early.real;
        const auto lhs = delta_game * period;
        const auto rhs = per_turn * delta_real;
        const auto diff = lhs > rhs ? lhs - rhs : rhs - lhs;
        // 0.5 % of the expected game/real ratio: |got - want| / want <= 1/200.
        CHECK_MESSAGE(diff * 200 <= rhs,
                      "speed " << speed << " game " << delta_game << " real " << delta_real);
        runner.stop();
    }
}

TEST_CASE("play: a late sim catches up at most five turns") {
    ManualClock clock{std::chrono::milliseconds(0)};
    anno::app::PlayRunner runner(empty_world(), 100, &clock);
    CHECK(runner.catchup_turns() == 5);
    runner.set_catchup_turns(5);
    runner.set_turn_delay(std::chrono::milliseconds(1000));
    runner.start();
    const auto budget = std::chrono::seconds(2);
    int pumps = 0;
    while (runner.snapshot()->behind_ms == 0) {
        REQUIRE_MESSAGE(clock.wait_until_sleeping(budget), "never slept");
        REQUIRE_MESSAGE(clock.release_and_wait(budget), "stalled");
        REQUIRE_MESSAGE(++pumps < 10000, "behind_ms stayed 0 after " << pumps << " sleeps, game "
                                                                     << runner.snapshot()->game_ms);
    }
    const auto snap = runner.snapshot();
    const auto per_turn = static_cast<std::uint64_t>(runner.step_ms()) *
                          static_cast<std::uint64_t>(anno::sim::Timing{}.mp_steps_per_turn);
    CHECK(snap->game_ms == 5 * per_turn);
    // Five 1000 ms turns end at t = 5000. The first deadline strictly after
    // that is index 51. Slots 5..50 were not run.
    const auto period = static_cast<std::uint64_t>(anno::sim::Timing{}.mp_turn_real_ms);
    const std::uint64_t ended = 5ull * 1000ull;
    const std::uint64_t next = ended / period + 1;
    CHECK(snap->behind_ms == (next - 5) * period);
    runner.stop();
}

TEST_CASE("play: the sim thread matches run_turn") {
    ManualClock clock{std::chrono::milliseconds(0)};
    auto origin = empty_world();
    anno::sim::World direct = origin;
    const auto before = direct.state_hash();
    anno::app::PlayRunner runner(std::move(origin), 100, &clock);
    constexpr std::uint64_t kTurns = 50;
    const auto per_turn = static_cast<std::uint64_t>(runner.step_ms()) *
                          static_cast<std::uint64_t>(anno::sim::Timing{}.mp_steps_per_turn);
    runner.start();
    const auto budget = std::chrono::seconds(2);
    REQUIRE_MESSAGE(clock.wait_until_sleeping(budget), "never slept");
    int pumps = 0;
    while (runner.snapshot()->game_ms < kTurns * per_turn) {
        REQUIRE_MESSAGE(clock.release_and_wait(budget), "stalled");
        REQUIRE_MESSAGE(++pumps < 5000, "stopped at game " << runner.snapshot()->game_ms);
    }
    runner.stop();
    CHECK(runner.snapshot()->game_ms == kTurns * per_turn);
    anno::sim::Turn turn;
    turn.step_ms = runner.step_ms();
    for (std::uint32_t i = 0; i < kTurns; ++i) {
        turn.index = i;
        anno::sim::run_turn(direct, nullptr, turn, anno::sim::Timing{}.mp_steps_per_turn);
    }
    CHECK(runner.state_hash() != before);
    CHECK(runner.state_hash() == direct.state_hash());
}

TEST_CASE("play: ROAD-GHOST-RCA-1 -- the window's road shape counts the road tiles and a held "
          "commit") {
    // The dirt family as the original numbers it (road_shape_apply_test): straight 2520 (0x4186),
    // corner 2525, cross 2526, T 2527, end 2528 (0x1186); STRASSE 193.
    anno::sim::TypeRegistry::Builder b;
    for (const auto& [id, flags] : std::vector<std::pair<std::uint32_t, std::uint32_t>>{
             {2520, 0x4186}, {2525, 0x1186}, {2526, 0x1186}, {2527, 0x1186}, {2528, 0x1186}}) {
        anno::sim::BuildingType t;
        t.id = anno::sim::TypeId{id};
        t.prodtype = 193;
        t.flags_word = flags;
        t.width = 1;
        t.height = 1;
        t.cost_gold = 5;
        t.head_raw.assign(56, 0);
        t.head_raw[0x30] = 3;
        b.add(t);
    }
    const auto types = b.build().value();
    const auto road = [](std::int32_t x, std::int32_t y) {
        return anno::sim::PlacementWire{anno::sim::TypeId{2520}, x, y, 0, 0, 0};
    };
    anno::app::RoadTilesView view;
    view.shaping = true;
    view.by_island.resize(1);
    const std::vector<anno::sim::PlacementWire> path{road(6, 5)};

    // A road just released and not yet in the copy (west of the drag) joins the drag: the drag's
    // tile is an end cap open to the west (mask 8 -> 2508 + 20, rotation 2), and the held tile is
    // re-laid as an end cap open to the east (mask 2 -> 2528, rotation 0), as the sim will shape
    // it once the released command has run.
    const std::vector<anno::sim::PlacementWire> held{road(5, 5)};
    const auto joined = view.shape(*types, 0, path, held);
    REQUIRE(joined.size() == 2);
    CHECK(joined[0].type.v == 2528);
    CHECK(joined[0].rotation == 2);
    CHECK(joined[1].x == 5);
    CHECK(joined[1].type.v == 2528);
    CHECK(joined[1].rotation == 0);

    // A placed road in the copy (east) and the held one (west): a straight E-W piece.
    view.by_island[0].emplace(anno::sim::TileXY{7, 5}, anno::sim::RoadObject{2520, 0});
    const auto between = view.shape(*types, 0, path, held);
    REQUIRE_FALSE(between.empty());
    CHECK(between[0].type.v == 2520);
    CHECK(between[0].rotation == 0);

    // Not shaping (road_rules off) or another island: the records as they are.
    CHECK(view.shape(*types, 3, path, held) == path);
    view.shaping = false;
    CHECK(view.shape(*types, 0, path, held) == path);
}

TEST_CASE("play: ROAD-GHOST-FLICKER-1 -- a road probe is answered within a poll of the running "
          "loop, not only while paused, and the sim's state is unaffected") {
    ManualClock clock{std::chrono::milliseconds(0)};
    anno::app::PlayRunner runner(empty_world(), 100, &clock);
    runner.start();
    const auto budget = std::chrono::seconds(2);
    REQUIRE_MESSAGE(clock.wait_until_sleeping(budget), "never slept");
    const auto before_hash = runner.state_hash();
    REQUIRE_FALSE(runner.snapshot()->road_probe.has_value());

    const anno::app::RoadPathProbe probe{
        anno::sim::CityRef{}, {anno::sim::PlacementWire{anno::sim::TypeId{1}, 0, 0, 0, 0, 0}}};
    runner.request_road_probe(probe);
    // One poll (one sleep/release cycle), not a whole turn: the running loop answers it before
    // the next sleep, the same function the pause path uses.
    REQUIRE_MESSAGE(clock.release_and_wait(budget), "stalled");
    const auto snap = runner.snapshot();
    REQUIRE(snap->road_probe.has_value());
    CHECK(snap->road_probe->probe == probe);
    // Read-only: the sim's own state (and so every other sim test) is unaffected by answering a
    // road probe from the running loop.
    CHECK(runner.state_hash() == before_hash);
    runner.stop();
}

TEST_CASE("play: ROAD-GHOST-FLICKER-1 -- answering a road probe every poll for N turns changes "
          "nothing the sim computes") {
    constexpr std::uint64_t kTurns = 5;
    const anno::app::RoadPathProbe probe{
        anno::sim::CityRef{}, {anno::sim::PlacementWire{anno::sim::TypeId{1}, 0, 0, 0, 0, 0}}};
    const auto budget = std::chrono::seconds(2);

    // Runner A: a changed road probe is requested before every poll, so the running loop's new
    // answer_inspection_while_paused() call runs (and does real work) on every single pump.
    ManualClock clock_a{std::chrono::milliseconds(0)};
    anno::app::PlayRunner runner_a(empty_world(), 100, &clock_a);
    const auto per_turn = static_cast<std::uint64_t>(runner_a.step_ms()) *
                          static_cast<std::uint64_t>(anno::sim::Timing{}.mp_steps_per_turn);
    runner_a.start();
    REQUIRE_MESSAGE(clock_a.wait_until_sleeping(budget), "runner_a never slept");
    bool answered = false;
    int pumps = 0;
    anno::app::RoadPathProbe changing = probe;
    while (runner_a.snapshot()->game_ms < kTurns * per_turn) {
        // A fresh placement each pump keeps the probe "changed" (RoadPathProbe equality includes
        // the records), so the function's own early return never short-circuits this loop.
        changing.records[0].x = static_cast<std::int32_t>(pumps);
        runner_a.request_road_probe(changing);
        REQUIRE_MESSAGE(clock_a.release_and_wait(budget), "runner_a stalled");
        const auto snap = runner_a.snapshot();
        if (!answered && snap->road_probe && snap->road_probe->probe == changing) {
            answered = true;
        }
        REQUIRE_MESSAGE(++pumps < 5000, "runner_a stuck at " << snap->game_ms);
    }
    CHECK(answered);
    REQUIRE(runner_a.snapshot()->game_ms == kTurns * per_turn);
    const auto hash_a = runner_a.state_hash();
    runner_a.stop();

    // Runner B: an identically-constructed world, the same N turns, no probes at all.
    ManualClock clock_b{std::chrono::milliseconds(0)};
    anno::app::PlayRunner runner_b(empty_world(), 100, &clock_b);
    runner_b.start();
    REQUIRE_MESSAGE(clock_b.wait_until_sleeping(budget), "runner_b never slept");
    pumps = 0;
    while (runner_b.snapshot()->game_ms < kTurns * per_turn) {
        REQUIRE_MESSAGE(clock_b.release_and_wait(budget), "runner_b stalled");
        REQUIRE_MESSAGE(++pumps < 5000, "runner_b stuck at " << runner_b.snapshot()->game_ms);
    }
    REQUIRE(runner_b.snapshot()->game_ms == kTurns * per_turn);
    const auto hash_b = runner_b.state_hash();
    runner_b.stop();

    // The turn counter actually advanced (0-based: kTurns turns means index kTurns - 1), and
    // answering the probe every poll left the sim's own computed state identical to a run that
    // never requested one.
    CHECK(runner_a.snapshot()->turn == kTurns - 1);
    CHECK(runner_b.snapshot()->turn == kTurns - 1);
    CHECK(hash_a == hash_b);
}

TEST_CASE("play component: turn cost on the heavy endless scenario") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = *dir / "Scenes" / "0010SingleEndlos" / "06_1024_heavy_256.sze";
    if (!fs::exists(file)) {
        MESSAGE("skipping: 06_1024_heavy_256.sze is not in this game directory");
        return;
    }
    auto opened = load_scene_component(*dir, file);
    REQUIRE(opened);
    anno::app::PlayRunner runner(std::move(opened.value().world));
    std::vector<double> ms;
    constexpr int kTurns = 3000;
    ms.reserve(kTurns);
    for (int i = 0; i < kTurns; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto before_tick = runner.snapshot()->tick;
        runner.run_n(1);
        REQUIRE(runner.snapshot()->tick > before_tick);
        ms.push_back(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
                .count());
    }
    std::sort(ms.begin(), ms.end());
    const auto at = [&](std::size_t numer, std::size_t denom) {
        std::size_t i = (ms.size() * numer + denom - 1) / denom;
        if (i == 0) {
            i = 1;
        }
        return ms[std::min(ms.size(), i) - 1];
    };
    MESSAGE("heavy " << kTurns << " turns ms p50 " << at(1, 2) << " p95 " << at(95, 100) << " p99 "
                     << at(99, 100) << " max " << ms.back());
    CHECK(runner.step_ms() == 10);
    CHECK(runner.snapshot()->tick > 0);
}

TEST_CASE("play: facts_turn_for follows the opening snapshot's turn, not a later live one "
          "(W4-OPENING-CONTROLS-FLAKE)") {
    using anno::app::facts_turn_for;
    using anno::app::PlaySnapshot;

    PlaySnapshot opening;
    opening.turn = 5;
    PlaySnapshot live;
    live.turn = 9; // a fresh feedback() read taken after `opening` was drawn, still ahead of it.

    // The case the original fix claimed to cover but did not: the two turns differ, and
    // facts_turn_for must report the opening snapshot's turn, never the later live one, so a
    // scripted `wait turns` cannot resolve ahead of the facts it gates.
    CHECK(facts_turn_for(&opening, &live) == 5);
    CHECK(facts_turn_for(&opening, &live) != live.turn);

    // Equal turns are not evidence either way; cover the common case too.
    live.turn = opening.turn;
    CHECK(facts_turn_for(&opening, &live) == opening.turn);

    // A session without an opening (Proof B, W4-SETTLEMENT-1): falls back to the live turn, since
    // facts is always empty there and has nothing to race against.
    CHECK(facts_turn_for(nullptr, &live) == live.turn);

    // Neither snapshot exists yet (before the first drawn frame): 0, not a crash.
    CHECK(facts_turn_for(nullptr, nullptr) == 0);
}

TEST_CASE("play: live_inspection hides a stale answer once the hover moves, lands on empty "
          "ground, or the dev tool goes off (W4-SETTLEMENT-1 W7 review, finding 3)") {
    using anno::app::BuildingInspection;
    using anno::app::live_inspection;
    using anno::app::PlaySnapshot;
    using anno::sim::TileXY;

    PlaySnapshot snap;
    BuildingInspection insp;
    insp.tile = TileXY{10, 20};
    insp.kind = "Farm";
    insp.status = "out=1.00t";
    snap.inspection = std::make_shared<const BuildingInspection>(insp);

    // The tile request_inspect last answered is still the one hovered: show it.
    CHECK(live_inspection(snap, true, TileXY{10, 20}) != nullptr);

    // The hover has moved to a different building since: the one-turn-old answer is stale.
    CHECK(live_inspection(snap, true, TileXY{11, 20}) == nullptr);

    // The hover has moved to empty ground (no tile at all): also stale, not "no change".
    CHECK(live_inspection(snap, true, std::nullopt) == nullptr);

    // The dev tool was switched off: hidden regardless of what the stale snapshot still answers
    // for the tile that happens to still be hovered (PlayRunner::note_behind carries it forward
    // while paused; nothing upstream clears it on its own).
    CHECK(live_inspection(snap, false, TileXY{10, 20}) == nullptr);

    // No building was ever inspected, or the tool was never on for this snapshot: never a crash.
    PlaySnapshot empty;
    CHECK(live_inspection(empty, true, TileXY{10, 20}) == nullptr);
}

TEST_CASE("play: the snapshot's eligibility is every registry type with the sim's own "
          "construction_eligibility verdict, published once per turn (UI.2 C2)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path path =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    anno::app::FixedPlayOptions fixed;
    fixed.stand_in_placement = true;
    // Loaded twice (play_test.cpp's own established pattern, e.g. "runner turns match run_turn"
    // above): one World moves into the runner, the other stays to call
    // World::construction_eligibility directly, as the cross-check this new published field must
    // agree with exactly.
    auto for_runner = anno::app::load_play(*dir, path, fixed);
    auto for_direct = anno::app::load_play(*dir, path, fixed);
    REQUIRE(for_runner.ok());
    REQUIRE(for_direct.ok());
    anno::sim::World& direct_world = for_direct.value().world;
    const std::size_t type_count = direct_world.types().types().size();
    REQUIRE(type_count > 0);

    const anno::sim::PlayerId developer = anno::app::developer_player();
    anno::app::PlayRunner runner(std::move(for_runner.value().world));
    runner.run_n(1);
    // The same single turn, run directly, so `direct_world` is at the exact turn the published
    // snapshot is (not turn 0): eligibility can depend on player/stage state a turn might change.
    anno::sim::Turn turn;
    turn.index = 0;
    turn.step_ms = runner.step_ms();
    anno::sim::run_turn(direct_world, nullptr, turn, anno::sim::Timing{}.mp_steps_per_turn);
    const auto snap = runner.snapshot();
    REQUIRE(snap->eligibility != nullptr);
    REQUIRE(snap->eligibility->size() == type_count);

    std::optional<std::uint32_t> previous_id;
    std::size_t agree = 0;
    for (const auto& [id, allowed] : *snap->eligibility) {
        // Ascending by id (world_.types().types() is build()-sorted; the published copy keeps
        // that order rather than reordering it).
        if (previous_id) {
            CHECK(id.v > *previous_id);
        }
        previous_id = id.v;
        const bool direct = direct_world.construction_eligibility(developer, id).allowed();
        agree += (allowed == direct) ? 1 : 0;
    }
    // Every entry agrees with calling the sim directly for the same (player, type): the
    // published field is the sim's own answer, not a derived or stale copy of it.
    CHECK(agree == type_count);
}

TEST_CASE("play: the snapshot's population is World::city_population of the developer's city, "
          "published once per turn (W4-UI-2 H2)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path path =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    anno::app::FixedPlayOptions fixed;
    fixed.stand_in_placement = true;
    // Same loaded-twice pattern as the eligibility test above: one World moves into the runner,
    // the other stays to call World::city_population directly, the cross-check the published
    // field must agree with exactly.
    auto for_runner = anno::app::load_play(*dir, path, fixed);
    auto for_direct = anno::app::load_play(*dir, path, fixed);
    REQUIRE(for_runner.ok());
    REQUIRE(for_direct.ok());
    anno::sim::World& direct_world = for_direct.value().world;

    anno::app::PlayRunner runner(std::move(for_runner.value().world));
    runner.run_n(1);
    anno::sim::Turn turn;
    turn.index = 0;
    turn.step_ms = runner.step_ms();
    anno::sim::run_turn(direct_world, nullptr, turn, anno::sim::Timing{}.mp_steps_per_turn);
    const auto snap = runner.snapshot();
    REQUIRE(snap->eligibility != nullptr); // has a city (same null convention as population)
    REQUIRE(snap->population.has_value());

    // The developer's first city, found the same way PlayRunner's own constructor finds it.
    std::optional<anno::sim::CityRef> developer_city;
    for (std::size_t i = 0; i < direct_world.islands().size() && !developer_city; ++i) {
        const auto& island = direct_world.islands()[i];
        if (!island)
            continue;
        for (const auto& city : island->cities) {
            if (city && city->owner == anno::app::developer_player()) {
                developer_city = anno::sim::CityRef{island->index, city->number};
                break;
            }
        }
    }
    REQUIRE(developer_city.has_value());
    CHECK(snap->population == direct_world.city_population(*developer_city));
}

TEST_CASE("UI.2 V3 (the command boundary): opening, browsing and closing every menu's category "
          "and every one of its cells, without issuing a single command, leaves the state hash "
          "unchanged") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path path =
        fs::path(ANNO_FIXTURES_DIR).parent_path().parent_path() / "data" / "maps" / "lan5.txt";
    anno::app::FixedPlayOptions fixed;
    fixed.stand_in_placement = true;

    // Two independently loaded, otherwise identical Worlds: `browsed` is the one ConstructionMenu
    // reads from below; `control` is never touched by anything in this test. If the menu is
    // truly a pure consumer (ADR 0004's own "The command boundary": "no widget holds a reference
    // into World"), ticking both the same number of turns must leave them bit-identical.
    auto for_browsed = anno::app::load_play(*dir, path, fixed);
    auto for_control = anno::app::load_play(*dir, path, fixed);
    REQUIRE(for_browsed.ok());
    REQUIRE(for_control.ok());
    anno::sim::World browsed = std::move(for_browsed.value().world);
    anno::sim::World control = std::move(for_control.value().world);
    REQUIRE(browsed.state_hash() == control.state_hash());

    const fs::path data_ui = fs::path(ANNO_REPO_DIR) / "data" / "ui";
    const auto hud = anno::app::load_hud_layout(data_ui / "hud.txt");
    const auto con = anno::app::load_construction_layout(data_ui / "construction.txt");
    REQUIRE(hud.ok());
    REQUIRE(con.ok());
    const anno::app::ConstructionMenu menu(hud.value(), con.value());
    int category_column_x = 0;
    for (const auto& c : hud.value().clicks) {
        if (c.name == "category_column_x") {
            category_column_x = c.pos_x;
        }
    }
    REQUIRE(category_column_x != 0);

    // The developer player's eligibility, the same shape PlaySnapshot::eligibility publishes,
    // built directly against `browsed` since there is no live window/runner in this test.
    const anno::sim::PlayerId developer = anno::app::developer_player();
    std::vector<std::pair<anno::sim::TypeId, bool>> eligibility;
    eligibility.reserve(browsed.types().types().size());
    for (const auto& t : browsed.types().types()) {
        eligibility.emplace_back(t.id, browsed.construction_eligibility(developer, t.id).allowed());
    }

    // Open the menu (B), every category tab in turn, every one of that category's grid cells
    // (locked and unlocked alike - an Arm result is resolved and then deliberately dropped,
    // never given to DevTool::arm or post_command, exactly what V3 means by "browsing ... without
    // issuing a command"), then close it (Esc). Nothing here reads or writes `browsed` itself -
    // only `menu`, `hud`, `con` and the `eligibility` snapshot taken above.
    static constexpr std::array<const char*, 8> kCategories = {
        "public", "roads", "farms", "workshops", "coastal", "mines", "military", "ornamental"};
    std::string open_category = "public";
    for (const char* category : kCategories) {
        const auto* cat = con.value().category(category);
        REQUIRE(cat != nullptr);
        const auto switched =
            menu.click(category_column_x, cat->y, open_category, false, &eligibility);
        CHECK(switched.kind == anno::app::ConstructionClickKind::SwitchCategory);
        open_category = switched.category;
        for (const auto& cell : con.value().cells) {
            if (cell.category != open_category)
                continue;
            const auto centre = con.value().grid.click_centre(cell.col, cell.row);
            REQUIRE(centre.has_value());
            static_cast<void>(
                menu.click(centre->first, centre->second, open_category, false, &eligibility));
            // Deliberately not acted on, whatever it resolved to (V3's whole point).
        }
    }

    // Two Worlds that started identical, run the same number of turns: one had its own
    // ConstructionMenu exercised exhaustively (and never once issued a command from it); the
    // other had nothing done to it at all. If the menu ever mutated sim state - a stray pointer
    // into World, a hidden side effect - this is where it would show up as a hash mismatch.
    anno::app::PlayRunner browsed_runner(std::move(browsed));
    anno::app::PlayRunner control_runner(std::move(control));
    browsed_runner.run_n(10);
    control_runner.run_n(10);
    CHECK(browsed_runner.state_hash() == control_runner.state_hash());
}

TEST_CASE("play: the tutorial's territory and minimap owners (UI-MINIMAP-1 B2)") {
    const auto dir = anno::test::game_dir();
    if (!dir) {
        MESSAGE("skipping: ANNO1503_GAME_DIR not set");
        return;
    }
    const fs::path file = *dir / "Scenes" / "Tutorial" / "02Trade01.sze";
    if (!fs::exists(file)) {
        MESSAGE("skipping: Scenes/Tutorial/02Trade01.sze is not in this game directory");
        return;
    }
    auto opened = anno::app::load_play(*dir, file);
    REQUIRE(opened);
    const anno::sim::World& world = opened.value().world;
    // The read (docs/re/ui.md 2.9 B2, docs/re/annoscene.md 9): the viewer is the first human slot
    // (player 2, kind 8); HEAD +0x4C gives colour slots 2 (player 0, computer), 0 (player 1,
    // natives), 4 (player 2): the History Edition shows the human's settlement teal (palette 4).
    const anno::app::MinimapOwnerRule rule =
        anno::app::minimap_owner_rule(opened.value(), file, std::nullopt);
    CHECK(rule.viewer == 2);
    REQUIRE(rule.colour_of_player.size() > 2);
    CHECK(rule.colour_of_player[0] == std::optional<std::uint32_t>{2});
    CHECK(rule.colour_of_player[1] == std::optional<std::uint32_t>{0});
    CHECK(rule.colour_of_player[2] == std::optional<std::uint32_t>{4});

    const auto start = std::chrono::steady_clock::now();
    constexpr int kRuns = 20;
    anno::app::TerritoryView territory;
    for (int i = 0; i < kRuns; ++i) {
        territory = anno::app::collect_territory_view(world);
    }
    const double us =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start)
            .count() /
        kRuns;
    std::size_t tiles = 0;
    for (const auto& is : territory.islands) {
        tiles += is.owner.size();
    }
    MESSAGE("collect_territory_view: " << territory.islands.size() << " islands, " << tiles
                                       << " tiles, " << us << " us per call");
    // Every city: the human's is known to the human, the computer's and the natives' are not (the
    // History Edition shows them olive).
    std::size_t human_cities = 0, others_known = 0;
    for (const auto& is : territory.islands) {
        for (const auto& c : is.cities) {
            const bool known =
                std::find(c.known_by.begin(), c.known_by.end(), 2U) != c.known_by.end();
            if (c.owner == 2) {
                ++human_cities;
                CHECK(known);
            } else if (known) {
                ++others_known;
            }
        }
    }
    CHECK(human_cities == 1);
    CHECK(others_known == 0);
    // The image: some cells teal (owner 4), none red (2) or the natives' (0).
    const anno::app::MinimapConfig cfg;
    anno::app::MinimapWorld heights;
    heights.w = world.settings().world_width;
    heights.h = world.settings().world_height;
    const auto layers = anno::app::minimap_owner_layers(cfg, territory, rule);
    const auto image = anno::app::build_minimap_image(cfg, heights, &layers);
    std::map<std::uint32_t, std::size_t> owners;
    for (const std::uint16_t v : image) {
        ++owners[v / cfg.shades];
    }
    CHECK(owners[4] > 0);
    CHECK(owners[2] == 0);
    CHECK(owners[0] == 0);
    MESSAGE("teal cells " << owners[4]);
    // The human's ship (SCHIFF id 11, owner 2, at 220.5, 263.5 in the file) is a list-1 figure.
    const auto figures = anno::app::collect_map_figures(world);
    const auto ship = std::find_if(figures.begin(), figures.end(),
                                   [](const anno::app::MapFigure& f) { return f.owner == 2; });
    REQUIRE(ship != figures.end());
    CHECK(ship->list == 1);
    MESSAGE("human ship at " << ship->x << ", " << ship->y);

    // The runner publishes the territory with the first snapshot and republishes the same object
    // while it does not change.
    anno::app::PlayRunner runner(std::move(opened.value().world));
    const auto first = runner.snapshot()->territory;
    REQUIRE(first);
    CHECK(first->version == 1);
    CHECK(first->same_content(territory));
    runner.run_n(2);
    CHECK(runner.snapshot()->territory == first);
    REQUIRE(runner.snapshot()->map_figures);
    CHECK(runner.snapshot()->map_figures->size() == figures.size());
}

namespace {
/// UI-KEYS-1: a world with players 0 (the host) and 1, single- or multi-seat.
anno::sim::World speed_world(bool multiplayer) {
    anno::sim::ScenarioSpec spec;
    spec.players.resize(2);
    spec.players[0].id = anno::sim::PlayerId{0};
    spec.players[1].id = anno::sim::PlayerId{1};
    anno::sim::SimConfig config;
    config.multiplayer = multiplayer;
    auto made = anno::sim::World::create(spec, anno::sim::TypeRegistry::empty(), config);
    REQUIRE_MESSAGE(made.ok(), (made.ok() ? std::string() : made.error()));
    return std::move(made).value();
}

anno::sim::Command speed_cmd(anno::sim::PlayerId issuer, std::uint32_t percent) {
    anno::sim::Command c;
    c.issuer = issuer;
    c.body = anno::sim::SetSpeedCmd{percent};
    return c;
}
} // namespace

TEST_CASE("play: UI-KEYS-1, the runner follows SetSpeedCmd and game ms per real ms is percent / "
          "100 at all four speeds") {
    // The runner's real time per turn is fixed (sim::Timing: mp_turn_real_ms), so the invariant
    // is game ms per turn = mp_turn_real_ms * percent / 100, exactly.
    CHECK(anno::app::turn_step_ms(50) == 5U);
    CHECK(anno::app::turn_step_ms(100) == 10U);
    CHECK(anno::app::turn_step_ms(200) == 20U);
    CHECK(anno::app::turn_step_ms(400) == 40U); // ADAPTATION, single player (play.hpp)
    CHECK_FALSE(anno::app::turn_step_ms(0));
    CHECK_FALSE(anno::app::turn_step_ms(300));
    anno::app::PlayRunner runner(speed_world(false), 100);
    runner.set_local_player(anno::sim::PlayerId{1}); // --play's developer seat
    const anno::sim::Timing timing{};
    constexpr std::uint64_t kTurns = 7;
    for (const std::uint32_t percent : {50U, 200U, 400U, 100U}) {
        static_cast<void>(runner.post_command(speed_cmd(runner.speed_issuer(), percent)));
        runner.run_n(1); // the turn that applies it still steps at the old speed
        CHECK(runner.step_ms() == anno::app::turn_step_ms(percent));
        const std::uint64_t before = runner.snapshot()->game_ms;
        runner.run_n(static_cast<std::uint32_t>(kTurns));
        const std::uint64_t game = runner.snapshot()->game_ms - before;
        const std::uint64_t real = kTurns * timing.mp_turn_real_ms;
        CHECK_MESSAGE(game * 100 == real * percent, "percent " << percent << ": game " << game
                                                               << " ms in " << real << " real ms");
    }
}

TEST_CASE("play: UI-KEYS-1, a non-host seat's speed key is refused in a multi-seat session") {
    // Single player: the window is its own host, whatever the local seat.
    anno::app::PlayRunner single(speed_world(false), 100);
    single.set_local_player(anno::sim::PlayerId{1});
    CHECK(single.speed_issuer() == anno::sim::PlayerId{0});
    // Multi-seat, local seat 1 (not the host): it speaks as itself and set_speed refuses it,
    // as the original's multiplayer SetSpeed acts only on the host (0x1005e230).
    anno::app::PlayRunner client(speed_world(true), 100);
    client.set_local_player(anno::sim::PlayerId{1});
    CHECK(client.speed_issuer() == anno::sim::PlayerId{1});
    const auto id = client.post_command(speed_cmd(client.speed_issuer(), 200));
    client.run_n(2);
    const auto outcome = client.outcome(id);
    CHECK(outcome.state == anno::app::CommandOutcome::State::Refused);
    CHECK(outcome.status == anno::sim::Reject::NotHost);
    CHECK(client.step_ms() == 10);
    CHECK(client.snapshot()->speed_percent == 100);
    // Multi-seat, local seat 0 (the host): applied.
    anno::app::PlayRunner host(speed_world(true), 100);
    host.set_local_player(anno::sim::PlayerId{0});
    CHECK(host.speed_issuer() == anno::sim::PlayerId{0});
    static_cast<void>(host.post_command(speed_cmd(host.speed_issuer(), 200)));
    host.run_n(2);
    CHECK(host.step_ms() == 20);
    CHECK(host.snapshot()->speed_percent == 200);
}

TEST_CASE("play: UI-KEYS-1, a recorded session carries the speed keys' command in both forms") {
    // The runner's turn length follows SetSpeedCmd, so a session record must keep it for its
    // replay.
    const anno::sim::World world = speed_world(false);
    const std::vector<anno::app::ScriptedCommand> cmds{{3, speed_cmd(anno::sim::PlayerId{0}, 50)},
                                                       {9, speed_cmd(anno::sim::PlayerId{1}, 400)}};
    for (const bool ship_start : {false, true}) {
        const auto text = anno::app::format_commands(cmds, ship_start);
        REQUIRE(text.ok());
        CHECK(text.value() == "turn 3 speed 0 50\nturn 9 speed 1 400\n");
        const auto parsed = anno::app::parse_commands(text.value(), world, anno::sim::PlayerId{1});
        REQUIRE(parsed.ok());
        REQUIRE(parsed.value().size() == 2);
        for (std::size_t i = 0; i < cmds.size(); ++i) {
            CHECK(parsed.value()[i].turn == cmds[i].turn);
            CHECK(parsed.value()[i].command == cmds[i].command);
        }
    }
    CHECK_FALSE(anno::app::parse_commands("turn 1 speed 0\n", world, anno::sim::PlayerId{1}).ok());
    CHECK_FALSE(
        anno::app::parse_commands("turn 1 speed 0 fast\n", world, anno::sim::PlayerId{1}).ok());
}
