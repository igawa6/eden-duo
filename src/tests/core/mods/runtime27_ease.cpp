// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27 eased values: the derived "ease" and "pulse" forms (mod_ease.h, driven here with
// explicit time points, no ModRuntime and no real clock) and a Bar drawn from the float form of its
// bind.
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_ease.h"
#include "core/mods/mod_runtime.h"
#include "core/mods/mod_ui.h"

using namespace Core::Mods;
using Catch::Approx;
using Clock = std::chrono::steady_clock;

namespace {
constexpr u32 Black = 0xFF000000u;
constexpr u32 White = 0xFFFFFFFFu;

const Clock::time_point T0 = Clock::now();

Clock::time_point At(int ms) {
    return T0 + std::chrono::milliseconds(ms);
}

DerivedPoint EaseEntry(u32 ms, Easing easing = Easing::Linear) {
    DerivedPoint d;
    d.name = "e";
    d.ease_source = "src";
    d.motion_ms = ms;
    d.motion_easing = easing;
    return d;
}

DerivedPoint PulseEntry() {
    DerivedPoint d;
    d.name = "p";
    d.pulse_source = "src";
    d.motion_ms = 200;
    d.pulse_from = 1000.0;
    d.pulse_peak = 1150.0;
    d.pulse_peak_at = 0.4;
    d.motion_easing = Easing::EaseOut;
    return d;
}

f64 Step(EaseState& st, std::optional<f64> src, int ms, const DerivedPoint& d) {
    const auto v = EaseStep(st, src, At(ms), d);
    REQUIRE(v.has_value());
    return *v;
}

f64 Pulse(EaseState& st, std::optional<f64> src, int ms, const DerivedPoint& d) {
    const auto v = PulseStep(st, src, At(ms), d);
    REQUIRE(v.has_value());
    return *v;
}

/// Lit pixels of the bar's middle row (a 160 x 10 white-on-black bar, no frame).
s32 BarFill(const Manifest& manifest, const StateSnapshot& snapshot) {
    Canvas canvas;
    canvas.Resize(160, 10);
    Widget bar;
    bar.type = WidgetType::Bar;
    bar.rect = {0, 0, 160, 10};
    bar.bind = "bar.eased";
    bar.max_const = 80;
    bar.color = White;
    bar.bg = Black;
    bar.frame = 0;
    Page page;
    page.widgets.push_back(bar);
    RenderPage(canvas, manifest, page, snapshot, {}, {}, nullptr, {}, {}, nullptr, nullptr, {}, nullptr,
               nullptr);
    s32 lit = 0;
    for (u32 x = 0; x < 160; ++x) {
        if (canvas.Pixels()[5 * canvas.Width() + x] == White) {
            ++lit;
        }
    }
    return lit;
}
} // namespace

TEST_CASE("DSMod runtime 27: ease and pulse entries parse, plain derived entries are untouched",
          "[dsmod][runtime27][ease]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[]}],
        "derived":[
          {"name":"a","ease":"src","ms":280,"easing":"ease_in_out","round":true},
          {"name":"b","pulse":"src","ms":300,"from":1000,"peak":1200,"peak_at":0.25,
           "easing":"back_out"},
          {"name":"c","ease":"src"},
          {"name":"d","terms":[["src",1]]}]})");
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    REQUIRE(m.derived.size() == 4);
    const DerivedPoint& a = m.derived[0];
    REQUIRE(a.IsMotion());
    REQUIRE(a.ease_source == "src");
    REQUIRE(a.motion_ms == 280);
    REQUIRE(a.motion_easing == Easing::EaseInOut);
    REQUIRE(a.round);
    const DerivedPoint& b = m.derived[1];
    REQUIRE(b.IsMotion());
    REQUIRE(b.pulse_source == "src");
    REQUIRE(b.motion_ms == 300);
    REQUIRE(b.pulse_from == Approx(1000.0));
    REQUIRE(b.pulse_peak == Approx(1200.0));
    REQUIRE(b.pulse_peak_at == Approx(0.25));
    REQUIRE(b.motion_easing == Easing::BackOut);
    // Defaults.
    REQUIRE(m.derived[2].motion_ms == 200);
    REQUIRE(m.derived[2].motion_easing == Easing::EaseOut);
    // An entry without the new keys is not a motion entry.
    REQUIRE_FALSE(m.derived[3].IsMotion());
    REQUIRE(IsMotionDerived(m.derived, "a"));
    REQUIRE_FALSE(IsMotionDerived(m.derived, "d"));
    REQUIRE_FALSE(IsMotionDerived(m.derived, "src"));
}

