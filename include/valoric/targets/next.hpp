// targets/next.hpp — the Next.js App Router project target.
//
// Faithful port of valoric/kernel/emit/targets/Next.hx. Wraps the React target
// for every node rendering (this file renders nothing — a fix to a JSX seat
// reaches both stacks), and emits the project scaffold: a route file carrying
// the client directive, the root layout, and the manifest. The directive is
// unconditional — a client component is always correct for an interactive IR
// document.
//
// Multi-file output: files() returns the project tree. str() returns the route
// file for compatibility with single-file tooling.

#pragma once

#include "../emit.hpp"
#include "../targets/react.hpp"

#include <string>
#include <utility>
#include <vector>

namespace valoric::targets {

class NextTarget : public StringTarget {
public:
    // One React, held for the life of the target: the renderings are pure
    // functions of their arguments, so nothing accumulates in it.
    NextTarget() : react_(std::make_unique<ReactTarget>()) {}

    std::string str() const { return page_.empty() ? buffer_.str() : page_; }

    // Delegate every rendering to React, capturing the page body.
    void begin_document(const EmitContext& ctx) override {
        react_->begin_document(ctx);
    }
    void end_document() override {
        react_->end_document();
        page_ = react_->str();
    }

    void enter_stack(const EmitContext& c, const Node& n, const NodeKind::NStack& s) override { react_->enter_stack(c, n, s); }
    void leave_stack(const EmitContext& c, const Node& n, const NodeKind::NStack& s) override { react_->leave_stack(c, n, s); }
    void enter_each(const EmitContext& c, const Node& n, const NodeKind::NEach& e) override { react_->enter_each(c, n, e); }
    void leave_each(const EmitContext& c, const Node& n, const NodeKind::NEach& e) override { react_->leave_each(c, n, e); }
    void enter_grid(const EmitContext& c, const Node& n, const NodeKind::NGrid& g) override { react_->enter_grid(c, n, g); }
    void leave_grid(const EmitContext& c, const Node& n, const NodeKind::NGrid& g) override { react_->leave_grid(c, n, g); }
    void enter_screen(const EmitContext& c, const Node& n, const NodeKind::NScreen& s) override { react_->enter_screen(c, n, s); }
    void leave_screen(const EmitContext& c, const Node& n, const NodeKind::NScreen& s) override { react_->leave_screen(c, n, s); }

    void emit_text(const EmitContext& c, const Node& n, const NodeKind::NText& t) override { react_->emit_text(c, n, t); }
    void emit_button(const EmitContext& c, const Node& n, const NodeKind::NButton& b) override { react_->emit_button(c, n, b); }
    void emit_input(const EmitContext& c, const Node& n, const NodeKind::NInput& i) override { react_->emit_input(c, n, i); }
    void emit_img(const EmitContext& c, const Node& n, const NodeKind::NImg& i) override { react_->emit_img(c, n, i); }
    void emit_checkout(const EmitContext& c, const Node& n, const NodeKind::NCheckout& k) override { react_->emit_checkout(c, n, k); }

    // --- project tree --------------------------------------------------

    std::vector<std::pair<std::string, std::string>> files() const override {
        return {
            {"app/page.tsx", "\"use client\";\n\n" + page_},
            {"app/layout.tsx", LAYOUT},
            {"package.json", MANIFEST},
        };
    }

    static constexpr const char* LAYOUT =
        "export default function RootLayout({ children }) {\n"
        "  return (\n"
        "    <html lang=\"en\">\n"
        "      <body>{children}</body>\n"
        "    </html>\n"
        "  );\n"
        "}\n";

    static constexpr const char* MANIFEST =
        "{\n"
        "  \"name\": \"app\",\n"
        "  \"private\": true,\n"
        "  \"scripts\": {\n"
        "    \"dev\": \"next dev\",\n"
        "    \"build\": \"next build\",\n"
        "    \"start\": \"next start\"\n"
        "  },\n"
        "  \"dependencies\": {\n"
        "    \"next\": \"^14\",\n"
        "    \"react\": \"^18\",\n"
        "    \"react-dom\": \"^18\"\n"
        "  }\n"
        "}\n";

private:
    std::unique_ptr<ReactTarget> react_;
    std::string page_;
};

} // namespace valoric::targets
