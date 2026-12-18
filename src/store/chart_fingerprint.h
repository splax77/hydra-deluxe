#ifndef HYDRA_STORE_CHART_FINGERPRINT_H
#define HYDRA_STORE_CHART_FINGERPRINT_H

// The fingerprint of the files that make up a chart, as the rescan cache
// keeps it. app::sig_of in app/analysis.cpp says what goes into one. The
// database keeps its text unchanged, and it is read back with from_text.
//
// It is its own type so that whether a fingerprint can show a chart unchanged
// has one answer, sig_can_show_unchanged below. The type has no empty() and
// no comparison with plain text, so `sig.empty()` and `sig == ""` do not
// compile. stored_text is for the store's write and nothing else.

#include <string>
#include <utility>

namespace hydra::store {

class ChartFingerprint;
bool sig_can_show_unchanged(const ChartFingerprint& sig);

class ChartFingerprint {
public:
    // No fingerprint: what a gone file or a folder chart without its
    // song.ini gives.
    ChartFingerprint() = default;

    // The one maker from text: a stored fingerprint read back, or the text
    // app::sig_of builds from the files' sizes and times.
    static ChartFingerprint from_text(std::string text) {
        ChartFingerprint out;
        out.text_ = std::move(text);
        return out;
    }

    // The text as the database keeps it, for the store's write.
    const std::string& stored_text() const { return text_; }

    friend bool operator==(const ChartFingerprint& a, const ChartFingerprint& b) {
        return a.text_ == b.text_;
    }
    friend bool operator!=(const ChartFingerprint& a, const ChartFingerprint& b) {
        return !(a == b);
    }

    friend bool sig_can_show_unchanged(const ChartFingerprint& sig);

private:
    std::string text_;
};

// Whether a stored fingerprint could ever show a chart's files unchanged. An
// empty one is what a gone file or a folder chart without its song.ini gives
// (app::chart_files_sig), so matching it proves nothing. The one owner of that
// answer: chart_library_cache leaves such rows out, the rescan's "unchanged"
// test (sig_unchanged in app/analysis.cpp) asks it, and so does the click's
// save (ui::ViewJob::run).
inline bool sig_can_show_unchanged(const ChartFingerprint& sig) { return !sig.text_.empty(); }

}  // namespace hydra::store

#endif  // HYDRA_STORE_CHART_FINGERPRINT_H
