// gen.hpp — the generation pipeline. Prompt → IR.
//
// Faithful port of valoric-pure-rust/src/gen.rs. Given a natural-language
// prompt, produce a typed IR document. This is the "agentic factory" entry
// point: a prompt comes in, structured IR comes out, and the emit seam turns
// it into any target format.
//
// The generator is deterministic and template-based. It classifies the prompt
// into a small set of known shapes and fills the corresponding IR template.
// Unknown prompts fall back to a blank document. No LLM, no randomness — a
// prompt always produces the same IR, which always produces the same output.

#pragma once

#include "ir.hpp"

#include <string>
#include <vector>

namespace valoric {

enum class Prompt { PCounter, PTodo, PForm, PGallery, PDashboard, PUnknown };

inline Prompt classify_prompt(std::string_view prompt) {
    std::string p;
    p.reserve(prompt.size());
    for (char c : prompt) p += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (p.find("counter") != std::string::npos) return Prompt::PCounter;
    if (p.find("todo") != std::string::npos || p.find("to-do") != std::string::npos || p.find("to do") != std::string::npos) return Prompt::PTodo;
    if (p.find("form") != std::string::npos || p.find("contact") != std::string::npos || p.find("input") != std::string::npos) return Prompt::PForm;
    if (p.find("gallery") != std::string::npos || p.find("image") != std::string::npos || p.find("photo") != std::string::npos) return Prompt::PGallery;
    if (p.find("dashboard") != std::string::npos || p.find("stats") != std::string::npos || p.find("metric") != std::string::npos) return Prompt::PDashboard;
    return Prompt::PUnknown;
}

// ---------------------------------------------------------------------------
// Each template returns a complete IR document. ChildEntry.kind pointers
// reference NodeKind objects stored in app.child_kinds.
// ---------------------------------------------------------------------------

inline App create_blank_doc() {
    App app;
    app.version = 0;
    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {}}}, Style{}, Role::RBody};
    return app;
}

// Helper: store a NodeKind and return a stable pointer. The caller must
// have reserved app.child_kinds to prevent reallocation.
inline NodeKind* ak(App& app, NodeKind k) {
    app.child_kinds.push_back(std::move(k));
    return &app.child_kinds.back();
}

inline App create_counter_doc() {
    App app;
    app.version = 0;
    app.child_kinds.reserve(3);
    app.cells.push_back({CellId{"counter"}, Ty{Ty::TInt{}}, Val{Val::VInt{0}}, std::nullopt});

    ChildEntry text_child{NodeId{"display"}, "0", ak(app, NodeKind{NodeKind::NText{"0"}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    text_child.style.step = TypeStep::Ts3;

    ChildEntry incr_child{NodeId{"incr_btn"}, "1", ak(app, NodeKind{NodeKind::NButton{"+", ActionData{ActionData::AIncr{CellId{"counter"}}}}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    ChildEntry decr_child{NodeId{"decr_btn"}, "2", ak(app, NodeKind{NodeKind::NButton{"-", ActionData{ActionData::ASet{CellId{"counter"}, Val{Val::VInt{0}}}}}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {text_child, incr_child, decr_child}}}, Style{}, Role::RBody};
    return app;
}

inline App create_todo_doc() {
    App app;
    app.version = 0;
    app.child_kinds.reserve(2);
    Ty item_rec{Ty::TRec{{{"title", Ty{Ty::TStr{}}}, {"done", Ty{Ty::TBool{}}}}}};
    app.cells.push_back({CellId{"items"}, Ty{Ty::TList{std::make_shared<Ty>(item_rec)}}, Val{Val::VList{item_rec, {}}}, std::nullopt});

    ChildEntry input_child{NodeId{"new_item"}, "0", ak(app, NodeKind{NodeKind::NInput{CellId{"new_title"}, "Add an item..."}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry list_child{NodeId{"list"}, "1", ak(app, NodeKind{NodeKind::NEach{CellId{"items"}, {}}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {input_child, list_child}}}, Style{}, Role::RBody};
    return app;
}

inline App create_form_doc() {
    App app;
    app.version = 0;
    app.child_kinds.reserve(3);
    app.cells.push_back({CellId{"name"}, Ty{Ty::TStr{}}, Val{Val::VStr{""}}, std::nullopt});
    app.cells.push_back({CellId{"email"}, Ty{Ty::TStr{}}, Val{Val::VStr{""}}, std::nullopt});

    ChildEntry name_child{NodeId{"name_field"}, "0", ak(app, NodeKind{NodeKind::NInput{CellId{"name"}, "Your name"}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry email_child{NodeId{"email_field"}, "1", ak(app, NodeKind{NodeKind::NInput{CellId{"email"}, "Your email"}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry submit_child{NodeId{"submit_btn"}, "2", ak(app, NodeKind{NodeKind::NButton{"Submit", ActionData{ActionData::ASet{CellId{"name"}, Val{Val::VStr{"Sent!"}}}}}}), Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {name_child, email_child, submit_child}}}, Style{}, Role::RBody};
    return app;
}

inline App create_gallery_doc() {
    App app;
    app.version = 0;
    app.child_kinds.reserve(3);

    ChildEntry title_child{NodeId{"title"}, "0", ak(app, NodeKind{NodeKind::NText{"Gallery"}}), Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    title_child.style.step = TypeStep::Ts6;

    ChildEntry img1{NodeId{"img1"}, "1", ak(app, NodeKind{NodeKind::NImg{"photo1.jpg", "Photo 1"}}), Style{}, Role::RMedia, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    ChildEntry img2{NodeId{"img2"}, "2", ak(app, NodeKind{NodeKind::NImg{"photo2.jpg", "Photo 2"}}), Style{}, Role::RMedia, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {title_child, img1, img2}}}, Style{}, Role::RBody};
    return app;
}

inline App create_dashboard_doc() {
    App app;
    app.version = 0;
    app.child_kinds.reserve(3);
    app.cells.push_back({CellId{"visitors"}, Ty{Ty::TInt{}}, Val{Val::VInt{1284}}, std::nullopt});
    app.cells.push_back({CellId{"signups"}, Ty{Ty::TInt{}}, Val{Val::VInt{86}}, std::nullopt});

    ChildEntry title_child{NodeId{"title"}, "0", ak(app, NodeKind{NodeKind::NText{"Dashboard"}}), Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    title_child.style.step = TypeStep::Ts6;

    ChildEntry v1{NodeId{"v1"}, "1", ak(app, NodeKind{NodeKind::NText{"1284"}}), Style{}, Role::RVal, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    v1.style.step = TypeStep::Ts4;

    ChildEntry v2{NodeId{"v2"}, "2", ak(app, NodeKind{NodeKind::NText{"86"}}), Style{}, Role::RVal, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    v2.style.step = TypeStep::Ts4;

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Between, {title_child, v1, v2}}}, Style{}, Role::RBody};
    return app;
}

inline App generate_from_prompt(std::string_view prompt) {
    switch (classify_prompt(prompt)) {
        case Prompt::PCounter:   return create_counter_doc();
        case Prompt::PTodo:      return create_todo_doc();
        case Prompt::PForm:      return create_form_doc();
        case Prompt::PGallery:   return create_gallery_doc();
        case Prompt::PDashboard: return create_dashboard_doc();
        default:                 return create_blank_doc();
    }
}

} // namespace valoric
