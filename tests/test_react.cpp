// test_react.cpp — proves the React target emits valid, deterministic JSX.

#include <valoric/targets/react.hpp>

#include <cassert>
#include <iostream>
#include <string>

using namespace valoric;
using namespace valoric::targets;

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

// A demo app whose ChildEntry.kind pointers reference the returned storage.
struct DemoDoc {
    std::vector<NodeKind> storage;
    App app;
};

static DemoDoc build_demo_doc() {
    DemoDoc d;
    d.storage.reserve(4);
    auto alloc = [&](NodeKind k) -> NodeKind* {
        d.storage.push_back(std::move(k));
        return &d.storage.back();
    };

    d.app.version = 0;
    d.app.cells.push_back({CellId{"counter"}, Ty(Ty::TInt{}), Val(Val::VInt{0}), std::nullopt});
    d.app.cells.push_back({CellId{"name"}, Ty(Ty::TStr{}), Val(Val::VStr{"world"}), std::nullopt});

    ChildEntry text_child;
    text_child.id = NodeId{"t1"};
    text_child.pos = "0";
    text_child.kind = alloc(NodeKind(NodeKind::NText{"Hello"}));
    text_child.role = Role::RBody;

    ChildEntry button_child;
    button_child.id = NodeId{"b1"};
    button_child.pos = "1";
    button_child.kind = alloc(NodeKind(NodeKind::NButton{"Increment", ActionData(ActionData::AIncr{CellId{"counter"}})}));
    button_child.role = Role::RBody;

    ChildEntry input_child;
    input_child.id = NodeId{"i1"};
    input_child.pos = "2";
    input_child.kind = alloc(NodeKind(NodeKind::NInput{CellId{"name"}, "Your name"}));
    input_child.role = Role::RBody;

    std::vector<ChildEntry> children;
    children.push_back(text_child);
    children.push_back(button_child);
    children.push_back(input_child);

    d.app.root.id = NodeId{"root"};
    d.app.root.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, children});
    d.app.root.role = Role::RBody;
    return d;
}

void emits_valid_jsx_component() {
    DemoDoc d = build_demo_doc();
    ReactTarget target;
    emit_app(target, d.app);
    std::string jsx = target.str();

    // Component shell.
    CHECK(jsx.find("import { useState } from 'react';") != std::string::npos);
    CHECK(jsx.find("export function App()") != std::string::npos);
    CHECK(jsx.find("return") != std::string::npos);

    // useState hooks for each cell.
    CHECK(jsx.find("const [counter, setCounter] = useState(0);") != std::string::npos);
    CHECK(jsx.find("const [name, setName] = useState(\"world\");") != std::string::npos);

    // JSX elements (not HTML).
    CHECK(jsx.find("<div") != std::string::npos);
    CHECK(jsx.find("</div>") != std::string::npos);
    CHECK(jsx.find("<span") != std::string::npos);
    CHECK(jsx.find("<button") != std::string::npos);
    CHECK(jsx.find("<input") != std::string::npos);

    // className, not class.
    CHECK(jsx.find("className=") != std::string::npos);
    CHECK(jsx.find(" class=") == std::string::npos);

    // Inline-style object, not a CSS string.
    CHECK(jsx.find("style={{") != std::string::npos);

    // Content present.
    CHECK(jsx.find("Hello") != std::string::npos);
    CHECK(jsx.find("Increment") != std::string::npos);

    // No HTML-specific runtime leakage.
    CHECK(jsx.find("valoric_incr") == std::string::npos);
    CHECK(jsx.find("<!DOCTYPE") == std::string::npos);
}

void handles_actions() {
    DemoDoc d = build_demo_doc();
    ReactTarget target;
    emit_app(target, d.app);
    std::string jsx = target.str();

    // AIncr -> setCounter(counter+1)
    CHECK(jsx.find("setCounter(counter+1)") != std::string::npos);
    CHECK(jsx.find("+1") != std::string::npos);

    // Action is bound via an arrow function onClick handler.
    CHECK(jsx.find("onClick={() => setCounter(counter+1)}") != std::string::npos);
}

