#include "viewer/packs/pack_import.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

#include "pack/source.h"
#include "pack/xml_reader.h"
#include "util/json_file.h"
#include "util/path_text.h"
#include "viewer/guid.h"
#include "viewer/live/bake.h"
#include "viewer/packs/registry.h"

namespace viewer::pack_import {

namespace {

std::string lowercase(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string lowercaseName(const std::filesystem::path& path) {
    return lowercase(util::pathText(path.filename()));
}

// Every line of `file`, without its line ending; nothing when there is no such file.
std::vector<std::string> lines(const std::filesystem::path& file) {
    std::vector<std::string> out;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
    }
    return out;
}

bool isBlank(const std::string& text) {
    return std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isspace(c); });
}

// The .zip and .taco files directly in `folder`, sorted: what TaimiHUD and Taquito load. TaimiHUD
// also loads an unpacked folder there, which our folder has no place for.
std::vector<std::filesystem::path> archivesIn(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> out;
    std::error_code ec;
    for (auto it = std::filesystem::directory_iterator(folder, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
        const std::string extension = lowercase(util::pathText(it->path().extension()));
        if (it->is_regular_file(ec) && (extension == ".zip" || extension == ".taco")) out.push_back(it->path());
    }
    std::sort(out.begin(), out.end());
    return out;
}

// What Blish HUD's Pathing keeps under `<markers>/data` (Utility/DataDirUtil.cs).
Found findBlish(const std::filesystem::path& markers) {
    Found found;
    std::error_code ec;
    if (markers.empty() || !std::filesystem::is_directory(markers, ec)) return found;

    // Archives only: the folder itself is a pack when it holds loose XML, and that is Blish
    // HUD's folder, not a pack of ours to copy.
    for (const std::filesystem::path& pack : registry::discoverPacks(markers)) {
        if (std::filesystem::is_regular_file(pack, ec)) found.packs.push_back({pack, {}});
    }

    const std::filesystem::path data = markers / "data";
    found.categories = readCategoryChoices(data / "states");

    if (const std::optional<nlohmann::json> kv = util::json_file::readObject(data / "kv" / "kv.json")) {
        for (const auto& [key, value] : kv->items()) {
            if (value.is_string()) found.storage.emplace_back(key, value.get<std::string>());
        }
    }

    const std::filesystem::path timers = data / "states" / "timers.txt";
    if (std::filesystem::is_regular_file(timers, ec)) found.timers = timers;
    return found;
}

// TaimiHUD's `<addons>/Taimi`: packs in pathing/, and settings.json, which says where each was
// downloaded from (`remotes`) and holds the categories that differ from their pack's default
// (settings/pathing.rs pathing_state_update). It keeps no timers and runs no scripts.
Found findTaimi(const std::filesystem::path& folder) {
    Found found;
    found.source = Source::Taimi;
    const std::optional<nlohmann::json> settings = util::json_file::readObject(folder / "settings.json");

    // A GitHub remote downloads its repository's latest release, so its packages are the ones
    // under the repository's address; a direct one names its file.
    std::map<std::string, std::string> origins; // by the installed file's name, lowercase
    if (settings && settings->contains("remotes") && (*settings)["remotes"].is_array()) {
        for (const nlohmann::json& remote : (*settings)["remotes"]) {
            if (!remote.is_object() || util::json_file::readString(remote, "kind") != "Pathing") continue;
            const nlohmann::json source = remote.contains("source") ? remote["source"] : nlohmann::json::object();
            const std::string type = util::json_file::readString(source, "type");
            std::string origin;
            if (type == "GitHub") {
                origin = "https://github.com/" + util::json_file::readString(source, "owner") + "/" +
                         util::json_file::readString(source, "repository") + "/";
            } else if (type == "Direct") {
                origin = util::json_file::readString(source, "url");
            }
            // installed_path is from the game's folder, with Windows' separators.
            std::string installed = util::json_file::readString(remote, "installed_path");
            std::replace(installed.begin(), installed.end(), '\\', '/');
            if (!origin.empty()) origins[lowercaseName(util::pathFromText(installed))] = origin;
        }
    }

    for (const std::filesystem::path& pack : archivesIn(folder / "pathing")) {
        const auto origin = origins.find(lowercaseName(pack));
        found.packs.push_back({pack, origin == origins.end() ? std::string() : origin->second});
    }

    // By id, so one both lists name ends as the later says.
    std::map<std::string, bool> choices;
    for (const auto& [key, on] : {std::pair<const char*, bool>{"disabled_paths", false}, {"enabled_paths", true}}) {
        if (!settings || !settings->contains(key) || !(*settings)[key].is_array()) continue;
        for (const nlohmann::json& id : (*settings)[key]) {
            if (id.is_string()) choices[lowercase(id.get<std::string>())] = on;
        }
    }
    found.categories = {choices.begin(), choices.end()};
    return found;
}

// Taquito's: packs in `<addons>/TacoPacks`, beside its DLL, and its own folder `<addons>/Taquito`
// with settings.txt, installed-packs.json and behavior-state.json (AppRuntime.cpp). It runs no
// scripts.
Found findTaquito(const std::filesystem::path& addons) {
    Found found;
    found.source = Source::Taquito;
    for (const std::filesystem::path& pack : archivesIn(addons / "TacoPacks")) found.packs.push_back({pack, {}});

    // settings.txt holds a line per category of every pack it ever loaded: `category "<file>"
    // <key> <0 or 1>` (AppSettings.cpp Save).
    const std::filesystem::path folder = addons / "Taquito";
    for (const std::string& line : lines(folder / "settings.txt")) {
        std::istringstream in(line);
        std::string kind;
        std::string file;
        std::string key;
        int on = 0;
        if ((in >> kind) && kind == "category" && (in >> std::quoted(file) >> key >> on)) {
            found.pack_categories[lowercase(file)][lowercase(key)] = on != 0;
        }
    }

    // A pack the catalog renamed keeps its choices under its old names, its aliases: each key
    // from the first name that has it, the current one first (AppSettings.cpp Load).
    if (const std::optional<nlohmann::json> installed = util::json_file::readObject(folder / "installed-packs.json")) {
        const nlohmann::json packs = installed->contains("packs") ? (*installed)["packs"] : nlohmann::json::array();
        for (const nlohmann::json& record : packs.is_array() ? packs : nlohmann::json::array()) {
            if (!record.is_object() || !record.contains("aliases") || !record["aliases"].is_array()) continue;
            std::map<std::string, bool> merged;
            const std::string name = lowercase(util::json_file::readString(record, "filename"));
            if (const auto current = found.pack_categories.find(name); current != found.pack_categories.end()) merged = current->second;
            for (const nlohmann::json& alias : record["aliases"]) {
                const auto old =
                    alias.is_string() ? found.pack_categories.find(lowercase(alias.get<std::string>())) : found.pack_categories.end();
                if (old != found.pack_categories.end()) merged.insert(old->second.begin(), old->second.end());
            }
            if (!merged.empty()) found.pack_categories[name] = std::move(merged);
        }
    }

    std::error_code ec;
    const std::filesystem::path timers = folder / "behavior-state.json";
    if (std::filesystem::is_regular_file(timers, ec)) found.timers = timers;
    return found;
}

// A Guid from Taquito's CanonicalGuid: its 16 bytes in order, as 32 lowercase hex digits.
std::optional<Guid> guidFromHex(std::string_view hex) {
    if (hex.size() != 32) return std::nullopt;
    Guid guid;
    for (size_t i = 0; i < guid.bytes.size(); ++i) {
        unsigned value = 0;
        for (const char c : hex.substr(i * 2, 2)) {
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (digit < 0) return std::nullopt;
            value = value * 16 + static_cast<unsigned>(digit);
        }
        guid.bytes[i] = static_cast<uint8_t>(value);
    }
    return guid;
}

} // namespace

