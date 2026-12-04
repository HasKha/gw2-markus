// Hero's pack's countdowns, walked (walk.h): scripts/utility/countdown.lua turns a marker's icon
// into the seconds left of its resetlength, one Assets/Numbers image a second, then back.

#include <catch2/catch_test_macros.hpp>

#include <string>

#include "corpus.h"
#include "walk.h"

namespace {

bool countingDown(const viewer::runtime::LiveMarker& marker) {
    return marker.marker.icon.starts_with("Assets/Numbers/");
}

} // namespace

TEST_CASE("Hero's adrenal shroom counts down again once its countdown has ended (corpus)", "[viewer][script][corpus][regression]") {
    const std::filesystem::path pack = corpus::pack("hero.blish.pack.zip");
    if (pack.empty()) SKIP("hero.blish.pack.zip is not in the corpus");

    // Spirit Vale's Spirit Run: HMP.W1_B2.c4, autotrigger within 2.075 m, resetlength 30, and
    // script-trigger="hmpCountdown". An ended countdown leaves 0 in its slot, whose .Guid the next
    // trigger reads: nil under NeoLua (operators.cpp's memberOfValue).
    walk::Walk walk(pack, 1062);
    const size_t index = walk.find("NIW2g7fU3EeVJUnFVGizFg==");
    const viewer::runtime::LiveMarker& shroom = walk.live.markers[index];
    const std::string idle = shroom.marker.icon;
    const glm::vec3 on = shroom.marker.position;
    const glm::vec3 off = on + glm::vec3(10.0f, 0.0f, 0.0f);

    walk.run(off, off, 1.0);
    CHECK_FALSE(countingDown(shroom));

    walk.run(off, on, 2.0);
    CHECK(countingDown(shroom));

    walk.run(on, off, 35.0);
    CHECK(shroom.marker.icon == idle);

    walk.run(off, on, 2.0);
    CHECK(countingDown(shroom));
    CHECK(walk.engine->console.errors() == 0);
}
