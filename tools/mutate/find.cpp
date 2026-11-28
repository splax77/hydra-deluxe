#include "find.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <map>
#include <set>
#include <tuple>

#include "../../tests/code_lexer.h"
#include "core/winstr.h"

namespace mutate {

namespace {

using Index = long long;  // a token index; the walks step one past either end

// The swap of every kind, read by its key.
const BugKind& kind_named(const std::string& key) {
    for (const BugKind& k : kinds())
        if (k.key == key) return k;
    throw std::logic_error("find: no bug kind is named " + key);
}

std::string swapped(const std::string& key, const std::string& token) {
    for (const auto& p : kind_named(key).swap)
        if (p.first == token) return p.second;
    throw std::logic_error("find: kind " + key + " has no swap for " + token);
}

bool kind_matches(const std::string& key, const std::string& token) {
    for (const auto& p : kind_named(key).swap)
        if (p.first == token) return true;
    return false;
}

using Words = std::set<std::string>;

const Words kAssign = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="};

Words with_assign(Words w) {
    w.insert(kAssign.begin(), kAssign.end());
    return w;
}

// Punctuation and words that end the expression around a spot.
const Words kStopPunct = with_assign({",", ";", "?", ":"});
const Words kStopWords = {"return", "throw", "co_return", "co_yield"};
// Tokens that may be a template's angle bracket rather than a comparison.
const Words kAngle = {"<", ">", "<<", ">>", "<=", ">=", "<=>"};
// Keywords whose presence in a spot's statement means it may need a constant,
// in the order they are tried.
const std::vector<std::string> kStatementKeywords = {"template",      "constexpr", "consteval", "static_assert",
                                                     "requires",      "noexcept",  "enum"};
// Keywords whose presence in the head of an enclosing brace block means the
// whole block may need constants, in the order they are tried.
const std::vector<std::string> kBlockKeywords = {"template", "constexpr", "consteval", "enum"};
// Words that may sit right before `name[` without making it a declaration.
const Words kNotAType = {"return", "throw", "co_return", "co_yield", "else", "do", "delete", "new", "case"};

// The operand walk. C++ precedence, from tightest down, is the standard's
// [expr] grammar: postfix and unary, .* ->*, * / %, + -, << >>, <=>, then
// < <= > >=, then == !=, then & ^ | && || ?: and the assignments and comma.
// Each token met at bracket depth 0 is put in one of these groups; a token in
// none of them skips the spot, never a guess.
const Words kEquality = {"==", "!="};
const Words kRelational = {"<", "<=", ">", ">="};
// Looser than every comparison, so a side ends there. `&` is not here: it is
// binary and looser, or unary and part of the side (amp_is_binary).
const Words kLooser = with_assign({"&&", "||", "^", "|", "?", ":", ",", ";"});
// Tighter than every comparison, so part of a side. A string or character
// literal is one token whose text is its quote (see Tok), so the quotes stand
// for literals here.
const Words kTighterPunct = {".", "->", "::", "+", "-", "*", "/",  "%",  "<<", ">>",
                             "<=>", "!", "~", "++", "--", ".*", "->*", "\"", "'"};
// Words that cannot sit inside a comparison's side in code that compiles as an
// expression; meeting one means the walk has left the expression.
const Words kNotInOperand = {
    "else",      "do",       "if",        "while",     "for",       "switch",       "case",   "default",
    "goto",      "break",    "continue",  "typedef",   "using",     "namespace",    "template", "typename",
    "class",     "struct",   "union",     "enum",      "public",    "private",      "protected", "operator",
    "auto",      "const",    "volatile",  "static",    "extern",    "inline",       "constexpr", "consteval",
    "constinit", "mutable",  "register",  "thread_local", "friend", "virtual",      "explicit", "asm",
    "concept",   "requires", "static_assert"};

Words keyword_before_unary() {
    Words w = kStopWords;
    w.insert(kNotInOperand.begin(), kNotInOperand.end());
    w.insert({"new", "delete", "sizeof", "alignof", "co_await", "noexcept", "decltype"});
    return w;
}
// Words that end an operand, as a name or literal does; any other word before
// `&` makes it unary.
const Words kKeywordBeforeUnary = keyword_before_unary();

// The number the plus_one kind's `+` must add: that kind is an off-by-one.
const std::string kPlusOneOperand = "1";

// Multi-character punctuation, tried in this order before a single character.
const std::vector<std::string> kLongPunct = {"<=>", "<<=", ">>=", "->*", "...", "::", "->", "++", "--", "<<",
                                             ">>",  "<=",  ">=",  "==",  "!=",  "&&", "||", "+=", "-=", "*=",
                                             "/=",  "%=",  "&=",  "|=",  "^=",  ".*", "##"};

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool word_start(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }

// A byte of a word after its first: a letter, digit or underscore, or any
// byte of a non-ASCII character.
bool word_char(char c) { return word_start(c) || is_digit(c) || static_cast<unsigned char>(c) >= 0x80; }

enum class TokKind { Word, Num, Punct };

// One token of code. A string or character literal, which codelex finds, is a
// single Punct token covering the whole literal whose text is its first quote,
// so no bracket or operator inside a literal is ever read.
struct Tok {
    TokKind kind;
    std::string text;
    size_t start;
    size_t end;
    bool pp;  // on a preprocessor line
};

// The text the tokens are read from: the source with each comment blanked and
// each literal blanked inside its first and last byte, line breaks kept. So a
// token's neighbour is a space where a comment or a literal's inside sits.
std::string blanked_view(const std::string& text, const std::vector<codelex::Piece>& pieces) {
    std::string view = text;
    for (const codelex::Piece& p : pieces) {
        size_t b = p.begin;
        size_t e = p.end;
        if (p.kind == codelex::Kind::Code) continue;
        if (p.kind == codelex::Kind::String) {
            ++b;
            if (e > b) --e;
        }
        for (size_t i = b; i < e; ++i)
            if (view[i] != '\n') view[i] = ' ';
    }
    return view;
}

// The preprocessor lines of `view`, as [start, end) byte ranges: a line whose
// first non-blank character is `#`, with the lines its trailing backslashes
// continue it onto.
std::vector<std::pair<size_t, size_t>> preprocessor_ranges(const std::string& view) {
    std::vector<std::pair<size_t, size_t>> out;
    const size_t n = view.size();
    auto line_end = [&](size_t from) {
        const size_t e = view.find('\n', from);
        return e == std::string::npos ? n : e;
    };
    auto continued = [&](size_t e) {
        if (e >= n) return false;  // the continuation needs a line break after it
        if (e >= 1 && view[e - 1] == '\\') return true;
        return e >= 2 && view[e - 1] == '\r' && view[e - 2] == '\\';
    };
    size_t pos = 0;
    while (pos <= n) {
        size_t e = line_end(pos);
        size_t k = pos;
        while (k < e && (view[k] == ' ' || view[k] == '\t')) ++k;
        if (k < e && view[k] == '#') {
            while (continued(e)) e = line_end(e + 1);
            out.push_back({pos, e});
        }
        if (e >= n) break;
        pos = e + 1;
    }
    return out;
}

// The tokens of `text`, whose codelex pieces are `pieces` and whose blanked
// view is `view`.
std::vector<Tok> tokens(const std::string& text, const std::vector<codelex::Piece>& pieces,
                        const std::string& view) {
    const auto pp_ranges = preprocessor_ranges(view);
    std::vector<std::pair<size_t, size_t>> literals;
    for (const codelex::Piece& p : pieces)
        if (p.kind == codelex::Kind::String) literals.push_back({p.begin, p.end});

    std::vector<Tok> toks;
    const size_t n = view.size();
    size_t lit = 0;
    size_t r = 0;
    size_t i = 0;
    while (i < n) {
        while (lit < literals.size() && literals[lit].second <= i) ++lit;
        // A code token never runs into the literal after it.
        const size_t limit = lit < literals.size() ? std::max(i, literals[lit].first) : n;
        const char c = view[i];
        TokKind kind = TokKind::Punct;
        size_t e = i;
        if (lit < literals.size() && literals[lit].first == i) {
            const size_t q = text.find_first_of("\"'", i);
            toks.push_back({TokKind::Punct, std::string(1, q < literals[lit].second ? text[q] : '"'), i,
                            literals[lit].second, false});
            i = literals[lit].second;
        } else if (is_space(c)) {
            ++i;
            continue;
        } else if (word_start(c)) {
            kind = TokKind::Word;
            e = i + 1;
            while (e < limit && word_char(view[e])) ++e;
        } else if (is_digit(c) || (c == '.' && i + 1 < limit && is_digit(view[i + 1]))) {
            kind = TokKind::Num;
            e = c == '.' ? i + 2 : i + 1;
            while (e < limit) {
                const char d = view[e];
                if ((d == 'e' || d == 'E' || d == 'p' || d == 'P') && e + 1 < limit &&
                    (view[e + 1] == '+' || view[e + 1] == '-'))
                    e += 2;
                else if (d == '\'' || d == '.' || word_char(d))
                    ++e;
                else
                    break;
            }
        } else if (static_cast<unsigned char>(c) >= 0x80) {
            ++i;  // a non-ASCII character outside a word starts no token
            continue;
        } else {
            kind = TokKind::Punct;
            e = i + 1;
            for (const std::string& p : kLongPunct)
                if (i + p.size() <= limit && view.compare(i, p.size(), p) == 0) {
                    e = i + p.size();
                    break;
                }
        }
        if (e > i) {
            toks.push_back({kind, view.substr(i, e - i), i, e, false});
            i = e;
        }
        Tok& t = toks.back();
        while (r < pp_ranges.size() && pp_ranges[r].second <= t.start) ++r;
        t.pp = r < pp_ranges.size() && pp_ranges[r].first <= t.start && t.start < pp_ranges[r].second;
    }
    return toks;
}

class File {
public:
    explicit File(const std::string& text) {
        const std::vector<codelex::Piece> pieces = codelex::split(text, codelex::Lang::Cpp);
        view_ = blanked_view(text, pieces);
        toks_ = tokens(text, pieces, view_);
        block_.assign(toks_.size(), -1);
        std::vector<Index> stack;
        for (size_t i = 0; i < toks_.size(); ++i) {
            block_[i] = stack.empty() ? -1 : stack.back();
            if (toks_[i].text == "{") {
                block_parent_[static_cast<Index>(i)] = stack.empty() ? -1 : stack.back();
                stack.push_back(static_cast<Index>(i));
            } else if (toks_[i].text == "}" && !stack.empty()) {
                stack.pop_back();
            }
        }
    }

