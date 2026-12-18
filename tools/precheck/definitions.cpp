#include "definitions.h"

#include "core/strutil.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <unordered_map>
#include <unordered_set>

namespace precheck {

namespace {

// The keywords that start a statement or an expression and never a
// declaration. A definition's return-type words hold none of them, so
// "return f(x) {" is not a definition of f; "static int f(x) {" is, though
// static and int are keywords.
const char* const kStatementKeywords[] = {"return", "else", "new", "delete", "throw",
                                          "case", "do", "goto", "co_return"};

const std::unordered_set<std::string>& keywords() {
    static const std::unordered_set<std::string> set = [] {
        std::unordered_set<std::string> s = {
            "alignas", "alignof", "auto", "bool", "break", "catch", "char", "class", "const", "constexpr",
            "const_cast", "continue", "decltype", "default", "double", "dynamic_cast", "enum",
            "explicit", "extern", "false", "float", "for", "friend", "if", "inline", "int", "long", "mutable",
            "namespace", "noexcept", "nullptr", "operator", "private", "protected", "public", "reinterpret_cast",
            "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "switch",
            "template", "this", "true", "try", "typedef", "typename", "union", "unsigned", "using", "virtual",
            "void", "volatile", "while", "size_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
            "uint32_t", "uint64_t"};
        for (const char* k : kStatementKeywords) s.insert(k);
        return s;
    }();
    return set;
}

// Names that are not keywords but are still not helpers: the doctest test
// macros and main (and the doctest assertions, kDoctestAssertPattern).
bool not_function_name(const std::string& name) {
    static const std::unordered_set<std::string> set = {"TEST_CASE", "SUBCASE", "TEST_SUITE", "main"};
    if (set.count(name)) return true;
    static const std::regex asserts(kDoctestAssertPattern);
    return std::regex_match(name, asserts);
}

}  // namespace

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
bool ident_start(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }

namespace {

using hydra::is_ascii_space;

// "name::" qualifiers (with any spaces around the "::") dropped, every one,
// left to right.
std::string drop_qualifiers(const std::string& t) {
    std::string out;
    out.reserve(t.size());
    size_t i = 0;
    while (i < t.size()) {
        if (!word_char(t[i]) || (i > 0 && word_char(t[i - 1]))) {
            out += t[i++];
            continue;
        }
        size_t j = i;
        while (j < t.size() && word_char(t[j])) ++j;
        if (ident_start(t[i])) {
            size_t k = j;
            while (k < t.size() && is_ascii_space(t[k])) ++k;
            if (k + 1 < t.size() && t[k] == ':' && t[k + 1] == ':') {
                k += 2;
                while (k < t.size() && is_ascii_space(t[k])) ++k;
                i = k;
                continue;
            }
        }
        out.append(t, i, j - i);
        i = j;
    }
    return out;
}

// The body tokens: a word, a number (with its digit separators and any
// suffix), an empty-looking string or char literal (the code view blanks
// their insides), "->", "::", or any other one character.
std::vector<std::string> body_tokens(const std::string& t) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < t.size()) {
        const char c = t[i];
        if (is_ascii_space(c)) {
            ++i;
            continue;
        }
        size_t j = i + 1;
        if (ident_start(c)) {
            while (j < t.size() && word_char(t[j])) ++j;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            while (j < t.size() && (word_char(t[j]) || t[j] == '.' || t[j] == '\'')) ++j;
        } else if (c == '"' || c == '\'') {
            size_t k = i + 1;
            while (k < t.size() && is_ascii_space(t[k])) ++k;
            if (k < t.size() && t[k] == c) j = k + 1;
        } else if (i + 1 < t.size() && ((c == '-' && t[i + 1] == '>') || (c == ':' && t[i + 1] == ':'))) {
            j = i + 2;
        } else if (static_cast<unsigned char>(c) >= 0x80) {
            // One character, however many UTF-8 bytes it takes.
            while (j < t.size() && (static_cast<unsigned char>(t[j]) & 0xC0) == 0x80) ++j;
        }
        out.push_back(t.substr(i, j - i));
        i = j;
    }
    return out;
}

// What the finder matches at a line start, read from that line start to the
// first ";", "{" or "}" after it. None of its parts can hold one of those
// three, so the match always ends at that first brace.
const std::regex& function_head() {
    static const std::regex rx(
        R"([ \t]*(?:template\s*<[^;{}]*>\s*)?((?:[A-Za-z_][\w:]*(?:<[^;{}()]*>)?[\s\*&]+)+?)([A-Za-z_]\w*)\s*\(([^;{}]*?)\)\s*(?:const\s*)?(?:noexcept\s*)?(?:->\s*[^;{}()]+?)?\{)");
    return rx;
}

// A named lambda, read from "auto" or "const" to the first ";", "{" or "}"
// after its capture list.
const std::regex& lambda_head() {
    static const std::regex rx(
        R"((?:auto|const\s+auto)\s*&?\s*([A-Za-z_]\w*)\s*=\s*\[[^\]]*\]\s*(?:\(([^;{}]*?)\))?\s*(?:mutable\s*)?(?:->\s*[^;{}()]+?)?\{)");
    return rx;
}

