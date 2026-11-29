#include "table.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>

#include "core/strutil.h"
#include "core/winstr.h"

namespace ch_facts {

namespace fs = std::filesystem;

namespace {

// The build a page fact belongs to when nothing on the page names another
// (task K5a of the Clone Hero reference plan; removed, read it with git show
// 444631e6:docs/superpowers/plans/2026-10-30-clone-hero-reference.md).
// constants.py describes this build too (its docstring), so its facts are
// this build's.
const std::string kDefaultBuild = "6142";

// The `RVA_*` names in constants.py that are .rdata data addresses, not
// methods, so no dump line names them (docs/clone-hero/README.md, "Page
// rules").
bool is_data_address(const std::string& name) {
    return starts_with(name, "RVA_CONST_") || starts_with(name, "RVA_FORMULA_") || name == "RVA_HITCHECK_THRESHOLD";
}
// The constant that names the drum engine, whose object every OFF_* is in.
const std::string kEngineCtorName = "RVA_DRUMS_ENGINE_CTOR";

// An RVA is at least five hex digits, so a short offset is prose.
const size_t kRvaMinDigits = 5;

// A span ending in one of these names a file, not a game fact.
const char* const kFileExts[] = {"cpp", "h",   "c",    "md",  "ini",  "json", "py",   "ps1", "exe", "db",
                                 "txt", "mid", "chart", "sng", "srb",  "opus", "ogg",  "mp3", "wav", "flac",
                                 "png", "jpg", "cmake", "hlsl", "dll", "asm",  "cs",   "tsv", "bin", "log",
                                 "csv", "xml", "yml",  "yaml", "dat",  "cfg"};

const int kBlockLevel = 3;

const char* const kTableColumns = "build\tkind\ttypedef_index\tclass\tmember\trva\toffset\tcited";
const char* const kNamesColumns = "build\ttypedef_index\tclass\tmember\tname\twhat";
const size_t kNamesColumnCount = 6;
// A Mono build's TypeDefIndex restarts in each assembly (tools/ch_mcp/README.md (removed; git show b205e16ed:tools/ch_mcp/README.md)),
// so that build's map names its classes by name alone.
bool keyed_by_name(const std::string& build) { return build == "4045"; }
// The builds whose facts.json lists no properties (the Mono reader reads only
// fields and methods), so a map row naming a property cannot be checked
// there. A page span that resolves to one gets a row of this kind, from the
// map alone.
bool without_properties(const std::string& build) { return build == "4045"; }
const std::string kUnlistedPropertyKind = "property-unlisted";

bool is_file_span(const std::string& span) {
    for (const char* ext : kFileExts)
        if (hydra::ends_with_ci(span, std::string(".") + ext)) return true;
    return false;
}

struct Fact {
    std::string form;  // rva, index_offset, index_member or name
    int64_t index = 0;
    std::string left;
    std::string member;
    int64_t address = 0;
};

struct Cited {
    std::string where;
    std::string span;
    Fact fact;
};

struct NameRow {
    std::string where;
    std::optional<int64_t> typedef_index;
    std::string cls;
    std::string member;
    std::string name;
    std::string what;
};

using Row = std::vector<std::string>;

std::string display_path(const std::string& repo, const std::string& path) {
    fs::path full = fs::absolute(hydra::os_path(path)).lexically_normal();
    std::error_code ec;
    fs::path rel = fs::relative(full, fs::absolute(hydra::os_path(repo)).lexically_normal(), ec);
    std::string shown;
    if (ec || rel.empty() || starts_with(rel.u8string(), "..")) shown = full.u8string();
    else shown = rel.u8string();
    std::replace(shown.begin(), shown.end(), '\\', '/');
    return shown;
}

std::string names_path(const std::string& pages_dir, const std::string& build) {
    return (fs::path(hydra::os_path(pages_dir)) / "code" / ("names-" + build + ".tsv")).u8string();
}

// The rows of one build's names map, and an error for each malformed line.
// A missing file is an empty map.
std::vector<NameRow> load_names(const std::string& repo, const std::string& path, const std::string& build,
                                std::vector<std::string>& errors) {
    std::vector<NameRow> rows;
    if (!hydra::file_exists_utf8(path)) return rows;
    std::string shown = display_path(repo, path);
    bool by_index = !keyed_by_name(build);
    bool columns_seen = false;
    std::vector<std::string> lines = split_lines(universal_newlines(read_file(path)));
    for (size_t n = 0; n < lines.size(); ++n) {
        const std::string& line = lines[n];
        if (strip(line).empty() || starts_with(line, "#")) continue;
        std::string where = shown + ":" + std::to_string(n + 1);
        if (!columns_seen) {
            columns_seen = true;
            if (line != kNamesColumns) errors.push_back(where + ": the first line after the # comments is not the column line");
            continue;
        }
        std::vector<std::string> cols = split_on(line, '\t');
        if (cols.size() != kNamesColumnCount) {
            errors.push_back(where + ": " + std::to_string(cols.size()) + " tab-separated columns, not " +
                             std::to_string(kNamesColumnCount));
            continue;
        }
        const std::string &row_build = cols[0], &idx = cols[1], &cls = cols[2], &member = cols[3], &name = cols[4],
                          &what = cols[5];
        std::vector<std::string> problems;
        if (row_build != build) problems.push_back("the build is " + py_repr(row_build) + ", not " + build);
        bool all_digits = !idx.empty() && std::all_of(idx.begin(), idx.end(), is_ascii_digit);
        if (by_index && !all_digits)
            problems.push_back("build " + build + " names a class by its TypeDefIndex, and " + py_repr(idx) +
                               " is not one");
        if (!by_index && !idx.empty())
            problems.push_back("build " + build + " names a class by name alone, so typedef_index stays empty");
        if (cls.empty()) problems.push_back("the class column is empty");
        if (!is_identifier(name)) problems.push_back("the name " + py_repr(name) + " is not an ASCII identifier");
        if (strip(what).empty()) problems.push_back("the what column is empty");
        if (!problems.empty()) {
            for (const std::string& p : problems) errors.push_back(where + ": " + p);
            continue;
        }
        NameRow r{where, std::nullopt, cls, member, name, what};
        if (by_index) r.typedef_index = parse_dec(idx);
        rows.push_back(std::move(r));
    }
    return rows;
}

// The dump's classes, indexed for the table's lookups. Each generic
// instantiation is a method at its address, in the instantiated class the
// dump names.
struct Index {
    std::map<int64_t, std::vector<const Class*>> by_index;
    std::map<std::string, std::vector<const Class*>> by_name;
    std::map<std::string, std::vector<const Class*>> by_bare;
    std::map<std::string, std::vector<const Class*>> by_full;
    std::map<int64_t, std::vector<std::pair<const Class*, const Method*>>> by_rva;
    std::deque<Class> instance_owners;
    std::deque<Method> instance_methods;

