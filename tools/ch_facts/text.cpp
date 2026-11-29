#include "text.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "core/strutil.h"
#include "core/winstr.h"

namespace ch_facts {

bool is_readable(std::string_view name) {
    for (unsigned char c : name)
        if (c >= 0x80) return false;
    return true;
}

namespace {

// Python's str.splitlines() boundaries other than \n: \v, \f, \x1c, \x1d,
// \x1e, U+0085, U+2028 and U+2029. Returns the byte length of the boundary
// at `i`, or 0.
size_t line_boundary(std::string_view s, size_t i) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == '\n' || c == '\v' || c == '\f' || c == 0x1c || c == 0x1d || c == 0x1e) return 1;
    if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x85) return 2;
    if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80) {
        unsigned char d = static_cast<unsigned char>(s[i + 2]);
        if (d == 0xA8 || d == 0xA9) return 3;
    }
    return 0;
}

bool is_space_codepoint(uint32_t cp) {
    if (cp == ' ' || (cp >= 0x09 && cp <= 0x0d) || (cp >= 0x1c && cp <= 0x1f)) return true;
    if (cp == 0x85 || cp == 0xa0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200a)) return true;
    return cp == 0x2028 || cp == 0x2029 || cp == 0x202f || cp == 0x205f || cp == 0x3000;
}

size_t utf8_length(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;
}

uint32_t decode_at(std::string_view s, size_t pos, size_t* len) {
    unsigned char lead = static_cast<unsigned char>(s[pos]);
    size_t n = utf8_length(lead);
    if (pos + n > s.size()) n = 1;
    *len = n;
    if (n == 1) return lead;
    uint32_t cp = lead & (0x7F >> n);
    for (size_t k = 1; k < n; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[pos + k]) & 0x3F);
    return cp;
}

}  // namespace

std::string universal_newlines(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out.push_back('\n');
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> lines;
    size_t start = 0;
    size_t i = 0;
    while (i < text.size()) {
        size_t b = line_boundary(text, i);
        if (b) {
            lines.emplace_back(text.substr(start, i - start));
            i += b;
            start = i;
        } else {
            ++i;
        }
    }
    if (start < text.size()) lines.emplace_back(text.substr(start));
    return lines;
}

uint32_t codepoint_at(std::string_view s, size_t pos) {
    size_t len = 0;
    return decode_at(s, pos, &len);
}

uint32_t codepoint_before(std::string_view s, size_t pos) {
    size_t start = pos;
    while (start > 0) {
        --start;
        if ((static_cast<unsigned char>(s[start]) & 0xC0) != 0x80) break;
    }
    return codepoint_at(s, start);
}

std::string_view rstrip(std::string_view s) {
    size_t end = s.size();
    while (end > 0) {
        size_t start = end - 1;
        while (start > 0 && (static_cast<unsigned char>(s[start]) & 0xC0) == 0x80) --start;
        if (!is_space_codepoint(codepoint_at(s, start))) break;
        end = start;
    }
    return s.substr(0, end);
}

std::string_view strip(std::string_view s) {
    size_t begin = 0;
    while (begin < s.size()) {
        size_t len = 0;
        uint32_t cp = decode_at(s, begin, &len);
        if (!is_space_codepoint(cp)) break;
        begin += len;
    }
    return rstrip(s.substr(begin));
}

std::vector<std::string> split_ws(std::string_view s) {
    std::vector<std::string> out;
    size_t i = 0;
    std::string current;
    bool in_word = false;
    while (i < s.size()) {
        size_t len = 0;
        uint32_t cp = decode_at(s, i, &len);
        if (is_space_codepoint(cp)) {
            if (in_word) out.push_back(current);
            current.clear();
            in_word = false;
        } else {
            current.append(s.substr(i, len));
            in_word = true;
        }
        i += len;
    }
    if (in_word) out.push_back(current);
    return out;
}

std::vector<std::string> split_on(std::string_view s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == sep) {
            out.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    out.emplace_back(s.substr(start));
    return out;
}

std::string join(const std::vector<std::string>& parts, std::string_view sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out.append(sep);
        out.append(parts[i]);
    }
    return out;
}

bool starts_with(std::string_view s, std::string_view prefix) { return hydra::starts_with(s, prefix); }

bool ends_with(std::string_view s, std::string_view suffix) { return hydra::ends_with(s, suffix); }

bool is_ascii_digit(char c) { return c >= '0' && c <= '9'; }

bool is_hex_digit(char c) {
    return is_ascii_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool is_ident_char(char c) { return is_ident_start(c) || is_ascii_digit(c); }

bool is_identifier(std::string_view s) {
    if (s.empty() || !is_ident_start(s[0])) return false;
    for (char c : s)
        if (!is_ident_char(c)) return false;
    return true;
}

bool is_word_codepoint(uint32_t cp) {
    if (cp < 0x80) return is_ident_char(static_cast<char>(cp));
    if (cp > 0xFFFF) return true;  // outside the BMP: Windows' character table below cannot say
    return IsCharAlphaNumericW(static_cast<wchar_t>(cp)) != 0;
}

std::string hex_upper(uint64_t n) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(n));
    return buf;
}

