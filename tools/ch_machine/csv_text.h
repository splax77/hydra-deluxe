// The recorder's CSV text: one writer and one reader, so the files the
// recorder writes are the files the report reads.

#ifndef CH_MACHINE_CSV_TEXT_H
#define CH_MACHINE_CSV_TEXT_H

#include <cstdio>
#include <string>
#include <vector>

namespace ch_machine {

// A double in its shortest text that reads back to the same value.
std::string number_text(double v);

// Writes one row, quoting a cell that holds a comma, a quote or a line end.
void write_csv_row(std::FILE* f, const std::vector<std::string>& cells);

// The cells of one line, a quoted cell unquoted. A line cut short inside a
// quoted cell gives `whole` false.
std::vector<std::string> split_csv_line(const std::string& line, bool& whole);

}  // namespace ch_machine

#endif  // CH_MACHINE_CSV_TEXT_H