    Index(const std::vector<Class>& classes, const std::vector<Instance>& instances) {
        for (const Class& c : classes) {
            by_index[c.typedef_index].push_back(&c);
            by_name[c.name].push_back(&c);
            by_bare[bare_name(c.name)].push_back(&c);
            if (!c.ns.empty()) by_full[c.ns + "." + c.name].push_back(&c);
            for (const Method& m : c.methods)
                if (m.rva && *m.rva >= 0) by_rva[*m.rva].push_back({&c, &m});
        }
        for (const Instance& inst : instances) {
            Class owner;
            owner.typedef_index = inst.typedef_index;
            owner.name = inst.cls;
            owner.readable = is_readable(inst.cls);
            instance_owners.push_back(std::move(owner));
            Method m;
            m.name = inst.method;
            m.rva = inst.rva;
            instance_methods.push_back(std::move(m));
            by_rva[inst.rva].push_back({&instance_owners.back(), &instance_methods.back()});
        }
    }

    template <class Map>
    static const std::vector<const Class*>& get(const Map& m, const typename Map::key_type& k) {
        static const std::vector<const Class*> empty;
        auto it = m.find(k);
        return it == m.end() ? empty : it->second;
    }

    // The class and its base classes, nearest first. A base the dump does not
    // hold exactly once ends the chain.
    std::vector<const Class*> chain(const Class* cls) const {
        std::vector<const Class*> out = {cls};
        while (out.back()->base && !out.back()->base->empty()) {
            const auto& found = get(by_bare, bare_name(*out.back()->base));
            if (found.size() != 1 || std::find(out.begin(), out.end(), found[0]) != out.end()) break;
            out.push_back(found[0]);
        }
        return out;
    }
};

// One build's names map, indexed for resolution. `used` collects the rows a
// page span resolved through.
struct NamesMap {
    std::vector<NameRow> rows;
    bool by_index = true;
    bool has_properties = true;
    std::map<std::string, std::vector<size_t>> class_rows;
    std::map<std::string, std::map<std::string, std::vector<size_t>>> member_rows;
    std::set<size_t> used;

    NamesMap(std::vector<NameRow> r, const std::string& build) : rows(std::move(r)) {
        by_index = !keyed_by_name(build);
        has_properties = !without_properties(build);
        for (size_t i = 0; i < rows.size(); ++i) {
            if (!rows[i].member.empty()) member_rows[row_key(rows[i])][rows[i].name].push_back(i);
            else class_rows[rows[i].name].push_back(i);
        }
    }

    std::string row_key(const NameRow& r) const {
        return by_index ? "#" + std::to_string(*r.typedef_index) : "N" + r.cls;
    }
    std::string class_key(const Class& c) const {
        return by_index ? "#" + std::to_string(c.typedef_index) : "N" + c.name;
    }

    // The dump classes a map row's class names.
    const std::vector<const Class*>& dump_classes(const Index& index, const NameRow& r) const {
        return by_index ? Index::get(index.by_index, *r.typedef_index) : Index::get(index.by_name, r.cls);
    }

