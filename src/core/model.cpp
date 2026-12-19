#include "core/model.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>

#include "core/backend_value.h"
#include "core/pad_order.h"       // same_pad
#include "core/scoring.h"         // category_scores, multsqueeze_gain
#include "core/squeeze_rating.h"  // timing_tiers, tier_for
#include "core/stars.h"           // score_without_solo

namespace hydra {

// ---- enums --------------------------------------------------------------

std::string color_str(NoteColor c) {
    switch (c) {
        case NoteColor::Kick: return "Kick";
        case NoteColor::Red: return "Red";
        case NoteColor::Yellow: return "Yellow";
        case NoteColor::Blue: return "Blue";
        case NoteColor::Green: return "Green";
    }
    return "";
}

std::string dynamic_str(NoteDynamicType t) {
    switch (t) {
        case NoteDynamicType::Normal: return "none";
        case NoteDynamicType::Ghost: return "ghost";
        case NoteDynamicType::Accent: return "accent";
    }
    return "none";
}

std::string dynamic_label(NoteDynamicType t) {
    if (t == NoteDynamicType::Normal) return "";
    std::string word = dynamic_str(t);
    word[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(word[0])));
    return word;
}

std::string color_notationstr(NoteColor c) {
    switch (c) {
        case NoteColor::Kick: return "K";
        case NoteColor::Red: return "R";
        case NoteColor::Yellow: return "Y";
        case NoteColor::Blue: return "B";
        case NoteColor::Green: return "G";
    }
    return "";
}

std::string note_label(const ChordNote& note, bool pro) {
    if (!has_pad(note)) return "No pad";
    if (note.colortype == NoteColor::Kick) return lane_flag(note) ? "2x kick" : "Kick";
    const std::string colour = color_str(note.colortype);
    if (!allows_cymbals(note.colortype)) return pro ? colour + " snare" : colour;  // red
    if (note.is_cymbal()) return colour + " cymbal";
    return pro ? colour + " tom" : colour;
}

// ---- ChordNote ----------------------------------------------------------

bool ChordNote::operator==(const ChordNote& o) const {
    return colortype == o.colortype && dynamictype == o.dynamictype &&
           cymbaltype == o.cymbaltype && is2x == o.is2x;
}

// The note's name (note_label, with the Pro Drums setting `pro`), then a
// ghost or accent in parentheses, so a ghost 2x kick reads "2x kick (Ghost)".
// Every lane carries dynamics, the kick included (ADR 0012).
std::string ChordNote::str(bool pro) const {
    const std::string word = dynamic_label(dynamictype);
    return note_label(*this, pro) + (word.empty() ? "" : " (" + word + ")");
}

int ChordNote::plain_basescore(const GameRules& game) const {
    return kNoteBasePoints + (is_cymbal() ? game.cymbal_bonus_points : 0);
}

int ChordNote::basescore(const GameRules& game) const {
    const int points = plain_basescore(game);
    if (!is_dynamic()) return points;
    switch (game.dynamics_pay) {
        case DynamicsPay::Doubled: return points * 2;
        case DynamicsPay::Plain: return points;
    }
    throw std::logic_error("ChordNote::basescore: a dynamics rule with no reading");
}

// ---- Chord: code --------------------------------------------------------

bool lane_allows_flag(NoteColor c) {
    return c == NoteColor::Kick || allows_cymbals(c);
}

void set_lane_flag(ChordNote& note) {
    if (!lane_allows_flag(note.colortype))
        throw std::logic_error("set_lane_flag: " + color_str(note.colortype) +
                               " has no flag");
    if (note.colortype == NoteColor::Kick) note.is2x = true;
    else note.cymbaltype = NoteCymbalType::Cymbal;
}

bool lane_flag(const ChordNote& note) {
    return note.colortype == NoteColor::Kick ? note.is2x : note.is_cymbal();
}

uint32_t lane_bit(const ChordNote& note) {
    switch (note.colortype) {
        case NoteColor::Kick: return 0x1u;
        case NoteColor::Red: return 0x2u;
        case NoteColor::Yellow: return note.is_cymbal() ? 0x20u : 0x04u;
        case NoteColor::Blue: return note.is_cymbal() ? 0x40u : 0x08u;
        case NoteColor::Green: return note.is_cymbal() ? 0x80u : 0x10u;
        case NoteColor::NoPad: break;
    }
    throw std::logic_error("lane_bit: a note with no lane");
}

bool has_pad(const ChordNote& note) { return note.colortype != NoteColor::NoPad; }

namespace {

// Whether two notes sit on one pad: same_pad, asked only of two notes that
// have a pad, since a note on no pad has no lane_bit to compare.
bool on_one_pad(const ChordNote& a, const ChordNote& b) {
    return has_pad(a) && has_pad(b) && same_pad(a, b);
}

}  // namespace

// One note's character in Chord::code.
static char code_char(const ChordNote& note) {
    // A flag this lane cannot carry (a red cymbal, a 2x pad, a kick
    // cymbal) never comes out of the parsers; spelling it anyway would
    // read back as a different chord. The note must be its plain self or
    // its lane's flagged self (set_lane_flag), nothing else.
    ChordNote plain = note;
    plain.is2x = false;
    plain.cymbaltype = NoteCymbalType::Normal;
    bool stray_flag = note != plain;
    if (stray_flag && lane_allows_flag(note.colortype)) {
        ChordNote flagged = plain;
        set_lane_flag(flagged);
        stray_flag = note != flagged;
    }
    if (stray_flag)
        throw std::logic_error("chord note has a flag its lane cannot carry");
    char ch = note.dynamictype == NoteDynamicType::Ghost    ? 'g'
              : note.dynamictype == NoteDynamicType::Accent ? 'a'
                                                            : 'n';
    if (lane_flag(note)) ch = static_cast<char>(ch - 'a' + 'A');
    return ch;
}

