// The import from another overlay: what Blish HUD's Pathing, TaimiHUD and Taquito keep beside
// their packs, read from folders laid out in the test as each lays them out, and the copy into ours.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "corpus.h"
#include "viewer/behaviors/states.h"
#include "viewer/guid.h"
#include "viewer/packs/pack_import.h"
#include "viewer/store.h"

namespace {

std::string read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

viewer::pack_import::Found findBlish(const std::filesystem::path& markers) {
    return viewer::pack_import::find(viewer::pack_import::Source::Blish, {markers, {}});
}

std::vector<viewer::pack_import::Copy> copiesOf(const std::vector<std::filesystem::path>& paths) {
    std::vector<viewer::pack_import::Copy> out;
    for (const std::filesystem::path& path : paths) out.push_back({path, path.filename()});
    return out;
}

} // namespace

TEST_CASE("pack import: Blish HUD's packs at any depth, and what Pathing kept beside them", "[pack_import]") {
    const corpus::TempDir temp("blish_find");
    corpus::writeFile(temp / "Hero.zip", "zip");
    corpus::writeFile(temp / "more" / "Teh.taco", "taco");
    corpus::writeFile(temp / "loose.xml", "<OverlayData/>");
    corpus::writeFile(temp / "data" / "states" / "category_preferences.txt", "+Tw_Guides.Hero\n-tw_raids\r\n\n-\n");
    corpus::writeFile(temp / "data" / "kv" / "kv.json", R"({"hero.progress": "12", "skipped": 3})");
    corpus::writeFile(temp / "data" / "states" / "timers.txt", "");

    const viewer::pack_import::Found found = findBlish(temp.path());
    // The folder is a pack of its own for its loose XML, but it is Blish HUD's folder: not copied.
    REQUIRE(found.packs.size() == 2);
    CHECK(found.packs[0].path.filename() == "Hero.zip");
    CHECK(found.packs[1].path.filename() == "Teh.taco");

    REQUIRE(found.categories.size() == 2);
    CHECK(found.categories[0] == std::pair<std::string, bool>{"tw_guides.hero", true});
    CHECK(found.categories[1] == std::pair<std::string, bool>{"tw_raids", false});

    REQUIRE(found.storage.size() == 1);
    CHECK(found.storage[0] == std::pair<std::string, std::string>{"hero.progress", "12"});
    CHECK(found.timers == temp / "data" / "states" / "timers.txt");
}

TEST_CASE("pack import: Pathing's older category files, the inverted one winning", "[pack_import]") {
    const corpus::TempDir temp("blish_legacy");
    corpus::writeFile(temp / "categories.txt", "a\nb\n");
    corpus::writeFile(temp / "invcategories.txt", "b\nc\n");

    const auto choices = viewer::pack_import::readCategoryChoices(temp.path());
    REQUIRE(choices.size() == 3);
    CHECK(choices[0] == std::pair<std::string, bool>{"a", false});
    CHECK(choices[1] == std::pair<std::string, bool>{"b", true});
    CHECK(choices[2] == std::pair<std::string, bool>{"c", true});
}

TEST_CASE("pack import: no folder finds nothing", "[pack_import]") {
    using viewer::pack_import::Source;
    CHECK(findBlish("Z:/no/such/markers").empty());
    CHECK(findBlish({}).empty());
    for (const Source source : {Source::Taimi, Source::Taquito}) {
        CHECK(viewer::pack_import::find(source, {{}, "Z:/no/such/addons"}).empty());
        CHECK(viewer::pack_import::find(source, {}).empty());
        CHECK(viewer::pack_import::find(source, {}).source == source);
    }
}

