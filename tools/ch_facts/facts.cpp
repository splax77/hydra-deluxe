#include "facts.h"

#include <cctype>
#include <map>
#include <set>

#include "core/strutil.h"
#include "core/winstr.h"  // join_folder
#include "json.hpp"

namespace ch_facts {

namespace {

using ojson = nlohmann::ordered_json;

// The readable classes the signatures block names. The drum engine is
// scrambled, so it is found by its constructor's address instead.
const char* const kNamedSignatures[] = {"GameManager", "ScoreManager", "DrumsPlayer"};
const char* const kEngineSignature = "drums_engine";

// Words that can precede a type in a field or method line of dump.cs.
const std::set<std::string> kModifiers = {
    "public", "private", "protected", "internal", "static",   "readonly", "volatile",
    "const",  "virtual", "override",  "abstract", "sealed",   "extern",   "new",
    "unsafe"};

// Removes leading modifier words; says whether `static` was one of them.
std::vector<std::string> strip_modifiers(const std::vector<std::string>& tokens, bool* is_static) {
    *is_static = false;
    size_t i = 0;
    while (i < tokens.size() && kModifiers.count(tokens[i])) {
        if (tokens[i] == "static") *is_static = true;
        ++i;
    }
    return {tokens.begin() + static_cast<std::ptrdiff_t>(i), tokens.end()};
}

Field parse_field(std::string_view decl) {
    bool is_static = false;
    std::vector<std::string> rest = strip_modifiers(split_on(strip(decl), ' '), &is_static);
    if (rest.empty()) throw FactsError("a field line has no name: " + std::string(decl));
    Field f;
    f.name = rest.back();
    rest.pop_back();
    f.type = join(rest, " ");
    f.is_static = is_static;
    return f;
}

// Where the method name starts: after the last space outside <>.
size_t method_name_start(std::string_view head) {
    int depth = 0;
    for (size_t i = head.size(); i-- > 0;) {
        char ch = head[i];
        if (ch == '>') ++depth;
        else if (ch == '<') --depth;
        else if (ch == ' ' && depth == 0) return i + 1;
    }
    return 0;
}

// One parameter's type, with any default value and the name dropped.
std::string parse_param(std::string param) {
    size_t eq = param.find(" = ");
    if (eq != std::string::npos) param = param.substr(0, eq);
    std::vector<std::string> tokens = split_on(strip(param), ' ');
    if (tokens.size() > 1) {
        tokens.pop_back();
        return join(tokens, " ");
    }
    return tokens[0];
}

Method parse_method(std::string_view line) {
    std::string_view body = strip(line);
    size_t open = body.find('(');
    size_t close = body.rfind(')');
    if (open == std::string_view::npos || close == std::string_view::npos || close < open)
        throw FactsError("a method line has no parameter list: " + std::string(body));
    std::string_view head = body.substr(0, open);
    size_t start = method_name_start(head);
    Method m;
    m.name = std::string(head.substr(start));
    m.ret = join(strip_modifiers(split_ws(head.substr(0, start)), &m.is_static), " ");
    for (const std::string& p : split_top_level(body.substr(open + 1, close - open - 1)))
        m.params.push_back(parse_param(p));
    return m;
}

// A method with a body ends `{ }`; one with no body (abstract) ends `);`.
bool is_method_line(std::string_view line) {
    if (!starts_with(line, "\t")) return false;
    for (const char* p : {"\t//", "\t[", "\t/*", "\t|", "\t*/"})
        if (starts_with(line, p)) return false;
    std::string_view r = rstrip(line);
    return (ends_with(r, "{ }") || ends_with(r, ");")) && line.find('(') != std::string_view::npos;
}

// Splits an instantiation line into its class and its method as written.
// `method` is the generic method the block follows. The line is that name,
// with its own <...> arguments, after the class's last top-level dot; when
// no such dot is found, the first top-level dot divides them.
std::pair<std::string, std::string> split_instance(const std::string& name, const std::string& method) {
    std::vector<size_t> dots;
    int depth = 0;
    for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '<') ++depth;
        else if (name[i] == '>') --depth;
        else if (name[i] == '.' && depth == 0) dots.push_back(i);
    }
    for (size_t k = dots.size(); k-- > 0;) {
        std::string rest = name.substr(dots[k] + 1);
        if (starts_with(rest, method) && (rest.size() == method.size() || rest[method.size()] == '<'))
            return {name.substr(0, dots[k]), rest};
    }
    if (!dots.empty()) return {name.substr(0, dots[0]), name.substr(dots[0] + 1)};
    return {"", name};
}