std::string Chord::code() const {
    std::string out(kLanes, '.');
    for (size_t i = 0; i < kLanes; ++i)
        if (notemap_[i].has_value()) out[i] = code_char(*notemap_[i]);
    if (second_count_ != 0) {
        std::string seconds(kLanes, '.');
        for (size_t i = 0; i < kLanes; ++i) {
            const NoteColor c = static_cast<NoteColor>(i + 1);
            if (allows_cymbals(c) && second_note(c).has_value()) seconds[i] = code_char(*second_note(c));
        }
        out += "+" + seconds;
    }
    if (odd_count_ == 0) return out;
    // The odd notes on pads: the k-th "=" group holds each lane's k-th odd
    // note, so a lane's odd notes keep the order they were placed in.
    for (size_t group = 0;; ++group) {
        std::string further(kLanes, '.');
        bool any = false;
        for (size_t i = 0; i < kLanes; ++i) {
            const NoteColor c = static_cast<NoteColor>(i + 1);
            size_t seen = 0;
            for (size_t k = 0; k < odd_count_; ++k) {
                if (odd_notes_[k].colortype != c) continue;
                if (seen++ == group) {
                    further[i] = code_char(odd_notes_[k]);
                    any = true;
                    break;
                }
            }
        }
        if (!any) break;
        out += "=" + further;
    }
    std::string no_pad;
    for (size_t k = 0; k < odd_count_; ++k)
        if (!has_pad(odd_notes_[k])) no_pad += code_char(odd_notes_[k]);
    if (!no_pad.empty()) out += "-" + no_pad;
    return out;
}

// ---- Chord: rest --------------------------------------------------------

bool Chord::operator==(const Chord& o) const {
    // Two games price the same notes differently, so their chords differ.
    if (game_rules_ != o.game_rules_) return false;
    for (size_t i = 0; i < kLanes; ++i) {
        if (notemap_[i].has_value() != o.notemap_[i].has_value()) return false;
        if (notemap_[i].has_value() && !(*notemap_[i] == *o.notemap_[i]))
            return false;
    }
    if (second_count_ != o.second_count_) return false;
    if (second_count_ != 0 && second_notes_ != o.second_notes_) return false;
    // Odd notes are compared in the order note_list lists them (and code
    // spells them): the notes on no pad in the order placed, then each pad's
    // own notes in the order placed. Two odd notes on different pads keep no
    // order between them.
    if (odd_count_ != o.odd_count_) return false;
    const NoteColor groups[] = {NoteColor::NoPad, NoteColor::Kick, NoteColor::Red,
                                NoteColor::Yellow, NoteColor::Blue, NoteColor::Green};
    for (NoteColor group : groups) {
        size_t mine = 0;
        size_t theirs = 0;
        for (;;) {
            while (mine < odd_count_ && odd_notes_[mine].colortype != group) ++mine;
            while (theirs < o.odd_count_ && o.odd_notes_[theirs].colortype != group) ++theirs;
            if ((mine == odd_count_) != (theirs == o.odd_count_)) return false;
            if (mine == odd_count_) break;
            if (odd_notes_[mine++] != o.odd_notes_[theirs++]) return false;
        }
    }
    return true;
}

namespace {

// A lane colour's place in Chord's lane arrays. NoPad has no lane.
size_t chord_lane_slot(NoteColor c) {
    if (c == NoteColor::NoPad) throw std::logic_error("Chord::at: a note on no pad has no lane");
    return static_cast<size_t>(static_cast<int>(c) - 1);
}

}  // namespace

std::optional<ChordNote>& Chord::at(NoteColor c) {
    return notemap_[chord_lane_slot(c)];
}

const std::optional<ChordNote>& Chord::at(NoteColor c) const {
    return notemap_[chord_lane_slot(c)];
}

std::optional<ChordNote>& Chord::second_note(NoteColor c) {
    if (!allows_cymbals(c))
        throw std::logic_error("second_note: " + color_str(c) + " cannot carry a cymbal");
    return second_notes_[cymbal_lanes_below(static_cast<int>(c))];
}

const std::optional<ChordNote>& Chord::second_note(NoteColor c) const {
    if (!allows_cymbals(c))
        throw std::logic_error("second_note: " + color_str(c) + " cannot carry a cymbal");
    return second_notes_[cymbal_lanes_below(static_cast<int>(c))];
}

void Chord::refuse_if_two_notes(NoteColor c, const char* what) const {
    if (second_count_ != 0 && allows_cymbals(c) && second_note(c).has_value())
        throw std::logic_error(std::string(what) + ": " + color_str(c) +
                               " holds its pad and its cymbal as two notes");
    for (size_t i = 0; i < odd_count_; ++i)
        if (odd_notes_[i].colortype == c)
            throw std::logic_error(std::string(what) + ": " + color_str(c) +
                                   " holds more than one note");
}

void Chord::add_odd_note(const ChordNote& note) {
    if (odd_count_ >= kMostOddNotes)
        throw std::logic_error("place_shuffled_note: the chord holds kMostOddNotes odd notes already");
    odd_notes_[odd_count_++] = note;
}

Chord::NoteList Chord::note_list(bool basesorted) const {
    NoteList out;
    if (second_count_ == 0 && odd_count_ == 0) {
        for (const auto& slot : notemap_)
            if (slot.has_value()) out.notes_[out.count_++] = *slot;
    } else {
        // Notes on no pad first, then each lane's slots, then that lane's odd
        // notes, each group in the order placed (the header's order).
        for (size_t k = 0; k < odd_count_; ++k)
            if (!has_pad(odd_notes_[k])) out.notes_[out.count_++] = odd_notes_[k];
        for (size_t i = 0; i < kLanes; ++i) {
            if (notemap_[i].has_value()) out.notes_[out.count_++] = *notemap_[i];
            const NoteColor c = static_cast<NoteColor>(i + 1);
            if (second_count_ != 0 && allows_cymbals(c) && second_note(c).has_value())
                out.notes_[out.count_++] = *second_note(c);
            for (size_t k = 0; k < odd_count_; ++k)
                if (odd_notes_[k].colortype == c) out.notes_[out.count_++] = odd_notes_[k];
        }
    }
    if (!basesorted) return out;
    // An insertion sort moves a note only past higher scores, so ties keep
    // lane order: the stable sort the header promises, with no heap. Only an
    // odd note can share a pad with another note of its chord, so only a
    // chord with odd notes asks whether a note would pass one on its own pad.
    const bool may_share_pads = odd_count_ != 0;
    for (size_t i = 1; i < out.count_; ++i) {
        const ChordNote x = out.notes_[i];
        const int bx = x.basescore(*game_rules_);
        size_t j = i;
        while (j > 0 && bx < out.notes_[j - 1].basescore(*game_rules_) &&
               !(may_share_pads && on_one_pad(x, out.notes_[j - 1]))) {
            out.notes_[j] = out.notes_[j - 1];
            --j;
        }
        out.notes_[j] = x;
    }
    return out;
}

