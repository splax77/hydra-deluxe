// The checks on the Frida agents under tools/ch_mcp/agent, the TypeScript that
// runs inside Clone Hero. Each case reads the agent files as they are in the
// repo and states what they may do:
//
//   * every game method an agent calls is on that file's own ALLOWED_CALLS
//     list, and kit.ts's list holds exactly the names in kit_methods.json;
//   * no agent stops the game's world ("No agent ever stops the game's world"
//     in the safety section of docs/agents/clone-hero-mcp.md);
//   * an agent imports nothing but the Frida bridge, its sibling agent files
//     and data files in tools/ch_mcp, and opens no file or socket, so the
//     only thing that reaches an agent is a message from the host.
//
// Each check also runs once on a real agent with one bad line added, so a
// broken pattern cannot let every agent pass.
#include "doctest.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "code_lexer.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "json.hpp"
#include "source_tree.h"

namespace {

namespace fs = std::filesystem;

const char* const kAgentDir = "tools/ch_mcp/agent";
const char* const kDataDir = "tools/ch_mcp";
const char* const kKitMethods = "tools/ch_mcp/kit_methods.json";

// ---------------------------------------------------------------- reading

struct Agent {
    std::string name;  // file name, such as "kit.ts"
    std::string text;
};

// The agent files: the .ts files git lists directly in the agent folder, in
// byte order. Fails the case when there are none, so no check passes by
// reading nothing.
std::vector<Agent> agents() {
    std::vector<Agent> out;
    const std::string prefix = std::string(kAgentDir) + "/";
    for (const std::string& rel : sourcetree::git_listed(sourcetree::root(), kAgentDir)) {
        if (!hydra::starts_with(rel, prefix)) continue;
        const std::string name = rel.substr(prefix.size());
        if (name.find('/') != std::string::npos) continue;
        if (codelex::language_of_extension(fs::u8path(name).extension().string()) != codelex::Lang::TypeScript)
            continue;
        const fs::path p = sourcetree::root() / fs::u8path(rel);
        if (!fs::is_regular_file(p)) continue;
        out.push_back({name, hydra::read_file_text(p.u8string())});
    }
    REQUIRE_FALSE(out.empty());
    return out;
}

const Agent& agent_named(const std::vector<Agent>& all, const std::string& name) {
    const auto it = std::find_if(all.begin(), all.end(), [&](const Agent& a) { return a.name == name; });
    REQUIRE_MESSAGE(it != all.end(), name << " is not among the agent files");
    return *it;
}

int line_number(const std::string& text, size_t at) {
    return 1 + static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
}

// Line n (1-based) of text, trimmed.
std::string line_at(const std::string& text, int n) {
    size_t b = 0;
    for (int i = 1; i < n && b != std::string::npos; ++i) {
        b = text.find('\n', b);
        if (b != std::string::npos) ++b;
    }
    if (b == std::string::npos) return "";
    size_t e = text.find('\n', b);
    if (e == std::string::npos) e = text.size();
    return hydra::trim(text.substr(b, e - b));
}

// The text with the lexer's comments, and with strings too when
// `blank_strings`, turned to spaces. Line breaks stay, so offsets and line
// numbers match the text's.
std::string blanked(const std::string& text, bool blank_strings) {
    std::string out = text;
    for (const codelex::Piece& p : codelex::split(text, codelex::Lang::TypeScript)) {
        const bool blank = p.kind == codelex::Kind::Comment || (blank_strings && p.kind == codelex::Kind::String);
        if (!blank) continue;
        for (size_t i = p.begin; i < p.end; ++i)
            if (out[i] != '\n') out[i] = ' ';
    }
    return out;
}

// --------------------------------------------------- the allowed-calls check
// Every game method an agent calls is named in that file's own ALLOWED_CALLS
// literal. A method is found by name with `.method(...)` or `.tryMethod(...)`,
// and each such lookup must name a literal from the file's list. Each
// `.invoke(`, and each `new NativeFunction` (built on a method's
// virtualAddress), must then be on such a lookup, so a call can reach only a
// method the file listed; traced_name says what "on a lookup" covers. A file
// with no list may look up nothing, so it may call nothing. kit.ts calls
// LoadMap through a NativeFunction because .invoke cannot call it
// (docs/clone-hero/07-internals.md, IN-76). kListedAgents are the files
// allowed a list.
//
// The check reads source text, not a parsed program, so it has limits. It
// does not skip comments or strings: a lookup written in a comment counts as
// a source of its name (the variable's other sources must still be lookups),
// and an `.invoke(` in a comment is a finding. Functions are found by the
// `function` keyword only, so an arrow function is no scope of its own, and a
// name is judged over the whole enclosing function. It cannot see a function
// handed on by reference (`list.forEach(f)`, `g = f`) or a call made as
// `m.invoke.call(...)`. A name set by destructuring or `for ... of` has no
// lookup source, so it is a finding, not a miss.
//
// launch.ts runs before il2cpp starts, so it looks nothing up by name: its
// one NativeFunction must sit in kLaunchCaller, which checks its list.

const std::string kKitAgent = "kit.ts";
const std::string kMenuAgent = "menu.ts";
const std::string kLaunchListed = "launch.ts";
const std::string kLaunchCaller = "callGame";
const std::string kGameManagerAgent = "gamemanager.ts";
const std::vector<std::string> kListedAgents = {kMenuAgent, kKitAgent, kLaunchListed, kGameManagerAgent};

const auto kRx = std::regex::ECMAScript;

// A method name as a literal holds it, with no capture group. std::regex reads
// the UTF-8 text a byte at a time and its \w covers only ASCII, so the bytes
// of any non-ASCII character count too: the game's scrambled method names are
// made of non-ASCII letters.
const char* const kName = R"((?:\w|[^\x00-\x7F])+)";

// A method looked up by name, with an optional type argument; group 2 is the
// name when it is a string literal.
const std::regex& method_lookup() {
    static const std::regex rx(std::string(R"(\.(?:method|tryMethod)\s*(?:<[^>]*>)?\s*\(\s*(?:(["'])()") + kName +
                                   R"()\1)?)",
                               kRx);
    return rx;
}
const std::regex& invoke_call() {
    static const std::regex rx(R"((?:\.\s*invoke|\[\s*["']invoke["']\s*\])\s*\()", kRx);
    return rx;
}
const std::regex& native_function() {
    static const std::regex rx(R"(new\s+NativeFunction\b)", kRx);
    return rx;
}
const std::regex& allowed_list() {
    static const std::regex rx(R"(ALLOWED_CALLS\s*=\s*\[([^\]]*)\])", kRx);
    return rx;
}
// An expression that ends in a lookup by a literal name, with any
// `.overload(...)` after it. Before the lookup it may hold only names, dots,
// calls and type arguments, so no operator can pick some other value. Group 2
// is the looked-up name.
const std::string kLookupChain =
    std::string(R"(\s*\w+(?:\s*\([^()]*\))?(?:\s*\.\s*\w+(?:\s*<[^<>]*>)?(?:\s*\([^()]*\))?)*?)"
                R"(\s*\.\s*(?:method|tryMethod)\s*(?:<[^<>]*>)?\s*\(\s*(["'])()") +
    kName + R"()\1[^()]*\))" R"((?:\s*\.\s*overload\s*\([^()]*\))*\s*)";
const std::regex& lookup_chain() {
    static const std::regex rx(kLookupChain, kRx);
    return rx;
}
const std::regex& function_decl() {
    static const std::regex rx(R"(\bfunction\s+(\w+)\s*(?:<[^()]*?>)?\s*\()", kRx);
    return rx;
}

bool listed_agent(const std::string& name) {
    return std::find(kListedAgents.begin(), kListedAgents.end(), name) != kListedAgents.end();
}

// The names in one agent's ALLOWED_CALLS literal, in order, or none.
std::vector<std::string> allowed_calls(const std::string& text) {
    std::smatch m;
    if (!std::regex_search(text, m, allowed_list())) return {};
    const std::string body = m[1].str();
    static const std::regex name(std::string(R"(["']()") + kName + R"()["'])", kRx);
    std::vector<std::string> out;
    for (std::sregex_iterator it(body.begin(), body.end(), name), end; it != end; ++it) out.push_back((*it)[1].str());
    return out;
}

// The index just past the bracket that closes the one at `start`, or the end
// of the text when none does.
size_t close_of(const std::string& text, size_t start, char open_ch, char close_ch) {
    int depth = 0;
    for (size_t i = start; i < text.size(); ++i) {
        if (text[i] == open_ch) {
            ++depth;
        } else if (text[i] == close_ch) {
            --depth;
            if (depth == 0) return i + 1;
        }
    }
    return text.size();
}

struct Scope {
    std::string name;    // the function's name
    std::string params;  // its parameter text
    size_t body_begin;   // the index of its "{"
    size_t body_end;     // one past its closing "}"
};

// The innermost `function` declaration whose body holds `at`, or none at the
// top level.
std::optional<Scope> enclosing_function(const std::string& text, size_t at) {
    std::optional<Scope> best;
    const std::string before = text.substr(0, at);
    for (std::sregex_iterator it(before.begin(), before.end(), function_decl()), end; it != end; ++it) {
        const size_t m_end = static_cast<size_t>(it->position(0) + it->length(0));
        const size_t params_end = close_of(text, m_end - 1, '(', ')');
        const size_t body = text.find('{', params_end);
        if (body == std::string::npos || body > at) continue;
        const size_t body_end = close_of(text, body, '{', '}');
        if (at < body_end) best = Scope{(*it)[1].str(), text.substr(m_end, params_end - 1 - m_end), body, body_end};
    }
    return best;
}

// The end of an assignment's right side running from `start`: the index of
// the ";" that ends it outside any bracket, of a closing bracket it did not
// open, or the end of the text.
size_t rhs_end(const std::string& text, size_t start) {
    int depth = 0;
    for (size_t i = start; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '(' || c == '[' || c == '{') {
            ++depth;
        } else if (c == ')' || c == ']' || c == '}') {
            --depth;
            if (depth < 0) return i;
        } else if (c == ';' && depth == 0) {
            return i;
        }
    }
    return text.size();
}

