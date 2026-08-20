// anim.hpp — the animation IR. Motion over time is data on the clock edge,
// never a property of a node.
//
// Faithful port of valoric/kernel/ir/Anim.hx. An Anim is an ordered list of
// keyframes; AnimTools::sample(anim, ms) is the single pure function that maps
// clock-ms to a property value. Sampling is a function of progress, not a
// per-frame physics step, so replay is deterministic on every target.
//
// A keyframe states its time, the value it holds, and the easing that carries
// the property from this keyframe to the next. The easing belongs to the lower
// keyframe — motion is named by where it departs from, not where it lands.

#pragma once

#include "ir.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

namespace valoric {

// The closed easing set. Every easing is a pure function of normalized
// progress p in [0,1] returning the eased progress; total over the enum and
// deterministic — no wall clock, no accumulated velocity. The spring is the
// damped-harmonic closed form sampled over progress, so it is stateless and
// replayable (it overshoots mid-flight and settles to 1.0 at p == 1.0).
struct Ease {
    struct Linear { bool operator==(const Linear&) const = default; };
    struct In { bool operator==(const In&) const = default; };
    struct Out { bool operator==(const Out&) const = default; };
    struct InOut { bool operator==(const InOut&) const = default; };
    struct Spring {
        double stiffness;
        double damping;
        bool operator==(const Spring& o) const = default;
    };
    std::variant<Linear, In, Out, InOut, Spring> data;

    Ease() : data(Linear{}) {}
    Ease(Linear) : data(Linear{}) {}
    Ease(In) : data(In{}) {}
    Ease(Out) : data(Out{}) {}
    Ease(InOut) : data(InOut{}) {}
    Ease(Spring s) : data(std::move(s)) {}

    bool operator==(const Ease& o) const { return data == o.data; }
    bool operator!=(const Ease& o) const { return data != o.data; }
};

// A keyframe: time (ms), value (VInt), easing to the next keyframe.
struct Key {
    int64_t t;      // ms; strictly increasing across the keyframe list
    Val v;          // VInt only; gate 2 refuses any other
    Ease ease;
    bool operator==(const Key& o) const { return t == o.t && v == o.v && ease == o.ease; }
};

// An animation: an ordered list of keyframes.
struct Anim {
    std::vector<Key> keys;
    bool operator==(const Anim& o) const { return keys == o.keys; }
};

// ---------------------------------------------------------------------------
// Easing functions. Pure and total over [0,1].
// ---------------------------------------------------------------------------

// Damped harmonic oscillator sampled over normalized progress. Ported from
// motionone's spring generator: from=0, to=1, velocity=0. Underdamped
// (zeta < 1) is the overshooting case; the overdamped closed form covers
// critical and heavy damping. The formula returns the eased progress, which
// may exceed [0,1] mid-flight — that overshoot is correct spring behaviour
// and is NOT clamped.
inline double spring(double p, double stiffness, double damping) {
    constexpr double mass = 1.0;
    double w0 = std::sqrt(stiffness / mass);
    double zeta = damping / (2.0 * std::sqrt(stiffness * mass));
    constexpr double from = 0.0;
    constexpr double to = 1.0;
    double delta = to - from;
    if (zeta < 1.0) {
        double wd = w0 * std::sqrt(1.0 - zeta * zeta);
        return to - std::exp(-zeta * w0 * p) *
            (((zeta * w0 * delta) / wd) * std::sin(wd * p) + delta * std::cos(wd * p));
    }
    double r0 = -w0 * (zeta - std::sqrt(zeta * zeta - 1.0));
    double r1 = -w0 * (zeta + std::sqrt(zeta * zeta - 1.0));
    double a = (0.0 - delta * r1) / (r0 - r1);
    return to - (a * std::exp(r0 * p) + (delta - a) * std::exp(r1 * p));
}

// Apply an easing to normalized progress p. The two boundary short-circuits
// are what make the spring settle to exactly 1.0 at p == 1.0 (the closed form
// only asymptotes there): p <= 0 departs the origin, p >= 1 has arrived.
inline double ease_apply(const Ease& e, double p) {
    if (p <= 0.0) return 0.0;
    if (p >= 1.0) return 1.0;
    return std::visit([&](const auto& v) -> double {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, Ease::Linear>) {
            return p;
        } else if constexpr (std::is_same_v<T, Ease::In>) {
            return p * p;
        } else if constexpr (std::is_same_v<T, Ease::Out>) {
            return 1.0 - (1.0 - p) * (1.0 - p);
        } else if constexpr (std::is_same_v<T, Ease::InOut>) {
            if (p < 0.5) return 2.0 * p * p;
            return 1.0 - std::pow(-2.0 * p + 2.0, 2.0) / 2.0;
        } else { // Spring
            return spring(p, v.stiffness, v.damping);
        }
    }, e.data);
}

// ---------------------------------------------------------------------------
// Sampling. The value the animated property holds at `ms`, as VInt.
// ---------------------------------------------------------------------------

// Holds the ends (first keyframe before it, last after it), otherwise eased
// integer lerp by the lower keyframe's easing. A spring or overshooting easing
// may carry the value outside the two keyframes' range — correct, not clamped.
inline Val anim_sample(const Anim& anim, int64_t ms) {
    const auto& keys = anim.keys;
    if (keys.empty()) return Val{Val::VInt{0}};
    if (ms <= keys.front().t) return keys.front().v;
    if (ms >= keys.back().t) return keys.back().v;

    size_t i = 0;
    while (i + 1 < keys.size() && keys[i + 1].t <= ms) ++i;
    const Key& a = keys[i];
    const Key& b = keys[i + 1];

    int64_t span = b.t - a.t;
    double p = span == 0 ? 0.0 : static_cast<double>(ms - a.t) / static_cast<double>(span);
    double e = ease_apply(a.ease, p);

    int64_t av = 0, bv = 0;
    if (auto* ai = std::get_if<Val::VInt>(&a.v.data)) av = ai->value;
    if (auto* bi = std::get_if<Val::VInt>(&b.v.data)) bv = bi->value;

    return Val{Val::VInt{static_cast<int64_t>(std::round(av + (bv - av) * e))}};
}

// ---------------------------------------------------------------------------
// Gate 2 — structural validation of an animation.
// ---------------------------------------------------------------------------

struct AnimCheck {
    bool ok;
    std::string msg;
    static AnimCheck Good() { return {true, {}}; }
    static AnimCheck Bad(std::string m) { return {false, std::move(m)}; }
};

// A valid animation has >= 2 keyframes, strictly increasing times, and VInt values.
inline AnimCheck check_anim(const Anim& anim) {
    if (anim.keys.size() < 2)
        return AnimCheck::Bad("anim wants >= 2 keyframes, got " + std::to_string(anim.keys.size()));
    for (size_t i = 0; i < anim.keys.size(); ++i) {
        if (!std::holds_alternative<Val::VInt>(anim.keys[i].v.data))
            return AnimCheck::Bad("key " + std::to_string(i) + " is not VInt");
        if (i > 0 && anim.keys[i].t <= anim.keys[i - 1].t)
            return AnimCheck::Bad("key times not strictly increasing at " + std::to_string(i));
    }
    return AnimCheck::Good();
}

// Convenience: build a two-keyframe tween.
inline Anim tween(int64_t t0, int64_t v0, int64_t t1, int64_t v1, Ease ease) {
    return Anim{std::vector<Key>{
        Key{t0, Val{Val::VInt{v0}}, ease},
        Key{t1, Val{Val::VInt{v1}}, Ease{Ease::Linear{}}},
    }};
}

} // namespace valoric
