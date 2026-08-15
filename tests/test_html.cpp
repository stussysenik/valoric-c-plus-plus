// test_html.cpp — proves the HTML target emits valid, deterministic markup.

#include <valoric/targets/html.hpp>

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

    std::vector<ChildEntry> children;
    children.push_back(text_child);
    children.push_back(button_child);

    d.app.root.id = NodeId{"root"};
    d.app.root.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, children});
    d.app.root.role = Role::RBody;
    return d;
}

void emits_valid_html_document() {
    DemoDoc d = build_demo_doc();
    HtmlTarget target;
    emit_app(target, d.app);
    std::string html = target.str();

    // Structural checks.
    CHECK(html.find("<!DOCTYPE html>") != std::string::npos);
    CHECK(html.find("<html") != std::string::npos);
    CHECK(html.find("</html>") != std::string::npos);
    CHECK(html.find("<div id=\"app\">") != std::string::npos);
    CHECK(html.find("</div>") != std::string::npos);
    CHECK(html.find("<button") != std::string::npos);
    CHECK(html.find("Increment") != std::string::npos);
    CHECK(html.find("Hello") != std::string::npos);
    CHECK(html.find("valoric_incr") != std::string::npos);
    CHECK(html.find(":root") != std::string::npos);
    CHECK(html.find("valoric_noop") == std::string::npos); // no noop in this doc
}

void emits_deterministic_output() {
    DemoDoc d = build_demo_doc();
    HtmlTarget t1, t2;
    emit_app(t1, d.app);
    emit_app(t2, d.app);
    CHECK(t1.str() == t2.str());
}

void escapes_html_entities() {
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
    child.kind = alloc(NodeKind(NodeKind::NText{"<b>bold</b>"}));
    child.role = Role::RNone;

    std::vector<ChildEntry> children;
    children.push_back(child);
    d.app.root.id = NodeId{"root"};
    d.app.root.kind = NodeKind(NodeKind::NStack{Dir::DV, SpaceRank::Between, children});

    HtmlTarget target;
    emit_app(target, d.app);
    std::string html = target.str();
    CHECK(html.find("<b>") == std::string::npos);
    CHECK(html.find("&lt;b&gt;") != std::string::npos);
}

int main() {
    emits_valid_html_document();
    emits_deterministic_output();
    escapes_html_entities();
    if (failures) { std::cerr << failures << " html test(s) failed\n"; return 1; }
    std::cout << "all html tests passed\n";
    return 0;
}
