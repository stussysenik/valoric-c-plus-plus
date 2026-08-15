// test_geometry.cpp — C++20 tests for the geometry kernel.
// Proves the NURBS math is correct in the C++ port.

#include <valoric/geometry.hpp>

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace valoric::geom;

static int test_count = 0;
static int pass_count = 0;

#define TEST(name) \
    do { ++test_count; std::cout << "  test: " << name << "... "; } while(0)
#define PASS() \
    do { ++pass_count; std::cout << "PASS" << std::endl; } while(0)

static bool approx(double a, double b, double tol = 1e-6) {
    return std::abs(a - b) < tol;
}

static void test_lerp() {
    TEST("lerp basic");
    auto r = lerp(vec3(0, 0, 0), vec3(10, 20, 30), 0.5);
    assert(approx(r.x, 5.0));
    assert(approx(r.y, 10.0));
    assert(approx(r.z, 15.0));
    PASS();

    TEST("lerp endpoints");
    auto a = lerp(vec3(0, 0, 0), vec3(10, 20, 30), 0);
    auto b = lerp(vec3(0, 0, 0), vec3(10, 20, 30), 1);
    assert(a.x == 0 && a.y == 0 && a.z == 0);
    assert(b.x == 10 && b.y == 20 && b.z == 30);
    PASS();
}

static void test_bezier() {
    TEST("bezier endpoints");
    std::vector<Vec3> pts = {{0,0,0}, {1,2,0}, {3,2,0}, {4,0,0}};
    auto at0 = bezier_evaluate(pts, 0);
    auto at1 = bezier_evaluate(pts, 1);
    assert(approx(at0.x, 0) && approx(at0.y, 0));
    assert(approx(at1.x, 4) && approx(at1.y, 0));
    PASS();

    TEST("bezier sample count");
    auto samples = bezier_sample(pts, 10);
    assert(samples.size() == 11);
    PASS();
}

static void test_nurbs_basis() {
    TEST("basis functions sum to 1");
    std::vector<double> knots = {0, 0, 0, 0.25, 0.5, 0.75, 1, 1, 1};
    auto N = basis_functions(0.5, 4, 2, knots);
    double sum = 0;
    for (double n : N) sum += n;
    assert(approx(sum, 1.0, 1e-4));
    PASS();

    TEST("uniform knots length");
    auto uk = uniform_knots(5, 3);
    assert(uk.size() == 5 + 3 + 1);
    for (int i = 0; i <= 3; ++i) {
        assert(uk[i] == 0.0);
        assert(uk[uk.size()-1-i] == 1.0);
    }
    PASS();
}

static void test_nurbs_curve() {
    TEST("nurbs curve clamped endpoints");
    std::vector<ControlPoint> cp = {
        {{0, 0, 0}, 1}, {{1, 1, 0}, 1}, {{2, 0, 0}, 1}
    };
    std::vector<double> knots = {0, 0, 0, 1, 1, 1};
    auto start = nurbs_curve_evaluate(cp, knots, 2, 0);
    auto end = nurbs_curve_evaluate(cp, knots, 2, 1);
    assert(approx(start.x, 0) && approx(start.y, 0));
    assert(approx(end.x, 2) && approx(end.y, 0));
    PASS();

    TEST("nurbs curve reproducibility");
    auto a = nurbs_curve_evaluate(cp, knots, 2, 0.5);
    auto b = nurbs_curve_evaluate(cp, knots, 2, 0.5);
    assert(approx(a.x, b.x, 1e-10));
    assert(approx(a.y, b.y, 1e-10));
    PASS();
}

static void test_nurbs_surface() {
    TEST("nurbs surface corners");
    std::vector<std::vector<ControlPoint>> cp = {
        {{{0, 0, 0}, 1}, {{0, 0, 2}, 1}},
        {{{2, 0, 0}, 1}, {{2, 0, 2}, 1}}
    };
    std::vector<double> ku = {0, 0, 1, 1};
    std::vector<double> kv = {0, 0, 1, 1};
    auto c00 = nurbs_surface_evaluate(cp, ku, kv, 1, 1, 0, 0);
    auto c11 = nurbs_surface_evaluate(cp, ku, kv, 1, 1, 1, 1);
    assert(approx(c00.x, 0) && approx(c00.z, 0));
    assert(approx(c11.x, 2) && approx(c11.z, 2));
    PASS();

    TEST("nurbs surface normal is vertical");
    auto n = nurbs_surface_normal(cp, ku, kv, 1, 1, 0.5, 0.5);
    assert(std::abs(n.y) > 0.9);
    PASS();
}

static void test_tessellation() {
    TEST("tessellation produces correct triangle count");
    std::vector<std::vector<ControlPoint>> cp = {
        {{{0, 0, 0}, 1}, {{0, 0, 1}, 1}},
        {{{1, 0, 0}, 1}, {{1, 0, 1}, 1}}
    };
    auto mesh = tessellate_surface(cp, {0, 0, 1, 1}, {0, 0, 1, 1}, 1, 1, 2, 2);
    // 2x2 quads * 2 triangles = 8 triangles = 24 indices
    assert(mesh.indices.size() == 24);
    // 3x3 = 9 vertices = 27 positions
    assert(mesh.positions.size() == 27);
    PASS();
}

int main() {
    std::cout << "=== geometry kernel tests ===" << std::endl;
    test_lerp();
    test_bezier();
    test_nurbs_basis();
    test_nurbs_curve();
    test_nurbs_surface();
    test_tessellation();
    std::cout << "=== " << pass_count << "/" << test_count << " tests passed ===" << std::endl;
    return pass_count == test_count ? 0 : 1;
}