TEST_CASE("DSMod runtime 27: the manifest lists its ease / pulse names once, at parse",
          "[dsmod][runtime27][ease]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[]}],
        "derived":[
          {"name":"z","pulse":"src"},
          {"name":"a","ease":"src"},
          {"name":"d","terms":[["src",1]]},
          {"name":"a","ease":"other"}]})");
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    REQUIRE(m.motion_derived == std::vector<std::string>{"a", "z"});
    REQUIRE(m.IsMotionBind("a"));
    REQUIRE(m.IsMotionBind("z"));
    REQUIRE_FALSE(m.IsMotionBind("d"));
    REQUIRE_FALSE(m.IsMotionBind("src"));

    // A reload whose manifest drops the entries drops them from the list too.
    const auto plain = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[]}],
        "derived":[{"name":"a","terms":[["src",1]]}]})");
    Manifest reloaded;
    REQUIRE(PrepareDualScreenManifestReload(plain, m, reloaded));
    REQUIRE(reloaded.motion_derived.empty());
    REQUIRE_FALSE(reloaded.IsMotionBind("a"));

    Manifest empty;
    REQUIRE_FALSE(empty.IsMotionBind("a"));
}

TEST_CASE("DSMod runtime 27: ease jumps on first sight", "[dsmod][runtime27][ease]") {
    const DerivedPoint d = EaseEntry(200);
    EaseState st;
    REQUIRE(Step(st, 40.0, 0, d) == Approx(40.0));
    REQUIRE_FALSE(st.moving);
    REQUIRE(Step(st, 40.0, 500, d) == Approx(40.0));
    REQUIRE_FALSE(st.moving);
}

TEST_CASE("DSMod runtime 27: ease moves monotonically from old to new over ms",
          "[dsmod][runtime27][ease]") {
    SECTION("linear: midpoint is the middle") {
        const DerivedPoint d = EaseEntry(200, Easing::Linear);
        EaseState st;
        Step(st, 0.0, 0, d);
        REQUIRE(Step(st, 100.0, 10, d) == Approx(0.0)); // the change itself starts the move
        REQUIRE(st.moving);
        f64 prev = 0.0;
        for (int t = 10; t <= 210; t += 20) {
            const f64 v = Step(st, 100.0, t, d);
            REQUIRE(v >= prev);
            prev = v;
        }
        REQUIRE(Step(st, 100.0, 216, d) == Approx(100.0));
    }
    SECTION("linear: exact values and the settle step") {
        const DerivedPoint d = EaseEntry(200, Easing::Linear);
        EaseState st;
        Step(st, 0.0, 0, d);
        Step(st, 100.0, 0, d);
        REQUIRE(Step(st, 100.0, 50, d) == Approx(25.0));
        REQUIRE(Step(st, 100.0, 100, d) == Approx(50.0));
        REQUIRE(Step(st, 100.0, 199, d) == Approx(99.5));
        REQUIRE(Step(st, 100.0, 200, d) == Approx(100.0));
        REQUIRE(st.moving); // the settled value is published once as "moving"
        REQUIRE(Step(st, 100.0, 216, d) == Approx(100.0));
        REQUIRE_FALSE(st.moving);
    }
    SECTION("ease_out: ahead of linear at the midpoint, same end") {
        const DerivedPoint d = EaseEntry(200, Easing::EaseOut);
        EaseState st;
        Step(st, 0.0, 0, d);
        Step(st, 100.0, 0, d);
        const f64 mid = Step(st, 100.0, 100, d);
        REQUIRE(mid == Approx(100.0 * static_cast<f64>(ApplyEasing(Easing::EaseOut, 0.5f))));
        REQUIRE(mid > 50.0);
        REQUIRE(mid < 100.0);
        REQUIRE(Step(st, 100.0, 200, d) == Approx(100.0));
    }
    SECTION("downwards too") {
        const DerivedPoint d = EaseEntry(100, Easing::Linear);
        EaseState st;
        Step(st, 80.0, 0, d);
        Step(st, 20.0, 0, d);
        REQUIRE(Step(st, 20.0, 50, d) == Approx(50.0));
        REQUIRE(Step(st, 20.0, 100, d) == Approx(20.0));
    }
}

TEST_CASE("DSMod runtime 27: a change mid-move restarts from the shown value",
          "[dsmod][runtime27][ease]") {
    const DerivedPoint d = EaseEntry(100, Easing::Linear);
    EaseState st;
    Step(st, 0.0, 0, d);
    Step(st, 100.0, 0, d);
    REQUIRE(Step(st, 100.0, 60, d) == Approx(60.0));
    // The source changes while 60 is on screen: the new move starts at 60, not at 0 or 100.
    REQUIRE(Step(st, 200.0, 60, d) == Approx(60.0));
    REQUIRE(Step(st, 200.0, 110, d) == Approx(130.0)); // 60 + 140 * 0.5
    REQUIRE(Step(st, 200.0, 160, d) == Approx(200.0));
}