    const std::vector<Tok>& toks() const { return toks_; }
    const Tok& tok(Index i) const { return toks_[static_cast<size_t>(i)]; }
    Index size() const { return static_cast<Index>(toks_.size()); }

    bool spaced(const Tok& t) const {
        return t.start > 0 && is_space(view_[t.start - 1]) && t.end < view_.size() && is_space(view_[t.end]);
    }

    bool is_angle_unspaced(Index i) const {
        const Tok& t = tok(i);
        return t.kind == TokKind::Punct && kAngle.count(t.text) && !spaced(t);
    }

    // -- the bounding walk -------------------------------------------------

    // The index of the first token of the expression holding token i, or a
    // skip reason.
    std::pair<Index, std::optional<std::string>> walk_left(Index i) const {
        int depth = 0;
        for (Index j = i - 1; j >= 0; --j) {
            const Tok& t = tok(j);
            if (t.pp) return {-1, "preprocessor"};
            if (is_angle_unspaced(j)) return {-1, "template_bracket"};
            const std::string& x = t.text;
            if (x == ")" || x == "]") {
                ++depth;
            } else if (x == "(" || x == "[") {
                if (depth == 0) return {j + 1, std::nullopt};
                --depth;
            } else if (x == "}") {
                return {-1, "brace"};
            } else if (x == "{") {
                if (depth == 0) return {j + 1, std::nullopt};
                return {-1, "brace"};
            } else if (depth == 0 && t.kind == TokKind::Word && x == "case") {
                return {-1, "case"};
            } else if (depth == 0 && ((t.kind == TokKind::Punct && kStopPunct.count(x)) ||
                                      (t.kind == TokKind::Word && kStopWords.count(x)))) {
                return {j + 1, std::nullopt};
            }
        }
        return {-1, "no_bound"};
    }

