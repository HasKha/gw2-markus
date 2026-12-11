#pragma once

#include <imgui.h>

#include <glm/vec2.hpp>

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "viewer/game/mumble.h"
#include "viewer/live/runtime.h"
#include "viewer/maps/map.h"
#include "viewer/render/scene.h"

// What the minimap and the full map show: Pathing's FlatMap and each pathable's
// RenderToMiniMap, decided at Present and drawn into whichever draw list the frame has.
//
// **In continent space, with no view.** As the world scene carries no camera, this carries
// no MapScale, centre or rotation: those are read from MumbleLink where it is drawn, so a
// map being dragged does not trail a frame behind. What is decided here is what MumbleLink
// moving does not change within a frame — what shows, in what colour, in what order.
//
// **Two scenes while the full map is up**: the minimap's, under the map as it opens and closes
// over the compass, and the full map's. MumbleLink's compass fields describe the full map then,
// so the minimap's scene carries the compass as it last was (`MapScene::compass`).
//
// **Trails are laid on the continent once per live map**, not per frame: a map with every
// corpus pack installed has 180,000 trail points. A frame picks which trails show; the fade by
// height, which follows the player, is worked out where they are drawn.
namespace viewer::map_scene {

// Pathing's MapVisibilityLevel: Default follows each pathable's mapVisibility or
// miniMapVisibility; Always and Never override it.
enum class Visibility { Default, Always, Never };

struct Options {
    bool enabled = true; // "Show Markers on Maps"
    Visibility map_markers = Visibility::Default;
    Visibility map_trails = Visibility::Default;
    Visibility minimap_markers = Visibility::Default;
    Visibility minimap_trails = Visibility::Default;
    float map_opacity = 1.0f;
    float minimap_opacity = 1.0f;
    bool above_below = false;
    bool fade_far_trails = true;
    float trail_width = 2.0f; // Blish HUD's pixels
    int trail_animation_speed = 2; // how fast beads run along trails; 0 draws none
    bool show_hidden = false; // what behaviors filter is drawn too
};

// A marker on the map.
struct Icon {
    size_t layer = 0; // which of the layers the scene was built from it is in
    size_t marker = 0; // into that layer's LiveMap::markers
    ImTextureID texture = nullptr;
    ImU32 colour = IM_COL32_WHITE; // tint, alpha and the map's opacity
    glm::dvec2 continent{0.0};
    float size = 20.0f; // mapDisplaySize
    bool scale_with_zoom = true;
    int above_below = 0; // +1 well above the player, -1 well below, 0 neither or not shown
    float depth = 0.0f; // squared distance from the camera it was sorted by
};

// One stretch of a trail between two of its points.
struct Line {
    glm::dvec2 from{0.0};
    glm::dvec2 to{0.0};
    float height = 0.0f; // metres: the middle of the stretch, for the fade by height
    // Metres along the trail on the ground, from its first point to `from` and to `to`, counted
    // over every segment of it and not across the gaps between them: where the beads go.
    float along_from = 0.0f;
    float along_to = 0.0f;
};

// One trail's lines, and the continent box around them, to skip a trail off the map whole.
struct Path {
    size_t layer = 0; // whose TrailLines: MapScene::trails[layer]
    size_t trail = 0; // into that layer's LiveMap::trails
    size_t first = 0; // into TrailLines::lines
    size_t count = 0;
    glm::dvec2 min{0.0};
    glm::dvec2 max{0.0};
    ImU32 colour = IM_COL32_WHITE; // the trail's sample colour, before any opacity
    // Whether beads run along it: not for a trail with animSpeed="0", which a pack gives a trail with no direction.
    bool beads = true;
};

// Every trail of a live map, on the continent: one Path per LiveMap::trails, in that order. Only
// what scripts cannot change: a Path's colour here is left white, since scripts recolour trails
// from frame to frame (Teh's Trails greys all but the segment to follow), and build() takes it
// from the live trail.
struct TrailLines {
    std::vector<Line> lines;
    std::vector<Path> paths;
};

// Lays a live map's trails on the continent, and keeps them while its trails are the same.
class TrailCache
{
public:
    std::shared_ptr<const TrailLines> get(const runtime::LiveMap& live, const map::MapDetails& details);

private:
    int map_id = 0;
    uint64_t revision = 0;
    size_t trail_count = 0;
    const map::MapDetails* built_details = nullptr;
    std::shared_ptr<const TrailLines> lines;
};

// What MumbleLink says of the compass. While the full map is up the same fields describe the full
// map: CompassKeeper keeps the compass's.
struct Compass {
    int width = 0;
    int height = 0;
    double rotation = 0.0;
    bool rotating = false;
    bool top_right = false;
    double scale = 1.0;
    glm::dvec2 centre{0.0};
};
Compass compassOf(const MumbleState& mumble);
// `mumble` with `compass` in its compass fields and the full map down.
MumbleState withCompass(MumbleState mumble, const Compass& compass);

// The compass the minimap is drawn on, decided at Present. MumbleLink's compass fields and its
// IsMapOpen do not change on the same frame: seen in a recording, November 2026, a frame with
// IsMapOpen off still had the full map's fields, and drew the minimap at the full map's scale.
// So the compass is kept from the full map coming up until the fields are no longer the ones the
// full map last had.
class CompassKeeper
{
public:
    struct Kept {
        Compass compass;
        bool keep = false; // MumbleLink's fields are not the compass's: draw on `compass` whatever they say
    };
    Kept update(const MumbleState& mumble);

private:
    Compass compass;
    Compass full_map;
    bool keep = false;
};

struct MapScene {
    bool full_map = false; // which map it was decided for: the map's settings differ
    float ui_scale = 1.0f; // screen pixels per UI pixel, which the view is built with
    float opacity = 1.0f; // the map's opacity under its fade, for every line and icon
    // The minimap's: the compass it was built on, drawn on whenever MumbleLink has the full map up
    // as the scene is drawn, or `keep_compass` says its fields are not the compass's. A moment can
    // read MumbleLink after it changed and before the next Present built a scene for it.
    Compass compass;
    bool keep_compass = false;
    // The full map's, while it opens or closes: how many times larger than MumbleLink's view the
    // game draws its map (FullMapZoom). 1 once it is still.
    float zoom = 1.0f;
    float trail_width = 2.0f;
    bool fade_far_trails = true;
    int trail_animation_speed = 2;
    double bead_travel = 0.0; // metres the beads have moved along every trail: BeadKeeper's
    std::optional<double> bead_level; // the level they are drawn at, BeadKeeper's; the view's own when none
    glm::dvec2 units_per_metre{0.0}; // continent units per metre on the ground, east and north
    std::vector<std::shared_ptr<const TrailLines>> trails; // each layer's
    std::vector<Path> paths; // the trails that show, drawn first, under every icon
    std::vector<Icon> icons; // farthest from the camera first, as FlatMap sorts them
    // The game's above and below images, drawn on an icon's corner; none drawn while null.
    ImTextureID above = nullptr;
    ImTextureID below = nullptr;

