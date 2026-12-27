// The viewer's settings file: what is missing or broken keeps its default.

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "corpus.h"
#include "util/json_file.h"
#include "viewer/settings.h"

using corpus::writeFile;

TEST_CASE("a broken settings file leaves the defaults standing", "[viewer][settings]") {
    const corpus::TempDir temp("settings_broken");
    writeFile(temp / viewer::settings::FILE_NAME, "{\"run_scripts\": fa");
    CHECK(viewer::settings::load(temp.path()).run_scripts);

    writeFile(temp / viewer::settings::FILE_NAME, "{\"run_scripts\": \"no\"}");
    CHECK(viewer::settings::load(temp.path()).run_scripts);

    writeFile(temp / viewer::settings::FILE_NAME, "[false]");
    CHECK(viewer::settings::load(temp.path()).run_scripts);
}

TEST_CASE("a file from before Marker occlusion keeps what its checkbox said", "[viewer][settings][regression]") {
    // "Hide markers behind terrain" on was behind the whole scene; off, or absent, behind nothing.
    const corpus::TempDir temp("settings_occlusion");
    writeFile(temp / viewer::settings::FILE_NAME, "{\"behind_terrain\": true}");
    CHECK(viewer::settings::load(temp.path()).occlusion == 2);
    writeFile(temp / viewer::settings::FILE_NAME, "{\"behind_terrain\": false}");
    CHECK(viewer::settings::load(temp.path()).occlusion == 0);

    // Once saved, the dropdown's own value wins, and one out of range is clamped.
    writeFile(temp / viewer::settings::FILE_NAME, "{\"behind_terrain\": true, \"occlusion\": 1}");
    CHECK(viewer::settings::load(temp.path()).occlusion == 1);
    writeFile(temp / viewer::settings::FILE_NAME, "{\"occlusion\": 7}");
    CHECK(viewer::settings::load(temp.path()).occlusion == 2);
}

TEST_CASE("the Blish HUD import is offered until it has been, and scripts run unless turned off", "[viewer][settings]") {
    const corpus::TempDir temp("settings_blish");
    CHECK_FALSE(viewer::settings::load(temp.path()).import_offered);
    CHECK(viewer::settings::load(temp.path()).run_scripts);

    viewer::settings::Settings settings;
    settings.import_offered = true;
    settings.run_scripts = false;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    CHECK(viewer::settings::load(temp.path()).import_offered);
    CHECK_FALSE(viewer::settings::load(temp.path()).run_scripts);
}

TEST_CASE("the menu starts behind our icon only, and where it is shown is kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_menu");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK_FALSE(defaults.menu_in_nexus);
    CHECK(defaults.menu_icon);

    viewer::settings::Settings settings;
    settings.menu_in_nexus = true;
    settings.menu_icon = false;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    CHECK(viewer::settings::load(temp.path()).menu_in_nexus);
    CHECK_FALSE(viewer::settings::load(temp.path()).menu_icon);
}

TEST_CASE("behavior settings start at Pathing's defaults and are kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_behaviors");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(defaults.allow_auto_hide);
    CHECK(defaults.allow_animation);
    CHECK(defaults.smart_categories);
    CHECK(defaults.menu_select_all);
    CHECK_FALSE(defaults.menu_select_all_top);
    CHECK(defaults.occlusion == 1); // Behind characters
    CHECK(defaults.show_interact_prompt);
    CHECK(defaults.clipboard_consent == 0);

    viewer::settings::Settings settings;
    settings.allow_auto_hide = false;
    settings.allow_animation = false;
    settings.smart_categories = false;
    settings.menu_select_all = false;
    settings.menu_select_all_top = true;
    settings.occlusion = 1;
    settings.show_interact_prompt = false;
    settings.clipboard_consent = 2;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK_FALSE(loaded.allow_auto_hide);
    CHECK_FALSE(loaded.allow_animation);
    CHECK_FALSE(loaded.smart_categories);
    CHECK_FALSE(loaded.menu_select_all);
    CHECK(loaded.menu_select_all_top);
    CHECK(loaded.occlusion == 1);
    CHECK_FALSE(loaded.show_interact_prompt);
    CHECK(loaded.clipboard_consent == 2);
}

