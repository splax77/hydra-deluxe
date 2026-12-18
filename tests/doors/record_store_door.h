// The tests' door to a record store: the open with no OldFilePolicy, the
// library rebuild, the save groups and the raw record count. Source and tools
// never define this struct, so only tests reach these members past their one
// owner each (record_store.h names the struct as a friend of StoreReads and
// RecordStore).
#ifndef HYDRA_TESTS_DOORS_RECORD_STORE_DOOR_H
#define HYDRA_TESTS_DOORS_RECORD_STORE_DOOR_H

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "store/record_store.h"

namespace hydra::store {

struct RecordStoreTestDoor {
    // The tests' open: RecordStore's constructor with no OldFilePolicy, which
    // owns what that open does. The path-only overloads leave the rules stamp
    // to that constructor's default.
    //
    // open builds the store straight into the caller's variable or member
    // (`RecordStore store = RecordStoreTestDoor::open(path);`); C++17 builds
    // a returned temporary in place, so the store is never copied or moved.
    static RecordStore open(const std::string& dbpath) { return RecordStore(dbpath); }
    static RecordStore open(const std::string& dbpath, core::RulesStamp rules_fingerprint,
                            OpenProgressFn progress = {}, StoreResults results = {}) {
        return RecordStore(dbpath, rules_fingerprint, std::move(progress), std::move(results));
    }
    // open_unique hands the store back owned by a unique_ptr, where a test
    // would write std::make_unique<RecordStore>(...). make_unique builds the
    // store from inside the standard library, which this door's friendship
    // does not reach, so the door builds it here.
    static std::unique_ptr<RecordStore> open_unique(const std::string& dbpath) {
        return std::unique_ptr<RecordStore>(new RecordStore(dbpath));
    }
    static std::unique_ptr<RecordStore> open_unique(const std::string& dbpath,
                                                    core::RulesStamp rules_fingerprint,
                                                    OpenProgressFn progress = {},
                                                    StoreResults results = {}) {
        return std::unique_ptr<RecordStore>(new RecordStore(
            dbpath, rules_fingerprint, std::move(progress), std::move(results)));
    }

    // RecordStore::rebuild_chart_library, for a test that saves a library
    // without a scan.
    static void rebuild_chart_library(RecordStore& store,
                                      const std::vector<ChartLibraryEntry>& items) {
        store.rebuild_chart_library(items);
    }
    // RecordStore::begin_save_group and commit_save_group, for a test that
    // opens a save group without a batch.
    static void begin_save_group(RecordStore& store) { store.begin_save_group(); }
    static void commit_save_group(RecordStore& store) { store.commit_save_group(); }
    // StoreReads::record_count, on the store or on any reader it hands out.
    static int64_t record_count(StoreReads& reads) { return reads.record_count(); }
};

}  // namespace hydra::store

#endif  // HYDRA_TESTS_DOORS_RECORD_STORE_DOOR_H
