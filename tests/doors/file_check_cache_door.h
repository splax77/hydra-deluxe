// The tests' way into FileCheckCache (ui/app_state.h): the kept answer and
// the time it was taken, read or set by hand. FileCheckCache names this
// struct as its friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_FILE_CHECK_CACHE_DOOR_H
#define HYDRA_TESTS_DOORS_FILE_CHECK_CACHE_DOOR_H

#include "ui/app_state.h"

namespace hydra::ui {

struct FileCheckCacheTestDoor {
    // The kept answer, without a fresh look.
    static bool answer(const FileCheckCache& cache) { return cache.answer_; }
    static void set_answer(FileCheckCache& cache, bool answer) { cache.answer_ = answer; }
    // When the kept answer was taken; -1 when nothing is kept.
    static double checked_at(const FileCheckCache& cache) { return cache.checked_at_; }
    static void set_checked_at(FileCheckCache& cache, double at) { cache.checked_at_ = at; }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_FILE_CHECK_CACHE_DOOR_H
