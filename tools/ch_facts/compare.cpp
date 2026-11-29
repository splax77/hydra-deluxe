#include "compare.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <set>

namespace ch_facts {

namespace {

using Key = std::pair<std::string, std::string>;  // namespace, name

std::string display_name(const Key& k) { return k.first.empty() ? k.second : k.first + "." + k.second; }

// What a scrambled class is matched on besides its name: its field types
// (which also gives the field count) and its method count.
using Shape = std::pair<std::vector<std::string>, size_t>;
Shape shape(const Class& c) {
    std::vector<std::string> types;
    for (const Field& f : c.fields) types.push_back(f.type);
    std::sort(types.begin(), types.end());
    return {types, c.methods.size()};
}

std::map<Key, std::vector<const Class*>> index_of(const std::vector<Class>& classes) {
    std::map<Key, std::vector<const Class*>> index;
    for (const Class& c : classes) index[{c.ns, c.name}].push_back(&c);
    return index;
}

// The class's fields by name, in first-seen order. A name the class repeats
// is left out, since it cannot be paired with the other side.
std::vector<const Field*> unique_fields(const Class& c) {
    std::map<std::string, int> count;
    for (const Field& f : c.fields) ++count[f.name];
    std::vector<const Field*> out;
    std::set<std::string> seen;
    for (const Field& f : c.fields)
        if (count[f.name] == 1 && seen.insert(f.name).second) out.push_back(&f);
    return out;
}

template <class Members>
std::pair<size_t, size_t> name_counts(const Members& members) {
    size_t readable = 0;
    for (const auto& m : members)
        if (is_readable(m.name)) ++readable;
    return {members.size() - readable, readable};
}

// How the scrambled and readable name counts of one member list changed:
// "to readable", "to scrambled", "other", or "" when the counts match.
template <class Members>
std::string name_change(const Members& a, const Members& b) {
    auto [as, ar] = name_counts(a);
    auto [bs, br] = name_counts(b);
    if (as == bs && ar == br) return "";
    if (bs < as && br > ar) return "to readable";
    if (bs > as && br < ar) return "to scrambled";
    return "other";
}

}  // namespace

std::vector<std::string> compare_builds(const std::vector<Class>& old_classes, const std::string& old_version,
                                        const std::vector<Class>& new_classes, const std::string& new_version) {
    auto old_index = index_of(old_classes);
    auto new_index = index_of(new_classes);
    std::set<Key> old_readable, new_readable, old_scrambled, new_scrambled;
    for (const auto& [k, _] : old_index) (is_readable(k.second) ? old_readable : old_scrambled).insert(k);
    for (const auto& [k, _] : new_index) (is_readable(k.second) ? new_readable : new_scrambled).insert(k);

    std::vector<std::string> lines = {
        "A: " + old_version + " (" + std::to_string(old_classes.size()) + " classes)",
        "B: " + new_version + " (" + std::to_string(new_classes.size()) + " classes)",
    };
    std::vector<Key> both, only_old, only_new;
    std::set_intersection(old_readable.begin(), old_readable.end(), new_readable.begin(), new_readable.end(),
                          std::back_inserter(both));
    std::set_difference(old_readable.begin(), old_readable.end(), new_readable.begin(), new_readable.end(),
                        std::back_inserter(only_old));
    std::set_difference(new_readable.begin(), new_readable.end(), old_readable.begin(), old_readable.end(),
                        std::back_inserter(only_new));
    std::vector<Key> single;
    for (const Key& k : both)
        if (old_index[k].size() == 1 && new_index[k].size() == 1) single.push_back(k);
    lines.push_back("readable classes in both: " + std::to_string(both.size()) + " (" +
                    std::to_string(both.size() - single.size()) +
                    " appear more than once in a file, so their fields are not compared)");
    lines.push_back("readable classes only in A: " + std::to_string(only_old.size()));
    for (const Key& k : only_old) lines.push_back("  " + display_name(k));
    lines.push_back("readable classes only in B: " + std::to_string(only_new.size()));
    for (const Key& k : only_new) lines.push_back("  " + display_name(k));

    size_t compared = 0, not_comparable = 0;
    std::vector<std::string> moved;
    struct Change {
        Key key;
        std::string fields, methods;
        const Class *a, *b;
    };
    std::vector<Change> changes;
    for (const Key& key : single) {
        const Class* a = old_index[key][0];
        const Class* b = new_index[key][0];
        std::vector<const Field*> bf = unique_fields(*b);
        for (const Field* fa : unique_fields(*a)) {
            auto it = std::find_if(bf.begin(), bf.end(), [fa](const Field* f) { return f->name == fa->name; });
            if (it == bf.end()) continue;
            const Field* fb = *it;
            if (!fa->offset || !fb->offset) {
                ++not_comparable;
                continue;
            }
            ++compared;
            if (*fa->offset != *fb->offset)
                moved.push_back("  " + display_name(key) + "." + fa->name + ": " +
                                hex_upper(static_cast<uint64_t>(*fa->offset)) + " -> " +
                                hex_upper(static_cast<uint64_t>(*fb->offset)));
        }
        std::string fc = name_change(a->fields, b->fields);
        std::string mc = name_change(a->methods, b->methods);
        if (!fc.empty() || !mc.empty()) changes.push_back({key, fc, mc, a, b});
    }
    lines.push_back("field offsets: " + std::to_string(compared) + " fields compared, " + std::to_string(moved.size()) +
                    " moved, " + std::to_string(not_comparable) + " not comparable (offset null on a side)");
    lines.insert(lines.end(), moved.begin(), moved.end());

    auto tally = [&changes](bool fields, const std::string& label) {
        size_t up = 0, down = 0, other = 0;
        for (const Change& c : changes) {
            const std::string& v = fields ? c.fields : c.methods;
            if (v == "to readable") ++up;
            else if (v == "to scrambled") ++down;
            else if (v == "other") ++other;
        }
        return label + " went scrambled to readable in " + std::to_string(up) + ", readable to scrambled in " +
               std::to_string(down) + ", other count changes in " + std::to_string(other);
    };
    lines.push_back("member names in readable classes: " + std::to_string(changes.size()) + " classes changed; " +
                    tally(true, "field names") + "; " + tally(false, "method names"));
    for (const Change& c : changes) {
        auto [fas, far] = name_counts(c.a->fields);
        auto [fbs, fbr] = name_counts(c.b->fields);
        auto [mas, mar] = name_counts(c.a->methods);
        auto [mbs, mbr] = name_counts(c.b->methods);
        lines.push_back("  " + display_name(c.key) + ": fields scrambled " + std::to_string(fas) + " -> " +
                        std::to_string(fbs) + ", readable " + std::to_string(far) + " -> " + std::to_string(fbr) +
                        "; methods scrambled " + std::to_string(mas) + " -> " + std::to_string(mbs) + ", readable " +
                        std::to_string(mar) + " -> " + std::to_string(mbr));
    }

    // A scrambled name survives when it is on both sides with the same shape.
    // A name printed more than once in a file survives when every copy's shape
    // is matched on the other side.
    size_t kept = 0, common = 0;
    for (const Key& key : old_scrambled) {
        if (!new_scrambled.count(key)) continue;
        ++common;
        std::vector<Shape> sa, sb;
        for (const Class* c : old_index[key]) sa.push_back(shape(*c));
        for (const Class* c : new_index[key]) sb.push_back(shape(*c));
        std::sort(sa.begin(), sa.end());
        std::sort(sb.begin(), sb.end());
        if (sa == sb) ++kept;
    }
    size_t total = old_scrambled.size();
    size_t only_a = total - common, only_b = new_scrambled.size() - common;
    lines.push_back("scrambled classes: " + std::to_string(total) + " names in A, " +
                    std::to_string(new_scrambled.size()) + " in B; same name and shape in both: " + std::to_string(kept) +
                    "; same name, other shape: " + std::to_string(common - kept) + "; only in A: " +
                    std::to_string(only_a) + "; only in B: " + std::to_string(only_b));
    if (kept == total)
        lines.push_back("names stable: " + std::to_string(kept) + " of " + std::to_string(total) +
                        " scrambled classes keep their names");
    else
        lines.push_back("names reshuffled: only " + std::to_string(kept) + " of " + std::to_string(total) +
                        " scrambled names survive");
    return lines;
}

}  // namespace ch_facts
