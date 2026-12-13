// The mutation tool's copy writer (tools/mutate/rewrite.h) on the repo's own
// engine sources. Every check states a property each copy, switch or listing
// must have; none pins a count or a copy's text from one run.

#include "doctest.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "code_lexer.h"
#include "core/winstr.h"
#include "json.hpp"
#include "mutate/rewrite.h"
#include "mutate_source_file.h"
#include "source_tree.h"
#include "temp_util.h"

using mutatetest::SourceFile;

namespace {

struct Planned {
    SourceFile source;
    const SourceFile* file;  // points at source
    mutate::FilePlan plan;
};

// The plan of each C++ file git lists under src/core, read as it is on disk,
// its switches numbered from 1.
const std::vector<Planned>& core_plans() {
    static const std::vector<Planned> plans = [] {
        std::vector<Planned> out;
        const std::filesystem::path root = sourcetree::root();
        for (const std::string& rel : sourcetree::git_listed(root, "src/core")) {
            const std::string path = (root / std::filesystem::u8path(rel)).u8string();
            if (!mutate::reads_as_cpp(path) || !hydra::file_exists_utf8(path)) continue;
            Planned p;
            p.source = {rel, path, hydra::read_file_text(path)};
            p.plan = mutate::plan_file(rel, p.source.text, 1);
            out.push_back(std::move(p));
        }
        for (Planned& p : out) p.file = &p.source;
        return out;
    }();
    return plans;
}

// The first core file of each sort: one whose plan has a copy, and one the
// mutation build takes no copy of that holds a spot the finder planted.
const SourceFile* first_file(bool copied) {
    for (const Planned& p : core_plans()) {
        if (copied) {
            if (!p.plan.copy.empty()) return p.file;
            continue;
        }
        if (mutate::takes_copy(p.file->path)) continue;
        for (const mutate::Spot& s : mutate::spots_in(p.file->text))
            if (!s.skip) return p.file;
    }
    return nullptr;
}

std::string line_of_text(const std::string& text, int line) {
    size_t at = 0;
    for (int i = 1; i < line; ++i) {
        at = text.find('\n', at);
        if (at == std::string::npos) return {};
        ++at;
    }
    const size_t e = text.find('\n', at);
    return text.substr(at, e == std::string::npos ? std::string::npos : e - at);
}

}  // namespace

TEST_CASE("mutate rewrite: the plans read real engine files and plant something") {
    REQUIRE_FALSE(core_plans().empty());
    bool any = false;
    for (const Planned& p : core_plans()) any = any || !p.plan.planted.empty();
    CHECK(any);
}

TEST_CASE("mutate rewrite: every spot is planted once or skipped once, with a known reason") {
    std::set<std::string> reasons;
    for (const auto& r : mutate::all_skip_reasons()) reasons.insert(r.first);
    for (const Planned& p : core_plans()) {
        CAPTURE(p.file->rel);
        const std::vector<mutate::Spot> spots = mutate::spots_in(p.file->text);
        std::map<int, int> seen;
        for (const mutate::Numbered& n : p.plan.planted) ++seen[n.spot.number];
        for (const mutate::Skipped& s : p.plan.skipped) {
            ++seen[s.spot];
            CHECK(reasons.count(s.reason) == 1);
            CHECK(s.file == p.file->rel);
        }
        CHECK(seen.size() == spots.size());
        for (const mutate::Spot& s : spots) CHECK(seen[s.number] == 1);
        // A spot the finder skipped keeps the finder's reason.
        for (const mutate::Skipped& s : p.plan.skipped)
            if (spots[static_cast<size_t>(s.spot) - 1].skip) CHECK(s.reason == *spots[static_cast<size_t>(s.spot) - 1].skip);
        // Switches run 1, 2, 3 ... in the finder's order.
        for (size_t i = 0; i < p.plan.planted.size(); ++i) {
            CHECK(p.plan.planted[i].number == static_cast<int>(i) + 1);
            if (i > 0) CHECK(p.plan.planted[i].spot.number > p.plan.planted[i - 1].spot.number);
        }
        // Only a file the mutation build copies gets a copy.
        if (!mutate::takes_copy(p.file->path)) CHECK(p.plan.planted.empty());
        CHECK(p.plan.copy.empty() == p.plan.planted.empty());
    }
}

TEST_CASE("mutate rewrite: the skip reason keys of the finder and the writer never share a key") {
    REQUIRE_NOTHROW(mutate::all_skip_reasons());
    std::map<std::string, std::string> all;
    for (const auto& r : mutate::all_skip_reasons()) CHECK(all.emplace(r.first, r.second).second);
    // Each reason, the finder's and the writer's alike, keeps its own words.
    for (const auto& r : mutate::skip_reasons()) CHECK(all.at(r.first) == r.second);
    for (const auto& r : mutate::rewrite_skip_reasons()) CHECK(all.at(r.first) == r.second);
}