const std::regex& statement_word() {
    static const std::regex rx = [] {
        std::string alt;
        for (const char* k : kStatementKeywords) alt += (alt.empty() ? "" : "|") + std::string(k);
        return std::regex("\\b(" + alt + ")\\b", std::regex::icase);
    }();
    return rx;
}

const std::regex& namespace_head() {
    static const std::regex rx(R"(\bnamespace\b[^;{}]*$|\bextern\s*"[^"]*"\s*$)", std::regex::icase);
    return rx;
}

size_t first_of_braces(const std::string& code, size_t from) { return code.find_first_of(";{}", from); }

// Calls found(start, open, name, params) for each named lambda in `code`:
// `start` is where its match begins, `open` its "{". The one lambda reader;
// definitions() and named_places() both take their lambdas from it.
template <class Found>
void each_named_lambda(const std::string& code, Found found) {
    size_t next = 0;
    for (size_t i = 0; i < code.size(); ++i) {
        if (i < next || (code[i] != 'a' && code[i] != 'c')) continue;
        if (i > 0 && word_char(code[i - 1])) continue;
        if (code.compare(i, 4, "auto") != 0 && code.compare(i, 5, "const") != 0) continue;
        const size_t lb = code.find_first_of("[;{}", i);
        if (lb == std::string::npos || code[lb] != '[') continue;
        const size_t rb = code.find(']', lb + 1);
        if (rb == std::string::npos) continue;
        const size_t q = first_of_braces(code, rb + 1);
        if (q == std::string::npos || code[q] != '{') continue;
        std::smatch m;
        const auto b = code.begin() + static_cast<std::ptrdiff_t>(i);
        const auto e = code.begin() + static_cast<std::ptrdiff_t>(q + 1);
        if (!std::regex_match(b, e, m, lambda_head())) continue;
        found(i, q, m[1].str(), m[2].str());
        next = q + 1;
    }
}

}  // namespace

const char* const kDoctestAssertPattern =
    R"((?:FAST_)?(?:CHECK|REQUIRE|WARN)(?:_(?:EQ|NE|GT|GE|LT|LE|UNARY(?:_FALSE)?|FALSE(?:_MESSAGE)?|MESSAGE|NOTHROW(?:_MESSAGE)?|THROWS\w*))?)";

const std::string& assert_call_pattern() {
    static const std::string p = "\\b(" + std::string(kDoctestAssertPattern) + "|assert\\w*|self\\.assert\\w*)\\s*\\(";
    return p;
}

bool is_namespace_head(const std::string& head) { return std::regex_search(head, namespace_head()); }

bool is_cpp_keyword(const std::string& word) { return keywords().count(word) != 0; }

Normalised normalise(const std::string& text) {
    Normalised n;
    std::unordered_map<std::string, std::string> names;
    std::string prev;
    for (const std::string& raw : body_tokens(drop_qualifiers(text))) {
        std::string tok = raw;
        if (tok[0] == '"') {
            tok = "S";
        } else if (tok[0] == '\'') {
            tok = "C";
        } else if (ident_start(tok[0]) && !is_cpp_keyword(tok) && prev != "." && prev != "->") {
            auto it = names.find(tok);
            if (it == names.end()) it = names.emplace(tok, "v" + std::to_string(names.size())).first;
            tok = it->second;
        }
        n.key += tok;
        n.key += ' ';
        prev = raw;
        ++n.tokens;
    }
    return n;
}

