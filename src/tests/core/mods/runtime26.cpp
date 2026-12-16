// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 26: the wide alternate canvas. Manifest "canvas_wide" (and the "canvas_alt" "when":
// "wide" alias) fills the one alternate slot with CanvasAltWhen::Wide (mod_manifest.cpp);
// SelectCanvasAspect's Wide rule (pane strictly wider than the default canvas and above the
// geometric mean of the two aspects, mod_redraw.cpp); the debounced commit and the
// "@screen.canvas_alt" host value set in the same step (StepCanvasSelection, HostValues); and
// the generated "@settings" page laid out on the alternate canvas as rect_alt (mod_settings.cpp).

#include <array>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_host_values.h"
#include "core/mods/mod_runtime.h"
#include "core/mods/mod_settings.h"

using namespace Core::Mods;

namespace {
constexpr u32 DefW = 1240, DefH = 1080, AltW = 1440, AltH = 1080;

bool Wide(u32 pw, u32 ph, u32 dw = DefW, u32 dh = DefH, u32 aw = AltW, u32 ah = AltH) {
    return SelectCanvasAspect(pw, ph, dw, dh, aw, ah, CanvasAltWhen::Wide).alt;
}

Manifest Parse(const std::string& text) {
    Manifest m;
    REQUIRE(ParseDualScreenManifest(nlohmann::json::parse(text), m));
    return m;
}

const Page* FindPage(const Manifest& m, std::string_view id) {
    for (const Page& p : m.pages) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

using Clock = std::chrono::steady_clock;
constexpr std::chrono::milliseconds Debounce{150};
} // namespace

TEST_CASE("DSMod runtime 26: canvas_wide parses into the alternate slot",
          "[dsmod][runtime26][canvas_wide]") {
    const Manifest m =
        Parse(R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1440,"h":1080},"pages":[]})");
    REQUIRE(m.HasCanvasAlt());
    REQUIRE(m.canvas_alt_w == 1440);
    REQUIRE(m.canvas_alt_h == 1080);
    REQUIRE(m.canvas_alt_when == CanvasAltWhen::Wide);
}

TEST_CASE("DSMod runtime 26: malformed canvas_wide is ignored", "[dsmod][runtime26][canvas_wide]") {
    for (const char* bad : {
             // missing / zero w or h
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"h":1080},"pages":[]})",
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1440},"pages":[]})",
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":0,"h":1080},"pages":[]})",
             // alternate aspect not wider than the default's (equal, then narrower)
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1240,"h":1080},"pages":[]})",
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":2480,"h":2160},"pages":[]})",
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1080,"h":1240},"pages":[]})",
             // no default canvas (pane-sized)
             R"({"canvas_wide":{"w":1440,"h":1080},"pages":[]})",
             R"({"canvas_w":1240,"canvas_wide":{"w":1440,"h":1080},"pages":[]})",
             // not an object
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":[1440,1080],"pages":[]})",
             R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":1440,"pages":[]})",
         }) {
        const Manifest m = Parse(bad);
        INFO(bad);
        REQUIRE_FALSE(m.HasCanvasAlt());
        REQUIRE(m.canvas_alt_w == 0);
        REQUIRE(m.canvas_alt_h == 0);
    }
}

TEST_CASE("DSMod runtime 26: canvas_alt wins over canvas_wide (one alternate slot)",
          "[dsmod][runtime26][canvas_wide]") {
    const Manifest m = Parse(R"({"canvas_w":1240,"canvas_h":1080,
        "canvas_alt":{"w":720,"h":1280},"canvas_wide":{"w":1440,"h":1080},"pages":[]})");
    REQUIRE(m.canvas_alt_w == 720);
    REQUIRE(m.canvas_alt_h == 1280);
    REQUIRE(m.canvas_alt_when == CanvasAltWhen::Portrait);
    // A malformed canvas_alt leaves the slot empty, so canvas_wide fills it.
    const Manifest m2 = Parse(R"({"canvas_w":1240,"canvas_h":1080,
        "canvas_alt":{"w":0,"h":1280},"canvas_wide":{"w":1440,"h":1080},"pages":[]})");
    REQUIRE(m2.canvas_alt_when == CanvasAltWhen::Wide);
    REQUIRE(m2.canvas_alt_w == 1440);
}