void handles_set_and_toggle_actions() {
    DemoDoc d;
    d.storage.reserve(4);
    auto alloc = [&](NodeKind k) -> NodeKind* {
        d.storage.push_back(std::move(k));
        return &d.storage.back();
    };

    d.app.version = 0;
    d.app.cells.push_back({CellId{"flag"}, Ty(Ty::TBool{}), Val(Val::VBool{false}), std::nullopt});
    d.app.cells.push_back({CellId{"greeting"}, Ty(Ty::TStr{}), Val(Val::VStr{"hi"}), std::nullopt});

    ChildEntry toggle_child;
    toggle_child.id = NodeId{"tg1"};
    toggle_child.pos = "0";
    toggle_child.kind = alloc(NodeKind(NodeKind::NButton{"Toggle", ActionData(ActionData::AToggle{Path{CellId{"flag"}, {}}})}));
    toggle_child.role = Role::RBody;

    ChildEntry set_child;
    set_child.id = NodeId{"st1"};
    set_child.pos = "1";
    set_child.kind = alloc(NodeKind(NodeKind::NButton{"Set", ActionData(ActionData::ASet{CellId{"greeting"}, Val(Val::VStr{"hello"})})}));
    set_child.role = Role::RBody;

    std::vector<ChildEntry> children;
    children.push_back(toggle_child);
    children.push_back(set_child);

    d.app.root.id = NodeId{"root"};
    d.app.root.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, children});
    d.app.root.role = Role::RBody;

    ReactTarget target;
    emit_app(target, d.app);
    std::string jsx = target.str();

    // AToggle -> setFlag(!flag)
    CHECK(jsx.find("setFlag(!flag)") != std::string::npos);
    // ASet -> setGreeting(...) style with a string literal.
    CHECK(jsx.find("setGreeting(\"hello\")") != std::string::npos);
}

void escapes_jsx_entities() {
    DemoDoc d;
    d.storage.reserve(2);
    auto alloc = [&](NodeKind k) -> NodeKind* {
        d.storage.push_back(std::move(k));
        return &d.storage.back();
    };
    d.app.version = 0;

    ChildEntry child;
    child.id = NodeId{"c"};
    child.pos = "0";
    // Curly braces must NOT pass through as raw JSX expression delimiters.
    child.kind = alloc(NodeKind(NodeKind::NText{"{count} items & <b>bold</b>"}));
    child.role = Role::RNone;

    std::vector<ChildEntry> children;
    children.push_back(child);
    d.app.root.id = NodeId{"root"};
    d.app.root.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, children});

    ReactTarget target;
    emit_app(target, d.app);
    std::string jsx = target.str();

    // Raw angle brackets and bare braces must be gone.
    CHECK(jsx.find("<b>") == std::string::npos);
    CHECK(jsx.find("{count}") == std::string::npos);

    // Their escaped forms must be present.
    CHECK(jsx.find("&#123;count&#125;") != std::string::npos);
    CHECK(jsx.find("&lt;b&gt;") != std::string::npos);
    CHECK(jsx.find("&amp;") != std::string::npos);
}

void emits_deterministic_output() {
    DemoDoc d = build_demo_doc();
    ReactTarget t1, t2;
    emit_app(t1, d.app);
    emit_app(t2, d.app);
    CHECK(t1.str() == t2.str());
}

void input_is_controlled() {
    DemoDoc d = build_demo_doc();
    ReactTarget target;
    emit_app(target, d.app);
    std::string jsx = target.str();

    // The input binds value to its cell and wires an onChange setter.
    CHECK(jsx.find("value={name}") != std::string::npos);
    CHECK(jsx.find("onChange={(e) => setName(e.target.value)}") != std::string::npos);
}

int main() {
    emits_valid_jsx_component();
    handles_actions();
    handles_set_and_toggle_actions();
    escapes_jsx_entities();
    emits_deterministic_output();
    input_is_controlled();
    if (failures) { std::cerr << failures << " react test(s) failed\n"; return 1; }
    std::cout << "all react tests passed\n";
    return 0;
}
