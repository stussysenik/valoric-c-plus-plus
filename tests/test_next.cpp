// test_next.cpp — proves the Next.js target emits a full project scaffold.

#include <valoric/gen.hpp>
#include <valoric/targets/next.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::targets;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

void emits_project_files() {
    App app = generate_from_prompt("counter");
    NextTarget target;
    emit_app(target, app);
    auto files = target.files();
    CHECK(files.size() == 3);

    // app/page.tsx carries the client directive + the React-rendered page.
    CHECK(files[0].first == "app/page.tsx");
    CHECK(files[0].second.find("\"use client\"") != std::string::npos);
    CHECK(files[0].second.find("useState") != std::string::npos);

    // app/layout.tsx is the root layout.
    CHECK(files[1].first == "app/layout.tsx");
    CHECK(files[1].second.find("RootLayout") != std::string::npos);
    CHECK(files[1].second.find("<html") != std::string::npos);

    // package.json names next.
    CHECK(files[2].first == "package.json");
    CHECK(files[2].second.find("\"next\"") != std::string::npos);
    CHECK(files[2].second.find("\"react\"") != std::string::npos);
}

void str_returns_page_body() {
    App app = generate_from_prompt("counter");
    NextTarget target;
    emit_app(target, app);
    std::string s = target.str();
    CHECK(!s.empty());
    CHECK(s.find("useState") != std::string::npos);
}

void emits_deterministic() {
    App app = generate_from_prompt("landing page");
    NextTarget t1, t2;
    emit_app(t1, app);
    emit_app(t2, app);
    CHECK(t1.str() == t2.str());
    auto f1 = t1.files();
    auto f2 = t2.files();
    CHECK(f1.size() == f2.size());
    for (size_t i = 0; i < f1.size(); ++i) CHECK(f1[i].second == f2[i].second);
}

int main() {
    emits_project_files();
    str_returns_page_body();
    emits_deterministic();
    if (failures) { std::cerr << failures << " next test(s) failed\n"; return 1; }
    std::cout << "all next tests passed\n";
    return 0;
}
