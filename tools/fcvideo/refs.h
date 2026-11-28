// The regression runner: re-runs the reference cases in refs.json and says
// PASS or FAIL for each. Every expected number is read from refs.json; this
// file holds none (plan S2). A case whose video is missing fails, and a case
// is never passed without being run.

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace fcvideo {

// One case of refs.json, as the file gives it. `expected` holds the case's
// expected values under the names refs.json gives them (see kExpectedKeys).
struct RefCase {
    std::string name;
    std::string video;
    std::string md5;
    std::vector<std::string> flags;
    std::vector<std::string> cold_flags;
    nlohmann::ordered_json expected = nlohmann::ordered_json::object();
};

// The keys of a case that hold what its run must come out as. Each one found
// in a case is compared, by the same name, with the run's video-check JSON.
// They are refs.json's own keys. video-check states its answers under the
// same names; this list is the one place that pairs the two.
inline const std::vector<std::string> kExpectedKeys = {"losses", "total", "refuse"};

// Reads refs.json. Throws std::runtime_error naming the file and the case
// when the file cannot be read or a case lacks a name or a video.
std::vector<RefCase> load_refs(const std::string& refs_path);

// What one run of a case gave back: video-check's JSON, or the reason no JSON
// came back (a program that could not start or exited non-zero, a file that
// was not written).
struct CaseRun {
    std::optional<nlohmann::ordered_json> check;
    std::string failure;
};

// Runs one case: reads its video, runs video-check and writes its report into
// a scratch folder, never beside the video. `cold` is true under --cold, and
// the case's cold_flags then join its flags. main.cpp supplies it, because
// it owns the read command and how hydra_replay is started.
using RunCase = std::function<CaseRun(const RefCase&, bool cold)>;

struct CaseResult {
    std::string name;
    bool pass = false;
    std::string why;  // for a FAIL, what differed or what stopped the run
};

// Judges one finished run against the case: PASS only when every expected
// key the case holds is in the run's JSON with an equal value.
CaseResult judge_case(const RefCase& c, const CaseRun& run);

// Runs the cases named in `only` (all of them when it is empty) and judges
// each. A name in `only` that refs.json lacks throws std::runtime_error. A
// case whose video file does not exist fails without being run.
std::vector<CaseResult> run_refs(const std::vector<RefCase>& cases, const std::vector<std::string>& only, bool cold,
                                 const RunCase& run);

// One "PASS name" or "FAIL name: why" line per result.
std::string refs_summary(const std::vector<CaseResult>& results);

// True when every result passed and there is at least one.
bool all_passed(const std::vector<CaseResult>& results);

}  // namespace fcvideo
