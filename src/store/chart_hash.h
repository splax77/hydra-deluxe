#ifndef HYDRA_STORE_CHART_HASH_H
#define HYDRA_STORE_CHART_HASH_H

// A chart's id: its hyhash, the id Clone Hero gives the song (song_id_read in
// app/analysis.cpp is the rule), or a Stage Tour song's text id. The library,
// the results and the reports key a chart by it.
//
// It is its own type so that plain text never becomes a chart id unnoticed.
// Each way to make one is named for where the text comes from, and only
// app::normalize_chart_hash changes the text: it is the one maker that lowers
// a hash, for a hash from outside Hydra. The others keep the text exactly as
// given. text() is the one read-out: for the store's write, for display, and
// for handing a Stage Tour id back to the game's package.

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

namespace hydra::store {
class ChartHash;
}  // namespace hydra::store

namespace hydra::app {
// Defined in app/analysis.cpp: a chart hash from outside Hydra, lowered.
store::ChartHash normalize_chart_hash(std::string_view hash);
}  // namespace hydra::app

namespace hydra::store {

class ChartHash {
public:
    // No id: what an unreadable chart file gives (app::hash_chart_file).
    ChartHash() = default;

    // A digest Hydra computed from a chart file (app::song_id_read): the MD5
    // of its notes, or a .srb's stored checksum, as hex. Kept as given.
    static ChartHash from_digest_hex(std::string hex) { return ChartHash(std::move(hex)); }

    // A Stage Tour song's text id, as the game's package names it. Kept as
    // given, because the package matches it exactly.
    static ChartHash from_stage_tour_id(std::string id) { return ChartHash(std::move(id)); }

    // An id the store read back from the database. Kept as given, so what the
    // store wrote reads back the same.
    static ChartHash from_stored_text(std::string text) { return ChartHash(std::move(text)); }

    // The id's text: for the store's write, for display, and for the Stage
    // Tour package, which names its songs by text.
    const std::string& text() const { return text_; }

    // True for no id (the default one).
    bool empty() const { return text_.empty(); }

    friend bool operator==(const ChartHash& a, const ChartHash& b) { return a.text_ == b.text_; }
    friend bool operator!=(const ChartHash& a, const ChartHash& b) { return !(a == b); }
    friend bool operator<(const ChartHash& a, const ChartHash& b) { return a.text_ < b.text_; }

    friend ChartHash app::normalize_chart_hash(std::string_view hash);

private:
    explicit ChartHash(std::string text) : text_(std::move(text)) {}

    std::string text_;
};

}  // namespace hydra::store

template <>
struct std::hash<hydra::store::ChartHash> {
    std::size_t operator()(const hydra::store::ChartHash& id) const noexcept {
        return std::hash<std::string>()(id.text());
    }
};

#endif  // HYDRA_STORE_CHART_HASH_H
