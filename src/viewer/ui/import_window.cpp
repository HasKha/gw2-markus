#include "viewer/ui/import_window.h"

#include <IconsFontAwesome7.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>

#include "util/path_text.h"
#include "viewer/ui/fonts.h"
#include "viewer/ui/style.h"

namespace viewer::ui::import_window {

Answer draw(const pack_import::Found& found, Choices* choices, const std::string& status, bool busy, bool finding, bool* open) {
    Answer answer = Answer::None;
    if (!*open) return answer;
    choices->packs.resize(found.packs.size(), 1);
    const char* source = pack_import::label(choices->source);
    // What found holds is the combo's source: not while another is still being read.
    const bool current = !finding && found.source == choices->source;

    // Resizable, the list taking what the rest leaves; the smallest still shows a few packs. The
    // size is ImGui's to keep between sessions.
    constexpr float kStartWidthEms = 26.0f;
    constexpr float kStartHeightEms = 20.0f;
    constexpr float kMinWidthEms = 20.0f;
    constexpr float kMinHeightEms = 12.0f;
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(em * kStartWidthEms, em * kStartHeightEms), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(em * kMinWidthEms, em * kMinHeightEms), ImVec2(FLT_MAX, FLT_MAX));

    // No close button while importing, as Close is locked then: the import would go on unseen.
    if (ImGui::Begin("Import Marker Packs", busy ? nullptr : open)) {
        // Another source is picked while none is being imported, as the import takes found's.
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Import from:");
        ImGui::SameLine();
        style::beginDisabled(busy);
        constexpr float kComboWidthEms = 10.0f;
        ImGui::SetNextItemWidth(em * kComboWidthEms);
        if (ImGui::BeginCombo("##source", source)) {
            for (const pack_import::Source option : pack_import::kSources) {
                if (ImGui::Selectable(pack_import::label(option), option == choices->source) && option != choices->source && !busy) {
                    choices->source = option;
                    answer = Answer::Find;
                }
            }
            ImGui::EndCombo();
        }
        style::endDisabled();

        // What goes under the list, kept at the bottom: the status, the note and the buttons, each
        // after a gap, the first of them after the list's.
        constexpr const char* kNote = "You can open this window anytime from the addon options.";
        const float wrap_width = ImGui::GetContentRegionAvail().x;
        const float gap = ImGui::GetStyle().ItemSpacing.y;
        const auto wrappedHeight = [&](const char* text) { return ImGui::CalcTextSize(text, nullptr, false, wrap_width).y; };
        float footer = wrappedHeight(kNote) + ImGui::GetFrameHeight() + gap * 2.0f;
        if (!status.empty()) footer += wrappedHeight(status.c_str()) + gap;

        if (!current) {
            ImGui::TextWrapped("Looking in %s...", source);
        } else if (found.packs.empty()) {
            ImGui::TextWrapped("No marker packs found in %s.", source);
        } else {
            if (ImGui::BeginChild("##packs", ImVec2(0.0f, -footer), true)) {
                for (size_t i = 0; i < found.packs.size(); ++i) {
                    bool chosen = choices->packs[i] != 0;
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::Checkbox(util::pathText(found.packs[i].path.stem()).c_str(), &chosen)) choices->packs[i] = chosen ? 1 : 0;
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
        }

        ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowContentRegionMax().y - footer + gap));
        if (!status.empty()) ImGui::TextWrapped("%s", status.c_str());
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(style::muted(), "%s", kNote);
        ImGui::PopTextWrapPos();

        // Right-aligned, both as wide as the wider, so the pair keeps its place as Import's label
        // changes.
        const std::string import = fonts::label(ICON_FA_FILE_IMPORT, busy ? "Importing..." : "Import");
        const std::string close = fonts::label(ICON_FA_XMARK, "Close");
        const float width = style::buttonWidth({fonts::label(ICON_FA_FILE_IMPORT, "Importing...").c_str(), close.c_str()});
        const float buttons = width * 2.0f + ImGui::GetStyle().ItemSpacing.x;
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - buttons));
        const bool any_chosen = current && std::find(choices->packs.begin(), choices->packs.end(), 1) != choices->packs.end();
        if (style::button(import.c_str(), !busy && any_chosen, width)) answer = Answer::Import;
        if (!busy && current && !any_chosen && !found.packs.empty() && ImGui::IsItemHovered())
            ImGui::SetTooltip("Tick a pack to import first.");
        ImGui::SameLine();
        if (style::button(close.c_str(), !busy, width)) {
            answer = Answer::Close;
            *open = false;
        }
    }
    ImGui::End();
    return answer;
}

} // namespace viewer::ui::import_window