TEST_CASE("map and world settings start at Pathing's defaults and are kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_maps");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(defaults.map_pathables);
    CHECK(defaults.map_marker_visibility == 0);
    CHECK(defaults.minimap_trail_visibility == 0);
    CHECK(defaults.map_opacity == 1.0f);
    CHECK(defaults.minimap_opacity == 1.0f);
    CHECK_FALSE(defaults.map_above_below); // off, unlike Pathing
    CHECK(defaults.map_fade_far_trails);
    CHECK(defaults.map_tooltips);
    CHECK(defaults.map_trail_width == 2.0f);
    CHECK(defaults.info_display == 0);
    CHECK(defaults.world_pathables);
    CHECK(defaults.max_opacity == 1.0f);
    CHECK(defaults.view_distance == 25000.0f);
    CHECK(defaults.view_fade == 200.0f);
    CHECK(defaults.max_trail_speed == 10.0f);
    CHECK(defaults.marker_scale == 1.0f);
    CHECK(defaults.combat_fade);
    CHECK(defaults.combat_fade_amount == 0.5f);

    viewer::settings::Settings settings;
    settings.map_pathables = false;
    settings.map_trail_visibility = 2;
    settings.minimap_marker_visibility = 1;
    settings.minimap_opacity = 0.25f;
    settings.map_trail_width = 4.0f;
    settings.map_tooltips = false;
    settings.info_display = 1;
    settings.view_distance = 300.0f;
    settings.view_fade = 120.0f;
    settings.marker_scale = 1.5f;
    settings.combat_fade = false;
    settings.combat_fade_amount = 0.75f;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK_FALSE(loaded.map_pathables);
    CHECK(loaded.map_trail_visibility == 2);
    CHECK(loaded.minimap_marker_visibility == 1);
    CHECK(loaded.minimap_opacity == 0.25f);
    CHECK(loaded.map_trail_width == 4.0f);
    CHECK_FALSE(loaded.map_tooltips);
    CHECK(loaded.info_display == 1);
    CHECK(loaded.view_distance == 300.0f);
    CHECK(loaded.view_fade == 120.0f);
    CHECK(loaded.marker_scale == 1.5f);
    CHECK_FALSE(loaded.combat_fade);
    CHECK(loaded.combat_fade_amount == 0.75f);
}

TEST_CASE("a hand-edited setting out of its range is brought back into it", "[viewer][settings]") {
    const corpus::TempDir temp("settings_ranges");
    std::ofstream(temp / viewer::settings::FILE_NAME)
        << R"({"map_opacity": 3, "map_trail_width": 0, "map_marker_visibility": 7, "clipboard_consent": -1, "map_tooltips": "no"})";
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(loaded.map_opacity == 1.0f);
    CHECK(loaded.map_trail_width == 0.5f);
    CHECK(loaded.map_marker_visibility == 2);
    CHECK(loaded.clipboard_consent == 0);
    CHECK(loaded.map_tooltips); // not a boolean: the default stands
}

TEST_CASE("the maps' DPI scaling is Nexus's unless chosen otherwise, and is kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_dpi");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(static_cast<viewer::settings::DpiScaling>(defaults.map_dpi_scaling) == viewer::settings::DpiScaling::Nexus);
    CHECK(defaults.map_dpi_custom == 1.0f);

    viewer::settings::Settings settings;
    settings.map_dpi_scaling = static_cast<int>(viewer::settings::DpiScaling::Custom);
    settings.map_dpi_custom = 1.25f;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(static_cast<viewer::settings::DpiScaling>(loaded.map_dpi_scaling) == viewer::settings::DpiScaling::Custom);
    CHECK(loaded.map_dpi_custom == 1.25f);

    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"map_dpi_scaling": 9, "map_dpi_custom": 0})";
    const viewer::settings::Settings clamped = viewer::settings::load(temp.path());
    CHECK(static_cast<viewer::settings::DpiScaling>(clamped.map_dpi_scaling) == viewer::settings::DpiScaling::Custom);
    CHECK(clamped.map_dpi_custom == 0.5f);
}

TEST_CASE("no folder means nothing is read and nothing is written", "[viewer][settings]") {
    CHECK(viewer::settings::load({}).run_scripts);
    CHECK_FALSE(viewer::settings::save({}, viewer::settings::Settings{}));
}

