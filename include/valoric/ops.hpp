// ops.hpp — operations. Events are the source of truth; an Op is a derived,
// invertible, addressable command.
//
// Faithful port of valoric/kernel/ops/Ops.hx. An Op carries forward and inverse
// patch lists (so every op is invertible — the basis of undo), a name, and a
// content hash for identity. Ops::coalesce groups consecutive events into ops.

#pragma once

#include "canonical.hpp"
#include "events.hpp"
#include "hash.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace valoric {

enum class PatchVerb { Set, Insert, Remove };

inline const char* verb_name(PatchVerb v) {
    switch (v) {
        case PatchVerb::Set: return "Set";
        case PatchVerb::Insert: return "Insert";
        case PatchVerb::Remove: return "Remove";
    }
    return "Set";
}

struct PatchItem {
    std::string path;
    PatchVerb verb;
    Json oldV;  // null = absent
    Json newV;  // null = absent
    bool operator==(const PatchItem& o) const {
        return path == o.path && verb == o.verb && oldV == o.oldV && newV == o.newV;
    }
};

struct Op {
    std::string id;     // content hash
    std::string name;   // human-readable
    std::vector<PatchItem> fwd;
    std::vector<PatchItem> inv;
    int64_t from = 0;   // first event index
    int64_t to = 0;     // last event index
    bool operator==(const Op& o) const {
        return id == o.id && name == o.name && fwd == o.fwd && inv == o.inv && from == o.from && to == o.to;
    }
};

// ---------------------------------------------------------------------------
// JSON patch navigation
// ---------------------------------------------------------------------------

// Parse a dotted path with optional array indices: "a.b[2].c" → [{a},{b,2},{c}]
struct PathSeg { std::string key; std::optional<int64_t> idx; };

inline std::vector<PathSeg> parse_path(const std::string& path) {
    std::vector<PathSeg> segs;
    size_t pos = 0;
    while (pos < path.size()) {
        size_t dot = path.find('.', pos);
        std::string part = (dot == std::string::npos) ? path.substr(pos) : path.substr(pos, dot - pos);
        pos = (dot == std::string::npos) ? path.size() : dot + 1;

        size_t lb = part.find('[');
        if (lb == std::string::npos) {
            segs.push_back({part, std::nullopt});
        } else {
            size_t rb = part.find(']', lb);
            std::string k = part.substr(0, lb);
            int64_t idx = 0;
            if (rb != std::string::npos && rb > lb + 1) {
                idx = std::stoll(part.substr(lb + 1, rb - lb - 1));
            }
            segs.push_back({k, idx});
        }
    }
    return segs;
}

inline Json ensure_object(Json v) {
    if (std::holds_alternative<Json::Null>(v.data)) return Json{Json::Obj{}};
    return v;
}

// Obj is a sorted vector<pair<string,Json>>. Linear scan for read; insert
// keeps the vector sorted so serialization is deterministic.
inline Json* obj_get(Json& obj, const std::string& key) {
    auto* o = std::get_if<Json::Obj>(&obj.data);
    if (!o) return nullptr;
    for (auto& [k, v] : *o) if (k == key) return &v;
    return nullptr;
}

inline const Json* obj_get(const Json& obj, const std::string& key) {
    auto* o = std::get_if<Json::Obj>(&obj.data);
    if (!o) return nullptr;
    for (const auto& [k, v] : *o) if (k == key) return &v;
    return nullptr;
}

inline void obj_set(Json& obj, const std::string& key, Json val) {
    auto* o = std::get_if<Json::Obj>(&obj.data);
    if (!o) return;
    for (auto& [k, v] : *o) {
        if (k == key) { v = std::move(val); return; }
    }
    o->push_back({key, std::move(val)});
    std::sort(o->begin(), o->end(),
              [](const auto& a, const auto& b){ return a.first < b.first; });
}

