#include "app/path_view.h"
#include "app/config.h"  // Settings::search_depth_mode, bars_text, score_range_text
#include "app/display_format.h"
#include "app/preview_view.h"  // song_fraction, has_song_length

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <optional>
#include <stdexcept>

#include "core/backend_value.h"
#include "core/timing.h"  // kSpActivationBars
#include "parse/song.h"  // difficulty_name
#include "search/pather.h"  // best_allzero_paths

namespace hydra::app {

namespace {

// A multiplier as the scale line prints it: two decimals, or as many more as
// it takes not to read as x1.00, up to kScaleIdentityDigits (derived from
// is_scaled's tolerance), so a multiplier that governs a figure never prints
// as 1.
std::string format_scale(double r) {
    char buf[32];
    for (int digits = 2; digits <= kScaleIdentityDigits; ++digits) {
        std::snprintf(buf, sizeof(buf), "x%.*f", digits, r);
        if (std::strtod(buf + 1, nullptr) != 1.0) break;
    }
    return buf;
}

// A note's effective timing as both the SqIn sentence and the backend row
// add it: " (eff. 163.5 ms)".
std::string eff_suffix(double effective_ms) {
    return " (eff. " + format_ms(effective_ms) + ")";
}

}  // namespace

// A default Timecode is the chart's first tick (core/timing.h), so this
// needs no timing.
std::string first_measure_label() { return format_measure(Timecode{}); }

namespace {

// The badge's word for each part Activation::badge_timings() can list.
struct BadgeWord {
    TimingPart part;
    const char* word;
};
constexpr BadgeWord kBadgeWords[] = {
    {TimingPart::SqueezeIn, "squeeze in"},
    {TimingPart::SqueezeOut, "squeeze out"},
    {TimingPart::EarlyFill, "early fill"},
};

std::string badge_word(TimingPart part) {
    for (const BadgeWord& w : kBadgeWords)
        if (w.part == part) return w.word;
    throw std::logic_error("activation_badges: no word for this TimingPart");
}

}  // namespace

std::vector<ActivationBadge> activation_badges(const Activation& act) {
    // The activation says which timings it has, in which order, and which
    // are difficult; the badges only word them.
    std::vector<ActivationBadge> out;
    for (const ActivationTiming& t : act.badge_timings())
        out.push_back({badge_word(t.part) + " " + format_ms(t.ms), t.difficult});
    return out;
}

std::string longest_activation_badge() {
    // Why the squeeze window bounds every figure a badge shows: every squeeze
    // offset is one the engine kept inside within_squeeze_window, so a
    // squeeze's figure lies strictly between -kSqueezeWindowMs and
    // +kSqueezeWindowMs. An early fill is named only on an E-critical
    // activation, so its figure lies within the early-fill window on either
    // side (is_e0, fill_refuses). That window is never wider than
    // kTimingStepMs, which is narrower than the squeeze window, so the figure
    // lies inside the squeeze window too. A squeeze that needs no timing
    // (SPSqueeze::needs_no_timing) has a
    // figure below 0 (D80, D302), so the widest figure is the window's, minus
    // sign included.
    size_t longest = 0;
    for (size_t i = 1; i < std::size(kBadgeWords); ++i)
        if (std::strlen(kBadgeWords[i].word) > std::strlen(kBadgeWords[longest].word))
            longest = i;
    return std::string(kBadgeWords[longest].word) + " " + format_ms(-kSqueezeWindowMs);
}

std::string power_name(GameMode game) {
    return game == GameMode::StageTour ? "Stage Power" : "Star Power";
}

std::string power_short(GameMode game) {
    return game == GameMode::StageTour ? power_name(game) : "SP";
}

std::vector<TextLine> squeeze_sentences(const Activation& act,
                                        const BackendRating* squeezed_out,
                                        const std::vector<std::optional<double>>& note_effective_ms,
                                        GameMode game) {
    const std::string name = power_name(game);
    const std::string phrase_note = "the " + power_short(game) + " phrase's last note";
    std::vector<TextLine> out;
    for (size_t i = 0; i < act.sqinouts.size(); ++i) {
        const SPSqueeze& sq = act.sqinouts[i];
        // timing() is the edge the sentence below prints. Whether it is a
        // "no more than" limit follows SPSqueeze::needs_no_timing (D302).
        // The note's "early" or "late" is the way squeeze_presses presses
        // it. The eff. figure's scale side is squeeze_multiplier's
        // (core/squeeze_rating.h), which rate_activation reads.
        const double t = sq.timing();
        const std::string edge = format_ms(std::fabs(t));
        const std::string bound = sq.needs_no_timing() ? "no more than " : "more than ";
        const std::string side = squeeze_presses(sq).squeezed == Press::Late ? " late" : " early";
        const std::string when = bound + edge + side;
        std::string text;
        TextSpan eff;
        if (sq.kind == SqueezeKind::SqOut) {
            const std::string note =
                squeezed_out ? "the " + squeezed_out->row.chord.notationstr() + " note"
                             : phrase_note;
            text = "Hit " + note + " " + when + " so it lands after " + name + " ends.";
        } else {
            // A SqIn has no backend row to carry its eff. figure (a SqOut's
            // sits on its squeezed-out row), so the sentence carries it,
            // after the timing, and records where it put it.
            text = "Hit " + phrase_note + " " + when;
            if (i < note_effective_ms.size() && note_effective_ms[i]) {
                const std::string suffix = eff_suffix(*note_effective_ms[i]);
                eff = TextSpan{text.size(), suffix.size()};
                text += suffix;
            }
            text += " so it lands before " + name + " ends.";
        }
        out.push_back({std::move(text), sq.is_difficult(), eff});
    }
    return out;
}

std::vector<InkRun> effective_runs(const std::string& text, TextSpan eff, Ink around,
                                   bool effective_figures) {
    // The span is recorded by the code that wrote the text, so one past the
    // text's end is that writer's bug; say so rather than draw a wrong cut.
    if (eff.start > text.size() || eff.length > text.size() - eff.start)
        throw std::logic_error("effective_runs: the span runs past the text");
    const size_t start = eff.start;
    const size_t length = eff.length;
    std::vector<InkRun> out;
    auto add = [&](std::string piece, Ink ink) {
        if (!piece.empty()) out.push_back({std::move(piece), ink});
    };
    add(text.substr(0, start), around);
    if (effective_figures) add(text.substr(start, length), Ink::Effective);
    add(text.substr(start + length), around);
    return out;
}

std::vector<InkRun> sentence_runs(const TextLine& sentence, bool effective_figures) {
    return effective_runs(sentence.text, sentence.eff, Ink::Plain, effective_figures);
}

std::vector<InkRun> rating_runs(const BackendRowView& row, bool effective_figures) {
    // The warning colour marks a row that costs points; the figure inside it
    // is still an effective figure.
    return effective_runs(row.rating, row.rating_eff, row.warn ? Ink::Warning : Ink::Plain,
                          effective_figures);
}

std::string timing_hover_note(const BackendRowView& row, bool effective_figures) {
    return effective_figures ? row.tooltip : std::string();
}

std::vector<InkRun> scale_lines(const ActivationRowView& row, bool effective_figures) {
    // The guard shows a bug (D4), so it is never hidden and keeps the warning
    // colour. The scale lines are effective figures.
    if (row.scale_unknown) return {InkRun{row.scale_warning, Ink::Warning}};
    std::vector<InkRun> out;
    if (!effective_figures) return out;
    for (const std::string* line : {&row.sqin_scale_warning, &row.scale_warning})
        if (!line->empty()) out.push_back({*line, Ink::Effective});
    return out;
}

namespace {

// The squeeze rows, naming each note in the words of the Pro Drums setting
// `pro_drums` (note_label, through Chord::rowstr and MultSqueeze::howto).
// The Paths tab's cache passes the record's setting.
std::vector<MultSqueezeView> multsqueeze_views(const HydraRecord& record, bool pro_drums) {
    std::vector<MultSqueezeView> out;
    out.reserve(record.multsqueezes.size());
    for (const MultSqueeze& msq : record.multsqueezes) {
        MultSqueezeView v;
        v.label = msq.notationstr() + "   (+" + std::to_string(msq.gain()) +
                  " pts):   " + msq.chord().rowstr(pro_drums);
        v.howto = msq.howto(pro_drums);
        v.gain = msq.gain();
        out.push_back(std::move(v));
    }
    return out;
}

}  // namespace

// In the Pro Drums-on words; the Paths tab goes through PathsTabCache::details,
// which passes the record's own setting.
std::vector<MultSqueezeView> build_multsqueezes(const HydraRecord& record) {
    return multsqueeze_views(record, /*pro_drums=*/true);
}

std::string multsqueeze_summary(const std::vector<MultSqueezeView>& squeezes) {
    if (squeezes.empty()) return "none";
    int total = 0;
    for (const MultSqueezeView& s : squeezes) total += s.gain;
    const std::string sum = "+" + group_thousands(total);
    return squeezes.size() == 1 ? sum : std::to_string(squeezes.size()) + kFactSeparator + sum;
}

const char* const kTransferScaleHint =
    "Star Power length is counted in measures, not milliseconds. Where measures at the SP end "
    "last a different time than at the activation, only part of your activation timing carries "
    "to the SP end. Hitting the activation 50 ms late might move the SP end only 25 ms. Early "
    "and late hits can scale differently when the activation or the SP end sits right on a "
    "tempo or time signature change.";

const char* const kOverfillHint =
    "A phrase collected during Star Power would have pushed the meter past the SP cap, so the "
    "cap cut the SP end short. The note that filled the meter now moves the SP end, instead of "
    "the activation. The ms figures are still measured at the SP end. Only the note whose "
    "timing moves them changes.";

// Stage Tour's meter is counted in measures too (docs/stage-tour/README.md,
// section 1), so its hints say what Clone Hero's say, in its own name.
std::string transfer_scale_hint(GameMode game) {
    if (game != GameMode::StageTour) return kTransferScaleHint;
    const std::string end = "the " + power_short(game) + " end";
    return power_name(game) + " length is counted in measures, not milliseconds. Where measures at " +
           end + " last a different time than at the activation, only part of your activation "
           "timing carries to " + end + ". Hitting the activation 50 ms late might move " + end +
           " only 25 ms. Early and late hits can scale differently when the activation or " + end +
           " sits right on a tempo or time signature change.";
}

std::string overfill_hint(GameMode game) {
    if (game != GameMode::StageTour) return kOverfillHint;
    const std::string end = "the " + power_short(game) + " end";
    return "A phrase collected during " + power_name(game) + " would have pushed the meter past "
           "the " + power_short(game) + " cap, so the cap cut " + end + " short. The note that "
           "filled the meter now moves " + end + ", instead of the activation. The ms figures are "
           "still measured at " + end + ". Only the note whose timing moves them changes.";
}

namespace {

// One Dynamic Hit Window row's text from the owner's ends, in the owner's
// order. Each end's word is role_word's, and each end names its note by the
// chord on its tick. An end with no word starts at its window. The tag
// prints the safe sum's size; is_short says which side of zero it is on
// (safe_is_short). The overlap note names the chord the owner recorded
// (WindowEnds::overlap_chord); `timing` places it, and the owner records one
// only when it had a timing to walk with.
WindowRowView window_row_view(const WindowEnds& row, const ChordTimes& chords, const SongTiming* timing) {
    WindowRowView v;
    for (const WindowEnd& e : row.ends) {
        // The owner returns an end only where a chord sits on its tick.
        const size_t c = static_cast<size_t>(*chords.at(e.tick));
        v.figures.push_back({role_word(e.role), format_ms(e.side_ms), chords.chords[c].notationstr()});
    }
    for (size_t i = 0; i < v.figures.size(); ++i) {
        const WindowFigure& f = v.figures[i];
        v.windows += std::string(i ? "   " : "") + (f.word.empty() ? "" : f.word + " ") + f.figure + " " + f.chord;
    }
    v.is_short = row.is_short();
    v.tag = format_ms(std::fabs(row.safe_ms)) + (v.is_short ? " short" : " safe");
    // The Effective line shows when the owner says the multiplier is shown,
    // the same answer the scale lines read.
    if (row.priced && row.priced->shown() && row.frontend_effective_ms)
        v.effective = WindowFigure{role_word(EndRole::Frontend), format_ms(*row.frontend_effective_ms), ""};
    if (row.overlap_failed()) {
        const size_t c = static_cast<size_t>(*row.overlap_chord);
        std::string note = std::string(kOverlapFailureNote) + " the " + chords.chords[c].notationstr() + " note";
        if (timing) note += " at " + format_measure(*timing, chords.ticks[c]);
        v.overlap_note = InkRun{note + " cannot be hit.", Ink::Warning};
    }
    return v;
}

// Squeeze `k`'s row. Every squeeze badge gets one (the user's ruling of
// 2026-11-12); it is left out only when the owner has no row. `sqout_rule` is
// the path's own (build_activations' `rules`).
std::optional<WindowRowView> squeeze_window_view(const Activation& act, size_t k,
                                                 const ChordTimes& chords, const SongTiming* timing,
                                                 core::SqOutRule sqout_rule) {
    if (const std::optional<WindowEnds> row = squeeze_window_ends(act, k, chords, timing, sqout_rule))
        return window_row_view(*row, chords, timing);
    return std::nullopt;
}

// The early fill's row, where early_fill_row (core/note_window.h) gives one.
std::optional<WindowRowView> early_fill_window_view(const Activation& act,
                                                    const ChordTimes& chords) {
    if (const std::optional<WindowEnds> row = early_fill_row(act, chords))
        return window_row_view(*row, chords, nullptr);
    return std::nullopt;
}

}  // namespace

int activation_number(size_t position) { return static_cast<int>(position) + 1; }

ChartCounts chart_counts(const Song& song) {
    return ChartCounts{song.fill_count(), song.sp_phrase_count()};
}

std::string chart_counts_text(const ChartCounts& counts, GameMode game) {
    const std::string phrase = power_name(game) + " phrase";
    return counted(counts.fills, "fill", "fills") + ", " +
           counted(counts.sp_phrases, phrase, phrase + "s") + " in the chart";
}

// `record` is unused; the parameter stays so the callers keep their shape.
ActivationsView build_activations(const Path& path, const HydraRecord& /*record*/,
                                  const SongTiming* timing, const ChordTimes& chords,
                                  std::optional<double> backend_limit_ms,
                                  const core::Rules& rules,
                                  std::optional<double> song_length_ms,
                                  bool pro_drums, GameMode game,
                                  std::optional<ChartCounts> chart) {
    ActivationsView view;
    const bool stage_tour = game == GameMode::StageTour;
    // Where Clone Hero's rows write "SP", in the mode's words.
    const std::string sp = power_short(game);
    const std::string sp_end = sp + " end";

    const ActivationWalk acts = path.walk_activations();
    for (const Activation& act : acts) {
        ActivationRowView av;

        std::string ntn = act.notationstr();
        std::string meas = format_measure(act.timecode);
        av.difficult = act.is_difficult();
        av.number = activation_number(view.acts.size());
        av.notation = ntn;
        av.measure = meas;
        av.sp_bars = act.sp_meter();
        // Stage Tour's meter fills by phrases, one per stored arrival, so the
        // same count reads in the approved mockup's word.
        av.bars = stage_tour ? counted(act.sp_meter(), "phrase", "phrases")
                             : bars_text(act.sp_meter());
        av.badges = activation_badges(act);
        av.chord = act.chord.rowstr(pro_drums);
        if (timing && song_length_ms)
            av.song_fraction =
                song_fraction(timing->timecode(act.timecode.ticks()).ms(), *song_length_ms);

        // Stage Tour has no early fills (GameRules::fill_deadline), so its row
        // holds no early fill line, and none of the Dynamic Hit Window rows
        // that price one (GameRules::fixed_window_side_ms: its window is one
        // fixed size).
        if (!stage_tour && act.is_e_critical()) {
            // Positive = hit early, the same sign as the report:
            // e_difficulty(true) is -e_offset for every E-critical activation.
            for (const ActivationTiming& t : act.badge_timings())
                if (t.part == TimingPart::EarlyFill) av.early_fill_warn = t.difficult;
            av.early_fill = "Early fill: " +
                             format_ms(*act.e_difficulty(/*verbose=*/true)) +
                             (act.is_E0() ? " (required)" : " (optional)");
        }

        ActivationRating rate = rate_activation(act, rules.backend_leeway_ms);

        // The lines name the sides the owner priced for the activation's
        // rows and squeezes (row_multiplier, squeeze_multiplier; rate_activation
        // records them), when they are shown (is_scaled), early first.
        // The SqIn's end gets its own line, shown first, when it prints
        // differently from the SP end's. scale_lines says how they are drawn.
        auto sides = [](const TransferScale& s, const SidesRead& read) {
            std::string out;
            if (read.early && is_scaled(s.early)) out = format_scale(s.early) + " (early)";
            if (read.late && is_scaled(s.late)) {
                if (!out.empty()) out += " / ";
                out += format_scale(s.late) + " (late)";
            }
            return out;
        };
        if (!rate.scales) {
            // D4: a guard that shows a bug. A test proves fresh records never
            // reach it.
            av.scale_warning = "Transfer scale unknown.";
            av.scale_unknown = true;
        } else {
            const std::string post_part = sides(rate.scales->post, rate.post_read);
            // Each SqIn's scale, when it prints differently from the SP
            // end's, on the SqIn line. When every SqIn prints alike, one clause covers them:
            // "the SqIn's SP end" for a single SqIn, "each SqIn's SP end" for
            // two or more (D16). When they differ, each gets its own clause,
            // numbered by its place among the SqIns (Q5).
            std::vector<std::string> sqin_parts;
            bool sqins_alike = true;
            // rate_activation pairs sqins_read with scales->sqins, entry for
            // entry; the two lists are walked together.
            auto read = rate.sqins_read.begin();
            for (const TransferScale& s : rate.scales->sqins) {
                sqin_parts.push_back(sides(s, *read++));
                sqins_alike = sqins_alike && sqin_parts.back() == sqin_parts.front();
            }
            if (!post_part.empty())
                av.scale_warning = "Frontend timing scales " + post_part + " at the " + sp_end + ".";
            std::string clauses;
            for (size_t i = 0; i < sqin_parts.size(); ++i) {
                const std::string& part = sqin_parts[i];
                if (part.empty() || part == post_part) continue;
                if (!clauses.empty()) clauses += "; ";
                if (sqins_alike) {
                    clauses += part + (sqin_parts.size() > 1 ? " at each SqIn's " : " at the SqIn's ") +
                               sp_end;
                    break;
                }
                clauses += part + " at SqIn " + std::to_string(i + 1) + "'s " + sp_end;
            }
            if (!clauses.empty()) av.sqin_scale_warning = "Frontend timing scales " + clauses + ".";
        }

        // When the SP window was cap-clamped and this activation lists a
        // squeeze the frontend decides, warn that the anchor is the
        // collecting note, not the activation.
        if (rate.cap_clamped) {
            const std::optional<int64_t> clamp = act.clamp_tick();
            if (timing && clamp) {
                av.overfill_warning =
                    sp + " overfilled at " + format_measure(*timing, *clamp);
            } else {
                av.overfill_warning = sp + " overfilled";
            }
        }
        av.scale_hint = transfer_scale_hint(game);
        av.overfill_hint = overfill_hint(game);

        const BackendRating* squeezed_out = nullptr;
        for (const BackendRating& br : rate.backends)
            if (br.squeezed_out) squeezed_out = &br;
        av.squeeze_sentences = squeeze_sentences(act, squeezed_out, rate.note_effective_ms, game);
        av.squeeze_windows.resize(act.sqinouts.size());
        if (!stage_tour) {
            for (size_t k = 0; k < act.sqinouts.size(); ++k)
                av.squeeze_windows[k] =
                    squeeze_window_view(act, k, chords, timing, rules.sqout_rule);
            av.early_fill_window = early_fill_window_view(act, chords);
        }
        // Each badge carries its own timing's row tag. The badges are one per
        // Activation::badge_timings entry, in its order, and that list says
        // which part each entry is and keeps the squeezes in sqinouts order,
        // the order squeeze_windows is in. Stage Tour has no row, so no tag.
        if (!stage_tour) {
            const std::vector<ActivationTiming> timings = act.badge_timings();
            size_t squeeze = 0;
            for (size_t b = 0; b < timings.size(); ++b) {
                const std::optional<WindowRowView>& w =
                    timings[b].part == TimingPart::EarlyFill ? av.early_fill_window
                                                             : av.squeeze_windows.at(squeeze++);
                if (w) av.badges.at(b).tag = BadgeTag{w->tag, w->is_short};
            }
        }

        av.backends.reserve(rate.backends.size());
        // The rows the backend limit hides, by side of the SP end. A hidden
        // row is never on the end itself, so it is one side or the other.
        int64_t hidden_before = 0;
        int64_t hidden_after = 0;
        for (const BackendRating& br : rate.backends) {
            const BackendSqueeze& bsq = br.row;

            // The display window the user asked for. It only drops rows from
            // the table: the ratings above (and the scale lines) still read
            // every stored row. A squeezed-out note is the
            // reason the row matters, so it always shows.
            if (backend_limit_ms && !br.squeezed_out &&
                std::fabs(bsq.offset()) > *backend_limit_ms) {
                ++(bsq.offset() < 0 ? hidden_before : hidden_after);
                continue;
            }

            BackendRowView row;
            char tbuf[32];
            std::snprintf(tbuf, sizeof(tbuf), "%.1f", bsq.offset());
            row.timing = tbuf;
            if (br.note.effective_ms) {
                // The budget at identity scale (x1.00): what the combined
                // budget would be with no frontend-timing scale.
                // Written once and said twice, so both read the same
                // (D57 item 2: "on the normal 170.5 ms scale ... not 170.5 ms").
                const std::string normal_budget = format_ms(nominal_budget_ms());
                row.tooltip = "Effectively " + format_ms(*br.note.effective_ms) +
                              " on the normal " + normal_budget +
                              " scale:\nfrontend timing scales " +
                              format_scale(br.note.scale) +
                              " here, so the combined\nsqueeze budget is " +
                              format_ms(br.note.budget_ms) + ", not " + normal_budget + ".";
            }
            row.chord = bsq.chord.notationstr();
            // What the engine actually paid for this row on this path, from
            // the same function the search calls. display_backends already
            // dropped every row past the squeezed-out chord, so a row here is
            // either that chord or before it.
            const double off = bsq.offset();
            const bool counted = core::counted_without_squeeze(off, rules.backend_leeway_ms,
                                                               bsq.forced_sp_points);
            const int value = core::backend_row_value(
                off, bsq.sp_points, bsq.sqout_sp_points,
                core::sqout_position(bsq.timecode.ticks(), act.sqout_tick),
                rules.backend_leeway_ms, bsq.forced_sp_points);
            row.points = std::to_string(value);
            row.rating =
                bsq.summarystr(br.squeezed_out, br.note.effective_ms, rules.backend_leeway_ms);
            if (br.note.effective_ms) {
                const std::string suffix = eff_suffix(*br.note.effective_ms);
                row.rating_eff = TextSpan{row.rating.size(), suffix.size()};
                row.rating += suffix;
            }
            if (br.squeezed_out) {
                // "(-N)" and the warning colour only when the squeeze-out
                // really costs points. A row the engine never counted costs
                // nothing either way (user decisions 1 and 19); its label
                // already carries summarystr's "(uncounted)" tag (D48, Q6).
                char extra[48];
                if (counted) {
                    std::snprintf(extra, sizeof(extra),
                                  " <-- squeezed out (-%d)",
                                  core::sqout_cost(off, bsq.sp_points, bsq.sqout_sp_points,
                                                   rules.backend_leeway_ms));
                    row.warn = true;
                } else {
                    std::snprintf(extra, sizeof(extra), " <-- squeezed out");
                }
                row.rating += extra;
            }
            av.backends.push_back(std::move(row));
        }
        // The heading counts every stored row, shown or hidden. When the
        // limit hides some, the heading adds how many on each side, and a
        // line in the fold says the same with the limit. Both sides are
        // always named, even when one is 0.
        const int64_t shown = static_cast<int64_t>(av.backends.size());
        const int64_t hidden = hidden_before + hidden_after;
        const int64_t total = shown + hidden;
        av.backends_label = counted(total, "note", "notes") + " near the " + sp_end;
        if (hidden > 0) {
            const std::string n_hidden = std::to_string(hidden) + " hidden: ";
            av.backends_label += kFactSeparator + n_hidden + std::to_string(hidden_before) +
                                 " before, " + std::to_string(hidden_after) + " after";
            // "All 1 hidden" reads badly, so a single row never says "All".
            const std::string all = shown == 0 && total > 1 ? "All " : "";
            av.backends_hidden_line = all + n_hidden + std::to_string(hidden_before) +
                                      " before the " + sp_end + " and " +
                                      std::to_string(hidden_after) + " after, beyond " +
                                      format_ms_whole(*backend_limit_ms) + ".";
        }

        view.acts.push_back(std::move(av));
    }

    // The line beside the heading: how many, and what is left. Stage Tour's
    // has no leftover line: its approved mockup gives the chart's fills and
    // phrases there instead.
    if (!view.acts.empty() && stage_tour) {
        view.summary = std::to_string(view.acts.size());
        if (chart) view.summary += kFactSeparator + chart_counts_text(*chart, game);
    } else if (!view.acts.empty()) {
        const std::string left = path.leftover_sp() == 0
                                     ? std::string("no SP left over")
                                     : bars_text(path.leftover_sp()) + " of SP left over";
        view.summary = std::to_string(view.acts.size()) + kFactSeparator + left;
    }
    if (timing && song_length_ms && has_song_length(*song_length_ms)) {
        const int64_t end_tick = timing->display_tick_at_ms(*song_length_ms);
        view.timeline_start = measure_label(timing->timecode(0));
        view.timeline_end = measure_label(timing->timecode(end_tick));
    }

    return view;
}

std::vector<std::string> build_score_breakdown(const Path& path, GameMode game) {
    // The labels are written once, here. Every number starts in one column,
    // two spaces after the longest label, and is not padded (the layout the
    // user approved in D247),
    // so a renamed label moves the column with it.
    struct Row {
        std::string label;
        std::string value;
        bool blank_above;  // a leading '\n'; there is no other separator
    };
    const std::vector<Row> rows =
        game == GameMode::StageTour
            // The approved mockup's Stage Tour rows, in its words and order.
            ? std::vector<Row>{
                  {"Notes:", group_thousands(path.notes_points), false},
                  {"Streak Bonus:", group_thousands(path.score_combo), false},
                  {"Stage Power:", group_thousands(path.score_sp), false},
                  {"Solo Bonus:", group_thousands(path.score_solo), false},
                  {"Total Score:", group_thousands(path.totalscore()), false},
              }
            : std::vector<Row>{
                  // Rounded, not truncated, so it matches the report's mult column.
                  {std::string(kAverageMultiplierLabel) + ":",
                   format_avg_mult(path.avg_mult()) + "x", false},
                  {"Notes:", group_thousands(path.notes_points), true},
                  {"Combo Bonus:", group_thousands(path.score_combo), false},
                  {"Star Power:", group_thousands(path.score_sp), false},
                  {"Solo Bonus:", group_thousands(path.score_solo), false},
                  {"Accent Notes:", group_thousands(path.score_accents), false},
                  {"Ghost Notes:", group_thousands(path.score_ghosts), false},
                  {"Total Score:", group_thousands(path.totalscore()), true},
              };
    size_t longest = 0;
    for (const Row& r : rows) longest = std::max(longest, r.label.size());

    std::vector<std::string> lines;
    for (const Row& r : rows) {
        std::string line = r.blank_above ? "\n" : "";
        line += r.label;
        line.append(longest - r.label.size() + 2, ' ');
        line += r.value;
        lines.push_back(std::move(line));
    }
    return lines;
}

std::string stage_tour_base_score_line(const Path& path, const ChartReading& reading) {
    // "\xC3\x97" is the multiplication sign, U+00D7, in UTF-8.
    return "Base score: " + group_thousands(path.chart_base_score()) + " (" +
           counted(path.notecount, "lane", "lanes") + " \xC3\x97 " +
           std::to_string(kNoteBasePoints) + ", " + drums_name(reading.prodrums) + " " +
           difficulty_name(reading.difficulty) + ")";
}

PathListView build_path_list(const HydraRecord& record) {
    PathListView view;
    std::vector<const Path*> flat = record.all_paths();

    // Every unique score along the traversal gets its own group, labelled
    // with the score in thousands-separated digits.
    int64_t current_score = INT64_MIN;
    for (const Path* p : flat) {
        if (p->totalscore() != current_score) {
            current_score = p->totalscore();
            view.groups.push_back({group_thousands(current_score), {}});
        }
        view.groups.back().paths.push_back(p);
    }

    // The chart's all-0 answer is best_allzero_paths'. An all-0 path is only
    // worth showing when the generated list does not already contain it.
    // "The same path" is path_identity, the one rule the Preview's overlay key
    // reads too. A duplicate hides only itself (D51 call 4b); the section
    // shows when any all-0 path survives.
    for (const Path* z : best_allzero_paths(record)) {
        const std::string identity = path_identity(*z);
        const bool listed = std::any_of(flat.begin(), flat.end(), [&](const Path* p) {
            return path_identity(*p) == identity;
        });
        if (!listed) view.allzero.push_back(z);
    }
    if (view.allzero.empty()) return view;
    view.show_allzero = true;
    // The score alone: what the all-0 path costs against the optimal one is
    // its button's "N below optimal" line (build_path_buttons).
    view.allzero_label = group_thousands(view.allzero.front()->totalscore());
    return view;
}

namespace {

// The heading over the non-optimal paths, worded by score_range_text.
std::string within_label(DepthMode depth_mode, int depth_value) {
    return "Within " + score_range_text(depth_mode, depth_value);
}

}  // namespace

PathButtonsView build_path_buttons(const HydraRecord& record, int depth_mode, int depth_value) {
    PathButtonsView view;
    // The callers hold the INI's int; Settings::search_depth_mode (SE1) owns
    // what it means.
    Settings settings;
    settings.depth_mode = depth_mode;
    view.within_label = within_label(settings.search_depth_mode(), depth_value);
    const PathListView list = build_path_list(record);
    const std::optional<int64_t> optimal = record.optimal_score();
    // A cap below kSpActivationBars can never activate (D51 call 16).
    const bool cap_never_activates = record.sp_cap && *record.sp_cap < kSpActivationBars;

    // `fold` is the score group the button sits in; null for the all-0 path.
    auto add = [&](const Path* p, PathButtonView::Group group, const PathGroupView* fold) {
        PathButtonView b;
        b.path = p;
        b.group = group;
        b.notation = p->pathstring();
        if (fold) {
            b.fold = fold->score_label;
            b.fold_count =
                counted(static_cast<int64_t>(fold->paths.size()), "path", "paths");
            b.title = b.notation;
            b.score_line = fold->score_label + kFactSeparator + b.notation;
        } else {
            b.title = group_thousands(p->totalscore()) + kFactSeparator + b.notation;
        }
        if (std::optional<double> hardest = p->difficulty()) {
            b.timing = format_ms(*hardest);
            b.timing_warn = p->is_difficult();
        }
        if (group == PathButtonView::Group::AllZero && optimal) {
            // What the all-0 path costs against the optimal one. It never
            // scores above it (test_engine_sweeps pins that on the corpus).
            const int64_t shortfall = *optimal - p->totalscore();
            if (shortfall > 0) b.detail = group_thousands(shortfall) + " below optimal";
        }
        if (cap_never_activates) b.detail = "A 1-bar cap can never activate Star Power.";
        view.buttons.push_back(std::move(b));
    };
    for (const PathGroupView& g : list.groups)
        for (const Path* p : g.paths)
            add(p,
                record.is_optimal(*p) ? PathButtonView::Group::Optimal
                                      : PathButtonView::Group::Within,
                &g);
    if (list.show_allzero)
        for (const Path* p : list.allzero) add(p, PathButtonView::Group::AllZero, nullptr);
    return view;
}

void PathsTabUi::reset(size_t rows) {
    act_open.assign(rows, 0);
    backends_open.assign(rows, 1);
}

bool PathsTabUi::all_open() const {
    if (act_open.empty()) return false;
    for (char open : act_open)
        if (!open) return false;
    return true;
}

void PathsTabUi::set_all(bool open) {
    std::fill(act_open.begin(), act_open.end(), static_cast<char>(open ? 1 : 0));
}

void PathsTabUi::click_row(size_t i) {
    if (i >= act_open.size()) return;
    if (act_open[i]) {
        act_open[i] = 0;
        return;
    }
    std::fill(act_open.begin(), act_open.end(), static_cast<char>(0));
    act_open[i] = 1;
}


const PathsTabCache::Details& PathsTabCache::details(
    const Path& path, const HydraRecord& record, int record_generation,
    const SongTiming* timing, const ChordTimes& chords,
    std::optional<double> backend_limit_ms, const core::Rules& rules,
    std::optional<double> song_length_ms, bool pro_drums, GameMode game,
    std::optional<ChartCounts> chart) {
    const bool new_path = record_generation != details_generation_ || &path != details_path_;
    if (new_path || backend_limit_ms != details_backend_limit_ms_ ||
        song_length_ms != details_song_length_ms_ || pro_drums != details_pro_drums_ ||
        game != details_game_ || &chords != details_chords_ || chart != details_chart_) {
        // Stage Tour's panel has no Multiplier squeeze fold (its approved
        // mockup draws none), so there is nothing to fill.
        details_.squeezes = game == GameMode::StageTour ? std::vector<MultSqueezeView>()
                                                        : multsqueeze_views(record, pro_drums);
        details_.activations = build_activations(path, record, timing, chords, backend_limit_ms,
                                                 rules, song_length_ms, pro_drums, game, chart);
        details_.breakdown = build_score_breakdown(path, game);
        details_generation_ = record_generation;
        details_path_ = &path;
        details_backend_limit_ms_ = backend_limit_ms;
        details_song_length_ms_ = song_length_ms;
        details_pro_drums_ = pro_drums;
        details_game_ = game;
        details_chords_ = &chords;
        details_chart_ = chart;
        // What is unfolded belongs to the path; a display setting keeps it.
        if (new_path) ui_.reset(details_.activations.acts.size());
        ++details_builds_;
    }
    return details_;
}

const PathButtonsView& PathsTabCache::buttons(const HydraRecord& record, int record_generation,
                                              int depth_mode, int depth_value) {
    if (record_generation != buttons_generation_ || depth_mode != buttons_depth_mode_ ||
        depth_value != buttons_depth_value_) {
        buttons_ = build_path_buttons(record, depth_mode, depth_value);
        buttons_generation_ = record_generation;
        buttons_depth_mode_ = depth_mode;
        buttons_depth_value_ = depth_value;
        ++buttons_builds_;
    }
    return buttons_;
}

}  // namespace hydra::app