TEST_CASE("mutate rewrite: with every switch off a copy reads as its original, and with one on as its one change") {
    for (const Planned& p : core_plans()) {
        if (p.plan.copy.empty()) continue;
        CAPTURE(p.file->rel);
        const std::string& text = p.file->text;
        CHECK(p.plan.include_at.has_value());
        if (!p.plan.include_at.has_value()) continue;
        const mutate::ReadBack rb = mutate::check_copy(p.plan.copy, text, p.plan.planted, *p.plan.include_at);
        CHECK(mutate::take_sides(rb.pieces) == text);
        for (const mutate::Numbered& n : p.plan.planted) {
            CAPTURE(n.number);
            CAPTURE(n.spot.line);
            const std::string on = mutate::take_sides(rb.pieces, n.number);
            const mutate::Change c = mutate::changed_span(text, n.number, n.spot);
            // The span holds the change, and putting the original's text back
            // in its place gives the original: nothing else changed.
            CHECK(on.size() >= c.start + c.text.size());
            if (on.size() < c.start + c.text.size()) continue;
            CHECK(on.compare(c.start, c.text.size(), c.text) == 0);
            std::string back = on;
            back.replace(c.start, c.text.size(), text.substr(c.start, c.end - c.start));
            CHECK(back == text);
            // The span covers the spot, inside its expression.
            CHECK(c.start <= n.spot.offset);
            CHECK(n.spot.offset + n.spot.length <= c.end);
            CHECK(*n.spot.expr_start <= c.start);
            CHECK(c.end <= *n.spot.expr_end);
        }
    }
}

TEST_CASE("mutate rewrite: the include line goes at the start of the file's first #include line") {
    for (const Planned& p : core_plans()) {
        if (p.plan.copy.empty()) continue;
        CAPTURE(p.file->rel);
        const std::string& text = p.file->text;
        const size_t at = *p.plan.include_at;
        const std::string added = mutate::include_line(text, at);
        // The copy holds the line there, and no switch before it.
        CHECK(p.plan.copy.compare(at, added.size(), added) == 0);
        CHECK(p.plan.copy.substr(0, at).find("HYDRA_MUT") == std::string::npos);
        // At `at` the original starts a line, and that line is an #include.
        CHECK((at == 0 || text[at - 1] == '\n'));
        size_t k = at;
        while (k < text.size() && (text[k] == ' ' || text[k] == '\t')) ++k;
        CHECK(text.compare(k, 8, "#include") == 0);
        // No code line before it starts an #include: codelex says what is code.
        const std::string view = mutate::code_view(text);
        size_t line = 0;
        while (line < at) {
            size_t j = line;
            while (j < at && (view[j] == ' ' || view[j] == '\t')) ++j;
            CHECK_FALSE(view.compare(j, 8, "#include") == 0);
            const size_t e = view.find('\n', line);
            if (e == std::string::npos) break;
            line = e + 1;
        }
        // Every planted expression comes after it.
        for (const mutate::Numbered& n : p.plan.planted) CHECK(*n.spot.expr_start >= at);
    }
}

TEST_CASE("mutate rewrite: a code view keeps every byte of code at its offset and blanks the rest") {
    for (const Planned& p : core_plans()) {
        const SourceFile& f = *p.file;
        CAPTURE(f.rel);
        const std::string view = mutate::code_view(f.text);
        CHECK(view.size() == f.text.size());
        if (view.size() != f.text.size()) continue;
        for (const codelex::Piece& piece : codelex::split(f.text, codelex::Lang::Cpp)) {
            for (size_t i = piece.begin; i < piece.end; ++i) {
                const bool edge = piece.kind == codelex::Kind::String && (i == piece.begin || i + 1 == piece.end);
                if (piece.kind == codelex::Kind::Code || edge || f.text[i] == '\n' || f.text[i] == '\r') {
                    if (view[i] != f.text[i]) {
                        CHECK(view[i] == f.text[i]);
                        break;
                    }
                } else if (view[i] != ' ') {
                    CHECK(view[i] == ' ');
                    break;
                }
            }
        }
    }
}

