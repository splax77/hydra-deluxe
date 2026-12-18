#define _CRT_SECURE_NO_WARNINGS  // _wfopen

#include "core/winstr.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>  // CommandLineToArgvW

#include <fcntl.h>  // _O_BINARY
#include <io.h>  // _get_osfhandle, _setmode

#include <cstdio>  // _fileno

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "core/error_kind.h"

namespace hydra {

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
                                   nullptr, 0);
    std::wstring w(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], wlen);
    return w;
}

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()),
                                  nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], len,
                        nullptr, nullptr);
    return s;
}

namespace {

// The longest path every wide file function takes without the prefix.
// CreateDirectoryW's limit is the tightest: MAX_PATH minus room for an 8.3
// file name, so anything at or past it gets the prefix. The shell has its own,
// looser limit (260); fits_shell owns that one.
constexpr size_t kPlainPathLimit = MAX_PATH - 12;

// The path prefixes, each spelled once. \\?\ (\\?\UNC\ for a share) marks a
// long path that skips Win32's own parsing; \\.\ marks a device path. A plain
// network path starts with just two backslashes.
constexpr std::wstring_view kLongPrefix = L"\\\\?\\";
constexpr std::wstring_view kLongUncPrefix = L"\\\\?\\UNC\\";
constexpr std::wstring_view kDevicePrefix = L"\\\\.\\";
constexpr std::wstring_view kUncLead = L"\\\\";

bool starts_with(const std::wstring& s, std::wstring_view prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

// Whether the path already carries \\?\ or \\.\, so Windows takes it as it
// is. The one place that asks: win32_path leaves such a path alone, and
// fits_shell refuses it, since the shell parses neither.
bool has_namespace_prefix(const std::wstring& path) {
    return starts_with(path, kLongPrefix) || starts_with(path, kDevicePrefix);
}

// The path as Windows makes it full (GetFullPathNameW): "." and ".."
// resolved, '/' turned into '\', a relative path set against the working
// folder. Nothing when Windows can't.
std::optional<std::wstring> full_path(const std::wstring& path) {
    const DWORD need = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (need == 0) return std::nullopt;
    std::wstring full(need, L'\0');
    const DWORD got = GetFullPathNameW(path.c_str(), need, &full[0], nullptr);
    if (got == 0 || got >= need) return std::nullopt;
    full.resize(got);
    return full;
}

// The path without the \\?\ (or \\?\UNC\) that win32_path adds; any other
// path comes back as it was.
std::wstring without_long_prefix(const std::wstring& path) {
    if (starts_with(path, kLongUncPrefix))
        return std::wstring(kUncLead) + path.substr(kLongUncPrefix.size());
    if (starts_with(path, kLongPrefix)) return path.substr(kLongPrefix.size());
    return path;
}

}  // namespace

std::wstring win32_path(const std::wstring& path) {
    if (path.size() < kPlainPathLimit) return path;
    if (has_namespace_prefix(path)) return path;
    // Make it full first: under the prefix Windows no longer resolves "." or
    // ".." and no longer accepts '/' as a separator.
    const std::optional<std::wstring> made_full = full_path(path);
    if (!made_full) return path;  // leave it to the caller's own error path
    const std::wstring& full = *made_full;
    if (has_namespace_prefix(full)) return full;
    if (starts_with(full, kUncLead))  // \\server\share
        return std::wstring(kLongUncPrefix) + full.substr(kUncLead.size());
    return std::wstring(kLongPrefix) + full;
}

std::wstring win32_path(const std::string& utf8_path) {
    return win32_path(utf8_to_wide(utf8_path));
}

// The shell's own limit, 260 (MAX_PATH), not kPlainPathLimit: the shell takes
// a plain path up to 259 characters, and never a prefixed one, \\?\ or \\.\
// (the shell's parser refuses both: SHParseDisplayName fails on each).
bool fits_shell(const std::wstring& path) {
    return path.size() < MAX_PATH && !has_namespace_prefix(path);
}

std::wstring shell_path(const std::wstring& path) {
    if (fits_shell(path)) return path;
    const std::wstring full = win32_path(path);
    const DWORD need = GetShortPathNameW(full.c_str(), nullptr, 0);
    if (need == 0) return L"";  // missing file
    std::wstring s(need, L'\0');
    const DWORD got = GetShortPathNameW(full.c_str(), &s[0], need);
    if (got == 0 || got >= need) return L"";
    s.resize(got);
    // Drop the \\?\ that win32_path added; a \\.\ path keeps its prefix, so
    // fits_shell below refuses it.
    s = without_long_prefix(s);
    // A drive without short names hands the long path back.
    return fits_shell(s) ? s : L"";
}

bool shell_execute_ok(void* shell_execute_result) {
    return reinterpret_cast<INT_PTR>(shell_execute_result) > 32;
}

bool is_path_separator(char c) {
    return c == '\\' || c == '/';
}

std::string trim_trailing_separators(std::string path) {
    while (!path.empty() && is_path_separator(path.back())) path.pop_back();
    return path;
}

namespace {

// The spelling same_folder compares: made full, without the long-path
// prefix, and with no separator (is_path_separator) at its end. The end is
// trimmed after the path is made full, since "C:" alone names the working
// folder on drive C, not C:\.
std::wstring folder_spelling(const std::string& utf8_path) {
    const std::wstring wide = utf8_to_wide(utf8_path);
    std::wstring s = without_long_prefix(full_path(wide).value_or(wide));
    while (!s.empty() && s.back() < 0x80 && is_path_separator(static_cast<char>(s.back())))
        s.pop_back();
    return s;
}

}  // namespace

bool same_folder(const std::string& a, const std::string& b) {
    const std::wstring x = folder_spelling(a);
    const std::wstring y = folder_spelling(b);
    return CompareStringOrdinal(x.c_str(), static_cast<int>(x.size()), y.c_str(),
                                static_cast<int>(y.size()), TRUE) == CSTR_EQUAL;
}

std::string parent_folder(const std::string& path) {
    const std::string p = trim_trailing_separators(path);
    const size_t pos = p.find_last_of("\\/");
    return pos == std::string::npos ? std::string() : p.substr(0, pos);
}

std::string join_folder(const std::string& folder, const std::string& name) {
    if (folder.empty()) return name;
    const char last = folder.back();
    return (last == '\\' || last == '/') ? folder + name : folder + "\\" + name;
}

std::filesystem::path os_path(const std::filesystem::path& p) {
    return std::filesystem::path(win32_path(p.native()));
}

std::filesystem::path os_path(const std::string& utf8_path) {
    return std::filesystem::path(win32_path(utf8_path));
}

std::FILE* fopen_utf8(const std::string& utf8_path, const wchar_t* mode) {
    return _wfopen(win32_path(utf8_path).c_str(), mode);
}

bool file_exists_utf8(const std::string& utf8_path) {
    return GetFileAttributesW(win32_path(utf8_path).c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool is_directory_utf8(const std::string& utf8_path) {
    const DWORD attrs = GetFileAttributesW(win32_path(utf8_path).c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

namespace {

// One entry from one find record. list_dir and file_entry both build their
// entries here, so a file read on its own and the same file in its folder's
// listing come out alike.
DirEntry entry_from_find(const WIN32_FIND_DATAW& fd) {
    DirEntry e;
    e.name = wide_to_utf8(fd.cFileName);
    e.is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    // The find record's own size, not open_handle_size_bytes: decision D39.
    e.size = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
    e.mtime = (static_cast<uint64_t>(fd.ftLastWriteTime.dwHighDateTime) << 32) |
              fd.ftLastWriteTime.dwLowDateTime;
    return e;
}

}  // namespace

std::vector<DirEntry> list_dir(const std::string& dir_utf8) {
    std::vector<DirEntry> out;
    // The pattern is built before win32_path so the prefix rule sees its full
    // length, "\*" included.
    const std::wstring pattern = win32_path(utf8_to_wide(dir_utf8) + L"\\*");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::wstring_view name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        out.push_back(entry_from_find(fd));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

std::optional<DirEntry> file_entry(const std::string& path_utf8) {
    // The path itself, with no wildcard, so the search matches only that one
    // name and hands back its record, the one a listing of its folder holds.
    // No file name holds * or ?, so such a path names no one file. A \\?\ or
    // \\.\ prefix (both four characters) is not a wildcard.
    const std::wstring path = win32_path(path_utf8);
    const size_t from = has_namespace_prefix(path) ? kLongPrefix.size() : 0;
    if (path.find_first_of(L"*?", from) != std::wstring::npos) return std::nullopt;
    // FindExInfoBasic leaves the file's old-style short name (8.3) out of the
    // record; entry_from_find never reads it.
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW(path.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch,
                                nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return std::nullopt;
    FindClose(h);
    return entry_from_find(fd);
}

std::string exe_path_utf8() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, &buf[0], static_cast<DWORD>(buf.size()));
        if (n == 0) return "";
        if (n < buf.size()) {
            buf.resize(n);
            return wide_to_utf8(buf);
        }
        buf.resize(buf.size() * 2);  // truncated: try a bigger buffer
    }
}

std::optional<uint64_t> open_handle_size_bytes(void* win32_handle) {
    // This owns sizing a file, open or by path: open_file_size_bytes,
    // file_size_bytes and file_byte_source (so read_file_bytes) all ask it. list_dir is the
    // exception by decision D39: it keeps the size the folder listing already
    // reports, for the rescan cache, since opening every library file would
    // slow scans. GetFileSizeEx answers in 64 bits, so sizes past 2 GB and
    // 4 GB come out right. A pipe or console has no size, as a seek on one
    // has none.
    HANDLE h = static_cast<HANDLE>(win32_handle);
    if (h == nullptr || h == INVALID_HANDLE_VALUE || GetFileType(h) != FILE_TYPE_DISK)
        return std::nullopt;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart < 0) return std::nullopt;
    return static_cast<uint64_t>(size.QuadPart);
}

std::optional<uint64_t> open_file_size_bytes(std::FILE* f) {
    // Write out anything still in the stream's buffer first, so the answer
    // matches a seek to the end. On a stream opened for reading this does
    // nothing.
    if (f == nullptr || std::fflush(f) != 0) return std::nullopt;
    const int fd = _fileno(f);
    if (fd < 0) return std::nullopt;
    return open_handle_size_bytes(reinterpret_cast<void*>(_get_osfhandle(fd)));
}

uint64_t file_size_bytes(const std::string& utf8_path) {
    // No access asked, metadata only: no sharing clash even with a file
    // someone holds open exclusively. Backup semantics lets a folder open too,
    // so every path answers.
    HANDLE h = CreateFileW(win32_path(utf8_path).c_str(), 0,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    const std::optional<uint64_t> size = open_handle_size_bytes(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!size) throw KindedError(ErrorKind::SongFileMissing, "cannot read file size: " + utf8_path);
    return *size;
}

ByteSource ByteSource::from_reader(uint64_t byte_count, Reader reader) {
    ByteSource src;
    src.size = byte_count;
    src.reader_ = std::move(reader);
    return src;
}

size_t range_length(uint64_t size, uint64_t offset, size_t length) {
    const uint64_t available = offset < size ? size - offset : 0;
    return static_cast<size_t>(std::min<uint64_t>(length, available));
}

ByteSource file_byte_source(const std::string& utf8_path) {
    // Shared for reading and writing, as _wfopen's "rb" shares, so a file
    // another program holds open still reads.
    HANDLE h = CreateFileW(win32_path(utf8_path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        throw KindedError(ErrorKind::SongFileMissing, cannot_open_file_text(utf8_path));
    std::shared_ptr<void> file(h, [](void* p) { CloseHandle(static_cast<HANDLE>(p)); });
    // The size comes from the handle in 64 bits, because std::ftell returns a
    // 32-bit long on Windows and fails past 2 GB.
    const std::optional<uint64_t> size = open_handle_size_bytes(h);
    if (!size) throw KindedError(ErrorKind::SongFileMissing, "cannot read file size: " + utf8_path);

    return ByteSource::from_reader(*size, [file, total = *size](uint64_t offset, size_t length) {
        std::vector<uint8_t> buf(range_length(total, offset, length));
        size_t got = 0;
        while (got < buf.size()) {
            // ReadFile takes its position in the OVERLAPPED block, so nothing
            // seeks, and at most a DWORD of bytes per call.
            const uint64_t at = offset + got;
            OVERLAPPED ov{};
            ov.Offset = static_cast<DWORD>(at);
            ov.OffsetHigh = static_cast<DWORD>(at >> 32);
            const DWORD want = static_cast<DWORD>(
                std::min<size_t>(buf.size() - got, std::numeric_limits<DWORD>::max()));
            DWORD n = 0;
            if (!ReadFile(static_cast<HANDLE>(file.get()), buf.data() + got, want, &n, &ov) ||
                n == 0)
                break;
            got += n;
        }
        buf.resize(got);
        return buf;
    });
}

ByteSource memory_byte_source(const std::vector<uint8_t>& bytes) {
    return ByteSource::from_reader(bytes.size(), [&bytes](uint64_t offset, size_t length) {
        const size_t n = range_length(bytes.size(), offset, length);
        if (n == 0) return std::vector<uint8_t>{};
        const auto from = bytes.begin() + static_cast<std::ptrdiff_t>(offset);
        return std::vector<uint8_t>(from, from + static_cast<std::ptrdiff_t>(n));
    });
}

size_t next_piece_read(size_t last) {
    return last > std::numeric_limits<size_t>::max() / 2 ? std::numeric_limits<size_t>::max()
                                                         : last * 2;
}

std::vector<uint8_t> read_all(const ByteSource& src) {
    return src.read(0, static_cast<size_t>(src.size));
}

std::vector<uint8_t> read_file_bytes(const std::string& utf8_path) {
    return read_all(file_byte_source(utf8_path));
}

std::string read_file_text(const std::string& utf8_path) {
    std::vector<uint8_t> bytes = read_file_bytes(utf8_path);
    return std::string(bytes.begin(), bytes.end());
}

std::vector<std::string> split_command_line_utf8(const std::wstring& command_line) {
    // An empty string makes CommandLineToArgvW return the exe path instead.
    if (command_line.empty()) return {};
    int argc = 0;
    LPWSTR* wargv = CommandLineToArgvW(command_line.c_str(), &argc);
    if (wargv == nullptr) throw std::runtime_error("cannot split the command line");
    std::vector<std::string> args;
    args.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) args.push_back(wide_to_utf8(wargv[i]));
    LocalFree(wargv);
    return args;
}

std::vector<std::string> utf8_argv() {
    return split_command_line_utf8(GetCommandLineW());
}

void binary_stdio() {
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
}

}  // namespace hydra
