// test_anim.cpp — animation IR: easing, spring physics, sampling, gates.

#include <valoric/anim.hpp>

#include <cassert>
#include <cmath>
#include <iostream>

using namespace valoric;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL: " << #cond << " (line " << __LINE__ << ")\n"; ++failures; } } while (0)

int main() {
    // --- Easing: boundaries ---
    CHECK(ease_apply(Ease::Linear{}, 0.0) == 0.0);
    CHECK(ease_apply(Ease::Linear{}, 1.0) == 1.0);
    CHECK(ease_apply(Ease::In{}, 0.0) == 0.0);
    CHECK(ease_apply(Ease::Out{}, 1.0) == 1.0);
    CHECK(ease_apply(Ease::InOut{}, 0.0) == 0.0);
    CHECK(ease_apply(Ease::InOut{}, 1.0) == 1.0);

    // --- Linear: identity in (0,1) ---
    CHECK(std::abs(ease_apply(Ease::Linear{}, 0.5) - 0.5) < 1e-9);
    CHECK(std::abs(ease_apply(Ease::Linear{}, 0.25) - 0.25) < 1e-9);

    // --- EaseIn: concave (slower start) ---
    CHECK(ease_apply(Ease::In{}, 0.5) < 0.5); // p^2 = 0.25
    CHECK(std::abs(ease_apply(Ease::In{}, 0.5) - 0.25) < 1e-9);

    // --- EaseOut: convex (faster start) ---
    CHECK(ease_apply(Ease::Out{}, 0.5) > 0.5); // 1-(1-p)^2 = 0.75
    CHECK(std::abs(ease_apply(Ease::Out{}, 0.5) - 0.75) < 1e-9);

    // --- Clamping below 0 and above 1 ---
    CHECK(ease_apply(Ease::Linear{}, -1.0) == 0.0);
    CHECK(ease_apply(Ease::Linear{}, 2.0) == 1.0);

    // --- Spring: boundaries ---
    Ease spring{Ease::Spring{180.0, 12.0}};
    CHECK(ease_apply(spring, 0.0) == 0.0);
    CHECK(ease_apply(spring, 1.0) == 1.0);
    // Spring should overshoot mid-flight (exceed 1.0) for an underdamped config
    bool overshot = false;
    for (double p = 0.05; p < 0.95; p += 0.05) {
        if (ease_apply(spring, p) > 1.001) { overshot = true; break; }
    }
    CHECK(overshot);

    // --- Sampling: holds ends ---
    auto anim = tween(0, 0, 1000, 100, Ease::Linear{});
    CHECK(anim_sample(anim, -10) == Val{Val::VInt{0}});
    CHECK(anim_sample(anim, 0) == Val{Val::VInt{0}});
    CHECK(anim_sample(anim, 1000) == Val{Val::VInt{100}});
    CHECK(anim_sample(anim, 2000) == Val{Val::VInt{100}});

    // --- Sampling: linear midpoint ---
    {
        Val v = anim_sample(anim, 500);
        auto* vi = std::get_if<Val::VInt>(&v.data);
        CHECK(vi && vi->value == 50);
    }

    // --- Sampling: ease-out midpoint (should be > 50) ---
    auto anim2 = tween(0, 0, 1000, 100, Ease::Out{});
    {
        Val v2 = anim_sample(anim2, 500);
        auto* vi2 = std::get_if<Val::VInt>(&v2.data);
        CHECK(vi2 && vi2->value == 75); // 1-(0.5)^2 = 0.75 -> 75
    }

    // --- Determinism: same input -> same output ---
    CHECK(anim_sample(anim, 250) == anim_sample(anim, 250));

    // --- Gate: valid animation passes ---
    auto ck = check_anim(anim);
    CHECK(ck.ok);

    // --- Gate: too few keyframes fails ---
    Anim bad_anim{std::vector<Key>{Key{0, Val{Val::VInt{0}}, Ease::Linear{}}}};
    auto ck2 = check_anim(bad_anim);
    CHECK(!ck2.ok);

    // --- Gate: non-VInt value fails ---
    Anim bad_val{std::vector<Key>{
        Key{0, Val{Val::VStr{"x"}}, Ease::Linear{}},
        Key{100, Val{Val::VStr{"y"}}, Ease::Linear{}},
    }};
    CHECK(!check_anim(bad_val).ok);

    // --- Gate: non-increasing time fails ---
    Anim bad_time{std::vector<Key>{
        Key{0, Val{Val::VInt{0}}, Ease::Linear{}},
        Key{0, Val{Val::VInt{10}}, Ease::Linear{}},
    }};
    CHECK(!check_anim(bad_time).ok);

    // --- Multi-keyframe sampling: piecewise linear ---
    Anim multi{std::vector<Key>{
        Key{0, Val{Val::VInt{0}}, Ease::Linear{}},
        Key{500, Val{Val::VInt{50}}, Ease::Linear{}},
        Key{1000, Val{Val::VInt{100}}, Ease::Linear{}},
    }};
    CHECK(anim_sample(multi, 250) == Val{Val::VInt{25}});
    CHECK(anim_sample(multi, 750) == Val{Val::VInt{75}});
    // Beyond last keyframe holds
    CHECK(anim_sample(multi, 1500) == Val{Val::VInt{100}});

    if (failures == 0) {
        std::cout << "test_anim: ALL PASS\n";
        return 0;
    }
    std::cerr << "test_anim: " << failures << " FAILURES\n";
    return 1;
}