    // The dump classes our class name `name` stands for, each with its row.
    std::vector<std::pair<const Class*, size_t>> renamed_classes(const Index& index, const std::string& name) const {
        std::vector<std::pair<const Class*, size_t>> out;
        auto it = class_rows.find(name);
        if (it == class_rows.end()) return out;
        for (size_t r : it->second)
            for (const Class* c : dump_classes(index, rows[r])) out.push_back({c, r});
        return out;
    }

    // The map rows that give a member of `cls` our name `name`.
    std::vector<size_t> member_rows_named(const Class& cls, const std::string& name) const {
        auto it = member_rows.find(class_key(cls));
        if (it == member_rows.end()) return {};
        auto jt = it->second.find(name);
        return jt == it->second.end() ? std::vector<size_t>{} : jt->second;
    }
};

struct Member {
    bool is_field = false;
    const Field* field = nullptr;
    const Method* method = nullptr;
    const std::string& name() const { return is_field ? field->name : method->name; }
};

using MemberTest = std::function<bool(const Class&, const Member&)>;

// The nearest class in `cls`'s chain with a member passing `test`, and every
// such member there: fields first, then methods, in file order.
std::vector<Member> member_matches(const Index& index, const Class* cls, const MemberTest& test) {
    for (const Class* c : index.chain(cls)) {
        std::vector<Member> found;
        for (const Field& f : c->fields) {
            Member m{true, &f, nullptr};
            if (test(*c, m)) found.push_back(m);
        }
        for (const Method& me : c->methods) {
            Member m{false, nullptr, &me};
            if (test(*c, m)) found.push_back(m);
        }
        if (!found.empty()) return found;
    }
    return {};
}

// A member_matches test for a member a page names: by the dump's name, or by
// our name for it in the map. A map row it matches through goes in `via`.
MemberTest named(const NamesMap& names, const std::string& member, std::vector<size_t>& via) {
    return [&names, member, &via](const Class& c, const Member& m) {
        if (m.name() == member) return true;
        bool any = false;
        for (size_t r : names.member_rows_named(c, member)) {
            if (names.rows[r].member == m.name()) {
                via.push_back(r);
                any = true;
            }
        }
        return any;
    };
}

Row make_row(const std::string& build, const std::string& kind, const Class& cls, const std::string& member = "",
             std::optional<int64_t> rva = std::nullopt, std::optional<int64_t> offset = std::nullopt) {
    return {build,
            kind,
            std::to_string(cls.typedef_index),
            cls.readable ? cls.name : "",
            member,
            rva && *rva >= 0 ? hex_upper(static_cast<uint64_t>(*rva)) : "",
            offset ? hex_upper(static_cast<uint64_t>(*offset)) : ""};
}

Row member_row(const std::string& build, const Class& cls, const Member& m) {
    if (m.is_field) return make_row(build, "field", cls, m.field->name, std::nullopt, m.field->offset);
    return make_row(build, "method", cls, m.method->name, m.method->rva);
}

// The rows for a member our map names that the dump does not list. In a build
// whose facts.json lists no properties, a map row whose member is no field or
// method of its class is a property; the nearest class in `cls`'s chain with
// such a row gives it. A build that lists its properties has none.
std::vector<Row> unlisted_property_rows(const Index& index, const std::string& build, const Class* cls,
                                        const std::string& member, const NamesMap& names, std::vector<size_t>& via) {
    if (names.has_properties) return {};
    for (const Class* c : index.chain(cls)) {
        std::set<std::string> listed;
        for (const Field& f : c->fields) listed.insert(f.name);
        for (const Method& m : c->methods) listed.insert(m.name);
        std::vector<Row> rows;
        for (size_t r : names.member_rows_named(*c, member)) {
            if (!listed.count(names.rows[r].member)) {
                via.push_back(r);
                rows.push_back(make_row(build, kUnlistedPropertyKind, *c, names.rows[r].member));
            }
        }
        if (!rows.empty()) return rows;
    }
    return {};
}

// The table rows for one fact, or none and the reason. A class or member part
// may be the dump's name or our name for it in `names`.
std::vector<Row> lookup(const Index& index, const std::string& build, const Fact& fact, const NamesMap& names,
                        std::string& reason, std::vector<size_t>& via) {
    if (fact.form == "rva") {
        auto it = index.by_rva.find(fact.address);
        if (it == index.by_rva.end()) {
            reason = "matches no method address";
            return {};
        }
        // Two methods can share one address; each gets its row.
        std::vector<Row> rows;
        for (const auto& [c, m] : it->second) rows.push_back(make_row(build, "method", *c, m->name, m->rva));
        return rows;
    }
    if (fact.form == "index_offset" || fact.form == "index_member") {
        const auto& classes = Index::get(index.by_index, fact.index);
        if (classes.size() != 1) {
            reason = "TypeDefIndex " + std::to_string(fact.index) + " matches " + std::to_string(classes.size()) +
                     " classes";
            return {};
        }
        const Class* cls = classes[0];
        std::vector<Member> found;
        if (fact.form == "index_offset") {
            int64_t want = fact.address;
            found = member_matches(index, cls, [want](const Class&, const Member& m) {
                return m.is_field && !m.field->is_static && m.field->offset && *m.field->offset == want;
            });
        } else {
            found = member_matches(index, cls, named(names, fact.member, via));
            if (found.empty()) {
                std::vector<Row> unlisted = unlisted_property_rows(index, build, cls, fact.member, names, via);
                if (unlisted.size() == 1) return unlisted;
            }
        }
        if (found.size() != 1) {
            reason = "matches " + std::to_string(found.size()) + " members of TypeDefIndex " +
                     std::to_string(fact.index) + " and its bases";
            return {};
        }
        return {member_row(build, *cls, found[0])};
    }
    std::string full = fact.left + "." + fact.member;
    std::vector<Row> rows;
    for (const auto* list : {&Index::get(index.by_name, full), &Index::get(index.by_full, full)})
        for (const Class* c : *list) rows.push_back(make_row(build, c->kind == "enum" ? "enum" : "class", *c));
    std::vector<const Class*> owners = Index::get(index.by_name, fact.left);
    for (const auto& [c, r] : names.renamed_classes(index, fact.left)) {
        via.push_back(r);
        if (std::find(owners.begin(), owners.end(), c) == owners.end()) owners.push_back(c);
    }
    if (owners.size() > 1) {
        reason = "class " + fact.left + " matches " + std::to_string(owners.size()) + " classes";
        return {};
    }
    for (const Class* cls : owners) {
        std::vector<Member> listed = member_matches(index, cls, named(names, fact.member, via));
        if (!listed.empty()) {
            for (const Member& m : listed) rows.push_back(member_row(build, *cls, m));
        } else {
            for (Row& r : unlisted_property_rows(index, build, cls, fact.member, names, via)) rows.push_back(r);
        }
    }
    if (rows.size() != 1) {
        reason = "matches " + std::to_string(rows.size()) + " classes and members";
        return {};
    }
    return rows;
}

// The name of every `.py` file under tools/, which a dotted span's left part
// may name instead of a game class.
std::set<std::string> python_modules(const std::string& tools_dir) {
    std::set<std::string> names;
    std::error_code ec;
    fs::recursive_directory_iterator it(hydra::os_path(tools_dir), ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        std::string name = it->path().filename().u8string();
        if (ends_with(name, ".py")) names.insert(name.substr(0, name.size() - 3));
    }
    return names;
}

// The game fact a backticked span cites, or none. This is the one place that
// decides which spans are game facts.
std::optional<Fact> game_fact(std::string_view raw, const std::set<std::string>& modules) {
    std::string span(strip(raw));
    auto all_hex = [](std::string_view s) { return !s.empty() && std::all_of(s.begin(), s.end(), is_hex_digit); };
    auto all_dec = [](std::string_view s) { return !s.empty() && std::all_of(s.begin(), s.end(), is_ascii_digit); };
    if (starts_with(span, "0x") && all_hex(std::string_view(span).substr(2))) {
        if (span.size() - 2 < kRvaMinDigits) return std::nullopt;
        Fact f;
        f.form = "rva";
        f.address = static_cast<int64_t>(parse_hex(std::string_view(span).substr(2)));
        return f;
    }
    if (starts_with(span, "#")) {
        std::string_view rest = std::string_view(span).substr(1);
        size_t plus = rest.find("+0x");
        if (plus != std::string_view::npos && all_dec(rest.substr(0, plus)) && all_hex(rest.substr(plus + 3))) {
            Fact f;
            f.form = "index_offset";
            f.index = parse_dec(rest.substr(0, plus));
            f.address = static_cast<int64_t>(parse_hex(rest.substr(plus + 3)));
            return f;
        }
        size_t dot = rest.find('.');
        if (dot != std::string_view::npos && all_dec(rest.substr(0, dot)) && is_identifier(rest.substr(dot + 1))) {
            Fact f;
            f.form = "index_member";
            f.index = parse_dec(rest.substr(0, dot));
            f.member = std::string(rest.substr(dot + 1));
            return f;
        }
    }
    size_t dot = span.find('.');
    if (dot != std::string::npos && is_identifier(std::string_view(span).substr(0, dot)) &&
        is_identifier(std::string_view(span).substr(dot + 1)) && !is_file_span(span)) {
        std::string left = span.substr(0, dot);
        if (modules.count(left)) return std::nullopt;
        Fact f;
        f.form = "name";
        f.left = left;
        f.member = span.substr(dot + 1);
        return f;
    }
    return std::nullopt;
}

// `#{1,6} text`: the heading's level and text, or 0.
int heading(const std::string& line, std::string* text) {
    size_t k = 0;
    while (k < line.size() && line[k] == '#') ++k;
    if (k < 1 || k > 6 || k >= line.size() || line[k] != ' ') return 0;
    *text = line.substr(k + 1);
    return static_cast<int>(k);
}

// `Game code (<N>):` at the start of a line.
std::optional<std::string> game_code_build(const std::string& line) {
    const std::string prefix = "Game code (";
    if (!starts_with(line, prefix)) return std::nullopt;
    size_t j = prefix.size();
    while (j < line.size() && is_ascii_digit(line[j])) ++j;
    if (j == prefix.size() || line.compare(j, 2, "):") != 0) return std::nullopt;
    return line.substr(prefix.size(), j - prefix.size());
}

// The N of the first `Build x.y.z.N` that stands as whole words in a heading.
std::optional<std::string> heading_build(const std::string& text) {
    const std::string word = "Build ";
    for (size_t p = text.find(word); p != std::string::npos; p = text.find(word, p + 1)) {
        if (p > 0 && is_word_codepoint(codepoint_before(text, p))) continue;
        size_t i = p + word.size();
        bool ok = true;
        size_t last_start = 0;
        for (int part = 0; part < 4 && ok; ++part) {
            size_t j = i;
            while (j < text.size() && is_ascii_digit(text[j])) ++j;
            if (j == i) ok = false;
            else if (part < 3) {
                if (j >= text.size() || text[j] != '.') ok = false;
                else i = j + 1;
            } else {
                last_start = i;
                i = j;
            }
        }
        if (!ok) continue;
        if (i < text.size() && is_word_codepoint(codepoint_at(text, i))) continue;
        return text.substr(last_start, i - last_start);
    }
    return std::nullopt;
}

// The backticked spans of one line, left to right.
std::vector<std::string> spans_of(const std::string& line) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        if (line[i] != '`') {
            ++i;
            continue;
        }
        size_t j = line.find('`', i + 1);
        if (j == std::string::npos) break;
        if (j == i + 1) {
            i = j;
            continue;
        }
        out.push_back(line.substr(i + 1, j - i - 1));
        i = j + 1;
    }
    return out;
}

