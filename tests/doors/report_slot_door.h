// The tests' way into ReportSlot (ui/app_state.h): when the batch behind the
// last library change finished, read straight from the slot. ReportSlot
// names this struct as its friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_REPORT_SLOT_DOOR_H
#define HYDRA_TESTS_DOORS_REPORT_SLOT_DOOR_H

#include <chrono>
#include <optional>

#include "ui/app_state.h"

namespace hydra::ui {

struct ReportSlotTestDoor {
    template <class Result>
    static const std::optional<std::chrono::system_clock::time_point>& batch_finished(
        const ReportSlot<Result>& slot) {
        return slot.batch_finished;
    }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_REPORT_SLOT_DOOR_H
