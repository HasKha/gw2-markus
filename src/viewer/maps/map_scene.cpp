#include "viewer/maps/map_scene.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "viewer/live/bake.h"

namespace viewer::map_scene {

namespace {

std::atomic<std::shared_ptr<const MapScene>> latest_minimap;
std::atomic<std::shared_ptr<const MapScene>> latest_full_map;

// Blish HUD's pixels per UI pixel at the Normal interface size (GraphicsService.GetScaleRatio),
// which Pathing's sizes on the map are in: an icon's mapDisplaySize, a trail's width.
constexpr float kBlishPixel = 0.897f;

// FlatMap's fade-in, in seconds. About the game's own as the full map opens: from the recording
// FullMapZoom's figures come from, faint at 0.15 s and nearly whole at 0.6 s.
constexpr double kFadeSeconds = 0.65;

// FullMapZoom's figures, measured off two 60 fps recordings, November 2026, four openings and four
// closings, with scripts/measure_map_zoom.py.
// - The scale's rate, both ways: within 0.6 of this every time, the line missing no frame from 13
//   times down by more than 0.4.
// - When the opening lands, after the Present that sees IsMapOpen, so the scale it starts from,
//   which the closing goes no further than; and when the closing starts, after the Present that
//   sees the world back. Both carry how far the game's picture comes after our Present: our own
//   markers, drawn without it, ran 38-39 ms ahead opening and 42-43 ms closing. It may be a frame
//   or two of the game's pipeline rather than a time, which another frame rate would move.
// - The closing's fade, roughly: the map's edges against the settled map's, frame by frame, were
//   down to the world's noise by about this.
constexpr double kZoomPerSecond = 39.5;
constexpr double kZoomOpenSeconds = 0.54;
constexpr double kZoomMost = 1.0 + kZoomPerSecond * kZoomOpenSeconds;
constexpr double kZoomCloseDelay = 0.04;
constexpr double kCloseFadeSeconds = 0.4;

// StandardMarker.MiniMap: an icon this far above or below the player in metres says so, while
// the map is zoomed in further than this.
constexpr float kAboveBelowMetres = 30.0f;
constexpr double kAboveBelowMostScale = 2.0;
// The size of the above and below images, which Pathing draws at their own pixel size, in Blish
// HUD's pixels at MapScale 1.
constexpr float kAboveBelowSize = 16.0f;

// StandardTrail.MiniMap.DrawSegment: a stretch of trail fades by half a percent per metre
// between its height and the player's, to no less than this.
constexpr float kTrailFadePerMetre = 0.005f;
constexpr float kTrailFadeLeast = 0.15f;

// StandardTrail.MiniMap.Glow, in Blish HUD's pixels: a bead about every this many (Beads says how
// far from it); this long; moving this many a second per step of the speed setting; and its colour
// this far from the trail's towards black or white.
constexpr float kBeadSpacing = 48.0f;
constexpr float kBeadLength = 10.0f;
constexpr float kBeadStep = 6.0f;
constexpr float kBeadContrast = 0.6f;

// WorldUtil.WorldToGameCoord's inches to the metre, for how far away a marker is.
constexpr float kInchesPerMetre = 39.37f;

// Under one step of an 8-bit alpha.
constexpr float kInvisibleOpacity = 0.003f;

// Blish HUD's pixels per metre on the ground at MumbleLink's `map_scale`, east and north averaged, as
// TryCalculateGlowFrame projects a metre each way. Nothing when it is no usable number.
std::optional<double> blishPixelsPerMetre(const glm::dvec2& units_per_metre, double map_scale) {
    const double per_metre = (units_per_metre.x + units_per_metre.y) * 0.5 / (map_scale * kBlishPixel);
    if (per_metre > std::numeric_limits<float>::epsilon() && std::isfinite(per_metre)) return per_metre;
    return std::nullopt;
}

// `from` taken `t` of the way to `to`, channel by channel.
ImU32 mixColour(ImU32 from, ImU32 to, float t) {
    ImU32 out = 0;
    for (int shift : {IM_COL32_R_SHIFT, IM_COL32_G_SHIFT, IM_COL32_B_SHIFT, IM_COL32_A_SHIFT}) {
        const float a = static_cast<float>((from >> shift) & 0xFF);
        const float b = static_cast<float>((to >> shift) & 0xFF);
        out |= static_cast<ImU32>(std::lround(a + (b - a) * t)) << shift;
    }
    return out;
}

bool allowed(Visibility level, bool attribute) {
    if (level == Visibility::Always) return true;
    if (level == Visibility::Never) return false;
    return attribute;
}

// Blish HUD's Z-up position of a point in MumbleLink's space.
glm::vec3 toBlish(const glm::vec3& position) {
    return glm::vec3(position.x, position.z, position.y);
}

// A BakedMarker's position as Pathing's Position has it: without heightOffset, Blish HUD's axes.
glm::vec3 markerPosition(const BakedMarker& marker) {
    return toBlish(marker.position - glm::vec3(0.0f, marker.height_offset, 0.0f));
}

// What Pathing scales an icon down by: MapScale in its own pixels, or 1 for an icon that keeps
// its size whatever the zoom.
double zoomScale(const map::View& view, bool scale_with_zoom) {
    return scale_with_zoom ? view.map_scale * kBlishPixel : 1.0;
}

// Cuts the segment a→b to the box, Liang–Barsky. False when none of it is inside.
bool clipSegment(glm::vec2* a, glm::vec2* b, const glm::vec2& min, const glm::vec2& max) {
    const glm::vec2 d = *b - *a;
    float enter = 0.0f;
    float leave = 1.0f;
    const float p[4] = {-d.x, d.x, -d.y, d.y};
    const float q[4] = {a->x - min.x, max.x - a->x, a->y - min.y, max.y - a->y};
    for (int i = 0; i < 4; ++i) {
        if (p[i] == 0.0f) {
            if (q[i] < 0.0f) return false;
            continue;
        }
        const float t = q[i] / p[i];
        if (p[i] < 0.0f) {
            enter = std::max(enter, t);
        } else {
            leave = std::min(leave, t);
        }
        if (enter > leave) return false;
    }
    const glm::vec2 start = *a;
    *a = start + d * enter;
    *b = start + d * leave;
    return true;
}

// Whether every corner of the continent box lands on one side outside the bounds:
// StandardTrail.MiniMap.IsOutside.
// How wide a trail's line is drawn, in screen pixels. Whole ones: ImGui draws a line of whole
// pixels from the atlas's baked lines, anti-aliased by the texture, and any other as more triangles
// for its edges, twice the vertices (ImDrawList::AddPolyline).
float lineWidth(const MapScene& scene, const map::View& view) {
    return std::max(1.0f, std::round(scene.trail_width * view.ui_scale * kBlishPixel));
}

// How far `point` is from the segment from `a` to `b`.
float distanceToSegment(glm::vec2 point, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 d = b - a;
    const float length2 = glm::dot(d, d);
    const float t = length2 > 0.0f ? std::clamp(glm::dot(point - a, d) / length2, 0.0f, 1.0f) : 0.0f;
    return glm::distance(point, a + d * t);
}

bool outside(const map::View& view, const glm::dvec2& min, const glm::dvec2& max) {
    const glm::vec2 corners[4] = {
        map::project(view, min),
        map::project(view, glm::dvec2(max.x, min.y)),
        map::project(view, glm::dvec2(min.x, max.y)),
        map::project(view, max),
    };
    const auto all = [&corners](auto test) { return std::all_of(std::begin(corners), std::end(corners), test); };
    return all([&](const glm::vec2& c) { return c.x < view.min.x; }) || all([&](const glm::vec2& c) { return c.x >= view.max.x; }) ||
           all([&](const glm::vec2& c) { return c.y < view.min.y; }) || all([&](const glm::vec2& c) { return c.y >= view.max.y; });
}

// Draws the image over [min, max], cut to the view's bounds, its uvs cut with it.
void drawClippedImage(ImDrawList* list, ImTextureID texture, glm::vec2 min, glm::vec2 max, ImU32 colour, const map::View& view) {
    const glm::vec2 size = max - min;
    if (size.x <= 0.0f || size.y <= 0.0f) return;
    const glm::vec2 cut_min = glm::max(min, view.min);
    const glm::vec2 cut_max = glm::min(max, view.max);
    if (cut_min.x >= cut_max.x || cut_min.y >= cut_max.y) return;
    const glm::vec2 uv_min = (cut_min - min) / size;
    const glm::vec2 uv_max = (cut_max - min) / size;
    list->AddImage(
        texture,
        ImVec2(cut_min.x, cut_min.y),
        ImVec2(cut_max.x, cut_max.y),
        ImVec2(uv_min.x, uv_min.y),
        ImVec2(uv_max.x, uv_max.y),
        colour);
}

// "##,###": thousands grouped, no decimals, and nothing at all for zero.
std::string groupedInteger(double value) {
    const long long whole = std::llround(value);
    if (whole == 0) return "";
    std::string digits = std::to_string(whole < 0 ? -whole : whole);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<size_t>(i), ",");
    return whole < 0 ? "-" + digits : digits;
}

} // namespace

