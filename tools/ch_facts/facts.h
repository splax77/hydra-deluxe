// One build's classes, fields and methods, read from an Il2CppDumper dump.cs
// or from a facts.json, and facts.json written back out. tools/ch_mcp/README.md (removed; git show b205e16ed:tools/ch_mcp/README.md)
// describes the facts.json schema in plain sentences; this file keeps that
// shape and does not restate it.

#ifndef HYDRA_CH_FACTS_FACTS_H
#define HYDRA_CH_FACTS_FACTS_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "text.h"

namespace ch_facts {

struct Field {
    std::string name;
    std::string type;
    bool is_static = false;
    std::optional<int64_t> offset;  // none in a Mono build's facts.json
};

struct Method {
    std::string name;
    std::string ret;
    std::vector<std::string> params;
    bool is_static = false;
    std::optional<int64_t> rva;  // -1 for a method with no body; none in a Mono build
};

struct Class {
    std::string name;
    std::string ns;
    std::string kind;  // class, struct, interface or enum
    int64_t typedef_index = 0;
    bool readable = false;
    std::optional<std::string> base;
    std::vector<std::string> interfaces;
    std::vector<Field> fields;
    std::vector<Method> methods;
};

// A method address dump.cs prints only inside a generic method's
// GenericInstMethod block: the TypeDefIndex of the class holding the generic
// method, the instantiated class and method as the dump writes them, and the
// address. facts.json does not carry these.
struct Instance {
    int64_t typedef_index = 0;
    std::string cls;
    std::string method;
    int64_t rva = 0;
};

// Every class of a dump.cs text, in file order. With `instances`, the
// generic instantiations are collected there too.
std::vector<Class> parse_dump(std::string_view text, std::vector<Instance>* instances = nullptr);

// Drops a trailing generic argument list: `Entry<TKey, TValue>` -> `Entry`.
std::string bare_name(const std::string& type_name);

// Splits on commas outside <>, [], () and string quotes; each part stripped.
std::vector<std::string> split_top_level(std::string_view text);

// The one class with a .ctor at `rva`, or the one class named `name`;
// anything but one match throws FactsError.
const Class& find_by_ctor_rva(const std::vector<Class>& classes, int64_t rva);
const Class& find_by_name(const std::vector<Class>& classes, const std::string& name);

// The facts.json text for one build: its classes and the signatures block.
// `engine_ctor_rva` names the drum engine; a Mono build has no addresses and
// passes none, and its signatures block then holds no drum engine.
std::string facts_json(const std::vector<Class>& classes, const std::string& game_version,
                       const std::string& dump_file, std::optional<int64_t> engine_ctor_rva);

// The classes of a facts.json text and the version it describes.
std::vector<Class> classes_from_json(std::string_view text, std::string* game_version);

// The classes of a dump.cs or a facts.json (by the path's extension), the
// generic instantiations (only a dump.cs holds them) and the build's version.
// A facts.json carries its own version and refuses a different `version`; a
// dump.cs needs one given.
struct Loaded {
    std::vector<Class> classes;
    std::vector<Instance> instances;
    std::string version;
};
Loaded load_classes(const std::string& path, const std::optional<std::string>& version);

// The build number of a version string, which names its dump folder: the
// fourth dotted number. Throws FactsError when it has none.
std::string build_number(const std::string& version);

// The dump folder of the build `version` names (one folder per build number,
// under this machine's dumps root), where `ch_facts dump` writes its dump.cs
// and `ch_facts facts` its facts.json. Throws FactsError as build_number does.
std::string dump_folder(const std::string& version);

// The facts.json in a build's dump folder.
std::string facts_file(const std::string& version);

}  // namespace ch_facts

#endif  // HYDRA_CH_FACTS_FACTS_H
