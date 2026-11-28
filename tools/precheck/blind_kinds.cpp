#include "blind_kinds.h"

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "blind_records.h"
#include "core/strutil.h"
#include "definitions.h"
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

// The expression of every "return <expr>;" in `body` whose expression is not
// empty, trimmed, in order. A bare "return;" hands nothing back.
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
        const std::string e = hydra::trim(body.substr(i + word.size(), k - i - word.size()));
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
    }
    return shape;
}

std::optional<HitOutcome> sort_by_type(const HookShape& hook, const std::string& argument) {
    if (!hook.has_param && !hook.returns_void) return HitOutcome::ReplacesNothing;
    if (hydra::starts_with(hook.name, "fail_")) return HitOutcome::ForcedFailure;
    if (hydra::trim(argument) == "{}") return HitOutcome::ReplacesNothing;
    if (hook.has_param && !hook.param_is_function) return HitOutcome::FakeData;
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
        r.note = "a body that returns no value and neither waits nor throws";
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

BodySort sort_hit(const std::string& code, size_t word_end, const HookShape& hook,
                  bool scoped_hook, const std::set<std::string>& defined,
                  const std::vector<std::string>& helper_files) {
    BodySort r;
    const size_t next = skip_space(code, word_end);
    if (next < code.size() && code[next] == ',' && !scoped_hook) {
        r.note = "the hook is passed on as an argument, with no replacement beside it";
        return r;
    }
    const auto span = replacement_text(code, word_end);
    if (!span) {
        r.note = "no replacement follows the hook";
        return r;
    }
    const auto parts = split_top(code.substr(span->first, span->second - span->first), ',', false);
    const std::string arg = parts.empty() ? std::string() : parts[0];
    if (const auto settled = sort_by_type(hook, arg)) {
        r.outcome = *settled;
        r.note = "the hook's type settles it";
        return r;
    }
    const size_t first = skip_space(code, span->first);
    if (first < span->second && code[first] == '[') {
        if (const auto lam = read_lambda(code, first)) return sort_body(code, *lam, hook.name, defined);
        r.note = "the replacement does not read as a lambda: " + arg;
        return r;
    }
    const auto call = whole_call(arg);
    if (call && call->name.find("::") == std::string::npos) {
        if (const auto lam = helper_lambda(code, call->name)) {
            return sort_body(code, *lam, hook.name, defined);
        }
        for (const auto& other : helper_files) {
            if (const auto lam = helper_lambda(other, call->name)) {
                return sort_body(other, *lam, hook.name, defined);
            }
        }
        r.note = "no helper named " + call->name + " that returns a lambda was found";
        return r;
    }
    r.note = "the replacement is neither a lambda nor a helper call: " + arg;
    return r;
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

}  // namespace precheck