// `// Namespace: <ns>`, with one optional space after the colon.
bool match_namespace(std::string_view line, std::string* ns) {
    const std::string_view prefix = "// Namespace:";
    if (!starts_with(line, prefix)) return false;
    std::string_view rest = line.substr(prefix.size());
    if (starts_with(rest, " ")) rest.remove_prefix(1);
    *ns = std::string(strip(rest));
    return true;
}

// A class header: lower-case modifier words, the kind, the rest, then
// ` // TypeDefIndex: <n>` at the end of the line.
bool match_header(std::string_view line, std::string* kind, std::string* rest, int64_t* index) {
    size_t end = line.size();
    size_t digits = end;
    while (digits > 0 && is_ascii_digit(line[digits - 1])) --digits;
    if (digits == end) return false;
    const std::string_view marker = " // TypeDefIndex: ";
    std::string_view before = line.substr(0, digits);
    if (!ends_with(before, marker)) return false;
    std::string_view prefix = before.substr(0, before.size() - marker.size());
    // The places a run of `[a-z]+ ` words from the start of the line ends,
    // longest first, as the greedy pattern tries them.
    std::vector<size_t> starts = {0};
    size_t i = 0;
    while (true) {
        size_t j = i;
        while (j < prefix.size() && prefix[j] >= 'a' && prefix[j] <= 'z') ++j;
        if (j == i || j >= prefix.size() || prefix[j] != ' ') break;
        i = j + 1;
        starts.push_back(i);
    }
    for (size_t k = starts.size(); k-- > 0;) {
        std::string_view tail = prefix.substr(starts[k]);
        for (const char* word : {"class", "struct", "interface", "enum"}) {
            std::string w = std::string(word) + " ";
            if (starts_with(tail, w) && tail.size() > w.size()) {
                *kind = word;
                *rest = std::string(tail.substr(w.size()));
                *index = parse_dec(line.substr(digits));
                return true;
            }
        }
    }
    return false;
}

// An address after `prefix`: `-1` or `0x<hex>`, then a space.
bool match_rva(std::string_view line, std::string_view prefix, int64_t* rva) {
    if (!starts_with(line, prefix)) return false;
    std::string_view rest = line.substr(prefix.size());
    if (starts_with(rest, "-1 ")) {
        *rva = -1;
        return true;
    }
    if (!starts_with(rest, "0x")) return false;
    size_t j = 2;
    while (j < rest.size() && is_hex_digit(rest[j])) ++j;
    if (j == 2 || j >= rest.size() || rest[j] != ' ') return false;
    *rva = static_cast<int64_t>(parse_hex(rest.substr(2, j - 2)));
    return true;
}

// A field line: a tab, the declaration (no `/`), an optional
// `/*Metadata offset ...*/` note, then `; // 0x<offset>`.
bool match_field(std::string_view line, std::string_view* decl, int64_t* offset) {
    if (!starts_with(line, "\t")) return false;
    std::string_view s = line.substr(1);
    size_t hex = s.size();
    while (hex > 0 && is_hex_digit(s[hex - 1])) --hex;
    if (hex == s.size()) return false;
    const std::string_view marker = "; // 0x";
    std::string_view body = s.substr(0, hex);
    if (!ends_with(body, marker)) return false;
    body = body.substr(0, body.size() - marker.size());
    size_t slash = body.find('/');
    if (slash == std::string_view::npos) {
        if (body.empty()) return false;
        *decl = body;
    } else {
        if (slash < 2 || body[slash - 1] != ' ') return false;
        std::string_view note = body.substr(slash - 1);
        if (!starts_with(note, " /*") || !ends_with(note, "*/") || note.size() < 5) return false;
        std::string_view inside = note.substr(3, note.size() - 5);
        if (inside.find('*') != std::string_view::npos) return false;
        *decl = body.substr(0, slash - 1);
    }
    *offset = static_cast<int64_t>(parse_hex(s.substr(hex)));
    return true;
}

