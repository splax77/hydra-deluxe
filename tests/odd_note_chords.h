// The one writer of the notes and chords the odd-notes tests build (a note on
// no pad, a tom and a cymbal of one colour, one pad twice; NL-95 on
// docs/clone-hero/02-note-list.md). Chord::place_shuffled_note is the one
// writer that puts them in a chord; these helpers only name the notes handed
// to it.

#ifndef HYDRA_TESTS_ODD_NOTE_CHORDS_H
#define HYDRA_TESTS_ODD_NOTE_CHORDS_H

#include <initializer_list>

#include "core/model.h"

namespace hydra::test::odd_notes {

// A tom (or the red snare, or the kick) of `colour`.
inline ChordNote pad(NoteColor colour, NoteDynamicType mark = NoteDynamicType::Normal) {
    ChordNote note{colour};
    note.dynamictype = mark;
    return note;
}

// A cymbal of `colour`.
inline ChordNote cymbal(NoteColor colour, NoteDynamicType mark = NoteDynamicType::Normal) {
    ChordNote note = pad(colour, mark);
    set_lane_flag(note);
    return note;
}

// A note on no pad.
inline ChordNote no_pad(NoteDynamicType mark = NoteDynamicType::Normal) {
    return pad(NoteColor::NoPad, mark);
}

// The chord Clone Hero 1.0's shuffle leaves when it places `notes` in turn.
inline Chord placed(std::initializer_list<ChordNote> notes) {
    Chord chord;
    for (const ChordNote& note : notes) chord.place_shuffled_note(note);
    return chord;
}

}  // namespace hydra::test::odd_notes

#endif  // HYDRA_TESTS_ODD_NOTE_CHORDS_H
