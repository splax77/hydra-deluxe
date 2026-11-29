// The clock run's summary, ported from summarize_clock in
// tools/ch_mcp/frida_attach.py.
//
// run_agent (session.h) collects a clock run's payloads; this file turns them
// into the summary lines. A sample is a payload carrying `songTime`;
// agent/clock.ts owns its shape. The note trace's tools (ch_trace_start,
// ch_notes, ch_trace_stop) are not here yet: their song cap needs Hydra's song
// end for the traced folder and their start needs the state agent's attach,
// which read_tools.cpp has not got.

#include <string>
#include <vector>

#include "json.hpp"
#include "session.h"

namespace ch_host::trace {

using nlohmann::json;

namespace {

bool is_sample(const json& payload) { return payload.is_object() && payload.contains("songTime"); }

// A song time as the summary prints it: the number as the agent sent it.
std::string time_text(const json& value) { return value.dump(); }

// Whether a later sample's songTime is before an earlier one's. A value that
// is not a number compares as Python's would not; the agent always sends a
// number.
bool before(const json& later, const json& earlier) {
    return later.is_number() && earlier.is_number() && later.get<double>() < earlier.get<double>();
}

}  // namespace

// The clock run's summary lines: how many samples, the first and last
// `songTime`, how many times `songTime` went backwards (a song restart that
// keeps the same GameManager shows up as one), whether `isSongOver` went true,
// and the error if one came.
std::vector<std::string> summarize_clock(const RunResult& result) {
    std::vector<const json*> samples;
    for (const json& payload : result.payloads) {
        if (is_sample(payload)) samples.push_back(&payload);
    }
    std::vector<std::string> lines;
    lines.push_back("ended: " + end_reason_text(result.reason));
    lines.push_back("samples: " + std::to_string(samples.size()));
    if (!samples.empty()) {
        lines.push_back("songTime: first " + time_text(samples.front()->at("songTime")) + ", last " +
                        time_text(samples.back()->at("songTime")));
    } else {
        lines.push_back("songTime: no samples");
    }
    int backwards = 0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        if (before(samples[i]->at("songTime"), samples[i - 1]->at("songTime"))) ++backwards;
    }
    lines.push_back("songTime went backwards: " + std::to_string(backwards) + " times");
    bool went_over = false;
    for (const json* sample : samples) {
        auto over = sample->find("isSongOver");
        if (over != sample->end() && over->is_boolean() && over->get<bool>()) went_over = true;
    }
    lines.push_back(std::string("isSongOver went true: ") + (went_over ? "yes" : "no"));
    if (result.error) lines.push_back("error: " + *result.error);
    return lines;
}

}  // namespace ch_host::trace