TEST_CASE("DSMod runtime 27: a missing source then its return is a jump",
          "[dsmod][runtime27][ease]") {
    const DerivedPoint d = EaseEntry(100, Easing::Linear);
    EaseState st;
    Step(st, 0.0, 0, d);
    Step(st, 100.0, 0, d);
    REQUIRE(Step(st, 100.0, 30, d) == Approx(30.0));
    REQUIRE_FALSE(EaseStep(st, std::nullopt, At(40), d).has_value()); // missing = missing
    REQUIRE_FALSE(st.moving);
    REQUIRE(Step(st, 70.0, 50, d) == Approx(70.0)); // back: no motion from the old value
    REQUIRE_FALSE(st.moving);
    REQUIRE(Step(st, 70.0, 90, d) == Approx(70.0));
}

TEST_CASE("DSMod runtime 27: round and floor apply to the published value",
          "[dsmod][runtime27][ease]") {
    DerivedPoint d = EaseEntry(100, Easing::Linear);
    d.round = true;
    EaseState a;
    Step(a, 0.0, 0, d);
    Step(a, 10.0, 0, d);
    REQUIRE(Step(a, 10.0, 25, d) == Approx(3.0));  // 2.5 rounds up
    REQUIRE(Step(a, 10.0, 34, d) == Approx(3.0));  // 3.4
    REQUIRE(Step(a, 10.0, 36, d) == Approx(4.0));  // 3.6
    d.round = false;
    d.floor = true;
    EaseState b;
    Step(b, 0.0, 0, d);
    Step(b, 10.0, 0, d);
    REQUIRE(Step(b, 10.0, 36, d) == Approx(3.0));
    REQUIRE(Step(b, 10.0, 99, d) == Approx(9.0));
    // First sight is rounded / floored too.
    EaseState c;
    REQUIRE(Step(c, 4.7, 0, d) == Approx(4.0));
}

TEST_CASE("DSMod runtime 27: pulse rests, peaks at peak_at, returns to from at ms",
          "[dsmod][runtime27][pulse]") {
    const DerivedPoint d = PulseEntry();
    EaseState st;
    // First sight: no pulse.
    REQUIRE(Pulse(st, 5.0, 0, d) == Approx(1000.0));
    REQUIRE_FALSE(st.moving);
    REQUIRE(Pulse(st, 5.0, 300, d) == Approx(1000.0));
    REQUIRE_FALSE(st.moving);
    // A change plays the pulse.
    REQUIRE(Pulse(st, 6.0, 1000, d) == Approx(1000.0)); // at the start
    REQUIRE(st.moving);
    const f64 early = Pulse(st, 6.0, 1040, d); // half way up (t / peak_at = 0.5)
    REQUIRE(early == Approx(1000.0 + 150.0 * static_cast<f64>(ApplyEasing(Easing::EaseOut, 0.5f))));
    REQUIRE(early > 1000.0);
    REQUIRE(early < 1150.0);
    REQUIRE(Pulse(st, 6.0, 1080, d) == Approx(1150.0)); // peak at 0.4 * 200 ms
    const f64 down = Pulse(st, 6.0, 1140, d);           // half way down the rest
    REQUIRE(down == Approx(1075.0));                    // ease_in_out is symmetric about 0.5
    REQUIRE(Pulse(st, 6.0, 1200, d) == Approx(1000.0)); // back at from at ms
    REQUIRE(st.moving);                                 // the rest frame is published once
    REQUIRE(Pulse(st, 6.0, 1216, d) == Approx(1000.0));
    REQUIRE_FALSE(st.moving);
}

TEST_CASE("DSMod runtime 27: a pulse with a missing source publishes from",
          "[dsmod][runtime27][pulse]") {
    const DerivedPoint d = PulseEntry();
    EaseState st;
    Pulse(st, 1.0, 0, d);
    Pulse(st, 2.0, 10, d);
    REQUIRE(Pulse(st, std::nullopt, 50, d) == Approx(1000.0));
    REQUIRE_FALSE(st.moving);
    // Its return is a first sight again: no pulse.
    REQUIRE(Pulse(st, 9.0, 60, d) == Approx(1000.0));
    REQUIRE_FALSE(st.moving);
}

