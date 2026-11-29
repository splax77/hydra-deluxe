#include "disasm.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>

#include <capstone/capstone.h>

#include "core/winstr.h"
#include "json.hpp"

namespace ch_facts {

namespace {

const char* const kScriptFile = "script.json";

// The listings put the name of a called method in a comment that starts at
// this column, so names line up down the page.
const size_t kCommentColumn = 58;
const size_t kMnemonicWidth = 6;

// An int3 right after one of these ends the listing: it is the padding after
// the method's last instruction. A jmp counts with any operand, the others
// only bare. An int3 after a call is the trap the compiler puts after a call
// that never returns, so the listing goes on; so does one after `ret 0`, as
// the committed listing open34-refute/ctor_6d60.asm shows.
bool ends_before_padding(const std::string& previous) {
    return previous == "ret" || previous == "jmp" || previous == "int3";
}

uint32_t u32_at(const std::string& d, uint64_t off, const std::string& path) {
    if (off + 4 > d.size()) throw FactsError(path + " is cut short");
    uint32_t v;
    std::memcpy(&v, d.data() + off, 4);
    return v;
}

uint64_t u64_at(const std::string& d, uint64_t off, const std::string& path) {
    if (off + 8 > d.size()) throw FactsError(path + " is cut short");
    uint64_t v;
    std::memcpy(&v, d.data() + off, 8);
    return v;
}

std::string pad_right(std::string s, size_t width) {
    if (s.size() < width) s.append(width - s.size(), ' ');
    return s;
}

std::string hex_lower_0x(uint64_t n) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llx", static_cast<unsigned long long>(n));
    return buf;
}

}  // namespace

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

Image::Image(const std::string& dll_path, const std::string& dump_dir) {
    data_ = read_file(dll_path);
    const std::string& d = data_;
    uint32_t pe = u32_at(d, 0x3C, dll_path);
    if (pe + 4 > d.size() || std::memcmp(d.data() + pe, "PE\0\0", 4) != 0) throw FactsError(dll_path + " is not a PE file");
    uint32_t count = u32_at(d, pe + 6, dll_path) & 0xFFFF;
    uint32_t opt_size = u32_at(d, pe + 20, dll_path) & 0xFFFF;
    uint64_t opt = pe + 24;
    if ((u32_at(d, opt, dll_path) & 0xFFFF) != 0x20B) throw FactsError(dll_path + " is not a 64-bit PE file");
    base_ = u64_at(d, opt + 24, dll_path);
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t row = opt + opt_size + 40ull * i;
        if (row + 40 > d.size()) throw FactsError(dll_path + " is cut short");
        std::string name(d.data() + row, 8);
        while (!name.empty() && name.back() == '\0') name.pop_back();
        Section s;
        s.name = name;
        s.vsize = u32_at(d, row + 8, dll_path);
        s.va = u32_at(d, row + 12, dll_path);
        s.rsize = u32_at(d, row + 16, dll_path);
        s.raw = u32_at(d, row + 20, dll_path);
        secs_.push_back(s);
    }

    std::string path = (std::filesystem::path(hydra::os_path(dump_dir)) / kScriptFile).u8string();
    if (!hydra::file_exists_utf8(path)) throw FactsError(std::string("no ") + kScriptFile + " at " + path);
    try {
        nlohmann::json script = nlohmann::json::parse(read_file(path));
        // Where several entries share an address, the last one in the file
        // names it, as in the listings.
        for (const auto& m : script.at("ScriptMethod")) names_[m.at("Address").get<uint64_t>()] = m.at("Name").get<std::string>();
        if (script.contains("ScriptMetadata"))
            for (const auto& m : script["ScriptMetadata"])
                meta_[m.at("Address").get<uint64_t>()] = "meta:" + m.at("Name").get<std::string>();
        if (script.contains("ScriptMetadataMethod"))
            for (const auto& m : script["ScriptMetadataMethod"])
                meta_[m.at("Address").get<uint64_t>()] = "metamethod:" + m.at("Name").get<std::string>();
        if (script.contains("ScriptString"))
            for (const auto& m : script["ScriptString"])
                meta_[m.at("Address").get<uint64_t>()] = "str:" + py_repr(m.at("Value").get<std::string>());
    } catch (const nlohmann::json::exception& e) {
        throw FactsError("cannot read method names from " + path + ": " + e.what());
    }
}

bool Image::try_rva2off(uint64_t rva, uint64_t* off) const {
    for (const Section& s : secs_) {
        if (s.va <= rva && rva < static_cast<uint64_t>(s.va) + s.rsize) {
            *off = s.raw + rva - s.va;
            return true;
        }
    }
    return false;
}

uint64_t Image::rva2off(uint64_t rva) const {
    uint64_t off = 0;
    if (!try_rva2off(rva, &off)) throw FactsError("rva " + hex_lower_0x(rva) + " is in no section's file bytes");
    return off;
}