TEST_CASE("a kept file is replaced whole, or left as it was", "[viewer][settings]") {
    const corpus::TempDir temp("settings_write");
    const std::filesystem::path file = temp / "kept.json";
    REQUIRE(util::json_file::writeText(file, "first"));
    REQUIRE(util::json_file::writeText(file, "second"));
    std::ifstream in(file, std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "second");
    CHECK_FALSE(std::filesystem::exists(temp / "kept.json.tmp"));

    // A file that cannot be replaced — here a folder in its place — stays, and so does nothing
    // half written beside it.
    std::filesystem::create_directories(temp / "blocked.json" / "inside");
    CHECK_FALSE(util::json_file::writeText(temp / "blocked.json", "text"));
    CHECK(std::filesystem::is_directory(temp / "blocked.json" / "inside"));
    CHECK_FALSE(std::filesystem::exists(temp / "blocked.json.tmp"));
}

TEST_CASE("slow frames are not logged unless asked, and the threshold is kept within its range", "[viewer][settings]") {
    const corpus::TempDir temp("settings_slow_frames");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK_FALSE(defaults.log_slow_frames);
    CHECK(defaults.slow_frame_ms == 10.0f);

    viewer::settings::Settings settings;
    settings.log_slow_frames = true;
    settings.slow_frame_ms = 2.5f;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(loaded.log_slow_frames);
    CHECK(loaded.slow_frame_ms == 2.5f);

    settings.slow_frame_ms = 0.0f; // hand-edited: every frame would be slow
    REQUIRE(viewer::settings::save(temp.path(), settings));
    loaded = viewer::settings::load(temp.path());
    CHECK(loaded.slow_frame_ms == 1.0f);
}

TEST_CASE("the info box starts near Pathing's, and how it looks and where it is are kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_info_box");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(defaults.info_background == std::array<float, 4>{0.06f, 0.06f, 0.07f, 0.9f});
    CHECK(defaults.info_text_pixels == 20.0f);
    CHECK(defaults.info_movable);
    CHECK(defaults.info_close_on_escape);

    viewer::settings::Settings settings;
    settings.info_background = {1.0f, 0.5f, 0.25f, 0.0f};
    settings.info_text_pixels = 32.0f;
    settings.info_margin = 12.0f;
    settings.info_x = 640.0f;
    settings.info_y = 360.0f;
    settings.info_movable = false;
    settings.info_close_on_escape = false;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(loaded.info_background == settings.info_background);
    CHECK(loaded.info_text_pixels == 32.0f);
    CHECK(loaded.info_margin == 12.0f);
    CHECK(loaded.info_x == 640.0f);
    CHECK(loaded.info_y == 360.0f);
    CHECK_FALSE(loaded.info_movable);
    CHECK_FALSE(loaded.info_close_on_escape);
}

TEST_CASE("the interact gear starts at Pathing's place on a 1080p screen, and where it is is kept", "[viewer][settings]") {
    const corpus::TempDir temp("settings_gear");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(defaults.gear_x == 1190.0f);
    CHECK(defaults.gear_y == 626.0f);

    viewer::settings::Settings settings;
    settings.gear_x = 40.0f;
    settings.gear_y = 9000.0f; // past any screen: brought back into the range
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(loaded.gear_x == 40.0f);
    CHECK(loaded.gear_y == 8000.0f);
}

TEST_CASE("API keys are kept in their order with the one selected", "[viewer][settings][api_key]") {
    const corpus::TempDir temp("settings_api_keys");
    const viewer::settings::Settings defaults = viewer::settings::load(temp.path());
    CHECK(defaults.api_keys.keys.empty());
    CHECK(defaults.api_keys.selectedKey().empty());

    viewer::settings::Settings settings;
    settings.api_keys.add({"KEY-A", "Alpha.1234"});
    settings.api_keys.add({"KEY-B", "Beta.5678"});
    settings.api_keys.selected = 1;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    REQUIRE(loaded.api_keys.keys.size() == 2);
    CHECK(loaded.api_keys.keys[0].key == "KEY-A");
    CHECK(loaded.api_keys.keys[0].account == "Alpha.1234");
    CHECK(loaded.api_keys.keys[1].account == "Beta.5678");
    CHECK(loaded.api_keys.selectedKey() == "KEY-B");

    // A selection past the list, hand-edited, is the last key; an entry without a key is dropped.
    std::ofstream(temp / viewer::settings::FILE_NAME)
        << R"({"api_keys": [{"key": "KEY-A", "account": "Alpha.1234"}, {"account": "Nobody.0000"}, 7], "api_key_selected": 5})";
    const viewer::settings::Settings edited = viewer::settings::load(temp.path());
    REQUIRE(edited.api_keys.keys.size() == 1);
    CHECK(edited.api_keys.selectedKey() == "KEY-A");
}

