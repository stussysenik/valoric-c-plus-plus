// shell.cpp — the Valoric CLI.
//
// Faithful port of the Rust kernel's CLI. Commands:
//   valoric-shell generate <prompt> [-o FILE]   prompt -> IR -> emit -> file
//   valoric-shell emit <doc.json> [-o FILE]     IR JSON -> emit -> file
//   valoric-shell inspect <prompt>              IR summary to stdout
//   valoric-shell blank [-o FILE]               blank document
//   valoric-shell diff <a.json> <b.json>        IR diff to stdout
//   valoric-shell registry                      list registered targets
//   valoric-shell demo                          kernel smoke demo
//
// The CLI wires the gen pipeline (prompt -> IR), the canonical form (IR ->
// JSON), and the emit seam (IR -> target) end-to-end.

#include <valoric/canonical.hpp>
#include <valoric/gen.hpp>
#include <valoric/ir.hpp>
#include <valoric/sect.hpp>
#include <valoric/targets/html.hpp>
#include <valoric/targets/lit.hpp>
#include <valoric/targets/next.hpp>
#include <valoric/targets/react.hpp>
#include <valoric/targets/svelte.hpp>
#include <valoric/targets/vue.hpp>

#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace valoric;

// ---------------------------------------------------------------------------
// Small CLI helpers
// ---------------------------------------------------------------------------

static std::string read_file(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "error: cannot read '" << path << "'\n"; std::exit(2); }
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void write_file(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    if (!f) { std::cerr << "error: cannot write '" << path << "'\n"; std::exit(2); }
    f << content;
}

// Write a single string, or — if the target produced a project tree — write each
// file relative to a base directory. `out` is either a file path (single target)
// or a directory (multi-file target). For multi-file targets, `out` is created
// as a directory if it doesn't exist.
static void write_output(const std::string& out, const std::string& main,
                         const std::vector<std::pair<std::string, std::string>>& extra) {
    if (extra.empty()) {
        write_file(out, main);
        return;
    }
    // Multi-file: out is the project directory.
    std::filesystem::create_directories(out);
    std::string base = out;
    if (!base.empty() && base.back() != '/') base += "/";
    write_file(base + "page.tsx", main); // fallback for the first slot if empty
    bool first = true;
    for (const auto& [rel, body] : extra) {
        std::string dir = base;
        auto pos = rel.find_last_of('/');
        if (pos != std::string::npos) {
            dir += rel.substr(0, pos);
            std::filesystem::create_directories(dir);
        }
        write_file(base + rel, body);
        if (first && main.empty()) {
            // When main is empty, the first extra file is the page; already written above.
            first = false;
        }
        first = false;
    }
}