std::vector<Definition> definitions(const View& view, const Braces& braces, const std::string& file,
                                    bool names_only) {
    const std::string& code = view.code;
    std::unordered_map<size_t, bool> ns_memo;
    auto is_ns = [&](size_t o) {
        auto it = ns_memo.find(o);
        if (it != ns_memo.end()) return it->second;
        const size_t from = o > kNamespaceLookBack ? o - kNamespaceLookBack : 0;
        const std::string before = code.substr(from, o - from);
        const size_t cut = before.find_last_of(";{}");
        const std::string head = cut == std::string::npos ? before : before.substr(cut + 1);
        const bool ns = is_namespace_head(head);
        ns_memo[o] = ns;
        return ns;
    };
    auto at_top = [&](size_t o) {
        for (size_t p = braces.parent(o); p != Braces::kTop; p = braces.parent(p))
            if (!is_ns(p)) return false;
        return true;
    };

    std::vector<Definition> defs;
    // `start` is where the match begins, `open` its "{".
    auto add = [&](size_t start, size_t open, const std::string& pre, const std::string& name,
                   const std::string& params, bool lambda) {
        const std::optional<size_t> end = braces.close(open, code.size());
        if (!end) return;
        if (!lambda && !at_top(open)) return;
        if (is_cpp_keyword(name) || not_function_name(name)) return;
        if (!lambda && std::regex_search(pre, statement_word())) return;
        Definition d;
        d.file = file;
        d.name = name;
        d.lambda = lambda;
        if (!names_only) {
            const Normalised n = normalise(params + " " + code.substr(open, *end - open + 1));
            d.key = n.key;
            d.tokens = n.tokens;
        }
        size_t first = start;
        while (first < open && is_ascii_space(code[first])) ++first;
        d.line = view.line_of(first);
        d.last_line = view.line_of(*end);
        defs.push_back(std::move(d));
    };

    // Functions: a match starts at a line start and ends at the first brace
    // after it; the next search starts after the match.
    size_t next = 0;
    for (size_t p : view.line_starts) {
        if (p < next || p >= code.size()) continue;
        size_t s = p;
        while (s < code.size() && (code[s] == ' ' || code[s] == '\t')) ++s;
        if (s >= code.size() || !ident_start(code[s])) continue;
        const size_t q = first_of_braces(code, p);
        if (q == std::string::npos || code[q] != '{') continue;
        std::smatch m;
        const auto b = code.begin() + static_cast<std::ptrdiff_t>(p);
        const auto e = code.begin() + static_cast<std::ptrdiff_t>(q + 1);
        if (!std::regex_match(b, e, m, function_head())) continue;
        add(p, q, m[1].str(), m[2].str(), m[3].str(), false);
        next = q + 1;
    }

    // Named lambdas: a match starts at a word "auto" or "const" anywhere.
    each_named_lambda(code, [&](size_t start, size_t open, const std::string& name, const std::string& params) {
        add(start, open, "", name, params, true);
    });
    return defs;
}

std::vector<Definition> definitions(const View& view, const std::string& file, bool names_only) {
    return definitions(view, Braces(view.code), file, names_only);
}

std::vector<std::string> head_tokens(const std::string& t) {
    static const char* const kPairs[] = {"::", "->", "&&", "==", "!=", "<=", ">="};
    std::vector<std::string> out;
    size_t i = 0;
    while (i < t.size()) {
        if (is_ascii_space(t[i])) {
            ++i;
            continue;
        }
        size_t j = i + 1;
        if (word_char(t[i])) {
            while (j < t.size() && word_char(t[j])) ++j;
        } else {
            for (const char* p : kPairs)
                if (t.compare(i, 2, p) == 0) j = i + 2;
        }
        out.push_back(t.substr(i, j - i));
        i = j;
    }
    return out;
}

bool is_ident(const std::string& tok) { return !tok.empty() && ident_start(tok[0]) && !is_cpp_keyword(tok); }