TEST_CASE("pack import: TaimiHUD's packs, where it got them, and its choices", "[pack_import]") {
    // As TaimiHUD 0.x writes settings.json: remotes with the path each was installed to, and the
    // categories off and on that differ from their pack's default.
    const corpus::TempDir temp("taimi_find");
    corpus::writeFile(temp / "Taimi" / "pathing" / "LadyElyssa_LadyElyssaTacoTrails.taco", "lady");
    corpus::writeFile(temp / "Taimi" / "pathing" / "Mine.zip", "mine");
    corpus::writeFile(temp / "Taimi" / "pathing" / "notes.txt", "not a pack");
    corpus::writeFile(temp / "Taimi" / "pathing" / "unpacked" / "cats.xml", "<OverlayData/>");
    corpus::writeFile(temp / "Taimi" / "pathing" / "Tekkit.taco", "tekkit");
    corpus::writeFile(temp / "Taimi" / "settings.json", R"({
        "remotes": [
            {"source": {"type": "GitHub", "owner": "QuitarHero", "repository": "Hero-Timers"}, "kind": "Timers",
             "installed_path": "addons\\Taimi\\timers\\QuitarHero_Hero-Timers"},
            {"source": {"type": "GitHub", "owner": "LadyElyssa", "repository": "LadyElyssaTacoTrails"}, "kind": "Pathing",
             "installed_path": "addons\\Taimi\\pathing\\LadyElyssa_LadyElyssaTacoTrails.taco"},
            {"source": {"type": "Direct", "url": "https://example.com/tekkit.taco"}, "kind": "Pathing",
             "installed_path": "addons\\Taimi\\pathing\\Tekkit.taco"}
        ],
        "disabled_paths": ["Legs.Festivals", 3],
        "enabled_paths": ["legs.keys.Hidden"]
    })");

    const viewer::pack_import::Found found = viewer::pack_import::find(viewer::pack_import::Source::Taimi, {{}, temp.path()});
    CHECK(found.source == viewer::pack_import::Source::Taimi);
    // Archives directly in pathing/ only: an unpacked folder has no place in ours.
    REQUIRE(found.packs.size() == 3);
    CHECK(found.packs[0].path.filename() == "LadyElyssa_LadyElyssaTacoTrails.taco");
    CHECK(found.packs[0].origin == "https://github.com/LadyElyssa/LadyElyssaTacoTrails/");
    CHECK(found.packs[1].path.filename() == "Mine.zip");
    CHECK(found.packs[1].origin.empty());
    CHECK(found.packs[2].origin == "https://example.com/tekkit.taco");

    REQUIRE(found.categories.size() == 2);
    CHECK(found.categories[0] == std::pair<std::string, bool>{"legs.festivals", false});
    CHECK(found.categories[1] == std::pair<std::string, bool>{"legs.keys.hidden", true});
    CHECK(found.storage.empty());
    CHECK(found.timers.empty());
}

TEST_CASE("pack import: a TaimiHUD pack takes the catalog's name when one package is its", "[pack_import]") {
    using viewer::catalog::Package;
    std::vector<Package> packages(4);
    packages[0].download = "https://github.com/LadyElyssa/LadyElyssaTacoTrails/releases/latest/download/LadyElyssa.taco";
    packages[0].file_name = "LadyElyssa.taco";
    packages[1].download = "https://github.com/xrandox/TehsTrails/releases/latest/download/TehsTrails.taco";
    packages[1].file_name = "TehsTrails.taco";
    // Its repository's name starts with TehsTrails', and is another repository.
    packages[2].download = "https://github.com/xrandox/TehsTrails-HeroPoints/releases/latest/download/TehsTrails-HeroPoints.taco";
    packages[2].file_name = "TehsTrails-HeroPoints.taco";
    packages[3].download = "https://github.com/Two/Packs/releases/latest/download/B.taco";
    packages[3].file_name = "B.taco";
    const Package second = packages[3];
    packages.push_back(second);
    packages.back().file_name = "A.taco";

    const auto name = [&](const char* file, const char* origin, const std::vector<Package>* from) {
        return viewer::pack_import::importedName({file, origin}, from);
    };
    CHECK(
        name("x/LadyElyssa_LadyElyssaTacoTrails.taco", "https://github.com/ladyelyssa/LadyElyssaTacoTrails/", &packages) ==
        "LadyElyssa.taco");
    CHECK(name("x/xrandox_TehsTrails.taco", "https://github.com/xrandox/TehsTrails/", &packages) == "TehsTrails.taco");
    // Two packages from one repository do not say which this is.
    CHECK(name("x/Two_Packs.taco", "https://github.com/Two/Packs/", &packages) == "Two_Packs.taco");
    CHECK(name("x/Unknown.taco", "https://github.com/no/one/", &packages) == "Unknown.taco");
    CHECK(name("x/Mine.zip", "", &packages) == "Mine.zip");
    // Before the catalog answered.
    CHECK(name("x/xrandox_TehsTrails.taco", "https://github.com/xrandox/TehsTrails/", nullptr) == "xrandox_TehsTrails.taco");
}

