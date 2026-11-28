// A database file and the side files SQLite keeps beside it. It sits in
// hydra_platform (CMakeLists.txt), so a tool that links no other Hydra library
// asks it too; store/upgrade_files.h adds the library file's own renames.
// Nothing here reads inside a database.

#ifndef HYDRA_STORE_SIDE_FILES_H
#define HYDRA_STORE_SIDE_FILES_H

#include <string>
#include <vector>

namespace hydra::store {

// A database file and the side files SQLite keeps beside it in WAL mode (its
// log and its shared-memory index), file first.
std::vector<std::string> with_side_files(const std::string& db);
// Whether either of `db`'s side files exists. After the only connection to a
// WAL database closes, SQLite removes both; one still there means another
// program has the file open.
bool side_files_present(const std::string& db);

// Removes `db` and its side files, each where present. True when none of
// them is left (a folder at one of the names stays, and gives false).
bool remove_with_side_files(const std::string& db);

}  // namespace hydra::store

#endif  // HYDRA_STORE_SIDE_FILES_H
