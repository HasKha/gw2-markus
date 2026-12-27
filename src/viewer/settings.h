#pragma once

#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// The viewer's own settings, in `<addons>/Markus/viewer.json`.
namespace viewer::settings {

constexpr const char* FILE_NAME = "viewer.json";

// A GW2 API key the player registered: kept only once /v2/tokeninfo has said it is a key with
// the permissions api_key.h names.
struct ApiKey {
    std::string key;
    // /v2/account's name for the account it reads, "Name.1234"; empty for a key kept before
    // names were, until api_key::AccountNames has the API name it.
    std::string account;
};

// The keys registered, and the one the account's progress is asked with.
struct ApiKeys {
    std::vector<ApiKey> keys;
    int selected = -1; // into `keys`, -1 for none

    // The selected key, empty for none.
    std::string selectedKey() const;

    // Adds `key` at the end, or in the place of the one with its key or its account, which a new
    // key for that account replaces. A key added while none is selected is selected.
    void add(ApiKey key);

    // Gives `named` its account where its key is kept without one, leaving the selection and a
    // key already named alone. Whether one was named.
    bool setAccount(const ApiKey& named);

    // Selects the key kept for `account`, the account the game is logged into, as RTAPI names it;
    // a leading ':', as arcdps writes account names, is not part of it. Whether the selection
    // changed: not when no key is kept for it, or `account` is empty.
    bool selectAccount(std::string_view account);

    // Removes the key at `index`. The one selected is still selected; when it was this one, the
    // one after it is, or the one before when it was last, or none when it was the only one.
    void remove(size_t index);
};

struct Settings {
    // The pack import has been offered: it opens by itself on the first load only.
    bool import_offered = false;

    // Whether packs' Lua scripts run: Pathing's "Enable Lua Scripts", on by default as there.
    bool run_scripts = true;

    // Pathing's pack settings for behaviors (ModuleSettings.cs), with its defaults.
    bool allow_auto_hide = true; // "Allow Markers to Automatically Hide"
    bool allow_animation = true; // "Allow Markers to Animate": bounce
    // Ours: with GoodRender, what of the world hides what a pack leaves to the player, an
    // Occlusion. Its default, Characters, draws over terrain and under characters and the
    // game's UI; Blish HUD draws everything over all of them. Saved as "occlusion"; a file from
    // before it reads as its "behind_terrain" said, Scene when on and None otherwise, which is
    // what that player had rather than this default.
    int occlusion = 1;
    bool smart_categories = true; // "Enable Smart Categories": the menu leaves out other maps'
    bool show_interact_prompt = true; // "Allow Markers to Show Interact Gear On-Screen"
    bool achievement_tooltips = true; // "Show Tooltips for Achievements": over a category in the menu
    bool menu_select_all = true; // ours, "Show "Select All"": main_menu::Context::select_all
    bool menu_select_all_top = false; // ours, "At the top": main_menu::Context::select_all_top
    int clipboard_consent = 0; // behaviors::ClipboardConsent: Always, for markers' `copy`
    // Ours: whether scripts' User.SetClipboard copies. Pathing stops it only at a consent of
    // Never, which a file from before this setting reads as.
    bool scripts_clipboard = true;
    // Ours: markers are interacted with on our Custom Interact Key bind in Nexus rather than the
    // game's Interact. Nexus's API cannot say what a bind is set to, so the player says which.
    bool custom_interact_key = false;

    int info_display = 0; // InfoDisplay: Pathing's "Marker Info Display Mode"
    // Ours: the info box (ui::interaction). The defaults are near Pathing's InfoWindow at the
    // Normal interface size, its dark art at 0.9 opacity and its place at (300, 200) of Blish
    // HUD's pixels, with less room around the text than its label's 70, and the text at the 20 px
    // floor for text over the world.
    std::array<float, 4> info_background = {0.06f, 0.06f, 0.07f, 0.9f}; // RGBA, each 0 to 1
    float info_text_pixels = 20.0f;
    float info_margin = 40.0f; // screen pixels around the text
    float info_x = 270.0f; // its top-left corner, in screen pixels
    float info_y = 180.0f;
    bool info_movable = true; // dragged by the mouse, which it then takes from the game
    // Escape closes the box, as Pathing's UiStates does. Off, Escape is left to the game's own
    // windows, which it closes as well: the box goes only by its X or by walking away.
    bool info_close_on_escape = true;
    // Ours: the interact gear's top-left corner, in screen pixels. The default is where Pathing's
    // SmallInteract is on a 1920×1080 screen: AdvancedDefaults' InteractGearXOffset and YOffset,
    // 0.62 and 0.58 of it.
    float gear_x = 1190.0f;
    float gear_y = 626.0f;

