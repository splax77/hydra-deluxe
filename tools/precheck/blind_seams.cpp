#include "blind_seams.h"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "code_lexer.h"
#include "code_mask.h"
#include "core/strutil.h"

namespace precheck {

namespace {

// The text between two fields of a forms line.
constexpr const char* kFieldSep = " | ";

}  // namespace

std::vector<SeamForm> parse_seam_forms(const std::string& text) {
    std::vector<SeamForm> out;
    size_t at = 0;
    int number = 0;
    while (at <= text.size()) {
        size_t nl = text.find('\n', at);
        if (nl == std::string::npos) nl = text.size();
        std::string line = text.substr(at, nl - at);
        at = nl + 1;
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (hydra::trim(line).empty() || hydra::starts_with(line, "#")) continue;
        // The last field is a line of code and may hold the separator, so
        // only the first three are cut.
        std::vector<std::string> fields;
        size_t from = 0;
        for (int i = 0; i < 3; ++i) {
            const size_t sep = line.find(kFieldSep, from);
            if (sep == std::string::npos) break;
            fields.push_back(line.substr(from, sep - from));
            from = sep + std::char_traits<char>::length(kFieldSep);
        }
        if (fields.size() != 3)
            throw std::invalid_argument("seam form line " + std::to_string(number) + " needs four fields: " + line);
        fields.push_back(line.substr(from));
        SeamForm f;
        f.label = fields[0];
        f.pattern = fields[1];
        try {
            f.regex = std::regex(f.pattern, std::regex::ECMAScript);
        } catch (const std::regex_error& e) {
            throw std::invalid_argument("seam form line " + std::to_string(number) + " has a pattern that is not a regex (" +
                                        e.what() + "): " + f.pattern);
        }
        f.example_file = fields[2];
        f.example = fields[3];
        out.push_back(std::move(f));
    }
    return out;
}

std::vector<SeamHit> find_seams(const std::string& text, const std::string& file,
                                const std::vector<SeamForm>& forms) {
    const std::optional<codelex::Lang> lang =
        codelex::language_of_extension(std::filesystem::u8path(file).extension().string());
    if (!lang || *lang != codelex::Lang::Cpp)
        throw std::invalid_argument("the seam finder reads C++ files only, not " + file);
    const std::optional<std::string> masked = code_mask(text, file);
    if (!masked) throw std::invalid_argument("the seam finder reads C++ files only, not " + file);

    std::vector<SeamHit> out;
    size_t at = 0;
    int number = 0;
    while (at <= masked->size()) {
        size_t nl = masked->find('\n', at);
        if (nl == std::string::npos) nl = masked->size();
        std::string line = masked->substr(at, nl - at);
        at = nl + 1;
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        SeamHit hit;
        hit.line = number;
        for (const SeamForm& f : forms)
            if (std::regex_search(line, f.regex)) hit.labels.push_back(f.label);
        if (!hit.labels.empty()) out.push_back(std::move(hit));
    }
    return out;
}

}  // namespace precheck