struct Span {
    int line = 0;
    std::string text;
    std::string build;
};

// Each backticked span of a page with its line number and its build. A page
// whose place gives a build puts every span in that build. Otherwise a span
// in a `###` block takes the build of the block's `Game code (<N>)` line;
// otherwise the build of the nearest heading above it that names
// `Build x.y.z.N`; otherwise kDefaultBuild. Fenced code is skipped.
std::vector<Span> span_builds(const std::vector<std::string>& lines, const std::optional<std::string>& place) {
    std::map<size_t, std::string> block_build;
    std::optional<size_t> block;
    std::string text;
    for (size_t i = 0; i < lines.size(); ++i) {
        int level = heading(lines[i], &text);
        if (level) {
            block = level == kBlockLevel ? std::optional<size_t>(i) : std::nullopt;
            continue;
        }
        auto g = game_code_build(lines[i]);
        if (g && block) block_build[*block] = *g;
    }
    std::vector<Span> out;
    std::vector<std::pair<int, std::string>> sections;
    block.reset();
    bool fenced = false;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        if (starts_with(strip(line), "```")) {
            fenced = !fenced;
            continue;
        }
        if (fenced) continue;
        int level = heading(line, &text);
        if (level) {
            while (!sections.empty() && sections.back().first >= level) sections.pop_back();
            if (auto b = heading_build(text)) sections.push_back({level, *b});
            block = level == kBlockLevel ? std::optional<size_t>(i) : std::nullopt;
        }
        std::optional<std::string> build;
        if (block) {
            auto it = block_build.find(*block);
            if (it != block_build.end()) build = it->second;
        }
        if (!build) build = sections.empty() ? kDefaultBuild : sections.back().second;
        if (place) build = place;
        for (std::string& s : spans_of(line)) out.push_back({static_cast<int>(i + 1), s, *build});
    }
    return out;
}

