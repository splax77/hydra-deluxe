// hydra_precheck --blind-copy: a copy of one commit for the blind auditor, an
// agent that reads Hydra's tests with every comment and doc taken out, so only
// the code can say what a test does (C:\Users\Patrick\.claude\gates\README.md,
// "The blind auditor"). The hook that keeps the auditor inside the copy names
// its folder and its out folder; this file writes them.
//
// The copy holds code/ (the commit's files, each stripped, copied or left
// out), an empty out/ and manifest.tsv. Removing the comments is a step handed
// in as a BlindStrip, so this file decides which files the copy holds and what
// it does with each, and the strip step decides what a comment is.
#pragma once

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "git_text.h"

namespace precheck {

// A run that stopped before writing anything. what() names every file that
// stopped it, one per line.
struct BlindCopyError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What the copy does with one file of the commit.
enum class BlindFate {
    Stripped,  // written with its comments removed
    Copied,    // written byte for byte
    LeftOut,   // a doc, which the auditor must not read; not written
    Outside,   // not in a folder the copy holds; not written and not listed
    Unknown,   // none of the above: the run stops
};

// The word the manifest writes for a fate.
const char* fate_word(BlindFate fate);

// The step that removes a file's comments.
struct BlindStrip {
    // Does the step strip this file (a repo path with "/" separators)? An
    // empty function strips nothing.
    std::function<bool(const std::string& path)> reads;
    // The file's bytes with its comments removed and every line break kept.
    // Throws std::runtime_error, saying why, when it cannot strip the file.
    std::function<std::string(const std::string& path, const std::string& bytes)> strip;
};

// Is this repo path in a folder the copy holds?
bool in_copied_folders(const std::string& path);

// What the copy does with `path`, a regular file of the commit: Stripped when
// `strip.reads` it, and otherwise by its extension.
BlindFate blind_fate(const std::string& path, const BlindStrip& strip);

// One tracked entry of a commit, as `git ls-tree -r` lists it.
struct TreeEntry {
    std::string mode;  // git's mode: 100644, 100755, 120000 (a link), 160000 (a submodule)
    std::string path;
};

// Every entry of `commit`, in git's order.
std::vector<TreeEntry> tree_entries(const Repo& repo, const std::string& commit);

// What a finished copy holds, by fate.
struct BlindCopyCounts {
    int stripped = 0;
    int copied = 0;
    int left_out = 0;
};

// Writes the copy of `commit` into `dest`: code/, an empty out/, manifest.tsv
// and, when `preamble` is given, that file as BLIND-PREAMBLE.md. `dest` must
// be missing or empty. Every check runs before the first write, so a stop
// leaves `dest` as it was. Throws BlindCopyError on a stop.
BlindCopyCounts make_blind_copy(Repo& repo, const std::string& commit, const std::string& dest,
                                const std::optional<std::string>& preamble, const BlindStrip& strip);

}  // namespace precheck