std::vector<ChordNote> Chord::notes(bool basesorted) const {
    const NoteList list = note_list(basesorted);
    return std::vector<ChordNote>(list.begin(), list.end());
}

int Chord::count() const {
    int n = 0;
    for (const auto& slot : notemap_)
        if (slot.has_value()) ++n;
    return n + second_count_ + odd_count_;
}

int Chord::hands_count() const {
    return at(NoteColor::Kick).has_value() ? count() - 1 : count();
}

std::string Chord::rowstr(bool pro) const {
    std::vector<ChordNote> ns = notes();
    std::string inner;
    for (size_t i = 0; i < ns.size(); ++i) {
        if (i) inner += " - ";
        inner += ns[i].str(pro);
    }
    return "[" + inner + "]";
}

static bool keeps_second_note(const GameRules& game, const ChordNote& held, const ChordNote& fresh);

std::string Chord::notationstr() const {
    std::string krybg = "[";
    for (size_t k = 0; k < odd_count_; ++k)
        if (!has_pad(odd_notes_[k])) krybg += "-";
    const NoteColor order[kLanes] = {NoteColor::Kick, NoteColor::Red,
                                NoteColor::Yellow, NoteColor::Blue,
                                NoteColor::Green};
    for (NoteColor c : order) {
        if (!at(c).has_value()) {
            krybg += " ";
            continue;
        }
        size_t letters = 1;
        // A pad and its cymbal held as two notes: the game that keeps them
        // apart (keeps_second_note) gets them from the chart, and its slot
        // keeps one letter. A game that refuses them gets them only from
        // place_shuffled_note, and they are written as one more letter.
        if (second_count_ != 0 && allows_cymbals(c) && second_note(c).has_value() &&
            !keeps_second_note(*game_rules_, *at(c), *second_note(c)))
            ++letters;
        for (size_t k = 0; k < odd_count_; ++k)
            if (odd_notes_[k].colortype == c) ++letters;
        for (size_t n = 0; n < letters; ++n) krybg += color_notationstr(c);
    }
    return krybg + "]";
}

void Chord::apply_disco_flip() {
    refuse_if_two_notes(NoteColor::Red, "apply_disco_flip");
    refuse_if_two_notes(NoteColor::Yellow, "apply_disco_flip");
    std::optional<ChordNote> red = at(NoteColor::Red);
    std::optional<ChordNote> yellow = at(NoteColor::Yellow);

    if (red) {
        red->cymbaltype = NoteCymbalType::Cymbal;
        red->colortype = NoteColor::Yellow;
    }
    if (yellow) {
        yellow->cymbaltype = NoteCymbalType::Normal;
        yellow->colortype = NoteColor::Red;
    }

    at(NoteColor::Red) = yellow;
    at(NoteColor::Yellow) = red;
}

void Chord::apply_flam_conversion(FillDeadlineRule rule) {
    if (hands_count() != 1) return;
    ChordNote flam = activation_note();
    switch (flam.colortype) {
        case NoteColor::Red: flam.colortype = NoteColor::Yellow; break;
        case NoteColor::Yellow: flam.colortype = NoteColor::Blue; break;
        case NoteColor::Blue:
            // Clone Hero 1.0 moves a blue tom itself down to yellow before it
            // adds the green copy (NL-97). The chord holds one pad, so the
            // yellow lane is empty and the blue lane holds this note alone.
            if (rule == FillDeadlineRule::Ch10 && !flam.is_cymbal()) {
                ChordNote moved = flam;
                moved.colortype = NoteColor::Yellow;
                at(NoteColor::Blue).reset();
                insert_note(moved);
            }
            flam.colortype = NoteColor::Green;
            break;
        case NoteColor::Green: flam.colortype = NoteColor::Blue; break;
        default: break;  // Kick: no conversion, as the Python match has no case.
    }
    insert_note(flam);
}

// Whether `game` keeps `fresh` as a second note beside `held`, a note of the
// same colour already in the chord. add_note asks it, so it is the reading of
// GameRules::same_colour_notes.
static bool keeps_second_note(const GameRules& game, const ChordNote& held, const ChordNote& fresh) {
    switch (game.same_colour_notes) {
        case SameColourNotes::Refused: return false;
        case SameColourNotes::PadAndCymbalApart:
            return allows_cymbals(fresh.colortype) && held.is_cymbal() != fresh.is_cymbal();
    }
    throw std::logic_error("add_note: a same-colour rule with no reading");
}

ChordNote& Chord::add_note(NoteColor color, NoteCymbalType cymbal) {
    const bool flagged = cymbal == NoteCymbalType::Cymbal;
    // Refused before any slot is written, so a throw leaves the chord as it was.
    if (flagged && !allows_cymbals(color))
        throw std::logic_error("add_note: " + color_str(color) + " cannot carry a cymbal");
    std::optional<ChordNote>& slot = at(color);
    if (!slot.has_value()) {
        // An empty lane: the note is built in its own slot. set_lane_flag
        // cannot throw here, as the lane can carry a cymbal.
        ChordNote& note = slot.emplace(ChordNote{color});
        if (flagged) set_lane_flag(note);
        return note;
    }
    ChordNote fresh{color};
    if (flagged) set_lane_flag(fresh);
    // keeps_second_note is false for a lane with no cymbal, so second_note
    // is asked only of a lane that has the slot.
    if (!keeps_second_note(*game_rules_, *slot, fresh) || second_note(color).has_value())
        throw ChartFileError("Duplicate note.");
    if (count() >= static_cast<int>(kMostNotes))
        throw std::logic_error("add_note: the chord holds kMostNotes notes already");
    // The pad stays in its lane and the cymbal takes the second slot, so
    // at() and note_list's order do not depend on which came first.
    std::optional<ChordNote>& second = second_note(color);
    ++second_count_;
    if (fresh.is_cymbal()) {
        second = fresh;
        return *second;
    }
    second = *slot;
    slot = fresh;
    return *slot;
}

void Chord::insert_note(const ChordNote& note) {
    refuse_if_two_notes(note.colortype, "insert_note");
    at(note.colortype) = note;
}