TEST_CASE("pack import: Taquito's packs, and every category it saved by pack", "[pack_import]") {
    // As Taquito writes them: settings.txt beside installed-packs.json in its own folder, the
    // packs in TacoPacks beside the DLL.
    const corpus::TempDir temp("taquito_find");
    corpus::writeFile(temp / "TacoPacks" / "LadyElyssa.taco", "lady");
    corpus::writeFile(temp / "TacoPacks" / "PEAK.zip", "peak");
    corpus::writeFile(
        temp / "Taquito" / "settings.txt",
        "presetsEnabled 0\n"
        "shortcutRender 0 0 0 0\n"
        "category \"LadyElyssa.taco\" legs 1\n"
        "category \"LadyElyssa.taco\" legs.Festivals 0\n"
        "category \"Old Name.taco\" legs.festivals 1\n"
        "category \"Old Name.taco\" legs.keys 0\n"
        "category \"PEAK.zip\" peak 1\n"
        "category broken\n");
    corpus::writeFile(
        temp / "Taquito" / "installed-packs.json",
        R"({"packs": [{"filename": "LadyElyssa.taco", "aliases": ["Old Name.taco"]}, {"filename": "PEAK.zip"}]})");
    corpus::writeFile(temp / "Taquito" / "behavior-state.json", R"({"schema": 1, "timers": {}})");

    const viewer::pack_import::Found found = viewer::pack_import::find(viewer::pack_import::Source::Taquito, {{}, temp.path()});
    CHECK(found.source == viewer::pack_import::Source::Taquito);
    REQUIRE(found.packs.size() == 2);
    CHECK(found.packs[0].path.filename() == "LadyElyssa.taco");
    CHECK(found.packs[1].path.filename() == "PEAK.zip");
    CHECK(found.categories.empty());

    // The current name's choice wins over its alias's; the alias fills in what it lacks.
    const auto& lady = found.pack_categories.at("ladyelyssa.taco");
    CHECK(lady.size() == 3);
    CHECK(lady.at("legs") == true);
    CHECK(lady.at("legs.festivals") == false);
    CHECK(lady.at("legs.keys") == false);
    CHECK(found.pack_categories.at("peak.zip").at("peak") == true);
    CHECK(found.timers == temp / "Taquito" / "behavior-state.json");
}

TEST_CASE("pack import: Taquito's choices are kept where they are not the pack's default", "[pack_import]") {
    const corpus::TempDir temp("taquito_defaults");
    corpus::writeFile(
        temp / "pack" / "cats.xml",
        R"(<OverlayData>
                           <MarkerCategory name="Root">
                             <MarkerCategory name="On"/>
                             <MarkerCategory name="Off" defaulttoggle="0"/>
                             <MarkerCategory name="My-Cat"/>
                             <MarkerCategory name="Gone" defaulttoggle="0"/>
                           </MarkerCategory>
                         </OverlayData>)");

    CHECK(viewer::pack_import::taquitoKey("root.my-cat") == "root.my_cat");
    const std::map<std::string, bool> choices =
        {{"root", true}, {"root.on", true}, {"root.off", true}, {"root.my_cat", false}, {"root.gone", false}, {"elsewhere", false}};
    const auto kept = viewer::pack_import::packChoices(temp / "pack", choices);
    REQUIRE(kept.size() == 2);
    CHECK(kept[0] == std::pair<std::string, bool>{"root.off", true});
    // By our id, which Taquito's key was made from.
    CHECK(kept[1] == std::pair<std::string, bool>{"root.my-cat", false});
}

