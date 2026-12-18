// The Marker Pack Library's rows: what each says went wrong reading its pack.

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "viewer/live/runtime.h"
#include "viewer/packs/library.h"
#include "viewer/packs/registry.h"
#include "viewer/ui/pack_catalog.h"

using namespace viewer;
using ui::pack_catalog::Issues;
using ui::pack_catalog::issuesOf;

TEST_CASE("a pack that read without a word has no issues", "[viewer][library]") {
    CHECK(issuesOf(registry::LoadedPack{}).lines.empty());
}

TEST_CASE("a pack missing something says so, and a pack all there only warns", "[viewer][library]") {
    registry::LoadedPack loaded;
    loaded.warnings = {{"a.xml", "Trail without a type attribute"}};
    Issues issues = issuesOf(loaded);
    CHECK_FALSE(issues.failed);
    CHECK(issues.title == "Loaded with 1 warning:");
    CHECK(issues.lines == std::vector<std::string>{"a.xml: Trail without a type attribute"});

    // A file that did not parse is an error, and comes before what is only a warning.
    loaded.warnings.push_back({"b.xml", "XML parse failed", true});
    issues = issuesOf(loaded);
    CHECK(issues.failed);
    CHECK(issues.title == "Error loading pack:");
    CHECK(issues.lines == std::vector<std::string>{"b.xml: XML parse failed", "a.xml: Trail without a type attribute"});

    registry::LoadedPack unread;
    unread.error = "Could not open archive";
    issues = issuesOf(unread);
    CHECK(issues.failed);
    CHECK(issues.lines == std::vector<std::string>{"Could not open archive"});
}

TEST_CASE("a pack with a warning for every marker lists a few and counts the rest", "[viewer][library]") {
    registry::LoadedPack loaded;
    for (int i = 0; i < 500; ++i) loaded.warnings.push_back({"a.xml", "POI without a type attribute"});
    loaded.warnings.push_back({"b.xml", "XML parse failed", true});

    const Issues issues = issuesOf(loaded);
    REQUIRE(issues.lines.size() == 21);
    CHECK(issues.lines.front() == "b.xml: XML parse failed");
    CHECK(issues.lines.back() == "And 481 more.");
}

TEST_CASE("a row finds its pack as it was read, and none before it is", "[viewer][library]") {
    const catalog::Library library;
    const std::vector<catalog::LocalPack> local = {{"packs/a.zip", 1}, {"packs/b.zip", 1}};
    std::vector<std::unique_ptr<runtime::InstalledPack>> installed;
    auto loaded = std::make_unique<registry::LoadedPack>();
    loaded->path = "packs/b.zip";
    installed.push_back(std::make_unique<runtime::InstalledPack>(std::move(loaded), "test"));

    const ui::pack_catalog::Listing listing = ui::pack_catalog::list(library, local, installed);
    REQUIRE(listing.rows.size() == 2);
    CHECK(listing.rows[0].loaded == nullptr);
    CHECK(listing.rows[1].loaded == installed[0]->loaded.get());
}