TEST_CASE("a file from before the list of keys keeps its one key, selected", "[viewer][settings][api_key][regression]") {
    const corpus::TempDir temp("settings_api_key_single");
    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"api_key": "OLD-KEY"})";
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    REQUIRE(loaded.api_keys.keys.size() == 1);
    CHECK(loaded.api_keys.keys[0].account.empty());
    CHECK(loaded.api_keys.selectedKey() == "OLD-KEY");

    // Once the list is saved, it wins over the old key.
    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"api_key": "OLD-KEY", "api_keys": [], "api_key_selected": -1})";
    CHECK(viewer::settings::load(temp.path()).api_keys.keys.empty());
}

TEST_CASE("a key added replaces the one with its key or account, and is selected when none is", "[viewer][settings][api_key]") {
    viewer::settings::ApiKeys keys;
    keys.add({"KEY-A", "Alpha.1234"});
    CHECK(keys.selectedKey() == "KEY-A");
    keys.add({"KEY-B", "Beta.5678"});
    CHECK(keys.selectedKey() == "KEY-A"); // the selection stays
    REQUIRE(keys.keys.size() == 2);

    // A new key for Alpha's account takes its place, still selected.
    keys.add({"KEY-A2", "Alpha.1234"});
    REQUIRE(keys.keys.size() == 2);
    CHECK(keys.selectedKey() == "KEY-A2");

    // A key kept without its account gets it when registered again.
    keys.keys.push_back({"KEY-C", ""});
    keys.add({"KEY-C", "Gamma.0001"});
    REQUIRE(keys.keys.size() == 3);
    CHECK(keys.keys[2].account == "Gamma.0001");
}

TEST_CASE("a key kept without its account is named by the API's answer, and only such a key", "[viewer][settings][api_key]") {
    viewer::settings::ApiKeys keys;
    keys.keys = {{"OLD-KEY", ""}, {"KEY-B", "Beta.5678"}};
    keys.selected = 1;

    CHECK(keys.setAccount({"OLD-KEY", "Alpha.1234"}));
    CHECK(keys.keys[0].account == "Alpha.1234");
    CHECK(keys.selectedKey() == "KEY-B"); // the selection stays

    // One already named, or no longer kept, is left alone.
    CHECK_FALSE(keys.setAccount({"KEY-B", "Other.0000"}));
    CHECK(keys.keys[1].account == "Beta.5678");
    CHECK_FALSE(keys.setAccount({"GONE-KEY", "Gone.0000"}));
    CHECK(keys.keys.size() == 2);
}

TEST_CASE("the account the game is logged into selects its key, with or without arcdps's colon", "[viewer][settings][api_key]") {
    viewer::settings::ApiKeys keys;
    keys.add({"KEY-A", "Alpha.1234"});
    keys.add({"KEY-B", "Beta.5678"});
    REQUIRE(keys.selectedKey() == "KEY-A");

    CHECK(keys.selectAccount("Beta.5678"));
    CHECK(keys.selectedKey() == "KEY-B");
    CHECK_FALSE(keys.selectAccount("Beta.5678")); // already selected: no change
    CHECK(keys.selectAccount(":Alpha.1234"));
    CHECK(keys.selectedKey() == "KEY-A");

    // An account without a key, or none at character select, leaves the selection alone.
    CHECK_FALSE(keys.selectAccount("Gamma.0001"));
    CHECK_FALSE(keys.selectAccount(""));
    CHECK_FALSE(keys.selectAccount(":"));
    CHECK(keys.selectedKey() == "KEY-A");

    // Nor does an unnamed key match an empty name.
    keys.keys.push_back({"OLD-KEY", ""});
    CHECK_FALSE(keys.selectAccount(""));
    CHECK(keys.selectedKey() == "KEY-A");
}