// The looked-up name when all of `s` is one lookup chain.
std::optional<std::string> whole_chain(const std::string& s) {
    std::smatch m;
    if (!std::regex_match(s, m, lookup_chain())) return std::nullopt;
    return m[2].str();
}

bool name_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '$'; }

// Every match of `pattern` in `s` whose start is not right after a name
// character, a "." or a "$".
std::vector<std::smatch> unprefixed_matches(const std::string& s, const std::regex& pattern) {
    std::vector<std::smatch> out;
    for (std::sregex_iterator it(s.begin(), s.end(), pattern), end; it != end; ++it) {
        const size_t at = static_cast<size_t>(it->position(0));
        if (at > 0 && name_char(s[at - 1])) continue;
        out.push_back(*it);
    }
    return out;
}

// The literal name the value ending at `at` was looked up by, or none when
// it was not looked up by a literal name. The value counts as looked up when
// it is itself a lookup chain, or when it is a plain name and every source of
// that name is one: each place its own function sets it, and, when it is
// that function's first parameter, each call of the function in the file. A
// name with no source is not looked up.
std::optional<std::string> traced_name(const std::string& text, size_t at) {
    const size_t from = at > 400 ? at - 400 : 0;
    const std::string head = text.substr(from, at - from);
    // A chain that ends exactly where the value ends.
    static const std::regex chain_at_end(std::string("(?:") + kLookupChain + ")$", kRx);
    for (size_t start = 0; start <= head.size();) {
        std::smatch m;
        const std::string rest = head.substr(start);
        if (!std::regex_search(rest, m, chain_at_end)) break;
        if (m.suffix().length() == 0) return m[2].str();
        start += static_cast<size_t>(m.position(0)) + 1;
    }
    // Else the plain name the value ends in, past any trailing space, when no
    // name character, "." or "$" comes right before it.
    size_t name_end = head.size();
    while (name_end > 0 && std::isspace(static_cast<unsigned char>(head[name_end - 1]))) --name_end;
    size_t var_at = name_end;
    while (var_at > 0 && codelex::detail::ident_char(head[var_at - 1])) --var_at;
    if (var_at == name_end || (var_at > 0 && name_char(head[var_at - 1]))) return std::nullopt;
    const std::string name = head.substr(var_at, name_end - var_at);
    const std::optional<Scope> scope = enclosing_function(text, at);
    const size_t lo = scope ? scope->body_begin : 0;
    const size_t hi = scope ? scope->body_end : text.size();
    const std::string body = text.substr(lo, hi - lo);
    std::vector<std::string> names;
    const std::regex assign(name + R"(\s*(?::[^=;()]*)?=(?![=>]))", kRx);
    for (const std::smatch& m : unprefixed_matches(body, assign)) {
        const size_t rhs = lo + static_cast<size_t>(m.position(0) + m.length(0));
        const std::optional<std::string> chain = whole_chain(text.substr(rhs, rhs_end(text, rhs) - rhs));
        if (!chain) return std::nullopt;
        names.push_back(*chain);
    }
    if (scope) {
        const std::regex first_param(R"(\s*)" + name + R"(\b\s*[:,)]?)", kRx);
        if (std::regex_search(scope->params, first_param, std::regex_constants::match_continuous)) {
            const std::regex call(scope->name + R"(\s*(?:<[^<>()]*>)?\s*\()", kRx);
            for (const std::smatch& m : unprefixed_matches(text, call)) {
                // The declaration itself is no call.
                const std::string before = text.substr(0, static_cast<size_t>(m.position(0)));
                const size_t last = before.find_last_not_of(" \t\r\n");
                static const std::string kw = "function";
                if (last != std::string::npos && last + 1 >= kw.size() && before.substr(last + 1 - kw.size(), kw.size()) == kw)
                    continue;
                const size_t m_end = static_cast<size_t>(m.position(0) + m.length(0));
                const size_t arg_end = close_of(text, m_end - 1, '(', ')') - 1;
                const std::optional<std::string> chain = whole_chain(text.substr(m_end, arg_end - m_end));
                if (!chain) return std::nullopt;
                names.push_back(*chain);
            }
        }
    }
    if (names.empty()) return std::nullopt;
    return names.front();
}

