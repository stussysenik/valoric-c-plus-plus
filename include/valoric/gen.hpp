// gen.hpp — the generation pipeline. Prompt → IR.
//
// Faithful port of valoric-pure-rust/src/gen.rs. Given a natural-language
// prompt, produce a typed IR document. This is the "agentic factory" entry
// point: a prompt comes in, structured IR comes out, and the emit seam turns
// it into any target format.
//
// The generator is deterministic and template-based. It classifies the prompt
// into a known shape and fills the corresponding IR template. Unknown prompts
// fall back to a blank document. No LLM, no randomness — a prompt always
// produces the same IR, which always produces the same output.
//
// Templates cover the app ladder: counter, todo, form, gallery, dashboard,
// landing (hero + features + pricing), restaurant, portfolio, feed, menu,
// docs. Richer templates use the design-token algebra and section welding.

#pragma once

#include "ir.hpp"
#include "sect.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace valoric {

enum class Prompt {
    PCounter, PTodo, PForm, PGallery, PDashboard,
    PLanding, PRestaurant, PPortfolio, PFeed, PMenu, PDocs,
    PUnknown
};

inline Prompt classify_prompt(std::string_view prompt) {
    std::string p;
    p.reserve(prompt.size());
    for (char c : prompt) p += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    // Order matters: more specific matches first.
    if (p.find("landing") != std::string::npos || p.find("hero") != std::string::npos ||
        (p.find("feature") != std::string::npos && p.find("pricing") != std::string::npos))
        return Prompt::PLanding;
    if (p.find("restaurant") != std::string::npos || p.find("food menu") != std::string::npos ||
        p.find("cafe") != std::string::npos || p.find("eatery") != std::string::npos)
        return Prompt::PRestaurant;
    if (p.find("portfolio") != std::string::npos || p.find("showcase") != std::string::npos)
        return Prompt::PPortfolio;
    if (p.find("feed") != std::string::npos || p.find("social") != std::string::npos ||
        p.find("timeline") != std::string::npos || p.find("posts") != std::string::npos)
        return Prompt::PFeed;
    if (p.find("menu") != std::string::npos || p.find("catalog") != std::string::npos ||
        p.find("product listing") != std::string::npos)
        return Prompt::PMenu;
    if (p.find("docs") != std::string::npos || p.find("documentation") != std::string::npos ||
        p.find("guide") != std::string::npos)
        return Prompt::PDocs;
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

// Like ak() but takes a vector reference directly (for multi-section builders).
inline NodeKind* ak2(std::deque<NodeKind>& pool, NodeKind k) {
    pool.push_back(std::move(k));
    return &pool.back();
}

// Helper: build a section node (stack of children) with a role and type step.
inline ChildEntry make_section(NodeId id, Role role, TypeStep step,
                               std::deque<NodeKind>& pool, std::vector<ChildEntry> kids) {
    auto kind = ak2(pool, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::GroupPad, std::move(kids)}});
    ChildEntry e{id, "", kind, Style{}, role, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    e.style.step = step;
    e.style.pad = SpaceRank::Between;
    return e;
}

