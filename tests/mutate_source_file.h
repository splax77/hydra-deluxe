// One source file as the mutation tests read it from disk
// (test_mutate_find.cpp, test_mutate_rewrite.cpp).

#ifndef HYDRA_TESTS_MUTATE_SOURCE_FILE_H
#define HYDRA_TESTS_MUTATE_SOURCE_FILE_H

#include <string>

namespace mutatetest {

struct SourceFile {
    std::string rel;   // its path from the repo root, as git lists it
    std::string path;  // its full path
    std::string text;  // its text on disk
};

}  // namespace mutatetest

#endif  // HYDRA_TESTS_MUTATE_SOURCE_FILE_H
