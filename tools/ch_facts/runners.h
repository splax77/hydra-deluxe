// The outside programs ch_facts starts: Il2CppDumper for an IL2CPP build,
// and mono_reader.ps1 (under PowerShell 7) for a Mono build. Each run has a
// time cap and says so when the cap ends it.

#ifndef HYDRA_CH_FACTS_RUNNERS_H
#define HYDRA_CH_FACTS_RUNNERS_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "text.h"

namespace ch_facts {

// Where this machine keeps Il2CppDumper; --dumper names another.
extern const char* const kDefaultDumper;

// The stages the dumper announces, each closed by its own "Done!" line.
extern const std::vector<std::string> kDumperStages;

// Every reason a dumper run does not count as good, from what it printed and
// what it left in `out_dir`; empty means good.
std::vector<std::string> judge_dump(const std::string& stdout_text, const std::string& out_dir);

// Dumps the game in `game_dir` into `out_dir`. Returns each reported file's
// size in bytes, and sets the dumper's exit code. Throws FactsError when the
// output folder is in a repo, the cap is hit, or the run is not good.
std::map<std::string, uint64_t> run_dump(const std::string& game_dir, const std::string& out_dir,
                                         const std::string& dumper, unsigned long* exit_code);

// facts.json for a Mono build: runs mono_reader.ps1 over the game
// assemblies in `game_dir` and writes the facts into `out_dir`. Returns the
// path written. `reader_script` is the mono_reader.ps1 to run.
std::string write_mono_facts(const std::string& game_dir, const std::string& version, const std::string& out_dir,
                             const std::string& reader_script, std::string* summary);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_RUNNERS_H
