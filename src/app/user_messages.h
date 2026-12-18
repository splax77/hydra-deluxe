// Plain-English versions of the errors Hydra's jobs can hit. The raw text of
// an exception (RecordStore::save's "saving a record failed: disk I/O error")
// is for a small details line. What the user reads first is a short message
// that says what happened and what to do, picked by the error's kind (kind_sentence in
// user_messages.cpp). A sentence that more than one screen shows also lives
// here, so it is written once. A sentence only one screen shows may stay with
// that screen.

#ifndef HYDRA_APP_USER_MESSAGES_H
#define HYDRA_APP_USER_MESSAGES_H

#include <exception>
#include <functional>
#include <string>
#include <string_view>

namespace hydra {
enum class ErrorKind;  // core/error_kind.h
}

namespace hydra::app {

// Which of Hydra's programs is showing an error. A few sentences point at
// something only one program has (Hydra's Scan library button; the Path Builder
// has no library), so kind_sentence in user_messages.cpp asks. Each program
// sets its own once, when it starts and before it starts any worker thread
// (D267). Hydra, and every command-line tool, is the default.
enum class Program { Hydra, PathBuilder };
void set_program(Program program);
Program current_program();

// What every error Hydra doesn't recognize reads as.
inline constexpr const char* kSomethingWentWrong =
    "Something went wrong. Try again, and if it keeps happening, report it with the "
    "details below.";

// What a database that won't open reads as (ErrorKind::DatabaseOpen), naming
// the open mode's database file (app::database_file_name). Tests that see it
// reach the user compare against this function, not a copy of the words.
std::string database_open_sentence();

// What a failed database read reads as (ErrorKind::DatabaseRead, D73 item 1),
// naming the open mode's database file the same way.
std::string database_read_sentence();

// What a bad hydra_rules.ini reads as in the app (ErrorKind::RulesFile, D114
// items 11 and 13): analysis stays off while it is bad (AppState::rules_error).
// The library toolbar, the path report window and the song panel show it.
inline constexpr const char* kAnalysisOffSentence =
    "hydra_rules.ini has an error, so analysis is off until the file is fixed and "
    "Hydra is restarted.";

// What a bad hydra_rules.ini reads as in the Path Builder (D304 item 13): it
// has no analysis to turn off, so PbApp::open refuses the song instead.
inline constexpr const char* kRulesRefusedSentence =
    "hydra_rules.ini has an error, so the song can't open until the file is fixed.";

// What a bad hydra_settings.ini reads as in the app (ErrorKind::SettingsFile,
// D270 call 4, D276 item 1): Hydra runs on its defaults and saves nothing
// while it is bad.
// It names the open mode's settings file (settings_file_name(game_mode())).
std::string settings_off_sentence();

// What a bad hydra_settings.ini reads as in the Path Builder (D304 item 8): it
// has no defaults to run on, so PbApp::open refuses the song instead.
// It names the open mode's settings file the same way.
std::string settings_refused_sentence();

// What a refused update reads as (ErrorKind::UpdateUnverified, D259 call 9).
// The version bar shows
// it for every refusal; the details line under it names the check.
inline constexpr const char* kUpdateUnverifiedSentence =
    "Hydra couldn't verify the update it downloaded, so it was not installed. Try again "
    "later, or download the release from GitHub yourself.";

// What a command-line tool prints for a bad hydra_rules.ini or
// hydra_settings.ini (D114 item 11, D270 call 4): the tools' sentence naming
// `file_name`, then the loader's line from `e`. The tools stop instead of
// running on (app::load_tool_rules), so the app's sentences do not fit.
std::string ini_file_tool_text(std::string_view file_name, const std::exception& e);

// What happened and what to do, in at most two short sentences. The sentence
// comes from the error's kind (core/error_kind.h), through the one switch,
// kind_sentence in user_messages.cpp; the error's words never pick it. Running
// out of memory is known by its type, and an error with no kind reads
// kSomethingWentWrong.
std::string plain_error(const std::exception& e);

// The raw text, for a small details line under the plain message. Empty when
// the sentence already quotes the raw text (KindSentence::quotes_raw in
// user_messages.cpp), so no place shows it twice. Every screen and tool that
// shows a details line takes it from here, never from the exception's what()
// (tests/single_owner/rules/app/err-once.json), and draws nothing when it is
// empty.
std::string plain_error_detail(const std::exception& e);

// The one line a place with room for a single line per failure shows (the
// scan's problem list, hydra_batch's per-chart lines): the details line, or
// the sentence when the sentence quotes the raw text and the details line is
// empty. The string form takes a sentence and details line already worked out
// by plain_error and plain_error_detail (BatchCallbacks::on_error).
std::string plain_error_line(const std::exception& e);
std::string plain_error_line(const std::string& sentence, const std::string& detail);

// plain_error, a blank line, then plain_error_detail: one block of text, for
// a place with no separate details line (Hydra's startup message box and the
// command-line tools' stderr, D72). With no detail it is the sentence alone.
std::string plain_error_block(const std::exception& e);

// plain_error_block for a failure the store kept as a chart's result
// (store::RecordLookup's failure_kind and failure_text): the error is rebuilt
// from its kind and raw text, so the words come from kind_sentence like any
// live error's, never from stored wording. The library's Can't analyze cell
// shows it when hovered.
std::string stored_failure_text(ErrorKind kind, const std::string& text);

// How a command-line tool ends on an error: its plain_error_block on stderr,
// then the exit code the caller passes (D72 item 5, D73 item 4).
int tool_error(const std::exception& e, int exit_code);

// Runs a command-line tool's main body and returns its exit code. An error
// that escapes the body ends the tool through tool_error with code 1 (D73
// item 4), so no tool ends with no message.
int run_tool(const std::function<int()>& body);

// Why a stored result is out of date, naming the real cause the store found
// (store::RecordLookup's stale_build and stale_rules): another Hydra version,
// or different rules in hydra_rules.ini. When both are true, or neither (a
// caller asking about a row that is not stale), it is the sentence that names
// both, so there is never an empty line.
std::string stale_text(bool build, bool rules);

// What the app says after its open set a library file too old to convert
// aside (store::OldFilePolicy::SetAside). `db_path` is the library file's own
// path; the name shown is the one store::set_aside_path gave the file.
std::string old_library_set_aside_notice(const std::string& db_path);

// Which scan a missing chart folder stopped (D268).
enum class ScanAsker {
    // The scan the app starts by itself at open when the library needs one
    // because an older version of Hydra made it
    // (AppState::scan_for_older_version in ui/app_state.h).
    Open,
    // Every other scan: the app's own at the open of a current library, one
    // the user asked for in the app, and hydra_batch's whole-library run.
    User,
};

// What Hydra says when `folder`, one of the chart folders
// (app::first_missing_chart_folder), cannot be read, so the scan `asker`
// asked for does not run: the app's status line problem, and hydra_batch's
// refusal.
std::string library_scan_blocked_notice(const std::string& folder, ScanAsker asker);

// What the library's Stale chip says when hovered. The chip stands for many
// rows, so it names both causes stale_text can name.
std::string stale_chip_text();

// What a library row with no result says when hovered (D91). The click and the
// batch are the two ways to analyze it.
inline constexpr const char* kNotAnalyzedText =
    "Not analyzed yet. Click the song or run a batch to analyze it.";

// What a result with no paths says in place of them.
inline constexpr const char* kNoPathsFound = "No paths found.";

// Why the Preview is silent when its load found no audio at all for the
// chart (PreviewLoadJob::land): no stem in the chart's own file and no audio
// file beside it (app::resolve_preview_stems).
inline constexpr const char* kNoChartAudio = "Hydra found no audio for this chart.";

// Why the Preview's score box reads "Score unavailable" when the replay ran
// but cannot stand for the path (core::PathReplay, build_score in
// preview_view.cpp): one sentence for each of PathReplay's two checks.
inline constexpr const char* kScoreNoWindow =
    "An activation on this path has no stored end, so it can't be replayed.";
inline constexpr const char* kScoreTotalsDiffer =
    "Replaying this path doesn't give its stored score.";

// The batch's path report outcome, read by the batch's finished strip, the
// status line and the path report window (D114 item 14).
inline constexpr const char* kPathReportReady = "The path report is ready.";
inline constexpr const char* kPathReportFailed = "The path report could not be built.";

// The comparison window's failure sentence, in the path report's shape (D114
// item 14).
inline constexpr const char* kComparisonFailed = "The comparison could not be built.";

// Under anything that waits on dmleaderboards: the user list in the picker
// and the comparison window while it builds.
inline constexpr const char* kLeaderboardWaking =
    "The leaderboard server can take a moment to wake up.";

// What the report windows say while they build. The path report's subtitle
// reads kPathReportBuilding; while it waits on a batch, its count line starts
// with kPathReportAnalyzing. The comparison window's first line is
// kComparisonBuilding.
inline constexpr const char* kPathReportBuilding = "Building the report from your library...";
inline constexpr const char* kPathReportAnalyzing = "Analyzing ";
inline constexpr const char* kComparisonBuilding = "Fetching scores and building the report...";

// What a report window says after its build was cancelled, above Try again.
inline constexpr const char* kReportCancelled = "Report cancelled.";

}  // namespace hydra::app

#endif  // HYDRA_APP_USER_MESSAGES_H