// Every call in `all` that the file's own allowed list does not cover: a
// method looked up by a name outside that file's ALLOWED_CALLS or by a name
// that is not a literal, an `.invoke(` on anything but such a lookup, or a
// NativeFunction built on anything but such a lookup's virtualAddress.
std::vector<std::string> call_findings(const std::vector<Agent>& all) {
    std::vector<std::string> found;
    for (const Agent& a : all) {
        const std::string& text = a.text;
        const std::vector<std::string> list = allowed_calls(text);
        const std::set<std::string> allowed(list.begin(), list.end());
        if (std::regex_search(text, allowed_list()) && !listed_agent(a.name)) {
            std::string may;
            for (const std::string& l : kListedAgents) may += (may.empty() ? "" : ", ") + l;
            found.push_back(a.name + ": holds an ALLOWED_CALLS list, and only " + may + " may");
        }
        for (std::sregex_iterator it(text.begin(), text.end(), method_lookup()), end; it != end; ++it) {
            const int n = line_number(text, static_cast<size_t>(it->position(0)));
            if (!(*it)[2].matched)
                found.push_back(a.name + ":" + std::to_string(n) + ": a method looked up by a name that is not "
                                "a literal: " + line_at(text, n));
            else if (!allowed.count((*it)[2].str()))
                found.push_back(a.name + ":" + std::to_string(n) + ": " + (*it)[2].str() + " is not in " + a.name +
                                "'s ALLOWED_CALLS");
        }
        // A lookup by an unlisted name is already a finding above, so these
        // ask only whether each call is on a lookup by a literal name.
        for (std::sregex_iterator it(text.begin(), text.end(), invoke_call()), end; it != end; ++it) {
            const size_t at = static_cast<size_t>(it->position(0));
            if (!traced_name(text, at)) {
                const int n = line_number(text, at);
                found.push_back(a.name + ":" + std::to_string(n) + ": .invoke( on a method not looked up by a "
                                "literal name: " + line_at(text, n));
            }
        }
        for (std::sregex_iterator it(text.begin(), text.end(), native_function()), end; it != end; ++it) {
            const size_t at = static_cast<size_t>(it->position(0));
            const int n = line_number(text, at);
            const size_t m_end = at + static_cast<size_t>(it->length(0));
            if (a.name == kLaunchListed) {
                const std::optional<Scope> scope = enclosing_function(text, at);
                if (!scope || scope->name != kLaunchCaller ||
                    text.substr(scope->body_begin, scope->body_end - scope->body_begin)
                            .find("ALLOWED_CALLS.includes(") == std::string::npos)
                    found.push_back(a.name + ":" + std::to_string(n) + ": calls a game function outside " +
                                    kLaunchCaller + ": " + line_at(text, n));
                continue;
            }
            static const std::regex address(R"(\s*\(\s*(\w+)\s*\.\s*virtualAddress\s*,)", kRx);
            const std::string rest = text.substr(m_end);
            std::smatch am;
            const bool on_address = std::regex_search(rest, am, address, std::regex_constants::match_continuous);
            if (!on_address ||
                !traced_name(text, m_end + static_cast<size_t>(am.position(1)) + static_cast<size_t>(am.length(1))))
                found.push_back(a.name + ":" + std::to_string(n) + ": calls a game function: " + line_at(text, n));
        }
    }
    return found;
}