TEST_CASE("pack import: Taquito's timers, a character's and forever's", "[pack_import]") {
    using viewer::behaviors::Mode;
    const corpus::TempDir temp("taquito_timers");
    // CanonicalGuid's hex is the guid's bytes in order.
    const std::string hex = "00112233445566778899aabbccddeeff";
    viewer::Guid guid;
    for (size_t i = 0; i < guid.bytes.size(); ++i) guid.bytes[i] = static_cast<uint8_t>(0x11 * i);
    viewer::Guid other = guid;
    other.bytes[0] = 0xff;
    const std::string other_hex = "ff112233445566778899aabbccddeeff";
    const std::string forever_hex = "0f112233445566778899aabbccddeeff";
    viewer::Guid forever = guid;
    forever.bytes[0] = 0x0f;

    corpus::writeFile(temp / "behavior-state.json", R"({"schema": 1, "timers": {
        ")" + hex + R"(": 2000000000,
        "character:6:Ab:c d:)" + other_hex + R"(": 2000000000.5,
        ")" + forever_hex + R"(": 0,
        "character:9:short:)" + hex + R"(": 2000000000,
        "nothex": 2000000000,
        ")" + other_hex + R"(": "soon"
    }})");

    const viewer::behaviors::BehaviorStates timers = viewer::pack_import::readTaquitoTimers(temp / "behavior-state.json");
    constexpr viewer::UtcMillis kBefore = 1999999999000;
    constexpr viewer::UtcMillis kAfter = 2000000001000;
    CHECK(timers.hidden(Mode::ReappearOnDailyReset, guid, 0, kBefore));
    CHECK_FALSE(timers.hidden(Mode::ReappearOnDailyReset, guid, 0, kAfter));
    // Keyed as ours keys OnceDailyPerCharacter, by a name that holds a colon.
    const viewer::Guid character = viewer::xorGuid(other, viewer::md5Guid("Ab:c d"));
    CHECK(timers.hidden(Mode::OnceDailyPerCharacter, character, 0, kBefore));
    CHECK_FALSE(timers.hidden(Mode::ReappearOnDailyReset, other, 0, kBefore));
    CHECK(timers.hidden(Mode::OnlyVisibleBeforeActivation, forever, 0, kAfter));

    // Nothing else came in: three timers in the file.
    const std::string text = timers.text();
    CHECK(std::count(text.begin(), text.end(), '\n') == 3);
}

TEST_CASE("pack import: a pack is copied unless ours is as new", "[pack_import]") {
    const corpus::TempDir temp("blish_copy");
    corpus::writeFile(temp / "blish" / "Hero.zip", "new hero");
    corpus::writeFile(temp / "blish" / "Teh.taco", "teh");
    corpus::writeFile(temp / "ours" / "Teh.taco", "our teh");
    // Ours is the newer one.
    std::filesystem::last_write_time(
        temp / "ours" / "Teh.taco",
        std::filesystem::last_write_time(temp / "blish" / "Teh.taco") + std::chrono::hours(1));

    const viewer::pack_import::Copied copied = viewer::pack_import::copyPacks(
        copiesOf({temp / "blish" / "Hero.zip", temp / "blish" / "Teh.taco", temp / "blish" / "Gone.zip"}),
        temp / "ours");
    CHECK(copied.copied == 1);
    CHECK(copied.kept == 1);
    REQUIRE(copied.errors.size() == 1);
    CHECK(copied.errors[0].rfind("Gone.zip", 0) == 0);

    CHECK(read(temp / "ours" / "Hero.zip") == "new hero");
    CHECK(read(temp / "ours" / "Teh.taco") == "our teh");
    CHECK_FALSE(std::filesystem::exists(temp / "ours" / "Gone.zip.part"));

    // Copied with its time, so a second import keeps it.
    CHECK(viewer::pack_import::copyPacks(copiesOf({temp / "blish" / "Hero.zip"}), temp / "ours").kept == 1);
}