const char* label(Source source) {
    switch (source) {
    case Source::Taimi: return "TaimiHUD";
    case Source::Taquito: return "Taquito";
    default: return "Blish HUD";
    }
}

Found find(Source source, const Places& places) {
    switch (source) {
    case Source::Taimi: return places.addons.empty() ? Found{Source::Taimi} : findTaimi(places.addons / "Taimi");
    case Source::Taquito: return places.addons.empty() ? Found{Source::Taquito} : findTaquito(places.addons);
    default: return findBlish(places.blish_markers);
    }
}

std::vector<std::pair<std::string, bool>> readCategoryChoices(const std::filesystem::path& states_folder) {
    // By id, so a category both files name ends as the later one says, as Pathing's dictionary does.
    std::map<std::string, bool> choices;
    std::error_code ec;
    const std::filesystem::path unified = states_folder / "category_preferences.txt";
    if (std::filesystem::exists(unified, ec)) {
        for (const std::string& line : lines(unified)) {
            if (line.size() < 2 || isBlank(line)) continue;
            choices[lowercase(line.substr(1))] = line.front() == '+';
        }
    } else {
        for (const std::string& line : lines(states_folder / "categories.txt")) {
            if (!isBlank(line)) choices[lowercase(line)] = false;
        }
        for (const std::string& line : lines(states_folder / "invcategories.txt")) {
            if (!isBlank(line)) choices[lowercase(line)] = true;
        }
    }
    return {choices.begin(), choices.end()};
}

