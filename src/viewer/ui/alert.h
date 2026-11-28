#pragma once

#include <string>

// A message over the game for a few seconds: Debug.ShowMessage's, and what a copy says. Nexus's
// alert as Nexus draws it, but one at a time: a new message takes the place of the one showing and
// its time starts over, where UI.SendAlert queues each behind the full time of the one before.
namespace viewer::ui::alert {

struct Alert {
    std::string text;
    double shown_at = 0.0; // ImGui seconds
};

// How opaque `alert` is at `now`: whole for a while, then fading out as Nexus's alerts do; 0 once
// it is gone.
float opacity(const Alert& alert, double now);

// Draws `alert` at `now`, centred near the top of the screen at `ui_scale` screen pixels per UI
// pixel, the scale Nexus places its own alerts by. False once it has faded out: nothing is drawn,
// and the caller can let it go. Inside a fonts::push().
bool draw(const Alert& alert, float ui_scale, double now);

} // namespace viewer::ui::alert