void Chord::place_shuffled_note(const ChordNote& note) {
    // Every refusal comes before any slot is written, so a throw leaves the
    // chord as it was.
    if (count() >= static_cast<int>(kMostNotes))
        throw std::logic_error("place_shuffled_note: the chord holds kMostNotes notes already");
    if (!has_pad(note)) {
        if (note.is2x || note.is_cymbal())
            throw std::logic_error("place_shuffled_note: a note on no pad carries a lane flag");
        add_odd_note(note);
        return;
    }
    std::optional<ChordNote>& slot = at(note.colortype);
    if (!slot.has_value()) {
        slot = note;
        return;
    }
    if (note.colortype == NoteColor::Kick)
        throw std::logic_error("place_shuffled_note: a second kick (the shuffle never moves the kick)");
    // A tom and a cymbal of one colour are two pads (lane_bit), so the second
    // of them takes the second-note slot, with the pad kept in the lane as
    // add_note keeps it. Both are then the first note placed on their pad.
    if (allows_cymbals(note.colortype) && slot->is_cymbal() != note.is_cymbal()) {
        std::optional<ChordNote>& second = second_note(note.colortype);
        if (!second.has_value()) {
            ++second_count_;
            if (note.is_cymbal()) {
                second = note;
            } else {
                second = *slot;
                slot = note;
            }
            return;
        }
    }
    // A further note on a pad a slot already holds.
    add_odd_note(note);
}

// The one owner of what a note plays as when a second ghost or accent mark
// lands on it: the merged kick below and the .chart markers both call it.
// Clone Hero keeps every mark on the chart note, and its note-list builder
// (0x20D4BE0, at 0x20D4E1F to 0x20D4E45) then gives the play note one, with
// accent ahead of ghost.
static void add_dynamic_mark(ChordNote& note, NoteDynamicType mark) {
    if (note.is_accent() || mark == NoteDynamicType::Normal) return;
    note.dynamictype = mark;
}

// Clone Hero's readers keep both kicks; its track finalizer then ORs their
// flags onto one of them and deletes the other (0x215B8C0, 0x5DB0C0), so the
// kick that stays carries the 2x mark and both kicks' ghost or accent marks.
ChordNote& Chord::add_kick(bool is2x, NoteDynamicType dyn) {
    std::optional<ChordNote>& kick = at(NoteColor::Kick);
    if (!kick.has_value()) {
        ChordNote& added = add_note(NoteColor::Kick);
        added.dynamictype = dyn;
        if (is2x) set_lane_flag(added);
        return added;
    }
    // Two kicks of one kind: add_note raises the duplicate.
    if (lane_flag(*kick) == is2x) return add_note(NoteColor::Kick);
    set_lane_flag(*kick);
    add_dynamic_mark(*kick, dyn);
    return *kick;
}

void Chord::add_2x() { add_kick(true, NoteDynamicType::Normal); }

bool Chord::apply_2x_bass(bool bass2x) {
    std::optional<ChordNote>& kick = at(NoteColor::Kick);
    if (bass2x || !kick.has_value() || !lane_flag(*kick)) return false;
    kick.reset();
    return true;
}

// A cymbal, ghost or accent marker with no note of its colour under it is a
// malformed line, like a duplicate note. It raises ChartFileError, which the
// .chart parser's per-op catch drops, so the rest of the chart loads. Clone
// Hero keeps a marker's flag only on a note whose field matches the marker's
// (0x214CEE0, docs/audit/note-shuffle/step0/open2/f214cee0.asm lines 46 to
// 48). That field is taken to be the colour; the listing does not name it.
void Chord::apply_cymbal(NoteColor color) {
    if (!at(color)) throw ChartFileError("cymbal marker with no note under it");
    refuse_if_two_notes(color, "apply_cymbal");
    at(color)->cymbaltype = NoteCymbalType::Cymbal;
}

void Chord::apply_ghost(NoteColor color) {
    if (!at(color)) throw ChartFileError("ghost marker with no note under it");
    refuse_if_two_notes(color, "apply_ghost");
    add_dynamic_mark(*at(color), NoteDynamicType::Ghost);
}

void Chord::apply_accent(NoteColor color) {
    if (!at(color)) throw ChartFileError("accent marker with no note under it");
    refuse_if_two_notes(color, "apply_accent");
    add_dynamic_mark(*at(color), NoteDynamicType::Accent);
}

// The note Clone Hero flags as the chord's activation note: the pad with the
// highest lane_bit, and the kick only when the chord has no pad. Clone Hero
// 1.0 (4045) keeps the highest set bit of the pads masked with 0x7F
// (docs/clone-hero/code/4045/fill_generator.cs, section F3); 1.1 (6142) keeps
// the highest set bit of all (FL-09 on docs/clone-hero/04-fills.md). Both
// rank the pads the way lane_bit does, a cymbal above every tom, so one order
// serves both.
const ChordNote& Chord::activation_note() const {
    const ChordNote* best_pad = nullptr;
    const ChordNote* kick = nullptr;
    for (const std::optional<ChordNote>& slot : notemap_) {
        if (!slot.has_value()) continue;
        if (slot->colortype == NoteColor::Kick) kick = &*slot;
        else if (!best_pad || lane_bit(*slot) > lane_bit(*best_pad)) best_pad = &*slot;
    }
    // A second-note slot holds the cymbal of a lane whose pad is in the lane
    // (add_note, place_shuffled_note), so it is never the kick. The odd notes
    // are not read: each is either on no pad, which has no pad to rank, or a
    // further note on a pad a slot already holds, placed after that slot's
    // note. So the first note placed on each pad is always in a slot, and the
    // strict comparison keeps it when two notes share the highest pad.
    if (second_count_ != 0)
        for (const std::optional<ChordNote>& slot : second_notes_)
            if (slot.has_value() && (!best_pad || lane_bit(*slot) > lane_bit(*best_pad)))
                best_pad = &*slot;
    if (best_pad) return *best_pad;
    if (kick) return *kick;
    throw std::runtime_error("activation_note on empty chord");
}

// ---- SPSqueeze ----------------------------------------------------------

std::optional<SqueezeKind> squeeze_kind_from_name(std::string_view name) {
    for (SqueezeKind kind : {SqueezeKind::SqIn, SqueezeKind::SqOut})
        if (name == SPSqueeze{kind, 0.0}.type_name()) return kind;
    return std::nullopt;
}

// ---- BackendSqueeze -----------------------------------------------------

bool BackendSqueeze::operator==(const BackendSqueeze& o) const {
    return timecode == o.timecode && chord == o.chord && sp_points == o.sp_points &&
           sqout_sp_points == o.sqout_sp_points && offset_ == o.offset_ &&
           forced_sp_points == o.forced_sp_points;
}

