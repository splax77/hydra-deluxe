#include "stagetour/install.h"

#include <cstddef>
#include <exception>
#include <string_view>
#include <utility>
#include <vector>

#include "core/strutil.h"
#include "core/winstr.h"

namespace hydra::stagetour {

namespace {

// One entry of a Steam text file (libraryfolders.vdf, an app manifest): a
// quoted name, then either a quoted value or a block of entries in braces.
struct KvEntry {
    std::string key;
    std::string value;              // a value entry's text
    std::vector<KvEntry> children;  // a block entry's entries
    bool block = false;
};

enum class TokenKind { Text, Open, Close, End };

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;
};

// Splits a Steam text file into its quoted texts and braces. Inside a quoted
// text, a backslash before a backslash or a quote stands for that one
// character, as Steam's library list doubles each backslash of a path; any
// other backslash is kept as it is. A "//" comment runs to the end of its
// line. A text without quotes runs to the next space, brace or quote.
class Tokenizer {
public:
    explicit Tokenizer(std::string_view text) : text_(text) {}

    // Puts the next token in `out`. False, with `error` set, when the text
    // breaks off inside a quoted text.
    bool next(Token& out, std::string& error) {
        skip_space_and_comments();
        out = Token{};
        if (pos_ >= text_.size()) return true;  // TokenKind::End
        const char c = text_[pos_];
        if (c == '{') {
            ++pos_;
            out.kind = TokenKind::Open;
            return true;
        }
        if (c == '}') {
            ++pos_;
            out.kind = TokenKind::Close;
            return true;
        }
        out.kind = TokenKind::Text;
        if (c == '"') return quoted(out.text, error);
        while (pos_ < text_.size() && !is_ascii_space(text_[pos_]) && text_[pos_] != '{' &&
               text_[pos_] != '}' && text_[pos_] != '"')
            out.text += text_[pos_++];
        return true;
    }

private:
    void skip_space_and_comments() {
        while (pos_ < text_.size()) {
            if (is_ascii_space(text_[pos_])) {
                ++pos_;
            } else if (text_.substr(pos_, 2) == "//") {
                while (pos_ < text_.size() && text_[pos_] != '\n') ++pos_;
            } else {
                return;
            }
        }
    }

    bool quoted(std::string& out, std::string& error) {
        ++pos_;  // the opening quote
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') return true;
            if (c == kEscape && pos_ < text_.size() && (text_[pos_] == kEscape || text_[pos_] == '"')) {
                out += text_[pos_++];
                continue;
            }
            out += c;
        }
        error = "a quoted text never ends";
        return false;
    }

    // The character that starts an escape inside a quoted text.
    static constexpr char kEscape = '\\';

    std::string_view text_;
    size_t pos_ = 0;
};

// Reads entries up to the closing brace of the block they sit in (depth above
// zero) or the end of the file (depth zero).
bool read_entries(Tokenizer& tokens, int depth, std::vector<KvEntry>& out, std::string& error) {
    for (;;) {
        Token name;
        if (!tokens.next(name, error)) return false;
        if (name.kind == TokenKind::End) {
            if (depth == 0) return true;
            error = "a block opened with { is never closed";
            return false;
        }
        if (name.kind == TokenKind::Close) {
            if (depth > 0) return true;
            error = "a } closes no block";
            return false;
        }
        if (name.kind == TokenKind::Open) {
            error = "a { has no name before it";
            return false;
        }
        KvEntry entry;
        entry.key = std::move(name.text);
        Token value;
        if (!tokens.next(value, error)) return false;
        if (value.kind == TokenKind::Text) {
            entry.value = std::move(value.text);
        } else if (value.kind == TokenKind::Open) {
            entry.block = true;
            if (!read_entries(tokens, depth + 1, entry.children, error)) return false;
        } else {
            error = "\"" + entry.key + "\" has no value";
            return false;
        }
        out.push_back(std::move(entry));
    }
}

// The file at `path` read as Steam text entries. False, with `error` set to a
// plain reason, when it can't be read or isn't in that form.
bool read_steam_file(const std::string& path, std::vector<KvEntry>& out, std::string& error) {
    std::string text;
    try {
        text = read_file_text(path);
    } catch (const std::exception&) {
        error = path + " could not be read";
        return false;
    }
    Tokenizer tokens(text);
    std::string why;
    if (!read_entries(tokens, 0, out, why)) {
        error = path + " could not be read: " + why;
        return false;
    }
    return true;
}