static std::string get_flag(int argc, char** argv, const std::string& flag, const char* def = nullptr) {
    for (int i = 1; i < argc - 1; ++i) {
        if (argv[i] == flag) return argv[i + 1];
    }
    return def ? std::string(def) : std::string{};
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

static int cmd_demo() {
    CellId counter{"counter"};
    std::unordered_map<CellId, Val> cells;
    cells[counter] = Val{Val::VInt{7}};

    auto lhs = std::make_shared<Expr>(Expr::XCell{counter});
    auto rhs = std::make_shared<Expr>(Expr::XLit{Val{Val::VInt{10}}});
    Expr sum{Expr::XBin{Bin::BAdd, std::move(lhs), std::move(rhs)}};
    Val got = eval(sum, cells, {});
    std::cout << "eval (counter{7} + 10) = " << std::get<Val::VInt>(got.data).value << "\n";
    assert(got == Val{Val::VInt{17}});

    Fn upper{Fn::FUpper{}};
    auto cr = check(upper, Ty{Ty::TStr{}});
    std::cout << "check upper(str) -> " << (cr.ok ? ty_name(cr.type) : "REFUSED") << "\n";
    assert(cr.ok);

    std::cout << "kernel demo OK\n";
    return 0;
}

// Build the named target. Falls back to HTML for unknown names.
static std::unique_ptr<StringTarget> make_target(const std::string& name) {
    if (name == "react") return std::make_unique<targets::ReactTarget>();
    if (name == "vue") return std::make_unique<targets::VueTarget>();
    if (name == "svelte") return std::make_unique<targets::SvelteTarget>();
    if (name == "next") return std::make_unique<targets::NextTarget>();
    if (name == "lit") return std::make_unique<targets::LitTarget>();
    return std::make_unique<targets::HtmlTarget>();
}

static int cmd_generate(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: valoric-shell generate <prompt> [-o FILE] [--target html|react]\n"; return 1; }
    std::string prompt = argv[2];
    std::string out = get_flag(argc, argv, "-o", "");
    std::string target_name = get_flag(argc, argv, "--target", "html");

    App app = generate_from_prompt(prompt);

    auto target = make_target(target_name);
    emit_app(*target, app);
    std::string result = target->str();
    auto extra = target->files();

    if (!out.empty()) {
        write_output(out, result, extra);
        if (extra.empty()) {
            std::cout << "generated '" << prompt << "' (" << target_name << ") -> " << out << " (" << result.size() << " bytes)\n";
        } else {
            std::cout << "generated '" << prompt << "' (" << target_name << ") -> " << out << "/ (" << extra.size() << " files)\n";
        }
    } else {
        std::cout << result << "\n";
    }
    return 0;
}

static int cmd_emit(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: valoric-shell emit <doc.json> [-o FILE] [--target html|react|vue|svelte]\n"; return 1; }
    std::string path = argv[2];
    std::string out = get_flag(argc, argv, "-o", "");
    std::string target_name = get_flag(argc, argv, "--target", "html");

    App app = deserialize(read_file(path));

    auto target = make_target(target_name);
    emit_app(*target, app);
    std::string result = target->str();
    auto extra = target->files();

    if (!out.empty()) {
        write_output(out, result, extra);
        if (extra.empty()) {
            std::cout << "emitted " << path << " (" << target_name << ") -> " << out << " (" << result.size() << " bytes)\n";
        } else {
            std::cout << "emitted " << path << " (" << target_name << ") -> " << out << "/ (" << extra.size() << " files)\n";
        }
    } else {
        std::cout << result << "\n";
    }
    return 0;
}

static int cmd_validate(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: valoric-shell validate <doc.json>\n"; return 1; }
    App app = deserialize(read_file(argv[2]));
    std::string canon = canonicalize(app);
    std::cout << "valid: " << app.cells.size() << " cells, "
              << "root=" << app.root.id.value << ", "
              << canon.size() << " bytes canonical\n";
    return 0;
}

static int cmd_inspect(int argc, char** argv) {
    if (argc < 3) { std::cerr << "usage: valoric-shell inspect <prompt>\n"; return 1; }
    std::string prompt = argv[2];
    App app = generate_from_prompt(prompt);

    std::cout << "prompt:      " << prompt << "\n";
    std::cout << "version:     " << app.version << "\n";
    std::cout << "cells:       " << app.cells.size() << "\n";
    std::cout << "root id:     " << app.root.id.value << "\n";
    std::cout << "canonical:   " << canonicalize(app).size() << " bytes\n";
    return 0;
}

static int cmd_blank(int argc, char** argv) {
    std::string out = get_flag(argc, argv, "-o", "");
    App app = create_blank_doc();
    std::string json = canonicalize(app);

    if (!out.empty()) {
        write_file(out, json);
        std::cout << "blank document -> " << out << "\n";
    } else {
        std::cout << json << "\n";
    }
    return 0;
}

static int cmd_diff(int argc, char** argv) {
    if (argc < 4) { std::cerr << "usage: valoric-shell diff <a.json> <b.json>\n"; return 1; }
    App a = deserialize(read_file(argv[2]));
    App b = deserialize(read_file(argv[3]));
    std::string ca = canonicalize(a);
    std::string cb = canonicalize(b);
    std::cout << (ca == cb ? "identical\n" : "different\n");
    return 0;
}

static int cmd_registry(int argc, char** argv) {
    std::cout << "registered targets:\n";
    std::cout << "  html     HTML5 output (design-token CSS, JS runtime)\n";
    std::cout << "  react    React/JSX output (use --target react)\n";
    std::cout << "  next     Next.js App Router project (use --target next)\n";
    std::cout << "  vue      Vue 3 SFC output (use --target vue)\n";
    std::cout << "  svelte   Svelte component output (use --target svelte)\n";
    std::cout << "  lit      Lit web component (use --target lit)\n";
    std::cout << "\n";
    std::cout << "templates:\n";
    std::cout << "  counter todo form gallery dashboard\n";
    std::cout << "  landing restaurant portfolio feed menu docs\n";
    std::cout << "\n";
    std::cout << "IR algebra:\n";
    std::cout << "  " << ALL_COLOR_ROLE.size() << " color roles, "
              << ALL_TYPE_STEP.size() << " type steps, "
              << ALL_RADIUS.size() << " radii, "
              << SECT_RANK.size() << " sections\n";
    return 0;
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " <command> [args]\n"
                  << "  generate <prompt> [-o FILE] [--target html|react|vue|svelte]\n"
                  << "  emit <doc.json> [-o FILE] [--target html|react|vue|svelte]\n"
                  << "  inspect <prompt>              IR summary\n"
                  << "  blank [-o FILE]               blank document\n"
                  << "  validate <doc.json>           IR validation\n"
                  << "  diff <a.json> <b.json>        IR diff\n"
                  << "  registry                      list targets\n"
                  << "  demo                          kernel smoke demo\n";
        return 1;
    }
    std::string cmd = argv[1];
    if (cmd == "demo") return cmd_demo();
    if (cmd == "generate") return cmd_generate(argc, argv);
    if (cmd == "emit") return cmd_emit(argc, argv);
    if (cmd == "inspect") return cmd_inspect(argc, argv);
    if (cmd == "blank") return cmd_blank(argc, argv);
    if (cmd == "validate") return cmd_validate(argc, argv);
    if (cmd == "diff") return cmd_diff(argc, argv);
    if (cmd == "registry") return cmd_registry(argc, argv);
    std::cerr << "unknown command: " << cmd << "\n";
    return 1;
}
