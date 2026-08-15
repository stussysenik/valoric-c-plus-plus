// geometry.hpp — the geometry kernel for the C++ port.
//
// Faithful C++20 port of the TypeScript geometry kernel (src/lib/geometry/).
// The detailness spectrum: Lerp → Bézier → NURBS.
// Same math, same tests, different language.

#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace valoric::geom {

// ---------------------------------------------------------------------------
// Vec3 — the target-agnostic 3D vector. Not Three.js-specific, not OpenGL-specific.
// The math is the math; targets read from it.
// ---------------------------------------------------------------------------

struct Vec3 {
    double x, y, z;
    bool operator==(const Vec3&) const = default;
};

inline Vec3 vec3(double x, double y, double z) { return {x, y, z}; }

inline Vec3 lerp(const Vec3& a, const Vec3& b, double t) {
    return {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)};
}

// ---------------------------------------------------------------------------
// ControlPoint — a weighted control point. The weight is what makes NURBS "rational".
// ---------------------------------------------------------------------------

struct ControlPoint {
    Vec3 position;
    double weight = 1.0;
    bool operator==(const ControlPoint&) const = default;
};

// ---------------------------------------------------------------------------
// Mesh — triangle mesh: positions + indices + normals.
// ---------------------------------------------------------------------------

struct Mesh {
    std::vector<double> positions;  // flat [x,y,z, ...]
    std::vector<std::size_t> indices;
    std::vector<double> normals;    // flat [nx,ny,nz, ...]
};

// ---------------------------------------------------------------------------
// Bézier curves via de Casteljau (recursive lerp).
// ---------------------------------------------------------------------------

inline Vec3 bezier_evaluate(const std::vector<Vec3>& points, double t) {
    if (points.empty()) return {0, 0, 0};
    if (points.size() == 1) return points[0];
    std::vector<Vec3> row = points;
    for (std::size_t level = points.size() - 1; level > 0; --level) {
        for (std::size_t i = 0; i < level; ++i) {
            row[i] = lerp(row[i], row[i + 1], t);
        }
    }
    return row[0];
}

inline std::vector<Vec3> bezier_sample(const std::vector<Vec3>& points, std::size_t segments) {
    std::vector<Vec3> result;
    result.reserve(segments + 1);
    for (std::size_t i = 0; i <= segments; ++i) {
        result.push_back(bezier_evaluate(points, static_cast<double>(i) / segments));
    }
    return result;
}

// ---------------------------------------------------------------------------
// NURBS — Cox-de Boor basis functions.
// ---------------------------------------------------------------------------

inline std::vector<double> uniform_knots(std::size_t n, std::size_t p) {
    std::vector<double> knots;
    knots.reserve(n + p + 1);
    for (std::size_t i = 0; i <= p; ++i) knots.push_back(0.0);
    std::size_t inner = (n + p + 1) - 2 * (p + 1);
    for (std::size_t i = 1; i <= inner; ++i) {
        knots.push_back(static_cast<double>(i) / (inner + 1));
    }
    for (std::size_t i = 0; i <= p; ++i) knots.push_back(1.0);
    return knots;
}

inline std::size_t find_knot_span(double u, const std::vector<double>& knots, std::size_t p) {
    std::size_t n = knots.size() - p - 1;
    if (u >= knots[n]) return n - 1;
    std::size_t low = p, high = n, mid = (low + high) / 2;
    while (u < knots[mid] || u >= knots[mid + 1]) {
        if (u < knots[mid]) high = mid;
        else low = mid;
        mid = (low + high) / 2;
    }
    return mid;
}

inline std::vector<double> basis_functions(double u, std::size_t i, std::size_t p,
                                           const std::vector<double>& knots) {
    std::vector<double> N(p + 1, 0.0), left(p + 1, 0.0), right(p + 1, 0.0);
    N[0] = 1.0;
    for (std::size_t j = 1; j <= p; ++j) {
        left[j] = u - knots[i + 1 - j];
        right[j] = knots[i + j] - u;
        double saved = 0.0;
        for (std::size_t r = 0; r < j; ++r) {
            double temp = N[r] / (right[r + 1] + left[j - r]);
            N[r] = saved + right[r + 1] * temp;
            saved = left[j - r] * temp;
        }
        N[j] = saved;
    }
    return N;
}

// NURBS curve evaluation
inline Vec3 nurbs_curve_evaluate(const std::vector<ControlPoint>& cp,
                                 const std::vector<double>& knots,
                                 std::size_t p, double u) {
    if (cp.empty()) return {0, 0, 0};
    auto span = find_knot_span(u, knots, p);
    auto N = basis_functions(u, span, p, knots);
    double x = 0, y = 0, z = 0, w = 0;
    for (std::size_t i = 0; i <= p; ++i) {
        const auto& c = cp[span - p + i];
        double basis = N[i] * c.weight;
        x += basis * c.position.x;
        y += basis * c.position.y;
        z += basis * c.position.z;
        w += basis;
    }
    if (w == 0.0) return {0, 0, 0};
    return {x / w, y / w, z / w};
}

