// hydra_pointers: lists the file pointers in the agent docs and memory notes
// that no longer lead to a live file, and the lines that cite a handoff.
// pointers::run (pointers/check.h) is the command line; this file only hands
// it the arguments and prints what it gives back.

#include <cstdio>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "pointers/check.h"

int main() {
    std::vector<std::string> args = hydra::utf8_argv();
    if (!args.empty()) args.erase(args.begin());
    const pointers::Outcome o = pointers::run(args, hydra::parent_folder(hydra::exe_path_utf8()));
    std::fwrite(o.out.data(), 1, o.out.size(), stdout);
    std::fwrite(o.err.data(), 1, o.err.size(), stderr);
    std::fflush(stdout);
    std::fflush(stderr);
    return o.code;
}