    // The index of the last token of the expression holding token i, or a
    // skip reason.
    std::pair<Index, std::optional<std::string>> walk_right(Index i) const {
        int depth = 0;
        for (Index j = i + 1; j < size(); ++j) {
            const Tok& t = tok(j);
            if (t.pp) return {-1, "preprocessor"};
            if (is_angle_unspaced(j)) return {-1, "template_bracket"};
            const std::string& x = t.text;
            if (x == "(" || x == "[") {
                ++depth;
            } else if (x == ")" || x == "]") {
                if (depth == 0) return {j - 1, std::nullopt};
                --depth;
            } else if (x == "{") {
                return {-1, "brace"};
            } else if (x == "}") {
                if (depth == 0) return {j - 1, std::nullopt};
                return {-1, "brace"};
            } else if (depth == 0 && t.kind == TokKind::Punct && kStopPunct.count(x)) {
                return {j - 1, std::nullopt};
            }
        }
        return {-1, "no_bound"};
    }

    // -- the operand walk, for compare spots ---------------------------------

    enum class Amp { Binary, Unary, Unsure };

    // Whether the `&` at index j is binary or unary, or neither is sure.
    Amp amp_is_binary(Index j) const {
        const Tok* prev = j > 0 ? &tok(j - 1) : nullptr;
        if (prev && (prev->text == "\"" || prev->text == "'" || prev->text == "++" || prev->text == "--"))
            return Amp::Unsure;  // a literal or a postfix step may end an operand or not
        const bool ends_operand =
            prev && ((prev->kind == TokKind::Word && !kKeywordBeforeUnary.count(prev->text)) ||
                     prev->kind == TokKind::Num || prev->text == ")" || prev->text == "]");
        if (!ends_operand) return Amp::Unary;
        if (spaced(tok(j))) return Amp::Binary;
        return Amp::Unsure;  // `x&y` or `(T)&x`: binary and a cast look alike
    }