    // Pathing's pack settings for the world, as WorldOptions takes them.
    // Where the menu is: in Nexus's own right-click menu, and behind an icon of ours in Nexus's
    // bar. The icon alone unless the player asks for both.
    bool menu_in_nexus = false;
    bool menu_icon = true;

    bool world_pathables = true;
    float max_opacity = 1.0f;
    float view_distance = 25000.0f;
    float view_fade = 200.0f; // ours, WorldOptions::view_fade; 0 cuts off at the view distance, as Pathing does
    float max_trail_speed = 10.0f;
    float marker_scale = 1.0f;
    bool combat_fade = true;
    float combat_fade_amount = 0.5f; // ours, WorldOptions::combat_fade_amount

    // Pathing's map settings (ModuleSettings.InitMapSettings), with its defaults. The
    // visibilities are map_scene::Visibility.
    bool map_pathables = true; // "Show Markers on Maps"
    int map_marker_visibility = 0; // on the full map
    int map_trail_visibility = 0;
    float map_opacity = 1.0f;
    int minimap_marker_visibility = 0;
    int minimap_trail_visibility = 0;
    float minimap_opacity = 1.0f;
    bool map_above_below = false; // "Show Above/Below Indicators"; on in Pathing, off here as the tooltip says the height
    bool map_fade_far_trails = true; // "Fade Trail Segments Which Are High Above or Below"
    bool map_tooltips = true;
    float map_trail_width = 2.0f; // Blish HUD's pixels, 0.5 to 4.5
    int map_trail_animation_speed = 2; // Pathing 2.0's "Trail Animation Speed on Maps", 0 to 10; 0 is off
    // Ours: what the maps take for the DPI scale the game draws them at (DpiScaling). Custom is
    // `map_dpi_custom`, a factor.
    int map_dpi_scaling = 1; // Nexus
    float map_dpi_custom = 1.0f;

    // Ours, the Development section's: a frame in which our own work takes more than
    // `slow_frame_ms` goes to Nexus's log (frame_log.h), once the player turns it on: on a slow
    // machine every frame could be one, a line a second in the log for as long as it plays. Our work
    // is a few tenths of a millisecond a frame, as the log shows in game; 10 ms is more than half a
    // frame at 60 fps. GoodRender and Community Challenge Mode log theirs the same way, at the same
    // threshold.
    bool log_slow_frames = false;
    float slow_frame_ms = 10.0f;

    // Ours: how far up each pack is drawn, in the game's units, which are inches, by its path in
    // our packs folder. A pack left where it is has no entry. Any number: the options' slider
    // stops at 10, but a value typed into it may be past either end.
    std::map<std::string, float> pack_offsets;

    // The player's GW2 API keys, one of them the one asked with. Saved as "api_keys" and
    // "api_key_selected"; a file from before them has its "api_key" read as the one key, selected.
    ApiKeys api_keys;
};

// Pathing's MarkerInfoDisplayMode.
enum class InfoDisplay { Default, WithoutBackground, Never };

// Where the maps' DPI scale comes from. The game scales its minimap and map by the system's
// DPI when its own DPI Scaling option is on, which neither MumbleLink nor Nexus says: Nexus's
// `Scaling` takes the DPI from an option of Nexus's own of that name, so it is right only when
// the player has set the two alike. The others are for when they are not.
enum class DpiScaling {
    None, // 1
    Nexus, // Nexus's Scaling, whole
    System, // the system's, always
    Custom, // map_dpi_custom
};

// Reads the settings in `folder`. Anything missing keeps its default.
Settings load(const std::filesystem::path& folder);

// False when the file could not be written.
[[nodiscard]] bool save(const std::filesystem::path& folder, const Settings& settings);

} // namespace viewer::settings
