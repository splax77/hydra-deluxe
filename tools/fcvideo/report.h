// The Markdown report: video-check's JSON written out as text a person reads.
// It copies each value exactly as video-check gave it, in video-check's own
// order, and works nothing out: no sum, no difference, no comparison and no
// rounding. A key's name is printed as the key; this file knows no field of
// video-check's by name, because that command's output is not written yet.

#pragma once

#include <string>

#include "json.hpp"

namespace fcvideo {

// The report's text for `check`, under a first heading of `title`. An object
// becomes a section per key that holds an object, a "key: value" line per key
// that holds a value, and a table per key that holds a list of objects (one
// column per key, in the order the keys first appear). A list of plain values
// is written on one line, comma-separated. A value missing from one row of a
// table is left blank there.
std::string render_report(const std::string& title, const nlohmann::ordered_json& check);

// Reads video-check's JSON from `json_path` and writes the report to
// `md_path`. Throws std::runtime_error naming the file it could not read,
// parse or write.
void write_report(const std::string& json_path, const std::string& md_path, const std::string& title);

}  // namespace fcvideo