TEST_CASE("DSMod runtime 26: canvas_alt \"when\":\"wide\" is an alias with the same checks",
          "[dsmod][runtime26][canvas_wide]") {
    const Manifest m = Parse(R"({"canvas_w":1240,"canvas_h":1080,
        "canvas_alt":{"w":1440,"h":1080,"when":"wide"},"pages":[]})");
    REQUIRE(m.HasCanvasAlt());
    REQUIRE(m.canvas_alt_when == CanvasAltWhen::Wide);
    // Unlike runtime 25, an invalid "wide" is ignored rather than read as portrait.
    const Manifest bad = Parse(R"({"canvas_w":1240,"canvas_h":1080,
        "canvas_alt":{"w":720,"h":1280,"when":"wide"},"pages":[]})");
    REQUIRE_FALSE(bad.HasCanvasAlt());
    const Manifest no_default =
        Parse(R"({"canvas_alt":{"w":1440,"h":1080,"when":"wide"},"pages":[]})");
    REQUIRE_FALSE(no_default.HasCanvasAlt());
    // The runtime 25 spellings are unchanged.
    REQUIRE(Parse(R"({"canvas_alt":{"w":1,"h":2,"when":"narrow"},"pages":[]})").canvas_alt_when ==
            CanvasAltWhen::Narrow);
    REQUIRE(Parse(R"({"canvas_alt":{"w":1,"h":2,"when":"other"},"pages":[]})").canvas_alt_when ==
            CanvasAltWhen::Portrait);
}

TEST_CASE("DSMod runtime 26: Wide selection table for 1240x1080 vs 1440x1080",
          "[dsmod][runtime26][canvas_wide]") {
    // Threshold: sqrt(1240/1080 * 1440/1080) = 1.23728...
    struct Row {
        u32 w, h;
        bool alt;
    };
    const std::vector<Row> table{
        {1240, 1080, false}, // the default's own aspect
        {1240, 1079, false}, // a hair wider than the default: still far below the threshold
        {1080, 1240, false}, // portrait
        {1000, 1000, false}, // square
        {1280, 1034, true},  // 1.23791: just above the threshold
        {1280, 1035, false}, // 1.23671: just below
        {1280, 960, true},   // 4:3 (RP Duo)
        {1024, 768, true},   {960, 720, true}, {1350, 1080, true}, // 5:4 = 1.25
        {1620, 1080, true},                                        // 3:2
        {1280, 800, true},                                         // 16:10
        {1920, 1080, true},                                        // 16:9
        {2560, 1080, true},                                        // 21:9
    };
    for (const Row& r : table) {
        INFO(r.w << "x" << r.h);
        const CanvasChoice c =
            SelectCanvasAspect(r.w, r.h, DefW, DefH, AltW, AltH, CanvasAltWhen::Wide);
        REQUIRE(c.alt == r.alt);
        REQUIRE(c.w == (r.alt ? AltW : DefW));
        REQUIRE(c.h == (r.alt ? AltH : DefH));
    }
    // Portrait of any size, and any zero pane, keeps the default.
    for (u32 h : {1081u, 1500u, 2400u, 8192u, 4000000000u}) {
        REQUIRE_FALSE(Wide(1080, h));
    }
    REQUIRE_FALSE(Wide(0, 0));
    REQUIRE_FALSE(Wide(1920, 0));
    REQUIRE_FALSE(Wide(0, 1080));
    // A pane-sized default (canvas_w/h 0) never selects wide: its aspect is the pane's own.
    REQUIRE_FALSE(SelectCanvasAspect(1920, 1080, 0, 0, AltW, AltH, CanvasAltWhen::Wide).alt);
}

TEST_CASE("DSMod runtime 26: Wide ties at the geometric mean go to the default",
          "[dsmod][runtime26][canvas_wide]") {
    // Default 1:1, alternate 4:1: geometric mean exactly 2:1.
    REQUIRE_FALSE(Wide(2160, 1080, 1080, 1080, 4320, 1080)); // exact tie
    REQUIRE(Wide(2161, 1080, 1080, 1080, 4320, 1080));
    REQUIRE_FALSE(Wide(2159, 1080, 1080, 1080, 4320, 1080));
    // Pane exactly the default's aspect (tie on the first condition), with an alternate so close
    // that the second condition alone would pass: still the default.
    REQUIRE_FALSE(Wide(1240, 1080, 1240, 1080, 1241, 1080));
}

