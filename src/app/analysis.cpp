#include "app/analysis.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <numeric>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include "app/display_format.h"  // kFactSeparator
#include "app/dynamics_breakdown.h"
#include "app/preview_source.h"  // ini_delay_ms, sng_metadata_delay_ms
#include "app/song_length.h"   // stated_length_ms, song_length_ms
#include "app/user_messages.h"  // plain_error
#include "app/work_pool.h"
#include "core/error_kind.h"
#include "core/md5.h"
#include "core/strutil.h"
#include "core/winstr.h"
#include "parse/srb.h"
#include "parse/chart_files.h"
#include "parse/sng.h"
#include "parse/text_decode.h"
#include "search/pather.h"
#include "store/chart_index.h"

namespace hydra::app {

namespace {

// Folder listings, directory checks and folder-and-name joins come from
// core/winstr (list_dir, is_directory_utf8, join_folder), which handle paths
// of any length.

// os.path.relpath(target, base), for the folders this walk already knows are
// nested under `base` (or equal to it). Falls back to the raw target for any
// path that isn't, which discover_charts's own walk never produces.
std::string relpath(const std::string& target, const std::string& base) {
    const std::string t = trim_trailing_separators(target);
    const std::string b = trim_trailing_separators(base);
    if (t == b) return ".";
    if (t.size() > b.size() && t.compare(0, b.size(), b) == 0 &&
        is_path_separator(t[b.size()]))
        return t.substr(b.size() + 1);
    return t;
}

// ---- A chart file's MD5 ----------------------------------------------------
//
// The MD5 itself is core/md5's; which bytes make a chart's id is
// song_id_read's rule (below). A file is streamed in chunks instead of read
// into one buffer, with the algorithm provider opened once per scan worker
// instead of once per file.

std::string stream_md5(const Md5Provider& md5, const std::string& path) {
    FILE* f = fopen_utf8(path, L"rb");
    if (f == nullptr) throw KindedError(ErrorKind::SongFileMissing, cannot_open_file_text(path));
    std::unique_ptr<FILE, int (*)(FILE*)> closer(f, &std::fclose);

    Md5Hash hash(md5);
    // One read buffer per thread, reused for every file that thread hashes:
    // a fresh zero-filled megabyte per file cost the library scan real time.
    thread_local std::vector<uint8_t> buf(1 << 20);
    size_t got;
    while ((got = std::fread(buf.data(), 1, buf.size(), f)) > 0) hash.feed(buf.data(), got);
    return hash.hex();
}

// ---- song.ini metadata -----------------------------------------------------
//
// The name, artist, charter, album, song_length and delay keys, and the drum
// keys chart_drum_keys reads, read through
// read_song_ini_keys (the one song.ini reader, shared with the Preview's
// delay). Its declaration in analysis.h says which lines count.

ChartMeta read_metadata_ini(const std::string& path) {
    const std::map<std::string, std::string> ini = read_song_ini_keys(path);

    ChartMeta out;
    if (auto it = ini.find("name"); it != ini.end()) out.title = it->second;
    if (auto it = ini.find("artist"); it != ini.end()) out.artist = it->second;
    // Only `charter`, never the `frets` alias: some inis carry both with
    // different values.
    if (auto it = ini.find("charter"); it != ini.end()) out.charter = it->second;
    if (auto it = ini.find("album"); it != ini.end()) out.album = it->second;
    if (auto it = ini.find("song_length"); it != ini.end())
        out.timing.length_ms = stated_length_ms_of_text(it->second);
    out.timing.delay_ms = ini_delay_ms(ini);
    // The drum keys from the same map, so a batch need not open the file again.
    out.drum_keys = chart_drum_keys(ini);
    return out;
}

// ---- .sng metadata --------------------------------------------------------
//
// Parses the metadata block from sng_read_head's bytes (the file's header
// through its file table), never the audio after it. On a truncated buffer
// the bounds checks stop early and missing keys stay empty.

ChartMeta parse_sng_metadata(const std::vector<uint8_t>& buf) {
    ChartMeta out;
    const std::vector<std::pair<std::string, std::string>> pairs = sng_read_metadata(buf);
    for (const auto& [raw_key, value] : pairs) {
        const std::string key = to_lower_ascii(raw_key);
        if (key == "name") out.title = value;
        else if (key == "artist") out.artist = value;
        else if (key == "charter") out.charter = value;
        else if (key == "album") out.album = value;
        else if (key == "song_length") out.timing.length_ms = stated_length_ms_of_text(value);
    }
    out.timing.delay_ms = sng_metadata_delay_ms(pairs);
    return out;
}

// ---- .srb metadata --------------------------------------------------------
//
// Clone Hero's bundled songs (see parse/srb.h for the reverse-engineered
// container layout). srb_read_metadata reads the metadata block; the scan
// reads it once for the song's id and its names (song_id_read), and
// read_chart_meta for one chart's names and stated length. A .srb states no
// delay.

ChartMeta srb_chart_meta(const SrbMetadataRead& read) {
    ChartMeta out;
    if (read.parsed) {
        const SrbMetadata& md = read.fields;
        if (!md.name.empty()) out.title = md.name;
        out.artist = md.artist;
        out.charter = md.charter;
        out.album = md.album;
        if (md.song_length_ms) out.timing.length_ms = stated_length_ms(*md.song_length_ms);
    }
    return out;
}

// For read_chart_meta: any parse failure leaves the fields empty,
// matching the .sng path.
ChartMeta parse_srb_metadata(const ByteSource& src) {
    try {
        return srb_chart_meta(srb_read_metadata(src));
    } catch (const std::exception&) {
        return {};  // Corrupt/truncated container: keep the defaults.
    }
}

// ---- discovery ----------------------------------------------------------
//
// Two stages. Enumerate: walk_folders lists every folder once (no file
// contents touched) on batch_worker_count() threads, then replays the
// serial walk's order over what it found, collecting every chart-bearing
// folder's pending work. Read: a batch_worker_count() thread pool hashes the
// chart files and reads their metadata, short-circuiting through the rescan
// cache when a chart's fingerprint is unchanged (sig_unchanged). Results keep the
// walk's order.

// One chart the walk found, before any of its bytes have been read. Folder
// charts are a notes.mid/.chart plus a song.ini; .sng and .srb are standalone
// archives with embedded metadata.
enum class ChartKind { Folder, Sng, Srb };

struct PendingChart {
    ChartKind kind = ChartKind::Folder;
    std::string notes_path;  // the hashed file: notes.mid/.chart, .sng, or .srb
    std::string ini_path;    // empty for archives
    std::string rootfolder;
    store::ChartFingerprint sig;
    uint64_t size = 0;  // the hashed file's listed size: the read stage starts big files first
};

// The rescan cache's key: sizes and mtimes, so an unchanged file is not read
// again, and its stored row is kept as the scan that read it wrote it.
store::ChartFingerprint sig_of(const DirEntry& notes, const DirEntry* ini) {
    std::string sig = std::to_string(notes.size) + ":" + std::to_string(notes.mtime);
    if (ini) sig += ":" + std::to_string(ini->size) + ":" + std::to_string(ini->mtime);
    return store::ChartFingerprint::from_text(std::move(sig));
}

// The rescan cache's one "unchanged" test: a fingerprint was stored that can
// show anything (store::sig_can_show_unchanged) and the files on disk still
// give the same one. The scan's cache lookup and chart_changed_since both ask it.
bool sig_unchanged(const store::ChartFingerprint& stored, const store::ChartFingerprint& now) {
    return store::sig_can_show_unchanged(stored) && stored == now;
}

// The kind of chart a file is, by its name. Anything that is not an archive
// can only be a folder chart's notes file.
ChartKind chart_kind_of(const std::string& name) {
    switch (chart_format_of(name)) {
        case ChartFormat::Sng: return ChartKind::Sng;
        case ChartFormat::Srb: return ChartKind::Srb;
        default: return ChartKind::Folder;
    }
}

// ---- the song id ----------------------------------------------------------
//
// A chart's id (its hyhash) is the id Clone Hero gives the song: the one its
// song cache, its saved scores and dmleaderboards key the song by. The checks
// against the game's songcache.bin are CR-10 to CR-12 in
// docs/clone-hero/01-reading-a-chart.md:
//   a folder chart: the MD5 of its notes file;
//   a .sng:         the MD5 of the notes file inside it (sng_read_notes),
//                   never of the whole container;
//   a .srb:         the checksum its metadata stores. It does not always equal
//                   the MD5 of the notes stream, so it is read, never
//                   recomputed.

// What one read of a chart file gives: its id, and for a .sng or .srb the
// names and timing its metadata holds (a folder chart's come from its
// song.ini, which the caller reads).
struct SongIdRead {
    store::ChartHash md5;
    ChartMeta meta;
};

// The one reader of a chart file's id, for the scan and hash_chart_file.
// Throws when the file cannot be read or holds no id (a .sng with no notes
// file, a .srb whose metadata ends before its checksum).
SongIdRead song_id_read(const Md5Provider& md5, ChartKind kind, const std::string& path) {
    SongIdRead out;
    switch (kind) {
        case ChartKind::Folder:
            out.md5 = store::ChartHash::from_digest_hex(stream_md5(md5, path));
            break;
        case ChartKind::Sng: {
            const ByteSource src = file_byte_source(path);
            const std::vector<uint8_t> head = sng_read_head(src);
            const SngNotes notes = sng_read_notes(src, head);
            Md5Hash hash(md5);
            hash.feed(notes.bytes.data(), notes.bytes.size());
            out.md5 = store::ChartHash::from_digest_hex(hash.hex());
            out.meta = parse_sng_metadata(head);
            break;
        }
        case ChartKind::Srb: {
            const SrbMetadataRead read = srb_read_metadata(file_byte_source(path));
            if (!read.fields.checksum)
                throw KindedError(ErrorKind::ChartUnreadable,
                                  "SRB metadata ends before its checksum: " + path);
            out.md5 = store::ChartHash::from_digest_hex(hex_lower(read.fields.checksum->data(), 16));
            out.meta = srb_chart_meta(read);
            break;
        }
    }
    return out;
}

// One chart file in its folder's listing, as the scan records it: its kind,
// its path, the song.ini that goes with a folder chart, and the fingerprint
// of the files that make it up. Nothing when a folder chart has no song.ini.
// The walk and chart_files_sig both ask this, so which files go into a
// fingerprint is decided here once. The rootfolder is the caller's to fill.
std::optional<PendingChart> pending_chart_of(const std::string& dir, const DirEntry& chart,
                                             const std::vector<DirEntry>& listing) {
    PendingChart pc;
    pc.kind = chart_kind_of(chart.name);
    pc.notes_path = join_folder(dir, chart.name);
    const DirEntry* ini = nullptr;
    if (pc.kind == ChartKind::Folder) {
        ini = find_song_ini(listing);
        if (!ini) return std::nullopt;
        pc.ini_path = join_folder(dir, ini->name);
    }
    pc.sig = sig_of(chart, ini);
    pc.size = chart.size;
    return pc;
}

}  // namespace

// The scan's own reader (song_id_read), so the result here always matches the
// hyhash already stored in the results/charts rows for that chart.
store::ChartHash hash_chart_file(const std::string& path) {
    try {
        Md5Provider md5;
        return song_id_read(md5, chart_kind_of(path), path).md5;
    } catch (const std::exception&) {
        return {};
    }
}

store::ChartHash loader_chart_id(const std::string& notespath, const ChartReading& reading,
                                 FillDeadlineRule fills) {
    if (!load_needs_chart_id(reading, fills)) return {};
    return hash_chart_file(notespath);
}

store::ChartFingerprint chart_files_sig(const std::string& notespath) {
    // The same listing the scan's walk reads, so the fingerprint comes from
    // the same find data the stored one was made from.
    const std::string dir = parent_folder(notespath);
    const std::vector<DirEntry> entries = list_dir(dir);
    for (const DirEntry& e : entries)
        if (!e.is_dir && join_folder(dir, e.name) == notespath) {
            const std::optional<PendingChart> now = pending_chart_of(dir, e, entries);
            return now ? now->sig : store::ChartFingerprint();
        }
    return {};
}

store::ChartFingerprint chart_files_sig_at(const std::string& notespath,
                                           const std::string& ini_path) {
    // Each file's own entry, the same find data a listing gives it, handed to
    // the one fingerprint rule. A folder found at either path is no file.
    const std::optional<DirEntry> notes = file_entry(notespath);
    const std::optional<DirEntry> ini = file_entry(ini_path);
    if (!notes || notes->is_dir || !ini || ini->is_dir) return {};
    return sig_of(*notes, &*ini);
}

std::optional<ChartDrumKeys> batch_known_keys(const ScanItem& item, BatchItems from) {
    if (!item.drum_keys) return std::nullopt;
    switch (from) {
        case BatchItems::ThisRunsScan: return item.drum_keys;
        case BatchItems::StoredLibrary:
            if (item.ini_path.empty()) return std::nullopt;
            if (!sig_unchanged(item.sig, chart_files_sig_at(item.notespath, item.ini_path)))
                return std::nullopt;
            return item.drum_keys;
    }
    return std::nullopt;
}

std::optional<ChartNow> chart_changed_since(const std::string& notespath,
                                            const store::ChartFingerprint& stored_sig) {
    // One listing, and the sig before the hash, as the scan reads them.
    const store::ChartFingerprint now = chart_files_sig(notespath);
    if (sig_unchanged(stored_sig, now)) return std::nullopt;
    return ChartNow{hash_chart_file(notespath), now};
}

store::ChartHash normalize_chart_hash(std::string_view hash) {
    return store::ChartHash(to_lower_ascii(hash));
}

std::optional<std::string> save_scan_as_library(store::RecordStore& store,
                                                const std::vector<ScanItem>& items) {
    try {
        store.rebuild_chart_library(items);
    } catch (const std::exception& e) {
        return plain_error_block(e);
    }
    return std::nullopt;
}

std::optional<std::string> first_missing_chart_folder(
    const std::vector<std::string>& chartfolders) {
    for (const std::string& folder : chartfolders)
        if (!is_directory_utf8(folder)) return folder;
    return std::nullopt;
}

store::ChartLibraryCache load_scan_cache(store::RecordStore& store) {
    try {
        return store.chart_library_cache();
    } catch (const std::exception&) {
        return {};  // no cache is only a slower scan
    }
}

ChartMeta read_chart_meta(const std::string& notespath) {
    switch (chart_kind_of(notespath)) {
        case ChartKind::Sng: return parse_sng_metadata(sng_read_head(file_byte_source(notespath)));
        case ChartKind::Srb: return parse_srb_metadata(file_byte_source(notespath));
        case ChartKind::Folder: break;
    }
    const std::string ini = find_song_ini(parent_folder(notespath));
    if (ini.empty()) return {};
    return read_metadata_ini(ini);
}

store::ChartTimingMeta read_chart_timing_meta(const std::string& notespath) {
    return read_chart_meta(notespath).timing;
}

store::ChartTimingMeta chart_timing_meta(const std::optional<store::ChartTimingMeta>& scanned,
                                         const std::string& notespath) {
    return scanned ? *scanned : read_chart_timing_meta(notespath);
}

namespace {

// One folder's share of the walk: the charts it holds, in the order the walk
// records them, and its subfolders' paths in listing order. Which root the
// folder belongs to is the replay's to decide (walk_folders), so the charts
// leave here without a rootfolder.
void scan_folder(const std::string& dir, const std::vector<DirEntry>& entries,
                 std::vector<PendingChart>& charts, std::vector<std::string>& subpaths) {
    std::vector<const DirEntry*> found_archives;
    std::vector<const DirEntry*> subdirs;
    for (const DirEntry& e : entries) {
        if (e.is_dir) {
            subdirs.push_back(&e);
            continue;
        }
        if (chart_kind_of(e.name) != ChartKind::Folder) found_archives.push_back(&e);
    }

    const auto add_chart = [&](const DirEntry& chart) {
        std::optional<PendingChart> pc = pending_chart_of(dir, chart, entries);
        if (pc) charts.push_back(std::move(*pc));
    };
    if (const DirEntry* notes = pick_notes_entry(entries)) add_chart(*notes);
    for (const DirEntry* archive : found_archives) add_chart(*archive);

    for (const DirEntry* sub : subdirs) subpaths.push_back(join_folder(dir, sub->name));
}

// One folder the walk listed, filled in by whichever thread listed it.
struct WalkNode {
    std::string dir;
    std::vector<PendingChart> charts;
    std::vector<std::string> subpaths;  // in listing order
    std::string error;
};

// discover_charts' first stage. batch_worker_count() threads list folders,
// the calling thread among them, each folder exactly once. The calling
// thread reports the folder count whenever it finishes a folder, so
// on_folders still fires on the caller only. Once every folder is listed,
// the serial walk runs over the listings in memory, so charts and errors come
// out in its order: a stack seeded with the roots, each popped folder's
// charts, then its unvisited subfolders pushed in listing order.
void walk_folders(const std::vector<std::string>& rootfolders, const ScanCallbacks& callbacks,
                  std::vector<PendingChart>& pending, std::vector<std::string>& errors) {
    const std::atomic<bool>* cancel = callbacks.cancel;

    std::deque<WalkNode> nodes;  // references stay valid across push_back
    std::vector<size_t> roots;   // every root that is a folder, each folder once
    std::unordered_map<std::string, size_t> node_of;  // a subfolder's path -> its node
    std::unordered_set<std::string> visited;           // roots and listed subfolders
    for (const std::string& root : rootfolders) {
        // A folder given again, in any spelling (same_folder), is walked only
        // from its first one, so its charts are listed once.
        const bool repeat = std::any_of(roots.begin(), roots.end(), [&](size_t idx) {
            return same_folder(nodes[idx].dir, root);
        });
        if (!repeat && is_directory_utf8(root)) {
            nodes.push_back(WalkNode{root, {}, {}, {}});
            roots.push_back(nodes.size() - 1);
        }
        visited.insert(root);
    }

    std::mutex mu;  // guards nodes, node_of, visited, unlisted, listing and stop
    std::condition_variable cv;
    std::vector<size_t> unlisted(roots);  // a stack, as the serial walk's was
    size_t listing = 0;                   // folders being listed right now
    bool stop = false;                    // the calling thread threw
    int reported = 0;                     // the calling thread's last on_folders value
    const auto walk = [&](bool reports) {
        std::unique_lock<std::mutex> lock(mu);
        for (;;) {
            cv.wait(lock, [&] { return stop || !unlisted.empty() || listing == 0; });
            if (stop || unlisted.empty() || (cancel && cancel->load())) return;
            const size_t idx = unlisted.back();
            unlisted.pop_back();
            ++listing;
            const std::string dir = nodes[idx].dir;
            lock.unlock();

            std::vector<PendingChart> charts;
            std::vector<std::string> subpaths;
            std::string error;
            try {
                scan_folder(dir, list_dir(dir), charts, subpaths);
            } catch (const std::exception& e) {
                // The charts found so far stay; the folder's subfolders are
                // not walked.
                error = plain_error_line(e);
                subpaths.clear();
            }

            lock.lock();
            WalkNode& node = nodes[idx];
            node.charts = std::move(charts);
            node.error = std::move(error);
            node.subpaths = std::move(subpaths);
            for (const std::string& sub : node.subpaths) {
                if (!visited.insert(sub).second) continue;
                nodes.push_back(WalkNode{sub, {}, {}, {}});
                node_of.emplace(sub, nodes.size() - 1);
                unlisted.push_back(nodes.size() - 1);
            }
            --listing;
            cv.notify_all();
            const int seen = static_cast<int>(visited.size());
            if (reports && callbacks.on_folders && seen > reported) {
                reported = seen;
                lock.unlock();
                callbacks.on_folders(seen);
                lock.lock();
            }
        }
    };

    std::vector<std::thread> helpers;
    try {
        for (int t = 1; t < batch_worker_count(); ++t) helpers.emplace_back(walk, false);
        walk(true);
    } catch (...) {
        {
            std::lock_guard<std::mutex> lock(mu);
            stop = true;
        }
        cv.notify_all();
        for (std::thread& t : helpers) t.join();
        throw;
    }
    for (std::thread& t : helpers) t.join();
    // A helper may have listed the last folders after the caller's last report.
    const int total = static_cast<int>(visited.size());
    if (callbacks.on_folders && total > reported) callbacks.on_folders(total);

    // The serial walk, over the listings. Its own visited set decides which
    // parent walks a folder, and so which root the folder belongs to (the
    // root its charts' rootfolder is relative to), so even roots that reach
    // one folder twice replay exactly. Which thread listed the folder first
    // plays no part.
    std::unordered_set<std::string> walked(rootfolders.begin(), rootfolders.end());
    std::vector<std::pair<size_t, std::string>> stack;  // a node and the root it was reached from
    for (const size_t idx : roots) stack.emplace_back(idx, nodes[idx].dir);
    while (!stack.empty()) {
        const auto [idx, origin] = std::move(stack.back());
        stack.pop_back();
        WalkNode& node = nodes[idx];
        if (!node.error.empty()) errors.push_back(std::move(node.error));
        // A chart's rootfolder is the folder that holds the song, relative to
        // its root. A folder chart's song is node.dir itself, so that is its
        // parent; an archive is the song, so that is node.dir.
        const std::string folder_chart_root = relpath(parent_folder(node.dir), origin);
        const std::string archive_root = relpath(node.dir, origin);
        for (PendingChart& pc : node.charts) {
            pc.rootfolder = pc.kind == ChartKind::Folder ? folder_chart_root : archive_root;
            pending.push_back(std::move(pc));
        }
        for (const std::string& sub : node.subpaths) {
            if (!walked.insert(sub).second) continue;
            const auto it = node_of.find(sub);
            if (it != node_of.end()) stack.emplace_back(it->second, origin);  // absent only after a cancel
        }
    }
}

}  // namespace

std::pair<std::vector<ScanItem>, std::vector<std::string>> discover_charts(
    const std::vector<std::string>& rootfolders, const ScanCallbacks& callbacks,
    const store::ChartLibraryCache& cache) {
    std::vector<std::string> errors;
    const std::atomic<bool>* cancel = callbacks.cancel;

    // ---- stage 1: enumerate ------------------------------------------------
    std::vector<PendingChart> pending;
    walk_folders(rootfolders, callbacks, pending, errors);

    // ---- stage 2: read (hash + metadata), parallel -------------------------
    int total = static_cast<int>(pending.size());
    if (callbacks.on_charts) callbacks.on_charts(0, total, 0);

    std::vector<std::optional<ScanItem>> results(pending.size());
    if (total > 0 && !(cancel && cancel->load())) {
        struct ReadNote {
            bool cached = false;
            std::string error;
        };
        int done = 0, cached_count = 0;
        // The biggest files start first, so a huge archive the walk found
        // last does not hash alone at the end. Each result still lands at its
        // walk position (results[i]).
        std::vector<size_t> order(pending.size());
        std::iota(order.begin(), order.end(), size_t{0});
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            return pending[a].size > pending[b].size;
        });
        run_work_pool<ReadNote>(
            pending.size(), batch_worker_count(), cancel,
            [&](size_t k) {
                const size_t i = order[k];
                // One CNG provider per worker thread, reused across every file
                // it hashes and closed when the worker exits. Created lazily
                // so an all-cache-hits rescan never touches CNG at all.
                thread_local std::optional<Md5Provider> md5;

                const PendingChart& pc = pending[i];
                ReadNote note;
                try {
                    auto it = cache.find(pc.notes_path);
                    // A folder chart's stored entry without keys (a click's
                    // reidentify_chart empties them) is read again, so this
                    // scan fills them.
                    if (it != cache.end() && sig_unchanged(it->second.sig, pc.sig) &&
                        (pc.kind != ChartKind::Folder || it->second.drum_keys)) {
                        // The stored entry, with where the walk found it now.
                        ScanItem item = it->second;
                        item.notespath = pc.notes_path;
                        item.rootfolder = pc.rootfolder;
                        item.sig = pc.sig;
                        results[i] = std::move(item);
                        note.cached = true;
                    }
                    if (!results[i]) {
                        if (!md5) md5.emplace();
                        ScanItem item;
                        SongIdRead read = song_id_read(*md5, pc.kind, pc.notes_path);
                        item.md5 = std::move(read.md5);
                        ChartMeta meta = pc.kind == ChartKind::Folder
                                             ? read_metadata_ini(pc.ini_path)
                                             : std::move(read.meta);
                        item.title = std::move(meta.title);
                        item.artist = std::move(meta.artist);
                        item.charter = std::move(meta.charter);
                        item.album = std::move(meta.album);
                        item.timing = meta.timing;
                        item.drum_keys = meta.drum_keys;
                        item.ini_path = pc.ini_path;
                        item.notespath = pc.notes_path;
                        item.rootfolder = pc.rootfolder;
                        item.sig = pc.sig;
                        results[i] = std::move(item);
                    }
                } catch (const std::exception& e) {
                    note.error = plain_error_line(e);
                }
                return note;
            },
            // Progress and error callbacks fire here, on the calling thread
            // only, as they do for run_batch.
            [&](ReadNote&& note) {
                ++done;
                if (note.cached) ++cached_count;
                if (!note.error.empty()) errors.push_back(std::move(note.error));
                if (callbacks.on_charts) callbacks.on_charts(done, total, cached_count);
            });
    }

    std::vector<ScanItem> scanitems;
    scanitems.reserve(results.size());
    for (std::optional<ScanItem>& r : results) {
        if (!r) continue;
        // The one stored fallback for each field, whichever source produced
        // it: a fresh song.ini, .sng or .srb read, or the rescan cache holding
        // an older scan's blank or kOldTitlePlaceholder. What a screen shows is
        // decided later by display_title, display_artist and display_charter;
        // a stored "<unknown artist>" shows as "(unknown)" (D56 item 2). Each
        // field is trimmed here once, before its fallback, whatever the file
        // format (D114 item 15). The album has no fallback (display_album).
        r->title = title_or_unknown(trim(r->title));
        r->artist = artist_or_unknown(trim(r->artist));
        r->charter = charter_or_unknown(trim(r->charter));
        r->album = trim(r->album);
        scanitems.push_back(std::move(*r));
    }
    return {scanitems, errors};
}