double SqueezeOffset::read(int64_t tick) const {
    if (!ms_)
        throw std::logic_error("backend row on tick " + std::to_string(tick) + " has no offset");
    return *ms_;
}

std::string BackendSqueeze::summarystr(bool squeezed_out, std::optional<double> effective_ms,
                                       double leeway_ms) const {
    const double off = offset();
    const double needed = backend_row_timing(off, squeezed_out, leeway_ms, forced_sp_points);
    // The eff. figure is the same need after the frontend scale (rate_note),
    // so it is banded in place of the raw one. A need of 0 is banded as it
    // stands, so the row reads the first tier whatever its scale (D276 item
    // 2); backend_row_timing says what a 0 means on each row.
    const double banded = (needed > 0.0 && effective_ms) ? *effective_ms : needed;
    std::string word = tier_for(banded, timing_tiers()).first;
    // A row the engine does not count says so, squeezed out or not
    // (finding 33, D48 Q6): the same test the engine prices with.
    if (!core::counted_without_squeeze(off, leeway_ms, forced_sp_points)) word += " (uncounted)";
    return word;
}

// ---- MultSqueeze --------------------------------------------------------

MultSqueeze::MultSqueeze(Chord chord, int combo)
    : chord_(std::move(chord)), combo_(combo) {
    validate();
}

// Every chord of any size whose notes straddle a multiplier step
// (crosses_multiplier_step) counts (D51 call 3, with the user's note that 4-
// and 5-note chords are valid in Clone Hero, so Hydra must get them right).
// A note on no pad (has_pad) is never hit: it adds nothing to the streak and
// pays nothing (NL-96), so only the notes on a pad are counted and compared.
bool MultSqueeze::applies(const Chord& chord, int combo) {
    const GameRules& game = chord.game_rules();
    const Chord::NoteList notes = chord.note_list();
    int hit = 0;
    const ChordNote* first = nullptr;
    bool differ = false;
    for (const ChordNote& n : notes) {
        if (!has_pad(n)) continue;
        ++hit;
        if (!first) first = &n;
        else if (n.basescore(game) != first->basescore(game)) differ = true;
    }
    if (!crosses_multiplier_step(combo, hit)) return false;
    // A chord whose notes are all worth the same has nothing to squeeze.
    return differ;
}

void MultSqueeze::validate() const {
    if (!applies(chord_, combo_))
        throw std::invalid_argument("not a multiplier squeeze at this combo");
}

// The multiplier the last note is paid at when the chord is hit in the best
// order, read from the payout.
int MultSqueeze::multiplier() const { return category_scores(chord_, combo_).multiplier_after; }

namespace {

// The notes of a multiplier-squeeze chord the player has to place, read from
// the payouts: `first` must be hit before the step, `last` past it.
struct SqueezeAdvice {
    std::vector<ChordNote> first;
    std::vector<ChordNote> last;
};

SqueezeAdvice squeeze_advice(const Chord& chord, int combo) {
    // In the best order (cheapest first) the notes past the step are the
    // ones paid at a higher multiplier than the first note.
    std::vector<CategoryScores> per_note;
    category_scores(chord, combo, &per_note);
    const GameRules& game = chord.game_rules();
    const std::vector<ChordNote> listed = chord.notes(true);
    if (per_note.size() != listed.size())
        throw std::logic_error("squeeze_advice: category_scores priced a different number of notes than the chord lists");
    // A note on no pad (has_pad) is never hit, so the player has no press to
    // place for it: only the notes on a pad are read, each beside its payout.
    std::vector<ChordNote> best;
    std::vector<int> multipliers;
    for (size_t i = 0; i < listed.size(); ++i) {
        if (!has_pad(listed[i])) continue;
        best.push_back(listed[i]);
        multipliers.push_back(per_note[i].multiplier);
    }
    size_t step = 1;
    while (step < best.size() && multipliers[step] == multipliers[0]) ++step;
    if (step >= best.size())
        throw std::logic_error("squeeze_advice: no note on a pad is paid past the multiplier step");
    const int dearest_before = best[step - 1].basescore(game);
    const int cheapest_past = best[step].basescore(game);

    // A note cheaper than every note past the step has to stay before it, and
    // a note dearer than every note before the step has to cross it. A note
    // worth the value the two sides share can go either way.
    std::vector<ChordNote> must_stay, must_cross;
    for (const ChordNote& note : best) {
        if (note.basescore(game) < cheapest_past) must_stay.push_back(note);
        if (note.basescore(game) > dearest_before) must_cross.push_back(note);
    }
    SqueezeAdvice advice;
    if (must_cross.empty()) {
        advice.first = must_stay;
    } else if (must_stay.empty()) {
        advice.last = must_cross;
    } else if (dearest_before == cheapest_past) {
        // Tied notes fill the middle, so both ends need naming.
        advice.first = must_stay;
        advice.last = must_cross;
    } else if (must_stay.size() == 1) {
        // One note alone before the step: placing it settles the order.
        advice.first = must_stay;
    } else {
        // Otherwise name every note that crosses (D51 call 3).
        advice.last = must_cross;
    }
    return advice;
}

// "[Yellow cymbal] and [Blue cymbal]": each note as its own one-note chord,
// named in the Pro Drums setting's words (Chord::rowstr).
std::string joined_notes(const std::vector<ChordNote>& notes, bool pro) {
    std::string joined;
    for (const ChordNote& note : notes) {
        Chord one;  // named only, never priced
        one.insert_note(note);
        if (!joined.empty()) joined += " and ";
        joined += one.rowstr(pro);
    }
    return joined;
}

}  // namespace

// "high" when the advice names notes to hit last, "low" when it names only
// notes to hit first.
std::string MultSqueeze::direction() const {
    return squeeze_advice(chord_, combo_).last.empty() ? "low" : "high";
}

int MultSqueeze::gain() const { return multsqueeze_gain(chord_, combo_); }

std::string MultSqueeze::notationstr() const {
    return std::to_string(multiplier()) + "x";
}

std::string MultSqueeze::howto(bool pro) const {
    const SqueezeAdvice advice = squeeze_advice(chord_, combo_);
    if (advice.last.empty()) return "Hit " + joined_notes(advice.first, pro) + " first.";
    if (advice.first.empty()) return "Hit " + joined_notes(advice.last, pro) + " last.";
    return "Hit " + joined_notes(advice.first, pro) + " first and " + joined_notes(advice.last, pro) +
           " last.";
}

// ---- Activation ---------------------------------------------------------