// The build a page's place under the pages folder gives: a file under
// `code/<build>/` takes that build for every span in it.
std::optional<std::string> place_build(const fs::path& path, const std::string& pages_dir) {
    std::error_code ec;
    fs::path rel = fs::relative(fs::absolute(path), fs::absolute(hydra::os_path(pages_dir)), ec);
    if (ec) return std::nullopt;
    std::string r = rel.u8string();
    std::replace(r.begin(), r.end(), '\\', '/');
    if (!starts_with(r, "code/")) return std::nullopt;
    size_t j = 5;
    while (j < r.size() && is_ascii_digit(r[j])) ++j;
    if (j == 5 || j >= r.size() || r[j] != '/') return std::nullopt;
    return r.substr(5, j - 5);
}

// Every game fact the .md pages under `pages_dir` cite for `build`, and an
// error for each of that build's spans holding a non-ASCII character.
std::vector<Cited> page_facts(const std::string& repo, const std::string& pages_dir, const std::string& build,
                              const std::set<std::string>& modules, std::vector<std::string>& errors) {
    std::vector<std::pair<std::string, fs::path>> paths;
    std::error_code ec;
    fs::recursive_directory_iterator it(hydra::os_path(pages_dir), ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        if (!ends_with(it->path().filename().u8string(), ".md")) continue;
        std::string key = it->path().u8string();
        paths.push_back({key, it->path()});
    }
    std::sort(paths.begin(), paths.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::string shown_map = display_path(repo, names_path(pages_dir, build));
    std::vector<Cited> cited;
    for (const auto& [key, path] : paths) {
        std::vector<std::string> lines = split_lines(universal_newlines(read_file(path.u8string())));
        std::string shown = display_path(repo, path.u8string());
        for (const Span& s : span_builds(lines, place_build(path, pages_dir))) {
            if (s.build != build) continue;
            std::string where = shown + ":" + std::to_string(s.line);
            if (!is_readable(s.text)) {
                errors.push_back(where + ": `" + s.text + "` holds a non-ASCII letter; write the readable name from " +
                                 shown_map + " instead");
                continue;
            }
            if (auto fact = game_fact(s.text, modules)) cited.push_back({where, std::string(strip(s.text)), *fact});
        }
    }
    return cited;
}

// The method addresses and engine offsets constants.py names, as facts.
// Every `RVA_*` but the data addresses is a method address; every `OFF_*` is
// an offset into the drum engine object, the class whose .ctor sits at the
// file's own engine-constructor RVA.
std::vector<Cited> constants_facts(const std::string& repo, const std::string& constants_path,
                                   const std::vector<Class>& classes, std::vector<std::string>& errors) {
    std::vector<Constant> values = read_constants(constants_path);
    std::string shown = display_path(repo, constants_path);
    std::map<std::string, int64_t> by_name;
    for (const Constant& c : values) by_name[c.name] = c.value;
    std::optional<int64_t> engine_index;
    auto it = by_name.find(kEngineCtorName);
    if (it == by_name.end()) {
        errors.push_back(shown + ": no " + kEngineCtorName + ", so the OFF_* offsets have no class");
    } else {
        try {
            engine_index = find_by_ctor_rva(classes, it->second).typedef_index;
        } catch (const FactsError& e) {
            errors.push_back(shown + ": " + kEngineCtorName + ": " + e.what());
        }
    }
    std::vector<Cited> cited;
    for (const Constant& c : values) {
        std::string where = shown + ":" + std::to_string(c.line);
        if (starts_with(c.name, "RVA_") && !is_data_address(c.name)) {
            Fact f;
            f.form = "rva";
            f.address = c.value;
            cited.push_back({where, c.name, f});
        } else if (starts_with(c.name, "OFF_") && engine_index) {
            Fact f;
            f.form = "index_offset";
            f.index = *engine_index;
            f.address = c.value;
            cited.push_back({where, c.name, f});
        }
    }
    return cited;
}

// One row per distinct fact and span, sorted, and an error for each fact that
// is not exactly one dump entry (an address several methods share excepted).
std::vector<Row> table_rows(const Index& index, const std::string& build, const std::vector<Cited>& cited,
                            NamesMap& names, std::vector<std::string>& errors, std::vector<std::string>& warnings) {
    std::set<Row> rows;
    for (const Cited& c : cited) {
        std::string reason;
        std::vector<size_t> via;
        std::vector<Row> found = lookup(index, build, c.fact, names, reason, via);
        if (found.empty()) {
            errors.push_back(c.where + ": `" + c.span + "` " + reason + " in build " + build);
            continue;
        }
        bool unlisted = false;
        for (Row r : found) {
            unlisted = unlisted || r[1] == kUnlistedPropertyKind;
            r.push_back(c.span);
            rows.insert(std::move(r));
        }
        names.used.insert(via.begin(), via.end());
        if (unlisted)
            warnings.push_back(c.where + ": `" + c.span + "` is a property that build " + build +
                               "'s facts.json does not list, so its table row comes from the names map alone");
    }
    return {rows.begin(), rows.end()};
}

// The errors and warnings in a names map, read against the dump.
void check_names(const std::vector<Class>& classes, const NamesMap& names, std::vector<std::string>& errors,
                 std::vector<std::string>& warnings) {
    Index index(classes, {});
    std::map<std::string, size_t> class_named, class_row;
    std::map<std::pair<std::string, std::string>, size_t> member_named, member_row;
    for (size_t i = 0; i < names.rows.size(); ++i) {
        const NameRow& r = names.rows[i];
        const auto& found = names.dump_classes(index, r);
        if (names.by_index) {
            if (found.size() != 1) {
                errors.push_back(r.where + ": TypeDefIndex " + std::to_string(*r.typedef_index) + " matches " +
                                 std::to_string(found.size()) + " classes");
                continue;
            }
            if (found[0]->name != r.cls) {
                errors.push_back(r.where + ": TypeDefIndex " + std::to_string(*r.typedef_index) + " is the class `" +
                                 found[0]->name + "` in the dump, not `" + r.cls + "`");
                continue;
            }
        } else if (found.size() != 1) {
            errors.push_back(r.where + ": the class `" + r.cls + "` matches " + std::to_string(found.size()) +
                             " classes");
            continue;
        }
        const Class& cls = *found[0];
        std::string key = names.class_key(cls);
        std::set<std::string> real;
        for (const Field& f : cls.fields) real.insert(f.name);
        for (const Method& m : cls.methods) real.insert(m.name);
        if (r.member.empty()) {
            if (index.by_name.count(r.name)) errors.push_back(r.where + ": `" + r.name + "` is a real class name in the dump");
            if (class_named.count(r.name))
                errors.push_back(r.where + ": `" + r.name + "` names another class too, at " +
                                 names.rows[class_named[r.name]].where);
            if (class_row.count(key))
                errors.push_back(r.where + ": the class has another name too, at " + names.rows[class_row[key]].where);
            class_named.emplace(r.name, i);
            class_row.emplace(key, i);
        } else {
            if (!real.count(r.member)) {
                if (names.has_properties)
                    errors.push_back(r.where + ": the class `" + r.cls + "` has no member `" + r.member + "`");
                else
                    warnings.push_back(r.where + ": the class `" + r.cls + "` has no field or method `" + r.member +
                                       "`, and facts.json has no properties to check it against");
            }
            if (real.count(r.name))
                errors.push_back(r.where + ": `" + r.name + "` is a real member name of the class `" + r.cls + "`");
            if (member_named.count({key, r.name}))
                errors.push_back(r.where + ": `" + r.name + "` names another member of the class too, at " +
                                 names.rows[member_named[{key, r.name}]].where);
            if (member_row.count({key, r.member}))
                errors.push_back(r.where + ": the member has another name too, at " +
                                 names.rows[member_row[{key, r.member}]].where);
            member_named.emplace(std::make_pair(key, r.name), i);
            member_row.emplace(std::make_pair(key, r.member), i);
        }
        if (!names.used.count(i)) warnings.push_back(r.where + ": `" + r.name + "` is cited by no page");
    }
}

}  // namespace