std::shared_ptr<const TrailLines> TrailCache::get(const runtime::LiveMap& live, const map::MapDetails& details) {
    // Trails come from the packs alone, so the map and the packs it was built from say
    // whether they are the same ones; a script can remove one, which a frame skips.
    if (lines && live.map_id == map_id && live.revision == revision && live.trails.size() == trail_count && &details == built_details) {
        return lines;
    }
    auto built = std::make_shared<TrailLines>();
    built->paths.reserve(live.trails.size());
    for (const runtime::LiveTrail& live_trail : live.trails) {
        const BakedTrail& trail = live_trail.trail;
        Path path;
        path.trail = built->paths.size();
        path.first = built->lines.size();
        path.min = glm::dvec2(std::numeric_limits<double>::max());
        path.max = glm::dvec2(std::numeric_limits<double>::lowest());
        if (trail.geometry) {
            float along = 0.0f;
            for (const pack::trl::Segment& segment : trail.geometry->segments) {
                for (size_t i = 0; i + 1 < segment.points.size(); ++i) {
                    const glm::vec3& from = segment.points[i];
                    const glm::vec3& to = segment.points[i + 1];
                    // MumbleLink's y is up.
                    const float ground = glm::length(glm::vec2(to.x - from.x, to.z - from.z));
                    const Line line{
                        map::continentPosition(details, from),
                        map::continentPosition(details, to),
                        (from.y + to.y) * 0.5f,
                        along,
                        along + ground};
                    along += ground;
                    path.min = glm::min(path.min, glm::min(line.from, line.to));
                    path.max = glm::max(path.max, glm::max(line.from, line.to));
                    built->lines.push_back(line);
                }
            }
        }
        path.count = built->lines.size() - path.first;
        built->paths.push_back(path);
    }
    map_id = live.map_id;
    revision = live.revision;
    trail_count = live.trails.size();
    built_details = &details;
    lines = std::move(built);
    return lines;
}

