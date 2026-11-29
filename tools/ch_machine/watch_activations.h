// The one reading of what an activation is in a Star Power watch file: which
// rows start one and which row ends it. Two tools read watch files and both
// call this: ch_host (find_activations in tools/ch_host/sp_watch.cpp) and
// hydra_replay's ch-compare commands (game_activations in
// tools/replay_ch_compare.cpp).
//
// It is header-only so both may include it without a new link: ch_host gets
// this folder through ch_machine_lib, and hydra_replay_json includes it as
// "ch_machine/watch_activations.h" through its tools folder. It holds no Hydra
// code, and no target lists it or a twin .cpp as a source, so the layering
// test (tests/test_layering.cpp) lets either include it.
//
// It also holds the watch file's column names, the one rule for whether a
// row's Star Power flag is set (sp_flag_set, which ch_host's is_active and
// hydra_replay's game_activations and game_ready_rows all call) and the one
// rule for whether the amount has reached the game's half (sp_amount_ready,
// which ch_host's game_ready and hydra_replay's game_ready_rows call). Each
// caller reads the flag's value from its
// own row type, and each numbers the runs itself: replay_ch_compare.cpp uses
// app::activation_number, which ch_host cannot reach, and sp_watch.cpp counts
// from 1.
#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace ch_machine {

// The watch file's column names. ch_host's watch writes its header from
// kWatchColumns and reads its rows back by these names; hydra_replay's
// ch-compare commands read the columns they need by the same names.
namespace watch_col {
inline constexpr const char* kWallS = "wall_s";
inline constexpr const char* kClockS = "clock_s";
inline constexpr const char* kScore = "score";
inline constexpr const char* kAmountU32 = "sp_amount_u32";
inline constexpr const char* kAmount = "sp_amount_u64";
inline constexpr const char* kMaxU32 = "sp_max_u32";
inline constexpr const char* kMax = "sp_max_u64";
inline constexpr const char* kHalf = "sp_half_u64";
inline constexpr const char* kActive = "sp_active_byte";
inline constexpr const char* kActiveU32 = "sp_active_u32";
inline constexpr const char* kMultByte = "sp_mult_byte";
inline constexpr const char* kMult = "sp_mult_u32";
inline constexpr const char* kEndS = "sp_end_s";
inline constexpr const char* kOverflow = "sp_overflow_u32";
inline constexpr const char* kRoundStartS = "round_start_s";
inline constexpr const char* kAudioS = "audio_s";
inline constexpr const char* kRawS = "raw_s";
inline constexpr const char* kCorrS = "corr_s";
}  // namespace watch_col

// Every column of a watch file, in the order the watch writes them.
inline constexpr const char* kWatchColumns[] = {
    watch_col::kWallS,     watch_col::kClockS,   watch_col::kScore,      watch_col::kAmountU32,
    watch_col::kAmount,    watch_col::kMaxU32,   watch_col::kMax,        watch_col::kHalf,
    watch_col::kActive,    watch_col::kActiveU32, watch_col::kMultByte,  watch_col::kMult,
    watch_col::kEndS,      watch_col::kOverflow, watch_col::kRoundStartS, watch_col::kAudioS,
    watch_col::kRawS,      watch_col::kCorrS};

// Whether a watch row's Star Power flag is set, given the value the watch
// wrote for it (its sp_active_byte column).
constexpr bool sp_flag_set(long long flag_value) { return flag_value != 0; }

// Whether the meter's amount has reached the game's own half of the meter
// (the amount half of the game's can-activate test, SP-16 on
// docs/clone-hero/05-star-power.md), given a row's sp_half_u64 and
// sp_amount_u64 values. The flag half of that test is sp_flag_set; each
// caller asks both.
template <class Whole>
constexpr bool sp_amount_ready(Whole half, Whole amount) {
    return half <= amount;
}

// One run of rows with the Star Power flag set.
struct ActivationRows {
    std::size_t flip_row = 0;             // the first row of the run
    std::optional<std::size_t> drop_row;  // the first row after it with the flag clear; unset if it never cleared
};

// The runs among `row_count` rows, in row order. `flag_set(i)` says whether
// row i has the flag set. A run starts at a set row whose row before is clear,
// or at the first row when that row is already set.
template <class FlagSet>
std::vector<ActivationRows> activation_rows(std::size_t row_count, FlagSet flag_set) {
    std::vector<ActivationRows> found;
    std::size_t i = 0;
    while (i < row_count) {
        if (flag_set(i) && (i == 0 || !flag_set(i - 1))) {
            ActivationRows a;
            a.flip_row = i;
            for (std::size_t k = i + 1; k < row_count; ++k) {
                if (!flag_set(k)) {
                    a.drop_row = k;
                    break;
                }
            }
            found.push_back(a);
            i = a.drop_row ? *a.drop_row : row_count;
        } else {
            ++i;
        }
    }
    return found;
}

}  // namespace ch_machine