// Every difference between kit.ts's ALLOWED_CALLS and the method names in
// kit_methods.json (`data`), each way, plus any name either one lists twice.
std::vector<std::string> kit_methods_findings(const std::string& kit_text, const nlohmann::json& data) {
    const std::vector<std::string> listed = allowed_calls(kit_text);
    std::vector<std::string> named;
    for (const nlohmann::json& m : data.at("methods")) named.push_back(m.at("name").get<std::string>());
    const std::set<std::string> listed_set(listed.begin(), listed.end());
    const std::set<std::string> named_set(named.begin(), named.end());
    std::vector<std::string> found;
    for (const std::string& n : listed_set)
        if (!named_set.count(n)) found.push_back(n + " is in kit.ts's ALLOWED_CALLS but not in kit_methods.json");
    for (const std::string& n : named_set)
        if (!listed_set.count(n)) found.push_back(n + " is in kit_methods.json but not in kit.ts's ALLOWED_CALLS");
    for (const auto& [what, names] : {std::make_pair(std::string("kit.ts's ALLOWED_CALLS"), listed),
                                      std::make_pair(std::string("kit_methods.json"), named)}) {
        const std::set<std::string> unique(names.begin(), names.end());
        for (const std::string& n : unique)
            if (std::count(names.begin(), names.end(), n) > 1) found.push_back(n + " is listed twice in " + what);
    }
    return found;
}

nlohmann::json kit_methods() {
    return nlohmann::json::parse(hydra::read_file_text((sourcetree::root() / fs::u8path(kKitMethods)).u8string()));
}

// `text` with the literal `name` taken out of its ALLOWED_CALLS list, along
// with the comma and spaces after it. Line breaks stay, so every later line
// keeps its number.
std::string without_listed(const std::string& text, const std::string& name) {
    std::smatch m;
    REQUIRE(std::regex_search(text, m, allowed_list()));
    std::string body = m[1].str();
    const size_t at = body.find("\"" + name + "\"");
    REQUIRE(at != std::string::npos);
    size_t e = at + name.size() + 2;
    while (e < body.size() && (body[e] == ',' || body[e] == ' ')) ++e;
    body.erase(at, e - at);
    return text.substr(0, static_cast<size_t>(m.position(1))) + body +
           text.substr(static_cast<size_t>(m.position(1) + m.length(1)));
}