std::vector<Constant> read_constants(const std::string& constants_path) {
    // A top-level assignment of one name to one int literal, as Python's
    // parser sees `NAME = 123` or `NAME = 0x1F` at the start of a line.
    std::vector<Constant> out;
    std::vector<std::string> lines = split_lines(universal_newlines(read_file(constants_path)));
    for (size_t n = 0; n < lines.size(); ++n) {
        const std::string& line = lines[n];
        size_t j = 0;
        if (line.empty() || !is_ident_start(line[0])) continue;
        while (j < line.size() && is_ident_char(line[j])) ++j;
        std::string name = line.substr(0, j);
        size_t k = j;
        while (k < line.size() && line[k] == ' ') ++k;
        if (k >= line.size() || line[k] != '=' || (k + 1 < line.size() && line[k + 1] == '=')) continue;
        ++k;
        while (k < line.size() && line[k] == ' ') ++k;
        size_t v = k;
        while (k < line.size() && (is_hex_digit(line[k]) || line[k] == 'x' || line[k] == 'X' || line[k] == '_')) ++k;
        std::string literal = line.substr(v, k - v);
        std::string_view tail = strip(std::string_view(line).substr(k));
        if (!tail.empty() && tail[0] != '#') continue;
        literal.erase(std::remove(literal.begin(), literal.end(), '_'), literal.end());
        if (literal.empty()) continue;
        int64_t value = 0;
        if (starts_with(literal, "0x") || starts_with(literal, "0X")) {
            std::string_view digits = std::string_view(literal).substr(2);
            if (digits.empty() || !std::all_of(digits.begin(), digits.end(), is_hex_digit)) continue;
            value = static_cast<int64_t>(parse_hex(digits));
        } else {
            if (!std::all_of(literal.begin(), literal.end(), is_ascii_digit)) continue;
            value = parse_dec(literal);
        }
        out.push_back({name, value, static_cast<int>(n + 1)});
    }
    return out;
}