    enum class Side { In, Stop, Chained, Unknown };

    // For the token at index j, at bracket depth 0 beside the comparison op:
    // part of the side, binding looser (the side ends before it), the same
    // level met on the left, or unknown.
    Side side_token(Index j, const std::string& op, bool left) const {
        const Tok& t = tok(j);
        const std::string& x = t.text;
        if (t.kind == TokKind::Num) return Side::In;
        if (t.kind == TokKind::Word) {
            if (kStopWords.count(x)) return Side::Stop;
            return kNotInOperand.count(x) ? Side::Unknown : Side::In;
        }
        if (kLooser.count(x)) return Side::Stop;
        if (x == "&") {
            const Amp a = amp_is_binary(j);
            return a == Amp::Unsure ? Side::Unknown : (a == Amp::Binary ? Side::Stop : Side::In);
        }
        if (kEquality.count(x) || kRelational.count(x)) {
            if ((kEquality.count(x) != 0) != (kEquality.count(op) != 0))
                return kRelational.count(x) ? Side::In : Side::Stop;  // relational binds tighter
            // The same level groups left to right: on the right the side ends
            // here, on the left the whole comparison before it would be the side.
            return left ? Side::Chained : Side::Stop;
        }
        if (kTighterPunct.count(x)) return Side::In;
        return Side::Unknown;
    }

    struct Sides {
        Index lhs_first, lhs_last, rhs_first, rhs_last;
    };

