// Disassembles Clone Hero's GameAssembly.dll by RVA (an offset from the DLL's
// load base), with method names, in the line format of the listings under
// docs/clone-hero/code/ and docs/audit/. It reads the DLL's PE section table,
// the method names Il2CppDumper wrote to script.json in a build's dump
// folder, and the bytes at the RVA. The instructions come from the capstone
// library.

#ifndef HYDRA_CH_FACTS_DISASM_H
#define HYDRA_CH_FACTS_DISASM_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "text.h"

namespace ch_facts {

// The most bytes one listing reads when the caller gives no limit. It is the
// Python tool's DEFAULT_MAXBYTES (tools/ch_mcp/chdis.py), which no rule sourced;
// the user chose to carry the Python's unsourced numbers over unchanged
// (2026-11-28, session 80ccda02).
constexpr uint64_t kDefaultMaxBytes = 0x1200;

struct Section {
    std::string name;
    uint32_t va = 0;
    uint32_t vsize = 0;
    uint32_t raw = 0;
    uint32_t rsize = 0;
};

class Image {
public:
    // One GameAssembly.dll and the dump folder that names its methods.
    // Throws FactsError naming the path that cannot be read.
    Image(const std::string& dll_path, const std::string& dump_dir);

    // The file offset of `rva`, from the section that holds it.
    uint64_t rva2off(uint64_t rva) const;

    // The listing of up to `maxbytes` bytes from `rva`, one line per
    // instruction. It stops early at the padding after the method.
    std::vector<std::string> lines(uint64_t rva, uint64_t maxbytes = kDefaultMaxBytes) const;

    uint64_t base() const { return base_; }
    const std::map<uint64_t, std::string>& names() const { return names_; }

private:
    bool try_rva2off(uint64_t rva, uint64_t* off) const;
    bool comment(uint64_t next_rva, const std::string& ops, std::string* out) const;
    bool slot(uint64_t rva, const std::string& size, std::string* out) const;

    std::string data_;
    uint64_t base_ = 0;
    std::vector<Section> secs_;
    std::map<uint64_t, std::string> names_;
    std::map<uint64_t, std::string> meta_;
};

// Python's repr() of a float, as the listings print a decoded constant.
std::string py_float_repr(double x);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_DISASM_H
