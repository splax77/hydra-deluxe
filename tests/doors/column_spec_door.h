// The tests' way into ColumnSpec (ui/column_widths.h): a column's share, read
// straight from the spec, so a test can work out the split it expects from
// the same shares it gave the rule. ColumnSpec names this struct as its
// friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_COLUMN_SPEC_DOOR_H
#define HYDRA_TESTS_DOORS_COLUMN_SPEC_DOOR_H

#include "ui/column_widths.h"

namespace hydra::ui {

struct ColumnSpecTestDoor {
    static int share(const ColumnSpec& spec) { return spec.share; }
};

}  // namespace hydra::ui

#endif  // HYDRA_TESTS_DOORS_COLUMN_SPEC_DOOR_H