// The early fill is E0-grade (is_e0 owns the window), skipped fills or not:
// is_e0 with none skipped, at the window this activation's search ran under,
// under the game its chord was read under.
bool Activation::is_e_critical() const { return is_e0(chord.game_rules(), e_offset, 0, e_window_ms); }

bool Activation::is_E0() const { return is_e0(chord.game_rules(), e_offset, skips(), e_window_ms); }

std::optional<double> Activation::e_difficulty(bool verbose) const {
    if (!has_early_fill(chord.game_rules())) return std::nullopt;
    if (is_E0() || verbose) return early_fill_difficulty(e_offset.value());
    return std::nullopt;
}

std::vector<ActivationTiming> Activation::badge_timings() const {
    std::vector<ActivationTiming> out;
    // Every E-critical activation lists its early fill, time to spare or not
    // (D261); an E0 is always E-critical. Without skips it is required; with
    // skips it is the optional fill of D48 Q10.
    if (is_e_critical()) {
        const double ms = *e_difficulty(/*verbose=*/true);
        const bool required = is_E0();
        out.push_back({TimingPart::EarlyFill, ms, required, required && past_difficult_floor(ms)});
    }
    for (const SPSqueeze& sq : sqinouts)
        out.push_back({sq.kind == SqueezeKind::SqIn ? TimingPart::SqueezeIn : TimingPart::SqueezeOut,
                       sq.difficulty(), !sq.needs_no_timing(), sq.is_difficult()});
    return out;
}

std::optional<HardestTiming> Activation::hardest() const {
    // Only timings that need hitting take part (D51 call 4, D302): a squeeze
    // that needs no timing (SPSqueeze::needs_no_timing) and an early fill with
    // time to spare (early_fill_needs_timing) never name the hardest part.
    const std::vector<ActivationTiming> all = badge_timings();
    std::optional<HardestTiming> best;
    // Squeezes first, in list order, and only a strictly larger value takes
    // over: so a tie keeps the first squeeze, and the fill below must beat
    // every squeeze to be named.
    for (const ActivationTiming& t : all)
        if (t.part != TimingPart::EarlyFill && t.required && (!best || t.ms > best->ms))
            best = HardestTiming{t.part, t.ms};
    for (const ActivationTiming& t : all) {
        if (t.part != TimingPart::EarlyFill || !early_fill_needs_timing(e_offset.value())) continue;
        // A required fill competes; the optional one answers only when
        // nothing else does (D48 Q10).
        if (t.required ? (!best || t.ms > best->ms) : !best) best = HardestTiming{t.part, t.ms};
    }
    return best;
}

std::optional<double> Activation::difficulty() const {
    const std::optional<HardestTiming> h = hardest();
    if (!h) return std::nullopt;
    // An optional early fill is never required, so it is not a difficulty.
    if (h->part == TimingPart::EarlyFill && !is_E0()) return std::nullopt;
    return h->ms;
}

bool Activation::within_ms_limit(double limit_ms) const {
    for (const SPSqueeze& sq : sqinouts)
        if (!sq.within_limit(limit_ms)) return false;
    return fill_within_limit(chord.game_rules(), e_offset, skips(), limit_ms, e_window_ms);
}

bool Activation::is_difficult() const {
    const std::optional<double> d = difficulty();
    return d && past_difficult_floor(*d);
}

std::string Activation::notationstr() const {
    std::string e = is_e_critical() ? "E" : "";
    std::string syms;
    for (const SPSqueeze& sq : sqinouts) syms += sq.symbol();
    return e + std::to_string(skips()) + syms;
}

std::string Activation::notationstr_verbose() const {
    std::vector<std::string> timings;
    if (is_e_critical()) timings.push_back(format_ms(*e_difficulty(true)));
    for (const SPSqueeze& sq : sqinouts) timings.push_back(format_ms(sq.difficulty()));

    if (timings.empty()) return notationstr();

    std::string joined;
    for (size_t i = 0; i < timings.size(); ++i) {
        if (i) joined += "/";
        joined += timings[i];
    }
    return notationstr() + " (" + joined + ")";
}

// ---- Path ---------------------------------------------------------------

std::vector<Activation> Path::all_activations() const {
    const ActivationWalk walk = walk_activations();
    return std::vector<Activation>(walk.begin(), walk.end());
}

bool Path::has_activations() const { return !walk_activations().empty(); }

std::vector<int64_t> Path::bank_arrivals(size_t i) const {
    const ActivationWalk acts = walk_activations();
    return i == acts.size() ? trailing_bank_ticks : acts[i].bank_rise_ticks;
}

int64_t Path::totalscore() const {
    return score_total(notes_points, score_combo, score_sp, score_solo, score_accents,
                       score_ghosts);
}

std::string Path::pathstring() const {
    if (!has_activations()) return "(No activations.)";
    const ActivationWalk acts = walk_activations();
    std::string out;
    for (size_t i = 0; i < acts.size(); ++i) {
        if (i) out += " ";
        out += acts[i].notationstr();
    }
    return out;
}

std::string Path::pathstring_verbose(const std::vector<MultSqueeze>& multsqueezes) const {
    std::vector<std::string> sections;

    if (!multsqueezes.empty()) {
        std::string s;
        for (size_t i = 0; i < multsqueezes.size(); ++i) {
            if (i) s += ", ";
            s += multsqueezes[i].notationstr();
        }
        sections.push_back(s);
    } else {
        sections.push_back("(No mult squeezes.)");
    }

    if (has_activations()) {
        const ActivationWalk acts = walk_activations();
        std::string s;
        for (size_t i = 0; i < acts.size(); ++i) {
            if (i) s += " ";
            s += acts[i].notationstr_verbose();
        }
        sections.push_back(s);
    } else {
        sections.push_back("(No activations.)");
    }

    sections.push_back("Score: " + group_thousands(totalscore()));

    std::string out;
    for (size_t i = 0; i < sections.size(); ++i) {
        if (i) out += kPathSectionSeparator;
        out += sections[i];
    }
    return out;
}

std::string path_identity(const Path& path) {
    // "score|tick>deact tick ..." with "-" for an activation that has no
    // deact tick. Only compared, so the form just has to be unambiguous.
    std::string out = std::to_string(path.totalscore()) + "|";
    for (const Activation& act : path.walk_activations()) {
        const std::optional<int64_t> deact = act.deact_tick();
        out += std::to_string(act.timecode.ticks()) + ">" +
               (deact ? std::to_string(*deact) : std::string("-")) + " ";
    }
    return out;
}

