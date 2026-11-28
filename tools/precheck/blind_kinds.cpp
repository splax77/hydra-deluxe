#include "blind_kinds.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <string>
#include <regex>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

#include "blind_formats.h"
#include "blind_records.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "definitions.h"
#include "git_text.h"
#include "range.h"
#include "text.h"

namespace precheck {

namespace {

constexpr std::string_view kDownloader = "set_downloader";

char closer_of(char open) {
    switch (open) {
        case '(': return ')';
        case '[': return ']';
        case '{': return '}';
        default: return 0;
    }
}

bool is_closer(char c) { return c == ')' || c == ']' || c == '}'; }

// The word that ends just before `end` in `s` (letters, digits, underscores),
// or empty.
std::string word_before(const std::string& s, size_t end) {
    size_t b = end;
    while (b > 0 && word_char(s[b - 1])) --b;
    return s.substr(b, end - b);
}

// Whether the word starting at `i` in `s` is exactly `word`, with no word
// character on either side.
bool word_at(const std::string& s, size_t i, std::string_view word) {
    if (s.compare(i, word.size(), word) != 0) return false;
    if (i > 0 && word_char(s[i - 1])) return false;
    const size_t e = i + word.size();
    return e >= s.size() || !word_char(s[e]);
}

// Whether the word `word` appears anywhere in `s` as a whole word.
bool has_word(const std::string& s, std::string_view word) {
    for (size_t i = s.find(word); i != std::string::npos; i = s.find(word, i + 1)) {
        if (word_at(s, i, word)) return true;
    }
    return false;
}

// `e` with one std::move( ... ) around it read through.
std::string strip_move(const std::string& e) {
    const std::string t = hydra::trim(e);
    const std::string head = "std::move";
    if (!hydra::starts_with(t, head)) return t;
    const size_t open = skip_space(t, head.size());
    if (open >= t.size() || t[open] != '(') return t;
    const auto close = close_bracket(t, open);
    if (!close || skip_space(t, *close + 1) != t.size()) return t;
    return hydra::trim(t.substr(open + 1, *close - open - 1));
}

// A call that makes up the whole of `e`: its name (with any "::" qualifier)
// and the text inside its brackets. Nothing when `e` is not one whole call.
struct WholeCall {
    std::string name;
    std::string args;
};
std::optional<WholeCall> whole_call(const std::string& e) {
    size_t i = 0;
    while (i < e.size() && (word_char(e[i]) || e[i] == ':')) ++i;
    if (i == 0 || !ident_start(e[0])) return std::nullopt;
    const size_t open = skip_space(e, i);
    if (open >= e.size() || e[open] != '(') return std::nullopt;
    const auto close = close_bracket(e, open);
    if (!close || skip_space(e, *close + 1) != e.size()) return std::nullopt;
    return WholeCall{e.substr(0, i), e.substr(open + 1, *close - open - 1)};
}

// `body` with the inside of every lambda nested in it turned into spaces,
// line breaks kept. A lambda here is a "[...]" followed, after an optional
// "(...)", "mutable" and "-> type", by "{".
std::string blank_nested(const std::string& body) {
    std::string out = body;
    size_t i = 0;
    while ((i = body.find('[', i)) != std::string::npos) {
        const auto lam = read_lambda(body, i);
        if (!lam) {
            ++i;
            continue;
        }
        for (size_t k = lam->body_begin; k < lam->body_end; ++k) {
            if (out[k] != '\n') out[k] = ' ';
        }
        i = lam->body_end;
    }
    return out;
}

// The statements of `body` at its top level: each ends at a ";" outside every
// bracket, or at a "}" that closes a block at the top level. Each is trimmed;
// empty ones are left out.
std::vector<std::string> statements(const std::string& body) {
    std::vector<std::string> out;
    int depth = 0;
    std::string cur;
    auto push = [&](std::string s) {
        s = hydra::trim(s);
        if (!s.empty()) out.push_back(std::move(s));
    };
    for (char c : body) {
        if (closer_of(c)) ++depth;
        else if (is_closer(c)) --depth;
        if (c == ';' && depth == 0) {
            push(cur);
            cur.clear();
        } else if (c == '}' && depth == 0) {
            cur += c;
            push(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    push(cur);
    return out;
}

// Masked code `s` with each string and char literal left out whole, its
// quotes too, and a raw string's prefix with it; a digit separator's quote is
// left out and its digits kept. The recheck rule reads a returned value and a
// replacement this way, so a literal adds nothing to either. The inside of a
// masked literal is spaces, so the next quote of its kind closes it.
std::string without_literals(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '\'' && i > 0 && i + 1 < s.size() && std::isalnum(static_cast<unsigned char>(s[i - 1])) &&
            std::isalnum(static_cast<unsigned char>(s[i + 1])))
            continue;  // a digit separator
        if (c != '"' && c != '\'') {
            out += c;
            continue;
        }
        if (c == '"' && !out.empty() && out.back() == 'R') {
            // A raw string's prefix (R, u8R, uR, UR or LR) goes with it.
            size_t p = out.size() - 1;
            for (const char* pre : {"u8", "u", "U", "L"}) {
                const size_t n = std::char_traits<char>::length(pre);
                if (p >= n && out.compare(p - n, n, pre) == 0) {
                    p -= n;
                    break;
                }
            }
            if (p == 0 || !word_char(out[p - 1])) out.erase(p);
        }
        const size_t close = s.find(c, i + 1);
        if (close == std::string::npos) break;
        i = close;
    }
    return out;
}

// The expression of every "return <expr>;" in `body` whose expression, read
// without its literals, is not empty, trimmed, in order. A bare "return;"
// hands nothing back.
std::vector<std::string> returned_values(const std::string& body) {
    std::vector<std::string> out;
    const std::string_view word = "return";
    for (size_t i = body.find(word); i != std::string::npos; i = body.find(word, i + 1)) {
        if (!word_at(body, i, word)) continue;
        int depth = 0;
        size_t k = i + word.size();
        for (; k < body.size(); ++k) {
            const char c = body[k];
            if (closer_of(c)) ++depth;
            else if (is_closer(c)) --depth;
            else if (c == ';' && depth == 0) break;
            if (depth < 0) break;
        }
        const std::string e = hydra::trim(without_literals(body.substr(i + word.size(), k - i - word.size())));
        if (!e.empty()) out.push_back(e);
    }
    return out;
}

// Whether a called name is a wait's: any wait_ call, sleep_for, or wait
// (which counts only as a member, ".wait(").
bool is_wait_name(const std::string& name) {
    return hydra::starts_with(name, "wait_") || name == "sleep_for" || name == "wait";
}

// One call found in a body: its name and whether it is a free call (not a
// member after "." or "->", not qualified by "::", not a declaration after a
// type word).
struct FoundCall {
    std::string name;
    bool free = false;
    bool member = false;
};
std::vector<FoundCall> calls_in(const std::string& s) {
    std::vector<FoundCall> out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!ident_start(s[i]) || (i > 0 && word_char(s[i - 1]))) continue;
        size_t e = i;
        while (e < s.size() && word_char(s[e])) ++e;
        const size_t open = skip_space(s, e);
        if (open < s.size() && s[open] == '(') {
            FoundCall c;
            c.name = s.substr(i, e - i);
            size_t k = i;
            while (k > 0 && hydra::is_ascii_space(s[k - 1])) --k;
            const char before = k > 0 ? s[k - 1] : '\0';
            c.member = before == '.' || (before == '>' && k > 1 && s[k - 2] == '-');
            if (before == '.' || before == ':' || before == '>') {
                c.free = false;
            } else if (k > 0 && word_char(before)) {
                const std::string w = word_before(s, k);
                c.free = w == "return" || w == "throw" || w == "else" || w == "do";
            } else {
                c.free = true;
            }
            out.push_back(std::move(c));
        }
        i = e - 1;
    }
    return out;
}

bool waits(const std::string& body) {
    for (const auto& c : calls_in(body)) {
        if (is_wait_name(c.name) && (c.name != "wait" || c.member)) return true;
    }
    return false;
}

// The names a capture list names, each without any "= init" or "&".
std::set<std::string> capture_names(const std::string& captures) {
    std::set<std::string> out;
    for (const auto& part : split_top(captures, ',', false)) {
        std::string p = part;
        const size_t eq = p.find('=');
        if (eq != std::string::npos) p = p.substr(0, eq);
        size_t b = 0;
        while (b < p.size() && !ident_start(p[b])) ++b;
        size_t e = b;
        while (e < p.size() && word_char(p[e])) ++e;
        if (e > b) out.insert(p.substr(b, e - b));
    }
    return out;
}

// Whether the capture list has a default capture, "&" or "=" alone.
bool has_default_capture(const std::string& captures) {
    for (const auto& part : split_top(captures, ',', false)) {
        if (part == "&" || part == "=") return true;
    }
    return false;
}

// The name a parameter declares: its last word, after any "= default" is
// cut, or empty when it is a type alone (one word, or ends in a bracket, a
// "*" or a "&").
std::string param_name(const std::string& param) {
    std::string p = param;
    const size_t eq = p.find('=');
    if (eq != std::string::npos) p = hydra::trim(p.substr(0, eq));
    if (p.empty() || !word_char(p.back())) return {};
    const std::string last = word_before(p, p.size());
    const std::string rest = hydra::trim(p.substr(0, p.size() - last.size()));
    if (rest.empty() || is_cpp_keyword(last)) return {};
    return last;
}

// `s` trimmed, each run of white space inside it one space.
std::string one_space(const std::string& s) {
    std::string out;
    bool gap = false;
    for (const char c : s) {
        if (hydra::is_ascii_space(c)) {
            gap = !out.empty();
            continue;
        }
        if (gap) out += ' ';
        gap = false;
        out += c;
    }
    return out;
}

}  // namespace