// ------------------------------------------------------ the world-stop check
// A world stop is the garbage collector's pause of every game thread, and it
// froze Clone Hero for good (the safety section of
// docs/agents/clone-hero-mcp.md). Il2Cpp.gc.choose is the bridge call that
// doc names. The others are where the bridge itself stops the world, in
// frida-il2cpp-bridge's dist/index.js: gc.choose runs the collector's
// liveness walk (the livenessCalculation* and livenessAllocateStruct exports)
// or calls gc.stopWorld, whose export is gcStopWorld (il2cpp_stop_gc_world).
// A line that names one outside a comment is a finding; a name inside a
// string counts, since an export is looked up by its name as a string.
const std::vector<std::regex>& world_stop_patterns() {
    static const std::vector<std::regex> rx = {
        std::regex(R"(\bgc\s*\.\s*choose\b)", kRx),
        std::regex(R"(\b(?:stopWorld|gcStopWorld)\b)", kRx),
        std::regex(R"(\bil2cpp_stop_gc_world\b)", kRx),
        std::regex(R"(\bliveness\w*)", kRx),
        std::regex(R"(\bil2cpp_unity_liveness\w*)", kRx),
    };
    return rx;
}

// Every line of an agent whose text outside comments names a world stop, as
// (line number, line).
std::vector<std::pair<int, std::string>> world_stop_findings(const std::string& text) {
    const std::string code = blanked(text, false);
    std::vector<std::pair<int, std::string>> found;
    size_t b = 0;
    int n = 0;
    while (b <= code.size()) {
        size_t e = code.find('\n', b);
        if (e == std::string::npos) e = code.size();
        ++n;
        const std::string line = code.substr(b, e - b);
        for (const std::regex& p : world_stop_patterns()) {
            if (std::regex_search(line, p)) {
                found.push_back({n, line_at(text, n)});
                break;
            }
        }
        if (e == code.size()) break;
        b = e + 1;
    }
    return found;
}

// --------------------------------------------------- the import and I/O check
// An agent imports only the Frida bridge, a sibling agent file (as
// "./<name>.js", which frida-compile builds from <name>.ts) or a .json data
// file directly in tools/ch_mcp (as "../<name>.json"). It loads nothing at
// run time (no dynamic import, no require) and names none of Frida's file,
// socket, stream or database classes, which are its only way to open a file
// or a socket (the file and I/O declarations of @types/frida-gum).

const char* const kBridge = "frida-il2cpp-bridge";

const std::vector<std::string>& frida_io_names() {
    static const std::vector<std::string> names = {
        "File",          "Socket",           "SocketListener",    "SocketConnection", "IOStream",
        "InputStream",   "OutputStream",     "UnixInputStream",   "UnixOutputStream", "Win32InputStream",
        "Win32OutputStream", "SqliteDatabase", "SqliteStatement",
    };
    return names;
}

// Whether `spec` names a file an agent may import.
bool allowed_import(const std::string& spec) {
    if (spec == kBridge) return true;
    const fs::path root = sourcetree::root();
    auto plain_name = [](const std::string& s) {
        return !s.empty() && s.find('/') == std::string::npos && s.find('\\') == std::string::npos &&
               s.find("..") == std::string::npos;
    };
    if (hydra::starts_with(spec, "./")) {
        const std::string rest = spec.substr(2);
        if (!plain_name(rest)) return false;
        fs::path built = fs::u8path(rest);
        if (built.extension() != ".js") return false;
        const fs::path source = root / fs::u8path(kAgentDir) / built.replace_extension(".ts");
        return fs::is_regular_file(source);
    }
    if (hydra::starts_with(spec, "../")) {
        const std::string rest = spec.substr(3);
        if (!plain_name(rest) || fs::u8path(rest).extension() != ".json") return false;
        return fs::is_regular_file(root / fs::u8path(kDataDir) / fs::u8path(rest));
    }
    return false;
}

// Every import an agent may not make, and every use of a file or socket, as
// "<file>:<line>: <why>: <line text>".
std::vector<std::string> import_findings(const Agent& a) {
    const std::string& text = a.text;
    const std::string no_comments = blanked(text, false);
    const std::string code = blanked(text, true);
    std::vector<std::string> found;
    auto add = [&](size_t at, const std::string& why) {
        const int n = line_number(text, at);
        found.push_back(a.name + ":" + std::to_string(n) + ": " + why + ": " + line_at(text, n));
    };
    static const std::regex keyword(R"(\b(import|export|require)\b)", kRx);
    static const std::regex static_import(R"(import\s*[^;"'()]*?(["'])([^"'\n]*)\1)", kRx);
    static const std::regex export_from(R"(export\b[^;"'()]*?\bfrom\s*(["'])([^"'\n]*)\1)", kRx);
    for (std::sregex_iterator it(code.begin(), code.end(), keyword), end; it != end; ++it) {
        const size_t at = static_cast<size_t>(it->position(0));
        if (at > 0 && name_char(code[at - 1])) continue;  // a field such as x.import
        const std::string word = (*it)[1].str();
        if (word == "require") {
            add(at, "loads a module at run time");
            continue;
        }
        const std::string rest = no_comments.substr(at);
        std::smatch m;
        if (word == "import") {
            if (!std::regex_search(rest, m, static_import, std::regex_constants::match_continuous)) {
                add(at, "an import this check cannot read, such as import(...)");
                continue;
            }
        } else if (!std::regex_search(rest, m, export_from, std::regex_constants::match_continuous)) {
            continue;  // a plain export, which loads nothing
        }
        if (!allowed_import(m[2].str())) add(at, "imports " + m[2].str());
    }
    for (const std::string& io : frida_io_names()) {
        const std::regex rx("\\b" + io + "\\b", kRx);
        for (std::sregex_iterator it(code.begin(), code.end(), rx), end; it != end; ++it) {
            const size_t at = static_cast<size_t>(it->position(0));
            if (at > 0 && name_char(code[at - 1])) continue;  // a field such as x.File
            add(at, "uses Frida's " + io);
        }
    }
    return found;
}