std::vector<std::string> Image::lines(uint64_t rva, uint64_t maxbytes) const {
    uint64_t off = rva2off(rva);
    uint64_t avail = off < data_.size() ? data_.size() - off : 0;
    size_t len = static_cast<size_t>(std::min(maxbytes, avail));
    csh handle = 0;
    if (cs_open(CS_ARCH_X86, CS_MODE_64, &handle) != CS_ERR_OK) throw FactsError("capstone would not open for x86-64");
    cs_insn* insn = nullptr;
    size_t count = cs_disasm(handle, reinterpret_cast<const uint8_t*>(data_.data() + off), len, base_ + rva, 0, &insn);
    std::vector<std::string> out;
    std::string previous;
    bool have_previous = false;
    for (size_t i = 0; i < count; ++i) {
        std::string mnemonic = insn[i].mnemonic;
        std::string ops = insn[i].op_str;
        char addr[32];
        std::snprintf(addr, sizeof addr, "%08llx", static_cast<unsigned long long>(insn[i].address - base_));
        std::string text = std::string(addr) + ": " + pad_right(mnemonic, kMnemonicWidth) + " " + ops;
        std::string note;
        if (comment(insn[i].address - base_ + insn[i].size, ops, &note))
            text = pad_right(text, kCommentColumn) + "; " + note;
        out.push_back(text);
        if (mnemonic == "int3" && have_previous && ends_before_padding(previous)) break;
        previous = mnemonic == "jmp" ? mnemonic : std::string(strip(mnemonic + " " + ops));
        have_previous = true;
    }
    if (insn) cs_free(insn, count);
    cs_close(&handle);
    return out;
}

// What an operand points at: the method an absolute address names, or for a
// RIP-relative operand (an address counted from the next instruction) its RVA
// and what lives there.
bool Image::comment(uint64_t next_rva, const std::string& ops, std::string* out) const {
    if (starts_with(ops, "0x")) {
        std::string_view digits = std::string_view(ops).substr(2);
        if (digits.empty() || digits.size() > 16) return false;
        for (char c : digits)
            if (!is_hex_digit(c)) return false;
        auto it = names_.find(parse_hex(digits) - base_);
        if (it == names_.end()) return false;
        *out = it->second;
        return true;
    }
    // `[(<size> ptr )?[rip (+|-) 0x<hex>]`, the leftmost one.
    for (size_t p = ops.find("[rip "); p != std::string::npos; p = ops.find("[rip ", p + 1)) {
        size_t i = p + 5;
        if (i + 1 >= ops.size() || (ops[i] != '+' && ops[i] != '-') || ops[i + 1] != ' ') continue;
        char sign = ops[i];
        i += 2;
        if (ops.compare(i, 2, "0x") != 0) continue;
        size_t j = i + 2;
        while (j < ops.size() && ((ops[j] >= '0' && ops[j] <= '9') || (ops[j] >= 'a' && ops[j] <= 'f'))) ++j;
        if (j == i + 2 || j >= ops.size() || ops[j] != ']') continue;
        uint64_t disp = parse_hex(std::string_view(ops).substr(i + 2, j - i - 2));
        std::string size;
        const std::string ptr = " ptr ";
        if (p >= ptr.size() && ops.compare(p - ptr.size(), ptr.size(), ptr) == 0) {
            size_t end = p - ptr.size();
            size_t start = end;
            while (start > 0 && is_ident_char(ops[start - 1])) --start;
            size = ops.substr(start, end - start);
        }
        uint64_t target = sign == '+' ? next_rva + disp : next_rva - disp;
        std::string what;
        *out = "[" + hex_lower_0x(target) + "]";
        if (slot(target, size, &what)) *out += " " + what;
        return true;
    }
    return false;
}

// The label at `rva`, or "(bss)" when no file bytes back it, or the constant
// stored there for an operand of a size the listings decode.
bool Image::slot(uint64_t rva, const std::string& size, std::string* out) const {
    auto it = meta_.find(rva);
    if (it != meta_.end()) {
        *out = it->second;
        return true;
    }
    uint64_t off = 0;
    if (!try_rva2off(rva, &off)) {
        *out = "(bss)";
        return true;
    }
    size_t want = size == "dword" ? 4 : size == "qword" ? 8 : size == "xmmword" ? 16 : 0;
    if (!want || off + want > data_.size()) return false;
    const char* p = data_.data() + off;
    auto f32 = [](const char* q) {
        float f;
        std::memcpy(&f, q, 4);
        return py_float_repr(static_cast<double>(f));
    };
    auto f64 = [](const char* q) {
        double v;
        std::memcpy(&v, q, 8);
        return py_float_repr(v);
    };
    if (want == 8) {
        uint64_t q;
        std::memcpy(&q, p, 8);
        *out = "dbl=" + f64(p) + " q=" + hex_lower_0x(q);
    } else if (want == 4) {
        uint32_t v;
        std::memcpy(&v, p, 4);
        *out = "flt=" + f32(p) + " i=" + std::to_string(v);
    } else {
        *out = "xmm dbl=(" + f64(p) + ", " + f64(p + 8) + ") flt=(" + f32(p) + ", " + f32(p + 4) + ", " + f32(p + 8) +
               ", " + f32(p + 12) + ")";
    }
    return true;
}

}  // namespace ch_facts