namespace {

using hydra::trim;

// The text before a "{" or ";" with what never names it removed:
// preprocessor lines, access labels, attributes and any leading
// template<...> heads.
std::string strip_head(const std::string& raw) {
    std::string t;
    size_t i = 0;
    while (i <= raw.size()) {
        size_t nl = raw.find('\n', i);
        if (nl == std::string::npos) nl = raw.size();
        const std::string line = raw.substr(i, nl - i);
        if (trim(line).rfind('#', 0) != 0) t += line + ' ';
        i = nl + 1;
    }
    static const std::regex labels(R"(\b(?:public|private|protected)\s*:(?!:))");
    t = std::regex_replace(t, labels, " ");
    for (size_t a = t.find("[["); a != std::string::npos; a = t.find("[[")) {
        const size_t z = t.find("]]", a + 2);
        if (z == std::string::npos) break;
        t.erase(a, z + 2 - a);
    }
    t = trim(t);
    while (t.rfind("template", 0) == 0 && (t.size() == 8 || !word_char(t[8]))) {
        const size_t lt = t.find('<');
        if (lt == std::string::npos) break;
        int depth = 0;
        size_t k = lt;
        for (; k < t.size(); ++k) {
            if (t[k] == '<') ++depth;
            if (t[k] == '>' && --depth == 0) break;
        }
        if (k >= t.size()) break;
        t = trim(t.substr(k + 1));
    }
    return t;
}

// The index of the ")" that closes the "(" at `open`, or npos.
size_t close_paren(const std::vector<std::string>& toks, size_t open) {
    int depth = 0;
    for (size_t k = open; k < toks.size(); ++k) {
        if (toks[k] == "(") ++depth;
        if (toks[k] == ")" && --depth == 0) return k;
    }
    return std::string::npos;
}

// class/struct/union/enum, then the type's name: the last word before a
// base list's ":" (or the end), skipping template arguments, alignas(...)
// and "final". A "(" outside those means a function returning the type.
bool read_type(const std::vector<std::string>& toks, Head& h) {
    size_t k = 0;
    while (k < toks.size() && (toks[k] == "typedef" || toks[k] == "friend")) ++k;
    if (k >= toks.size()) return false;
    const std::string& kw = toks[k];
    if (kw != "class" && kw != "struct" && kw != "union" && kw != "enum") return false;
    h.kind = kw == "enum" ? HeadKind::Enum : HeadKind::Type;
    ++k;
    if (h.kind == HeadKind::Enum && k < toks.size() && (toks[k] == "class" || toks[k] == "struct")) ++k;
    std::string name;
    for (; k < toks.size(); ++k) {
        const std::string& t = toks[k];
        if (t == ":") break;
        if (t == "alignas" && k + 1 < toks.size() && toks[k + 1] == "(") {
            k = close_paren(toks, k + 1);
            if (k == std::string::npos) return false;
            continue;
        }
        if (t == "<") {
            int depth = 0;
            for (; k < toks.size(); ++k) {
                if (toks[k] == "<") ++depth;
                if (toks[k] == ">" && --depth == 0) break;
            }
            continue;
        }
        if (t == "(") return false;
        if (t != "final" && is_ident(t)) name = t;
    }
    h.name = name;
    return true;
}

// A constant: const, constexpr or static before a name followed by "=" (a
// declaration) or by the head's "{". Nothing before the name holds a "(".
bool read_constant(const std::vector<std::string>& toks, bool head, Head& h) {
    size_t end = toks.size();
    int depth = 0;
    for (size_t k = 0; k < toks.size(); ++k) {
        if (toks[k] == "(" || toks[k] == "[") ++depth;
        if (toks[k] == ")" || toks[k] == "]") --depth;
        if (depth == 0 && toks[k] == "=") {
            end = k;
            break;
        }
    }
    if (end == toks.size() && !head) return false;
    if (end != toks.size() && head && end + 1 != toks.size()) return false;
    bool marked = false;
    for (size_t k = 0; k < end; ++k) {
        if (toks[k] == "(") return false;
        if (toks[k] == "const" || toks[k] == "constexpr" || toks[k] == "static") marked = true;
    }
    if (!marked) return false;
    // A trailing array bound ("kTable[]", "kTable[3]") belongs to the name.
    size_t last = end;
    while (last > 0 && toks[last - 1] == "]") {
        while (last > 0 && toks[last - 1] != "[") --last;
        if (last > 0) --last;
    }
    if (last == 0 || !is_ident(toks[last - 1])) return false;
    h.kind = HeadKind::Constant;
    h.name = toks[last - 1];
    return true;
}

// A function: a name, its "(...)", then only what may follow a signature
// (cv and ref qualifiers, noexcept, override, final, a trailing return
// type, a constructor's initialiser list, or a "= ..." specifier). The name
// is the word before the first "(", so any Class:: before it is dropped;
// a keyword there (if, for, while, switch, catch) is a statement's block.
//
// With `operators`, an operator overload is a function too, named as
// written: "operator" and the tokens up to its parameters' "(", symbols
// joined ("operator==", "operator()", "operator[]") and words after a space
// ("operator bool").
bool read_function(const std::vector<std::string>& toks, Head& h, bool operators) {
    size_t open = 0;
    size_t name_first = std::string::npos;  // the "operator" token of an overload
    for (; open < toks.size(); ++open) {
        const std::string& t = toks[open];
        if (operators && t == "operator") {
            name_first = open;
            size_t k = open + 1;
            // operator() names its own "()"; its parameters' "(" follows.
            if (k + 1 < toks.size() && toks[k] == "(" && toks[k + 1] == ")") k += 2;
            while (k < toks.size() && toks[k] != "(") ++k;
            open = k;
            break;
        }
        if (t == "(") break;
        if (t == "=" || t == "." || t == "->") return false;
    }
    if (open >= toks.size()) return false;
    std::string name;
    if (name_first != std::string::npos) {
        if (open == name_first + 1) return false;
        name = "operator";
        for (size_t k = name_first + 1; k < open; ++k) name += (word_char(toks[k][0]) ? " " : "") + toks[k];
    } else {
        if (open == 0 || !is_ident(toks[open - 1])) return false;
        name = toks[open - 1];
        name_first = open - 1;
    }
    const size_t close = close_paren(toks, open);
    if (close == std::string::npos) return false;
    for (size_t k = close + 1; k < toks.size(); ++k) {
        const std::string& t = toks[k];
        // A trailing return type, an initialiser list, or a pure, defaulted
        // or deleted function's "= ...": the rest is not read.
        if (t == "->" || t == ":" || t == "=") break;
        if (t == "noexcept" && k + 1 < toks.size() && toks[k + 1] == "(") {
            k = close_paren(toks, k + 1);
            if (k == std::string::npos) return false;
            continue;
        }
        if (t != "const" && t != "volatile" && t != "noexcept" && t != "override" && t != "final" && t != "&" &&
            t != "&&" && t != "mutable")
            return false;
    }
    h.kind = HeadKind::Function;
    h.name = name;
    // The name as written: walk back over a destructor's "~" and each
    // "Class::" (or "Class<...>::") before it.
    h.qualified = h.name;
    size_t j = name_first;
    if (j >= 1 && toks[j - 1] == "~") {
        h.qualified = "~" + h.qualified;
        --j;
    }
    while (j >= 2 && toks[j - 1] == "::") {
        size_t k = j - 2;
        if (toks[k] == ">") {
            int depth = 0;
            for (;; --k) {
                if (toks[k] == ">") ++depth;
                if (toks[k] == "<" && --depth == 0) break;
                if (k == 0) return true;
            }
            if (k == 0) return true;
            --k;
        }
        if (!is_ident(toks[k])) break;
        h.qualified = toks[k] + "::" + h.qualified;
        j = k;
    }
    return true;
}

}  // namespace

