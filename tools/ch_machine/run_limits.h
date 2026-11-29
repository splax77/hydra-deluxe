// The numbers the recorder, the quiet check and the report use, read by name
// from tools/ch_host/run_limits.json, which holds each one beside its source.
// The build copies that file beside every exe that reads it (CMakeLists.txt).

#ifndef CH_MACHINE_RUN_LIMITS_H
#define CH_MACHINE_RUN_LIMITS_H

#include <string>
#include <vector>

#include "json.hpp"

namespace ch_machine {

class RunLimits {
public:
    // Reads the file at `utf8_path`. Throws std::runtime_error naming the path
    // when it cannot be read or is not the file's shape.
    static RunLimits load(const std::string& utf8_path);

    // The file beside the running exe.
    static RunLimits beside_exe();

    // One entry's value. Each throws std::runtime_error naming the entry when
    // it is missing or is not that kind of value.
    double number(const std::string& name) const;
    std::vector<std::string> names(const std::string& name) const;
    // A number whose unit is "s", for the host's caps (tools/ch_host/waits.h).
    double seconds(const std::string& name) const;
    // A whole number, such as the game's range for a setting.
    long long whole(const std::string& name) const;

    const std::string& path() const { return path_; }

private:
    const nlohmann::json& value(const std::string& name) const;
    std::string path_;
    nlohmann::json limits_;
};

// The file's name, beside each exe.
inline constexpr const char* kRunLimitsFile = "run_limits.json";

}  // namespace ch_machine

#endif  // CH_MACHINE_RUN_LIMITS_H