const char* outcome_name(HitOutcome outcome) {
    switch (outcome) {
        case HitOutcome::FakeData: return "fake data";
        case HitOutcome::ForcedWait: return "forced wait";
        case HitOutcome::ForcedFailure: return "forced failure";
        case HitOutcome::MidStep: return "test code run mid-step";
        case HitOutcome::ReplacesNothing: return "replaces nothing";
        case HitOutcome::Unsorted: return "unsorted";
    }
    return "unsorted";
}

std::optional<size_t> close_bracket(const std::string& code, size_t open) {
    if (open >= code.size() || !closer_of(code[open])) return std::nullopt;
    std::vector<char> want{closer_of(code[open])};
    for (size_t i = open + 1; i < code.size(); ++i) {
        const char c = code[i];
        if (const char cl = closer_of(c)) {
            want.push_back(cl);
        } else if (is_closer(c)) {
            if (c != want.back()) return std::nullopt;
            want.pop_back();
            if (want.empty()) return i;
        }
    }
    return std::nullopt;
}

std::vector<std::string> split_top(const std::string& text, char sep, bool angles) {
    std::vector<std::string> out;
    int depth = 0;
    std::string cur;
    for (char c : text) {
        if (closer_of(c) || (angles && c == '<')) ++depth;
        else if (is_closer(c) || (angles && c == '>')) --depth;
        if (c == sep && depth == 0) {
            out.push_back(hydra::trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!hydra::trim(cur).empty() || !out.empty()) out.push_back(hydra::trim(cur));
    return out;
}

bool is_function_type(const std::string& type, const std::map<std::string, std::string>& aliases) {
    std::string t = hydra::trim(type);
    std::set<std::string> seen;
    for (;;) {
        if (hydra::starts_with(t, "const ")) t = hydra::trim(t.substr(6));
        while (!t.empty() && (t.back() == '&' || t.back() == ' ')) t.pop_back();
        if (hydra::starts_with(t, "std::function")) return true;
        if (t.find("(*") != std::string::npos) return true;
        // An alias is looked up by its last name part, so a qualified use
        // such as PreviewController::AudioDeviceFactory finds its using.
        const size_t colon = t.rfind("::");
        const std::string key = colon == std::string::npos ? t : t.substr(colon + 2);
        const auto it = aliases.find(key);
        if (it == aliases.end() || !seen.insert(key).second) return false;
        t = hydra::trim(it->second);
    }
}

std::map<std::string, std::string> using_aliases(const std::string& code) {
    std::map<std::string, std::string> out;
    const std::string_view word = "using";
    for (size_t i = code.find(word); i != std::string::npos; i = code.find(word, i + 1)) {
        if (!word_at(code, i, word)) continue;
        size_t b = skip_space(code, i + word.size());
        size_t e = b;
        while (e < code.size() && word_char(code[e])) ++e;
        if (e == b || !ident_start(code[b])) continue;
        const size_t eq = skip_space(code, e);
        if (eq >= code.size() || code[eq] != '=') continue;
        const size_t semi = code.find(';', eq);
        if (semi == std::string::npos) continue;
        out.emplace(code.substr(b, e - b), hydra::trim(code.substr(eq + 1, semi - eq - 1)));
    }
    return out;
}

std::optional<HookShape> read_hook_declaration(const std::string& code, int line,
                                               const std::string& hook,
                                               const std::map<std::string, std::string>& aliases) {
    if (line < 1 || hook.empty()) return std::nullopt;
    size_t start = 0;
    for (int n = 1; n < line; ++n) {
        start = code.find('\n', start);
        if (start == std::string::npos) return std::nullopt;
        ++start;
    }
    const size_t end = std::min(code.find('\n', start), code.size());
    size_t at = std::string::npos;
    for (size_t i = code.find(hook, start); i != std::string::npos && i < end;
         i = code.find(hook, i + 1)) {
        const size_t open = skip_space(code, i + hook.size());
        if (word_at(code, i, hook) && open < code.size() && code[open] == '(') {
            at = i;
            break;
        }
    }
    if (at == std::string::npos) return std::nullopt;
    const size_t open = skip_space(code, at + hook.size());
    const auto close = close_bracket(code, open);
    if (!close) return std::nullopt;

    // The return type: back from the name to the last ";", "{" or "}".
    size_t head = at;
    while (head > 0 && code[head - 1] != ';' && code[head - 1] != '{' && code[head - 1] != '}') {
        --head;
    }
    std::string ret = code.substr(head, at - head);
    // Drop a qualifier such as "RecordStore::" that sits right before the name.
    for (char& c : ret) {
        if (hydra::is_ascii_space(c)) c = ' ';
    }
    std::string t = hydra::trim(ret);
    while (hydra::ends_with(t, "::")) {
        t = hydra::trim(t.substr(0, t.size() - 2));
        t = hydra::trim(t.substr(0, t.size() - word_before(t, t.size()).size()));
    }
    for (size_t a = t.find("[["); a != std::string::npos; a = t.find("[[")) {
        const size_t z = t.find("]]", a);
        if (z == std::string::npos) break;
        t.erase(a, z + 2 - a);
    }
    std::string kept;
    for (const auto& w : split_top(t, ' ', true)) {
        if (w.empty() || w == "inline" || w == "static" || w == "extern" || w == "public:" ||
            w == "private:" || w == "protected:") {
            continue;
        }
        kept += (kept.empty() ? "" : " ") + w;
    }

    HookShape shape;
    shape.name = hook;
    shape.returns_void = kept == "void";
    const auto params = split_top(code.substr(open + 1, *close - open - 1), ',', true);
    shape.has_param = !params.empty() && !(params.size() == 1 && params[0] == "void");
    if (shape.has_param) {
        std::string type = params[0];
        const size_t eq = type.find('=');
        if (eq != std::string::npos) type = hydra::trim(type.substr(0, eq));
        const std::string name = param_name(type);
        if (!name.empty()) type = hydra::trim(type.substr(0, type.size() - name.size()));
        shape.param_is_function = is_function_type(type, aliases);
        shape.first_type = param_type_text(one_space(params[0]));
    }
    return shape;
}

std::optional<TypeSort> sort_by_type(const HookShape& hook, const std::string& argument) {
    if (!hook.has_param && !hook.returns_void) return TypeSort{HitOutcome::ReplacesNothing, "a getter"};
    if (hydra::starts_with(hook.name, "fail_")) return TypeSort{HitOutcome::ForcedFailure, "a fail_ switch"};
    if (hydra::trim(argument) == "{}") return TypeSort{HitOutcome::ReplacesNothing, "the hook is cleared with {}"};
    if (hook.has_param && !hook.param_is_function) return TypeSort{HitOutcome::FakeData, "a plain value"};
    return std::nullopt;
}

std::optional<std::pair<size_t, size_t>> replacement_text(const std::string& code, size_t word_end) {
    const size_t next = skip_space(code, word_end);
    if (next >= code.size()) return std::nullopt;
    if (code[next] == '(') {
        const auto close = close_bracket(code, next);
        if (!close) return std::nullopt;
        return std::make_pair(next + 1, *close);
    }
    if (code[next] != ',') return std::nullopt;
    int depth = 0;
    for (size_t i = next + 1; i < code.size(); ++i) {
        const char c = code[i];
        if (closer_of(c)) {
            ++depth;
        } else if (is_closer(c)) {
            if (depth == 0) {
                if (c != ')') return std::nullopt;
                return std::make_pair(next + 1, i);
            }
            --depth;
        }
    }
    return std::nullopt;
}

std::optional<Lambda> read_lambda(const std::string& code, size_t begin) {
    const size_t open = skip_space(code, begin);
    if (open >= code.size() || code[open] != '[') return std::nullopt;
    // An array index ("a[i]") is not a lambda: a lambda's "[" never follows
    // a word, a ")" or a "]".
    size_t k = open;
    while (k > 0 && hydra::is_ascii_space(code[k - 1])) --k;
    if (k > 0 && (word_char(code[k - 1]) || code[k - 1] == ')' || code[k - 1] == ']')) {
        const std::string w = word_before(code, k);
        if (w != "return") return std::nullopt;
    }
    const auto cap_close = close_bracket(code, open);
    if (!cap_close) return std::nullopt;
    Lambda lam;
    lam.captures = hydra::trim(code.substr(open + 1, *cap_close - open - 1));
    size_t j = skip_space(code, *cap_close + 1);
    if (j < code.size() && code[j] == '(') {
        const auto pc = close_bracket(code, j);
        if (!pc) return std::nullopt;
        for (const auto& p : split_top(code.substr(j + 1, *pc - j - 1), ',', true)) {
            lam.params.push_back(param_name(p));
        }
        j = skip_space(code, *pc + 1);
    }
    for (const char* word : {"mutable", "noexcept"}) {
        if (word_at(code, j, word)) j = skip_space(code, j + std::string_view(word).size());
    }
    if (code.compare(j, 2, "->") == 0) {
        // The return type runs to the body's "{", outside any bracket.
        int depth = 0;
        for (j += 2; j < code.size(); ++j) {
            const char c = code[j];
            if (c == '{' && depth == 0) break;
            if (c == '(' || c == '<' || c == '[') ++depth;
            else if (c == ')' || c == '>' || c == ']') --depth;
            else if (c == ';' || c == '}') return std::nullopt;
        }
    }
    if (j >= code.size() || code[j] != '{') return std::nullopt;
    const auto body_close = close_bracket(code, j);
    if (!body_close) return std::nullopt;
    lam.body_begin = j + 1;
    lam.body_end = *body_close;
    return lam;
}

BodySort sort_body(const std::string& code, const Lambda& lambda, const std::string& hook,
                   const std::set<std::string>& defined) {
    const std::string body =
        blank_nested(code.substr(lambda.body_begin, lambda.body_end - lambda.body_begin));
    const auto stmts = statements(body);
    const bool only_throw = stmts.size() == 1 && word_at(stmts[0], 0, "throw");
    const std::set<std::string> params(lambda.params.begin(), lambda.params.end());
    const std::set<std::string> caps = capture_names(lambda.captures);
    const bool default_cap = has_default_capture(lambda.captures);

    std::vector<std::string> real, captured, other;
    std::set<std::string> real_names;
    for (const auto& e : returned_values(body)) {
        const std::string e2 = strip_move(e);
        const auto call = whole_call(e2);
        if (call && hydra::starts_with(call->name, "hydra::")) {
            const auto args = split_top(call->args, ',', true);
            bool all_params = !args.empty();
            for (const auto& a : args) all_params = all_params && params.count(strip_move(a)) != 0;
            if (all_params) {
                real.push_back(e);
                const size_t colon = call->name.rfind("::");
                real_names.insert(call->name.substr(colon + 2));
                continue;
            }
        }
        if (call && call->name.find("::") == std::string::npos &&
            (caps.count(call->name) != 0 || (default_cap && defined.count(call->name) == 0))) {
            captured.push_back(e);
            continue;
        }
        other.push_back(e);
    }

    const bool does_wait = waits(body);
    const bool throws = has_word(body, "throw");
    const bool line2 = !other.empty() || (hook == kDownloader && !only_throw);
    std::set<std::string> other_calls;
    for (const auto& c : calls_in(body)) {
        if (!c.free || is_wait_name(c.name) || is_cpp_keyword(c.name) || real_names.count(c.name)) {
            continue;
        }
        if (c.name == "sizeof" || c.name == "decltype" || c.name == "alignof" ||
            hydra::ends_with(c.name, "_cast")) {
            continue;
        }
        other_calls.insert(c.name);
    }

    BodySort r;
    std::vector<std::string> marks;
    if (only_throw) {
        r.outcome = HitOutcome::ForcedFailure;
        r.note = "the body is one throw";
    } else if (!captured.empty()) {
        r.outcome = HitOutcome::Unsorted;
        r.note = "it returns the answer of a name the lambda captured: return " + captured[0];
    } else if (line2) {
        r.outcome = HitOutcome::FakeData;
        r.note = other.empty()
                     ? "a downloader whose body does more than throw"
                     : "it returns a value that is not the real function's answer: return " + other[0];
        if (does_wait) marks.push_back("waits, then hands back a test value");
        if (throws) marks.push_back("can also throw");
    } else if (does_wait) {
        r.outcome = HitOutcome::ForcedWait;
        r.note = real.empty() ? "it waits" : "it waits, then returns the real function's answer";
        if (throws) marks.push_back("waits, then throws");
        if (!other_calls.empty()) {
            std::string list;
            for (const auto& n : other_calls) list += (list.empty() ? "" : ", ") + n;
            marks.push_back("waits and also calls " + list);
        }
    } else if (stmts.size() == 1 && !real.empty()) {
        r.outcome = HitOutcome::ReplacesNothing;
        r.note = "it only returns the real function's answer";
    } else if (!real.empty()) {
        r.outcome = HitOutcome::Unsorted;
        r.note = "it returns the real function's answer and does more, with no wait";
    } else if (throws) {
        r.outcome = HitOutcome::Unsorted;
        r.note = "it throws and does more, with no wait";
    } else {
        r.outcome = HitOutcome::MidStep;
        r.note = "a void body that neither waits nor throws";
    }
    for (const auto& m : marks) r.mark += (r.mark.empty() ? "" : "; ") + m;
    return r;
}

std::optional<Lambda> helper_lambda(const std::string& code, const std::string& name) {
    if (name.empty()) return std::nullopt;
    for (size_t i = code.find(name); i != std::string::npos; i = code.find(name, i + 1)) {
        if (!word_at(code, i, name)) continue;
        const size_t open = skip_space(code, i + name.size());
        if (open >= code.size() || code[open] != '(') continue;
        const auto close = close_bracket(code, open);
        if (!close) continue;
        size_t j = skip_space(code, *close + 1);
        for (const char* word : {"const", "noexcept", "override"}) {
            if (word_at(code, j, word)) j = skip_space(code, j + std::string_view(word).size());
        }
        if (j >= code.size() || code[j] != '{') continue;
        const auto body_close = close_bracket(code, j);
        if (!body_close) continue;
        const std::string_view ret = "return";
        for (size_t r = code.find(ret, j); r != std::string::npos && r < *body_close;
             r = code.find(ret, r + 1)) {
            if (!word_at(code, r, ret)) continue;
            const size_t b = skip_space(code, r + ret.size());
            if (b < code.size() && code[b] == '[') {
                if (auto lam = read_lambda(code, b)) return lam;
            }
        }
        return std::nullopt;
    }
    return std::nullopt;
}

namespace {

using Span = std::pair<size_t, size_t>;

// The offset of the "(", "[" or "{" left open at `pos` in `code`, or nothing.
std::optional<size_t> open_before(const std::string& code, size_t pos) {
    int depth = 0;
    for (size_t j = pos; j > 0; --j) {
        const char c = code[j - 1];
        if (is_closer(c)) {
            ++depth;
        } else if (closer_of(c)) {
            if (depth == 0) return j - 1;
            --depth;
        }
    }
    return std::nullopt;
}

// The first "," in [from, to) of `code` outside every bracket opened in that
// span, or `to` when there is none.
size_t top_comma(const std::string& code, size_t from, size_t to) {
    int depth = 0;
    for (size_t j = from; j < to; ++j) {
        const char c = code[j];
        if (closer_of(c)) ++depth;
        else if (is_closer(c)) --depth;
        else if (c == ',' && depth == 0) return j;
    }
    return to;
}

// The spans of the arguments inside the brackets at `open` and `close`; none
// for an empty call.
std::vector<Span> argument_spans(const std::string& code, size_t open, size_t close) {
    std::vector<Span> out;
    for (size_t from = open + 1;;) {
        const size_t comma = top_comma(code, from, close);
        out.emplace_back(from, comma);
        if (comma >= close) break;
        from = comma + 1;
    }
    if (out.size() == 1 && hydra::trim(code.substr(open + 1, close - open - 1)).empty()) out.clear();
    return out;
}

HitRow unsorted(HitRow row, std::string note) {
    row.outcome = outcome_name(HitOutcome::Unsorted);
    row.note = std::move(note);
    return row;
}

// For a hook word at `pos` that no "(" follows: the span of the next argument
// of the ScopedHook-installing call the word is the first argument of (an
// empty span at its ")" when it has none), or nothing.
std::optional<Span> wrapped_replacement(KindsCopy& copy, const KindsFile& f, size_t pos) {
    const std::string& code = f.view.code;
    const auto open = open_before(code, pos);
    if (!open || (code[*open] != '(' && code[*open] != '{')) return std::nullopt;
    const auto close = close_bracket(code, *open);
    if (!close) return std::nullopt;
    const size_t first_end = top_comma(code, *open + 1, *close);
    if (pos >= first_end) return std::nullopt;
    size_t k = *open;
    while (k > 0 && hydra::is_ascii_space(code[k - 1])) --k;
    const std::string ident = word_before(code, k);
    if (ident.empty() || !ident_start(ident[0])) return std::nullopt;
    size_t a = k - ident.size();
    while (a > 0 && hydra::is_ascii_space(code[a - 1])) --a;
    bool ok = ident == "ScopedHook" || ident == "emplace" || word_before(code, a) == "ScopedHook";
    if (!ok) {
        // A member's initialiser: the member is declared as a ScopedHook.
        const std::regex decl(R"((?:std::optional\s*<\s*ScopedHook\s*>|ScopedHook)\s+)" + ident + R"(\s*;)");
        std::vector<const KindsFile*> files{&f};
        for (const std::string& p : copy.paired(f.path)) files.push_back(copy.file(p));
        for (const KindsFile* g : files) ok = ok || (g && std::regex_search(g->view.code, decl));
    }
    if (!ok) return std::nullopt;
    if (first_end >= *close) return Span{*close, *close};
    return Span{first_end + 1, top_comma(code, first_end + 1, *close)};
}

// `row` sorted by the body of `lam`, read in `g`.
HitRow sorted_by_body(const KindsFile& g, const Lambda& lam, const std::string& hook, HitRow row) {
    row.body = g.path + ":" + std::to_string(g.view.line_of(lam.body_begin - 1)) + "-" +
               std::to_string(g.view.line_of(lam.body_end));
    const BodySort s = sort_body(g.view.code, lam, hook, g.defined);
    row.outcome = outcome_name(s.outcome);
    row.mark = s.mark;
    row.note = s.note;
    return row;
}

bool is_identifier(const std::string& s) {
    if (s.empty() || !ident_start(s[0])) return false;
    return std::all_of(s.begin(), s.end(), word_char);
}

std::vector<HitRow> sort_replacement(KindsCopy& copy, const KindsFile& f, Span span, const std::string& hook,
                                     const HitRow& row, std::set<std::string>& followed);

// The replacement `name` is a parameter of the function around `line` of
// `f`: one row per call of that function in the copy's tests/.
std::vector<HitRow> per_caller(KindsCopy& copy, const KindsFile& f, int line, const std::string& name,
                               const std::string& hook, const HitRow& row, std::set<std::string>& followed) {
    const Definition* around = nullptr;
    for (const Definition& d : f.defs) {
        if (!d.lambda && d.line <= line && line <= d.last_line) {
            around = &d;
            break;
        }
    }
    if (!around) return {unsorted(row, name + " is not a parameter of a function around it")};
    const std::string& code = f.view.code;
    const std::string& fn = around->name;
    std::optional<size_t> index;
    for (size_t at = code.find(fn, f.view.line_starts[around->line - 1]); at != std::string::npos && !index;
         at = code.find(fn, at + 1)) {
        const size_t open = skip_space(code, at + fn.size());
        if (!word_at(code, at, fn) || open >= code.size() || code[open] != '(') continue;
        const auto close = close_bracket(code, open);
        if (!close) break;
        const auto params = split_top(code.substr(open + 1, *close - open - 1), ',', true);
        for (size_t i = 0; i < params.size(); ++i) {
            if (param_name(params[i]) == name) {
                index = i;
                break;
            }
        }
        break;
    }
    if (!index) return {unsorted(row, name + " is a variable, not a parameter of " + fn)};

    std::vector<HitRow> rows;
    for (const std::string& p : copy.cpp_files_under("tests")) {
        const KindsFile* g = copy.file(p);
        if (!g) continue;
        const std::string& gc = g->view.code;
        for (size_t i = gc.find(fn); i != std::string::npos; i = gc.find(fn, i + 1)) {
            const size_t open = skip_space(gc, i + fn.size());
            if (!word_at(gc, i, fn) || open >= gc.size() || gc[open] != '(') continue;
            const int ln = g->view.line_of(i);
            if (p == f.path && ln == around->line) continue;  // the definition itself
            const auto close = close_bracket(gc, open);
            if (!close) continue;
            const std::vector<Span> args = argument_spans(gc, open, *close);
            if (*index >= args.size()) continue;
            const std::string via = p + ":" + std::to_string(ln);
            if (!followed.insert(via).second) continue;
            HitRow r;
            r.hit = row.hit;
            r.via = via;
            r.hook = row.hook;
            r.declared = row.declared;
            for (HitRow& x : sort_replacement(copy, *g, args[*index], hook, r, followed)) rows.push_back(std::move(x));
        }
    }
    if (rows.empty()) return {unsorted(row, name + " is a parameter of " + fn + ", which no test calls")};
    return rows;
}

// Step 3 for the replacement at `span` of `f`'s masked code.
std::vector<HitRow> sort_replacement(KindsCopy& copy, const KindsFile& f, Span span, const std::string& hook,
                                     const HitRow& row, std::set<std::string>& followed) {
    const std::string& code = f.view.code;
    const std::string e = hydra::trim(code.substr(span.first, span.second - span.first));
    const std::string inner = strip_move(e);
    size_t start = skip_space(code, span.first);
    if (inner != e && !inner.empty()) start = code.find(inner, start);
    if (hydra::starts_with(inner, "[")) {
        if (const auto lam = read_lambda(code, start)) return {sorted_by_body(f, *lam, hook, row)};
        return {unsorted(row, "the lambda's body cannot be matched")};
    }
    if (const auto call = whole_call(inner)) {
        const size_t colon = call->name.rfind("::");
        const std::string name = colon == std::string::npos ? call->name : call->name.substr(colon + 2);
        std::vector<std::string> places{f.path};
        for (const std::string& p : copy.paired(f.path)) places.push_back(p);
        for (const std::string& p : copy.test_headers()) {
            if (std::find(places.begin(), places.end(), p) == places.end()) places.push_back(p);
        }
        bool defined = false;
        for (const std::string& p : places) {
            const KindsFile* g = copy.file(p);
            if (!g) continue;
            defined = defined || g->defined.count(name) != 0;
            if (const auto lam = helper_lambda(g->view.code, name)) return {sorted_by_body(*g, *lam, hook, row)};
        }
        return {unsorted(row, defined ? "the helper " + name + " returns no lambda"
                                      : "the helper " + name + " has no definition that returns a lambda in reach")};
    }
    if (is_identifier(inner)) return per_caller(copy, f, f.view.line_of(start), inner, hook, row, followed);
    return {unsorted(row, "the replacement is neither a lambda, a helper call nor a parameter: " + one_space(without_literals(inner)))};
}

// The folder `real` (the copy path `rel`) walked as cpp_files_under says.
void walk_cpp(const std::string& real, const std::string& rel, std::vector<std::string>& out) {
    std::vector<hydra::DirEntry> entries = hydra::list_dir(real);
    std::sort(entries.begin(), entries.end(),
              [](const hydra::DirEntry& a, const hydra::DirEntry& b) { return a.name < b.name; });
    for (const auto& e : entries) {
        if (!e.is_dir && is_cpp(rel + "/" + e.name)) out.push_back(rel + "/" + e.name);
    }
    for (const auto& e : entries) {
        if (e.is_dir) walk_cpp(hydra::join_folder(real, e.name), rel + "/" + e.name, out);
    }
}

bool is_cpp_header(const std::string& path) { return is_cpp(path) && !is_cpp_implementation(path); }

// The line number `text` names, or nothing when it is not one.
std::optional<int> line_number_of(const std::string& text) {
    int n = 0;
    const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), n);
    if (text.empty() || err != std::errc() || end != text.data() + text.size() || n < 1) return std::nullopt;
    return n;
}

}  // namespace

