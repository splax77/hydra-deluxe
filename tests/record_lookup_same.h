// Whether two record lookups gave the same answer, shared by the store and
// library-job tests (test_store_records.cpp, test_library_jobs.cpp).

#ifndef HYDRA_TESTS_RECORD_LOOKUP_SAME_H
#define HYDRA_TESTS_RECORD_LOOKUP_SAME_H

#include "store/record_store.h"

namespace lookuptest {

// Field by field: RecordLookup has no operator==.
inline bool same_answer(const hydra::store::RecordLookup& a, const hydra::store::RecordLookup& b) {
    return a.status == b.status && a.stale_build == b.stale_build &&
           a.stale_rules == b.stale_rules && a.record == b.record &&
           a.failure_kind == b.failure_kind && a.failure_text == b.failure_text;
}

}  // namespace lookuptest

#endif  // HYDRA_TESTS_RECORD_LOOKUP_SAME_H