TEST_CASE("removing the selected key selects the next, the one before at the end, or none", "[viewer][settings][api_key]") {
    viewer::settings::ApiKeys keys;
    keys.add({"KEY-A", "Alpha.1234"});
    keys.add({"KEY-B", "Beta.5678"});
    keys.add({"KEY-C", "Gamma.0001"});

    // One before the selected moves the selection down with its key.
    keys.selected = 2;
    keys.remove(0);
    CHECK(keys.selectedKey() == "KEY-C");
    keys.add({"KEY-A", "Alpha.1234"}); // B, C, A

    keys.selected = 0;
    keys.remove(0); // B: the next, C
    CHECK(keys.selectedKey() == "KEY-C");
    keys.selected = 1;
    keys.remove(1); // A, last: the one before, C
    CHECK(keys.selectedKey() == "KEY-C");
    keys.remove(0); // the only one: none
    CHECK(keys.keys.empty());
    CHECK(keys.selected == -1);
    CHECK(keys.selectedKey().empty());

    keys.remove(3); // past the end: nothing
    CHECK(keys.selected == -1);
}

TEST_CASE("a hand-edited info background is clamped, or ignored when it is not four numbers", "[viewer][settings]") {
    const corpus::TempDir temp("settings_info_background");
    const std::array<float, 4> defaults = viewer::settings::Settings{}.info_background;

    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"info_background": [2, -1, 0.5, 1], "info_text_pixels": 8})";
    const viewer::settings::Settings loaded = viewer::settings::load(temp.path());
    CHECK(loaded.info_background == std::array<float, 4>{1.0f, 0.0f, 0.5f, 1.0f});
    CHECK(loaded.info_text_pixels == 10.0f); // the slider's least

    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"info_background": [1, 1, 1]})";
    CHECK(viewer::settings::load(temp.path()).info_background == defaults);
    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"info_background": [1, 1, "1", 1]})";
    CHECK(viewer::settings::load(temp.path()).info_background == defaults);
    std::ofstream(temp / viewer::settings::FILE_NAME) << R"({"info_background": "#ffffff"})";
    CHECK(viewer::settings::load(temp.path()).info_background == defaults);
}

TEST_CASE("scripts may copy unless the player says not, as a consent of Never said before", "[viewer][settings][regression]") {
    const corpus::TempDir temp("settings_scripts_clipboard");
    CHECK(viewer::settings::load(temp.path()).scripts_clipboard);

    // A file from before the checkbox: Never stopped scripts too, the others did not.
    writeFile(temp / viewer::settings::FILE_NAME, R"({"clipboard_consent": 2})");
    CHECK_FALSE(viewer::settings::load(temp.path()).scripts_clipboard);
    writeFile(temp / viewer::settings::FILE_NAME, R"({"clipboard_consent": 1})");
    CHECK(viewer::settings::load(temp.path()).scripts_clipboard);

    // Once saved, the checkbox's own value, whatever markers may do.
    writeFile(temp / viewer::settings::FILE_NAME, R"({"clipboard_consent": 2, "scripts_clipboard": true})");
    CHECK(viewer::settings::load(temp.path()).scripts_clipboard);
    viewer::settings::Settings settings;
    settings.scripts_clipboard = false;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    CHECK_FALSE(viewer::settings::load(temp.path()).scripts_clipboard);
}

TEST_CASE("markers are interacted with on the game's key until the player picks ours", "[viewer][settings]") {
    const corpus::TempDir temp("settings_custom_interact");
    CHECK_FALSE(viewer::settings::load(temp.path()).custom_interact_key);
    viewer::settings::Settings settings;
    settings.custom_interact_key = true;
    REQUIRE(viewer::settings::save(temp.path(), settings));
    CHECK(viewer::settings::load(temp.path()).custom_interact_key);
}

TEST_CASE("each pack's vertical offset is kept, past the slider's ends too", "[viewer][settings]") {
    const corpus::TempDir temp("settings_pack_offsets");
    CHECK(viewer::settings::load(temp.path()).pack_offsets.empty());
    viewer::settings::Settings settings;
    settings.pack_offsets = {{"a.taco", 2.5f}, {"sub/b.zip", 25.0f}, {"c.zip", -3.0f}};
    REQUIRE(viewer::settings::save(temp.path(), settings));
    CHECK(viewer::settings::load(temp.path()).pack_offsets == settings.pack_offsets);

    // What is no number is left out, and the rest read.
    writeFile(temp / viewer::settings::FILE_NAME, R"({"pack_offsets": {"a.taco": "high", "b.zip": 1}})");
    CHECK(viewer::settings::load(temp.path()).pack_offsets == std::map<std::string, float>{{"b.zip", 1.0f}});
}