KindsCopy::KindsCopy(std::string root) : root_(std::move(root)) {}

const KindsFile* KindsCopy::file(const std::string& path) {
    auto it = files_.find(path);
    if (it == files_.end()) {
        std::optional<KindsFile> got;
        const auto real = copy_file(root_, "code/" + path);
        if (real && hydra::file_exists_utf8(*real) && !hydra::is_directory_utf8(*real)) {
            KindsFile f;
            f.path = path;
            f.view = make_view(tip_text_form(hydra::read_file_text(*real)), view_lang(path));
            if (is_cpp(path)) {
                f.defs = definitions(f.view, path, true);
                f.units = top_units(f.view, path, 0, test_cases(f.view.raw, path));
            }
            for (const Definition& d : f.defs) f.defined.insert(d.name);
            got = std::move(f);
        }
        it = files_.emplace(path, std::move(got)).first;
    }
    return it->second ? &*it->second : nullptr;
}

std::vector<std::string> KindsCopy::cpp_files_under(const std::string& folder) {
    const auto real = copy_file(root_, "code/" + folder);
    if (!real || !hydra::is_directory_utf8(*real))
        throw std::invalid_argument("the copy has no code/" + folder + " folder: " + root_);
    std::vector<std::string> out;
    walk_cpp(*real, folder, out);
    return out;
}