int64_t constant_value(const std::string& constants_path, const std::string& name) {
    std::optional<int64_t> found;
    for (const Constant& c : read_constants(constants_path))
        if (c.name == name) found = c.value;
    if (!found) throw FactsError(constants_path + " has no " + name);
    return *found;
}

std::string file_md5(const std::string& path) {
    std::string data = read_file(path);
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char digest[16];
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_MD5_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    size_t done = 0;
    while (ok && done < data.size()) {
        ULONG chunk = static_cast<ULONG>(std::min<size_t>(data.size() - done, 1u << 30));
        ok = BCryptHashData(hash, reinterpret_cast<PUCHAR>(data.data() + done), chunk, 0) == 0;
        done += chunk;
    }
    ok = ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) throw FactsError("cannot hash " + path);
    std::string hex;
    char buf[3];
    for (unsigned char b : digest) {
        std::snprintf(buf, sizeof buf, "%02x", b);
        hex += buf;
    }
    return hex;
}

std::optional<std::string> enclosing_repo(const std::string& path) {
    fs::path folder = fs::absolute(hydra::os_path(path)).lexically_normal();
    while (true) {
        if (hydra::file_exists_utf8((folder / ".git").u8string())) return folder.u8string();
        fs::path parent = folder.parent_path();
        if (parent == folder) return std::nullopt;
        folder = parent;
    }
}

