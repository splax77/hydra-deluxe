// ch_machine: the machine recorder beside a Clone Hero run, and the report
// that reads a recording back.
//
//     ch_machine record --out <folder> --parent <pid> (--cap-s <s> | --run-cap-s <s> | --seconds <s>)
//                       [--rate <per s>] [--target <pid>] [--clock-offset <hex>]
//     ch_machine report <folder> <game pid> [--worker <pid>] [--from <wall s>] [--to <wall s>]
//
// recorder.h and report.h say what each does.

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/winstr.h"
#include "recorder.h"
#include "report.h"

int main() {
    const std::vector<std::string> argv = hydra::utf8_argv();
    if (argv.size() < 2) {
        std::cerr << "ch_machine: give a command, record or report" << std::endl;
        return 2;
    }
    const std::vector<std::string> rest(argv.begin() + 2, argv.end());
    try {
        if (argv[1] == "record") return ch_machine::record_command(rest);
        if (argv[1] == "report") return ch_machine::report_command(rest);
        std::cerr << "ch_machine: unknown command " << argv[1] << "; give record or report" << std::endl;
        return 2;
    } catch (const std::invalid_argument& e) {
        std::cerr << "ch_machine " << argv[1] << ": " << e.what() << std::endl;
        return 2;
    } catch (const std::exception& e) {
        std::cerr << "ch_machine " << argv[1] << ": " << e.what() << std::endl;
        return 1;
    }
}
