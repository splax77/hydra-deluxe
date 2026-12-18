// UTF-8 <-> UTF-16 conversion and UTF-8-path file helpers for Win32.
//
// Chart libraries contain non-ASCII paths (e.g. a fullwidth slash). The
// narrow CRT / std::ifstream path APIs go through the ANSI codepage on
// Windows and mangle them, so every file open routes through the wide API
// via these helpers.
//
// They also contain very long paths (nested pack folders past 260
// characters). win32_path is the one place a path is made safe for that; every
// helper here uses it, and code that must hand a path to the OS itself calls
// win32_path or os_path, never utf8_to_wide.

#ifndef HYDRA_CORE_WINSTR_H
#define HYDRA_CORE_WINSTR_H

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace hydra {

std::wstring utf8_to_wide(const std::string& s);
std::string wide_to_utf8(const std::wstring& w);

// A path ready for any wide Win32 file function, at any length. Windows caps
// ordinary paths at 260 characters unless the machine has opted in, so a long
// path is made full (GetFullPathNameW resolves ".", ".." and forward slashes,
// which the prefix would otherwise take literally) and given the \\?\ prefix
// (\\?\UNC\ for a network share), which works whatever the machine setting.
// A short path comes back as the plain wide string, so nothing changes for it.
// A path already starting \\?\ or \\.\ is left alone.
std::wstring win32_path(const std::wstring& path);
std::wstring win32_path(const std::string& utf8_path);

// Whether the Windows shell (ShellExecute, Explorer, a browser's command line)
// takes this path as it is: under 260 characters (MAX_PATH) and without a
// \\?\ or \\.\ prefix, neither of which the shell understands. The one place
// that asks; the 248 edge in win32_path answers a different question (file
// calls, where CreateDirectoryW is the tightest). ADR 0020 records both
// numbers.
bool fits_shell(const std::wstring& path);

// A path the Windows shell will take (ShellExecute, Explorer, a browser's
// command line). A path fits_shell takes comes back unchanged. Any other path
// is swapped for its short 8.3 form (C:\CLONEH~1\...), which names the same
// file. Empty when that short form still does not fit: the file is missing,
// its drive keeps no short names (Windows turns them off on most drives other
// than C:), or it is a \\.\ device path.
std::wstring shell_path(const std::wstring& path);

// Whether a ShellExecute call succeeded, from the HINSTANCE it returned (void*
// here so this header needs no windows.h): above 32 is success, 32 and below
// an error code. The one place that reads that documented rule.
bool shell_execute_ok(void* shell_execute_result);

// Whether c separates a path's parts. The one place Hydra's path helpers
// decide which characters do.
bool is_path_separator(char c);

// The path without any separators (is_path_separator) at its end. "C:\a\b\"
// gives "C:\a\b"; a path of only separators gives an empty string.
std::string trim_trailing_separators(std::string path);

// Whether two paths spell one folder: the same once Windows makes each full
// (GetFullPathNameW), any \\?\ prefix and trailing separators are dropped,
// and letter case is ignored the way Windows file names ignore it
// (CompareStringOrdinal). It reads names only, never the disk, so a junction
// or an 8.3 short name that leads to the same folder is not caught.
bool same_folder(const std::string& a, const std::string& b);

// A path's parent folder: trailing slashes or backslashes are dropped, then
// the path is cut at its last one. Empty when no separator is left (a bare
// name, or an empty path). "C:\a\b\" gives "C:\a", as the library scan has
// always worked out a song folder's root (audit finding 251).
std::string parent_folder(const std::string& path);

// A folder and a name inside it joined into one path: a backslash between
// them, none added when the folder already ends in a backslash or slash, and
// the name alone when the folder is empty. The one place a folder and a file
// name are joined (review of M6-J1a, finding 1); the library scan has always
// joined this way.
std::string join_folder(const std::string& folder, const std::string& name);

// win32_path as a std::filesystem::path, for std::filesystem calls and
// fstreams, which take a path object.
std::filesystem::path os_path(const std::filesystem::path& p);
std::filesystem::path os_path(const std::string& utf8_path);

// _wfopen with a UTF-8 path; nullptr on failure, like fopen.
std::FILE* fopen_utf8(const std::string& utf8_path, const wchar_t* mode);

bool file_exists_utf8(const std::string& utf8_path);
bool is_directory_utf8(const std::string& utf8_path);

// One entry of a folder listing ("." and ".." left out).
struct DirEntry {
    std::string name;  // UTF-8, the entry's own name
    bool is_dir = false;
    // Size and last-write time (FILETIME ticks) straight from the find data:
    // the library rescan cache's change fingerprint, at no extra stat cost.
    uint64_t size = 0;
    uint64_t mtime = 0;
};

// The entries of one folder, in the order Windows lists them. Empty when the
// folder can't be read.
std::vector<DirEntry> list_dir(const std::string& dir_utf8);

// One file's entry, read by its full path without listing its folder: the
// same name, size and time list_dir gives that file, and no file is opened.
// Empty when nothing is found there, or the path holds a wildcard (* or ?),
// which Windows would take as a search.
std::optional<DirEntry> file_entry(const std::string& path_utf8);

// This executable's full path, UTF-8, at any length (the buffer grows until
// GetModuleFileNameW stops truncating).
std::string exe_path_utf8();

// The size of a file in bytes, read from the file system (no read; the file is
// opened for its metadata only, so a file someone else holds open exclusively
// still answers). 64 bits, so sizes past 2 GB come out right. Throws
// std::runtime_error when the file can't be found.
uint64_t file_size_bytes(const std::string& utf8_path);

// The size in bytes of a file the caller already holds open, asked of the open
// file (the read position does not move). Same 64-bit answer as
// file_size_bytes, which shares its code. For a stdio stream, bytes still
// waiting in its write buffer count, as a seek to the end would count them.
// Empty when the file isn't an open disk file or Windows can't say.
std::optional<uint64_t> open_file_size_bytes(std::FILE* f);
// The same for a Win32 HANDLE (void* here so this header needs no windows.h).
std::optional<uint64_t> open_handle_size_bytes(void* win32_handle);

// The whole file's bytes, files over 2 GB included, read through
// file_byte_source. Throws std::runtime_error when the open fails or the
// file's size can't be read.
std::vector<uint8_t> read_file_bytes(const std::string& utf8_path);

// A file, or bytes in memory, read in pieces: how many bytes it holds, and up
// to `length` of them from `offset` (fewer where it ends, none at or past its
// end; the buffer is never larger than that). A container's notes sit in a
// small part of a large file, so the note loader reads only that part.
//
// A read that hands back fewer bytes than asked means the source ends there.
// That is the one end-of-source rule: a file can shrink after `size` was
// read, so a caller stops on a short read, never by comparing what it read
// with `size`.
//
// from_reader is the one way to give a source its reads. A default-built
// source has none: reading it throws std::bad_function_call.
struct ByteSource {
    using Reader = std::function<std::vector<uint8_t>(uint64_t offset, size_t length)>;

    static ByteSource from_reader(uint64_t byte_count, Reader reader);

    std::vector<uint8_t> read(uint64_t offset, size_t length) const { return reader_(offset, length); }

    uint64_t size = 0;

private:
    Reader reader_;
};

// Every byte of the source, from its start to where a read stops.
std::vector<uint8_t> read_all(const ByteSource& src);

// How many of `length` bytes from `offset` something of `size` bytes holds:
// fewer where it ends, none at or past its end. Both sources answer by it,
// and so does the .srb inflater's whole-buffer input.
size_t range_length(uint64_t size, uint64_t offset, size_t length);

// The file, opened once and held open while the source (or a copy of it)
// lives, read at any offset (past 4 GB included). Shared for reading and
// writing, as a C "rb" open is. Throws std::runtime_error when the open fails
// or the size can't be read. A read the system refuses stops early and
// returns what came before it, as fread does.
ByteSource file_byte_source(const std::string& utf8_path);

// Bytes already in memory, read the same way. `bytes` must outlive the source.
ByteSource memory_byte_source(const std::vector<uint8_t>& bytes);

// How a container read in pieces sizes its reads: the first is 64 KB, which
// holds any real .sng header or .srb metadata block and most notes streams,
// and each read after one of `last` bytes asks twice as much, so a part of n
// bytes takes a handful of reads and at most about 2n bytes come off disk.
// The sizes change only how many bytes are read, never what a load returns.
// The user's decision, ADR 0024.
constexpr size_t kFirstPieceRead = 64 * 1024;
size_t next_piece_read(size_t last);

// The whole file as text, bytes as they are (no newline translation); throws
// std::runtime_error when the open fails.
std::string read_file_text(const std::string& utf8_path);

// A command line split into arguments (CommandLineToArgvW's rules), each one
// UTF-8. Separate from utf8_argv() so tests can feed it any command line.
std::vector<std::string> split_command_line_utf8(const std::wstring& command_line);

// This process's arguments as UTF-8, argv[0] included. main()'s char** argv
// is the ANSI copy of the command line: Windows swaps each character the code
// page lacks for a look-alike (a fullwidth slash becomes '/'), so a path to a
// chart folder with such a name points somewhere else. Read arguments from
// here instead.
std::vector<std::string> utf8_argv();

// Switches stdout and stderr to binary mode, so a tool writes its bytes as
// they are: UTF-8 text and "\n" line breaks. In the default text mode the C
// runtime writes each "\n" as "\r\n". Call it before the first write.
void binary_stdio();

}  // namespace hydra

#endif  // HYDRA_CORE_WINSTR_H