inline Json deep_clone(Json v) {
    return std::visit([](const auto& x) -> Json {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, Json::Arr>) {
            Json::Arr a;
            a.reserve(x.size());
            for (const auto& item : x) a.push_back(deep_clone(item));
            return Json{std::move(a)};
        } else if constexpr (std::is_same_v<T, Json::Obj>) {
            Json::Obj o;
            o.reserve(x.size());
            for (const auto& [k, val] : x) o.emplace_back(k, deep_clone(val));
            return Json{std::move(o)};
        } else {
            return Json{x}; // scalar
        }
    }, v.data);
}

inline Json* navigate(Json& root, const std::vector<PathSeg>& segs, bool create) {
    Json* cur = &root;
    for (const auto& seg : segs) {
        if (seg.idx) {
            // array index: navigate to obj, then into array at idx
            auto* node = obj_get(*cur, seg.key);
            if (!node) {
                if (!create) return nullptr;
                obj_set(*cur, seg.key, Json{Json::Arr{}});
                node = obj_get(*cur, seg.key);
            }
            if (!node) return nullptr;
            auto* arr = std::get_if<Json::Arr>(&node->data);
            if (!arr) return nullptr;
            int64_t i = *seg.idx;
            while (static_cast<int64_t>(arr->size()) <= i) arr->push_back(Json{Json::Null{}});
            if (i < 0 || i >= static_cast<int64_t>(arr->size())) return nullptr;
            cur = &(*arr)[static_cast<size_t>(i)];
        } else {
            auto* node = obj_get(*cur, seg.key);
            if (!node) {
                if (!create) return nullptr;
                obj_set(*cur, seg.key, Json{Json::Obj{}});
                node = obj_get(*cur, seg.key);
            }
            if (!node) return nullptr;
            cur = node;
        }
    }
    return cur;
}

// ---------------------------------------------------------------------------
// apply_op — apply an op's forward patches to a JSON state
// ---------------------------------------------------------------------------

inline Json apply_op(Json state, const Op& op) {
    Json s = ensure_object(deep_clone(state));
    for (const auto& patch : op.fwd) {
        switch (patch.verb) {
            case PatchVerb::Set: {
                auto segs = parse_path(patch.path);
                if (segs.empty()) break;
                Json* target = navigate(s, segs, true);
                if (target) *target = deep_clone(patch.newV);
                break;
            }
            case PatchVerb::Insert: {
                auto segs = parse_path(patch.path);
                if (segs.empty()) break;
                if (!segs.back().idx) break;
                // Navigate to parent, then insert into array at idx
                std::vector<PathSeg> parent_segs(segs.begin(), segs.end() - 1);
                Json* parent = navigate(s, parent_segs, true);
                if (!parent) break;
                const std::string& key = segs.back().key;
                Json* node = obj_get(*parent, key);
                if (!node) {
                    obj_set(*parent, key, Json{Json::Arr{}});
                    node = obj_get(*parent, key);
                }
                if (!node) break;
                auto* arr = std::get_if<Json::Arr>(&node->data);
                if (!arr) break;
                int64_t i = *segs.back().idx;
                if (i < 0) i = 0;
                if (static_cast<size_t>(i) >= arr->size()) arr->push_back(deep_clone(patch.newV));
                else arr->insert(arr->begin() + static_cast<size_t>(i), deep_clone(patch.newV));
                break;
            }
            case PatchVerb::Remove: {
                auto segs = parse_path(patch.path);
                if (segs.empty()) break;
                std::vector<PathSeg> parent_segs(segs.begin(), segs.end() - 1);
                Json* parent = navigate(s, parent_segs, false);
                if (!parent) break;
                const std::string& key = segs.back().key;
                Json* node = obj_get(*parent, key);
                if (!node) break;
                if (segs.back().idx) {
                    auto* arr = std::get_if<Json::Arr>(&node->data);
                    if (!arr) break;
                    int64_t i = *segs.back().idx;
                    if (i >= 0 && static_cast<size_t>(i) < arr->size()) arr->erase(arr->begin() + static_cast<size_t>(i));
                } else {
                    auto* obj = std::get_if<Json::Obj>(&parent->data);
                    if (obj) {
                        for (auto it = obj->begin(); it != obj->end(); ++it) {
                            if (it->first == key) { obj->erase(it); break; }
                        }
                    }
                }
                break;
            }
        }
    }
    return s;
}