std::pair<std::vector<ScanItem>, std::vector<std::string>> discover_charts(
    const std::vector<std::string>& rootfolders, const ScanCallbacks& callbacks) {
    return discover_charts(rootfolders, callbacks, store::ChartLibraryCache{});
}

// ---- analysis -------------------------------------------------------------

AnalysisResult analyze_chart_file(const std::string& filepath,
                                  const AnalysisSettings& settings,
                                  const std::function<void(float)>& on_progress,
                                  const std::optional<ChartDrumKeys>& known_keys) {
    // A chart with no charting at the asked difficulty (no Hard charting is
    // the common case) throws NoNotesError, which names that difficulty.
    // With Note Shuffle on, a chart the game freezes on throws
    // NoteShuffleFreezes here, and gets no path (D104 item 5). The chart's id
    // goes to the loader, which needs it for 1.0's Note Shuffle.
    Song song = load_songpath_with_notes(
        filepath, settings.reading(), settings.rules, settings.fill_rule,
        loader_chart_id(filepath, settings.reading(), settings.fill_rule).text(), known_keys);
    HydraRecord record = analyze_chart(song, settings, on_progress);
    return AnalysisResult{std::move(record), std::move(song)};
}

ChartAnalyzer chart_file_analyzer() {
    return [](const std::string& path, const AnalysisSettings& settings,
              const std::function<void(float)>& on_progress,
              const std::optional<ChartDrumKeys>& known_keys) {
        return analyze_chart_file(path, settings, on_progress, known_keys);
    };
}

