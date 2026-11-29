// Helpers the blind copy tool's tests share: a file of this checkout by its
// repo path, the recheck's kept files and the blind copy of the base they
// were read at. A text's lines come from precheck::split_lines.
#pragma once

#include <optional>
#include <string>

#include "core/strutil.h"
#include "corpus_util.h"
#include "precheck/blind_copy.h"
#include "precheck/blind_kinds.h"
#include "precheck/blind_strip.h"
#include "precheck/git_text.h"
#include "source_tree.h"
#include "temp_util.h"

namespace blind_test {

// The bytes of a file of this checkout, by its repo path.
inline std::string repo_file(const std::string& path) {
    return corpus::read_bytes(hydra::join_folder(sourcetree::root().u8string(), path));
}

// The folder of the script-first recheck's kept files, the real output of its
// run, by its repo path.
inline constexpr const char* kKept = "docs/audit/2026-11-20-script-first-recheck";

// The bytes of the kept file `name`.
inline std::string kept(const std::string& name) { return repo_file(std::string(kKept) + "/" + name); }

// The blind copy of precheck::kKindsBase, the commit the kept files were read
// at, made once in a temp folder and shared by every test that reads it.
struct BaseCopy {
    std::string dest;
    BaseCopy() : dest(testtemp::temp_dir("blind_base_copy")) {
        testtemp::remove_dir(dest);
        precheck::Repo repo(sourcetree::root().u8string());
        precheck::make_blind_copy(repo, precheck::kKindsBase, dest, std::nullopt, precheck::blind_strip());
    }
    ~BaseCopy() { testtemp::remove_dir(dest); }
};

inline const BaseCopy& base_copy() {
    static const BaseCopy copy;
    return copy;
}

}  // namespace blind_test