// The name of a dump.cs member group, read from its heading line.
std::string dump_heading(std::string_view line) {
    const std::string_view lead = "\t// ";
    return std::string(line.substr(lead.size()));
}

// Splits each class's listed types into its base class and its interfaces.
// dump.cs lists the base class first, then the interfaces, with no marker.
// The first listed type counts as the base unless every type in the dump with
// that name is an interface.
void resolve_bases(std::vector<Class>& classes, std::vector<std::vector<std::string>>& listed) {
    std::map<std::string, std::set<std::string>> kinds;
    for (const Class& c : classes) kinds[bare_name(c.name)].insert(c.kind);
    for (size_t i = 0; i < classes.size(); ++i) {
        Class& c = classes[i];
        const std::vector<std::string>& l = listed[i];
        c.base.reset();
        if (c.kind == "class" && !l.empty()) {
            auto it = kinds.find(bare_name(l[0]));
            bool only_interface = it != kinds.end() && it->second == std::set<std::string>{"interface"};
            if (!only_interface) c.base = l[0];
        }
        c.interfaces.assign(l.begin() + (c.base ? 1 : 0), l.end());
    }
}

}  // namespace

std::vector<std::string> split_top_level(std::string_view text) {
    std::vector<std::string> parts;
    int depth = 0;
    char quote = 0;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];
        if (quote) {
            if (ch == quote && text[i - 1] != '\\') quote = 0;
        } else if (ch == '"' || ch == '\'') {
            quote = ch;
        } else if (ch == '<' || ch == '[' || ch == '(') {
            ++depth;
        } else if (ch == '>' || ch == ']' || ch == ')') {
            --depth;
        } else if (ch == ',' && depth == 0) {
            parts.emplace_back(strip(text.substr(start, i - start)));
            start = i + 1;
        }
    }
    std::string_view tail = strip(text.substr(start));
    if (!tail.empty()) parts.emplace_back(tail);
    return parts;
}

std::string bare_name(const std::string& type_name) {
    if (!ends_with(type_name, ">")) return type_name;
    int depth = 0;
    for (size_t i = type_name.size(); i-- > 0;) {
        if (type_name[i] == '>') ++depth;
        else if (type_name[i] == '<') {
            --depth;
            if (depth == 0) return type_name.substr(0, i);
        }
    }
    return type_name;
}

std::vector<Class> parse_dump(std::string_view raw_text, std::vector<Instance>* instances) {
    std::string text = universal_newlines(raw_text);
    std::vector<Class> classes;
    std::vector<std::vector<std::string>> listed;
    std::string ns;
    std::optional<Class> current;
    std::vector<std::string> current_listed;
    std::string member_group;
    std::optional<int64_t> pending_rva;
    std::optional<int64_t> instance_rva;
    std::vector<std::string> lines = split_lines(text);
    for (size_t n = 0; n < lines.size(); ++n) {
        std::string_view line = lines[n];
        if (!current) {
            std::string found_ns;
            if (match_namespace(line, &found_ns)) {
                ns = found_ns;
                continue;
            }
            std::string kind, rest;
            int64_t index = 0;
            if (match_header(line, &kind, &rest, &index)) {
                size_t colon = rest.find(" : ");
                std::string name = std::string(strip(rest.substr(0, colon)));
                std::string list = colon == std::string::npos ? "" : rest.substr(colon + 3);
                Class c;
                c.name = name;
                c.ns = ns;
                c.kind = kind;
                c.typedef_index = index;
                c.readable = is_readable(name);
                current = std::move(c);
                current_listed = split_top_level(list);
                member_group.clear();
                pending_rva.reset();
            }
            continue;
        }
        if (line == "}" || line == "{}") {  // an empty class prints its braces on one line
            classes.push_back(std::move(*current));
            listed.push_back(std::move(current_listed));
            current.reset();
            continue;
        }
        if (line == "\t// Fields" || line == "\t// Properties" || line == "\t// Methods") {
            member_group = dump_heading(line);
            continue;
        }
        if (line == "\t*/") {
            instance_rva.reset();
            continue;
        }
        int64_t rva = 0;
        if (match_rva(line, "\t|-RVA: ", &rva)) {
            // -1: an abstract method has no address
            if (rva == -1) instance_rva.reset();
            else instance_rva = rva;
            continue;
        }
        if (starts_with(line, "\t|-") && line.size() > 3) {
            if (instances && instance_rva && !current->methods.empty()) {
                auto [owner, method] = split_instance(std::string(line.substr(3)), current->methods.back().name);
                instances->push_back({current->typedef_index, owner, method, *instance_rva});
            }
            continue;
        }
        if (member_group == "Fields") {
            std::string_view decl;
            int64_t offset = 0;
            if (match_field(line, &decl, &offset)) {
                Field f = parse_field(decl);
                f.offset = offset;
                current->fields.push_back(std::move(f));
            }
        } else if (member_group == "Methods") {
            if (match_rva(line, "\t// RVA: ", &rva)) {
                pending_rva = rva;
            } else if (is_method_line(line)) {
                if (!pending_rva)
                    throw FactsError("line " + std::to_string(n + 1) + ": method with no RVA line before it: " +
                                     std::string(strip(line)));
                Method m = parse_method(line);
                m.rva = *pending_rva;
                current->methods.push_back(std::move(m));
                pending_rva.reset();
            }
        }
    }
    if (current)
        throw FactsError("class " + current->name + " (TypeDefIndex " + std::to_string(current->typedef_index) +
                         ") never closes");
    resolve_bases(classes, listed);
    return classes;
}

