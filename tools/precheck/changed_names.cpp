#include "changed_names.h"

#include <algorithm>
#include <unordered_map>

#include "core/strutil.h"
#include "definitions.h"

namespace precheck {

const char* kind_word(NameKind kind) {
    switch (kind) {
    case NameKind::Body: return "body";
    case NameKind::Declared: return "declared";
    case NameKind::Value: return "value";
    case NameKind::Comment: return "comment";
    }
    return "body";
}

namespace {

using hydra::is_ascii_space;
using hydra::trim;

class Finder {
public:
    Finder(const View& view, const Braces& braces) : view_(view), code_(view.code), braces_(braces) {}

    std::vector<ChangedName> run(const std::set<int>& lines) {
        for (int n : lines) {
            if (n < 1 || n > view_.line_count()) continue;
            const size_t p = first_code(n);
            if (p == std::string::npos) {
                // A comment or blank line: the declaration below it.
                const size_t at = view_.line_starts[n - 1];
                for (int m = n + 1; m <= view_.line_count(); ++m) {
                    const size_t pm = first_code(m);
                    if (pm == std::string::npos) continue;
                    declared(pm, m, true);
                    break;
                }
                enclosing(at);
            } else {
                declared(p, n, false);
                enclosing(p);
            }
        }
        return out_;
    }

private:
    const View& view_;
    const std::string& code_;
    const Braces& braces_;
    std::vector<ChangedName> out_;
    std::unordered_map<std::string, size_t> index_;
    std::unordered_map<size_t, Head> heads_;

    void add(const std::string& name, NameKind kind, bool member = false) {
        if (name.empty()) return;
        const auto it = index_.find(name);
        if (it != index_.end()) {
            out_[it->second].kind = std::min(out_[it->second].kind, kind);
            out_[it->second].member = out_[it->second].member && member;
            return;
        }
        index_[name] = out_.size();
        out_.push_back({name, kind, member});
    }

    // The offset of line n's first non-blank code character, or npos when
    // the line masks to blank.
    size_t first_code(int n) const {
        const size_t b = view_.line_starts[n - 1];
        const size_t e = n < view_.line_count() ? view_.line_starts[n] - 1 : code_.size();
        for (size_t i = b; i < e; ++i)
            if (!is_ascii_space(code_[i])) return i;
        return std::string::npos;
    }

    // The text between the last ";", "{" or "}" before `at` and `at`. A
    // braced group the declaration itself holds (a "b_{2}" initialiser, a
    // "= {}" default argument) is read through: a "}" followed by nothing,
    // a "," or a ")" before `at` does not end the text.
    std::string text_before(size_t at) const {
        size_t end = at;
        for (;;) {
            const size_t prev = end == 0 ? std::string::npos : code_.find_last_of(";{}", end - 1);
            if (prev == std::string::npos) return code_.substr(0, at);
            if (code_[prev] == '}') {
                const std::string after = trim(code_.substr(prev + 1, end - prev - 1));
                const size_t open = innermost(prev);
                if (open != Braces::kTop && (after.empty() || after[0] == ',' || after[0] == ')')) {
                    end = open;
                    continue;
                }
            }
            return code_.substr(prev + 1, at - prev - 1);
        }
    }

    const Head& head_of(size_t open) {
        auto it = heads_.find(open);
        if (it == heads_.end()) it = heads_.emplace(open, classify(text_before(open), true)).first;
        return it->second;
    }

    size_t innermost(size_t p) const { return braces_.innermost(p); }

    // Rule 1: the name of every enclosing block's head, up to the first
    // namespace.
    void enclosing(size_t p) {
        for (size_t o = innermost(p); o != Braces::kTop; o = braces_.parent(o)) {
            const Head& h = head_of(o);
            if (h.kind == HeadKind::Namespace) return;
            const size_t outer = braces_.parent(o);
            const bool member =
                h.kind == HeadKind::Function && outer != Braces::kTop && head_of(outer).kind == HeadKind::Type;
            add(h.name, h.kind == HeadKind::Constant ? NameKind::Value : NameKind::Body, member);
        }
    }

    // Rule 2 for an enum: the word that starts each comma-separated entry of
    // `text` gives Enum::Value.
    void add_enumerators(const std::string& text, const std::string& enum_name, bool comment) {
        int depth = 0;
        bool at_start = true;
        for (const std::string& t : head_tokens(text)) {
            if (t == "(" || t == "{" || t == "<") ++depth;
            if (t == ")" || t == "}" || t == ">") --depth;
            if (depth == 0 && t == ",") {
                at_start = true;
                continue;
            }
            if (at_start && depth == 0 && is_ident(t))
                add(enum_name.empty() ? t : enum_name + "::" + t, comment ? NameKind::Comment : NameKind::Value);
            at_start = false;
        }
    }

    // Rule 2: what line n (first code at p) itself declares. `comment` marks
    // the names as reached through a comment line above it (rule 3).
    void declared(size_t p, int n, bool comment) {
        const size_t o = innermost(p);
        const HeadKind ctx = o == Braces::kTop ? HeadKind::Namespace : head_of(o).kind;
        if (ctx == HeadKind::Enum) {
            add_enumerators(view_.line(code_, n), head_of(o).name, comment);
            return;
        }
        const size_t q = code_.find_first_of(";{}", p);
        if (q == std::string::npos || code_[q] == '}') return;
        const bool head = code_[q] == '{';
        const bool body = ctx != HeadKind::Namespace && ctx != HeadKind::Type;
        const Head h = classify(text_before(q), head);
        if (body && h.kind != HeadKind::Type && h.kind != HeadKind::Enum) return;
        if (h.kind == HeadKind::Namespace || h.kind == HeadKind::Other) return;
        add(h.name, comment ? NameKind::Comment : h.kind == HeadKind::Constant ? NameKind::Value : NameKind::Declared);
        if (h.kind == HeadKind::Enum && head) {
            // Enumerators after the "{" on this same line (a one-line enum).
            const size_t line_end = n < view_.line_count() ? view_.line_starts[n] : code_.size();
            const std::optional<size_t> close = braces_.close(q, code_.size());
            const size_t stop = std::min(close.value_or(line_end), line_end);
            if (stop > q + 1) add_enumerators(code_.substr(q + 1, stop - q - 1), h.name, comment);
        }
    }
};

}  // namespace

std::vector<ChangedName> changed_names(const View& view, const Braces& braces, const std::set<int>& lines) {
    return Finder(view, braces).run(lines);
}

}  // namespace precheck
