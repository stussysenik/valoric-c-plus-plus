// ledger.hpp — the versioned, event-sourced ledger.
//
// Faithful port of valoric/kernel/ledger/Ledger.hx. A creation's history is a
// DAG of versions; each version names a content hash and carries the ops that
// transform its parent's state. fold() replays ops from genesis; state()
// resolves a named head through the DAG. Versions are content-addressed — a
// version's hash covers every version reachable from it.

#pragma once

#include "canonical.hpp"
#include "hash.hpp"
#include "ops.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace valoric {

struct Snapshot {
    int64_t rev = 0;
    Json state;
    Snapshot() = default;
    Snapshot(int64_t r, Json s) : rev(r), state(std::move(s)) {}
};

struct Version {
    std::string v;                      // content hash (the version's name)
    std::vector<std::string> parents;   // parent version hashes
    std::vector<std::string> ops;       // op hashes in this version

    Version() = default;
    Version(std::string v_, std::vector<std::string> p_, std::vector<std::string> o_)
        : v(std::move(v_)), parents(std::move(p_)), ops(std::move(o_)) {}

    Json to_json() const {
        Json::Arr pArr;
        for (const auto& p : parents) pArr.push_back(Json{p});
        Json::Arr oArr;
        for (const auto& o : ops) oArr.push_back(Json{o});
        return Json::obj({
            {"v", Json{v}},
            {"parents", Json{std::move(pArr)}},
            {"ops", Json{std::move(oArr)}},
        });
    }

    static Version from_json(const Json& j) {
        Version ver;
        if (auto* v = j.get("v")) ver.v = v->as_str();
        if (auto* pArr = j.get("parents")) {
            if (auto* arr = std::get_if<Json::Arr>(&pArr->data))
                for (const auto& p : *arr) ver.parents.push_back(p.as_str());
        }
        if (auto* oArr = j.get("ops")) {
            if (auto* arr = std::get_if<Json::Arr>(&oArr->data))
                for (const auto& o : *arr) ver.ops.push_back(o.as_str());
        }
        return ver;
    }

    std::string serialize() const { return emit(to_json()); }
};

// ---------------------------------------------------------------------------
// fold — replay ops from genesis to produce a state
// ---------------------------------------------------------------------------

inline Snapshot fold(const Json& genesis, const std::vector<Op>& ops) {
    Json state = ensure_object(deep_clone(genesis));
    for (const auto& op : ops) state = apply_op(state, op);
    return Snapshot{static_cast<int64_t>(ops.size()), std::move(state)};
}

// ---------------------------------------------------------------------------
// state — resolve a named head through the version DAG
// ---------------------------------------------------------------------------

inline Snapshot state(const Json& genesis,
                      const std::vector<Version>& versions,
                      const std::vector<Op>& allOps,
                      const std::string& head) {
    std::unordered_map<std::string, Version> vMap;
    for (const auto& v : versions) vMap[v.v] = v;

    std::unordered_map<std::string, const Op*> opMap;
    for (const auto& o : allOps) opMap[o.id] = &o;

    // Walk parents from head to genesis, collecting op ids in order.
    std::vector<std::string> chain;
    std::string current = head;
    while (!current.empty()) {
        auto it = vMap.find(current);
        if (it == vMap.end()) break;
        chain.push_back(current);
        if (it->second.parents.empty()) break;
        current = it->second.parents[0];
    }

    std::vector<Op> opsInOrder;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        auto vit = vMap.find(*it);
        if (vit == vMap.end()) continue;
        for (const auto& opId : vit->second.ops) {
            auto oit = opMap.find(opId);
            if (oit != opMap.end()) opsInOrder.push_back(*oit->second);
        }
    }

    return fold(genesis, opsInOrder);
}

// ---------------------------------------------------------------------------
// vhash — content-address a version (v field emptied)
// ---------------------------------------------------------------------------

inline std::string vhash(const Version& ver) {
    Version copy{"", ver.parents, ver.ops};
    return fnv1a_hex(emit(copy.to_json()));
}

// ---------------------------------------------------------------------------
// commit — create a new version extending the chain
// ---------------------------------------------------------------------------

struct CommitResult {
    Version version;
    std::string head;
};

inline CommitResult commit(const std::string& head, const std::vector<Op>& ops) {
    std::vector<std::string> opIds;
    for (const auto& o : ops) opIds.push_back(o.id);
    std::vector<std::string> parents;
    if (!head.empty()) parents.push_back(head);
    Version ver{"", std::move(parents), std::move(opIds)};
    ver.v = vhash(ver);
    return {ver, ver.v};
}

} // namespace valoric
