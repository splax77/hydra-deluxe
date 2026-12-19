// The fill version: which Clone Hero version's rules a run follows, as one
// type everywhere (the settings, the search options, a record, the store's
// key and the engine), its one reading from and writing to 0/1 text, and its
// one reading from and writing to an on/off flag.

#ifndef HYDRA_CORE_FILL_RULE_H
#define HYDRA_CORE_FILL_RULE_H

#include <optional>
#include <string_view>

#include "core/strutil.h"  // parse_bool

namespace hydra {

// Which Clone Hero version's rules a run follows: the fill rule, and the
// mix-marker rule the chart readers in parse/ follow. search/graph.h owns what
// it means for fills (the fill deadline) and its names. It is a type of its
// own, so a true/false or a number never passes for it, nor it for them
// (tests/test_fill_version.cpp asserts both ways).
enum class FillDeadlineRule { Ch11, Ch10 };

// The fill version a settings file's 0/1 value names: "1" is Clone Hero 1.0,
// "0" is 1.1. Any other text names neither, and the caller refuses the line.
inline std::optional<FillDeadlineRule> fill_rule_from_text(std::string_view text) {
    const std::optional<bool> on = parse_bool(text);
    if (!on) return std::nullopt;
    return *on ? FillDeadlineRule::Ch10 : FillDeadlineRule::Ch11;
}

// fill_rule_from_text read backwards: the 0/1 text a settings file holds for
// `rule`.
inline const char* fill_rule_text(FillDeadlineRule rule) {
    return rule == FillDeadlineRule::Ch10 ? "1" : "0";
}

// The one reading of an on/off fill choice (the settings checkbox or a
// command-line switch): on is the Clone Hero 1.0 rule, off the normal 1.1 rule.
inline FillDeadlineRule fill_rule_for(bool legacy_fills) {
    return legacy_fills ? FillDeadlineRule::Ch10 : FillDeadlineRule::Ch11;
}

// fill_rule_for read backwards: the on/off state that names `rule`. The
// two are the only crossings between a true/false and the rule.
inline bool legacy_fills_for(FillDeadlineRule rule) {
    return fill_rule_for(true) == rule;
}

}  // namespace hydra

#endif  // HYDRA_CORE_FILL_RULE_H