    // The two operands of the comparison at token i, inside the expression
    // [first, last], as token indices; or a skip reason.
    std::pair<std::optional<Sides>, std::optional<std::string>> operands(Index i, Index first, Index last) const {
        const std::string& op = tok(i).text;
        Index bounds[2][2] = {};
        for (int s = 0; s < 2; ++s) {
            const bool left = s == 0;
            const Index step = left ? -1 : 1;
            int depth = 0;
            Index j = i + step;
            for (; first <= j && j <= last; j += step) {
                const std::string& x = tok(j).text;
                const bool opens = left ? (x == ")" || x == "]") : (x == "(" || x == "[");
                const bool closes = left ? (x == "(" || x == "[") : (x == ")" || x == "]");
                if (x == "{" || x == "}") return {std::nullopt, "brace"};
                if (opens) {
                    ++depth;
                } else if (closes) {
                    if (depth == 0) break;
                    --depth;
                } else if (depth == 0) {
                    const Side c = side_token(j, op, left);
                    if (c == Side::Stop) break;
                    if (c != Side::In) return {std::nullopt, c == Side::Chained ? "chained_compare" : "operand_unknown"};
                }
            }
            const Index a = left ? j + 1 : i + 1;
            const Index b = left ? i - 1 : j - 1;
            if (a > b) return {std::nullopt, "operand_unknown"};
            bounds[s][0] = a;
            bounds[s][1] = b;
        }
        return {Sides{bounds[0][0], bounds[0][1], bounds[1][0], bounds[1][1]}, std::nullopt};
    }

    // -- the context checks ------------------------------------------------

    // The index of the first token of the statement holding token i.
    Index statement_start(Index i) const {
        Index j = i - 1;
        while (j >= 0 && tok(j).text != ";" && tok(j).text != "{" && tok(j).text != "}") --j;
        return j + 1;
    }

    // The words in the head of the block opened by the `{` at index brace.
    const Words& head_words(Index brace) const {
        auto found = head_words_.find(brace);
        if (found != head_words_.end()) return found->second;
        Words words;
        Index j = brace - 1;
        while (j >= 0) {
            const Tok& t = tok(j);
            if (t.text == ";" || t.text == "{") break;
            if (t.text == "}") {
                // A braced member initializer (`a_{1}, b_(2) {`) belongs to the
                // head; any other `}` ends the previous block.
                const std::string nxt = j + 1 < size() ? tok(j + 1).text : "";
                if (nxt != "," && nxt != "{" && nxt != ")") break;
                int level = 0;
                while (j >= 0) {
                    if (tok(j).text == "}") {
                        ++level;
                    } else if (tok(j).text == "{") {
                        --level;
                        if (level == 0) break;
                    }
                    --j;
                }
            } else if (t.kind == TokKind::Word) {
                words.insert(t.text);
            }
            --j;
        }
        return head_words_.emplace(brace, std::move(words)).first->second;
    }

    // A reason the spot at token i, in the expression starting at token
    // first, needs a constant; or nothing.
    std::optional<std::string> context_skip(Index i, Index first) const {
        const Index s = statement_start(i);
        Words prefix_words;
        bool prefix_assigns = false;
        for (Index j = s; j < i; ++j) {
            if (tok(j).kind == TokKind::Word) prefix_words.insert(tok(j).text);
            if (tok(j).text == "=") prefix_assigns = true;
        }
        for (const std::string& k : kStatementKeywords)
            if (prefix_words.count(k)) return k;
        Index b = block_[static_cast<size_t>(i)];
        const Index innermost = b;
        while (b >= 0) {
            const Words& words = head_words(b);
            for (const std::string& k : kBlockKeywords)
                if (words.count(k)) return k;
            b = block_parent_.at(b);
        }
        if (prefix_words.count("const") && prefix_assigns) return "const_init";
        // Unclosed `[` openers in the statement before the spot: array sizes?
        std::vector<Index> stack;
        for (Index j = s; j < i; ++j) {
            const std::string& x = tok(j).text;
            if (x == "(" || x == "[")
                stack.push_back(j);
            else if ((x == ")" || x == "]") && !stack.empty())
                stack.pop_back();
        }
        for (const Index j : stack)
            if (tok(j).text == "[" && declares_array(j)) return "array_size";
        if (first > 0 && tok(first - 1).text == ":" && innermost >= 0) {
            const Words& words = head_words(innermost);
            const bool record = words.count("struct") || words.count("class") || words.count("union");
            if (record && block_[static_cast<size_t>(first - 1)] == innermost) return "bit_field";
        }
        return std::nullopt;
    }