TEST_CASE("mutate rewrite: nested spots each wrap once, and an on side holds no other switch") {
    bool nested = false;
    for (const Planned& p : core_plans()) {
        if (p.plan.copy.empty()) continue;
        CAPTURE(p.file->rel);
        for (const mutate::Numbered& a : p.plan.planted)
            for (const mutate::Numbered& b : p.plan.planted)
                if (a.number != b.number && *a.spot.expr_start <= *b.spot.expr_start &&
                    *b.spot.expr_end <= *a.spot.expr_end)
                    nested = true;
        const mutate::ReadBack rb = mutate::read_back(p.plan.copy);
        std::map<int, int> count;
        for (const mutate::CopyPiece* w : mutate::switches_in(rb.pieces)) {
            ++count[w->number];
            CHECK(mutate::switches_in(w->on).empty());
        }
        for (const mutate::Numbered& n : p.plan.planted) CHECK(count[n.number] == 1);
        CHECK(count.size() == p.plan.planted.size());
    }
    // Without this the checks above could pass on files where no two spots
    // share an expression.
    CHECK(nested);
}

TEST_CASE("mutate rewrite: no two planted expressions cross") {
    for (const Planned& p : core_plans()) {
        CAPTURE(p.file->rel);
        for (const mutate::Numbered& a : p.plan.planted)
            for (const mutate::Numbered& b : p.plan.planted) {
                const bool crosses = *a.spot.expr_start < *b.spot.expr_start && *b.spot.expr_start < *a.spot.expr_end &&
                                     *a.spot.expr_end < *b.spot.expr_end;
                CHECK_FALSE(crosses);
            }
        std::vector<mutate::Spot> planted;
        for (const mutate::Numbered& n : p.plan.planted) planted.push_back(n.spot);
        CHECK(mutate::crossing_spots(planted).empty());
    }
}

TEST_CASE("mutate rewrite: a compare switch calls a helper hydra_mutant.h defines, on the spot's own operands") {
    const std::string header =
        hydra::read_file_text((sourcetree::root() / "tools" / "mutate" / "hydra_mutant.h").u8string());
    bool any = false;
    for (const Planned& p : core_plans()) {
        CAPTURE(p.file->rel);
        for (const mutate::Numbered& n : p.plan.planted) {
            if (n.spot.kind != "compare") continue;
            any = true;
            CAPTURE(n.spot.line);
            const mutate::Change c = mutate::changed_span(p.file->text, n.number, n.spot);
            // The call names a helper in the switch header's namespace.
            const std::string ns = "::hydra_mutant::";
            const size_t at_ns = c.text.find(ns);
            CHECK(at_ns != std::string::npos);
            if (at_ns == std::string::npos) continue;
            const size_t angle = c.text.find('<', at_ns + ns.size());
            CHECK(angle != std::string::npos);
            const std::string helper = c.text.substr(at_ns + ns.size(), angle - at_ns - ns.size());
            CHECK(header.find("inline bool " + helper + "(") != std::string::npos);
            const std::string lhs = p.file->text.substr(*n.spot.lhs_start, *n.spot.lhs_end - *n.spot.lhs_start);
            const std::string rhs = p.file->text.substr(*n.spot.rhs_start, *n.spot.rhs_end - *n.spot.rhs_start);
            CHECK(c.text.find("<" + std::to_string(n.number) + ">((" + lhs + "), (" + rhs + "))") == angle);
            CHECK(c.start == *n.spot.lhs_start);
            CHECK(c.end == *n.spot.rhs_end);
        }
    }
    CHECK(any);
}

TEST_CASE("mutate rewrite: a source that already holds the include line is refused") {
    for (const Planned& p : core_plans()) {
        if (p.plan.copy.empty()) continue;
        CAPTURE(p.file->rel);
        // A copy the writer made holds the line, so it cannot be a source.
        CHECK_THROWS_AS(mutate::plan_file(p.file->rel, p.plan.copy, 1), mutate::RewriteError);
        break;
    }
}

