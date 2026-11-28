#include "handoff_table.h"

#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

#include "pointers/doc_names.h"

namespace doctext {

namespace {

// The statuses the summary line always counts, in the order it prints them.
// `unknown` is counted only when a row has it.
constexpr std::array<RowStatus, 5> kSummaryStatuses = {RowStatus::ok, RowStatus::missing, RowStatus::not_on_main,
                                                       RowStatus::not_pushed, RowStatus::manual};

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

// The name a Value cell claims: its first code span, as docs/agents/handoff.md
// asks the column to be written, or the whole cell when it has none.
std::string row_value(const std::string& cell) {
    for (const docnames::DocName& n : docnames::doc_names(cell))
        if (n.backticked) return n.text;
    return cell;
}

}  // namespace

std::string_view status_word(RowStatus status) {
    switch (status) {
    case RowStatus::ok: return "ok";
    case RowStatus::missing: return "missing";
    case RowStatus::not_on_main: return "not-on-main";
    case RowStatus::not_pushed: return "not-pushed";
    case RowStatus::manual: return "manual";
    case RowStatus::unknown: return "unknown";
    }
    return "unknown";
}

RowStatus row_status(std::string_view kind, std::string_view value, const GitRepo& repo) {
    const std::string_view k = trim(kind);
    if (k == "test" || k == "ruling" || k == "state") return RowStatus::manual;
    if (k == "commit") {
        if (!repo.is_full_commit(value)) return RowStatus::missing;
        if (!repo.on_main(value)) return RowStatus::not_on_main;
        return repo.on_origin_main(value) ? RowStatus::ok : RowStatus::not_pushed;
    }
    if (k == "branch") return !value.empty() && repo.branch_exists(value) ? RowStatus::ok : RowStatus::missing;
    if (k == "path") {
        const std::string path = docnames::strip_line_ref(std::string(value));
        return !path.empty() && repo.path_exists_exact_case(path) ? RowStatus::ok : RowStatus::missing;
    }
    if (k == "function") {
        const std::string name = docnames::function_name(std::string(value));
        return !name.empty() && repo.name_in_code(name) ? RowStatus::ok : RowStatus::missing;
    }
    return RowStatus::unknown;
}

int check_table(std::string_view markdown, const GitRepo& repo, std::ostream& out, std::ostream& err) {
    const std::vector<docnames::ClaimsRow> rows = docnames::claims_rows(std::string(markdown));
    if (rows.empty()) err << "error: no rows under the ## Claims heading\n";

    std::array<std::size_t, 6> counts{};
    for (const docnames::ClaimsRow& row : rows) {
        const std::string kind = row.cells.empty() ? std::string() : row.cells[0];
        const std::string value = row.cells.size() > 1 ? row_value(row.cells[1]) : std::string();
        const std::string claim = row.cells.size() > 2 ? row.cells[2] : std::string();
        const RowStatus status = row_status(kind, value, repo);
        ++counts[static_cast<std::size_t>(status)];
        out << status_word(status) << " | " << kind << " | " << value << " | " << claim << "\n";
    }

    out << "checked " << rows.size() << " rows: ";
    for (std::size_t i = 0; i < kSummaryStatuses.size(); ++i) {
        if (i) out << ", ";
        out << counts[static_cast<std::size_t>(kSummaryStatuses[i])] << " " << status_word(kSummaryStatuses[i]);
    }
    const std::size_t unknown = counts[static_cast<std::size_t>(RowStatus::unknown)];
    if (unknown) out << ", " << unknown << " " << status_word(RowStatus::unknown);
    out << "\n";

    if (rows.empty()) return 1;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        const auto status = static_cast<RowStatus>(i);
        if (status != RowStatus::ok && status != RowStatus::manual && counts[i]) return 1;
    }
    return 0;
}

}  // namespace doctext
