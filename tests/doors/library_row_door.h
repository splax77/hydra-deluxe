// The tests' way into LibraryRow (ui/library_model.h): the stored summary a
// row holds, read straight from the row. LibraryRow names this struct as its
// friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_LIBRARY_ROW_DOOR_H
#define HYDRA_TESTS_DOORS_LIBRARY_ROW_DOOR_H

#include "ui/library_model.h"

namespace hydra::ui {

struct LibraryRowTestDoor {
    static const store::PathSummary& summary(const LibraryRow& row) { return row.summary; }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_LIBRARY_ROW_DOOR_H