Head classify(const std::string& raw, bool head, bool operators) {
    const std::string t = strip_head(raw);
    Head h;
    if (is_namespace_head(t)) {
        h.kind = HeadKind::Namespace;
        return h;
    }
    const std::vector<std::string> toks = head_tokens(t);
    if (read_type(toks, h) || read_constant(toks, head, h) || read_function(toks, h, operators)) return h;
    return Head{};
}

bool closes_namespace(const std::string& code, const Braces& braces, size_t close) {
    const size_t open = braces.innermost(close);
    if (open == Braces::kTop || code[open] != '{') return false;
    const size_t cut = open == 0 ? std::string::npos : code.find_last_of(";{}", open - 1);
    const size_t from = cut == std::string::npos ? 0 : cut + 1;
    return is_namespace_head(code.substr(from, open - from));
}

size_t head_start(const std::string& code, const Braces& braces, size_t at) {
    size_t end = at;
    for (;;) {
        const size_t prev = end == 0 ? std::string::npos : code.find_last_of(";{}", end - 1);
        if (prev == std::string::npos) return 0;
        if (code[prev] == '}' && !closes_namespace(code, braces, prev)) {
            const std::string after = trim(code.substr(prev + 1, end - prev - 1));
            const size_t open = braces.innermost(prev);
            if (open != Braces::kTop && (after.empty() || after[0] == ',' || after[0] == ')')) {
                end = open;
                continue;
            }
        }
        return prev + 1;
    }
}

bool is_test_case_macro(const std::string& name) {
    static const std::unordered_set<std::string> set = {"TEST_CASE", "TEST_CASE_FIXTURE", "DOCTEST_TEST_CASE",
                                                        "SCENARIO"};
    return set.count(name) != 0;
}

