#pragma once

#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "http/background.h"
#include "util/job_queue.h"
#include "viewer/behaviors/states.h"
#include "viewer/packs/catalog.h"

// What another overlay has, brought into our own folder once rather than read where it is: its
// packs, the categories its player turned on or off, what scripts stored, and the markers a
// behavior hid until a time. Drawing from its folder would draw every marker twice while it runs,
// and would follow its packs around.
namespace viewer::pack_import {

// The overlays a player may be coming from.
enum class Source { Blish, Taimi, Taquito };
constexpr Source kSources[] = {Source::Blish, Source::Taimi, Source::Taquito};
const char* label(Source source); // "Blish HUD", as the window names it

// Where each source keeps what it has. Empty paths find nothing.
struct Places {
    std::filesystem::path blish_markers; // registry::blishMarkersFolder()
    std::filesystem::path addons; // the game's addons folder, Nexus's and ours
};

// What a source keeps beside its packs.
struct Found {
    Source source = Source::Blish;

    struct Pack {
        std::filesystem::path path;
        // Where the source got it, when it says: a catalog package downloading from an address
        // that starts with this is the same pack. TaimiHUD names its files after the repository
        // and not the catalog, and they are renamed back so Keep updated knows them.
        std::string origin;
    };
    std::vector<Pack> packs;

    // The categories turned on or off by hand, by id, lowercase, kept as the source made them.
    std::vector<std::pair<std::string, bool>> categories;

    // Taquito's: every category of every pack it loaded, on or off, by the pack's file name and
    // then Taquito's key for the category, both lowercase. Most say the pack's default; the
    // import keeps only those that do not, from the packs it copies.
    std::map<std::string, std::map<std::string, bool>> pack_categories;

    // Scripts' Storage, Pathing's kv.json: one flat object of strings (State/KvStates.cs).
    std::vector<std::pair<std::string, std::string>> storage;

    // The file of timers: Pathing's timers.txt, our own timers file's format, or Taquito's
    // behavior-state.json. Empty when there is none.
    std::filesystem::path timers;

    // pack_categories come only with a pack, so they alone are nothing to bring.
    bool empty() const { return packs.empty() && categories.empty() && storage.empty() && timers.empty(); }
};

// Reads what `source` has. A folder that is not there finds nothing.
Found find(Source source, const Places& places);

// Pathing's category choices from its states folder: "+id" on and "-id" off, one a line, from
// category_preferences.txt; failing that, categories.txt lists what is off and
// invcategories.txt what is on.
std::vector<std::pair<std::string, bool>> readCategoryChoices(const std::filesystem::path& states_folder);

// Taquito's key for one of our category ids: its every character but letters, digits and dots
// made '_' (MarkerPack.cpp Categories). It is what the choices file is keyed by.
std::string taquitoKey(const std::string& id);

// The choices among `choices`, one pack's of Found::pack_categories, that are not what the pack
// at `pack` turns on by default, by our ids. Loads the pack: slow, a worker's job.
std::vector<std::pair<std::string, bool>> packChoices(const std::filesystem::path& pack, const std::map<std::string, bool>& choices);

// Taquito's behavior-state.json as our timers. A character's key, "character:<length>:<name>:
// <key>", is the marker's guid xor the name's MD5, as ours keys OnceDailyPerCharacter; an expiry
// of 0 is forever.
behaviors::BehaviorStates readTaquitoTimers(const std::filesystem::path& file);

// The file name `pack` is copied as: the catalog's for the one package `pack.origin` names, and
// its own otherwise, or while there is no catalog.
std::filesystem::path importedName(const Found::Pack& pack, const std::vector<catalog::Package>* packages);

// One pack to copy, and the file name it is copied as.
struct Copy {
    std::filesystem::path from;
    std::filesystem::path name;
};

struct Copied {
    size_t copied = 0;
    size_t kept = 0; // ours was as new as the source's, or newer
    std::vector<std::string> errors; // one a pack that could not be copied
};

// Copies each of `packs` into `folder`, unless ours is at least as new. Each goes by way of
// `<name>.part`, so a copy cut short never passes for a pack. Slow: a worker's job.
Copied copyPacks(const std::vector<Copy>& packs, const std::filesystem::path& folder);

// The import as a session runs it: what a source has, read on the worker before the window
// opens; the copy of the chosen packs on a thread of its own, which reads the timers and
// Taquito's packs' defaults too, so that the frame only has to bring the states in; and how the
// last one went.
class Importer
{
public:
    struct Done {
        Copied copied;
        Found states; // what of the source's states was chosen, its categories resolved
        behaviors::BehaviorStates timers; // states.timers, read
    };

    // Reads what `source` has now: at load, before there is a frame to stall.
    void find(Source source, const Places& places);
    // Reads it again on `jobs`, in place of any read still on its way.
    void findOnWorker(Source source, const Places& places, util::JobQueue* jobs);
    // Whether a read findOnWorker asked for came in, once: found() is then its, and the status
    // is cleared.
    bool takeFound();
    // A read is on its way.
    bool finding() const { return search.valid(); }
    const Found& found() const { return last_found; }

    // Copies `packs`, chosen from found().packs, into `folder` and reads the states found() has.
    void start(std::vector<Copy> packs, const std::filesystem::path& folder);
    bool running() const { return job != nullptr; }
    // What the copy did, once it is done, for the caller to bring its states in. The status says
    // how it went, and that it did not finish when it gave no answer.
    std::optional<Done> finish();
    const std::string& status() const { return status_text; }

    // Waits for the copy.
    void stop() { job.reset(); }

private:
    std::future<Found> search; // a packaged task's: dropping it does not wait for the read
    Found last_found;
    std::unique_ptr<http::Background<Done>> job;
    std::string status_text;
};

} // namespace viewer::pack_import