inline std::vector<Vec3> nurbs_curve_sample(const std::vector<ControlPoint>& cp,
                                            const std::vector<double>& knots,
                                            std::size_t p, std::size_t segments) {
    std::vector<Vec3> result;
    result.reserve(segments + 1);
    for (std::size_t i = 0; i <= segments; ++i) {
        result.push_back(nurbs_curve_evaluate(cp, knots, p, static_cast<double>(i) / segments));
    }
    return result;
}

// NURBS surface evaluation
inline Vec3 nurbs_surface_evaluate(const std::vector<std::vector<ControlPoint>>& cp,
                                   const std::vector<double>& knotsU,
                                   const std::vector<double>& knotsV,
                                   std::size_t p, std::size_t q, double u, double v) {
    if (cp.empty() || cp[0].empty()) return {0, 0, 0};
    auto spanU = find_knot_span(u, knotsU, p);
    auto spanV = find_knot_span(v, knotsV, q);
    auto NU = basis_functions(u, spanU, p, knotsU);
    auto NV = basis_functions(v, spanV, q, knotsV);
    double x = 0, y = 0, z = 0, w = 0;
    for (std::size_t i = 0; i <= p; ++i) {
        for (std::size_t j = 0; j <= q; ++j) {
            const auto& c = cp[spanU - p + i][spanV - q + j];
            double basis = NU[i] * NV[j] * c.weight;
            x += basis * c.position.x;
            y += basis * c.position.y;
            z += basis * c.position.z;
            w += basis;
        }
    }
    if (w == 0.0) return {0, 0, 0};
    return {x / w, y / w, z / w};
}

// Surface normal via cross product of tangents
inline Vec3 nurbs_surface_normal(const std::vector<std::vector<ControlPoint>>& cp,
                                 const std::vector<double>& knotsU,
                                 const std::vector<double>& knotsV,
                                 std::size_t p, std::size_t q, double u, double v) {
    constexpr double eps = 0.0001;
    auto pu0 = nurbs_surface_evaluate(cp, knotsU, knotsV, p, q, std::max(0.0, u - eps), v);
    auto pu1 = nurbs_surface_evaluate(cp, knotsU, knotsV, p, q, std::min(1.0, u + eps), v);
    auto pv0 = nurbs_surface_evaluate(cp, knotsU, knotsV, p, q, u, std::max(0.0, v - eps));
    auto pv1 = nurbs_surface_evaluate(cp, knotsU, knotsV, p, q, u, std::min(1.0, v + eps));
    Vec3 tu = {pu1.x - pu0.x, pu1.y - pu0.y, pu1.z - pu0.z};
    Vec3 tv = {pv1.x - pv0.x, pv1.y - pv0.y, pv1.z - pv0.z};
    Vec3 n = {tu.y * tv.z - tu.z * tv.y, tu.z * tv.x - tu.x * tv.z, tu.x * tv.y - tu.y * tv.x};
    double len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len == 0.0) return {0, 1, 0};
    return {n.x / len, n.y / len, n.z / len};
}

// Tessellate NURBS surface → triangle mesh
inline Mesh tessellate_surface(const std::vector<std::vector<ControlPoint>>& cp,
                               const std::vector<double>& knotsU,
                               const std::vector<double>& knotsV,
                               std::size_t p, std::size_t q,
                               std::size_t segU, std::size_t segV) {
    Mesh mesh;
    for (std::size_t i = 0; i <= segU; ++i) {
        for (std::size_t j = 0; j <= segV; ++j) {
            double u = static_cast<double>(i) / segU;
            double v = static_cast<double>(j) / segV;
            auto pos = nurbs_surface_evaluate(cp, knotsU, knotsV, p, q, u, v);
            auto nrm = nurbs_surface_normal(cp, knotsU, knotsV, p, q, u, v);
            mesh.positions.push_back(pos.x);
            mesh.positions.push_back(pos.y);
            mesh.positions.push_back(pos.z);
            mesh.normals.push_back(nrm.x);
            mesh.normals.push_back(nrm.y);
            mesh.normals.push_back(nrm.z);
        }
    }
    std::size_t stride = segV + 1;
    for (std::size_t i = 0; i < segU; ++i) {
        for (std::size_t j = 0; j < segV; ++j) {
            std::size_t a = i * stride + j;
            std::size_t b = a + 1;
            std::size_t c = (i + 1) * stride + j;
            std::size_t d = c + 1;
            mesh.indices.push_back(a);
            mesh.indices.push_back(c);
            mesh.indices.push_back(b);
            mesh.indices.push_back(b);
            mesh.indices.push_back(c);
            mesh.indices.push_back(d);
        }
    }
    return mesh;
}

} // namespace valoric::geom
