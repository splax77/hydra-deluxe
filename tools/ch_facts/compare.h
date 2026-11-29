// Compares the facts files of two Clone Hero builds: whether the
// obfuscator's scrambled names survive from one build to the next, and which
// readable classes moved a field. Classes are matched by namespace and name,
// never by the image they came from, because builds keep the game code in
// differently named images.

#ifndef HYDRA_CH_FACTS_COMPARE_H
#define HYDRA_CH_FACTS_COMPARE_H

#include <string>
#include <vector>

#include "facts.h"

namespace ch_facts {

// The report lines for two builds, `old_classes` first. The last line is the
// names verdict.
std::vector<std::string> compare_builds(const std::vector<Class>& old_classes, const std::string& old_version,
                                        const std::vector<Class>& new_classes, const std::string& new_version);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_COMPARE_H