// Fails the case once for each finding, naming it.
void no_findings(const std::vector<std::string>& found) {
    for (const std::string& f : found) FAIL_CHECK(f);
}

// The agents with `line` added at the end of `name`, and the added line's
// number.
std::pair<std::vector<Agent>, int> with_line(std::vector<Agent> all, const std::string& name, const std::string& line) {
    for (Agent& a : all) {
        if (a.name != name) continue;
        if (!a.text.empty() && a.text.back() != '\n') a.text += '\n';
        a.text += line + "\n";
        return {all, line_number(a.text, a.text.size() - 1)};
    }
    FAIL("no agent named " << name);
    return {all, 0};
}

std::vector<std::string> only(const std::vector<Agent>& all, const std::string& name) {
    std::vector<std::string> out;
    for (const std::string& f : call_findings(all))
        if (hydra::starts_with(f, name + ":")) out.push_back(f);
    return out;
}

}  // namespace

TEST_CASE("code lexer: TypeScript comments, strings, regular expressions and templates") {
    const std::string t =
        "import \"frida-il2cpp-bridge\"; // a comment\n"
        "const r = /a\"b\\/c/g; const d = x / 2;\n"
        "/* gc.choose */ const s = `a ${f(\"}\")} b`;\n";
    std::vector<std::string> pieces;
    size_t covered = 0;
    for (const codelex::Piece& p : codelex::split(t, codelex::Lang::TypeScript)) {
        CHECK(p.begin == covered);
        covered = p.end;
        const char* tag = p.kind == codelex::Kind::Code ? "C:" : p.kind == codelex::Kind::Comment ? "#:" : "S:";
        pieces.push_back(tag + t.substr(p.begin, p.end - p.begin));
    }
    CHECK(covered == t.size());
    CHECK(pieces == std::vector<std::string>{
                        "C:import ", "S:\"frida-il2cpp-bridge\"", "C:; ", "#:// a comment",
                        "C:\nconst r = ", "S:/a\"b\\/c/g", "C:; const d = x / 2;\n", "#:/* gc.choose */",
                        "C: const s = ", "S:`a ${", "C:f(", "S:\"}\"", "C:)", "S:} b`", "C:;\n"});
    CHECK(codelex::language_of_extension(".ts") == codelex::Lang::TypeScript);
}

TEST_CASE("ch agents: the lexer covers every agent file, piece after piece") {
    for (const Agent& a : agents()) {
        CAPTURE(a.name);
        size_t covered = 0;
        for (const codelex::Piece& p : codelex::split(a.text, codelex::Lang::TypeScript)) {
            CHECK(p.begin == covered);
            CHECK(p.end > p.begin);
            covered = p.end;
        }
        CHECK(covered == a.text.size());
    }
}

TEST_CASE("ch agents: every game call is on its file's own list") {
    const std::vector<Agent> all = agents();
    for (const std::string& name : {kKitAgent, kMenuAgent, kLaunchListed, kGameManagerAgent}) {
        CAPTURE(name);
        CHECK_FALSE(allowed_calls(agent_named(all, name).text).empty());
    }
    const std::vector<std::string> found = call_findings(all);
    no_findings(found);
}

TEST_CASE("ch agents: the call check catches an unlisted call added to a real agent") {
    const std::vector<Agent> all = agents();
    agent_named(all, "clock.ts");
    // clock.ts holds no list, so it may look nothing up.
    CHECK(allowed_calls(agent_named(all, "clock.ts").text).empty());
    {
        const auto [texts, n] = with_line(all, "clock.ts", "go.method(\"SetActive\");");
        CHECK(only(texts, "clock.ts") ==
              std::vector<std::string>{"clock.ts:" + std::to_string(n) + ": SetActive is not in clock.ts's ALLOWED_CALLS"});
    }
    {
        const auto [texts, n] = with_line(all, "clock.ts", "export const ALLOWED_CALLS = [\"SetActive\"];");
        const std::vector<std::string> f = only(texts, "clock.ts");
        REQUIRE(f.size() == 1);
        CHECK(f[0].find("holds an ALLOWED_CALLS list") != std::string::npos);
    }
    {
        // A method called through a value no lookup made.
        const auto [texts, n] = with_line(all, kMenuAgent, "const stray = someValue.invoke(true);");
        const std::vector<std::string> f = only(texts, kMenuAgent);
        REQUIRE(f.size() == 1);
        CHECK(hydra::starts_with(f[0], kMenuAgent + ":" + std::to_string(n) + ": .invoke( on a method not looked up"));
    }
    {
        // A lookup in menu.ts by a name its list lacks.
        const auto [texts, n] = with_line(all, kMenuAgent, "const stray = o.method(\"SetActive\");");
        CHECK(only(texts, kMenuAgent) == std::vector<std::string>{kMenuAgent + ":" + std::to_string(n) +
                                                                  ": SetActive is not in menu.ts's ALLOWED_CALLS"});
    }
}