std::function<void(float)> stop_on_cancel(const std::atomic<bool>* cancel) {
    if (!cancel) return {};
    return [cancel](float) {
        if (cancel->load(std::memory_order_relaxed)) throw AnalysisCancelled{};
    };
}

// ---- batch runner -----------------------------------------------------

int workers_for_threads(unsigned int hardware_threads) {
    const int workers = static_cast<int>(hardware_threads);
    return std::max(1, workers);
}

int batch_worker_count() { return workers_for_threads(std::thread::hardware_concurrency()); }

std::string batch_counts_text(int analyzed, int failed, int skipped) {
    return counted(analyzed, "analyzed", "analyzed") + kFactSeparator +
           counted(failed, "failed", "failed") + kFactSeparator +
           counted(skipped, "skipped", "skipped") + " (already had a result)";
}

std::string batch_cant_analyze_text(int64_t rows) {
    return group_thousands(rows) + " of these can't be analyzed. Check the box to try them again.";
}

namespace {

struct WorkResult {
    ScanItem item;
    // The scan rows this chart settles: BatchPlan::rows (D76).
    int rows = 1;
    // The chart's record, made on the worker, so the consumer only writes.
    // A failed chart whose failure the store remembers carries its failure
    // record here (prepare_failed_chart), and is saved like a result. A save
    // that fails clears it, so the group's retry passes it by.
    std::optional<store::PreparedRecord> row;
    // A failed chart, from its analysis or its save: record_failure fills
    // these in from the exception while its type is still known (the
    // sentence is plain_error's, the error is plain_error_detail's).
    bool failed = false;
    std::string sentence;
    std::string error;
    // The search stopped at a cancel: neither a result nor a failure.
    bool cancelled = false;
};

// The one way a chart becomes a failure, from its analysis or its save.
void record_failure(WorkResult& wr, const std::exception& e) {
    wr.failed = true;
    wr.sentence = plain_error(e);
    wr.error = plain_error_detail(e);
}

// Saves one analyzed chart: inside the store's open save group when there is
// one, alone otherwise. A save that fails makes this chart a failure, and the
// batch goes on with the next one (D71, ER2 open question 5). The exception
// is a failure that lost the whole group (RecordStore::save_group_lost): it
// says nothing about this chart yet, so the chart stays unfailed and is saved
// again alone with the rest of its group (D86 item 1). A stored failure whose
// save fails stays failed with its analysis's sentence, which says more than
// the save's.
void save_result(store::RecordStore& store, WorkResult& wr) {
    try {
        store.save(*wr.row);
    } catch (const std::exception& e) {
        if (store.save_group_lost()) return;
        if (!wr.failed) record_failure(wr, e);
        wr.row.reset();
    }
}

// Sets `completed` after `analyzed` or `failed` changed.
void total_up(BatchProgress& progress) { progress.completed = progress.analyzed + progress.failed; }

}  // namespace