TEST_CASE("DSMod runtime 26: Wide math is exact for large inputs",
          "[dsmod][runtime26][canvas_wide]") {
    // Compare against a long double reference wherever the reference is not within rounding of
    // a tie; inputs from 8192-class up to the u32 limit.
    const std::vector<u32> sizes{1,    7,    960,  1079,  1080,       1240,       1440,
                                 4096, 8191, 8192, 65535, 1000000007, 4294967295u};
    size_t compared = 0;
    for (u32 pw : sizes) {
        for (u32 ph : sizes) {
            for (u32 dw : sizes) {
                for (u32 aw : {dw, dw / 2 * 3 + 1}) {
                    const u32 dh = 1080, ah = 1080;
                    const long double p = static_cast<long double>(pw) / ph;
                    const long double d = static_cast<long double>(dw) / dh;
                    const long double a = static_cast<long double>(aw) / ah;
                    const long double gm = std::sqrt(d * a);
                    if (std::fabs(p - d) < 1e-12L * d || std::fabs(p - gm) < 1e-12L * gm) {
                        continue;
                    }
                    const bool expect = ph < pw && p > d && p > gm;
                    INFO(pw << "x" << ph << " default " << dw << "x" << dh << " alt " << aw);
                    REQUIRE(Wide(pw, ph, dw, dh, aw, ah) == expect);
                    ++compared;
                }
            }
        }
    }
    REQUIRE(compared > 1000);
}

TEST_CASE("DSMod runtime 26: Portrait and Narrow selection unchanged",
          "[dsmod][runtime26][canvas_alt]") {
    // Same cases as runtime25.cpp's selection tests.
    REQUIRE(SelectCanvasAspect(480, 1080, 1240, 1080, 720, 1280, CanvasAltWhen::Portrait).alt);
    REQUIRE_FALSE(
        SelectCanvasAspect(1240, 1080, 1240, 1080, 720, 1280, CanvasAltWhen::Portrait).alt);
    REQUIRE_FALSE(
        SelectCanvasAspect(1000, 1000, 1240, 1080, 720, 1280, CanvasAltWhen::Portrait).alt);
    REQUIRE(SelectCanvasAspect(900, 820, 1240, 1080, 720, 900, CanvasAltWhen::Narrow).alt);
    REQUIRE_FALSE(SelectCanvasAspect(900, 820, 1240, 1080, 720, 900, CanvasAltWhen::Portrait).alt);
    REQUIRE_FALSE(SelectCanvasAspect(1300, 1080, 1240, 1080, 720, 900, CanvasAltWhen::Narrow).alt);
    const CanvasChoice none = SelectCanvasAspect(480, 1080, 0, 0, 0, 0, CanvasAltWhen::Portrait);
    REQUIRE(none.w == 480);
    REQUIRE(none.h == 1080);
    REQUIRE_FALSE(none.alt);
    REQUIRE_FALSE(SelectCanvasAspect(0, 0, 1240, 1080, 720, 1280, CanvasAltWhen::Portrait).alt);
}

TEST_CASE("DSMod runtime 26: wide commit is debounced and @screen.canvas_alt follows the commit",
          "[dsmod][runtime26][canvas_wide][host_values]") {
    const Manifest m =
        Parse(R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1440,"h":1080},"pages":[]})");
    CanvasAltSwitch state;
    HostValues host;
    const Clock::time_point t0 = Clock::now();
    const auto step = [&](u32 w, u32 h, std::chrono::milliseconds at) {
        const CanvasStep s = StepCanvasSelection(m, state, host, w, h, t0 + at, Debounce);
        // Same step, same answer: the flag is the committed choice, never the raw one.
        REQUIRE(host.CanvasAlt() == s.choice.alt);
        REQUIRE(host.GetI64(HostKeys::CanvasAlt) == (s.choice.alt ? 1 : 0));
        REQUIRE(s.choice.alt == state.active);
        return s;
    };

    // Pane not known yet: default, nothing committed, the first-pane rule not used up.
    CanvasStep s = step(0, 0, std::chrono::milliseconds{0});
    REQUIRE_FALSE(s.choice.alt);
    REQUIRE_FALSE(s.committed_edge);
    // First known pane (4:3) commits at once.
    s = step(1280, 960, std::chrono::milliseconds{10});
    REQUIRE(s.choice.alt);
    REQUIRE(s.committed_edge);
    REQUIRE(s.choice.w == 1440);
    // Resized to 8:7: held on the wide canvas (and flag 1) until the debounce has passed.
    s = step(1240, 1080, std::chrono::milliseconds{20});
    REQUIRE(s.choice.alt);
    REQUIRE_FALSE(s.committed_edge);
    s = step(1240, 1080, std::chrono::milliseconds{169});
    REQUIRE(s.choice.alt);
    s = step(1240, 1080, std::chrono::milliseconds{170});
    REQUIRE_FALSE(s.choice.alt);
    REQUIRE(s.committed_edge);
    REQUIRE(s.choice.w == 1240);
    // A short burst back to wide does not commit; the 8:7 read restarts nothing.
    s = step(1920, 1080, std::chrono::milliseconds{200});
    REQUIRE_FALSE(s.choice.alt);
    s = step(1240, 1080, std::chrono::milliseconds{250});
    REQUIRE_FALSE(s.choice.alt);
    s = step(1240, 1080, std::chrono::milliseconds{1000});
    REQUIRE_FALSE(s.choice.alt);
    REQUIRE_FALSE(s.committed_edge);
    // Portrait never picks the wide canvas, however long it holds.
    s = step(1080, 1920, std::chrono::milliseconds{1100});
    s = step(1080, 1920, std::chrono::milliseconds{2000});
    REQUIRE_FALSE(s.choice.alt);
}