float FadeIn::update(const MumbleState& mumble, double seconds) {
    if (mumble.is_map_open != map_open || mumble.ui_size != ui_size) {
        map_open = mumble.is_map_open;
        ui_size = mumble.ui_size;
        since = seconds;
    }
    return static_cast<float>(std::clamp((seconds - since) / kFadeSeconds, 0.0, 1.0));
}

FullMapZoom::Frame FullMapZoom::update(bool map_open, bool world_drawn, double seconds, const std::optional<GameFrame>& game) {
    // Kept going under the game's map too, so it carries on where GoodRender stops handing one.
    const Frame estimated = estimate(map_open, world_drawn, seconds);
    if (!map_open) {
        game_map.reset();
        return estimated;
    }
    if (game && game->map) {
        game_map = game->map;
        return Frame{game_map->zoom, game_map->fade, true};
    }
    if (game && game_map) {
        // No world is the map fully open over it. A moment with no map after the closing is the
        // closing played out; before, a frame GoodRender could not read the map in, which keeps the last.
        if (!game->moment) return Frame{1.0f, 1.0f, true};
        return Frame{game_map->zoom, game_map->closing ? 0.0f : game_map->fade, true};
    }
    return estimated;
}

FullMapZoom::Frame FullMapZoom::estimate(bool map_open, bool world_drawn, double seconds) {
    if (!map_open) {
        was_open = false;
        frames_without_world = 0;
        closing_at.reset();
        return Frame{};
    }
    if (!was_open) {
        frames_without_world = 0;
        closing_at.reset();
        was_open = true;
        opened_at = seconds;
    }

    // Frames in a row without the world, once the opening is done, that say the map is fully up;
    // more than one, so a frame GoodRender happened to miss is not taken for it.
    constexpr int kFramesWithoutWorld = 3;
    if (!closing_at && seconds - opened_at >= kZoomOpenSeconds) {
        if (!world_drawn) {
            ++frames_without_world;
        } else if (frames_without_world >= kFramesWithoutWorld) {
            closing_at = seconds;
        } else {
            frames_without_world = 0;
        }
    }

    Frame frame;
    if (closing_at) {
        const double closing = std::max(0.0, seconds - *closing_at - kZoomCloseDelay);
        frame.zoom = static_cast<float>(std::min(kZoomMost, 1.0 + kZoomPerSecond * closing));
        frame.opacity = static_cast<float>(std::clamp(1.0 - closing / kCloseFadeSeconds, 0.0, 1.0));
    } else {
        frame.zoom = static_cast<float>(1.0 + kZoomPerSecond * std::max(0.0, kZoomOpenSeconds - (seconds - opened_at)));
    }
    return frame;
}

