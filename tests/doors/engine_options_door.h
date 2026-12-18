// The test door to a search's private options. allzero_options and
// pin_windows are their writers; a test that needs a pinned search with a hard
// Path limit, or the same search with its pins taken off, sets them here.
#ifndef HYDRA_TESTS_DOORS_ENGINE_OPTIONS_DOOR_H
#define HYDRA_TESTS_DOORS_ENGINE_OPTIONS_DOOR_H

#include "search/engine.h"

namespace hydra {

// The one friend of EngineOptions outside search/pather.cpp.
struct EngineOptionsTestDoor {
    static void set_hard_ms_filter(EngineOptions& o, bool on) { o.hard_ms_filter_ = on; }
    static void clear_target_act_ticks(EngineOptions& o) { o.target_act_ticks_.reset(); }
};

}  // namespace hydra

#endif  // HYDRA_TESTS_DOORS_ENGINE_OPTIONS_DOOR_H