TEST_CASE("mutate rewrite: a run writes copies, mutants.json and skipped.txt that agree") {
    const SourceFile* cpp = first_file(true);
    const SourceFile* header = first_file(false);
    REQUIRE(cpp != nullptr);
    REQUIRE(header != nullptr);
    const std::filesystem::path root = sourcetree::root();
    const std::string out = testtemp::non_ascii_dir("mutate_rewrite");
    // The .cpp named in upper case: the listing spells it as its folder does.
    std::string shouted = cpp->rel;
    std::transform(shouted.begin(), shouted.end(), shouted.begin(),
                   [](char ch) { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 'a' + 'A') : ch; });
    const mutate::Listing listing = mutate::rewrite({shouted, header->path}, out, root.u8string());

    const nlohmann::json j = nlohmann::json::parse(hydra::read_file_text(out + "/mutants.json"));
    CHECK(j.at("format").get<int>() == mutate::kMutantsFormat);
    CHECK(j.at("complete").get<bool>());
    CHECK(j.at("copies") == nlohmann::json(listing.copies));
    REQUIRE(listing.copies == std::vector<std::string>{cpp->rel});

    // Switches run 1, 2, 3 ... and each names its copy and the lines it fills.
    const std::string copy = hydra::read_file_text(out + "/mutated/" + cpp->rel);
    CHECK(copy == mutate::plan_file(cpp->rel, cpp->text, 1).copy);
    const auto& mutants = j.at("mutants");
    REQUIRE_FALSE(mutants.empty());
    for (size_t i = 0; i < mutants.size(); ++i) {
        const auto& m = mutants[i];
        const int n = m.at("number").get<int>();
        CAPTURE(n);
        CHECK(n == static_cast<int>(i) + 1);
        CHECK(m.at("file").get<std::string>() == cpp->rel);
        CHECK(m.at("copy").get<std::string>() == cpp->rel);
        const int first = m.at("copy_lines")[0].get<int>();
        const int last = m.at("copy_lines")[1].get<int>();
        CHECK(first <= last);
        CHECK(line_of_text(copy, first).find("HYDRA_MUT(" + std::to_string(n) + ", ") != std::string::npos);
        CHECK(m.at("line").get<int>() >= 1);
        CHECK(j.at("kinds").contains(m.at("kind").get<std::string>()));
    }

    // The header gets no copy, and its spots the finder planted are listed
    // as not copied.
    bool header_listed = false;
    const std::vector<mutate::Spot> header_spots = mutate::spots_in(header->text);
    for (const auto& s : j.at("skipped")) {
        CHECK(j.at("skip_reasons").contains(s.at("reason").get<std::string>()));
        if (s.at("file").get<std::string>() != header->rel) continue;
        header_listed = true;
        const mutate::Spot& spot = header_spots.at(s.at("spot").get<size_t>() - 1);
        CHECK(s.at("reason").get<std::string>() == (spot.skip ? *spot.skip : std::string("not_copied")));
    }
    CHECK(header_listed);
    CHECK_FALSE(hydra::file_exists_utf8(out + "/mutated/" + header->rel));

    // skipped.txt has one line per skipped spot, with its reason's words.
    const std::string skipped = hydra::read_file_text(out + "/skipped.txt");
    CHECK(static_cast<size_t>(std::count(skipped.begin(), skipped.end(), '\n')) == j.at("skipped").size());
    for (const auto& s : j.at("skipped")) {
        const std::string words = j.at("skip_reasons").at(s.at("reason").get<std::string>()).get<std::string>();
        CHECK(skipped.find(s.at("file").get<std::string>() + ":" + std::to_string(s.at("line").get<int>()) + "  ") !=
              std::string::npos);
        CHECK(skipped.find("skipped: " + words) != std::string::npos);
    }
    testtemp::remove_dir(out);
}

TEST_CASE("mutate rewrite: a second run clears the first run's copies, and a file it never wrote stops it") {
    const SourceFile* cpp = first_file(true);
    REQUIRE(cpp != nullptr);
    const SourceFile* other = nullptr;
    for (const Planned& p : core_plans())
        if (!p.plan.copy.empty() && p.file != cpp) {
            other = p.file;
            break;
        }
    REQUIRE(other != nullptr);
    const std::string root = sourcetree::root().u8string();
    const std::string out = testtemp::non_ascii_dir("mutate_rewrite_again");
    mutate::rewrite({cpp->path, other->path}, out, root);
    CHECK(hydra::file_exists_utf8(out + "/mutated/" + other->rel));
    const mutate::Listing second = mutate::rewrite({cpp->path}, out, root);
    CHECK(second.copies == std::vector<std::string>{cpp->rel});
    CHECK(hydra::file_exists_utf8(out + "/mutated/" + cpp->rel));
    CHECK_FALSE(hydra::file_exists_utf8(out + "/mutated/" + other->rel));

    // A file under mutated/ that no listing names is never removed.
    const std::string stray = out + "/mutated/stray.cpp";
    testtemp::write_bytes(stray, {'x'});
    CHECK_THROWS_AS(mutate::rewrite({cpp->path}, out, root), mutate::RewriteError);
    CHECK(hydra::file_exists_utf8(stray));
    testtemp::remove_dir(out);
}

TEST_CASE("mutate rewrite: copies never go inside the source folder, and only files under root are read") {
    const SourceFile* cpp = first_file(true);
    REQUIRE(cpp != nullptr);
    const std::filesystem::path root = sourcetree::root();
    const std::string into_src = (root / "src" / "mutate_rewrite_never_made").u8string();
    CHECK_THROWS_AS(mutate::rewrite({cpp->path}, into_src, root.u8string()), mutate::RewriteError);
    CHECK_FALSE(hydra::is_directory_utf8(into_src));
    // A root that does not hold the file.
    const std::string out = testtemp::non_ascii_dir("mutate_rewrite_outside");
    CHECK_THROWS_AS(mutate::rewrite({cpp->path}, out, (root / "tools").u8string()), mutate::RewriteError);
    testtemp::remove_dir(out);
}