Compass compassOf(const MumbleState& mumble) {
    Compass compass;
    compass.width = mumble.compass_width;
    compass.height = mumble.compass_height;
    compass.rotation = mumble.compass_rotation;
    compass.rotating = mumble.is_compass_rotation_enabled;
    compass.top_right = mumble.is_compass_top_right;
    compass.scale = mumble.map_scale;
    compass.centre = mumble.map_center;
    return compass;
}

MumbleState withCompass(MumbleState mumble, const Compass& compass) {
    mumble.compass_width = compass.width;
    mumble.compass_height = compass.height;
    mumble.compass_rotation = compass.rotation;
    mumble.is_compass_rotation_enabled = compass.rotating;
    mumble.is_compass_top_right = compass.top_right;
    mumble.map_scale = compass.scale;
    mumble.map_center = compass.centre;
    mumble.is_map_open = false;
    return mumble;
}

CompassKeeper::Kept CompassKeeper::update(const MumbleState& mumble) {
    const Compass now = compassOf(mumble);
    if (mumble.is_map_open) {
        full_map = now;
        keep = true;
    } else if (!keep || now.scale != full_map.scale || now.centre != full_map.centre) {
        // Exactly the full map's last scale and centre is its fields not yet given back; the
        // compass's own being those to the bit does not happen.
        keep = false;
        compass = now;
    }
    return Kept{compass, keep};
}