TEST_CASE("DSMod runtime 26: no alternate means flag 0 and the default canvas",
          "[dsmod][runtime26][canvas_wide][host_values]") {
    const Manifest m = Parse(R"({"canvas_w":1240,"canvas_h":1080,"pages":[]})");
    CanvasAltSwitch state;
    HostValues host;
    host.SetCanvasAlt(true); // whatever a previous manifest left
    const CanvasStep s = StepCanvasSelection(m, state, host, 1920, 1080, Clock::now(), Debounce);
    REQUIRE_FALSE(s.choice.alt);
    REQUIRE(s.choice.w == 1240);
    REQUIRE(s.choice.h == 1080);
    REQUIRE(host.GetI64("@screen.canvas_alt") == 0);
}

TEST_CASE("DSMod runtime 26: @screen.canvas_alt is a host value readable without a screen source",
          "[dsmod][runtime26][host_values]") {
    REQUIRE(IsHostValueKey("@screen.canvas_alt"));
    REQUIRE(JsonReferencesHostKeys(nlohmann::json::parse(R"({"hide_bind":"@screen.canvas_alt"})")));
    HostValues values;
    values.SetSource({});
    // Answered before any sample, as a module's get_i64 would see it.
    REQUIRE(values.GetI64("@screen.canvas_alt") == 0);
    REQUIRE(values.GetF64("@screen.canvas_alt") == 0.0);
    values.SetCanvasAlt(true);
    REQUIRE(values.GetI64("@screen.canvas_alt") == 1);
    values.Update();
    StateSnapshot s;
    values.Publish(s);
    REQUIRE(s.ints.at("@screen.canvas_alt") == 1);
    REQUIRE_FALSE(s.ints.contains("@screen.pane_w")); // the sampled keys still need a source
    values.SetCanvasAlt(false);
    values.Publish(s);
    REQUIRE(s.ints.at("@screen.canvas_alt") == 0);
}

TEST_CASE("DSMod runtime 26: @settings is laid out on the wide canvas as rect_alt",
          "[dsmod][runtime26][canvas_wide][settings]") {
    constexpr const char* Body = R"("settings":[{"flag":"a","label":"A"},
        {"flag":"b","label":"B","type":"choice","choices":["x","y","z"]}],
        "pages":[{"id":"main","widgets":[{"type":"rect","rect":[0,0,10,10]}]}]})";
    const Manifest plain = Parse(std::string(R"({"canvas_w":1240,"canvas_h":1080,)") + Body);
    const Manifest wide = Parse(
        std::string(R"({"canvas_w":1240,"canvas_h":1080,"canvas_wide":{"w":1440,"h":1080},)") +
        Body);
    const Page* p = FindPage(plain, SettingsPageId);
    const Page* q = FindPage(wide, SettingsPageId);
    REQUIRE(p != nullptr);
    REQUIRE(q != nullptr);
    REQUIRE(p->widgets.size() == q->widgets.size());

    // Without an alternate: the runtime 25 layout exactly, no rect_alt anywhere.
    using R = std::array<s32, 4>;
    const std::vector<R> expected{
        {0, 0, 1240, 1080},   // bg
        {62, 62, 248, 120},   // back
        {620, 92, 0, 0},      // title
        {0, 213, 1240, 6},    // band
        {62, 250, 1116, 123}, // row a
        {1134, 294, 0, 0},    // value a
        {62, 385, 1116, 123}, // row b
        {1134, 429, 0, 0},    // value b
    };
    REQUIRE(p->widgets.size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        INFO(p->widgets[i].id);
        REQUIRE(p->widgets[i].rect == expected[i]);
        REQUIRE_FALSE(p->widgets[i].rect_alt.has_value());
        // The wide package's default rects are the same; only rect_alt is added.
        REQUIRE(q->widgets[i].id == p->widgets[i].id);
        REQUIRE(q->widgets[i].rect == p->widgets[i].rect);
        REQUIRE(q->widgets[i].text_scale == p->widgets[i].text_scale);
        REQUIRE(q->widgets[i].rect_alt.has_value());
    }
    // On 1440x1080: margin 72, everything centred on the wider canvas.
    REQUIRE(*q->widgets[0].rect_alt == R{0, 0, 1440, 1080});
    REQUIRE(*q->widgets[1].rect_alt == R{72, 72, 288, 120});
    REQUIRE(*q->widgets[2].rect_alt == R{720, 102, 0, 0});
    REQUIRE((*q->widgets[4].rect_alt)[0] + (*q->widgets[4].rect_alt)[2] / 2 == 720);
    REQUIRE((*q->widgets[4].rect_alt)[2] == 1440 - 2 * 72);
    REQUIRE((*q->widgets[5].rect_alt)[0] == 1440 - 72 - 44);
}