std::string taquitoKey(const std::string& id) {
    std::string key = id;
    for (char& c : key) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.') c = '_';
    }
    return key;
}

std::vector<std::pair<std::string, bool>> packChoices(const std::filesystem::path& pack, const std::map<std::string, bool>& choices) {
    std::vector<std::pair<std::string, bool>> out;
    std::string error;
    const std::unique_ptr<pack::DataSource> source = pack::open(pack, &error);
    if (!source) return out;
    const pack::Pack loaded = pack::loadPack(*source);
    for (const BakedCategory& category : bakeCategories(loaded)) {
        const auto choice = choices.find(taquitoKey(category.id));
        if (choice != choices.end() && choice->second != category.default_toggle.value_or(true))
            out.emplace_back(category.id, choice->second);
    }
    return out;
}

behaviors::BehaviorStates readTaquitoTimers(const std::filesystem::path& file) {
    behaviors::BehaviorStates out;
    const std::optional<nlohmann::json> state = util::json_file::readObject(file);
    if (!state || !state->contains("timers") || !(*state)["timers"].is_object()) return out;

    constexpr std::string_view kCharacter = "character:";
    for (const auto& [key, value] : (*state)["timers"].items()) {
        if (!value.is_number()) continue;
        std::string_view marker = key;
        std::optional<Guid> character;
        if (marker.starts_with(kCharacter)) {
            // "character:<length>:<name>:<key>", the length in bytes so a name may hold a colon.
            marker.remove_prefix(kCharacter.size());
            const size_t colon = marker.find(':');
            size_t length = 0;
            const bool counted = colon != std::string_view::npos && colon > 0 &&
                                 std::all_of(marker.begin(), marker.begin() + colon, [](char c) { return c >= '0' && c <= '9'; });
            if (counted) length = std::stoul(std::string(marker.substr(0, colon)));
            if (!counted || colon + 1 + length + 1 > marker.size() || marker[colon + 1 + length] != ':') continue;
            character = md5Guid(marker.substr(colon + 1, length));
            marker.remove_prefix(colon + 1 + length + 1);
        }
        const std::optional<Guid> guid = guidFromHex(marker);
        const double seconds = value.get<double>();
        if (!guid || !std::isfinite(seconds) || seconds < 0) continue;

        const Guid hidden = character ? xorGuid(*guid, *character) : *guid;
        if (seconds == 0) {
            out.hide(behaviors::Mode::OnlyVisibleBeforeActivation, hidden, 0);
        } else {
            constexpr double kMillisPerSecond = 1000.0;
            out.hideUntil(hidden, static_cast<UtcMillis>(seconds * kMillisPerSecond));
        }
    }
    return out;
}

std::filesystem::path importedName(const Found::Pack& pack, const std::vector<catalog::Package>* packages) {
    const catalog::Package* named = nullptr;
    size_t matches = 0;
    if (packages && !pack.origin.empty()) {
        const std::string origin = lowercase(pack.origin);
        for (const catalog::Package& package : *packages) {
            if (lowercase(package.download).starts_with(origin)) {
                named = &package;
                ++matches;
            }
        }
    }
    // A repository the catalog lists more than one package from does not say which this is.
    return matches == 1 ? util::pathFromText(named->file_name) : pack.path.filename();
}