namespace {

// The doctest macro whose block holds test cases the way a namespace holds
// functions.
constexpr const char* kTestSuiteMacro = "TEST_SUITE";

// The first byte of a place's head at or after `s` and before `limit`:
// blanks, preprocessor lines and access labels skipped.
size_t place_start(const std::string& code, size_t s, size_t limit) {
    static const std::regex label(R"(^(?:public|private|protected)\s*:(?!:))");
    for (;;) {
        while (s < limit && is_ascii_space(code[s])) ++s;
        if (s >= limit) return limit;
        const size_t eol = std::min(code.find('\n', s), limit);
        if (code[s] == '#') {
            s = eol;
            continue;
        }
        const std::string rest = code.substr(s, eol - s);
        std::smatch m;
        if (std::regex_search(rest, m, label)) {
            s += static_cast<size_t>(m.length(0));
            continue;
        }
        return s;
    }
}

// A test case's title: the raw text inside the first string literal of its
// head, which runs from `from` to `to`. Empty when the head holds none.
std::string test_case_title(const View& view, size_t from, size_t to) {
    const size_t q1 = view.code.find('"', from);
    if (q1 == std::string::npos || q1 >= to) return "";
    // The code view blanks a literal's inside, so the next quote closes it.
    const size_t q2 = view.code.find('"', q1 + 1);
    if (q2 == std::string::npos || q2 >= to) return "";
    return view.raw.substr(q1 + 1, q2 - q1 - 1);
}

std::string member_name(const std::string& scope, const std::string& name) {
    return scope.empty() ? name : scope + "::" + name;
}

bool is_statement_word(const std::string& tok) {
    for (const char* k : kStatementKeywords)
        if (tok == k) return true;
    return false;
}

// The words a variable declaration never starts with: lines that name a type
// or a namespace, or declare nothing the scan names.
bool starts_non_variable(const std::string& tok) {
    static const std::unordered_set<std::string> set = {"using", "typedef", "friend", "static_assert",
                                                        "namespace", "class", "struct", "union", "enum"};
    return set.count(tok) != 0;
}

// The token index where a name written with "Class::" qualifiers or a
// destructor's "~" before it starts, given the index of its last word.
size_t qualified_start(const std::vector<std::string>& toks, size_t name) {
    size_t j = name;
    if (j >= 1 && toks[j - 1] == "~") --j;
    while (j >= 2 && toks[j - 1] == "::" && is_ident(toks[j - 2])) j -= 2;
    return j;
}

// Is a name whose qualified form starts at `start` written after a type: at
// least one word before it, and none of them a statement keyword ("return
// f(x);" and "f(x);" call f, they do not declare it).
bool after_a_type(const std::vector<std::string>& toks, size_t start) {
    if (start == 0) return false;
    for (size_t k = 0; k < start; ++k)
        if (is_statement_word(toks[k])) return false;
    return true;
}

// The variables or data members a declaration ending at ";" declares, one
// for each top-level declarator ("int a, b[2] = {}" declares a and b), each
// named as written after `scope`. The first declarator's name follows its
// type; a later one's name is its first word.
std::vector<std::string> variable_names(const std::vector<std::string>& toks, const std::string& scope) {
    std::vector<std::string> names;
    bool first = true;
    for (size_t k = 0; k < toks.size();) {
        // The declarator runs to the next "," outside brackets. Angle
        // brackets count only before its "=", where they are a type's.
        size_t end = k;
        int depth = 0;
        bool init = false;
        size_t stop = std::string::npos;  // where its name ends: "=", "{", "[" or a bit-field's ":"
        size_t name = std::string::npos;
        bool call = false;
        for (; end < toks.size(); ++end) {
            const std::string& t = toks[end];
            if (depth == 0) {
                if (t == ",") break;
                if (stop == std::string::npos) {
                    if (t == "=" || t == "{" || t == "[" || t == ":") {
                        stop = end;
                    } else if (t == "(" || t == "." || t == "->") {
                        call = true;
                    } else if (is_ident(t)) {
                        name = end;
                    }
                }
                if (t == "=") init = true;
            }
            if (t == "(" || t == "[" || t == "{" || (!init && t == "<")) ++depth;
            if (t == ")" || t == "]" || t == "}" || (!init && t == ">")) --depth;
        }
        const size_t start = name == std::string::npos ? name : qualified_start(toks, name);
        const bool declares = !call && name != std::string::npos && (!first || after_a_type(toks, start));
        // A first declarator that declares nothing makes the line no
        // declaration ("a = 1, b = 2;" assigns).
        if (!declares && first) return {};
        if (declares) {
            std::string written;
            for (size_t j = start; j <= name; ++j) written += toks[j];
            names.push_back(member_name(scope, written));
        }
        first = false;
        k = end + 1;
    }
    return names;
}

// The names a declaration ending at ";" declares (Declaration in
// definitions.h), each named after `scope`: a function's from classify, a
// variable's from variable_names. Types, enums, constants and the lines
// starts_non_variable names declare none, except a friend line classify
// reads as a function: that line declares the function it befriends.
std::vector<std::string> declared_names(const std::string& raw, const std::string& scope) {
    const Head h = classify(raw, false, true);
    if (h.kind != HeadKind::Function && h.kind != HeadKind::Other) return {};
    const std::vector<std::string> toks = head_tokens(strip_head(raw));
    if (toks.empty()) return {};
    const bool friend_function = toks[0] == "friend" && h.kind == HeadKind::Function;
    if (starts_non_variable(toks[0]) && !friend_function) return {};
    if (h.kind == HeadKind::Function) {
        // The name's last word: an overload's "operator", else the word
        // before the first "(".
        const size_t op = static_cast<size_t>(std::find(toks.begin(), toks.end(), "operator") - toks.begin());
        const size_t open = static_cast<size_t>(std::find(toks.begin(), toks.end(), "(") - toks.begin());
        const size_t name = op < open ? op + 1 : open;
        if (name == 0 || name > toks.size() || !after_a_type(toks, qualified_start(toks, name - 1))) return {};
        return {member_name(scope, h.qualified)};
    }
    return variable_names(toks, scope);
}

// A #define line's macro name, or empty.
std::string defined_macro(const std::string& line) {
    static const std::regex rx(R"(^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*))");
    std::smatch m;
    return std::regex_search(line, m, rx) ? m[1].str() : std::string();
}

class PlaceFinder {
public:
    PlaceFinder(const View& view, const Braces& braces) : view_(view), code_(view.code), braces_(braces) {}

    std::vector<NamedPlace> run() {
        declaring_[Braces::kTop] = "";
        decl_scopes_[Braces::kTop] = "";
        walk(Braces::kTop, "", "");
        std::vector<NamedPlace> lambdas;
        each_named_lambda(code_, [&](size_t start, size_t open, const std::string& name, const std::string&) {
            lambda_opens_.insert(open);
            if (is_cpp_keyword(name) || not_function_name(name)) return;
            const std::optional<size_t> end = braces_.close(open, code_.size());
            if (!end) return;
            lambdas.push_back(place(PlaceKind::Lambda, name, place_start(code_, start, open), *end));
        });
        constants_ended_by_semicolon();
        std::stable_sort(out_.begin(), out_.end(),
                         [](const Found& a, const Found& b) { return a.order < b.order; });
        std::vector<NamedPlace> places;
        places.reserve(out_.size() + lambdas.size());
        for (Found& f : out_) places.push_back(std::move(f.place));
        for (NamedPlace& l : lambdas) places.push_back(std::move(l));
        return places;
    }

