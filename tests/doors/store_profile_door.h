// The tests' door to a store profile and its lens. A test builds a Profile
// from literal parts, or sets one lens field, through these two structs;
// source and tools never define them, so only tests reach past the read-only
// accessors (record_store.h names both as friends).
#ifndef HYDRA_TESTS_DOORS_STORE_PROFILE_DOOR_H
#define HYDRA_TESTS_DOORS_STORE_PROFILE_DOOR_H

#include <string>
#include <utility>

#include "store/record_store.h"

namespace hydra::store {

struct ProfileTestDoor {
    // A profile from its three parts, as the store files a record under it.
    static Profile make(std::string chartmode, CapQuery cap, Lens lens) {
        Profile profile;
        profile.chartmode = std::move(chartmode);
        profile.cap = cap;
        profile.lens = lens;
        return profile;
    }
    static Lens& lens(Profile& profile) { return profile.lens; }
};

struct LensTestDoor {
    // One field each, writable, for a test that needs a lens Lens::from does
    // not make.
    static int& ms_enabled(Lens& lens) { return lens.ms_enabled; }
    static int& ms_value(Lens& lens) { return lens.ms_value; }
    static int& depth_mode(Lens& lens) { return lens.depth_mode; }
    static int& depth_value(Lens& lens) { return lens.depth_value; }
    static FillDeadlineRule& fill_rule(Lens& lens) { return lens.fill_rule; }
    static int& efill_window_ms(Lens& lens) { return lens.efill_window_ms; }
    static int& speed_percent(Lens& lens) { return lens.speed_percent; }
    static int& safe_paths(Lens& lens) { return lens.safe_paths; }
};

}  // namespace hydra::store

#endif  // HYDRA_TESTS_DOORS_STORE_PROFILE_DOOR_H
