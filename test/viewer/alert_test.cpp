// The message over the game, drawn into ImGui frames with no device: one at a time, a new one in
// place of the one showing, each fading out on its own time.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <optional>
#include <string>

#include "viewer/ui/alert.h"

using Catch::Approx;
using viewer::ui::alert::Alert;

namespace {

// ImGui frames at a time of the test's choosing, holding the message as the session does.
class AlertFrames
{
public:
    AlertFrames()
        : context(ImGui::CreateContext()) {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(1920.0f, 1080.0f);
        io.DeltaTime = 1.0f / 60.0f;
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    }
    ~AlertFrames() { ImGui::DestroyContext(context); }

    AlertFrames(const AlertFrames&) = delete;
    AlertFrames& operator=(const AlertFrames&) = delete;

    void show(const std::string& text, double now) { alert = Alert{text, now}; }

    // One frame at `now`, which lets the message go once it has faded, as the session does.
    void run(double now) {
        ImGui::NewFrame();
        if (alert && !viewer::ui::alert::draw(*alert, 1.0f, now)) alert.reset();
        ImGui::Render();
    }

    std::optional<Alert> alert;

private:
    ImGuiContext* context;
};

} // namespace

TEST_CASE("a message is whole for five seconds, then fades out over two and a half", "[alert]") {
    const Alert alert{"Copied", 10.0};
    CHECK(viewer::ui::alert::opacity(alert, 10.0) == 1.0f);
    CHECK(viewer::ui::alert::opacity(alert, 15.0) == 1.0f);
    CHECK(viewer::ui::alert::opacity(alert, 16.25) == Approx(1.0 - 0.125));
    CHECK(viewer::ui::alert::opacity(alert, 17.5) == 0.0f);
    CHECK(viewer::ui::alert::opacity(alert, 100.0) == 0.0f);
}

TEST_CASE("a second message takes the place of the first at once, and times out on its own", "[alert]") {
    AlertFrames frames;
    frames.show("Kill the drakes", 0.0);
    frames.run(0.0);
    frames.run(1.0);
    const ImGuiWindow* window = ImGui::FindWindowByName("##alert");
    REQUIRE(window);
    REQUIRE(window->Active);
    const float first_width = window->Size.x;

    // Shown at once and whole, while the first had most of its time left; centred on its own text.
    frames.show("Now loot the chest behind the waterfall", 2.0);
    frames.run(2.0);
    frames.run(2.1);
    REQUIRE(frames.alert);
    CHECK(frames.alert->text == "Now loot the chest behind the waterfall");
    CHECK(viewer::ui::alert::opacity(*frames.alert, 2.1) == 1.0f);
    CHECK(window->Size.x > first_width);
    CHECK(window->Pos.x + window->Size.x * 0.5f == Approx(1920.0f * 0.5f).margin(1.0f));
    CHECK(window->Pos.y == Approx(230.0f));

    // Its own seven and a half seconds, not the first's: still there when the first would be gone.
    frames.run(8.0);
    CHECK(frames.alert);
    frames.run(9.5);
    CHECK_FALSE(frames.alert);
    frames.run(9.6);
    CHECK_FALSE(window->Active);
}

TEST_CASE("a message lets the mouse through to the game", "[alert]") {
    AlertFrames frames;
    frames.show("Copied", 0.0);
    frames.run(0.0);
    const ImGuiWindow* window = ImGui::FindWindowByName("##alert");
    REQUIRE(window);
    ImGui::GetIO().MousePos = ImVec2(window->Pos.x + window->Size.x * 0.5f, window->Pos.y + window->Size.y * 0.5f);
    frames.run(0.1);
    frames.run(0.2);
    CHECK_FALSE(ImGui::GetIO().WantCaptureMouse);
}
