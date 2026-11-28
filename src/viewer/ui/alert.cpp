#include "viewer/ui/alert.h"

#include <imgui.h>

#include <algorithm>

#include "viewer/ui/fonts.h"
#include "viewer/ui/style.h"

namespace viewer::ui::alert {

float opacity(const Alert& alert, double now) {
    // From Nexus's CAlerts::Render: whole for 5 seconds, then ImAnimate's InCubic from 1 to 0
    // over 2.5.
    constexpr double kWhole = 5.0;
    constexpr double kFade = 2.5;

    const double faded = std::clamp((now - alert.shown_at - kWhole) / kFade, 0.0, 1.0);
    return static_cast<float>(1.0 - faded * faded * faded);
}

bool draw(const Alert& alert, float ui_scale, double now) {
    // Nexus's alert is its big font, 24 pixels at the Normal interface size, 230 UI pixels from
    // the top; never under the 20 px floor for text over the world.
    constexpr float kTextPixels = 24.0f;
    constexpr float kFloorPixels = 20.0f;
    constexpr float kTop = 230.0f;
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav |
                                        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBackground;

    const float shown = opacity(alert, now);
    if (shown <= 0.0f) return false;

    // Centred on the text itself: no padding around it.
    fonts::pushOverlay(std::max(kTextPixels * ui_scale, kFloorPixels));
    const ImVec2 size = ImGui::CalcTextSize(alert.text.c_str());
    ImGui::SetNextWindowPos(ImVec2((ImGui::GetIO().DisplaySize.x - size.x) * 0.5f, kTop * ui_scale), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("##alert", nullptr, kFlags)) {
        // Nexus's TextColoredOutlined: a black copy a pixel down and right, under the colour.
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::Dummy(size);
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->AddText(ImVec2(at.x + 1.0f, at.y + 1.0f), ImGui::GetColorU32(ImVec4(0.0f, 0.0f, 0.0f, shown)), alert.text.c_str());
        ImVec4 colour = style::ALERT;
        colour.w *= shown;
        list->AddText(at, ImGui::GetColorU32(colour), alert.text.c_str());
    }
    ImGui::End();
    ImGui::PopStyleVar();
    fonts::pop();
    return true;
}

} // namespace viewer::ui::alert