TEST_CASE("ch agents: kit.ts's list holds exactly the names in kit_methods.json") {
    const std::vector<Agent> all = agents();
    const std::string& kit = agent_named(all, kKitAgent).text;
    const nlohmann::json data = kit_methods();
    const std::vector<std::string> found = kit_methods_findings(kit, data);
    no_findings(found);

    // The same check with the list's first name taken out of kit.ts.
    const std::vector<std::string> listed = allowed_calls(kit);
    REQUIRE_FALSE(listed.empty());
    const std::string gone = listed.front();
    const std::string cut = without_listed(kit, gone);
    CHECK(kit_methods_findings(cut, data) ==
          std::vector<std::string>{gone + " is in kit_methods.json but not in kit.ts's ALLOWED_CALLS"});
}

TEST_CASE("ch agents: a lookup by a name of non-ASCII letters reads the whole name") {
    // kit.ts looks up one of the game's scrambled method names, which are
    // non-ASCII letters. Find that lookup by the lexer: a string literal with
    // a non-ASCII byte right after ".method(".
    std::vector<Agent> all = agents();
    const std::string kit = agent_named(all, kKitAgent).text;
    std::string literal;
    size_t dot = std::string::npos;
    for (const codelex::Piece& p : codelex::split(kit, codelex::Lang::TypeScript)) {
        if (p.kind != codelex::Kind::String || p.end - p.begin < 3) continue;
        const std::string s = kit.substr(p.begin, p.end - p.begin);
        if (std::none_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; })) continue;
        const std::string before = kit.substr(0, p.begin);
        const size_t last = before.find_last_not_of(" \t\r\n");
        const std::string call = ".method(";
        if (last == std::string::npos || last + 1 < call.size() || before.compare(last + 1 - call.size(), call.size(), call) != 0)
            continue;
        literal = s.substr(1, s.size() - 2);
        dot = last + 1 - call.size();
        break;
    }
    REQUIRE_FALSE(literal.empty());
    CAPTURE(literal);

    // The lookup reads the whole literal as its name.
    const std::string rest = kit.substr(dot);
    std::smatch m;
    REQUIRE(std::regex_search(rest, m, method_lookup(), std::regex_constants::match_continuous));
    REQUIRE(m[2].matched);
    CHECK(m[2].str() == literal);
    // So does the list, and so does a value set to the whole lookup chain.
    const std::vector<std::string> listed = allowed_calls(kit);
    CHECK(std::count(listed.begin(), listed.end(), literal) == 1);
    const size_t rhs = kit.rfind('=', dot) + 1;
    CHECK(whole_chain(kit.substr(rhs, rhs_end(kit, rhs) - rhs)) == literal);

    // With the name taken out of the list, the lookup is a finding by that
    // name, on its own line.
    for (Agent& a : all)
        if (a.name == kKitAgent) a.text = without_listed(kit, literal);
    const std::vector<std::string> found = only(all, kKitAgent);
    std::string shown;
    for (const std::string& f : found) shown += f + "\n";
    INFO("findings:\n" << shown);
    CHECK(found == std::vector<std::string>{kKitAgent + ":" + std::to_string(line_number(kit, dot)) + ": " + literal +
                                            " is not in kit.ts's ALLOWED_CALLS"});
}

TEST_CASE("ch agents: no agent stops the game's world") {
    const std::vector<Agent> all = agents();
    for (const char* name : {"state.ts", "menu.ts", "gamemanager.ts", "kit.ts"}) agent_named(all, name);
    for (const Agent& a : all) {
        CAPTURE(a.name);
        const auto found = world_stop_findings(a.text);
        CHECK(found.empty());
        for (const auto& [n, line] : found) MESSAGE(a.name << ":" << n << ": " << line);
    }
}

TEST_CASE("ch agents: the world-stop check catches a stop added to a real agent") {
    const std::string gm = agent_named(agents(), kGameManagerAgent).text;
    REQUIRE(world_stop_findings(gm).empty());
    for (const std::string bad : {"const held = Il2Cpp.gc.choose(klass);", "Il2Cpp.gc.stopWorld();",
                                  "Il2Cpp.exports.gcStopWorld();",
                                  "Module.getExportByName(null, \"il2cpp_stop_gc_world\");",
                                  "Il2Cpp.exports.livenessCalculationBegin(klass, 0, cb, NULL, w, w);"}) {
        CAPTURE(bad);
        std::string text = gm;
        if (!text.empty() && text.back() != '\n') text += '\n';
        text += bad + "\n";
        CHECK(world_stop_findings(text) ==
              std::vector<std::pair<int, std::string>>{{line_number(text, text.size() - 1), bad}});
        // The same line as a comment is no finding.
        CHECK(world_stop_findings(gm + "\n// " + bad + "\n").empty());
    }
}