    std::vector<Declaration> run_declarations() {
        declaring_[Braces::kTop] = "";
        decl_scopes_[Braces::kTop] = "";
        walk(Braces::kTop, "", "");
        each_named_lambda(code_, [&](size_t, size_t open, const std::string&, const std::string&) {
            lambda_opens_.insert(open);
        });
        std::vector<std::pair<size_t, Declaration>> found;  // each with the offset of its first byte
        for (size_t at = code_.find(';'); at != std::string::npos; at = code_.find(';', at + 1)) {
            const auto ctx = decl_scopes_.find(braces_.innermost(at));
            if (ctx == decl_scopes_.end() || ends_block(at)) continue;
            const size_t start = head_start(code_, braces_, at);
            const size_t first = place_start(code_, start, at);
            for (const std::string& name : declared_names(code_.substr(start, at - start), ctx->second))
                found.push_back({first, declaration(name, first, at)});
        }
        const std::vector<size_t>& starts = view_.line_starts;
        for (size_t i = 0; i < starts.size(); ++i) {
            const std::string name = defined_macro(code_line(i));
            if (name.empty()) continue;
            // A trailing backslash joins the next line to the #define.
            size_t last = i;
            while (last + 1 < starts.size()) {
                const std::string line = code_line(last);
                const size_t end = line.find_last_not_of(" \t\r");
                if (end == std::string::npos || line[end] != '\\') break;
                ++last;
            }
            Declaration d;
            d.name = name;
            d.line = static_cast<int>(i) + 1;
            d.last_line = static_cast<int>(last) + 1;
            found.push_back({starts[i], d});
        }
        std::stable_sort(found.begin(), found.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<Declaration> out;
        out.reserve(found.size());
        for (auto& f : found) out.push_back(std::move(f.second));
        return out;
    }

private:
    struct Found {
        size_t order;  // the offset of the head's "{" or ";"
        NamedPlace place;
    };

    const View& view_;
    const std::string& code_;
    const Braces& braces_;
    std::vector<Found> out_;
    // The blocks whose direct contents are declarations (the file's top
    // level, namespaces, classes and test suites), each with the class scope
    // its members are named in.
    std::unordered_map<size_t, std::string> declaring_;
    std::unordered_set<size_t> constant_starts_;
    // The "{" of each block walk() read, with what its head declares, and
    // of each named lambda.
    std::unordered_map<size_t, HeadKind> walked_;
    std::unordered_set<size_t> lambda_opens_;
    // The same blocks as declaring_, each with the scope its declarations are
    // named in: declaring_'s, except that the fields of an unnamed
    // "typedef struct { ... } T;" are named T::field. Places keep
    // declaring_'s scope, so named_places is unchanged by it.
    std::unordered_map<size_t, std::string> decl_scopes_;

    // Line i (0-based) of the code view.
    std::string code_line(size_t i) const { return view_.line(code_, static_cast<int>(i) + 1); }

    Declaration declaration(const std::string& name, size_t first, size_t last) const {
        Declaration d;
        d.name = name;
        d.line = view_.line_of(first);
        d.last_line = view_.line_of(last);
        return d;
    }

    // The name a typedef gives the unnamed type whose head runs from `start`
    // to `open` and whose block ends at `end`: the first word after the "}",
    // before the ";". Empty when the head is not a typedef's.
    std::string typedef_name(size_t start, size_t open, size_t end) const {
        const std::vector<std::string> head = head_tokens(strip_head(code_.substr(start, open - start)));
        if (head.empty() || head[0] != "typedef") return "";
        const size_t semi = code_.find(';', end + 1);
        if (semi == std::string::npos) return "";
        for (const std::string& t : head_tokens(code_.substr(end + 1, semi - end - 1))) {
            if (t == "{" || t == "}") return "";
            if (is_ident(t)) return t;
        }
        return "";
    }

    // Does the ";" at `at` end the block just before it (a namespace, class,
    // enum, function or named lambda) rather than a declaration?
    bool ends_block(size_t at) const {
        size_t before = at;
        while (before > 0 && is_ascii_space(code_[before - 1])) --before;
        if (before == 0 || code_[--before] != '}') return false;
        const size_t o = braces_.innermost(before);
        const auto w = walked_.find(o);
        return lambda_opens_.count(o) ||
               (w != walked_.end() && w->second != HeadKind::Constant && w->second != HeadKind::Other);
    }

    // The first byte after `p` that is not a blank, or npos.
    size_t next_code(size_t p) const {
        while (p < code_.size() && is_ascii_space(code_[p])) ++p;
        return p < code_.size() ? p : std::string::npos;
    }

    NamedPlace place(PlaceKind kind, const std::string& name, size_t first, size_t last) const {
        NamedPlace p;
        p.kind = kind;
        p.name = name;
        p.line = view_.line_of(first);
        p.last_line = view_.line_of(last);
        return p;
    }

    void walk(size_t parent, const std::string& scope, const std::string& decl_scope) {
        for (size_t open : braces_.children(parent)) {
            const std::optional<size_t> end = braces_.close(open, code_.size());
            // A braced group a later head reads through (head_start) is part
            // of that head, not a block of its own. No head reads through a
            // namespace.
            if (end && !closes_namespace(code_, braces_, *end)) {
                const size_t after = next_code(*end + 1);
                if (after != std::string::npos && (code_[after] == ',' || code_[after] == ')' || code_[after] == '{'))
                    continue;
            }
            const size_t start = head_start(code_, braces_, open);
            const Head h = classify(code_.substr(start, open - start), true, true);
            const size_t first = place_start(code_, start, open);
            walked_[open] = h.kind;
            switch (h.kind) {
            case HeadKind::Namespace:
                declaring_[open] = scope;
                decl_scopes_[open] = decl_scope;
                walk(open, scope, decl_scope);
                break;
            case HeadKind::Type: {
                const std::string inner = h.name.empty() ? scope : member_name(scope, h.name);
                std::string decl_inner = h.name.empty() ? decl_scope : member_name(decl_scope, h.name);
                if (h.name.empty() && end) {
                    const std::string alias = typedef_name(start, open, *end);
                    if (!alias.empty()) decl_inner = member_name(decl_scope, alias);
                }
                declaring_[open] = inner;
                decl_scopes_[open] = decl_inner;
                walk(open, inner, decl_inner);
                break;
            }
            case HeadKind::Function:
                if (h.name == kTestSuiteMacro) {
                    declaring_[open] = scope;
                    decl_scopes_[open] = decl_scope;
                    walk(open, scope, decl_scope);
                } else if (!end) {
                    break;
                } else if (is_test_case_macro(h.name)) {
                    const std::string title = test_case_title(view_, first, open);
                    out_.push_back({open, place(PlaceKind::TestCase, title.empty() ? h.name : title, first, *end)});
                } else {
                    out_.push_back({open, place(PlaceKind::Function, member_name(scope, h.qualified), first, *end)});
                }
                break;
            case HeadKind::Constant:
                if (!end) break;
                constant_starts_.insert(start);
                out_.push_back({open, place(PlaceKind::Constant, member_name(scope, h.name), first, *end)});
                break;
            default:
                break;
            }
        }
    }

    // Constants whose declaration ends at a ";" in a declaring block; one
    // already found by its "{" is not found again. A ";" just after the "}"
    // of a namespace, class, enum, function or named lambda ends that block,
    // not a constant.
    void constants_ended_by_semicolon() {
        for (size_t at = code_.find(';'); at != std::string::npos; at = code_.find(';', at + 1)) {
            const auto ctx = declaring_.find(braces_.innermost(at));
            if (ctx == declaring_.end() || ends_block(at)) continue;
            const size_t start = head_start(code_, braces_, at);
            if (constant_starts_.count(start)) continue;
            const Head h = classify(code_.substr(start, at - start), false, true);
            if (h.kind != HeadKind::Constant) continue;
            constant_starts_.insert(start);
            out_.push_back({at, place(PlaceKind::Constant, member_name(ctx->second, h.name),
                                      place_start(code_, start, at), at)});
        }
    }
};

}  // namespace

std::vector<NamedPlace> named_places(const View& view, const Braces& braces) {
    return PlaceFinder(view, braces).run();
}

std::vector<NamedPlace> named_places(const View& view) { return named_places(view, Braces(view.code)); }

std::vector<Declaration> declarations(const View& view, const Braces& braces) {
    return PlaceFinder(view, braces).run_declarations();
}

std::vector<Declaration> declarations(const View& view) { return declarations(view, Braces(view.code)); }

const Declaration* declaration_named_at(const std::vector<Declaration>& decls, const std::string& name, int line) {
    for (const Declaration& d : decls)
        if (d.name == name) return line >= d.line && line <= d.last_line ? &d : nullptr;
    return nullptr;
}

namespace {

// The one span test behind place_at and place_named_at: the innermost place
// holding `line`, of `kind` when given and called `name` when given.
const NamedPlace* innermost_place(const std::vector<NamedPlace>& places, int line, const PlaceKind* kind,
                                  const std::string* name) {
    const NamedPlace* best = nullptr;
    for (const NamedPlace& p : places) {
        if (line < p.line || line > p.last_line) continue;
        if (kind && p.kind != *kind) continue;
        if (name && p.name != *name) continue;
        if (!best || p.last_line - p.line < best->last_line - best->line) best = &p;
    }
    return best;
}

}  // namespace

const NamedPlace* place_at(const std::vector<NamedPlace>& places, int line) {
    return innermost_place(places, line, nullptr, nullptr);
}

const NamedPlace* place_at(const std::vector<NamedPlace>& places, int line, PlaceKind kind) {
    return innermost_place(places, line, &kind, nullptr);
}

const NamedPlace* place_named_at(const std::vector<NamedPlace>& places, const std::string& name, int line) {
    return innermost_place(places, line, nullptr, &name);
}

}  // namespace precheck