int Path::recount_tied_paths() {
    tied_count = 1;
    for (Path& v : variants) {
        v.recount_tied_paths();
        tied_count += v.tied_count;
    }
    return tied_count;
}

void Path::prepare_variants() {
    const ActivationWalk mine = walk_activations();
    for (Path& v : variants) {
        const size_t vp = static_cast<size_t>(v.var_point.value_or(0));
        v.variant_tail.clear();
        for (size_t i = vp; i < mine.size(); ++i) v.variant_tail.push_back(mine[i]);
        v.notecount = notecount;
        // The six score lines and base_unpaid are the variant's own: two tied
        // paths can have passed over different fills (Engine::emit_variant
        // sets them). So are trailing_bank_ticks (D3, finding 89) and
        // trailing_skipped_fill_ticks, which the engine emits beside it.
        v.prepare_variants();
    }
}

void Path::make_standalone() {
    activations = all_activations();
    variant_tail.clear();
    var_point.reset();
}

std::optional<double> Path::difficulty() const {
    std::optional<double> best;
    for (const Activation& act : walk_activations()) {
        if (auto d = act.difficulty()) {
            if (!best || *d > *best) best = d;
        }
    }
    return best;
}

bool Path::within_ms_limit(double limit_ms) const {
    for (const Activation& act : walk_activations())
        if (!act.within_ms_limit(limit_ms)) return false;
    return true;
}

bool Path::is_difficult() const {
    const std::optional<double> d = difficulty();
    return d && past_difficult_floor(*d);
}

std::optional<int64_t> sp_ready_tick(const std::vector<int64_t>& bank_ticks) {
    const size_t ready = static_cast<size_t>(kSpActivationBars);
    if (bank_ticks.size() < ready) return std::nullopt;
    return bank_ticks[ready - 1];
}

std::optional<int64_t> Activation::sp_ready_tick() const { return hydra::sp_ready_tick(bank_rise_ticks); }

std::optional<int64_t> Path::trailing_sp_ready_tick() const { return hydra::sp_ready_tick(trailing_bank_ticks); }

// ---- the SP-end history's readers -----------------------------------------
// Each one reads the history from sp_end_steps and no other field. An empty
// list (a hand-built activation) gives "unset", never a guess.

std::optional<int64_t> Activation::deact_tick() const {
    if (sp_end_steps.empty()) return std::nullopt;
    return sp_end_steps.back().end_tick;
}

std::optional<int64_t> Activation::window_end_tick() const {
    const std::optional<int64_t> d = deact_tick();
    if (d && sqout_tick && !core::after_sp_end(*sqout_tick, *d)) return sqout_tick;
    return d;
}

std::optional<double> Activation::meter_bars_at(int64_t tick, const SongTiming& timing,
                                                bool just_before) const {
    if (sp_end_steps.empty()) return std::nullopt;
    // The steps are in time order, so the one in force is the last one reached.
    size_t step = 0;
    for (size_t k = 1; k < sp_end_steps.size(); ++k) {
        const int64_t at = sp_end_steps[k].tick;
        if (just_before ? at >= tick : at > tick) break;
        step = k;
    }
    const int64_t end_tick = sp_end_steps[step].end_tick;
    // Never below empty: between an end in force and a late phrase's chord
    // past it, the tick is past that end.
    const double measures = timing.measures_at_tick_f(static_cast<double>(end_tick)) -
                            timing.measures_at_tick_f(static_cast<double>(tick));
    return std::max(0.0, measures / static_cast<double>(kMeasuresPerSpBar));
}

namespace {

// Which note did the SP cap last pin, at or before step `last`? The tick of
// the latest Clamped step up to there, else unset. clamp_tick (the whole
// history) and end_anchor_tick (up to one step) both ask it.
std::optional<int64_t> last_clamp_tick(const std::vector<SpEndStep>& steps, size_t last) {
    for (size_t s = std::min(last + 1, steps.size()); s-- > 0;)
        if (steps[s].is_clamp()) return steps[s].tick;
    return std::nullopt;
}

}  // namespace

std::optional<int64_t> Activation::clamp_tick() const {
    if (sp_end_steps.empty()) return std::nullopt;
    return last_clamp_tick(sp_end_steps, sp_end_steps.size() - 1);
}

std::vector<int64_t> Activation::collected_phrase_ticks() const {
    std::vector<int64_t> out;
    for (size_t k = 1; k < sp_end_steps.size(); ++k) out.push_back(sp_end_steps[k].tick);
    return out;
}

std::optional<int64_t> Activation::nominal_end() const {
    if (sp_end_steps.empty()) return std::nullopt;
    return sp_end_steps.front().end_tick;
}

std::optional<size_t> Activation::squeeze_end_step(size_t squeeze_index) const {
    if (squeeze_index >= sqinouts.size() || sp_end_steps.empty()) return std::nullopt;
    if (sqinouts[squeeze_index].kind == SqueezeKind::SqOut) return sp_end_steps.size() - 1;
    // The k-th SqIn squeeze is the k-th SqIn step (nth_sqin_step). Its end
    // was measured from the step before it.
    const size_t k = sqin_rank(sqinouts.begin(), sqinouts.begin() + squeeze_index, is_sqin_squeeze);
    const auto step = nth_sqin_step(sp_end_steps.begin() + 1, sp_end_steps.end(), k);
    if (step == sp_end_steps.end()) return std::nullopt;
    return static_cast<size_t>(step - sp_end_steps.begin()) - 1;
}

std::optional<int64_t> Activation::squeeze_end_tick(size_t squeeze_index) const {
    const std::optional<size_t> s = squeeze_end_step(squeeze_index);
    if (!s) return std::nullopt;
    return sp_end_steps[*s].end_tick;
}

// D1: an end is measured from the note whose timing moves it, the latest
// clamp at or before the step that set it, else the activation.
int64_t Activation::end_anchor_tick(size_t step_index) const {
    return last_clamp_tick(sp_end_steps, step_index).value_or(timecode.ticks());
}

// The note whose timing moves the final SP end D: the latest Clamped step,
// else the activation (D1). Unset when the history is empty (a hand-built
// activation).
std::optional<int64_t> Activation::deact_anchor_tick() const {
    if (sp_end_steps.empty()) return std::nullopt;
    return end_anchor_tick(sp_end_steps.size() - 1);
}

