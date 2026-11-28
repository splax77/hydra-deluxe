#include "refs.h"

#include <stdexcept>

#include "core/winstr.h"

namespace fcvideo {

namespace {

using nlohmann::ordered_json;

std::vector<std::string> string_list(const ordered_json& c, const char* key, const std::string& where) {
    std::vector<std::string> out;
    auto it = c.find(key);
    if (it == c.end()) return out;
    if (!it->is_array()) throw std::runtime_error(where + ": \"" + key + "\" is not a list");
    for (const ordered_json& e : *it) {
        if (!e.is_string()) throw std::runtime_error(where + ": \"" + key + "\" holds a value that is not text");
        out.push_back(e.get<std::string>());
    }
    return out;
}

std::string required_string(const ordered_json& c, const char* key, const std::string& where) {
    auto it = c.find(key);
    if (it == c.end() || !it->is_string()) throw std::runtime_error(where + ": no \"" + key + "\"");
    return it->get<std::string>();
}

}  // namespace

std::vector<RefCase> load_refs(const std::string& refs_path) {
    std::string text;
    try {
        text = hydra::read_file_text(refs_path);
    } catch (const std::exception& e) {
        throw std::runtime_error("could not read " + refs_path + ": " + e.what());
    }
    ordered_json doc = ordered_json::parse(text, nullptr, false);
    if (doc.is_discarded()) throw std::runtime_error("not valid JSON: " + refs_path);
    auto cases = doc.find("cases");
    if (cases == doc.end() || !cases->is_array()) throw std::runtime_error(refs_path + ": no \"cases\" list");
    std::vector<RefCase> out;
    for (size_t i = 0; i < cases->size(); ++i) {
        const ordered_json& c = (*cases)[i];
        std::string where = refs_path + " case " + std::to_string(i + 1);
        if (!c.is_object()) throw std::runtime_error(where + ": not an object");
        RefCase r;
        r.name = required_string(c, "name", where);
        where = refs_path + " case " + r.name;
        r.video = required_string(c, "video", where);
        auto md5 = c.find("md5");
        if (md5 != c.end() && md5->is_string()) r.md5 = md5->get<std::string>();
        r.flags = string_list(c, "flags", where);
        r.cold_flags = string_list(c, "cold_flags", where);
        for (const std::string& k : kExpectedKeys) {
            auto it = c.find(k);
            if (it != c.end()) r.expected[k] = *it;
        }
        out.push_back(std::move(r));
    }
    return out;
}

CaseResult judge_case(const RefCase& c, const CaseRun& run) {
    CaseResult r;
    r.name = c.name;
    if (c.expected.empty()) {
        r.why = "the case holds no expected value";
        return r;
    }
    if (!run.check) {
        r.why = run.failure.empty() ? "the run gave back no result" : run.failure;
        return r;
    }
    const ordered_json& got = *run.check;
    std::string diffs;
    for (auto it = c.expected.begin(); it != c.expected.end(); ++it) {
        auto found = got.is_object() ? got.find(it.key()) : got.end();
        std::string line;
        if (!got.is_object() || found == got.end())
            line = it.key() + " expected " + it.value().dump() + ", the result has no " + it.key();
        else if (*found != it.value())
            line = it.key() + " expected " + it.value().dump() + ", got " + found->dump();
        if (line.empty()) continue;
        if (!diffs.empty()) diffs += "; ";
        diffs += line;
    }
    r.pass = diffs.empty();
    r.why = diffs;
    return r;
}

std::vector<CaseResult> run_refs(const std::vector<RefCase>& cases, const std::vector<std::string>& only, bool cold,
                                 const RunCase& run) {
    for (const std::string& want : only) {
        bool known = false;
        for (const RefCase& c : cases) known = known || c.name == want;
        if (!known) throw std::runtime_error("refs.json has no case named " + want);
    }
    std::vector<CaseResult> out;
    for (const RefCase& c : cases) {
        if (!only.empty()) {
            bool chosen = false;
            for (const std::string& want : only) chosen = chosen || c.name == want;
            if (!chosen) continue;
        }
        if (!hydra::file_exists_utf8(c.video)) {
            out.push_back(CaseResult{c.name, false, "video not found: " + c.video});
            continue;
        }
        CaseRun result;
        try {
            result = run(c, cold);
        } catch (const std::exception& e) {
            result.check.reset();
            result.failure = e.what();
        }
        out.push_back(judge_case(c, result));
    }
    return out;
}

std::string refs_summary(const std::vector<CaseResult>& results) {
    std::string out;
    for (const CaseResult& r : results) out += (r.pass ? "PASS " + r.name : "FAIL " + r.name + ": " + r.why) + "\n";
    return out;
}

bool all_passed(const std::vector<CaseResult>& results) {
    if (results.empty()) return false;
    for (const CaseResult& r : results)
        if (!r.pass) return false;
    return true;
}

}  // namespace fcvideo