TEST_CASE("DSMod runtime 26: a canvas_wide package under runtime 25 rules stays on the default",
          "[dsmod][runtime26][canvas_wide][compat]") {
    // Runtime 25 never reads "canvas_wide": the alternate slot stays empty, so rect_alt is inert
    // on every pane. Emulated by parsing and clearing the slot runtime 25 would not have filled.
    const std::string text = R"({"min_runtime":25,"canvas_w":1240,"canvas_h":1080,
        "canvas_wide":{"w":1440,"h":1080},
        "pages":[{"id":"p","widgets":[{"type":"rect","rect":[0,0,1240,100],
                                       "rect_alt":[0,0,1440,100]}]}]})";
    Manifest m = Parse(text);
    REQUIRE(m.canvas_alt_when == CanvasAltWhen::Wide); // runtime 26 reads it
    m.canvas_alt_w = 0;                                // runtime 25 does not
    m.canvas_alt_h = 0;
    m.canvas_alt_when = CanvasAltWhen::Portrait;
    for (const auto& [w, h] : std::vector<std::pair<u32, u32>>{
             {1240, 1080}, {1280, 960}, {1920, 1080}, {1080, 1920}, {480, 1080}}) {
        CanvasAltSwitch state;
        HostValues host;
        const CanvasStep s = StepCanvasSelection(m, state, host, w, h, Clock::now(), Debounce);
        REQUIRE_FALSE(s.choice.alt);
        REQUIRE_FALSE(s.committed_edge);
        REQUIRE(s.choice.w == 1240);
        REQUIRE(
            SelectCanvasAspect(w, h, 1240, 1080, m.canvas_alt_w, m.canvas_alt_h, m.canvas_alt_when)
                .w == 1240);
    }
    REQUIRE(m.pages[0].widgets[0].rect == std::array<s32, 4>{0, 0, 1240, 100});
    // Why the contributor spelling is not used: runtime 25 read "when":"wide" as portrait, so a
    // portrait pane picked the 1440 canvas there.
    REQUIRE(SelectCanvasAspect(1080, 1920, 1240, 1080, 1440, 1080, CanvasAltWhen::Portrait).alt);
    // Runtime 26 never does.
    REQUIRE_FALSE(SelectCanvasAspect(1080, 1920, 1240, 1080, 1440, 1080, CanvasAltWhen::Wide).alt);
}

TEST_CASE("DSMod runtime 26: version, and a canvas_wide package needs only min_runtime 25",
          "[dsmod][runtime26][min-runtime]") {
    REQUIRE(DualScreenRuntimeVersion >= 26);
    const auto json = nlohmann::json::parse(R"({"min_runtime":25,"canvas_w":1240,"canvas_h":1080,
        "canvas_wide":{"w":1440,"h":1080},"pages":[{"id":"p","widgets":[]}]})");
    REQUIRE(PackageMinRuntime(&json, nullptr) == 25);
    REQUIRE(PackageMinRuntime(&json, nullptr) <= DualScreenRuntimeVersion);
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    REQUIRE(m.HasCanvasAlt());
}
