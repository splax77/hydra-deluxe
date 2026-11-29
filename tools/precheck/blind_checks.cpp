#include "blind_checks.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <system_error>

#include "blind_formats.h"
#include "core/winstr.h"

namespace precheck {

namespace {

constexpr const char* kCheckFacts = "--check-facts";
constexpr const char* kCheckTraces = "--check-traces";
constexpr const char* kFactsFormat = "--facts-format";
constexpr const char* kCheckCompare = "--check-compare";
constexpr const char* kMadeUpInputs = "--made-up-inputs";

int usage(std::ostream& err, const char* line) {
    err << "usage: hydra_precheck " << line << "\n";
    return 2;
}

bool is_regular(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(hydra::os_path(path), ec);
}

bool is_folder(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_directory(hydra::os_path(path), ec);
}

int check_facts_mode(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    if (args.size() != 2) return usage(err, "--check-facts <copy> <facts>");
    const FactsCheck check = check_facts(args[0], args[1]);
    out << facts_report(check);
    return check.errors.empty() ? 0 : 1;
}

int check_traces_mode(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    if (args.size() == 1 && args[0] == "--format") {
        out << traces_format_text();
        return 0;
    }
    // The copy, the kinds file and at least one trace file.
    if (args.size() < 3)
        return usage(err, "--check-traces <copy> <kinds.md> <trace file> [<trace file> ...] | --check-traces --format");
    const std::vector<std::string> traces(args.begin() + 2, args.end());
    for (size_t i = 1; i < args.size(); ++i) {
        if (!is_regular(args[i])) {
            err << "no such file: " << args[i] << "\n";
            return 2;
        }
    }
    if (!is_folder(hydra::join_folder(args[0], "code"))) {
        err << args[0] << " holds no code folder, so it is not the copy's root\n";
        return 2;
    }
    const TracesCheck check = check_traces(args[0], args[1], traces);
    out << traces_report(check);
    return check.errors.empty() ? 0 : 1;
}

int facts_format_mode(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    if (!args.empty()) return usage(err, "--facts-format");
    out << facts_format_text();
    return 0;
}

int check_compare_mode(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    if (args.size() != 3) return usage(err, "--check-compare <comparison file> <facts file> <main root>");
    if (!is_regular(args[0])) {
        err << "comparison file not found: " << args[0] << "\n";
        return 2;
    }
    if (!is_regular(args[1])) {
        err << "facts file not found: " << args[1] << "\n";
        return 2;
    }
    if (!is_folder(args[2])) {
        err << "main root is not a folder: " << args[2] << "\n";
        return 2;
    }
    const std::vector<std::pair<int, std::string>> rejections = check_compare(args[0], args[1], args[2]);
    out << compare_report(args[0], rejections);
    return rejections.empty() ? 0 : 1;
}

int made_up_inputs_mode(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    if (args.size() != 2 && args.size() != 3)
        return usage(err, "--made-up-inputs <facts file> <grader output> [<out file>]");
    MadeUpList list;
    try {
        list = made_up_list(args[0], args[1]);
    } catch (const std::runtime_error& e) {
        err << "made-up-inputs: " << e.what() << "\n";
        return 2;
    }
    if (args.size() == 2) {
        out << list.text;
        return 0;
    }
    std::ofstream file(hydra::os_path(args[2]), std::ios::binary | std::ios::trunc);
    file << list.text;
    if (!file) {
        err << "made-up-inputs: cannot write " << args[2] << "\n";
        return 2;
    }
    out << "wrote " << list.rows << " rows to " << args[2] << "\n";
    return 0;
}

}  // namespace

bool is_blind_check_flag(const std::string& flag) {
    return flag == kCheckFacts || flag == kCheckTraces || flag == kFactsFormat || flag == kCheckCompare ||
           flag == kMadeUpInputs;
}

int run_blind_check(const std::string& flag, const std::vector<std::string>& args, std::ostream& out,
                    std::ostream& err) {
    if (flag == kCheckFacts) return check_facts_mode(args, out, err);
    if (flag == kCheckTraces) return check_traces_mode(args, out, err);
    if (flag == kFactsFormat) return facts_format_mode(args, out, err);
    if (flag == kCheckCompare) return check_compare_mode(args, out, err);
    if (flag == kMadeUpInputs) return made_up_inputs_mode(args, out, err);
    throw std::invalid_argument(flag + " is not a blind check mode");
}

}  // namespace precheck