void build(
    const std::vector<Layer>& layers,
    const map::MapDetails& details,
    const MumbleState& mumble,
    const Options& options,
    float opacity,
    float ui_scale,
    MapScene* out) {
    out->full_map = mumble.is_map_open;
    out->ui_scale = ui_scale;
    out->compass = compassOf(mumble);
    out->keep_compass = false;
    out->zoom = 1.0f;
    out->trail_width = options.trail_width;
    out->fade_far_trails = options.fade_far_trails;
    out->trail_animation_speed = options.trail_animation_speed;
    out->units_per_metre = details.continent_size / details.map_size * static_cast<double>(kInchesPerMetre);
    out->opacity = 0.0f;
    out->trails.clear();
    out->paths.clear();
    out->icons.clear();

    if (!options.enabled) return;
    // Pathing's ignore.yaml, Compass and Map alike: the Super Adventure Box's lobby and its two
    // worlds, which have no minimap or map of the usual kind to draw on.
    constexpr int kNoMapDrawn[] = {935, 895, 934};
    if (std::find(std::begin(kNoMapDrawn), std::end(kNoMapDrawn), mumble.map_id) != std::end(kNoMapDrawn)) return;
    // FlatMap's override opacity, under the fade.
    out->opacity = opacity * (out->full_map ? options.map_opacity : options.minimap_opacity);
    if (out->opacity <= kInvisibleOpacity) return;

    const Visibility marker_level = out->full_map ? options.map_markers : options.minimap_markers;
    const Visibility trail_level = out->full_map ? options.map_trails : options.minimap_trails;
    const float player_height = mumble.player_position.z;
    const glm::vec3 camera = mumble.camera_position;

    for (size_t layer = 0; layer < layers.size(); ++layer) {
        const runtime::LiveMap& live = *layers[layer].live;
        const runtime::Visible& visible = *layers[layer].visible;
        const TextureLookup& texture = layers[layer].texture;

        const std::shared_ptr<const TrailLines> lines = layers[layer].trails->get(live, details);
        out->trails.push_back(lines);
        for (size_t i = 0; i < live.trails.size(); ++i) {
            const runtime::LiveTrail& live_trail = live.trails[i];
            const BakedTrail& trail = live_trail.trail;
            if (live_trail.removed || lines->paths[i].count == 0 || !runtime::nodeVisible(live_trail.node, visible)) continue;
            if (live_trail.behavior.filtered && !options.show_hidden) continue;
            if (!allowed(trail_level, out->full_map ? trail.map_visibility : trail.minimap_visibility)) continue;
            Path path = lines->paths[i];
            path.layer = layer;
            path.colour = trail.sample_colour; // what Pathing draws a trail with on the map: never its alpha
            path.beads = trail.anim_speed != 0.0f;
            out->paths.push_back(path);
        }

        for (size_t i = 0; i < live.markers.size(); ++i) {
            const runtime::LiveMarker& live_marker = live.markers[i];
            const BakedMarker& marker = live_marker.marker;
            if (live_marker.removed || !runtime::nodeVisible(live_marker.node, visible)) continue;
            if (live_marker.behavior.filtered && !options.show_hidden) continue;
            if (!allowed(marker_level, out->full_map ? marker.map_visibility : marker.minimap_visibility)) continue;
            const ImTextureID image = keptImage(texture, layers[layer].edited, live_marker.texture_pack, marker.icon, &live_marker.image);
            if (!image) continue;

            const glm::vec3 position = markerPosition(marker);
            Icon icon;
            icon.layer = layer;
            icon.marker = i;
            icon.texture = image;
            icon.colour = applyOpacity(marker.tint, marker.alpha * out->opacity);
            icon.continent = map::continentPosition(details, marker.position);
            icon.size = marker.map_display_size;
            icon.scale_with_zoom = marker.scale_on_map_with_zoom;
            if (options.above_below) {
                const float rise = position.z - player_height;
                if (std::abs(rise) > kAboveBelowMetres) icon.above_below = rise > 0.0f ? 1 : -1;
            }
            const glm::vec3 d = position - camera;
            icon.depth = glm::dot(d, d);
            out->icons.push_back(icon);
        }
    }
    // Farthest first, so the nearest lands on top, the packs' order kept between equals. Gathered into a list of the
    // workspace's, and swapped in, so neither allocates once grown.
    std::vector<DepthKey>& keys = out->workspace.keys;
    std::vector<Icon>& sorted = out->workspace.sorted;
    backToFront(out->icons, &keys);
    sorted.clear();
    for (const DepthKey& key : keys) sorted.push_back(out->icons[key.index]);
    out->icons.swap(sorted);
}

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
    MapScene* out) {
    build({Layer{&live, &visible, texture, trails}}, details, mumble, options, opacity, ui_scale, out);
}

bool iconRect(const Icon& icon, const map::View& view, glm::vec2* min, glm::vec2* max) {
    const glm::vec2 location = map::project(view, icon.continent);
    if (!view.contains(location)) return false;
    // mapDisplaySize Blish HUD pixels, shrunk by the zoom, in screen pixels.
    const float size = static_cast<float>(icon.size * view.ui_scale * kBlishPixel / zoomScale(view, icon.scale_with_zoom));
    *min = location - glm::vec2(size * 0.5f);
    *max = location + glm::vec2(size * 0.5f);
    return true;
}

float lineOpacity(const MapScene& scene, const Line& line, float player_height) {
    if (!scene.fade_far_trails) return scene.opacity;
    return scene.opacity * std::clamp(1.0f - std::abs(line.height - player_height) * kTrailFadePerMetre, kTrailFadeLeast, 1.0f);
}

std::optional<Beads> beads(const MapScene& scene, const map::View& view) {
    if (scene.trail_animation_speed <= 0) return std::nullopt;
    const std::optional<double> per_metre = blishPixelsPerMetre(scene.units_per_metre, view.map_scale);
    if (!per_metre) return std::nullopt;

    // Which power of two metres kBeadSpacing pixels are, the finer of the two either side and how far on to the other.
    const double level = scene.bead_level.value_or(std::log2(kBeadSpacing / *per_metre));
    const double spacing = std::exp2(std::floor(level));
    Beads beads;
    beads.phase = static_cast<float>(std::fmod(scene.bead_travel, spacing));
    beads.spacing = static_cast<float>(spacing);
    beads.length = static_cast<float>(kBeadLength / *per_metre);
    beads.fade = static_cast<float>(level - std::floor(level));
    // The coarser's beads start at the travel's remainder by twice the spacing: bead 0 when that is under one spacing.
    beads.coarse = std::fmod(scene.bead_travel, spacing * 2.0) < spacing ? 0 : 1;
    return beads;
}