// ---------------------------------------------------------------------------
// Landing page: hero + features grid + pricing table.
// ---------------------------------------------------------------------------
inline App create_landing_doc() {
    App app;
    app.version = 0;

    // --- Hero section ---
    auto hero_title = ChildEntry{NodeId{"hero_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Build something remarkable"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_title.style.step = TypeStep::Ts7;
    hero_title.style.weight = Weight::WtBold;

    auto hero_sub = ChildEntry{NodeId{"hero_sub"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"The modern platform for teams who ship fast. One tool, every surface."}}),
        Style{}, Role::RSub, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_sub.style.step = TypeStep::Ts2;
    hero_sub.style.fg = ColorRole::CrGrammar;
    hero_sub.style.measure = Measure::MeText;

    auto hero_cta = ChildEntry{NodeId{"hero_cta"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NButton{"Get started", ActionData{ActionData::AIncr{CellId{"signups"}}}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_cta.style.bg = ColorRole::CrGolem;
    hero_cta.style.fg = ColorRole::CrSurfaceDesk;
    hero_cta.style.radius = Radius::RaFull;
    hero_cta.style.pad = SpaceRank::GroupPad;

    auto hero = make_section(NodeId{"hero"}, Role::RHead, TypeStep::Ts0, app.child_kinds,
        {hero_title, hero_sub, hero_cta});
    hero.style.pad = SpaceRank::Page;
    hero.style.align = Align::AlCenter;

    // --- Features grid (3 cols) ---
    auto feat1_title = ChildEntry{NodeId{"f1_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Fast"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat1_title.style.step = TypeStep::Ts3;
    auto feat1_body = ChildEntry{NodeId{"f1_body"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Sub-second generation. Every action under 100ms."}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat1_body.style.fg = ColorRole::CrGrammar;
    auto feat1 = ChildEntry{NodeId{"feat1"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {feat1_title, feat1_body}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat1.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    feat1.style.radius = Radius::RaM;

    auto feat2_title = ChildEntry{NodeId{"f2_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Deterministic"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat2_title.style.step = TypeStep::Ts3;
    auto feat2_body = ChildEntry{NodeId{"f2_body"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Same prompt, same output. Every time, every target."}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat2_body.style.fg = ColorRole::CrGrammar;
    auto feat2 = ChildEntry{NodeId{"feat2"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {feat2_title, feat2_body}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat2.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    feat2.style.radius = Radius::RaM;

    auto feat3_title = ChildEntry{NodeId{"f3_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Multi-target"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat3_title.style.step = TypeStep::Ts3;
    auto feat3_body = ChildEntry{NodeId{"f3_body"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"HTML, React, Vue, Svelte — one IR, every platform."}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat3_body.style.fg = ColorRole::CrGrammar;
    auto feat3 = ChildEntry{NodeId{"feat3"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {feat3_title, feat3_body}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    feat3.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    feat3.style.radius = Radius::RaM;

    auto features = ChildEntry{NodeId{"features"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NGrid{Cols::C3, SpaceRank::GroupPad, {feat1, feat2, feat3}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    features.style.pad = SpaceRank::Page;

    // --- Pricing table (3 tiers) ---
    auto p1_name = ChildEntry{NodeId{"p1_name"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Starter"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p1_name.style.step = TypeStep::Ts3;
    auto p1_price = ChildEntry{NodeId{"p1_price"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"$0"}}), Style{}, Role::RVal,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p1_price.style.step = TypeStep::Ts6;
    p1_price.style.weight = Weight::WtBold;
    auto p1 = ChildEntry{NodeId{"plan1"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {p1_name, p1_price}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p1.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    p1.style.radius = Radius::RaM;

    auto p2_name = ChildEntry{NodeId{"p2_name"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Pro"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p2_name.style.step = TypeStep::Ts3;
    auto p2_price = ChildEntry{NodeId{"p2_price"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"$29"}}), Style{}, Role::RVal,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p2_price.style.step = TypeStep::Ts6;
    p2_price.style.weight = Weight::WtBold;
    auto p2 = ChildEntry{NodeId{"plan2"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {p2_name, p2_price}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p2.style.border = Border{Stroke::SkThin, ColorRole::CrGolem};
    p2.style.radius = Radius::RaM;

    auto p3_name = ChildEntry{NodeId{"p3_name"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Team"}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p3_name.style.step = TypeStep::Ts3;
    auto p3_price = ChildEntry{NodeId{"p3_price"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"$99"}}), Style{}, Role::RVal,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p3_price.style.step = TypeStep::Ts6;
    p3_price.style.weight = Weight::WtBold;
    auto p3 = ChildEntry{NodeId{"plan3"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {p3_name, p3_price}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p3.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    p3.style.radius = Radius::RaM;

    auto pricing = ChildEntry{NodeId{"pricing"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NGrid{Cols::C3, SpaceRank::GroupPad, {p1, p2, p3}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    pricing.style.pad = SpaceRank::Page;

    app.cells.push_back({CellId{"signups"}, Ty{Ty::TInt{}}, Val{Val::VInt{0}}, std::nullopt});

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Page, {hero, features, pricing}}}, Style{}, Role::RBody};
    return app;
}

// Helper: a menu item card (name, description, price).
inline ChildEntry menu_item(App& app, const std::string& name, const std::string& desc,
                             const std::string& price, const std::string& id) {
    auto n = ChildEntry{NodeId{id + "_name"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{name}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    n.style.step = TypeStep::Ts2;
    n.style.weight = Weight::WtMed;
    auto d = ChildEntry{NodeId{id + "_desc"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{desc}}), Style{}, Role::RNote,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    d.style.fg = ColorRole::CrGrammar;
    auto p = ChildEntry{NodeId{id + "_price"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{price}}), Style{}, Role::RVal,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    p.style.step = TypeStep::Ts2;
    p.style.weight = Weight::WtMed;
    auto card = ChildEntry{NodeId{id}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {n, d, p}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    card.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    card.style.radius = Radius::RaM;
    return card;
}

// ---------------------------------------------------------------------------
// Restaurant page: hero + menu grid + hours + footer.
// ---------------------------------------------------------------------------
inline App create_restaurant_doc() {
    App app;
    app.version = 0;

    auto hero_title = ChildEntry{NodeId{"hero_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Olive & Thyme"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_title.style.step = TypeStep::Ts7;
    hero_title.style.weight = Weight::WtBold;
    hero_title.style.fg = ColorRole::CrSurfaceDesk;
    auto hero_sub = ChildEntry{NodeId{"hero_sub"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Seasonal plates. Natural wine. Open since 2014."}}),
        Style{}, Role::RSub, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_sub.style.fg = ColorRole::CrSurfaceDesk;
    auto hero = make_section(NodeId{"hero"}, Role::RHead, TypeStep::Ts0, app.child_kinds, {hero_title, hero_sub});
    hero.style.bg = ColorRole::CrGolem;
    hero.style.pad = SpaceRank::Page;
    hero.style.align = Align::AlCenter;

    auto m1 = menu_item(app, "Burrata", "Heirloom tomato, basil oil", "16", "m1");
    auto m2 = menu_item(app, "Mushroom Risotto", "Porcini, parmesan, thyme", "24", "m2");
    auto m3 = menu_item(app, "Grilled Branzino", "Lemon, capers, charred broccolini", "32", "m3");
    auto m4 = menu_item(app, "Tiramisu", "Espresso, mascarpone, cocoa", "12", "m4");

    auto menu_title = ChildEntry{NodeId{"menu_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Menu"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    menu_title.style.step = TypeStep::Ts5;
    auto menu = ChildEntry{NodeId{"menu"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NGrid{Cols::C2, SpaceRank::GroupPad, {m1, m2, m3, m4}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    menu.style.pad = SpaceRank::Page;

    auto hours = make_section(NodeId{"hours"}, Role::RBody, TypeStep::Ts0, app.child_kinds, {});
    hours.style.pad = SpaceRank::Between;

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Page, {hero, menu, hours}}}, Style{}, Role::RBody};
    return app;
}

inline ChildEntry project_card(App& app, const std::string& title, const std::string& desc, const std::string& id) {
    auto t = ChildEntry{NodeId{id + "_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{title}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    t.style.step = TypeStep::Ts3;
    t.style.weight = Weight::WtMed;
    auto d = ChildEntry{NodeId{id + "_desc"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{desc}}), Style{}, Role::RNote,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    d.style.fg = ColorRole::CrGrammar;
    auto img = ChildEntry{NodeId{id + "_img"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NImg{id + ".jpg", title}}), Style{}, Role::RMedia,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    auto card = ChildEntry{NodeId{id}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {img, t, d}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    card.style.radius = Radius::RaM;
    return card;
}

// ---------------------------------------------------------------------------
// Portfolio: hero + project grid + contact.
// ---------------------------------------------------------------------------
inline App create_portfolio_doc() {
    App app;
    app.version = 0;

    auto hero_title = ChildEntry{NodeId{"hero_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Jane Designer"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_title.style.step = TypeStep::Ts7;
    hero_title.style.weight = Weight::WtBold;
    auto hero_sub = ChildEntry{NodeId{"hero_sub"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Product designer. I craft interfaces that feel inevitable."}}),
        Style{}, Role::RSub, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    hero_sub.style.step = TypeStep::Ts2;
    hero_sub.style.fg = ColorRole::CrGrammar;
    auto hero = make_section(NodeId{"hero"}, Role::RHead, TypeStep::Ts0, app.child_kinds, {hero_title, hero_sub});
    hero.style.pad = SpaceRank::Page;
    hero.style.align = Align::AlCenter;

    auto proj1 = project_card(app, "Valoric", "A generative design compiler", "proj1");
    auto proj2 = project_card(app, "Northwind", "A real-time data studio", "proj2");
    auto proj3 = project_card(app, "Loom", "A collaborative canvas", "proj3");

    auto work_title = ChildEntry{NodeId{"work_title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Selected Work"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    work_title.style.step = TypeStep::Ts5;
    auto work = ChildEntry{NodeId{"work"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NGrid{Cols::C3, SpaceRank::GroupPad, {proj1, proj2, proj3}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    work.style.pad = SpaceRank::Page;

    auto contact = make_section(NodeId{"contact"}, Role::RBody, TypeStep::Ts0, app.child_kinds, {});
    contact.style.pad = SpaceRank::Page;

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Page, {hero, work, contact}}}, Style{}, Role::RBody};
    return app;
}

inline ChildEntry feed_post(App& app, const std::string& author, const std::string& body, const std::string& id) {
    auto a = ChildEntry{NodeId{id + "_author"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{author}}), Style{}, Role::RHead,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    a.style.weight = Weight::WtMed;
    auto b = ChildEntry{NodeId{id + "_body"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{body}}), Style{}, Role::RBody,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    b.style.fg = ColorRole::CrGrammar;
    auto post = ChildEntry{NodeId{id}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {a, b}}}),
        Style{}, Role::RItem, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    post.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    post.style.radius = Radius::RaM;
    post.style.pad = SpaceRank::GroupPad;
    return post;
}

// ---------------------------------------------------------------------------
// Social feed: header + post list.
// ---------------------------------------------------------------------------
inline App create_feed_doc() {
    App app;
    app.version = 0;

    auto header = ChildEntry{NodeId{"header"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Feed"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    header.style.step = TypeStep::Ts4;
    header.style.weight = Weight::WtBold;
    header.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    header.style.pad = SpaceRank::GroupPad;

    auto p1 = feed_post(app, "alex", "Shipped the new editor today. It's fast.", "p1");
    auto p2 = feed_post(app, "sam", "The design system finally feels cohesive.", "p2");
    auto p3 = feed_post(app, "jordan", "Reduced our build time by 60%.", "p3");

    auto feed = ChildEntry{NodeId{"feed_list"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::GroupPad, {p1, p2, p3}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::GroupPad, {header, feed}}}, Style{}, Role::RBody};
    return app;
}

// ---------------------------------------------------------------------------
// Menu / catalog: header + product grid.
// ---------------------------------------------------------------------------
inline App create_menu_doc() {
    App app;
    app.version = 0;

    auto title = ChildEntry{NodeId{"title"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Catalog"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    title.style.step = TypeStep::Ts5;
    title.style.weight = Weight::WtBold;

    auto c1 = menu_item(app, "Espresso", "Single origin, bright", "4", "c1");
    auto c2 = menu_item(app, "Cappuccino", "Steamed milk, cocoa", "5", "c2");
    auto c3 = menu_item(app, "Avocado Toast", "Sourdough, chili, lime", "12", "c3");
    auto c4 = menu_item(app, "Granola Bowl", "Yogurt, honey, seasonal fruit", "9", "c4");

    auto grid = ChildEntry{NodeId{"grid"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NGrid{Cols::C2, SpaceRank::GroupPad, {c1, c2, c3, c4}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    grid.style.pad = SpaceRank::Page;

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Page, {title, grid}}}, Style{}, Role::RBody};
    return app;
}

// ---------------------------------------------------------------------------
// Docs site: nav + sidebar + article.
// ---------------------------------------------------------------------------
inline App create_docs_doc() {
    App app;
    app.version = 0;

    auto nav = ChildEntry{NodeId{"nav"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Valoric Docs"}}),
        Style{}, Role::RNav, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    nav.style.step = TypeStep::Ts3;
    nav.style.weight = Weight::WtMed;
    nav.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    nav.style.pad = SpaceRank::GroupPad;

    auto s1 = ChildEntry{NodeId{"s1"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Getting Started"}}), Style{}, Role::RItem,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    auto s2 = ChildEntry{NodeId{"s2"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"The IR"}}), Style{}, Role::RItem,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    auto s3 = ChildEntry{NodeId{"s3"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Targets"}}), Style{}, Role::RItem,
        std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    auto sidebar = ChildEntry{NodeId{"sidebar"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::Within, {s1, s2, s3}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    sidebar.style.border = Border{Stroke::SkHair, ColorRole::CrGrammar};
    sidebar.style.pad = SpaceRank::GroupPad;

    auto h1 = ChildEntry{NodeId{"h1"}, "0",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Getting Started"}}),
        Style{}, Role::RHead, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    h1.style.step = TypeStep::Ts5;
    h1.style.weight = Weight::WtBold;
    auto body = ChildEntry{NodeId{"body"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NText{"Valoric transforms intent into running applications through a typed IR. Install the CLI and generate your first document in under a minute."}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    body.style.measure = Measure::MeText;
    auto article = ChildEntry{NodeId{"article"}, "2",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::GroupPad, {h1, body}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    auto main_row = ChildEntry{NodeId{"main_row"}, "1",
        ak2(app.child_kinds, NodeKind{NodeKind::NStack{Dir::DH, SpaceRank::GroupPad, {sidebar, article}}}),
        Style{}, Role::RBody, std::nullopt, std::nullopt, std::nullopt, std::nullopt};

    app.root = Node{NodeId{"root"}, NodeKind{NodeKind::NStack{Dir::DV, SpaceRank::GroupPad, {nav, main_row}}}, Style{}, Role::RBody};
    return app;
}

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
        case Prompt::PCounter:     return create_counter_doc();
        case Prompt::PTodo:        return create_todo_doc();
        case Prompt::PForm:        return create_form_doc();
        case Prompt::PGallery:     return create_gallery_doc();
        case Prompt::PDashboard:   return create_dashboard_doc();
        case Prompt::PLanding:     return create_landing_doc();
        case Prompt::PRestaurant:  return create_restaurant_doc();
        case Prompt::PPortfolio:   return create_portfolio_doc();
        case Prompt::PFeed:        return create_feed_doc();
        case Prompt::PMenu:        return create_menu_doc();
        case Prompt::PDocs:        return create_docs_doc();
        default:                   return create_blank_doc();
    }
}

} // namespace valoric