TEST_CASE("ch agents: an agent imports only the bridge, its siblings and tools/ch_mcp data, and opens no file") {
    const std::vector<Agent> all = agents();
    std::vector<std::string> found;
    for (const Agent& a : all)
        for (std::string& f : import_findings(a)) found.push_back(std::move(f));
    no_findings(found);
}

TEST_CASE("ch agents: the import check catches a file reader added to a real agent") {
    const Agent menu = agent_named(agents(), kMenuAgent);
    REQUIRE(import_findings(menu).empty());
    for (const std::string bad : {"import { readFileSync } from \"fs\";", "import * as net from \"net\";",
                                  "import X from \"../../../src/core/stored_versions.json\";",
                                  "import { nothing } from \"./no_such_agent.js\";",
                                  "export { readFileSync } from \"fs\";", "const fs = require(\"fs\");",
                                  "const m = await import(\"./kit.js\");", "const f = new File(\"x.txt\", \"r\");",
                                  "const text = File.readAllText(\"x.txt\");",
                                  "Socket.connect({ host: \"127.0.0.1\", port: 1 });"}) {
        CAPTURE(bad);
        Agent a = menu;
        if (!a.text.empty() && a.text.back() != '\n') a.text += '\n';
        a.text += bad + "\n";
        const int n = line_number(a.text, a.text.size() - 1);
        const std::vector<std::string> f = import_findings(a);
        REQUIRE(f.size() == 1);
        CHECK(hydra::starts_with(f[0], kMenuAgent + ":" + std::to_string(n) + ": "));
    }
}

// ------------------------------------------- reading by name, and no address
// Ported from the by-name and launch cases of the former Python test of the
// agents. An agent reads a field by its name and never by a raw offset (the
// user's rulings 2 and 5 of 2026-10-30 allow writes and method calls, not
// reads by offset). The launch agent holds no address: every RVA arrives in
// its arm message, from launch_patch.json.

namespace {

const char* const kLaunchPatch = "tools/ch_mcp/launch_patch.json";
const std::string kLaunchCore = "launch_core.ts";

// Every line of an agent that reads by raw offset, as (line number, line).
std::vector<std::pair<int, std::string>> offset_read_findings(const std::string& text) {
    static const std::regex rx(R"(add\(0x)", kRx);
    std::vector<std::pair<int, std::string>> found;
    for (std::sregex_iterator it(text.begin(), text.end(), rx), end; it != end; ++it) {
        const int n = line_number(text, static_cast<size_t>(it->position(0)));
        found.push_back({n, line_at(text, n)});
    }
    return found;
}

// Every hex number written in `text`, as the line it sits on.
std::vector<std::string> hex_literal_lines(const std::string& text) {
    static const std::regex rx(R"(\b0x[0-9A-Fa-f]+\b)", kRx);
    std::vector<std::string> found;
    for (std::sregex_iterator it(text.begin(), text.end(), rx), end; it != end; ++it)
        found.push_back(line_at(text, line_number(text, static_cast<size_t>(it->position(0)))));
    return found;
}

}  // namespace

TEST_CASE("ch agents: no agent reads by offset") {
    const std::vector<Agent> all = agents();
    for (const char* name : {"clock.ts", "state.ts", "menu.ts", "kit.ts"}) agent_named(all, name);
    for (const Agent& a : all) {
        CAPTURE(a.name);
        CHECK(offset_read_findings(a.text).empty());
    }
}

TEST_CASE("ch agents: the offset check catches a read added to a real agent") {
    const std::string clock = agent_named(agents(), "clock.ts").text;
    REQUIRE(offset_read_findings(clock).empty());
    const std::string bad = "const v = gm.handle.add(0x70).readDouble();";
    std::string text = clock;
    if (!text.empty() && text.back() != '\n') text += '\n';
    text += bad + "\n";
    CHECK(offset_read_findings(text) ==
          std::vector<std::pair<int, std::string>>{{line_number(text, text.size() - 1), bad}});
}

TEST_CASE("ch agents: launch.ts's list is launch_patch.json's calls, and neither launch file holds an address") {
    const std::vector<Agent> all = agents();
    const std::string& launch = agent_named(all, kLaunchListed).text;
    const std::string& core = agent_named(all, kLaunchCore).text;
    const nlohmann::json data =
        nlohmann::json::parse(hydra::read_file_text((sourcetree::root() / fs::u8path(kLaunchPatch)).u8string()));
    std::vector<std::string> named;
    for (const nlohmann::json& c : data.at("calls")) named.push_back(c.at("name").get<std::string>());
    REQUIRE_FALSE(named.empty());
    CHECK(allowed_calls(launch) == named);
    CHECK(allowed_calls(core).empty());
    CHECK(hex_literal_lines(launch).empty());
    CHECK(hex_literal_lines(core).empty());
    // The check reads a hex number when one is there.
    CHECK(hex_literal_lines(launch + "\nconst at = 0xFE5F50;\n") ==
          std::vector<std::string>{"const at = 0xFE5F50;"});
}