TEST_CASE("DSMod runtime 27: a Bar fills by the float form of an eased bind",
          "[dsmod][runtime27][ease][bar]") {
    Manifest plain;
    Manifest eased;
    DerivedPoint d = EaseEntry(200);
    d.name = "bar.eased";
    eased.derived.push_back(d);
    eased.IndexMotionDerived();

    StateSnapshot at61;
    at61.ints["bar.eased"] = 61;
    at61.floats["bar.eased"] = 61.0;
    StateSnapshot at62;
    at62.ints["bar.eased"] = 62;
    at62.floats["bar.eased"] = 62.0;
    StateSnapshot mid; // the derived value publishes the truncated int and the exact float
    mid.ints["bar.eased"] = 61;
    mid.floats["bar.eased"] = 61.5;

    const s32 fill61 = BarFill(eased, at61);
    const s32 fill62 = BarFill(eased, at62);
    const s32 fill_mid = BarFill(eased, mid);
    REQUIRE(fill61 == 122); // 160 * 61 / 80
    REQUIRE(fill62 == 124);
    REQUIRE(fill_mid > fill61);
    REQUIRE(fill_mid < fill62);
    REQUIRE(fill_mid == 123);

    // A bind that is not an ease / pulse entry keeps the integer fill, whatever float sits beside it.
    REQUIRE(BarFill(plain, mid) == fill61);
    REQUIRE(BarFill(plain, at62) == fill62);
}

TEST_CASE("DSMod runtime 27: an eased Bar clamps to the bar",
          "[dsmod][runtime27][ease][bar]") {
    Manifest eased;
    DerivedPoint d = EaseEntry(200);
    d.name = "bar.eased";
    eased.derived.push_back(d);
    eased.IndexMotionDerived();
    StateSnapshot over;
    over.ints["bar.eased"] = 95;
    over.floats["bar.eased"] = 95.5;
    REQUIRE(BarFill(eased, over) == 160);
    StateSnapshot under;
    under.ints["bar.eased"] = 0;
    under.floats["bar.eased"] = -3.5;
    REQUIRE(BarFill(eased, under) == 0);
}

TEST_CASE("DSMod runtime 27: a back_out group slide overshoots inside its group box only",
          "[dsmod][runtime27][ease][anim]") {
    constexpr u32 Gray = 0xFF404040u;
    const std::array<s32, 4> box{50, 10, 100, 20};
    auto anim = std::make_shared<WidgetAnim>();
    anim->key = "g";
    anim->from = WidgetAnim::From::Right;
    anim->easing = Easing::BackOut;
    anim->has_box = true;
    anim->box = box;

    Manifest manifest;
    manifest.background = Black;
    Page page;
    Widget backdrop;
    backdrop.type = WidgetType::Rect;
    backdrop.rect = {0, 0, 200, 40};
    backdrop.bg = Gray;
    backdrop.color = 0;
    page.widgets.push_back(backdrop);
    Widget member;
    member.type = WidgetType::Rect;
    member.rect = box;
    member.bg = White;
    member.color = 0;
    member.anim = anim;
    page.widgets.push_back(member);

    // The offset ModRuntime::BuildRenderExtras gives a right slide at this point of its move.
    const float e = ApplyEasing(Easing::BackOut, 0.58f);
    REQUIRE(e > 1.09f);
    const s32 dx = static_cast<s32>(std::lround(static_cast<float>(box[2]) * (1.0f - e)));
    REQUIRE(dx == -10);

    RenderAnimGroup group;
    group.key = "g";
    group.box = box;
    group.dx = dx;
    group.shown = true;
    group.moving = true;
    RenderExtras extras;
    extras.groups.push_back(group);

    Canvas canvas;
    canvas.Resize(200, 40);
    RenderPage(canvas, manifest, page, StateSnapshot{}, {}, {}, nullptr, {}, {}, nullptr, nullptr,
               {}, nullptr, &extras);
    const auto at = [&canvas](s32 x, s32 y) {
        return canvas.Pixels()[static_cast<size_t>(y) * canvas.Width() + static_cast<size_t>(x)];
    };
    // Outside the group box nothing of the group is drawn, though it sits 10 px left of its rest.
    for (s32 y = 0; y < 40; ++y) {
        for (s32 x = 0; x < 200; ++x) {
            const bool inside = x >= box[0] && x < box[0] + box[2] && y >= box[1] &&
                                y < box[1] + box[3];
            if (!inside) {
                REQUIRE(at(x, y) == Gray);
            }
        }
    }
    // Inside: the overshot group up to its moved right edge, then the strip it uncovered.
    for (s32 x = box[0]; x < box[0] + box[2] + dx; ++x) {
        REQUIRE(at(x, 20) == White);
    }
    for (s32 x = box[0] + box[2] + dx; x < box[0] + box[2]; ++x) {
        REQUIRE(at(x, 20) == Gray);
    }
    // A widget:<id> group grows its clip from the origin rect; an overshot e stops at the box.
    WidgetAnim grow;
    grow.from = WidgetAnim::From::Widget;
    RenderAnimGroup grown;
    AnimGroupPose(grow, box, {60, 15, 10, 10}, e, grown);
    REQUIRE(grown.box == box);
}