TableResult build_table(const TableInputs& in) {
    Loaded loaded = load_classes(in.dump_path, in.version);
    std::string build = build_number(loaded.version);
    TableResult out;
    std::vector<std::string> errors;
    NamesMap names(load_names(in.repo, names_path(in.pages_dir, build), build, errors), build);
    std::set<std::string> modules = python_modules((fs::path(hydra::os_path(in.repo)) / "tools").u8string());
    std::vector<Cited> cited = page_facts(in.repo, in.pages_dir, build, modules, errors);
    if (build == kDefaultBuild) {
        std::vector<Cited> more = constants_facts(in.repo, in.constants_path, loaded.classes, errors);
        cited.insert(cited.end(), more.begin(), more.end());
    }
    Index index(loaded.classes, loaded.instances);
    std::vector<std::string> lookup_errors, lookup_warnings, map_errors, map_warnings;
    std::vector<Row> rows = table_rows(index, build, cited, names, lookup_errors, lookup_warnings);
    check_names(loaded.classes, names, map_errors, map_warnings);

    std::string dll_name = fs::path(hydra::os_path(in.dll_path)).filename().u8string();
    std::string text = "# Clone Hero game facts the pages cite; written by tools/ch_mcp/dump_facts.py --tsv\n";
    text += "# version: " + loaded.version + "\n";
    text += "# " + dll_name + " md5: " + file_md5(in.dll_path) + "\n";
    text += std::string(kTableColumns) + "\n";
    for (const Row& r : rows) text += join(r, "\t") + "\n";
    out.text = text;
    out.errors = errors;
    out.errors.insert(out.errors.end(), lookup_errors.begin(), lookup_errors.end());
    out.errors.insert(out.errors.end(), map_errors.begin(), map_errors.end());
    out.warnings = lookup_warnings;
    out.warnings.insert(out.warnings.end(), map_warnings.begin(), map_warnings.end());
    return out;
}

FactsTable read_table(const std::string& path) {
    const std::string version_prefix = "# version: ";
    const std::vector<std::string> columns = split_on(kTableColumns, '\t');
    FactsTable out;
    bool header = false;
    for (const std::string& line : split_lines(universal_newlines(read_file(path)))) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (!header && out.version.empty() && starts_with(line, version_prefix))
                out.version = line.substr(version_prefix.size());
            continue;
        }
        const std::vector<std::string> cols = split_on(line, '\t');
        if (!header) {
            if (cols != columns)
                throw FactsError("the facts table " + path + " does not start with the column line " +
                                 py_repr(kTableColumns));
            header = true;
            continue;
        }
        if (cols.size() != columns.size())
            throw FactsError("the facts table " + path + " has a row with " + std::to_string(cols.size()) +
                             " columns, not " + std::to_string(columns.size()) + ": " + py_repr(line));
        out.rows.push_back({cols[0], cols[1], cols[2], cols[3], cols[4], cols[5], cols[6], cols[7]});
    }
    if (!header) throw FactsError("the facts table " + path + " has no column line");
    return out;
}

std::string line_diff(const std::string& old_text, const std::string& new_text, const std::string& old_name,
                      const std::string& new_name) {
    if (old_text == new_text) return "";
    std::vector<std::string> a = split_lines(old_text), b = split_lines(new_text);
    // The longest common run of lines, so the diff names only lines that changed.
    std::vector<std::vector<uint32_t>> lcs(a.size() + 1, std::vector<uint32_t>(b.size() + 1, 0));
    for (size_t i = a.size(); i-- > 0;)
        for (size_t j = b.size(); j-- > 0;)
            lcs[i][j] = a[i] == b[j] ? lcs[i + 1][j + 1] + 1 : std::max(lcs[i + 1][j], lcs[i][j + 1]);
    std::string out = "--- " + old_name + "\n+++ " + new_name + "\n";
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        if (i < a.size() && j < b.size() && a[i] == b[j]) {
            ++i;
            ++j;
        } else if (j < b.size() && (i == a.size() || lcs[i][j + 1] >= lcs[i + 1][j])) {
            out += "+" + b[j++] + "\n";
        } else {
            out += "-" + a[i++] + "\n";
        }
    }
    return out;
}

}  // namespace ch_facts
