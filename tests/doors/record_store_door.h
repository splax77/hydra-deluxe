// The tests' door to a record store's library rebuild, its save groups and
// its raw record count. Source and tools never define this struct, so only
// tests reach these members past their one owner each (record_store.h names
// the struct as a friend of StoreReads and RecordStore).
#ifndef HYDRA_TESTS_DOORS_RECORD_STORE_DOOR_H
#define HYDRA_TESTS_DOORS_RECORD_STORE_DOOR_H

#include <cstdint>
#include <vector>

#include "store/record_store.h"

namespace hydra::store {

struct RecordStoreTestDoor {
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
