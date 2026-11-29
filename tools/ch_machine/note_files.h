// The one reading of the two note lists a Clone Hero run is lined up with: a
// probe song's manifest.json (its `notes`) and a `hydra_replay score` file
// (its `chords`). Three tools read them and all call this: ch_host
// (manifest_notes and score_notes in tools/ch_host/trace_tools.cpp),
// hydra_replay's ch-note-counts (tools/replay_ch_compare.cpp) and
// hydra_fcvideo's shown totals (load_shown_totals in tools/fcvideo/hud.cpp).
//
// It is header-only, like watch_activations.h beside it, so each tool may
// include it without a new link: ch_host gets this folder through
// ch_machine_lib, hydra_replay_json includes it as "ch_machine/note_files.h"
// through its tools folder, and hud.cpp names it by its path from
// tools/fcvideo. It holds no Hydra code, and no target lists it as a source,
// so the layering test (tests/test_layering.cpp) lets each include it.
//
// It takes the file already parsed: each caller reads the file its own way and
// turns a NoteFileError into its own refusal.
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.hpp"

namespace ch_machine {

// A note list that is not the shape its writer gives it. The text names the
// file and the entry.
struct NoteFileError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Whether a caller needs each entry's `index`.
enum class NoteIndex { optional, required };

// One entry of a note list.
struct FileNote {
    std::optional<long long> index;          // its whole `index`; unset when the entry has none
    double ms = 0.0;                         // its time in ms
    const nlohmann::json* entry = nullptr;   // the whole entry, for a field the caller reads itself
};

namespace note_files_detail {

inline std::vector<FileNote> read_list(const nlohmann::json& doc, const std::string& path, const char* list,
                                       const char* what, const char* time_key, NoteIndex index) {
    if (!doc.is_object() || !doc.contains(list) || !doc[list].is_array())
        throw NoteFileError(path + " holds no `" + list + "` list");
    std::vector<FileNote> out;
    for (const nlohmann::json& e : doc[list]) {
        const bool has_index = e.is_object() && e.contains("index") && e["index"].is_number_integer();
        const bool has_time = e.is_object() && e.contains(time_key) && e[time_key].is_number();
        if (index == NoteIndex::required && !(has_index && has_time))
            throw NoteFileError(path + " has " + what + " without a whole `index` and a numeric `" + time_key +
                                "`: " + e.dump());
        if (!has_time) throw NoteFileError(path + " has " + what + " without a numeric `" + time_key + "`: " + e.dump());
        FileNote n;
        if (has_index) n.index = e["index"].get<long long>();
        n.ms = e[time_key].get<double>();
        n.entry = &e;
        out.push_back(n);
    }
    return out;
}

}  // namespace note_files_detail

// The notes of a probe song's manifest.json, in file order (probe_songs.manifest
// owns the shape: a `notes` list of `index` and `time_ms`).
inline std::vector<FileNote> manifest_notes(const nlohmann::json& manifest, const std::string& path, NoteIndex index) {
    return note_files_detail::read_list(manifest, path, "notes", "a note", "time_ms", index);
}

// The chords of a `hydra_replay score` file, in file order (tools/replay.cpp
// writes the `chords` list, each with its `index` and `ms`). Each entry
// stays the caller's to read for its other fields while `score` lives.
inline std::vector<FileNote> score_chords(const nlohmann::json& score, const std::string& path, NoteIndex index) {
    return note_files_detail::read_list(score, path, "chords", "a chord", "ms", index);
}

}  // namespace ch_machine