const std::map<std::string, std::string>& KindsCopy::aliases() {
    if (!aliases_) {
        std::map<std::string, std::string> all;
        for (const std::string& p : cpp_files_under("src")) {
            if (!is_cpp_header(p)) continue;
            if (const KindsFile* f = file(p)) {
                for (const auto& [name, type] : using_aliases(f->view.code)) all.emplace(name, one_space(type));
            }
        }
        aliases_ = std::move(all);
    }
    return *aliases_;
}

const std::vector<std::string>& KindsCopy::test_headers() {
    if (!test_headers_) {
        std::vector<std::string> out;
        for (const std::string& p : cpp_files_under("tests"))
            if (is_cpp_header(p)) out.push_back(p);
        test_headers_ = std::move(out);
    }
    return *test_headers_;
}

std::vector<std::string> KindsCopy::paired(const std::string& path) {
    if (!is_cpp(path)) return {};
    const size_t dot = path.rfind('.');
    const std::string other = path.substr(0, dot) + (is_cpp_header(path) ? ".cpp" : ".h");
    if (!file(other)) return {};
    return {other};
}

std::vector<HitRow> sort_hit(KindsCopy& copy, const KindsFile& file, size_t word_begin, const std::string& hook,
                             const std::optional<HookShape>& shape, HitRow row) {
    row.hook = hook;
    const std::string& code = file.view.code;
    const size_t after = skip_space(code, word_begin + hook.size());
    std::optional<Span> repl;
    if (after < code.size() && code[after] == '(') {
        if (const auto close = close_bracket(code, after)) repl = Span{after + 1, top_comma(code, after + 1, *close)};
    } else {
        repl = wrapped_replacement(copy, file, word_begin);
        if (!repl) return {unsorted(row, "the hook word is passed as an argument, not called")};
    }
    if (!shape) return {unsorted(row, "coverage.tsv gives no declaration that can be read")};
    row.declared = shape->first_type.empty() ? std::string("(no parameter)") : shape->first_type;
    const std::string resolved =
        shape->first_type.empty() ? std::string() : declared_type_text(shape->first_type, copy.aliases()).second;
    const std::string arg = repl ? hydra::trim(code.substr(repl->first, repl->second - repl->first)) : std::string();
    if (const auto settled = sort_by_type(*shape, arg)) {
        // A getter, a fail_ switch and a cleared hook show the type as declared.
        if (settled->outcome == HitOutcome::FakeData && !resolved.empty()) row.declared = resolved;
        row.outcome = outcome_name(settled->outcome);
        row.note = settled->note;
        return {row};
    }
    if (!resolved.empty()) row.declared = resolved;
    if (!repl) return {unsorted(row, "no replacement follows the hook")};
    std::set<std::string> followed;
    return sort_replacement(copy, file, *repl, hook, row, followed);
}

