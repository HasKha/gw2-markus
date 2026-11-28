#pragma once

#include <string>
#include <vector>

#include "viewer/packs/pack_import.h"

// The wizard that brings another overlay's packs and choices into our folder: shown on the first
// load when one has anything, and from a button in the options.
namespace viewer::ui::import_window {

// The source's category choices, script storage and timers always come with the packs.
struct Choices {
    pack_import::Source source = pack_import::Source::Blish; // what the combo shows
    std::vector<char> packs; // per Found::packs, whether to copy it
};

enum class Answer {
    None,
    Find, // another source was picked: read it, into Choices::source
    Import,
    Close,
};

// Draws the window while `*open`. `found` is what was read last, which is another source's
// while `finding` the one picked. `status` is how the last import went; while `busy` one runs and
// nothing can be asked. What was asked this frame.
Answer draw(const pack_import::Found& found, Choices* choices, const std::string& status, bool busy, bool finding, bool* open);

} // namespace viewer::ui::import_window
