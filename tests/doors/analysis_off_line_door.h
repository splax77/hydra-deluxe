// The tests' way into AnalysisOffLine (ui/report_state.h): the line's
// sentence and the loader's error, read back. AnalysisOffLine names this
// struct as its friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_ANALYSIS_OFF_LINE_DOOR_H
#define HYDRA_TESTS_DOORS_ANALYSIS_OFF_LINE_DOOR_H

#include <string>

#include "ui/report_state.h"

namespace hydra::ui {

struct AnalysisOffLineTestDoor {
    static const std::string& sentence(const AnalysisOffLine& line) { return line.sentence; }
    static const std::string& error(const AnalysisOffLine& line) { return line.error; }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_ANALYSIS_OFF_LINE_DOOR_H