namespace {

// How many lines a hit line may be followed through (a ScopedHook statement
// to its hook's line, a member to its initialiser, a wrapper to the hits in
// its definition) before the sorter stops. It protects against a chain that
// leads back to itself, such as a wrapper whose definition holds a hit on the
// wrapper's own line, which would follow forever. A real chain is a wrapper
// to a statement in its definition to that statement's hook, three hops at
// most, so the limit only has to sit above that.
constexpr int kMaxFollow = 6;

// What every followed line is read against: the copy, coverage.tsv's
// declarations and seams.tsv's hit lines.
struct Follow {
    KindsCopy& copy;
    const std::map<std::string, std::string>& declared_at;
    const HitLines& hit_lines;
};

std::vector<HitRow> sort_line(const Follow& fo, const std::string& path, int line, int depth, const std::string& via);

// The flags that let a search from offset `a` see the character before it,
// so a \b there reads the word it would cut.
std::regex_constants::match_flag_type from_at(size_t a) {
    return a > 0 ? std::regex_constants::match_prev_avail : std::regex_constants::match_default;
}

// The offsets of `u`, a unit of `f`: the start of its first line to the end
// of its last.
Span unit_span(const KindsFile& f, const Unit& u) {
    const size_t a = f.view.line_starts[static_cast<size_t>(u.start - 1)];
    const size_t b = f.view.line_starts[static_cast<size_t>(u.end - 1)] + f.view.line(f.view.code, u.end).size();
    return {a, b};
}

// The unit of `f` that holds line `line`, or null.
const Unit* unit_at(const KindsFile& f, int line) {
    for (const Unit& u : f.units)
        if (u.start <= line && line <= u.end) return &u;
    return nullptr;
}

// Whether `head`, a definition's text before its "{" and first ";", names
// `name`: as a call (a "(" after it, and no word character, ".", ">" or ":"
// just before it), or after a leading "struct" or "class". A head such as
// "std::function<void()> name(" is named here, though top_units names it by
// its first call.
bool head_names(const std::string& head, const std::string& name) {
    static const std::regex type_head(R"(^\s*(?:struct|class)\s+(\w+))");
    std::smatch m;
    if (std::regex_search(head, m, type_head) && m[1].str() == name) return true;
    for (size_t i = head.find(name); i != std::string::npos; i = head.find(name, i + 1)) {
        const char before = i > 0 ? head[i - 1] : ' ';
        if (word_char(before) || before == '.' || before == '>' || before == ':') continue;
        const size_t k = skip_space(head, i + name.size());
        if (k < head.size() && head[k] == '(') return true;
    }
    return false;
}

// The definitions with a body named `name` (head_names), in `near`, its
// paired file, then the copy's tests/ headers, each file once.
std::vector<std::pair<const KindsFile*, const Unit*>> find_units(KindsCopy& copy, const std::string& name,
                                                                const std::string& near) {
    std::vector<std::string> places{near};
    for (const std::string& p : copy.paired(near)) places.push_back(p);
    for (const std::string& p : copy.test_headers())
        if (std::find(places.begin(), places.end(), p) == places.end()) places.push_back(p);
    std::vector<std::pair<const KindsFile*, const Unit*>> out;
    for (const std::string& p : places) {
        const KindsFile* g = copy.file(p);
        if (!g) continue;
        for (const Unit& u : g->units) {
            const size_t brace = u.code.find('{');
            if (brace == std::string::npos) continue;
            const std::string head = u.code.substr(0, brace);
            if (u.name == name || head_names(head.substr(0, head.find(';')), name)) out.emplace_back(g, &u);
        }
    }
    return out;
}

// The code of the statement that starts at the start of line `line` of `f`:
// up to its ";" outside every bracket, or to the bracket that closes one
// opened before the line, or to the file's end.
std::string statement_from(const KindsFile& f, int line) {
    const std::string& code = f.view.code;
    const size_t s = f.view.line_starts[static_cast<size_t>(line - 1)];
    int depth = 0;
    for (size_t j = s; j < code.size(); ++j) {
        const char c = code[j];
        if (closer_of(c)) {
            ++depth;
        } else if (is_closer(c)) {
            if (--depth < 0) return code.substr(s, j - s);
        } else if (c == ';' && depth == 0) {
            return code.substr(s, j - s);
        }
    }
    return code.substr(s);
}

// The rows `rows` of a line that `hit` was followed to, as rows of `hit`: the
// via cell is `via`, or else the line followed to.
std::vector<HitRow> as_rows_of(const std::string& hit, const std::string& via, std::vector<HitRow> rows) {
    for (HitRow& r : rows) {
        r.via = via.empty() ? r.hit : via;
        r.hit = hit;
    }
    return rows;
}

// The hook word `first` names, an argument with any namespace qualifier, or
// empty when what is left is not one whole hook word.
std::string hook_word_of(const std::string& first) {
    const size_t colon = first.rfind("::");
    std::string word = colon == std::string::npos ? first : first.substr(colon + 2);
    return is_identifier(word) && is_hook_word(word) ? word : std::string();
}

// The ScopedHook member `name`, declared on `line` of `f`, takes the rows of
// its initialiser's hook: an initialiser or .emplace of that name in the unit
// around the line, or in a unit of the paired file with the same name that
// names it with "::" (a constructor defined in the class's .cpp).
std::vector<HitRow> member(const Follow& fo, const KindsFile& f, int line, const std::string& name, int depth,
                           HitRow row) {
    const std::regex init(R"(\b)" + name + R"(\s*(?:\.emplace\s*\(|[({]))");
    std::vector<std::pair<const KindsFile*, Span>> places;
    if (const Unit* u = unit_at(f, line)) {
        places.emplace_back(&f, unit_span(f, *u));
        const std::regex qualified(R"(\b)" + u->name + R"(\s*::)");
        for (const std::string& p : fo.copy.paired(f.path)) {
            const KindsFile* g = fo.copy.file(p);
            if (!g) continue;
            for (const Unit& gu : g->units)
                if (gu.name == u->name && std::regex_search(gu.code, qualified)) places.emplace_back(g, unit_span(*g, gu));
        }
    }
    for (const auto& [g, span] : places) {
        const std::string& code = g->view.code;
        for (std::sregex_iterator it(code.begin() + span.first, code.begin() + span.second, init, from_at(span.first)),
             end;
             it != end; ++it) {
            const size_t at = span.first + static_cast<size_t>(it->position(0));
            const int ln = g->view.line_of(at);
            if (g == &f && ln == line) continue;
            const size_t open = at + static_cast<size_t>(it->length(0)) - 1;
            const auto close = close_bracket(code, open);
            if (!close) continue;
            const std::vector<Span> args = argument_spans(code, open, *close);
            if (args.empty()) continue;
            const std::string first = hydra::trim(code.substr(args[0].first, args[0].second - args[0].first));
            const std::string word = hook_word_of(first);
            if (word.empty() || !fo.declared_at.count(word)) {
                if (row.via.empty()) row.via = g->path + ":" + std::to_string(ln);
                return {unsorted(row, "the member's initialiser gives it " + first + ", not a hook word")};
            }
            const int target = g->view.line_of(code.find(word, args[0].first));
            return as_rows_of(row.hit, row.via, sort_line(fo, g->path, target, depth + 1, ""));
        }
    }
    return {unsorted(row, "no initialiser of the member " + name + " in its class")};
}

// A line that gets its ScopedHook from the helper `name` takes the rows of
// the hook word the helper's `return ScopedHook(<hook>, ...)` names.
std::vector<HitRow> from_hook_helper(const Follow& fo, const KindsFile& f, const std::string& name, int depth,
                                     HitRow row) {
    static const std::regex returned(R"(\breturn\s+ScopedHook\s*[({])");
    for (const auto& [g, u] : find_units(fo.copy, name, f.path)) {
        const Span span = unit_span(*g, *u);
        const std::string& code = g->view.code;
        std::smatch m;
        if (!std::regex_search(code.begin() + span.first, code.begin() + span.second, m, returned, from_at(span.first)))
            continue;
        const size_t open = span.first + static_cast<size_t>(m.position(0) + m.length(0)) - 1;
        const auto close = close_bracket(code, open);
        if (!close) continue;
        const std::vector<Span> args = argument_spans(code, open, *close);
        if (args.empty()) continue;
        const std::string word = hook_word_of(hydra::trim(code.substr(args[0].first, args[0].second - args[0].first)));
        if (word.empty()) continue;
        const int target = g->view.line_of(code.find(word, args[0].first));
        return as_rows_of(row.hit, row.via, sort_line(fo, g->path, target, depth + 1, ""));
    }
    return {unsorted(row, "the helper " + name + " returns no ScopedHook of a hook word")};
}

// Step 5: a line that declares a variable of the type `name` takes the rows
// of every hit line inside the type's first definition that holds one (with
// the paired file's units that name it with "::"), each line's row once per
// place it was read through, outcome and body.
std::vector<HitRow> wrapper(const Follow& fo, const KindsFile& f, int line, const std::string& name, int depth,
                            HitRow row) {
    struct Range {
        const KindsFile* file;
        int first;
        int last;
    };
    const std::regex qualified(R"(\b)" + name + R"(\s*::)");
    std::vector<HitRow> rows;
    std::set<std::tuple<std::string, std::string, std::string>> seen;
    for (const auto& [g, u] : find_units(fo.copy, name, f.path)) {
        std::vector<Range> ranges{{g, u->start, u->end}};
        for (const std::string& p : fo.copy.paired(g->path)) {
            const KindsFile* h = fo.copy.file(p);
            if (!h) continue;
            for (const Unit& hu : h->units)
                if (std::regex_search(hu.code.substr(0, hu.code.find('{')), qualified))
                    ranges.push_back({h, hu.start, hu.end});
        }
        for (const Range& r : ranges) {
            for (const auto& [hp, hn] : fo.hit_lines) {
                if (hp != r.file->path || hn < r.first || hn > r.last || (hp == f.path && hn == line)) continue;
                for (HitRow& x : sort_line(fo, hp, hn, depth + 1, "")) {
                    if (!seen.emplace(x.via.empty() ? x.hit : x.via, x.outcome, x.body).second) continue;
                    if (!row.via.empty()) x.via = row.via;
                    else if (x.via.empty()) x.via = x.hit;
                    x.hit = row.hit;
                    rows.push_back(std::move(x));
                }
            }
        }
        if (!rows.empty()) break;
    }
    if (rows.empty()) return {unsorted(row, name + " is no wrapper with a hit inside its definition")};
    return rows;
}

// Step 4: a hit line with no hook word, `line` of `f`, takes the kind of the
// hook it belongs to (the recheck plan's "Step 4"). A selected-> assignment
// hands the code a value with no hook at all, so it is fake data.
std::vector<HitRow> sort_no_hook(const Follow& fo, const KindsFile& f, int line, int depth, HitRow row) {
    static const std::regex selected(R"(selected->\w+\s*=[^=])");
    static const std::regex member_decl(
        R"(^\s*(?:const\s+)?(?:std::optional\s*<\s*ScopedHook\s*>|ScopedHook)\s+(\w+)\s*;)");
    static const std::regex hook_fn_head(R"(^\s*(?:static\s+|inline\s+)*ScopedHook\s+(\w+)\s*\()");
    static const std::regex hook_from_helper(R"(ScopedHook\s+\w+\s*=\s*([\w:]+)\s*\()");
    static const std::regex wrapper_line(R"(^\s*(?:const\s+)?([A-Z]\w*)\s+\w+\s*(?:[;({]|$))");
    const std::string text = f.view.line(f.view.code, line);
    std::smatch m;
    if (std::regex_search(text, selected)) {
        row.hook = "selected->";
        row.outcome = outcome_name(HitOutcome::FakeData);
        row.note = "a selected-> assignment";
        return {row};
    }
    if (std::regex_search(text, m, member_decl)) return member(fo, f, line, m[1].str(), depth, std::move(row));
    if (std::regex_search(text, m, hook_fn_head) && text.substr(0, text.find('(')).find('=') == std::string::npos)
        return from_hook_helper(fo, f, m[1].str(), depth, std::move(row));
    const std::string st = statement_from(f, line);
    if (std::regex_search(st, m, hook_from_helper)) {
        const std::string helper = m[1].str();
        const size_t colon = helper.rfind("::");
        return from_hook_helper(fo, f, colon == std::string::npos ? helper : helper.substr(colon + 2), depth,
                                std::move(row));
    }
    if (has_word(text, "ScopedHook")) {
        // The statement's hook word sits on a later line.
        if (const auto word = hook_word_in(st)) {
            const int target = f.view.line_of(f.view.line_starts[static_cast<size_t>(line - 1)] + word->first);
            return as_rows_of(row.hit, row.via, sort_line(fo, f.path, target, depth + 1, ""));
        }
        return {unsorted(row, "a ScopedHook statement with no hook word")};
    }
    if (std::regex_search(text, m, wrapper_line)) return wrapper(fo, f, line, m[1].str(), depth, std::move(row));
    return {unsorted(row, "no hook word and no shape the rule names")};
}

std::vector<HitRow> sort_line(const Follow& fo, const std::string& path, int line, int depth, const std::string& via) {
    KindsCopy& copy = fo.copy;
    const std::map<std::string, std::string>& declared_at = fo.declared_at;
    HitRow row;
    row.hit = path + ":" + std::to_string(line);
    row.via = via;
    const KindsFile* f = copy.file(path);
    if (!f) return {unsorted(row, "file not in the copy")};
    if (depth > kMaxFollow) return {unsorted(row, "followed too far")};
    if (line < 1 || line > f->view.line_count()) return {unsorted(row, "the file has no such line")};
    const auto word = hook_word_in(f->view.line(f->view.code, line));
    if (!word) return sort_no_hook(fo, *f, line, depth, std::move(row));
    std::optional<HookShape> shape;
    if (const auto it = declared_at.find(word->second); it != declared_at.end()) {
        const size_t colon = it->second.rfind(':');
        if (colon != std::string::npos) {
            const KindsFile* d = copy.file(it->second.substr(0, colon));
            const auto n = line_number_of(it->second.substr(colon + 1));
            if (d && n) shape = read_hook_declaration(d->view.code, *n, word->second, copy.aliases());
        }
    }
    return sort_hit(copy, *f, f->view.line_starts[line - 1] + word->first, word->second, shape, std::move(row));
}

}  // namespace

