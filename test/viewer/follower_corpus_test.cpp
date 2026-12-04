// Teh's Trails' heart follower, walked frame by frame (walk.h).

#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>

#include <initializer_list>
#include <string>

#include "corpus.h"
#include "viewer/live/runtime.h"
#include "walk.h"

namespace {

using walk::Walk;

std::filesystem::path tehsTrails() {
    for (const std::filesystem::path& path : corpus::packs()) {
        if (path.filename() == "TehsTrails.taco") return path;
    }
    return {};
}

// Runs from 60 m out into the start heart of `start`, checks a follower carries its info, then on
// through each of `stops` in turn, a few seconds at each, then 80 m past the last: no follower is
// left, nor its info. The follower goes when the last stop, a plain icon with no behaviors, is
// focused; none ever was, so it stayed with the player, its info on screen, until the next heart.
void runHeart(int map, const char* start, std::initializer_list<const char*> stops) {
    const std::filesystem::path pack = tehsTrails();
    if (pack.empty()) SKIP("TehsTrails.taco is not in the corpus");

    Walk walk(pack, map);
    const viewer::runtime::LiveMarker& heart = walk.live.markers[walk.find(start)];
    REQUIRE(heart.marker.behaviors);
    REQUIRE(heart.marker.behaviors->info);
    const std::string info = *heart.marker.behaviors->info;
    glm::vec3 at = heart.marker.position;

    const glm::vec3 first_stop = walk.live.markers[walk.find(*stops.begin())].marker.position;
    const glm::vec3 behind = at + glm::normalize(glm::vec3(at.x - first_stop.x, 0.0f, at.z - first_stop.z)) * 60.0f;
    walk.run(behind, behind, 0.5);
    walk.run(behind, at, 1.0);
    CHECK(walk.made(info) >= 1);
    CHECK(walk.shown(info));

    glm::vec3 previous = at;
    for (const char* stop : stops) {
        previous = at;
        at = walk.live.markers[walk.find(stop)].marker.position;
        walk.run(previous, at, 3.0);
    }
    walk.run(at, at + glm::normalize(glm::vec3(at.x - previous.x, 0.0f, at.z - previous.z)) * 80.0f, 2.0);
    CHECK(walk.standing(info) == 0);
    CHECK_FALSE(walk.shown(info));
    CHECK(walk.engine->console.errors() == 0);
}

} // namespace

TEST_CASE("Teh's heart follower and its info go once its heart is done (corpus)", "[viewer][script][corpus][regression]") {
    // Teh_HeartFollower: map 15's "Kill bandits, Interact with feed", to its 100% heart.
    SECTION("to the finish heart") {
        runHeart(15, "7ZWdaPYnV0mZOiy+6Rttlw==", {"FU4XaRgni0CRpYjFe8J5rA=="});
    }
    // Teh_HeartFollower2: map 34's heart, its finish 7.7 m off, the closest pair in the pack; the
    // follower goes at the waypoint it points on to.
    SECTION("past the finish to the next waypoint") {
        runHeart(34, "Ro/w0DcxQkm2H/32p0Rccw==", {"Vdk6I5bNQ0mzEO/Dif71og==", "h63FZG19dUmUARsENIhedg=="});
    }
}