Copied copyPacks(const std::vector<Copy>& packs, const std::filesystem::path& folder) {
    Copied result;
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (ec) {
        result.errors.push_back("could not make " + util::pathText(folder) + ": " + ec.message());
        return result;
    }

    // Archives are found at any depth and copied by file name, so two in different folders may
    // want the same one: the first has it, and the others are told apart as errors rather than
    // counted as kept or written over it.
    std::set<std::string> targets;
    for (const Copy& pack : packs) {
        const std::filesystem::path target = folder / pack.name;
        if (!targets.insert(lowercaseName(pack.name)).second) {
            result.errors.push_back(util::pathText(pack.from) + ": another pack of that name is imported already");
            continue;
        }

        std::error_code ours_ec;
        std::error_code theirs_ec;
        const std::filesystem::file_time_type ours = std::filesystem::last_write_time(target, ours_ec);
        const std::filesystem::file_time_type theirs = std::filesystem::last_write_time(pack.from, theirs_ec);
        if (!ours_ec && !theirs_ec && ours >= theirs) {
            ++result.kept;
            continue;
        }

        std::filesystem::path part = target;
        part += ".part";
        ec.clear();
        std::filesystem::copy_file(pack.from, part, std::filesystem::copy_options::overwrite_existing, ec);
        if (!ec) std::filesystem::rename(part, target, ec);
        if (ec) {
            result.errors.push_back(util::pathText(pack.from.filename()) + ": " + ec.message());
            std::filesystem::remove(part, ec);
            continue;
        }
        ++result.copied;
    }
    return result;
}

void Importer::find(Source source, const Places& places) {
    last_found = pack_import::find(source, places);
}

void Importer::findOnWorker(Source source, const Places& places, util::JobQueue* jobs) {
    search = jobs->ask([source, places] { return pack_import::find(source, places); });
}

bool Importer::takeFound() {
    if (!util::ready(search)) return false;
    last_found = util::take(search).value_or(Found{});
    status_text.clear();
    return true;
}

void Importer::start(std::vector<Copy> packs, const std::filesystem::path& folder) {
    Done chosen;
    chosen.states.source = last_found.source;
    chosen.states.categories = last_found.categories;
    chosen.states.storage = last_found.storage;
    chosen.states.timers = last_found.timers;
    // Taquito's choices for the packs copied, by the name Taquito knew each by.
    for (const Copy& pack : packs) {
        const auto choices = last_found.pack_categories.find(lowercaseName(pack.from));
        if (choices != last_found.pack_categories.end()) chosen.states.pack_categories.insert(*choices);
    }

    status_text = "Importing...";
    job = std::make_unique<http::Background<Done>>();
    job->start([packs = std::move(packs), chosen = std::move(chosen), folder](const http::Cancel&) -> std::optional<Done> {
        Done done = chosen;
        done.copied = copyPacks(packs, folder);
        for (const Copy& pack : packs) {
            const auto choices = done.states.pack_categories.find(lowercaseName(pack.from));
            if (choices == done.states.pack_categories.end()) continue;
            for (auto& choice : packChoices(pack.from, choices->second)) done.states.categories.push_back(std::move(choice));
        }
        if (!done.states.timers.empty()) {
            if (done.states.source == Source::Taquito) {
                done.timers = readTaquitoTimers(done.states.timers);
            } else {
                done.timers.load(done.states.timers);
            }
        }
        return done;
    });
}

std::optional<Importer::Done> Importer::finish() {
    if (!job || !job->finished()) return std::nullopt;
    std::optional<Done> done = job->take();
    job.reset();
    if (done) {
        // A pack kept because ours was as new is imported as far as the player can tell.
        const size_t imported = done->copied.copied + done->copied.kept;
        status_text = imported == 1 ? "Imported 1 marker pack." : "Imported " + std::to_string(imported) + " marker packs.";
        for (const std::string& error : done->copied.errors) status_text += "\nCould not import " + error;
    } else {
        status_text = "The import did not finish.";
    }
    return done;
}

} // namespace viewer::pack_import