std::vector<HitRow> sort_hit_line(KindsCopy& copy, const std::map<std::string, std::string>& declared_at,
                                  const HitLines& hit_lines, const std::string& path, int line) {
    return sort_line(Follow{copy, declared_at, hit_lines}, path, line, 0, "");
}

namespace {

constexpr HitOutcome kAllOutcomes[] = {HitOutcome::FakeData,      HitOutcome::ForcedWait,
                                       HitOutcome::ForcedFailure, HitOutcome::MidStep,
                                       HitOutcome::ReplacesNothing, HitOutcome::Unsorted};

const std::string& empty_cell() {
    static const std::string empty;
    return empty;
}

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> out;
    size_t from = 0;
    for (;;) {
        const size_t tab = line.find('\t', from);
        out.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
        if (tab == std::string::npos) return out;
        from = tab + 1;
    }
}

}  // namespace

std::optional<HitOutcome> outcome_from_name(const std::string& name) {
    for (const HitOutcome o : kAllOutcomes)
        if (name == outcome_name(o)) return o;
    return std::nullopt;
}

bool is_flaw_kind(HitOutcome outcome) {
    return outcome != HitOutcome::ReplacesNothing && outcome != HitOutcome::Unsorted;
}

std::optional<size_t> Table::column(const std::string& name) const {
    const auto it = std::find(columns.begin(), columns.end(), name);
    if (it == columns.end()) return std::nullopt;
    return static_cast<size_t>(it - columns.begin());
}

const std::string& Table::cell(size_t row, size_t col) const {
    if (row >= rows.size() || col >= rows[row].size()) return empty_cell();
    return rows[row][col];
}

Table parse_table(const std::string& text) {
    Table t;
    std::vector<std::string> lines;
    size_t from = 0;
    while (from <= text.size()) {
        const size_t nl = text.find('\n', from);
        std::string line = text.substr(from, nl == std::string::npos ? std::string::npos : nl - from);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        if (nl == std::string::npos) break;
        from = nl + 1;
    }
    if (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) return t;
    t.columns = split_tabs(lines[0]);
    for (size_t i = 1; i < lines.size(); ++i) t.rows.push_back(split_tabs(lines[i]));
    return t;
}

std::vector<std::string> split_list(const std::string& cell) {
    std::vector<std::string> out;
    size_t from = 0;
    for (;;) {
        const size_t bar = cell.find('|', from);
        std::string part =
            hydra::trim(std::string_view(cell).substr(from, bar == std::string::npos ? std::string::npos : bar - from));
        if (!part.empty()) out.push_back(std::move(part));
        if (bar == std::string::npos) return out;
        from = bar + 1;
    }
}