    // What building it works in, kept with it so that a recycled scene builds without allocating.
    // Never read once it is built.
    struct Workspace {
        std::vector<DepthKey> keys; // the icons' sort
        std::vector<Icon> sorted; // the icons in that order, swapped in for them
    };
    Workspace workspace;
};

// Pathing's fade after the map opens or closes, or the interface is resized: 0.65 s from
// nothing to the map's opacity.
class FadeIn
{
public:
    // The fade at `seconds`, moving the start when the map or the interface changes.
    float update(const MumbleState& mumble, double seconds);

private:
    bool map_open = false;
    int ui_size = -1;
    double since = 0.0;
};

// The full map as the game draws it in a frame, which GoodRender reads from the client and hands
// its moments (good_render::Map): the game's own numbers, where FullMapZoom's are measured.
struct GameMap {
    bool closing = false;
    float zoom = 1.0f; // MapScene::zoom: 20 as it starts opening, 1 once open
    float fade = 1.0f; // the map's opacity
};

// What GoodRender's moments said of the full map in the frame being presented.
struct GameFrame {
    bool moment = false; // one came at all: the game drew its world
    std::optional<GameMap> map; // the map they handed, none with no map up or none read
};

// The game's full map opening and closing. It draws the map at the view MumbleLink describes and
// scales the whole picture, its icons too, about the screen's centre, linearly in the scale:
// opening, down to 1 a set time after IsMapOpen comes on; closing, up from 1 a little after the
// world comes back, while it fades out. The figures, and how they were measured, are beside them
// in map_scene.cpp.
//
// IsMapOpen only goes off well after the closing ends, so the closing is told by the world
// instead: the game stops drawing it once the map is fully open, and GoodRender's moments stop
// with it; they come back on the closing's first frame. Without GoodRender, or when the map
// closes before it was fully open, the closing is not seen and the map stays still until
// IsMapOpen goes off.
//
// **With GoodRender handing the game's own map**, none of that is estimated: its zoom and fade are
// the frame's. Once it has been handed this time the map is up, GoodRender is taken at its word
// until IsMapOpen goes off: a frame with no moment is the map fully open, and a moment with no
// map, after the closing, the map gone. Before, and without the service, the estimate stands.
class FullMapZoom
{
public:
    struct Frame {
        float zoom = 1.0f; // MapScene::zoom
        float opacity = 1.0f; // the closing's fade, under FadeIn's; the whole fade when `game`
        bool game = false; // the game's own, from GoodRender (GameMap), and not estimated
    };