// The first entry named `key` among `entries`, or null. Names are compared
// ignoring ASCII case.
const KvEntry* find_entry(const std::vector<KvEntry>& entries, std::string_view key) {
    for (const KvEntry& e : entries)
        if (equals_ci(e.key, key)) return &e;
    return nullptr;
}

InstallSearch not_found(std::string reason) {
    InstallSearch out;
    out.reason = std::move(reason);
    return out;
}

// The install folder the app manifest at `manifest` names, inside `library`.
InstallSearch install_from_manifest(const std::string& library, const std::string& manifest) {
    std::vector<KvEntry> entries;
    std::string error;
    if (!read_steam_file(manifest, entries, error)) return not_found(error);
    const KvEntry* app = find_entry(entries, "AppState");
    const KvEntry* installdir =
        (app != nullptr && app->block) ? find_entry(app->children, "installdir") : nullptr;
    if (installdir == nullptr || installdir->block || installdir->value.empty())
        return not_found(manifest + " names no install folder.");
    const KvEntry* build = find_entry(app->children, "buildid");
    if (build == nullptr || build->block || build->value.empty())
        return not_found(manifest + " names no build id.");
    InstallSearch out;
    out.folder =
        join_folder(join_folder(join_folder(library, "steamapps"), "common"), installdir->value);
    out.build_id = build->value;
    return out;
}

}  // namespace

InstallSearch find_install(const std::string& steam_folder) {
    const std::string list = join_folder(join_folder(steam_folder, "steamapps"), "libraryfolders.vdf");
    if (!file_exists_utf8(list))
        return not_found("Steam's library list was not found at " + list + ".");
    std::vector<KvEntry> entries;
    std::string error;
    if (!read_steam_file(list, entries, error)) return not_found(error);

    std::vector<std::string> libraries;
    if (const KvEntry* root = find_entry(entries, "libraryfolders"); root != nullptr && root->block) {
        for (const KvEntry& library : root->children) {
            if (!library.block) continue;  // a plain value, not a library's block
            const KvEntry* path = find_entry(library.children, "path");
            if (path != nullptr && !path->block && !path->value.empty())
                libraries.push_back(path->value);
        }
    }
    if (libraries.empty()) return not_found(list + " lists no Steam library folder.");

    const std::string manifest_name = "appmanifest_" + std::string(kStageTourAppId) + ".acf";
    for (const std::string& library : libraries) {
        const std::string manifest = join_folder(join_folder(library, "steamapps"), manifest_name);
        if (file_exists_utf8(manifest)) return install_from_manifest(library, manifest);
    }
    std::string searched;
    for (const std::string& library : libraries) searched += (searched.empty() ? "" : ", ") + library;
    return not_found("Stage Tour is not installed in any Steam library listed in " + list +
                     ": none of them (" + searched + ") holds " + manifest_name + ".");
}

namespace {

// `path` split at its last folder separator, trailing separators dropped
// first: the folder above it and its own name. The folder is empty when
// `path` has no separator.
std::pair<std::string, std::string> split_last(std::string path) {
    while (!path.empty() && (path.back() == '\\' || path.back() == '/')) path.pop_back();
    const size_t cut = path.find_last_of("\\/");
    if (cut == std::string::npos) return {std::string(), path};
    return {path.substr(0, cut), path.substr(cut + 1)};
}

}  // namespace

std::string steam_build_id_for_folder(const std::string& install_folder) {
    const auto [common, name] = split_last(install_folder);
    const auto [steamapps, common_name] = split_last(common);
    const auto [library, steamapps_name] = split_last(steamapps);
    if (name.empty() || library.empty() || !equals_ci(common_name, "common") ||
        !equals_ci(steamapps_name, "steamapps"))
        return {};
    const std::string manifest =
        join_folder(steamapps, "appmanifest_" + std::string(kStageTourAppId) + ".acf");
    if (!file_exists_utf8(manifest)) return {};
    const InstallSearch found = install_from_manifest(library, manifest);
    if (!found.found()) return {};
    // The manifest is for this folder only when it names it.
    if (!equals_ci(split_last(found.folder).second, name)) return {};
    return found.build_id;
}

}  // namespace hydra::stagetour