void BeadKeeper::update(double map_scale, double seconds, MapScene* scene) {
    // Every spacing a level can have divides this, so the travel kept under it puts every bead where it was.
    constexpr double kWrap = 1048576.0; // 2^20 metres
    // The map is taken to be zooming while its scale changed this recently, so that a frame or two of a zoom
    // MumbleLink holds the same scale for is not taken for the end of it.
    constexpr double kStillAfter = 0.1;
    // How many levels a second the level drawn moves: fast enough to keep up with a zoom, a step of the mouse wheel
    // playing out over a fraction of a second, and gently once the map is still. Chosen by eye, not measured.
    constexpr double kFollowLevels = 8.0;
    constexpr double kSettleLevels = 2.0;

    const double elapsed = last ? std::max(0.0, seconds - *last) : 0.0;
    last = seconds;
    if (const std::optional<double> per_metre = blishPixelsPerMetre(scene->units_per_metre, map_scale)) {
        if (scene->trail_animation_speed > 0) {
            travel = std::fmod(travel + elapsed * scene->trail_animation_speed * kBeadStep / *per_metre, kWrap);
        }

        if (last_scale && *last_scale != map_scale) zoomed_at = seconds;
        last_scale = map_scale;
        const double exact = std::log2(kBeadSpacing / *per_metre);
        const bool zooming = seconds - zoomed_at < kStillAfter;
        const double target = zooming ? exact : std::nearbyint(exact);
        const double step = (zooming ? kFollowLevels : kSettleLevels) * elapsed;
        level = level ? *level + std::clamp(target - *level, -step, step) : std::nearbyint(exact);
    }
    scene->bead_travel = travel;
    scene->bead_level = level;
}

ImU32 beadColour(ImU32 trail) {
    const auto channel = [trail](int shift) { return static_cast<float>((trail >> shift) & 0xFF); };
    const float r = channel(IM_COL32_R_SHIFT);
    const float g = channel(IM_COL32_G_SHIFT);
    const float b = channel(IM_COL32_B_SHIFT);
    const float a = channel(IM_COL32_A_SHIFT);
    // Rec. 709's luma.
    const float target = (0.2126f * r + 0.7152f * g + 0.0722f * b) / 255.0f > 0.5f ? 0.0f : 255.0f;
    // XNA's Color.Lerp, which cuts each channel to a whole number; alpha goes towards opaque.
    const auto lerp = [](float from, float to) { return static_cast<ImU32>(from + (to - from) * kBeadContrast); };
    return IM_COL32(lerp(r, target), lerp(g, target), lerp(b, target), lerp(a, 255.0f));
}

