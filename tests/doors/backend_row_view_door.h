// The tests' way into BackendRowView (app/path_view.h): the four texts a
// backend row was built with, read straight from the row. BackendRowView
// names this struct as its friend; only this header defines it.
#ifndef HYDRA_TESTS_DOORS_BACKEND_ROW_VIEW_DOOR_H
#define HYDRA_TESTS_DOORS_BACKEND_ROW_VIEW_DOOR_H

#include <string>

#include "app/path_view.h"

namespace hydra::app {

struct BackendRowViewTestDoor {
    static const std::string& timing(const BackendRowView& row) { return row.timing; }
    static const std::string& chord(const BackendRowView& row) { return row.chord; }
    static const std::string& points(const BackendRowView& row) { return row.points; }
    static const std::string& rating(const BackendRowView& row) { return row.rating; }
};

}  // namespace hydra::app

#endif  // HYDRA_TESTS_DOORS_BACKEND_ROW_VIEW_DOOR_H
