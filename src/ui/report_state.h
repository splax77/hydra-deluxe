// Where a report stands, in the words both AppState (ui/app_state.h) and the
// report windows (ui/report_window.h) use. One enum per idea, so nothing maps
// one copy onto another.

#ifndef HYDRA_UI_REPORT_STATE_H
#define HYDRA_UI_REPORT_STATE_H

#include <string>
#include <utility>
#include <vector>

namespace hydra::ui {

// Where a report's latest build stands. AppState::path_report_build and
// dm_report_build answer it: Building while the report's job runs, otherwise
// how the last build ended (ReportSlot::last), or None when the report was
// never built. A window draws each one in report_frame's state_body
// (ui/report_window.cpp). A Ready report with no rows shows its
// nothing-to-report text instead of a table.
enum class ReportBuild { None, Building, Ready, Cancelled, Failed };

// Why the rows on screen may be older than the library or the settings: the
// library or its stored results changed after the report was built (Library),
// or a setting it reads changed (Settings). The later of the two wins (D103). The window's
// out-of-date strip reads it.
enum class ReportOutOfDate { None, Library, Settings };

struct AnalysisOffLine;
// Draws the lines (ui/widgets.h, which defines it inline); declared here
// because AnalysisOffLine names it as the one reader of its words. Not marked
// inline here: a file that includes this header without widgets.h would
// otherwise get warning C4506 (no definition for an inline function).
void analysis_off_notice(const std::vector<AnalysisOffLine>& lines, bool with_errors);

// One bad file's line while analysis is off: its sentence (app/user_messages.h)
// and the loader's error. AppState::analysis_off_lines is the one place that
// builds them; the toolbar, the song panel and the path report window draw
// them through analysis_off_notice (ui/widgets.h).
struct AnalysisOffLine {
    AnalysisOffLine(std::string sentence_text, std::string error_text)
        : sentence(std::move(sentence_text)), error(std::move(error_text)) {}

private:
    friend void analysis_off_notice(const std::vector<AnalysisOffLine>& lines, bool with_errors);
    friend struct AnalysisOffLineTestDoor;
    std::string sentence;
    std::string error;
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_REPORT_STATE_H
