#include "run_limits.h"

#include <stdexcept>

#include "core/winstr.h"

namespace ch_machine {

RunLimits RunLimits::load(const std::string& utf8_path) {
    RunLimits out;
    out.path_ = utf8_path;
    nlohmann::json file;
    try {
        file = nlohmann::json::parse(hydra::read_file_text(utf8_path));
    } catch (const std::exception& e) {
        throw std::runtime_error("could not read " + utf8_path + " (" + e.what() + ")");
    }
    if (!file.is_object() || !file.contains("limits") || !file["limits"].is_object())
        throw std::runtime_error(utf8_path + " has no \"limits\" object");
    out.limits_ = file["limits"];
    return out;
}

RunLimits RunLimits::beside_exe() {
    return load(hydra::join_folder(hydra::parent_folder(hydra::exe_path_utf8()), kRunLimitsFile));
}

const nlohmann::json& RunLimits::value(const std::string& name) const {
    const auto entry = limits_.find(name);
    if (entry == limits_.end() || !entry->is_object() || !entry->contains("value"))
        throw std::runtime_error(path_ + " has no entry \"" + name + "\" with a value");
    const auto source = entry->find("source");
    if (source == entry->end() || !source->is_string() || source->get<std::string>().empty())
        throw std::runtime_error(path_ + ": entry \"" + name + "\" names no source");
    return (*entry)["value"];
}

double RunLimits::number(const std::string& name) const {
    const nlohmann::json& v = value(name);
    if (!v.is_number()) throw std::runtime_error(path_ + ": entry \"" + name + "\" is not a number");
    return v.get<double>();
}

double RunLimits::seconds(const std::string& name) const {
    const double v = number(name);  // throws first when the entry is missing
    const nlohmann::json& entry = *limits_.find(name);
    const auto unit = entry.find("unit");
    if (unit == entry.end() || !unit->is_string() || unit->get<std::string>() != "s")
        throw std::runtime_error(path_ + ": entry \"" + name + "\" is not a number in seconds");
    return v;
}

long long RunLimits::whole(const std::string& name) const {
    const nlohmann::json& v = value(name);
    if (!v.is_number_integer())
        throw std::runtime_error(path_ + ": entry \"" + name + "\" is not a whole number");
    return v.get<long long>();
}

std::vector<std::string> RunLimits::names(const std::string& name) const {
    const nlohmann::json& v = value(name);
    std::vector<std::string> out;
    if (!v.is_array()) throw std::runtime_error(path_ + ": entry \"" + name + "\" is not a list");
    for (const auto& item : v) {
        if (!item.is_string())
            throw std::runtime_error(path_ + ": entry \"" + name + "\" holds a value that is not text");
        out.push_back(item.get<std::string>());
    }
    return out;
}

}  // namespace ch_machine