uint64_t parse_hex(std::string_view digits) {
    if (digits.empty() || digits.size() > 16) throw FactsError("hex number out of range: " + std::string(digits));
    uint64_t v = 0;
    for (char c : digits) {
        if (!is_hex_digit(c)) throw FactsError("not a hex number: " + std::string(digits));
        int d = is_ascii_digit(c) ? c - '0' : (c | 0x20) - 'a' + 10;
        v = (v << 4) | static_cast<uint64_t>(d);
    }
    return v;
}

int64_t parse_dec(std::string_view digits) {
    if (digits.empty() || digits.size() > 18) throw FactsError("number out of range: " + std::string(digits));
    int64_t v = 0;
    for (char c : digits) {
        if (!is_ascii_digit(c)) throw FactsError("not a number: " + std::string(digits));
        v = v * 10 + (c - '0');
    }
    return v;
}

namespace {

// The code points Python's repr() escapes beyond the ASCII control range:
// the C1 controls and the non-ASCII spaces, separators and format marks.
// Python reads this from the Unicode tables; this list covers the classes a
// game string or a dump name can hold.
bool repr_escapes(uint32_t cp) {
    if (cp < 0x20 || cp == 0x7f) return true;
    if (cp >= 0x80 && cp <= 0xa0) return true;
    if (cp == 0xad || cp == 0x1680 || cp == 0x180e || cp == 0xfeff) return true;
    if (cp >= 0x2000 && cp <= 0x200f) return true;
    if (cp >= 0x2028 && cp <= 0x202f) return true;
    if (cp >= 0x205f && cp <= 0x206f) return true;
    if (cp == 0x3000 || (cp >= 0xd800 && cp <= 0xf8ff) || (cp >= 0xfff9 && cp <= 0xfffb)) return true;
    return false;
}

}  // namespace

std::string py_repr(std::string_view s) {
    bool has_single = s.find('\'') != std::string_view::npos;
    bool has_double = s.find('"') != std::string_view::npos;
    char quote = (has_single && !has_double) ? '"' : '\'';
    std::string out(1, quote);
    size_t i = 0;
    while (i < s.size()) {
        size_t len = 0;
        uint32_t cp = decode_at(s, i, &len);
        char buf[16];
        if (cp == static_cast<uint32_t>(quote) || cp == '\\') {
            out.push_back('\\');
            out.push_back(static_cast<char>(cp));
        } else if (cp == '\t') {
            out += "\\t";
        } else if (cp == '\n') {
            out += "\\n";
        } else if (cp == '\r') {
            out += "\\r";
        } else if (repr_escapes(cp)) {
            if (cp < 0x100) std::snprintf(buf, sizeof buf, "\\x%02x", cp);
            else std::snprintf(buf, sizeof buf, "\\u%04x", cp);
            out += buf;
        } else {
            out.append(s.substr(i, len));
        }
        i += len;
    }
    out.push_back(quote);
    return out;
}

std::string read_file(const std::string& path) {
    std::FILE* f = hydra::fopen_utf8(path, L"rb");
    if (!f) throw FactsError("cannot read " + path);
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> closer(f, std::fclose);
    std::string out;
    char buf[1 << 16];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    if (std::ferror(f)) throw FactsError("cannot read " + path);
    return out;
}

void write_file(const std::string& path, std::string_view text) {
    std::FILE* f = hydra::fopen_utf8(path, L"wb");
    if (!f) throw FactsError("cannot write " + path);
    bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = (std::fclose(f) == 0) && ok;
    if (!ok) throw FactsError("cannot write " + path);
}

// Python's repr() of a float: the shortest digits that read back, in Python's
// layout (the listings print each decoded constant this way).
std::string py_float_repr(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x < 0 ? "-inf" : "inf";
    char buf[64];
    auto res = std::to_chars(buf, buf + sizeof buf, x, std::chars_format::scientific);
    std::string sci(buf, res.ptr);
    // sci is [-]d[.ddd]e(+|-)XX, the shortest digits that read back as x.
    bool negative = sci[0] == '-';
    if (negative) sci.erase(0, 1);
    size_t e = sci.find('e');
    std::string mantissa = sci.substr(0, e);
    int exponent = std::stoi(sci.substr(e + 1));
    std::string digits;
    for (char c : mantissa)
        if (c != '.') digits.push_back(c);
    std::string out = negative ? "-" : "";
    if (exponent >= -4 && exponent < 16) {
        int point = exponent + 1;  // digits before the decimal point
        if (point <= 0) {
            out += "0." + std::string(static_cast<size_t>(-point), '0') + digits;
        } else if (static_cast<size_t>(point) >= digits.size()) {
            out += digits + std::string(static_cast<size_t>(point) - digits.size(), '0') + ".0";
        } else {
            out += digits.substr(0, static_cast<size_t>(point)) + "." + digits.substr(static_cast<size_t>(point));
        }
        return out;
    }
    out += digits.substr(0, 1);
    if (digits.size() > 1) out += "." + digits.substr(1);
    char ebuf[16];
    std::snprintf(ebuf, sizeof ebuf, "e%c%02d", exponent < 0 ? '-' : '+', std::abs(exponent));
    return out + ebuf;
}

}  // namespace ch_facts