const Class& find_by_ctor_rva(const std::vector<Class>& classes, int64_t rva) {
    const Class* found = nullptr;
    int count = 0;
    for (const Class& c : classes) {
        for (const Method& m : c.methods) {
            if (m.name == ".ctor" && m.rva && *m.rva == rva) {
                found = &c;
                ++count;
                break;
            }
        }
    }
    if (count != 1) throw FactsError("engine ctor RVA matched " + std::to_string(count) + " classes");
    return *found;
}

const Class& find_by_name(const std::vector<Class>& classes, const std::string& name) {
    const Class* found = nullptr;
    int count = 0;
    for (const Class& c : classes) {
        if (c.name == name) {
            found = &c;
            ++count;
        }
    }
    if (count != 1) throw FactsError("class " + name + " matched " + std::to_string(count) + " classes");
    return *found;
}

namespace {

ojson opt_int(const std::optional<int64_t>& v) { return v ? ojson(*v) : ojson(nullptr); }

ojson field_json(const Field& f) {
    ojson j = ojson::object();
    j["name"] = f.name;
    j["type"] = f.type;
    j["static"] = f.is_static;
    j["offset"] = opt_int(f.offset);
    return j;
}

ojson method_json(const Method& m) {
    ojson j = ojson::object();
    j["name"] = m.name;
    j["return"] = m.ret;
    j["params"] = m.params;
    j["static"] = m.is_static;
    j["rva"] = opt_int(m.rva);
    return j;
}

ojson class_json(const Class& c) {
    ojson j = ojson::object();
    j["name"] = c.name;
    j["namespace"] = c.ns;
    j["kind"] = c.kind;
    j["typedef_index"] = c.typedef_index;
    j["readable"] = c.readable;
    ojson fields = ojson::array();
    for (const Field& f : c.fields) fields.push_back(field_json(f));
    j["fields"] = fields;
    ojson methods = ojson::array();
    for (const Method& m : c.methods) methods.push_back(method_json(m));
    j["methods"] = methods;
    j["base"] = c.base ? ojson(*c.base) : ojson(nullptr);
    j["interfaces"] = c.interfaces;
    return j;
}

// The short record of one class the MCP tests look up.
ojson signature_json(const Class& c) {
    ojson j = ojson::object();
    j["name"] = c.name;
    j["typedef_index"] = c.typedef_index;
    j["base"] = c.base ? ojson(*c.base) : ojson(nullptr);
    ojson readable = ojson::array();
    for (const Field& f : c.fields)
        if (is_readable(f.name)) readable.push_back(field_json(f));
    j["readable_fields"] = readable;
    j["field_count"] = c.fields.size();
    j["method_count"] = c.methods.size();
    return j;
}

std::optional<int64_t> json_opt_int(const nlohmann::json& j, const char* key) {
    const auto& v = j.at(key);
    if (v.is_null()) return std::nullopt;
    return v.get<int64_t>();
}

}  // namespace