TEST_CASE("pack import: a pack is copied under the name it is given", "[pack_import]") {
    const corpus::TempDir temp("taimi_copy");
    corpus::writeFile(temp / "taimi" / "LadyElyssa_LadyElyssaTacoTrails.taco", "lady");
    const viewer::pack_import::Copied copied =
        viewer::pack_import::copyPacks({{temp / "taimi" / "LadyElyssa_LadyElyssaTacoTrails.taco", "LadyElyssa.taco"}}, temp / "ours");
    CHECK(copied.copied == 1);
    CHECK(read(temp / "ours" / "LadyElyssa.taco") == "lady");
    CHECK_FALSE(std::filesystem::exists(temp / "ours" / "LadyElyssa_LadyElyssaTacoTrails.taco"));
}

TEST_CASE("pack import: two packs of one name in different folders are not both counted", "[pack_import]") {
    const corpus::TempDir temp("blish_same_name");
    corpus::writeFile(temp / "blish" / "a" / "Tekkit.zip", "first");
    corpus::writeFile(temp / "blish" / "b" / "tekkit.zip", "second");

    const viewer::pack_import::Copied copied =
        viewer::pack_import::copyPacks(copiesOf({temp / "blish" / "a" / "Tekkit.zip", temp / "blish" / "b" / "tekkit.zip"}), temp / "ours");
    CHECK(copied.copied == 1);
    CHECK(copied.kept == 0);
    REQUIRE(copied.errors.size() == 1);
    CHECK(copied.errors[0].find("tekkit.zip") != std::string::npos);
    CHECK(read(temp / "ours" / "Tekkit.zip") == "first");
}

TEST_CASE("pack import: a choice is kept as Pathing made it, until set to the default", "[pack_import]") {
    viewer::store::CategoryStates states;
    states.remember("a", true);
    CHECK(states.enabled("a", false));
    CHECK(states.enabled("a", true));
    states.set("a", true, true); // equal to the default now: forgotten
    CHECK_FALSE(states.enabled("a", false));
}

TEST_CASE("pack import: Pathing's timers merge with ours, the later expiry winning", "[pack_import]") {
    const corpus::TempDir temp("blish_timers");
    const std::string guid = "0b1f1b0a-1d2c-4e5f-8a9b-0c1d2e3f4a5b";
    const std::string other = "1b1f1b0a-1d2c-4e5f-8a9b-0c1d2e3f4a5b";
    corpus::writeFile(temp / "ours.txt", guid + ",t2030-01-01T00:00:00\n");
    corpus::writeFile(temp / "theirs.txt", guid + ",t2031-01-01T00:00:00\n" + other + ",t2029-01-01T00:00:00\n");

    viewer::behaviors::BehaviorStates ours;
    ours.load(temp / "ours.txt");
    const uint64_t loaded = ours.revision();
    viewer::behaviors::BehaviorStates theirs;
    theirs.load(temp / "theirs.txt");
    ours.merge(theirs);
    CHECK(ours.revision() != loaded);

    REQUIRE(ours.save(temp / "merged.txt"));
    const std::string merged = read(temp / "merged.txt");
    CHECK(merged.find(guid + ",t2031-01-01T00:00:00") != std::string::npos);
    CHECK(merged.find(other + ",t2029-01-01T00:00:00") != std::string::npos);
}