void draw(ImDrawList* list, const MapScene& scene, const map::View& view, float player_height) {
    const float blish_pixel = view.ui_scale * kBlishPixel;
    const int first_vertex = list->VtxBuffer.Size;

    // A stretch ending within this many pixels of where the last line drawn ends is joined onto the next, which is
    // drawn from there: zoomed out, a map's hundreds of thousands of points land on a few thousand pixels, and a line a
    // fraction of a pixel long costs as much as any. What is drawn strays from the trail by under this.
    constexpr float kLeastPixels = 1.0f;

    const float width = lineWidth(scene, view);
    const std::optional<Beads> scene_beads = beads(scene, view);
    // Draws `from` to `to` in `colour`, the part inside the bounds.
    const auto drawLine = [&](glm::vec2 from, glm::vec2 to, ImU32 colour) {
        if (clipSegment(&from, &to, view.min, view.max)) list->AddLine(ImVec2(from.x, from.y), ImVec2(to.x, to.y), colour, width);
    };
    for (const Path& path : scene.paths) {
        if (outside(view, path.min, path.max)) continue;
        const std::vector<Line>& lines = scene.trails[path.layer]->lines;
        const size_t end = path.first + path.count;
        // A segment of the trail starts where the one before it did not end, and is never joined to it.
        const auto segmentStarts = [&](size_t i) { return i == path.first || lines[i].from != lines[i - 1].to; };
        const auto segmentEnds = [&](size_t i) { return i + 1 == end || lines[i + 1].from != lines[i].to; };

        // The beads are the trail's own lines, cut where a bead starts and ends and each part drawn once in its colour:
        // laid over the trail instead, a bead cut its corners where its lines and the trail's were joined at different
        // points, and its edge pixels let the trail's colour through. Over the corpus's busiest maps, zoomed all the way
        // out, they add a tenth to a third to the full map's drawing ([.bench], December 2026, alternated with runs
        // without them: one run to the next differs by as much).
        const Beads* bead = scene_beads && path.beads ? &*scene_beads : nullptr;
        const ImU32 bead_colour = beadColour(path.colour);
        const ImU32 faded_colour = bead ? mixColour(bead_colour, path.colour, bead->fade) : bead_colour;
        const auto beginning = [&](long long k) { return bead->phase + static_cast<float>(k) * bead->spacing; };
        // The first bead that ends after the line being drawn begins: the trail's lines run on along it, so this only
        // moves on.
        long long first = bead ? static_cast<long long>(std::floor((lines[path.first].along_from - bead->phase) / bead->spacing)) - 1 : 0;
        // Draws the trail from `from`, `from_along` metres along it, to `to`, in its colour and its beads'.
        const auto drawStretch = [&](glm::vec2 from, float from_along, glm::vec2 to, float to_along, float opacity) {
            const ImU32 trail_shade = applyOpacity(path.colour, opacity);
            if (bead) {
                while (beginning(first) + bead->length <= from_along) ++first;
            }
            // Most of a trail is between beads.
            if (bead && to_along > from_along && beginning(first) < to_along) {
                float drawn = from_along; // how far along it is drawn
                const auto point = [&](float along) { return glm::mix(from, to, (along - from_along) / (to_along - from_along)); };
                for (long long k = first; beginning(k) < to_along; ++k) {
                    // A bead faded all the way into the trail is the trail.
                    const ImU32 colour = (k & 1) == bead->coarse ? bead_colour : faded_colour;
                    const float begins = std::max(beginning(k), from_along);
                    const float ends = std::min(beginning(k) + bead->length, to_along);
                    if (colour != path.colour && ends > begins) {
                        if (begins > drawn) drawLine(point(drawn), point(begins), trail_shade);
                        drawLine(point(begins), ends < to_along ? point(ends) : to, applyOpacity(colour, opacity));
                        drawn = ends;
                    }
                }
                if (drawn < to_along) drawLine(point(drawn), to, trail_shade);
            } else {
                drawLine(from, to, trail_shade);
            }
        };

        glm::vec2 start(0.0f); // where the next line drawn starts, on screen and along the trail
        float start_along = 0.0f;
        for (size_t i = path.first; i < end; ++i) {
            const Line& line = lines[i];
            if (segmentStarts(i)) {
                start = map::project(view, line.from);
                start_along = line.along_from;
            }
            const glm::vec2 reached = map::project(view, line.to);
            if (segmentEnds(i) || glm::distance(start, reached) >= kLeastPixels) {
                drawStretch(start, start_along, reached, line.along_to, lineOpacity(scene, line, player_height));
                start = reached;
                start_along = line.along_to;
            }
        }
    }

    for (const Icon& icon : scene.icons) {
        glm::vec2 min, max;
        if (!iconRect(icon, view, &min, &max)) continue;
        drawClippedImage(list, icon.texture, min, max, icon.colour, view);

        const double zoom = zoomScale(view, icon.scale_with_zoom);
        const ImTextureID indicator = icon.above_below > 0 ? scene.above : scene.below;
        if (icon.above_below == 0 || !indicator || zoom >= kAboveBelowMostScale) continue;
        // In the icon's top right corner, at the icon's own scale; as opaque as the map, whatever
        // the marker's alpha or tint, as Pathing draws it.
        const float size = static_cast<float>(kAboveBelowSize * blish_pixel / zoom);
        const glm::vec2 corner(max.x - size, min.y);
        drawClippedImage(list, indicator, corner, corner + glm::vec2(size), applyOpacity(IM_COL32_WHITE, scene.opacity), view);
    }

    // The whole picture scaled, as the game scales its map's, icons and all: what is outside the
    // bounds at the view MumbleLink describes is outside them zoomed too.
    if (scene.zoom != 1.0f) {
        const ImVec2 middle((view.min.x + view.max.x) * 0.5f, (view.min.y + view.max.y) * 0.5f);
        for (int i = first_vertex; i < list->VtxBuffer.Size; ++i) {
            ImVec2& pos = list->VtxBuffer[i].pos;
            pos = ImVec2(middle.x + (pos.x - middle.x) * scene.zoom, middle.y + (pos.y - middle.y) * scene.zoom);
        }
    }
}