std::string facts_json(const std::vector<Class>& classes, const std::string& game_version,
                       const std::string& dump_file, std::optional<int64_t> engine_ctor_rva) {
    ojson signatures = ojson::object();
    for (const char* name : kNamedSignatures) signatures[name] = signature_json(find_by_name(classes, name));
    if (engine_ctor_rva) {
        ojson engine = signature_json(find_by_ctor_rva(classes, *engine_ctor_rva));
        engine["ctor_rva"] = *engine_ctor_rva;
        signatures[kEngineSignature] = engine;
    }
    ojson all = ojson::array();
    for (const Class& c : classes) all.push_back(class_json(c));
    ojson facts = ojson::object();
    facts["game_version"] = game_version;
    facts["dump_file"] = dump_file;
    facts["classes"] = all;
    facts["signatures"] = signatures;
    return facts.dump();
}

std::vector<Class> classes_from_json(std::string_view text, std::string* game_version) {
    nlohmann::json facts;
    try {
        facts = nlohmann::json::parse(text);
    } catch (const nlohmann::json::exception& e) {
        throw FactsError(std::string("facts.json is not JSON: ") + e.what());
    }
    std::vector<Class> classes;
    try {
        if (game_version) {
            const auto& v = facts.at("game_version");
            *game_version = v.is_string() ? v.get<std::string>() : "None";
        }
        for (const auto& jc : facts.at("classes")) {
            Class c;
            c.name = jc.at("name").get<std::string>();
            c.ns = jc.at("namespace").get<std::string>();
            c.kind = jc.at("kind").get<std::string>();
            c.typedef_index = jc.at("typedef_index").get<int64_t>();
            c.readable = jc.at("readable").get<bool>();
            if (!jc.at("base").is_null()) c.base = jc.at("base").get<std::string>();
            c.interfaces = jc.at("interfaces").get<std::vector<std::string>>();
            for (const auto& jf : jc.at("fields")) {
                Field f;
                f.name = jf.at("name").get<std::string>();
                f.type = jf.at("type").get<std::string>();
                f.is_static = jf.at("static").get<bool>();
                f.offset = json_opt_int(jf, "offset");
                c.fields.push_back(std::move(f));
            }
            for (const auto& jm : jc.at("methods")) {
                Method m;
                m.name = jm.at("name").get<std::string>();
                m.ret = jm.at("return").get<std::string>();
                m.params = jm.at("params").get<std::vector<std::string>>();
                m.is_static = jm.at("static").get<bool>();
                m.rva = json_opt_int(jm, "rva");
                c.methods.push_back(std::move(m));
            }
            classes.push_back(std::move(c));
        }
    } catch (const nlohmann::json::exception& e) {
        throw FactsError(std::string("facts.json lacks a key or holds a wrong type: ") + e.what());
    }
    return classes;
}

Loaded load_classes(const std::string& path, const std::optional<std::string>& version) {
    std::string text = read_file(path);
    Loaded out;
    if (hydra::ends_with_ci(path, ".json")) {
        std::string described;
        out.classes = classes_from_json(text, &described);
        if (version && *version != described) throw FactsError(path + " describes " + described + ", not " + *version);
        out.version = described;
        return out;
    }
    if (!version) throw FactsError("a dump.cs needs --version");
    out.classes = parse_dump(text, &out.instances);
    out.version = *version;
    return out;
}

std::string build_number(const std::string& version) {
    // ^v?\d+\.\d+\.\d+\.(\d+)
    size_t i = starts_with(version, "v") ? 1 : 0;
    for (int part = 0; part < 4; ++part) {
        size_t j = i;
        while (j < version.size() && is_ascii_digit(version[j])) ++j;
        if (j == i) break;
        if (part == 3) return version.substr(i, j - i);
        if (j >= version.size() || version[j] != '.') break;
        i = j + 1;
    }
    throw FactsError("unknown build " + version +
                     ": no facts for it; run ch_facts dump and ch_facts facts (no build number in the version string)");
}

namespace {

// Where each build's dump folder sits on this machine, one folder per build
// number.
const std::string kDumpsRoot = R"(C:\Users\Patrick\Downloads\Hydra\hydra-data\ch-dumps)";

}  // namespace

std::string dump_folder(const std::string& version) { return hydra::join_folder(kDumpsRoot, build_number(version)); }

std::string facts_file(const std::string& version) { return hydra::join_folder(dump_folder(version), "facts.json"); }

}  // namespace ch_facts
