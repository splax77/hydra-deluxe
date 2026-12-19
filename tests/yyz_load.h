// Rush - YYZ from the test charts, the chart the Clone Hero 1.0 Note Shuffle
// tests read (NL-95 on docs/clone-hero/02-note-list.md records the user's 1.0
// bot run of it). One definition for every test file that loads it.

#ifndef HYDRA_TESTS_YYZ_LOAD_H
#define HYDRA_TESTS_YYZ_LOAD_H

#include <string>

#include "app/analysis.h"  // hash_chart_file
#include "core/rules.h"
#include "core/song.h"
#include "parse/chart_reading.h"
#include "parse/song.h"
#include "testdata_dirs.h"

namespace testyyz {

inline std::string yyz_path() {
    return corpus::root() + "/common/Summer Blast _25 Setlist/Tier 4/Rush - YYZ/notes.mid";
}

// YYZ under `fills`, read Expert, Pro Drums, 2x Bass on (ChartReading's
// defaults), with its id as the app reads it (hash_chart_file).
inline hydra::Song load_yyz(hydra::FillDeadlineRule fills, bool noteshuffle) {
    const std::string path = yyz_path();
    hydra::ChartReading reading;
    reading.noteshuffle = noteshuffle;
    const std::string id = hydra::app::hash_chart_file(path).text();
    return hydra::load_songpath(path, reading, hydra::core::default_rules(), fills, id);
}

}  // namespace testyyz

#endif  // HYDRA_TESTS_YYZ_LOAD_H