KindAnswers read_answers(const Table& table) {
    const auto kind_col = table.column("kind");
    const auto answer_col = table.column("answer");
    if (!kind_col || !answer_col) throw std::invalid_argument("answers.tsv has no column kind or answer");
    const auto except_col = table.column("exceptions");
    KindAnswers out;
    for (size_t r = 0; r < table.rows.size(); ++r) {
        const std::string kind = hydra::trim(table.cell(r, *kind_col));
        const std::string answer = hydra::trim(table.cell(r, *answer_col));
        const auto outcome = outcome_from_name(kind);
        if (!outcome || !is_flaw_kind(*outcome))
            throw std::invalid_argument("answers.tsv names a kind that is not one of the four: " + kind);
        if (answer != kContradicted && answer != kTheRecordStands && answer != kNotAnswered)
            throw std::invalid_argument("answers.tsv gives " + kind + " an answer that is not one of \"" +
                                        kContradicted + "\", \"" + kTheRecordStands + "\", \"" + kNotAnswered +
                                        "\": " + answer);
        KindAnswer a;
        a.answer = answer;
        if (except_col)
            for (auto& name : split_list(table.cell(r, *except_col))) a.exceptions.insert(std::move(name));
        out[kind] = std::move(a);
    }
    return out;
}

std::string answer_for(const std::string& kind, const std::string& test, const KindAnswers& answers) {
    const auto it = answers.find(kind);
    if (it == answers.end()) return kNotAnswered;
    const KindAnswer& a = it->second;
    if (a.answer != kNotAnswered && a.exceptions.count(test))
        return a.answer == kContradicted ? kTheRecordStands : kContradicted;
    return a.answer;
}

std::string answered_result(const std::string& state, const std::vector<std::string>& kinds,
                            const std::string& test, const KindAnswers& answers) {
    if (state != flag_word(RecordFlag::Flagged)) return state;
    bool any = false;
    bool all_stand = true;
    for (const std::string& kind : kinds) {
        const auto outcome = outcome_from_name(kind);
        if (!outcome || !is_flaw_kind(*outcome)) continue;
        any = true;
        const std::string got = answer_for(kind, test, answers);
        if (got == kContradicted) return kContradicted;
        if (got != kTheRecordStands) all_stand = false;
    }
    if (any && all_stand) return kStandInFoundRecordStands;
    return state;
}

bool is_hook_word(const std::string& word) {
    const std::string_view set = "set_";
    const std::string_view for_test = "_for_test";
    return (word.size() > set.size() && hydra::starts_with(word, set)) ||
           (word.size() > for_test.size() && hydra::ends_with(word, for_test));
}

std::optional<std::pair<size_t, std::string>> hook_word_in(const std::string& line) {
    size_t i = 0;
    while (i < line.size()) {
        if (!word_char(line[i])) {
            ++i;
            continue;
        }
        size_t e = i;
        while (e < line.size() && word_char(line[e])) ++e;
        std::string word = line.substr(i, e - i);
        if (is_hook_word(word)) return std::make_pair(i, std::move(word));
        i = e;
    }
    return std::nullopt;
}

std::string param_type_text(const std::string& param) {
    const std::string p = hydra::trim(param.substr(0, param.find('=')));
    size_t start = p.size();
    while (start > 0 && word_char(p[start - 1])) --start;
    if (start == p.size() || start == 0 || !ident_start(p[start])) return p;
    const char before = p[start - 1];
    if (before != '>' && before != '&' && before != '*' && !hydra::is_ascii_space(before)) return p;
    const std::string type = hydra::trim(p.substr(0, start));
    if (type.empty() || hydra::ends_with(type, "::") || type == "const" || type == "unsigned" || type == "signed" ||
        type == "long" || type == "short")
        return p;
    return type;
}

std::pair<bool, std::string> declared_type_text(const std::string& type,
                                                const std::map<std::string, std::string>& aliases) {
    std::string base;
    for (size_t i = 0; i < type.size(); ++i) {
        if (type[i] == '&' || type[i] == '*') continue;
        if (word_at(type, i, "const")) {
            i += 4;
            continue;
        }
        base += type[i];
    }
    base = hydra::trim(base);
    const std::string_view function = "std::function";
    if (hydra::starts_with(base, function)) return {true, base};
    auto last_name = [](const std::string& t) {
        const size_t colon = t.rfind("::");
        return hydra::trim(colon == std::string::npos ? t : t.substr(colon + 2));
    };
    std::string name = last_name(base);
    std::set<std::string> seen;
    for (auto it = aliases.find(name); it != aliases.end() && seen.insert(name).second; it = aliases.find(name)) {
        // An alias's text is shown with each run of white space as one space.
        base.clear();
        size_t i = 0;
        const std::string& named = it->second;
        while (i < named.size()) {
            if (hydra::is_ascii_space(named[i])) {
                while (i < named.size() && hydra::is_ascii_space(named[i])) ++i;
                if (!base.empty() && i < named.size()) base += ' ';
                continue;
            }
            base += named[i++];
        }
        if (hydra::starts_with(base, function)) return {true, type + " = " + base};
        name = last_name(base);
    }
    return {false, base == type ? base : type + " = " + base};
}