SettledCharts charts_with_result(store::StoreReads& store, const BatchRun& run, bool redo) {
    if (redo) return {};
    // RecordStore::settled_song_ids decides what "already has a result" means.
    return store.settled_song_ids(run.profile);
}

std::optional<store::PreparedRecord> prepare_failed_chart(store::ChartHash song_id,
                                                          const store::Profile& profile,
                                                          const std::exception& e) {
    // The thrower names the kind (KindedError), as plain_error reads it.
    const auto* kinded = dynamic_cast<const KindedError*>(&e);
    if (!kinded || !remembered_failure(kinded->kind())) return std::nullopt;
    return store::failure_record(std::move(song_id), profile, kinded->kind(), e.what());
}

BatchPlan plan_batch(const std::vector<ScanItem>& items, const SettledCharts& already) {
    BatchPlan plan;
    // Each chart runs once, as its first copy, and settles every copy's row
    // (D76). The scan list's charts, copies and first copies are ChartIndex's
    // answer; whichever copy runs, the store names the chart from the copy
    // the scan listed first (D63).
    const store::ChartIndex index = store::ChartIndex::from_rows(items);
    for (const store::ChartHash& id : index.song_ids()) {
        if (const auto settled = already.find(id); settled != already.end()) {
            plan.skipped += index.copies(id);
            if (settled->second == store::RecordStatus::CantAnalyze)
                plan.cant_analyze += index.copies(id);
            continue;
        }
        plan.todo.push_back(*index.naming(id));
        plan.rows.push_back(index.copies(id));
    }
    return plan;
}

