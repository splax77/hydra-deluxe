// hydra_compare_db: whether two Hydra database files hold the same stored
// rows. docs/development.md, "Proving identical results", says when to use it.
//
// Exit codes: 0 when every table is the same in both files, 1 when any table
// differs, 2 when the command line is wrong or a file can't be read.

#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "db_compare.h"

namespace {

constexpr int kExitSame = 0;
constexpr int kExitDiffer = 1;
constexpr int kExitError = 2;

void print_usage(std::ostream& out) {
    out << "usage: hydra_compare_db A.db B.db\n"
           "Compares two Hydra database files table by table: one line per table,\n"
           "\"N rows compared, M differ\", and the first differing keys.\n"
           "Exits 0 when they hold the same rows, 1 when any table differs, 2 on an error.\n";
}

}  // namespace

int main() {
    // The Unicode command line, so a path the ANSI code page can't spell
    // still names the file it names (core/winstr.h, utf8_argv).
    const std::vector<std::string> argv = hydra::utf8_argv();
    std::vector<std::string> files;
    for (size_t i = 1; i < argv.size(); ++i) {
        const std::string& arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            print_usage(std::cout);
            return 0;
        }
        if (!arg.empty() && arg[0] == '-') {
            std::cerr << "hydra_compare_db: unknown option " << arg << "\n";
            print_usage(std::cerr);
            return kExitError;
        }
        files.push_back(arg);
    }
    if (files.size() != 2) {
        print_usage(std::cerr);
        return kExitError;
    }
    try {
        return compare_db::compare_files(files[0], files[1], std::cout) ? kExitSame : kExitDiffer;
    } catch (const std::exception& e) {
        std::cout.flush();
        std::cerr << "hydra_compare_db: " << e.what() << "\n";
        return kExitError;
    }
}
