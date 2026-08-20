// test_events.cpp — event log: kinds, writers, path/field extraction.

#include <valoric/events.hpp>

#include <cassert>
#include <iostream>

using namespace valoric;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // Writer names round-trip
    CHECK(std::string(writer_name(Writer::Human)) == "human");
    CHECK(std::string(writer_name(Writer::Golem)) == "golem");
    CHECK(parse_writer("golem") == Writer::Golem);
    CHECK(parse_writer("import") == Writer::Import);
    CHECK(parse_writer("unknown") == Writer::Human);

    // Kind names round-trip
    CHECK(std::string(kind_name(Kind::Key)) == "key");
    CHECK(parse_kind("pointer") == Kind::Pointer);
    CHECK(parse_kind("mark") == Kind::Mark);

    // Event path/field extraction
    Event e{0, 0, Writer::Human, Kind::Key,
            Json::obj({{"p", Json{"count"}}, {"f", Json{0}}, {"t", Json{1}}})};
    CHECK(event_path(e) == "count");
    auto fval = event_field(e, "f");
    CHECK(fval.has_value() && fval->as_int() == 0);
    auto tval = event_field(e, "t");
    CHECK(tval.has_value() && tval->as_int() == 1);
    CHECK(event_field(e, "missing") == std::nullopt);

    // Event equality
    Event e2 = e;
    CHECK(e == e2);
    e2.t = 99;
    CHECK(e != e2);

    if (failures == 0) {
        std::cout << "test_events: ALL PASS\n";
        return 0;
    }
    std::cerr << "test_events: " << failures << " FAILURES\n";
    return 1;
}
