#include "app/file_replace.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <fstream>
#include <system_error>

#include "core/winstr.h"

namespace hydra::app {

std::filesystem::path replacing_temp_path(const std::filesystem::path& outpath) {
    std::filesystem::path tmp = outpath;
    tmp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    return tmp;
}

bool write_file_replacing(const std::filesystem::path& outpath, const std::string& bytes, LineEnds ends,
                          IfPresent present, std::string* why) {
    // A reader can open the file at any moment, including mid-write. The
    // bytes go to a temp name first and are swapped into place with one
    // rename once complete. On FAT and exFAT a replacing rename is a delete
    // and then a rename; a stop between the two loses the old file. A library
    // file can't risk that, which is why rename_file in
    // store/upgrade_files.cpp never replaces a file. Here it is acceptable,
    // because a report page and the settings are written again on the next
    // save. The temp name carries this process's id, because two Hydra
    // windows can save one settings file at once, and a shared temp would let
    // one swap in the other's half-written bytes.
    const std::filesystem::path tmp = replacing_temp_path(outpath);
    auto fail = [&](const std::string& reason) {
        std::error_code ignored;
        std::filesystem::remove(os_path(tmp), ignored);
        if (why) *why = reason;
        return false;
    };

    // Text mode is Windows' own "\n" to "\r\n" conversion, the one the
    // settings file was written with before it came through here.
    std::ios::openmode mode = std::ios::out | std::ios::trunc;
    if (ends == LineEnds::AsGiven) mode |= std::ios::binary;
    {
        std::ofstream f(os_path(tmp), mode);
        if (!f) return fail("the temporary file " + tmp.u8string() + " could not be written");
        f << bytes;
        f.close();
        if (!f) return fail("the temporary file " + tmp.u8string() + " could not be written");
    }
    if (present == IfPresent::Keep) {
        // MoveFileExW without MOVEFILE_REPLACE_EXISTING refuses a target that
        // exists, in the same step as the move, so two writers never both win.
        if (!MoveFileExW(win32_path(tmp.wstring()).c_str(), win32_path(outpath.wstring()).c_str(), 0))
            return fail("could not rename it to " + outpath.u8string() + ": Windows error " +
                        std::to_string(GetLastError()));
        return true;
    }
    std::error_code ec;
    std::filesystem::rename(os_path(tmp), os_path(outpath), ec);
    if (ec)
        return fail("could not rename it to " + outpath.u8string() + ": Windows error " + std::to_string(ec.value()));
    return true;
}

}  // namespace hydra::app