    // Whether the `[` at index j follows `type name`, as an array declaration
    // does.
    bool declares_array(Index j) const {
        Index k = j - 1;
        while (k >= 0 && tok(k).text == "]") {
            int level = 0;
            while (k >= 0) {
                if (tok(k).text == "]") {
                    ++level;
                } else if (tok(k).text == "[") {
                    --level;
                    if (level == 0) break;
                }
                --k;
            }
            --k;
        }
        if (k < 0 || tok(k).kind != TokKind::Word) return false;
        --k;
        if (k >= 0 && (tok(k).text == "*" || tok(k).text == "&" || tok(k).text == "&&")) --k;
        return k >= 0 && tok(k).kind == TokKind::Word && !kNotAType.count(tok(k).text);
    }

    // -- the kinds ---------------------------------------------------------

    struct Candidate {
        Index index;
        std::string kind;
        std::optional<std::string> skip;  // a skip known from the token alone
    };

    // Each token a kind matches, in file order.
    std::vector<Candidate> candidates() const {
        std::vector<Candidate> out;
        for (Index i = 0; i < size(); ++i) {
            const Tok& t = tok(i);
            const bool punct = t.kind == TokKind::Punct;
            const bool named = i > 0 && tok(i - 1).text == "operator";
            const Tok* prev = i > 0 ? &tok(i - 1) : nullptr;
            const Tok* next = i + 1 < size() ? &tok(i + 1) : nullptr;
            if (punct && named && (kind_matches("compare", t.text) || kind_matches("and_or", t.text) ||
                                   kind_matches("drop_not", t.text))) {
                const std::string k = kind_matches("compare", t.text)  ? "compare"
                                      : kind_matches("and_or", t.text) ? "and_or"
                                                                       : "drop_not";
                out.push_back({i, k, "operator_name"});
            } else if (punct && kind_matches("compare", t.text)) {
                const bool angle = kAngle.count(t.text) != 0;
                out.push_back({i, "compare",
                               angle && !spaced(t) ? std::optional<std::string>("template_bracket") : std::nullopt});
            } else if (punct && kind_matches("and_or", t.text)) {
                out.push_back(
                    {i, "and_or", spaced(t) ? std::nullopt : std::optional<std::string>("unspaced_and_or")});
            } else if (punct && kind_matches("drop_not", t.text)) {
                out.push_back({i, "drop_not", std::nullopt});
            } else if (punct && kind_matches("plus_one", t.text) && next && next->kind == TokKind::Num &&
                       next->text == kPlusOneOperand && prev &&
                       (prev->kind == TokKind::Word || prev->kind == TokKind::Num || prev->text == ")" ||
                        prev->text == "]") &&
                       prev->text != "return" && prev->text != "case") {
                out.push_back({i, "plus_one", std::nullopt});
            } else if (t.kind == TokKind::Word && kind_matches("return_bool", t.text) && prev && next &&
                       prev->text == "return" && next->text == ";") {
                out.push_back({i, "return_bool", std::nullopt});
            }
        }
        return out;
    }

private:
    std::string view_;
    std::vector<Tok> toks_;
    std::vector<Index> block_;  // for each token, the innermost unclosed `{` before it, or -1
    std::map<Index, Index> block_parent_;
    mutable std::map<Index, Words> head_words_;
};

int line_of(const std::string& text, size_t offset) {
    return static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(offset), '\n')) + 1;
}

}  // namespace

const std::vector<BugKind>& kinds() {
    // drop_not writes `(bool)` in place of `!`, not nothing, so the expression
    // keeps its type: `!ptr` is a bool and `ptr` is not, and the two sides of
    // HYDRA_MUT must have one type. A cast binds like `!`, so nothing regroups.
    static const std::vector<BugKind> k = {
        {"compare", "flip a comparison",
         {{"<", "<="}, {"<=", "<"}, {">", ">="}, {">=", ">"}, {"==", "!="}, {"!=", "=="}}},
        {"and_or", "swap and and or", {{"&&", "||"}, {"||", "&&"}}},
        {"drop_not", "drop a not", {{"!", "(bool)"}}},
        {"plus_one", "a binary + 1 becomes - 1", {{"+", "-"}}},
        {"return_bool", "flip a returned true or false", {{"true", "false"}, {"false", "true"}}},
    };
    return k;
}