int BatchPlan::todo_rows() const { return std::accumulate(rows.begin(), rows.end(), 0); }

store::SongLength analysis_song_length(const std::optional<store::ChartTimingMeta>& scanned,
                                       const std::string& notespath, const Song& song) {
    try {
        return store::SongLength::found(
            song_length_ms(chart_timing_meta(scanned, notespath), song));
    } catch (const std::exception&) {
        return {};
    }
}

void run_batch(const BatchPlan& plan, const BatchRun& run, store::RecordStore& store,
               int worker_count, BatchItems from, const BatchCallbacks& callbacks) {
    const AnalysisSettings& settings = run.settings;
    const std::atomic<bool>* cancel = callbacks.cancel;
    const store::Profile& profile = run.profile;
    const std::vector<ScanItem>& todo = plan.todo;

    BatchProgress progress;
    progress.total = plan.todo_rows();
    progress.skipped = plan.skipped;
    if (callbacks.on_progress) callbacks.on_progress(progress);

    // The running count (BatchCallbacks::on_running_count). The workers and
    // this thread all change it, and the caller is told under the same lock,
    // so it never hears an older count after a newer one.
    std::mutex running_mu;
    BatchProgress running = progress;  // guarded by running_mu
    if (callbacks.on_running_count) callbacks.on_running_count(running);
    const auto change_running = [&](int analyzed_rows, int failed_rows) {
        std::lock_guard<std::mutex> lock(running_mu);
        running.analyzed += analyzed_rows;
        running.failed += failed_rows;
        total_up(running);
        if (callbacks.on_running_count) callbacks.on_running_count(running);
    };
    if (todo.empty()) return;

    // A running search checks for cancel in its progress callback, and stops
    // at the next tick (the engine reports every half percent of the chart),
    // the way ViewJob (the click's job) stops.
    const std::function<void(float)> check_cancel = stop_on_cancel(cancel);
    const ChartAnalyzer analyze =
        callbacks.analyze ? callbacks.analyze : chart_file_analyzer();

    // The batch's checkpoints, on a thread of their own, ended when run_batch
    // leaves by any way, an exception included (D86 item 3).
    const store::RecordStore::BatchWrites batch_writes(store);

    // Each of the chart's rows is counted and reported, under the first
    // copy's name (D76, D51 call 10), so a list of failures is as long as its
    // count. The progress that counts a row goes out before that row's own
    // callback, so a caller numbering its lines reads the number from the
    // progress (D79).
    const auto report = [&](WorkResult& wr) {
        for (int r = 0; r < wr.rows; ++r) {
            if (wr.failed) ++progress.failed;
            else ++progress.analyzed;
            total_up(progress);
            if (callbacks.on_progress) callbacks.on_progress(progress);
            if (wr.failed) {
                if (callbacks.on_error) callbacks.on_error(wr.item.title, wr.sentence, wr.error);
                // A failed chart still holding its row had its failure saved.
                if (wr.row && callbacks.on_failure_saved)
                    callbacks.on_failure_saved(wr.item, *wr.row);
            } else {
                if (callbacks.on_result) callbacks.on_result(wr.item, *wr.row);
            }
        }
    };

    // save_result, keeping the running count right: a result it turned into a
    // failure was counted as analyzed when its analysis ended.
    const auto save = [&](WorkResult& wr) {
        const bool was_failed = wr.failed;
        save_result(store, wr);
        if (wr.failed && !was_failed) change_running(-wr.rows, wr.rows);
    };

    // Charts are saved in groups of up to kSaveGroupSize, one transaction
    // each (D86 item 2). A group's charts wait here, in order, and are
    // reported only once their group is committed, so a reported chart is
    // always on disk. A group closes when it is full, when a save lost it,
    // and whenever the workers have nothing waiting, so the store lock is
    // never held while this thread waits for a chart.
    std::vector<WorkResult> deferred;
    const auto flush_group = [&] {
        if (!store.save_group_open()) return;
        try {
            store.commit_save_group();
        } catch (const std::exception&) {
            // Nothing in the group was kept. Each chart that had saved is
            // saved again in a transaction of its own, so only a chart whose
            // own save fails is failed (D86 item 1).
            for (WorkResult& wr : deferred)
                if (wr.row) save(wr);
        }
        std::vector<WorkResult> done = std::move(deferred);
        deferred.clear();
        for (WorkResult& wr : done) report(wr);
    };

    try {
        run_work_pool<WorkResult>(
            todo.size(), worker_count, cancel,
            [&](size_t i) {
                const ScanItem& item = todo[i];
                WorkResult wr;
                wr.item = item;
                wr.rows = plan.rows[i];
                try {
                    AnalysisResult ar =
                        callbacks.analyze_item
                            ? callbacks.analyze_item(item, settings, check_cancel)
                            : analyze(item.notespath, settings, check_cancel,
                                      batch_known_keys(item, from));
                    wr.row = store::prepare_record(item.md5, profile, ar.record);
                } catch (const AnalysisCancelled&) {
                    wr.cancelled = true;
                } catch (const std::exception& e) {
                    record_failure(wr, e);
                    try {
                        wr.row = prepare_failed_chart(item.md5, profile, e);
                    } catch (const std::exception&) {
                        // Nothing to store; the chart stays failed as above.
                    }
                }
                // Counted before the pool takes it, so a chart is always
                // counted by the time the consumer below sees it.
                if (!wr.cancelled) {
                    if (wr.failed) change_running(0, wr.rows);
                    else change_running(wr.rows, 0);
                }
                return wr;
            },
            [&](WorkResult&& wr) {
                // Only a search the cancel stopped part-way has nothing to
                // save. A chart whose analysis finished is saved and reported
                // whether or not cancel is set by now: the pool still hands
                // over every chart that was started, and its last idle call
                // commits the group they leave open.
                if (wr.cancelled) return;

                // A result, or a failure the store remembers.
                if (wr.row) {
                    if (!store.save_group_open()) {
                        // A group that cannot begin leaves this chart to save
                        // alone, where the same failure is this chart's own.
                        try {
                            store.begin_save_group();
                        } catch (const std::exception&) {
                        }
                    }
                    save(wr);
                }
                if (!store.save_group_open()) {
                    report(wr);
                    return;
                }
                // A failed chart joins the group too, so the reports keep the
                // order the charts came in.
                deferred.push_back(std::move(wr));
                if (store.save_group_lost() ||
                    deferred.size() >= static_cast<size_t>(store::kSaveGroupSize))
                    flush_group();
            },
            flush_group);
    } catch (...) {
        // A caller's callback threw. The charts the open group saved are
        // kept, as each chart's own commit kept them before groups, and none
        // of them is reported.
        if (store.save_group_open()) {
            try {
                store.commit_save_group();
            } catch (...) {
            }
        }
        throw;
    }
}

}  // namespace hydra::app
