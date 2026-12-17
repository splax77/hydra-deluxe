// Library search: folding, the query language, the matcher and the highlight
// spans. library_query.h describes the rules. Rich-text tags are stripped by
// strip_rich_tags in parse/song.cpp.

#include "app/library_query.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>

#include "app/config.h"     // GameMode, game_rules
#include "app/display_format.h"  // star_count_text
#include "core/game_rules.h"     // GameRules::star_icons, has_gold_stars
#include "core/model.h"    // timing_within_limit, timing_reaches_floor, has_early_fill
#include "core/strutil.h"  // lower_ascii, is_ascii_space, equals_ci, starts_with_ci
#include "core/winstr.h"   // wide_to_utf8

namespace hydra::app {

namespace {

constexpr size_t npos = std::string_view::npos;

// The word stars: takes for the gold tier, in a game that has one.
constexpr std::string_view kGoldStarsValue = "gold";

// The stars filter's bad-value sentence, its top built from the game's star
// icons so the message and the range check below read the same number.
std::string stars_error(const GameRules& game) {
    std::string out = "stars: needs a number from 0 to " + std::to_string(game.star_icons);
    if (has_gold_stars(game)) out.append(", or ").append(kGoldStarsValue);
    return out;
}
// The squeeze filter's bad-number sentence, naming the operator typed.
std::string squeeze_number_error(std::string_view op) {
    const std::string o(op);
    return "squeeze" + o + " needs a number of milliseconds, like squeeze" + o + "20";
}
constexpr const char* kSqueezeOperatorError =
    "squeeze takes <=, <, >= or >, like squeeze<=20";

// ---- the characters the fold changes ------------------------------------------

// A run of code points, first to last, both included.
struct FoldRun {
    unsigned first, last;
    constexpr bool holds(unsigned cp) const { return cp >= first && cp <= last; }
};

// The three runs of characters the fold changes one for one. fold_into reads
// kLatin and kFullWidth; ASCII letters it lowers with strutil's lower_ascii,
// so kAsciiUpper is only the run search_fold_table tries, and the table keeps
// a character only when fold_for_search really changes it. The fold's only
// other change is whitespace, which becomes one space; the report pages split
// a query on whitespace instead of looking it up.
constexpr FoldRun kAsciiUpper{'A', 'Z'};       // lower-cased (lower_ascii)
constexpr FoldRun kLatin{0x00C0, 0x017F};      // Latin-1 letters and Latin Extended-A, to ASCII
constexpr FoldRun kFullWidth{0xFF01, 0xFF5E};  // full-width ASCII, to its ASCII twin, lower-cased
constexpr FoldRun kFoldRuns[] = {kAsciiUpper, kLatin, kFullWidth};

// search_fold_table writes each character from one UTF-16 unit, so every run
// sits below U+10000 and clear of the surrogate halves.
constexpr bool one_utf16_unit(FoldRun run) {
    return run.last <= 0xFFFF && (run.last < 0xD800 || run.first > 0xDFFF);
}
static_assert(one_utf16_unit(kAsciiUpper) && one_utf16_unit(kLatin) &&
              one_utf16_unit(kFullWidth));

// ---- bytes -----------------------------------------------------------------

// The byte at s[i], or 0 past the end. 0 is never a continuation byte, so a
// cut-off sequence simply fails to match.
unsigned char byte_at(std::string_view s, size_t i) {
    return i < s.size() ? static_cast<unsigned char>(s[i]) : 0;
}

bool is_continuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

// How many bytes the UTF-8 character that starts with `lead` holds: 2, 3 or
// 4, or 0 when `lead` cannot start a character of two or more bytes (ASCII,
// a continuation byte, or a byte UTF-8 never uses as a lead).
size_t utf8_length(unsigned char lead) {
    if (lead >= 0xC2 && lead <= 0xDF) return 2;
    if (lead >= 0xE0 && lead <= 0xEF) return 3;
    if (lead >= 0xF0 && lead <= 0xF4) return 4;
    return 0;
}

// ---- folding ---------------------------------------------------------------

// ASCII for each character of kLatin, U+00C0..U+017F, in order. nullptr keeps
// the character (the two signs × and ÷).
constexpr const char* kLatinAscii[] = {
    "a", "a", "a", "a", "a", "a", "ae", "c",     // C0  À Á Â Ã Ä Å Æ Ç
    "e", "e", "e", "e", "i", "i", "i",  "i",     // C8  È É Ê Ë Ì Í Î Ï
    "d", "n", "o", "o", "o", "o", "o",  nullptr, // D0  Ð Ñ Ò Ó Ô Õ Ö ×
    "o", "u", "u", "u", "u", "y", "th", "ss",    // D8  Ø Ù Ú Û Ü Ý Þ ß
    "a", "a", "a", "a", "a", "a", "ae", "c",     // E0  à á â ã ä å æ ç
    "e", "e", "e", "e", "i", "i", "i",  "i",     // E8  è é ê ë ì í î ï
    "d", "n", "o", "o", "o", "o", "o",  nullptr, // F0  ð ñ ò ó ô õ ö ÷
    "o", "u", "u", "u", "u", "y", "th", "y",     // F8  ø ù ú û ü ý þ ÿ
    // Latin Extended-A. Every entry from here on is a letter.
    "a", "a", "a",  "a",  "a", "a", "c", "c",  // 0100  Ā ā Ă ă Ą ą Ć ć
    "c", "c", "c",  "c",  "c", "c", "d", "d",  // 0108  Ĉ ĉ Ċ ċ Č č Ď ď
    "d", "d", "e",  "e",  "e", "e", "e", "e",  // 0110  Đ đ Ē ē Ĕ ĕ Ė ė
    "e", "e", "e",  "e",  "g", "g", "g", "g",  // 0118  Ę ę Ě ě Ĝ ĝ Ğ ğ
    "g", "g", "g",  "g",  "h", "h", "h", "h",  // 0120  Ġ ġ Ģ ģ Ĥ ĥ Ħ ħ
    "i", "i", "i",  "i",  "i", "i", "i", "i",  // 0128  Ĩ ĩ Ī ī Ĭ ĭ Į į
    "i", "i", "ij", "ij", "j", "j", "k", "k",  // 0130  İ ı Ĳ ĳ Ĵ ĵ Ķ ķ
    "k", "l", "l",  "l",  "l", "l", "l", "l",  // 0138  ĸ Ĺ ĺ Ļ ļ Ľ ľ Ŀ
    "l", "l", "l",  "n",  "n", "n", "n", "n",  // 0140  ŀ Ł ł Ń ń Ņ ņ Ň
    "n", "n", "n",  "n",  "o", "o", "o", "o",  // 0148  ň ŉ Ŋ ŋ Ō ō Ŏ ŏ
    "o", "o", "oe", "oe", "r", "r", "r", "r",  // 0150  Ő ő Œ œ Ŕ ŕ Ŗ ŗ
    "r", "r", "s",  "s",  "s", "s", "s", "s",  // 0158  Ř ř Ś ś Ŝ ŝ Ş ş
    "s", "s", "t",  "t",  "t", "t", "t", "t",  // 0160  Š š Ţ ţ Ť ť Ŧ ŧ
    "u", "u", "u",  "u",  "u", "u", "u", "u",  // 0168  Ũ ũ Ū ū Ŭ ŭ Ů ů
    "u", "u", "u",  "u",  "w", "w", "y", "y",  // 0170  Ű ű Ų ų Ŵ ŵ Ŷ ŷ
    "y", "z", "z",  "z",  "z", "z", "z", "s",  // 0178  Ÿ Ź ź Ż ż Ž ž ſ
};
static_assert(std::size(kLatinAscii) == kLatin.last - kLatin.first + 1,
              "one entry per character of kLatin");

// The shown-text bytes one folded byte came from: the whole character, or the
// whole whitespace run, that produced it.
struct SourceRange {
    size_t begin = 0;
    size_t end = 0;
};

// Folds `text` into `out`. When `map` is given, it gets one entry per byte of
// `out`, so a match in the folded text can be traced back to the shown text.
void fold_into(std::string_view text, std::string& out, std::vector<SourceRange>* map) {
    out.clear();
    out.reserve(text.size());
    if (map) {
        map->clear();
        map->reserve(text.size());
    }
    auto emit = [&](std::string_view piece, size_t begin, size_t end) {
        out.append(piece);
        if (map)
            for (size_t k = 0; k < piece.size(); ++k) map->push_back(SourceRange{begin, end});
    };

    bool in_space = false;
    size_t i = 0;
    while (i < text.size()) {
        // With no map to fill, a run of plain ASCII bytes takes only the
        // whitespace and ASCII steps below, without the look-ahead the other
        // characters need. The output is the same, byte for byte (the tests
        // compare it with traced_fold_for_search).
        if (!map) {
            while (i < text.size() && static_cast<unsigned char>(text[i]) < 0x80) {
                const char c = text[i++];
                if (is_ascii_space(c)) {
                    if (!in_space) out.push_back(' ');
                    in_space = true;
                } else {
                    out.push_back(lower_ascii(c));
                    in_space = false;
                }
            }
            if (i == text.size()) break;
        }

        const unsigned char c0 = byte_at(text, i);
        const unsigned char c1 = byte_at(text, i + 1);
        const unsigned char c2 = byte_at(text, i + 2);

        // Whitespace: ASCII, the no-break space (C2 A0) and the ideographic
        // space (E3 80 80). A run of any mix becomes one space.
        size_t space_len = 0;
        if (is_ascii_space(static_cast<char>(c0))) space_len = 1;
        else if (c0 == 0xC2 && c1 == 0xA0) space_len = 2;
        else if (c0 == 0xE3 && c1 == 0x80 && c2 == 0x80) space_len = 3;
        if (space_len > 0) {
            if (!in_space) emit(" ", i, i + space_len);
            else if (map) map->back().end = i + space_len;
            in_space = true;
            i += space_len;
            continue;
        }
        in_space = false;

        if (c0 < 0x80) {
            const char lower = lower_ascii(static_cast<char>(c0));
            emit(std::string_view(&lower, 1), i, i + 1);
            i += 1;
            continue;
        }

        const size_t lead_len = utf8_length(c0);

        // A two-byte character in kLatin becomes its ASCII letters.
        if (lead_len == 2 && is_continuation(c1)) {
            const unsigned cp = ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
            if (kLatin.holds(cp)) {
                const char* ascii = kLatinAscii[cp - kLatin.first];
                if (ascii) emit(ascii, i, i + 2);
                else emit(text.substr(i, 2), i, i + 2);
                i += 2;
                continue;
            }
        }

        // A three-byte character in kFullWidth becomes its ASCII twin, which
        // sits as far below '!' as the run's first character does.
        if (lead_len == 3 && is_continuation(c1) && is_continuation(c2)) {
            const unsigned cp = ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
            if (kFullWidth.holds(cp)) {
                const char lower =
                    lower_ascii(static_cast<char>(cp - (kFullWidth.first - '!')));
                emit(std::string_view(&lower, 1), i, i + 3);
                i += 3;
                continue;
            }
        }

        // Anything else is kept: the whole character when the bytes form a
        // well-shaped UTF-8 sequence, otherwise this one byte as it is.
        size_t len = lead_len > 0 ? lead_len : 1;
        for (size_t k = 1; k < len; ++k)
            if (!is_continuation(byte_at(text, i + k))) len = 1;
        emit(text.substr(i, len), i, i + len);
        i += len;
    }
}

// ---- parsing ---------------------------------------------------------------

std::optional<QueryField> field_named(std::string_view key) {
    if (equals_ci(key, "title")) return QueryField::Title;
    if (equals_ci(key, "artist")) return QueryField::Artist;
    if (equals_ci(key, "album")) return QueryField::Album;
    if (equals_ci(key, "charter")) return QueryField::Charter;
    if (equals_ci(key, "folder")) return QueryField::Folder;
    return std::nullopt;
}

// Reads the quoted run that opens at text[i] and moves i past its closing
// quote. A quote that is never closed runs to the end of the text.
std::string_view read_quoted(std::string_view text, size_t& i) {
    const size_t start = i + 1;
    const size_t close = text.find('"', start);
    const size_t end = close == npos ? text.size() : close;
    i = close == npos ? text.size() : close + 1;
    return text.substr(start, end - start);
}

void add_term(LibraryQuery& q, QueryField field, std::string_view raw, bool phrase) {
    std::string folded = fold_for_search(raw);
    if (!folded.empty() && folded.front() == ' ') folded.erase(0, 1);
    if (!folded.empty() && folded.back() == ' ') folded.pop_back();
    if (folded.empty()) return;
    q.terms.push_back(QueryTerm{field, std::move(folded), phrase});
}

void add_error(LibraryQuery& q, std::string message) {
    if (std::find(q.errors.begin(), q.errors.end(), message) == q.errors.end())
        q.errors.push_back(std::move(message));
}

void parse_stars(LibraryQuery& q, std::string_view value) {
    const GameRules& game = *q.game;
    if (has_gold_stars(game) && equals_ci(value, kGoldStarsValue)) {
        q.stars = game.star_count;
        return;
    }
    int n = -1;
    const char* first = value.data();
    const char* last = value.data() + value.size();
    const auto [end, ec] = std::from_chars(first, last, n);
    if (value.empty() || ec != std::errc{} || end != last || n < 0 || n > game.star_icons) {
        add_error(q, stars_error(game));
        return;
    }
    q.stars = n;
}

// The characters that can make up a squeeze operator. A word that is
// "squeeze" followed by a run of these is a squeeze filter, good or bad.
constexpr std::string_view kSqueezeWord = "squeeze";
constexpr std::string_view kSqueezeOperatorChars = "<>=:";

// Reads squeeze<op><value>, where `op` is the whole run of operator
// characters after "squeeze". <= and < set the limit, >= and > the floor;
// any other run is an unknown operator.
void parse_squeeze(LibraryQuery& q, std::string_view op, std::string_view value) {
    const bool is_max = op == "<=" || op == "<";
    const bool is_min = op == ">=" || op == ">";
    if (!is_max && !is_min) {
        add_error(q, kSqueezeOperatorError);
        return;
    }
    double ms = 0.0;
    const char* first = value.data();
    const char* last = value.data() + value.size();
    const auto [end, ec] = std::from_chars(first, last, ms);
    if (value.empty() || ec != std::errc{} || end != last || !std::isfinite(ms)) {
        add_error(q, squeeze_number_error(op));
        return;
    }
    if (is_max) {
        q.squeeze_max_ms = ms;
        q.squeeze_max_strict = op == "<";
    } else {
        q.squeeze_min_ms = ms;
        q.squeeze_min_strict = op == ">";
    }
}

// ---- matching --------------------------------------------------------------

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

// A term matches when any column it applies to holds its folded text.
bool term_matches(const QueryTerm& term, const SearchableRow& row) {
    const struct {
        QueryField column;
        const std::string& text;
    } columns[] = {{QueryField::Title, row.title},
                   {QueryField::Artist, row.artist},
                   {QueryField::Album, row.album},
                   {QueryField::Charter, row.charter},
                   {QueryField::Folder, row.folder}};
    for (const auto& c : columns)
        if (term_applies_to(term.field, c.column) && contains(c.text, term.folded))
            return true;
    return false;
}

}  // namespace

bool term_applies_to(QueryField term_field, QueryField column) {
    return term_field == QueryField::Any || term_field == column;
}

std::string fold_for_search(std::string_view text) {
    std::string out;
    fold_into(text, out, nullptr);
    return out;
}

std::string traced_fold_for_search(std::string_view text) {
    std::string out;
    std::vector<SourceRange> map;
    fold_into(text, out, &map);
    return out;
}

std::vector<FoldEntry> search_fold_table() {
    // Every character of the fold's three runs, kept when the fold changes
    // it. Whitespace is left to the page, which splits the query on it.
    std::vector<FoldEntry> table;
    for (const FoldRun& run : kFoldRuns) {
        for (unsigned cp = run.first; cp <= run.last; ++cp) {
            std::string from = wide_to_utf8(std::wstring(1, static_cast<wchar_t>(cp)));
            std::string to = fold_for_search(from);
            if (to != from) table.push_back(FoldEntry{std::move(from), std::move(to)});
        }
    }
    return table;
}

bool LibraryQuery::empty() const {
    return terms.empty() && !stars && !squeeze_max_ms && !squeeze_min_ms;
}

LibraryQuery parse_library_query(std::string_view text, const GameRules& game) {
    LibraryQuery q;
    q.game = &game;
    size_t i = 0;
    while (i < text.size()) {
        if (is_ascii_space(text[i])) {
            ++i;
            continue;
        }
        if (text[i] == '"') {
            add_term(q, QueryField::Any, read_quoted(text, i), true);
            continue;
        }

        // A word runs to the next space or quote.
        size_t end = i;
        while (end < text.size() && text[end] != '"' &&
               !is_ascii_space(text[end]))
            ++end;
        const std::string_view word = text.substr(i, end - i);
        i = end;

        // squeeze directly followed by an operator character is a squeeze
        // filter; plain "squeeze" and "squeezed" stay words.
        if (starts_with_ci(word, kSqueezeWord) && word.size() > kSqueezeWord.size() &&
            kSqueezeOperatorChars.find(word[kSqueezeWord.size()]) != npos) {
            const std::string_view rest = word.substr(kSqueezeWord.size());
            const size_t op_end = std::min(rest.find_first_not_of(kSqueezeOperatorChars), rest.size());
            parse_squeeze(q, rest.substr(0, op_end), rest.substr(op_end));
            continue;
        }

        const size_t colon = word.find(':');
        if (colon != npos) {
            const std::string_view key = word.substr(0, colon);
            const std::string_view value = word.substr(colon + 1);
            // field:"a phrase": the quote ended the word right after the colon.
            const bool quoted = value.empty() && i < text.size() && text[i] == '"';
            if (equals_ci(key, "stars")) {
                parse_stars(q, quoted ? read_quoted(text, i) : value);
                continue;
            }
            if (const std::optional<QueryField> field = field_named(key)) {
                add_term(q, *field, quoted ? read_quoted(text, i) : value, quoted);
                continue;
            }
        }
        add_term(q, QueryField::Any, word, false);
    }
    return q;
}

SearchableRow make_searchable(std::string_view title, std::string_view artist,
                              std::string_view charter, std::string_view folder,
                              std::string_view album, StrippedRow& stripped) {
    // One field: its stored text with the tags stripped, kept in `kept`, then folded.
    auto fold_stripped = [](std::string_view stored, std::string& kept) {
        kept = strip_rich_tags(stored);
        return fold_for_search(kept);
    };
    SearchableRow row;
    row.title = fold_stripped(title, stripped.title);
    row.artist = fold_stripped(artist, stripped.artist);
    row.album = fold_stripped(album, stripped.album);
    row.charter = fold_stripped(charter, stripped.charter);
    row.folder = fold_stripped(folder, stripped.folder);
    return row;
}

SearchableRow make_searchable(std::string_view title, std::string_view artist,
                              std::string_view charter, std::string_view folder,
                              std::string_view album) {
    StrippedRow stripped;
    return make_searchable(title, artist, charter, folder, album, stripped);
}

std::string search_field(std::string_view song, std::string_view artist,
                         std::string_view charter, std::string_view path) {
    const SearchableRow row = make_searchable(song, artist, charter, path, {});
    std::string out;
    for (const std::string* field : {&row.title, &row.artist, &row.charter, &row.folder}) {
        if (field->empty()) continue;
        if (!out.empty()) out.push_back(' ');
        out += *field;
    }
    return out;
}

bool query_matches(const LibraryQuery& q, const SearchableRow& row, const RowFacts& facts) {
    if (q.stars || q.squeeze_max_ms || q.squeeze_min_ms) {
        if (!facts.stars) return false;  // a row with no facts matches no filter (facts_of)
        if (q.stars && *facts.stars != *q.stars) return false;
        // A path that needs no timing (an empty Path::difficulty) passes any limit
        // and reaches no floor: it has nothing to squeeze.
        if (q.squeeze_max_ms && facts.hardest_ms) {
            const bool below =
                q.squeeze_max_strict
                    ? !timing_reaches_floor(*facts.hardest_ms, *q.squeeze_max_ms)
                    : timing_within_limit(*facts.hardest_ms, *q.squeeze_max_ms);
            if (!below) return false;
        }
        if (q.squeeze_min_ms) {
            if (!facts.hardest_ms) return false;
            const bool above =
                q.squeeze_min_strict
                    ? !timing_within_limit(*facts.hardest_ms, *q.squeeze_min_ms)
                    : timing_reaches_floor(*facts.hardest_ms, *q.squeeze_min_ms);
            if (!above) return false;
        }
    }
    for (const QueryTerm& term : q.terms)
        if (!term_matches(term, row)) return false;
    return true;
}

std::vector<MatchSpan> match_spans(const LibraryQuery& q, QueryField field,
                                   std::string_view display_text) {
    std::vector<MatchSpan> spans;
    if (q.terms.empty() || display_text.empty()) return spans;

    std::string folded;
    std::vector<SourceRange> source;
    fold_into(display_text, folded, &source);
    for (const QueryTerm& term : q.terms) {
        if (term.folded.empty()) continue;
        if (!term_applies_to(term.field, field)) continue;
        for (size_t at = folded.find(term.folded); at != std::string::npos;
             at = folded.find(term.folded, at + 1))
            spans.push_back(
                MatchSpan{source[at].begin, source[at + term.folded.size() - 1].end});
    }

    std::sort(spans.begin(), spans.end(), [](const MatchSpan& a, const MatchSpan& b) {
        return a.begin != b.begin ? a.begin < b.begin : a.end < b.end;
    });
    std::vector<MatchSpan> merged;
    for (const MatchSpan& span : spans) {
        if (!merged.empty() && span.begin <= merged.back().end)
            merged.back().end = std::max(merged.back().end, span.end);
        else
            merged.push_back(span);
    }
    return merged;
}

namespace {

// The stars: tip's example, which asks for the game's highest star count.
std::string top_stars_example(const GameRules& game) {
    const std::string key = "stars:";
    if (has_gold_stars(game)) return key + std::string(kGoldStarsValue);
    return key + std::to_string(game.star_icons);
}

// What that example does. A game with a gold tier also gets an example with a
// number, since its own example shows none.
std::string top_stars_meaning(const GameRules& game) {
    const std::string exactly = "exactly " + star_count_text(game.star_icons, game) + ".";
    if (!has_gold_stars(game)) return "Songs whose best path earns " + exactly;
    return "Songs whose best path earns " + star_count_text(game.star_count, game) + ". stars:" +
           std::to_string(game.star_icons) + " finds songs whose best path earns " + exactly;
}

// One game's search tips. The two squeeze meanings name what the squeeze
// filters read: the hardest squeeze, and the hardest required early fill in a
// game that has early fills (has_early_fill, core/model.h). The meanings are
// built in place and the object never moves, so the views stay valid.
class GameSearchTips {
public:
    explicit GameSearchTips(const GameRules& game)
        : game_(&game),
          stars_example_(top_stars_example(game)),
          stars_meaning_(top_stars_meaning(game)),
          timing_(has_early_fill(game) ? "hardest squeeze or required early fill"
                                       : "hardest squeeze"),
          at_most_("Songs whose best path's " + timing_ +
                   " is 20 ms or less. A path that needs no timing counts too. squeeze<20 leaves "
                   "out exactly 20 ms."),
          more_than_("Songs whose best path's " + timing_ +
                     " is more than 20 ms. squeeze>=20 also keeps exactly 20 ms. A path that "
                     "needs no timing never counts."),
          tips_{
              {"title:actors", "Songs with this word in the title."},
              {"artist:green", "Songs with this word in the artist."},
              {"album:dookie", "Songs with this word in the album."},
              {"charter:boo", "Songs with this word in the charter."},
              {"folder:ib24", "Songs with this word in the folder."},
              {"\"tier 4\"",
               "Songs with these words side by side, in this order. With no key it looks "
               "wherever a plain word does. A key takes quotes too: artist:\"green day\" finds "
               "Burnout."},
              {stars_example_, stars_meaning_},
              {"squeeze<=20", at_most_},
              {"squeeze>20", more_than_},
          } {}
    GameSearchTips(const GameSearchTips&) = delete;
    GameSearchTips& operator=(const GameSearchTips&) = delete;

    const GameRules* game() const { return game_; }
    const std::vector<SearchTip>& tips() const { return tips_; }

private:
    const GameRules* game_;
    std::string stars_example_;
    std::string stars_meaning_;
    std::string timing_;
    std::string at_most_;
    std::string more_than_;
    std::vector<SearchTip> tips_;
};

// The tips for a game under `rules`, one list per rules table.
const std::vector<SearchTip>& tips_for(const GameRules& rules) {
    static const GameSearchTips lists[] = {GameSearchTips(kCloneHeroRules),
                                           GameSearchTips(kStageTourRules)};
    for (const GameSearchTips& list : lists)
        if (list.game() == &rules) return list.tips();
    throw std::logic_error("no search tips for this game's rules");
}

}  // namespace

// The tests parse every example.
// The meanings say what query_matches does with each key.
const std::vector<SearchTip>& search_tips(GameMode game) { return tips_for(game_rules(game)); }

const std::vector<SearchTip>& search_tips() { return tips_for(kCloneHeroRules); }

std::string_view search_tips_note() {
    return "stars: and squeeze filters only match songs with a current result. A song that isn't "
           "analyzed yet, whose result is out of date, or that Hydra can't analyze never "
           "matches them.";
}

}  // namespace hydra::app
