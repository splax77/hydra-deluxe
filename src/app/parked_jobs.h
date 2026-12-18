// The holder for a list of parked jobs: jobs that were cancelled or replaced
// and are left to end on their own threads. Every parked list in the app is
// one of these, so a list is only ever filled, swept or emptied here.

#ifndef HYDRA_APP_PARKED_JOBS_H
#define HYDRA_APP_PARKED_JOBS_H

#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace hydra::ui {

// Job is any job with finished() and a destructor that joins its thread
// (ResultJobBase in app/job_base.h). The holder hands out no entry: callers
// park, sweep or empty it and ask how many it holds.
template <class Job>
class ParkedJobs {
public:
    // Takes a job that is no longer wanted, so it can end in the background.
    void park(std::unique_ptr<Job> job) { jobs_.push_back(std::move(job)); }

    // Lets go of the jobs whose threads have ended (finished()). The one place
    // a parked list is swept, so the UI thread never waits on a job it has
    // given up. Call it once per frame.
    void sweep() {
        jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(),
                                   [](const std::unique_ptr<Job>& j) { return j->finished(); }),
                    jobs_.end());
    }

    // Lets every job go, finished or not. Each job's destructor stops and
    // joins its thread (JobBase::shutdown), so this returns once every thread
    // has ended.
    void join_all() { jobs_.clear(); }

    bool empty() const { return jobs_.empty(); }
    std::size_t size() const { return jobs_.size(); }

    // Whether some parked job's thread is still running.
    bool any_unfinished() const {
        return std::any_of(jobs_.begin(), jobs_.end(),
                           [](const std::unique_ptr<Job>& j) { return !j->finished(); });
    }

private:
    friend struct ParkedJobsTestDoor;

    std::vector<std::unique_ptr<Job>> jobs_;
};

}  // namespace hydra::ui

#endif  // HYDRA_APP_PARKED_JOBS_H