const std::vector<std::pair<std::string, std::string>>& skip_reasons() {
    static const std::vector<std::pair<std::string, std::string>> r = {
        {"preprocessor", "on a preprocessor line, or its expression spans one"},
        {"operator_name", "the name of an overloaded operator, as in operator=="},
        {"template_bracket", "a < or > without a space on both sides, likely a template bracket"},
        {"unspaced_and_or", "&& or || without a space on both sides, likely a reference declarator"},
        {"brace", "a brace inside or right beside the expression (a lambda or a braced initializer)"},
        {"case", "in a case label, which needs a constant"},
        {"template", "inside a template, which may need a constant"},
        {"constexpr", "inside constexpr code, which needs a constant"},
        {"consteval", "inside consteval code, which needs a constant"},
        {"static_assert", "inside a static_assert, which needs a constant"},
        {"requires", "inside a requires clause, which needs a constant"},
        {"noexcept", "inside a noexcept condition, which needs a constant"},
        {"enum", "inside an enum, whose values need a constant"},
        {"array_size", "in an array size, which needs a constant"},
        {"const_init", "in the initializer of a const, which may be used as a constant"},
        {"bit_field", "in a bit-field width, which needs a constant"},
        {"no_bound", "the walk reached the start or end of the file without a bound"},
        {"operand_unknown", "a comparison's side holds a token the operand walk cannot place, or comes out empty"},
        {"chained_compare", "a comparison of the same level sits to its left, so its left side is itself a comparison"},
    };
    return r;
}

bool reads_as_cpp(const std::string& path) {
    const auto lang = codelex::language_of_extension(std::filesystem::u8path(path).extension().string());
    return lang && *lang == codelex::Lang::Cpp;
}

std::vector<Spot> spots_in(const std::string& text) {
    const File f(text);
    std::vector<Spot> spots;
    for (const File::Candidate& c : f.candidates()) {
        const Tok& t = f.tok(c.index);
        std::optional<std::string> reason = c.skip;
        Index first = -1;
        Index last = -1;
        if (t.pp) reason = "preprocessor";
        if (!reason) std::tie(first, reason) = f.walk_left(c.index);
        if (!reason) std::tie(last, reason) = f.walk_right(c.index);
        if (!reason && first > c.index) reason = "no_bound";  // the spot itself would be the bound
        if (!reason) reason = f.context_skip(c.index, first);
        std::optional<File::Sides> sides;
        if (!reason && c.kind == "compare") std::tie(sides, reason) = f.operands(c.index, first, last);

        Spot s;
        s.number = static_cast<int>(spots.size()) + 1;
        s.line = line_of(text, t.start);
        s.offset = t.start;
        s.length = t.end - t.start;
        s.kind = c.kind;
        s.original = text.substr(t.start, t.end - t.start);
        s.replacement = swapped(c.kind, t.text);
        s.change = "`" + s.original + "` becomes `" + s.replacement + "`";
        s.skip = reason;
        if (!reason) {
            s.expr_start = f.tok(first).start;
            s.expr_end = f.tok(last).end;
            if (sides) {
                s.lhs_start = f.tok(sides->lhs_first).start;
                s.lhs_end = f.tok(sides->lhs_last).end;
                s.rhs_start = f.tok(sides->rhs_first).start;
                s.rhs_end = f.tok(sides->rhs_last).end;
            }
        }
        spots.push_back(std::move(s));
    }
    return spots;
}

std::vector<Spot> find_spots(const std::string& utf8_path) {
    if (!reads_as_cpp(utf8_path)) throw FindError("find: reads C++ files only, not " + utf8_path);
    std::string text;
    try {
        text = hydra::read_file_text(utf8_path);
    } catch (const std::exception& e) {
        throw FindError("find: cannot read " + utf8_path + ": " + e.what());
    }
    return spots_in(text);
}

size_t char_offset(const std::string& text, size_t byte_offset) {
    size_t n = 0;
    const size_t end = std::min(byte_offset, text.size());
    for (size_t i = 0; i < end; ++i)
        if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) ++n;  // not a UTF-8 continuation byte
    return n;
}

}  // namespace mutate