const Icon* hovered(const MapScene& scene, const map::View& view, glm::vec2 mouse) {
    if (!view.contains(mouse)) return nullptr;
    for (auto it = scene.icons.rbegin(); it != scene.icons.rend(); ++it) {
        glm::vec2 min, max;
        if (iconRect(*it, view, &min, &max) && mouse.x >= min.x && mouse.y >= min.y && mouse.x < max.x && mouse.y < max.y) {
            return &*it;
        }
    }
    return nullptr;
}

const Path* hoveredTrail(const MapScene& scene, const map::View& view, glm::vec2 mouse) {
    // Beyond the line's edge, so a thin trail can be hit without aiming at its pixel.
    constexpr float kSlack = 4.0f;

    if (!view.contains(mouse)) return nullptr;
    const float reach = lineWidth(scene, view) * 0.5f + kSlack;
    const Path* nearest = nullptr;
    float nearest_distance = reach;
    for (const Path& path : scene.paths) {
        if (outside(view, path.min, path.max)) continue;
        const std::vector<Line>& lines = scene.trails[path.layer]->lines;
        for (size_t i = path.first; i < path.first + path.count; ++i) {
            const float distance = distanceToSegment(mouse, map::project(view, lines[i].from), map::project(view, lines[i].to));
            if (distance <= nearest_distance) {
                nearest = &path;
                nearest_distance = distance;
            }
        }
    }
    return nearest;
}

Tooltip tooltip(const runtime::LiveMarker& marker, const glm::vec3& player) {
    Tooltip tip;
    tip.title = marker.marker.tip_name;
    if (tip.title.empty()) return tip;

    const glm::vec3 position = markerPosition(marker.marker);
    const std::string away = groupedInteger(glm::distance(position, player) * kInchesPerMetre);
    tip.distance = (away.empty() ? "0" : away) + " away";
    // How far up or down, in the same units; nothing when level, as groupedInteger says.
    const float rise = position.z - player.z;
    const std::string height = groupedInteger(std::abs(rise) * kInchesPerMetre);
    if (!height.empty()) tip.distance += ", " + height + (rise > 0.0f ? " above" : " below");
    return tip;
}

glm::vec2 tooltipPosition(glm::vec2 mouse, glm::vec2 size, glm::vec2 display) {
    // Between the cursor's tip and the tooltip, enough that they never touch.
    constexpr float kGap = 6.0f;

    glm::vec2 position(mouse.x + kGap, mouse.y - kGap - size.y);
    if (position.x + size.x > display.x || position.y < 0.0f) {
        position.x = std::max(0.0f, mouse.x - kGap - size.x);
        position.y = std::clamp(position.y, 0.0f, std::max(0.0f, display.y - size.y));
    }
    return position;
}

void publish(std::shared_ptr<const MapScene> minimap, std::shared_ptr<const MapScene> full_map) {
    latest_minimap.store(std::move(minimap));
    latest_full_map.store(std::move(full_map));
}

std::shared_ptr<const MapScene> published(bool full_map) {
    return full_map ? latest_full_map.load() : latest_minimap.load();
}

void drawPublished(ImDrawList* list, const Mumble::Data* mumble, glm::vec2 display, bool full_map) {
    const std::shared_ptr<const MapScene> scene = published(full_map);
    if (!scene) return;
    MumbleState state = contextState(mumble);
    if (full_map) {
        // The frame the map went down on draws nothing of it.
        if (!state.is_map_open) return;
    } else if (state.is_map_open || scene->keep_compass) {
        state = withCompass(std::move(state), scene->compass);
    }
    if (const std::optional<map::View> view = map::view(state, display, scene->ui_scale)) {
        draw(list, *scene, *view, state.player_position.z);
    }
}

} // namespace viewer::map_scene
