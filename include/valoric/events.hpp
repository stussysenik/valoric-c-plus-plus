// events.hpp — the event log. Every change to a creation is an event.
//
// Faithful port of valoric/kernel/events/. An event records who (Human, Golem,
// or Import) did what (Key, Pointer, Struct, Mark, Accept, Reject) to which
// path, at what time, with what payload. Events are the source of truth; ops
// and the ledger are derived by folding them.

#pragma once

#include "canonical.hpp"

#include <cstdint>
#include <string>

namespace valoric {

// Who produced the event.
enum class Writer { Human, Golem, Import };

inline const char* writer_name(Writer w) {
    switch (w) {
        case Writer::Human: return "human";
        case Writer::Golem: return "golem";
        case Writer::Import: return "import";
    }
    return "human";
}

inline Writer parse_writer(const std::string& s) {
    if (s == "golem") return Writer::Golem;
    if (s == "import") return Writer::Import;
    return Writer::Human;
}

// What kind of change the event records.
enum class Kind { Key, Pointer, Struct, Mark, Accept, Reject };

inline const char* kind_name(Kind k) {
    switch (k) {
        case Kind::Key: return "key";
        case Kind::Pointer: return "pointer";
        case Kind::Struct: return "struct";
        case Kind::Mark: return "mark";
        case Kind::Accept: return "accept";
        case Kind::Reject: return "reject";
    }
    return "key";
}

inline Kind parse_kind(const std::string& s) {
    if (s == "pointer") return Kind::Pointer;
    if (s == "struct") return Kind::Struct;
    if (s == "mark") return Kind::Mark;
    if (s == "accept") return Kind::Accept;
    if (s == "reject") return Kind::Reject;
    return Kind::Key;
}

// One event in the log.
struct Event {
    int64_t i = 0;      // sequence index
    int64_t t = 0;      // clock ms
    Writer w = Writer::Human;
    Kind k = Kind::Key;
    Json p = Json{};    // payload (path + from/to for keys)

    Event() = default;
    Event(int64_t i_, int64_t t_, Writer w_, Kind k_, Json p_)
        : i(i_), t(t_), w(w_), k(k_), p(std::move(p_)) {}

    bool operator==(const Event& o) const {
        return i == o.i && t == o.t && w == o.w && k == o.k && p == o.p;
    }
    bool operator!=(const Event& o) const { return !(*this == o); }
};

// Convenience: extract the path from an event payload.
inline std::string event_path(const Event& e) {
    if (auto* obj = std::get_if<Json::Obj>(&e.p.data)) {
        for (const auto& [k, v] : *obj) {
            if (k == "p") {
                if (auto* s = std::get_if<std::string>(&v.data)) return *s;
            }
        }
    }
    return "";
}

// Convenience: extract a named field from an event payload.
inline std::optional<Json> event_field(const Event& e, const std::string& field) {
    if (auto* obj = std::get_if<Json::Obj>(&e.p.data)) {
        for (const auto& [k, v] : *obj) {
            if (k == field) return v;
        }
    }
    return std::nullopt;
}

} // namespace valoric
