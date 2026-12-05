// The wait for a background job's worker to finish, shared by the Preview
// load tests (test_preview_controller.cpp, test_preview_load_progress.cpp).

#ifndef HYDRA_TESTS_JOB_WAIT_H
#define HYDRA_TESTS_JOB_WAIT_H

#include "wait_util.h"

namespace testwait {

// Waits for a job's worker to finish (its finished()).
template <class Job>
void wait_finished(const Job& job) {
    wait_until([&] { return job.finished(); }, "the load job to finish");
}

}  // namespace testwait

#endif  // HYDRA_TESTS_JOB_WAIT_H
