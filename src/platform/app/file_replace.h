// The one way a file is written so a reader never sees half of it: the bytes
// go to a temp sibling first and are moved into place once complete. It lives
// in hydra_platform so a tool that links nothing else (ch_host) writes
// through the same owner as the app's settings and report pages.

#ifndef HYDRA_APP_FILE_REPLACE_H
#define HYDRA_APP_FILE_REPLACE_H

#include <filesystem>
#include <string>

namespace hydra::app {

// How write_file_replacing lays down line ends. The caller picks, because
// the files it writes differ (D114 item 28).
enum class LineEnds {
    AsGiven,  // the bytes exactly as passed: the report page
    Crlf,     // a Windows text file, each "\n" written as "\r\n": the settings file
};

// What write_file_replacing does when the target already exists. Replace
// swaps the new file in; Keep leaves the old one whole and fails, for a file
// whose first writer must win (ch_host's open-run marker).
enum class IfPresent { Replace, Keep };

// The sibling of `outpath` that write_file_replacing writes first. The name
// carries this process's id, so two processes saving one file never share a
// temp. Owned here so a test asks for the name instead of spelling it.
std::filesystem::path replacing_temp_path(const std::filesystem::path& outpath);

// Writes `bytes` to replacing_temp_path(outpath) first and then moves it onto
// the target, so a reader never sees a half-written file: the previous one
// stays whole right up until the new one is complete. False when the temp
// file won't open or write, or the move fails (with IfPresent::Keep, also
// when the target exists); the temp is removed then, and `why`, when given,
// says which step failed. The one write-then-rename helper (D114 item 20).
bool write_file_replacing(const std::filesystem::path& outpath, const std::string& bytes, LineEnds ends,
                          IfPresent present = IfPresent::Replace, std::string* why = nullptr);

}  // namespace hydra::app

#endif  // HYDRA_APP_FILE_REPLACE_H