namespace {

constexpr const char* kListSep = " | ";
constexpr const char* kQuoteSep = " || ";

// The column `name` of `table`, or a refusal that names `file`.
size_t need_column(const Table& table, const std::string& name, const char* file) {
    const auto col = table.column(name);
    if (!col) throw std::invalid_argument(std::string(file) + " has no column " + name);
    return *col;
}

std::string joined_list(const std::vector<std::string>& parts, const char* sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

// The parts of `cell` cut at each " | ", untrimmed, as the joined table's
// outcomes cell is read back.
bool list_holds(const std::string& cell, const std::string& part) {
    const std::string sep = kListSep;
    size_t from = 0;
    for (;;) {
        const size_t at = cell.find(sep, from);
        const size_t end = at == std::string::npos ? cell.size() : at;
        if (cell.substr(from, end - from) == part) return true;
        if (at == std::string::npos) return false;
        from = at + sep.size();
    }
}

std::string clean_cell(const std::string& cell) {
    std::string out = cell;
    for (char& c : out)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    return out;
}

}  // namespace

bool is_newest_copy(const std::string& cell) {
    static const std::set<std::string> kNewestWords = {"yes", "tie"};
    return kNewestWords.count(cell) != 0;
}

const std::vector<std::string>& hit_columns() {
    static const std::vector<std::string> cols = {"hit",       "via",     "hook", "declared type", "body read",
                                                  "outcome",   "mark",    "note", "status"};
    return cols;
}

const std::vector<std::string>& joined_columns() {
    static const std::vector<std::string> cols = {
        "test",    "test file", "test line", "state",  "result",
        "kinds",   "outcomes",  "hits",      "records", "line 9",
        "line 11", std::string("file changed since ") + kKindsBase, "status"};
    return cols;
}

std::vector<HitRow> read_hit_rows(const Table& table) {
    const auto& c = hit_columns();
    size_t col[8];
    for (size_t i = 0; i < 8; ++i) col[i] = need_column(table, c[i], "hits.tsv");
    std::vector<HitRow> out;
    for (size_t r = 0; r < table.rows.size(); ++r) {
        HitRow h;
        h.hit = table.cell(r, col[0]);
        h.via = table.cell(r, col[1]);
        h.hook = table.cell(r, col[2]);
        h.declared = table.cell(r, col[3]);
        h.body = table.cell(r, col[4]);
        h.outcome = table.cell(r, col[5]);
        h.mark = table.cell(r, col[6]);
        h.note = table.cell(r, col[7]);
        out.push_back(std::move(h));
    }
    return out;
}

Table hits_table(const std::vector<HitRow>& rows) {
    Table t;
    t.columns = hit_columns();
    for (const HitRow& h : rows)
        t.rows.push_back({h.hit, h.via, h.hook, h.declared, h.body, h.outcome, h.mark, h.note, kOpenStatus});
    return t;
}

std::string table_text(const Table& table) {
    std::string out;
    auto line = [&](const std::vector<std::string>& cells) {
        for (size_t i = 0; i < cells.size(); ++i) {
            if (i) out += '\t';
            out += clean_cell(cells[i]);
        }
        out += '\n';
    };
    line(table.columns);
    for (const auto& row : table.rows) line(row);
    return out;
}

Table join_tests(const Table& seams, const std::vector<HitRow>& rows, const Table& matched,
                 const std::optional<std::set<std::string>>& changed, const KindAnswers* answers) {
    const size_t s_test = need_column(seams, "test", "seams.tsv");
    const size_t s_file = need_column(seams, "test_file", "seams.tsv");
    const size_t s_line = need_column(seams, "test_line", "seams.tsv");
    const size_t s_case = need_column(seams, "test_case", "seams.tsv");
    const size_t s_hfile = need_column(seams, "hit_file", "seams.tsv");
    const size_t s_hline = need_column(seams, "hit_line", "seams.tsv");
    const size_t m_name = need_column(matched, "test name", "matched.tsv");
    const size_t m_file = need_column(matched, "test file", "matched.tsv");
    const size_t m_newest = need_column(matched, "newest copy", "matched.tsv");
    const size_t m_state = need_column(matched, "test state", "matched.tsv");
    const size_t m_record = need_column(matched, "record", "matched.tsv");
    const size_t m_line9 = need_column(matched, "line 9", "matched.tsv");
    const size_t m_line11 = need_column(matched, "line 11", "matched.tsv");

    struct TestHits {
        std::string name, file, line;
        std::vector<std::string> hits;
    };
    std::vector<TestHits> tests;
    std::map<std::pair<std::string, std::string>, size_t> test_at;
    for (size_t r = 0; r < seams.rows.size(); ++r) {
        if (seams.cell(r, s_case) != kTestCaseWord) continue;
        const auto key = std::make_pair(seams.cell(r, s_test), seams.cell(r, s_file));
        auto it = test_at.find(key);
        if (it == test_at.end()) {
            it = test_at.emplace(key, tests.size()).first;
            tests.push_back({key.first, key.second, seams.cell(r, s_line), {}});
        }
        const std::string hit = seams.cell(r, s_hfile) + ":" + seams.cell(r, s_hline);
        auto& hits = tests[it->second].hits;
        if (std::find(hits.begin(), hits.end(), hit) == hits.end()) hits.push_back(hit);
    }

    std::map<std::string, std::vector<const HitRow*>> by_hit;
    for (const HitRow& h : rows) by_hit[h.hit].push_back(&h);

    std::map<std::pair<std::string, std::string>, std::vector<size_t>> records;
    for (size_t r = 0; r < matched.rows.size(); ++r) {
        if (matched.cell(r, m_name).empty()) continue;
        std::string file = matched.cell(r, m_file);
        if (hydra::starts_with(file, "code/")) file = file.substr(5);
        records[{matched.cell(r, m_name), file}].push_back(r);
    }

    Table out;
    out.columns = joined_columns();
    for (const TestHits& t : tests) {
        std::vector<std::string> outcomes;
        for (const std::string& hit : t.hits) {
            const auto it = by_hit.find(hit);
            if (it == by_hit.end()) continue;
            for (const HitRow* h : it->second)
                if (std::find(outcomes.begin(), outcomes.end(), h->outcome) == outcomes.end())
                    outcomes.push_back(h->outcome);
        }
        std::vector<std::string> kinds, ordered;
        for (const HitOutcome o : kAllOutcomes) {
            const std::string name = outcome_name(o);
            if (std::find(outcomes.begin(), outcomes.end(), name) == outcomes.end()) continue;
            ordered.push_back(name);
            if (is_flaw_kind(o)) kinds.push_back(name);
        }
        std::vector<size_t> newest;
        const auto rec = records.find({t.name, t.file});
        if (rec != records.end()) {
            for (const size_t r : rec->second)
                if (is_newest_copy(matched.cell(r, m_newest))) newest.push_back(r);
            if (newest.empty()) newest = rec->second;
        }
        const std::string state = newest.empty() ? std::string(kNoRecord) : matched.cell(newest[0], m_state);
        const std::string result = answers ? answered_result(state, kinds, t.name, *answers) : state;
        std::vector<std::string> recs, line9, line11;
        for (const size_t r : newest) {
            recs.push_back(matched.cell(r, m_record));
            line9.push_back(matched.cell(r, m_line9));
            line11.push_back(matched.cell(r, m_line11));
        }
        const std::string diff = !changed ? std::string() : (changed->count(t.file) ? "yes" : "no");
        out.rows.push_back({t.name, t.file, t.line, state, result, joined_list(kinds, kListSep),
                            joined_list(ordered, kListSep), joined_list(t.hits, kListSep),
                            joined_list(recs, kListSep), joined_list(line9, kQuoteSep),
                            joined_list(line11, kQuoteSep), diff, kOpenStatus});
    }
    return out;
}

std::string kinds_markdown(const std::vector<HitRow>& rows, const Table& joined) {
    const size_t j_test = need_column(joined, "test", "joined.tsv");
    const size_t j_file = need_column(joined, "test file", "joined.tsv");
    const size_t j_line = need_column(joined, "test line", "joined.tsv");
    const size_t j_state = need_column(joined, "state", "joined.tsv");
    const size_t j_outcomes = need_column(joined, "outcomes", "joined.tsv");
    const std::string flagged = flag_word(RecordFlag::Flagged);
    const std::string unsorted = outcome_name(HitOutcome::Unsorted);

    std::string out = "# Kinds of flaw\n\n";
    for (const HitOutcome o : kAllOutcomes) {
        const std::string name = outcome_name(o);
        std::vector<const HitRow*> mine;
        std::set<std::string> lines;
        for (const HitRow& h : rows)
            if (h.outcome == name) {
                mine.push_back(&h);
                lines.insert(h.hit);
            }
        std::vector<size_t> tests;
        size_t flagged_count = 0;
        for (size_t r = 0; r < joined.rows.size(); ++r) {
            if (!list_holds(joined.cell(r, j_outcomes), name)) continue;
            tests.push_back(r);
            if (joined.cell(r, j_state) == flagged) ++flagged_count;
        }
        out += "## " + name + "\n\nhit rows: " + std::to_string(mine.size()) +
               "\nhit lines: " + std::to_string(lines.size()) + "\ntests: " + std::to_string(tests.size()) +
               "\nflagged records: " + std::to_string(flagged_count) + "\n\n";
        for (const size_t r : tests)
            out += "- test: " + joined.cell(r, j_test) + " | " + joined.cell(r, j_file) + ":" +
                   joined.cell(r, j_line) + " | " + joined.cell(r, j_state) + "\n";
        std::vector<const HitRow*> listed;
        for (const HitRow* h : mine)
            if (name == unsorted || !h->mark.empty()) listed.push_back(h);
        if (!listed.empty()) out += "\n";
        for (const HitRow* h : listed) {
            out += "- hit: " + h->hit + (h->via.empty() ? "" : " via " + h->via) +
                   " | body: " + (h->body.empty() ? std::string("none read") : h->body) + " | " +
                   (h->mark.empty() ? "" : "mark: " + h->mark + " | ") + "note: " + h->note + "\n";
        }
        out += "\n";
    }
    // The text ends with the last section's blank line given once.
    out.pop_back();
    return out;
}

std::string kinds_summary(size_t hit_lines, const std::vector<HitRow>& rows) {
    std::string out = "hit lines read: " + std::to_string(hit_lines) + "\nrows written: " +
                      std::to_string(rows.size()) + "\n";
    std::map<std::string, std::set<std::string>> outcomes_at;
    size_t marked = 0;
    for (const HitRow& h : rows) {
        outcomes_at[h.hit].insert(h.outcome);
        if (!h.mark.empty()) ++marked;
    }
    for (const HitOutcome o : kAllOutcomes) {
        const std::string name = outcome_name(o);
        size_t count = 0;
        std::set<std::string> lines;
        for (const HitRow& h : rows)
            if (h.outcome == name) {
                ++count;
                lines.insert(h.hit);
            }
        out += "outcome: " + name + " | rows: " + std::to_string(count) + " | hit lines: " +
               std::to_string(lines.size()) + "\n";
    }
    size_t split = 0;
    for (const auto& [hit, outcomes] : outcomes_at)
        if (outcomes.size() > 1) ++split;
    out += "hit lines with more than one outcome: " + std::to_string(split) + "\n";
    out += "marked rows: " + std::to_string(marked) + "\n";
    return out;
}

std::vector<HitRow> sort_seam_hits(KindsCopy& copy, const Table& seams, const Table& coverage,
                                   size_t& hit_lines) {
    const size_t s_file = need_column(seams, "hit_file", "seams.tsv");
    const size_t s_line = need_column(seams, "hit_line", "seams.tsv");
    const size_t c_name = need_column(coverage, "name", "coverage.tsv");
    const size_t c_at = need_column(coverage, "declared_at", "coverage.tsv");
    std::map<std::string, std::string> declared_at;
    for (size_t r = 0; r < coverage.rows.size(); ++r) declared_at[coverage.cell(r, c_name)] = coverage.cell(r, c_at);
    HitLines lines;
    for (size_t r = 0; r < seams.rows.size(); ++r) {
        const std::string& cell = seams.cell(r, s_line);
        const auto n = line_number_of(cell);
        if (!n) throw std::invalid_argument("seams.tsv's hit_line is not a line number: " + cell);
        lines.emplace(seams.cell(r, s_file), *n);
    }
    hit_lines = lines.size();
    std::vector<HitRow> rows;
    for (const auto& [path, line] : lines) {
        for (HitRow& row : sort_hit_line(copy, declared_at, lines, path, line)) rows.push_back(std::move(row));
    }
    return rows;
}

std::set<std::string> changed_since_base(Repo& repo, const std::string& at) {
    std::set<std::string> out;
    for (const std::string& line : repo.git({"diff", "--name-only", kKindsBase, at}))
        if (!line.empty()) out.insert(line);
    return out;
}

std::string results_line(const Table& joined) {
    const size_t j_result = need_column(joined, "result", "joined.tsv");
    std::map<std::string, size_t> counts;
    for (size_t r = 0; r < joined.rows.size(); ++r) ++counts[joined.cell(r, j_result)];
    std::string out = "results: ";
    bool first = true;
    for (const auto& [result, count] : counts) {
        if (!first) out += ", ";
        first = false;
        out += result + " " + std::to_string(count);
    }
    return out + "\n";
}

}  // namespace precheck