// The note whose timing moves the SP end squeeze k was measured from.
// Unset together with squeeze_end_tick(k).
std::optional<int64_t> Activation::squeeze_anchor_tick(size_t squeeze_index) const {
    const std::optional<size_t> s = squeeze_end_step(squeeze_index);
    if (!s) return std::nullopt;
    return end_anchor_tick(*s);
}

std::optional<int64_t> Activation::squeeze_chord_tick(size_t squeeze_index) const {
    if (squeeze_index >= sqinouts.size()) return std::nullopt;
    if (sqinouts[squeeze_index].kind == SqueezeKind::SqOut) return sqout_tick;
    // squeeze_end_step is the step before the one the SqIn set.
    const std::optional<size_t> s = squeeze_end_step(squeeze_index);
    if (!s || *s + 1 >= sp_end_steps.size()) return std::nullopt;
    return sp_end_steps[*s + 1].tick;
}

// The engine stamps the squeezed-out chord's tick at copy-out (since path
// format 4, ADR 0014). A record without it is Stale and is never guessed at.
bool Activation::is_sqout_backend(const BackendSqueeze& bsq) const {
    return core::sqout_position(bsq.timecode.ticks(), sqout_tick) == core::SqOutPosition::Exact;
}

const BackendSqueeze* Activation::sqout_row() const {
    if (!sqout_tick) return nullptr;
    for (const BackendSqueeze& b : backends)
        if (is_sqout_backend(b)) return &b;
    return nullptr;
}

void Activation::set_sqout(int64_t tick) {
    // Rows past the squeezed-out chord are hit after SP ended: drop them.
    backends.erase(std::remove_if(backends.begin(), backends.end(),
                                  [tick](const BackendSqueeze& b) {
                                      return core::sqout_position(b.timecode.ticks(), tick) ==
                                             core::SqOutPosition::After;
                                  }),
                   backends.end());
    sqout_tick = tick;
    const BackendSqueeze* row = sqout_row();
    // No row on the tick, or a row with no offset (BackendSqueeze::offset
    // throws): undo the stamp and fail loudly.
    try {
        if (!row)
            throw std::logic_error("set_sqout: no backend row on tick " + std::to_string(tick));
        sqinouts.push_back(SPSqueeze{SqueezeKind::SqOut, row->offset()});
    } catch (const std::logic_error&) {
        sqout_tick.reset();
        throw;
    }
}

std::vector<BackendSqueeze> Activation::display_backends() const {
    // Nothing past a squeezed-out note can be a backend: the sqout note is hit
    // after SP has ended, and every later note is hit after that one. The
    // engine's copy-out already drops those rows; this keeps the display
    // honest for any list that still holds one. core::sqout_position says
    // which rows are past it.
    std::vector<BackendSqueeze> out;
    for (const BackendSqueeze& bsq : backends) {
        if (core::sqout_position(bsq.timecode.ticks(), sqout_tick) == core::SqOutPosition::After)
            continue;
        if (within_squeeze_window(bsq.offset()) || is_sqout_backend(bsq))
            out.push_back(bsq);
    }
    return out;
}

bool Path::is_allzero() const {
    const ActivationWalk acts = walk_activations();
    if (acts.empty()) return false;
    for (const Activation& act : acts)
        if (!allzero_activation(act.chord.game_rules(), act.e_offset, act.skips(), act.e_window_ms))
            return false;
    return true;
}

int64_t Path::chart_base_score() const {
    return base_score_total(notes_points, score_ghosts, score_accents) + base_unpaid;
}

int64_t average_multiplier_score(const Path& path, const GameRules& game) {
    return game.average_multiplier_counts_solo ? path.totalscore() : score_without_solo(path);
}

double Path::avg_mult(const GameRules& game) const {
    const int64_t multscore = average_multiplier_score(*this, game);
    int64_t basescore = chart_base_score();
    if (basescore == 0) return 0.0;
    return static_cast<double>(multscore) / static_cast<double>(basescore);
}

// ---- HydraRecord ---------------------------------------------------------

// Depth-first walk over a root list and its nested variants, each path
// before its variants. Shared by all_paths() and all_allzero_paths()
// so both traversals stay identical.
std::vector<const Path*> flatten_paths(const std::vector<Path>& roots) {
    std::vector<const Path*> out;
    std::vector<const Path*> queue(roots.size());
    for (size_t i = 0; i < roots.size(); ++i) queue[i] = &roots[i];

    while (!queue.empty()) {
        const Path* p = queue.front();
        queue.erase(queue.begin());
        std::vector<const Path*> variants(p->variants.size());
        for (size_t i = 0; i < p->variants.size(); ++i) variants[i] = &p->variants[i];
        queue.insert(queue.begin(), variants.begin(), variants.end());
        out.push_back(p);
    }
    return out;
}

std::vector<const Path*> HydraRecord::all_paths() const {
    return flatten_paths(paths);
}

std::vector<const Path*> HydraRecord::all_allzero_paths() const {
    return flatten_paths(allzero_paths);
}

std::optional<int64_t> HydraRecord::optimal_score() const {
    if (paths.empty()) return std::nullopt;
    return best_path().totalscore();
}

bool HydraRecord::is_optimal(const Path& path) const {
    const std::optional<int64_t> optimal = optimal_score();
    return optimal && path.totalscore() == *optimal;
}

// ---- helpers ------------------------------------------------------------

std::string group_thousands(int64_t n) {
    bool neg = n < 0;
    // Build the magnitude without overflowing on INT64_MIN.
    uint64_t v = neg ? (~static_cast<uint64_t>(n) + 1ULL)
                     : static_cast<uint64_t>(n);
    std::string digits = std::to_string(v);

    std::string out;
    int cnt = 0;
    for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
        out.push_back(digits[static_cast<size_t>(i)]);
        if (++cnt % 3 == 0 && i != 0) out.push_back(',');
    }
    std::reverse(out.begin(), out.end());
    if (neg) out = "-" + out;
    return out;
}

std::string counted(int64_t n, const std::string& one, const std::string& many) {
    return group_thousands(n) + " " + (n == 1 ? one : many);
}

const char* has_have(int64_t n) {
    return n == 1 ? "has" : "have";
}

const char* is_are(int64_t n) {
    return n == 1 ? "is" : "are";
}

std::string format_ms(double ms) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.1f ms", ms);
    return buf;
}

std::string format_ms_whole(double ms) {
    return std::to_string(std::lround(ms)) + " ms";
}

}  // namespace hydra