// ---------------------------------------------------------------------------
// invert — swap forward and inverse patches
// ---------------------------------------------------------------------------

inline Op invert(const Op& op) {
    return Op{op.id, "undo:" + op.name, op.inv, op.fwd, op.from, op.to};
}

// ---------------------------------------------------------------------------
// op_hash — content address an op (id field emptied)
// ---------------------------------------------------------------------------

inline Json patch_array_to_json(const std::vector<PatchItem>& items) {
    Json::Arr arr;
    for (const auto& p : items) {
        arr.push_back(Json::obj({
            {"path", Json{p.path}},
            {"verb", Json{verb_name(p.verb)}},
            {"oldV", p.oldV.is_null() ? Json{Json::Null{}} : p.oldV},
            {"newV", p.newV.is_null() ? Json{Json::Null{}} : p.newV},
        }));
    }
    return Json{std::move(arr)};
}

inline std::string op_hash(const Op& op) {
    Json o = Json::obj({
        {"name", Json{op.name}},
        {"fwd", patch_array_to_json(op.fwd)},
        {"inv", patch_array_to_json(op.inv)},
        {"from", Json{op.from}},
        {"to", Json{op.to}},
        {"id", Json{""}},
    });
    return fnv1a_hex(emit(o));
}

// ---------------------------------------------------------------------------
// coalesce — group consecutive events into ops
// ---------------------------------------------------------------------------

inline Op make_op_from_group(const std::vector<Event>& group);

inline std::vector<Op> coalesce(const std::vector<Event>& events) {
    if (events.empty()) return {};
    std::vector<Op> ops;
    std::vector<Event> group;
    group.push_back(events[0]);
    Event prev = events[0];

    for (size_t i = 1; i < events.size(); ++i) {
        const Event& e = events[i];
        bool close = false;
        if (e.k == Kind::Mark) close = true;
        else if (e.w != prev.w) close = true;
        else if (e.k != prev.k) close = true;
        else if (event_path(e) != event_path(prev)) close = true;
        else if (e.t - prev.t > 12) close = true;

        if (close) {
            ops.push_back(make_op_from_group(group));
            group.clear();
        }
        group.push_back(e);
        prev = e;
    }
    if (!group.empty()) ops.push_back(make_op_from_group(group));
    return ops;
}

inline Op make_op_from_group(const std::vector<Event>& group) {
    const Event& first = group.front();
    const Event& last = group.back();
    std::string path = event_path(first);

    std::string name;
    switch (first.k) {
        case Kind::Key: name = "key:\"" + path + "\""; break;
        case Kind::Pointer: name = "pointer:\"" + path + "\""; break;
        case Kind::Struct: name = "struct:\"" + path + "\""; break;
        case Kind::Mark: name = "mark"; break;
        case Kind::Accept: name = "accept"; break;
        case Kind::Reject: name = "reject"; break;
    }

    std::vector<PatchItem> fwd;
    std::vector<PatchItem> inv;

    if ((first.k == Kind::Key || first.k == Kind::Struct) && !path.empty()) {
        auto fval = event_field(first, "f");
        auto tval = event_field(last, "t");
        if (tval) fwd.push_back({path, PatchVerb::Set, Json{Json::Null{}}, *tval});
        if (fval) inv.push_back({path, PatchVerb::Set, Json{Json::Null{}}, *fval});
    } else if (first.k == Kind::Mark) {
        fwd.push_back({"", PatchVerb::Set, Json{Json::Null{}}, Json{true}});
        inv.push_back({"", PatchVerb::Set, Json{Json::Null{}}, Json{Json::Null{}}});
    }

    Op op{"", name, std::move(fwd), std::move(inv), first.i, last.i};
    op.id = op_hash(op);
    return op;
}

} // namespace valoric
