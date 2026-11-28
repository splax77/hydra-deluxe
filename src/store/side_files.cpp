#include "store/side_files.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "core/winstr.h"

namespace hydra::store {

std::vector<std::string> with_side_files(const std::string& db) {
    // SQLite's own names for a WAL database's log and shared-memory index.
    return {db, db + "-wal", db + "-shm"};
}

bool side_files_present(const std::string& db) {
    const std::vector<std::string> files = with_side_files(db);
    for (size_t i = 1; i < files.size(); ++i)
        if (file_exists_utf8(files[i])) return true;
    return false;
}

bool remove_with_side_files(const std::string& db) {
    bool all_gone = true;
    for (const std::string& f : with_side_files(db)) {
        if (!file_exists_utf8(f)) continue;
        if (!DeleteFileW(win32_path(f).c_str())) all_gone = false;
    }
    return all_gone;
}

}  // namespace hydra::store
