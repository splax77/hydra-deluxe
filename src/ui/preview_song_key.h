// PreviewSongKey: what the Preview calls the same song. It is one chart (its
// md5) of one game under one ChartReading and one fill rule. A Stage Tour
// song's md5 is its song id; the game keeps it apart from a Clone Hero chart's
// file hash. Another reading, or another fill rule (the kLegacyFillsName
// setting, which picks the game version's fill generator), is another song and
// loads its own notes (D48, Q22; D104 item 1). On a chart whose first load
// finished, only the notes reload: the audio and the playhead stay, and a new
// song speed only plays the same audio at the new speed from the same place
// (see PreviewController::open).
//
// Only PreviewController builds a key from its parts, out of what open() got.
// Tests build one through the test door its second friend line names, which
// only a header under tests/doors/ defines.

#ifndef HYDRA_UI_PREVIEW_SONG_KEY_H
#define HYDRA_UI_PREVIEW_SONG_KEY_H

#include <utility>

#include "app/config.h"  // GameMode
#include "core/song.h"   // FillDeadlineRule
#include "parse/chart_reading.h"
#include "store/chart_hash.h"

namespace hydra::ui {

class PreviewController;

class PreviewSongKey {
public:
    // The empty key: no song is open.
    PreviewSongKey() = default;

    const ChartReading& reading() const { return reading_; }
    FillDeadlineRule fills() const { return fills_; }
    app::GameMode game() const { return game_; }

    // The same chart of the same game, in any mode.
    bool same_chart(const PreviewSongKey& o) const { return md5_ == o.md5_ && game_ == o.game_; }
    bool operator==(const PreviewSongKey& o) const {
        return same_chart(o) && reading_ == o.reading_ && fills_ == o.fills_;
    }
    bool operator!=(const PreviewSongKey& o) const { return !(*this == o); }

private:
    friend class PreviewController;
    friend struct PreviewSongKeyTestDoor;

    // Every part is named: a key built without its fill rule or its game
    // does not compile.
    PreviewSongKey(store::ChartHash md5_in, const ChartReading& reading_in, FillDeadlineRule fills_in,
                   app::GameMode game_in)
        : md5_(std::move(md5_in)), reading_(reading_in), fills_(fills_in), game_(game_in) {}

    store::ChartHash md5_;
    ChartReading reading_;
    FillDeadlineRule fills_ = FillDeadlineRule::Ch11;  // only an empty key's
    app::GameMode game_ = app::GameMode::CloneHero;    // only an empty key's
};

}  // namespace hydra::ui

#endif  // HYDRA_UI_PREVIEW_SONG_KEY_H
