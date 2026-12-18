// The tests' one way into a ParkedJobs holder (src/app/parked_jobs.h): it
// hands back the first parked job, so a test can ask that job whether it has
// finished. A test reads empty() and size() from the holder itself.

#ifndef HYDRA_TESTS_DOORS_PARKED_JOBS_DOOR_H
#define HYDRA_TESTS_DOORS_PARKED_JOBS_DOOR_H

#include "app/parked_jobs.h"

namespace hydra::ui {

struct ParkedJobsTestDoor {
    // The holder must not be empty.
    template <class Job>
    static Job& first(ParkedJobs<Job>& parked) {
        return *parked.jobs_.front();
    }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_PARKED_JOBS_DOOR_H