    // At Present: whether MumbleLink has the full map up, whether a GoodRender moment came for the
    // world in the frame before (good_render_sink::Drawn::world), the time, and what GoodRender's
    // moments said of the map in the frame being presented, none without a service serving us.
    Frame update(bool map_open, bool world_drawn, double seconds, const std::optional<GameFrame>& game = std::nullopt);

private:
    // The figures' zoom and fade, as without GoodRender's map.
    Frame estimate(bool map_open, bool world_drawn, double seconds);

    std::optional<GameMap> game_map; // the last GoodRender handed since IsMapOpen came on
    bool was_open = false;
    double opened_at = 0.0;
    int frames_without_world = 0;
    std::optional<double> closing_at;
};

// One live map going onto the map.
struct Layer {
    const runtime::LiveMap* live = nullptr;
    const runtime::Visible* visible = nullptr; // runtime::visibleNodes over its nodes
    TextureLookup texture;
    TrailCache* trails = nullptr; // its own: a cache keeps one live map's lines
    // The pack open in the editor, whose cache drops an image whose file changes: its images are
    // looked up every frame rather than kept (LiveMarker::image).
    bool edited = false;
};

// Builds what the map shows of every layer on `details`' map, for the map MumbleLink has up:
// each layer's trails, then every icon sorted together. `opacity` is the fade-in; `ui_scale`
// how many screen pixels a UI pixel is.
void build(
    const std::vector<Layer>& layers,
    const map::MapDetails& details,
    const MumbleState& mumble,
    const Options& options,
    float opacity,
    float ui_scale,
    MapScene* out);

// The same over one live map, `visible` being runtime::visibleNodes and `trails` what keeps
// its lines from one frame to the next.
void build(
    const runtime::LiveMap& live,
    const runtime::Visible& visible,
    const map::MapDetails& details,
    const MumbleState& mumble,
    const Options& options,
    float opacity,
    float ui_scale,
    const TextureLookup& texture,
    TrailCache* trails,
    MapScene* out);

// How opaque `line` is drawn, the player at `player_height` metres: the scene's opacity, and
// with fade_far_trails half a percent less per metre between them, to no less than 0.15
// (StandardTrail.MiniMap.DrawSegment).
float lineOpacity(const MapScene& scene, const Line& line, float player_height);

// The beads Pathing 2.0 runs along a trail on the map to show which way it goes
// (StandardTrail.MiniMap.Glow), in metres along it (Line::along_from): bead k starts at
// `phase + k * spacing` and is `length` long.
//
// Their spacing is a power of two metres, so that zooming never slides one along its trail, and
// about 48 of Pathing's pixels. Between two powers the finer one is drawn, and every second bead,
// the ones the coarser lacks, fades into the trail by `fade` as the map zooms out towards the
// coarser: the beads left are the coarser's, so the change of level shows no jump. Bead k is one
// of the coarser's when k's parity is `coarse`. The level is the scene's bead_level, which a map at
// rest has eased to a whole one (BeadKeeper), or the view's own.
//
// Nothing when the scene's speed is 0, or `view` is too far out to say.
struct Beads {
    float phase = 0.0f;
    float spacing = 1.0f;
    float length = 0.0f;
    float fade = 0.0f; // 0 to 1
    long long coarse = 0; // 0 or 1
};
std::optional<Beads> beads(const MapScene& scene, const map::View& view);

// The beads of one map from frame to frame:
// - How far they have moved along every trail: at a steady speed on screen, Pathing's 6 of its pixels
//   a second per step of the setting, whatever the zoom. A speed tied to the spacing would jump with it.
// - Their level: the power of two metres they are spaced at, its fraction the fade (Beads). The map's
//   own while it zooms, and once it is still, eased to the nearest whole one, so that no bead stays half
//   faded on a map at rest. The minimap rests at whatever scale the player left it, seldom a whole level.
class BeadKeeper
{
public:
    // Sets `scene`'s bead_travel and bead_level at `seconds`, for it just built at MumbleLink's `map_scale`.
    void update(double map_scale, double seconds, MapScene* scene);

private:
    std::optional<double> last; // seconds
    double travel = 0.0;
    std::optional<double> level;
    std::optional<double> last_scale;
    double zoomed_at = std::numeric_limits<double>::lowest(); // seconds
};

// A bead's colour on a trail of `trail` colour: towards black on a light trail, towards white on a
// dark one, so it shows on either.
ImU32 beadColour(ImU32 trail);

// Where `icon` is drawn under `view`, as a box in screen pixels: Pathing's draw rectangle,
// which is also what the mouse is over. False when its centre is off the map, which Pathing
// draws nothing of.
bool iconRect(const Icon& icon, const map::View& view, glm::vec2* min, glm::vec2* max);

// Draws `scene` into `list` under `view`, the player at `player_height` metres, cut to the
// view's bounds by hand: a GoodRender list ignores clip rectangles. Then scaled by the scene's
// zoom about the bounds' middle, as the game scales its own map's picture.
void draw(ImDrawList* list, const MapScene& scene, const map::View& view, float player_height);

// The icon under `mouse`, the nearest one drawn last; null when none is.
const Icon* hovered(const MapScene& scene, const map::View& view, glm::vec2 mouse);

// The trail whose line passes nearest `mouse`, within a few pixels of the line's edge; of two as
// near, the one drawn last. Null when none does. Every line drawn is looked at, as many as a frame
// draws: for a click, not every frame.
const Path* hoveredTrail(const MapScene& scene, const map::View& view, glm::vec2 mouse);

// What the map's tooltip says of a marker: its name, and how far away, above or below it is.
// Empty `title` for none. The categories it sits in are the right-click menu's.
struct Tooltip {
    std::string title;
    std::string distance;
};

Tooltip tooltip(const runtime::LiveMarker& marker, const glm::vec3& player);

// The top left corner of a tooltip `size` big for the mouse at `mouse`, on a `display` that
// size. The game's cursor hangs down and right of its tip, by a size nothing reports and many
// players make large, so the tooltip keeps to where no cursor reaches: above and right of the
// tip, else left of it, never under it.
glm::vec2 tooltipPosition(glm::vec2 mouse, glm::vec2 size, glm::vec2 display);

// The scenes the sinks draw, each one atomic swap of a finished one, as the world's is: the
// minimap's always, the full map's while it is up and null otherwise.
//
// They are drawn in different places. The minimap goes under the game's windows at GoodRender's
// BEFORE_WINDOWS, so under the full map as it opens and closes over it. The full map goes over
// everything, in the overlay at Nexus's render: the game draws it after BEFORE_WINDOWS, and draws
// no world while it is fully open, so no moment fires then at all.
void publish(std::shared_ptr<const MapScene> minimap, std::shared_ptr<const MapScene> full_map);
std::shared_ptr<const MapScene> published(bool full_map);

// Draws the published minimap or full map under the view MumbleLink holds now, on a `display`
// that size: the minimap on its scene's compass while the full map is up, the full map only
// while MumbleLink has it up. Any thread: MumbleLink is read without its identity.
void drawPublished(ImDrawList* list, const Mumble::Data* mumble, glm::vec2 display, bool full_map);

} // namespace viewer::map_scene
