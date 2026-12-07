// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 26 "redraw_log": the manifest key, the effective level (manifest vs environment), and
// the pure formatting helpers of mod_redraw_log.h (one frame line, the 5 s summary, the level-2
// widget line). No ModRuntime, no logging, no clock.

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_redraw_log.h"
#include "core/mods/mod_runtime.h"

using namespace Core::Mods;

namespace {
u32 ParsedLevel(const char* text) {
    Manifest m;
    REQUIRE(ParseDualScreenManifest(nlohmann::json::parse(text), m));
    return m.redraw_log;
}

RedrawLogEntry PartialEntry() {
    RedrawLogEntry e;
    e.enabled = true;
    e.partial = true;
    e.reason = "partial";
    e.boxes = {{10, 20, 30, 40}, {100, 0, 5, 5}};
    e.area_px = 1225;
    e.canvas_px = 12250;
    e.draw_ms = 1.234;
    e.page = "home";
    e.tick = 4242;
    return e;
}
} // namespace

TEST_CASE("DSMod manifest: redraw_log parses 0/1/2, defaults to 0",
          "[dsmod][runtime26][redraw_log]") {
    REQUIRE(ParsedLevel(R"({"pages":[]})") == 0);
    REQUIRE(ParsedLevel(R"({"redraw_log":0,"pages":[]})") == 0);
    REQUIRE(ParsedLevel(R"({"redraw_log":1,"pages":[]})") == 1);
    REQUIRE(ParsedLevel(R"({"redraw_log":2,"pages":[]})") == 2);
}

TEST_CASE("DSMod manifest: redraw_log clamps and ignores non-numbers",
          "[dsmod][runtime26][redraw_log]") {
    REQUIRE(ParsedLevel(R"({"redraw_log":7,"pages":[]})") == RedrawLogMaxLevel);
    REQUIRE(ParsedLevel(R"({"redraw_log":-3,"pages":[]})") == 0);
    REQUIRE(ParsedLevel(R"({"redraw_log":"2","pages":[]})") == 0);
    REQUIRE(ParsedLevel(R"({"redraw_log":true,"pages":[]})") == 0);
    REQUIRE(ParsedLevel(R"({"redraw_log":null,"pages":[]})") == 0);
}

TEST_CASE("DSMod runtime version is at least 26", "[dsmod][runtime26][redraw_log]") {
    REQUIRE(DualScreenRuntimeVersion >= 26);
}

TEST_CASE("DSMod redraw log: the environment can only raise the level",
          "[dsmod][runtime26][redraw_log]") {
    REQUIRE(EffectiveRedrawLogLevel(0, nullptr) == 0);
    REQUIRE(EffectiveRedrawLogLevel(0, "") == 0);
    REQUIRE(EffectiveRedrawLogLevel(0, "1") == 1);
    REQUIRE(EffectiveRedrawLogLevel(0, "2") == 2);
    REQUIRE(EffectiveRedrawLogLevel(0, "0") == 0);
    REQUIRE(EffectiveRedrawLogLevel(0, "3") == 0);
    REQUIRE(EffectiveRedrawLogLevel(0, "12") == 0);
    REQUIRE(EffectiveRedrawLogLevel(2, "1") == 2);
    REQUIRE(EffectiveRedrawLogLevel(1, "2") == 2);
    REQUIRE(EffectiveRedrawLogLevel(9, nullptr) == RedrawLogMaxLevel);
}

TEST_CASE("DSMod redraw log: a partial frame line", "[dsmod][runtime26][redraw_log]") {
    REQUIRE(FormatRedrawLog(PartialEntry()) ==
            "DSMod redraw partial reason=partial rects=2 area=10.0% "
            "box=10,20,30,40;100,0,5,5 draw_ms=1.23 page=home tick=4242 via=tick");
}

TEST_CASE("DSMod redraw log: a full frame line, worker, merged and stale",
          "[dsmod][runtime26][redraw_log]") {
    RedrawLogEntry e;
    e.enabled = true;
    e.reason = "new-page";
    e.boxes = {{0, 0, 100, 50}};
    e.area_px = 5000;
    e.canvas_px = 5000;
    e.draw_ms = 12.5;
    e.page = "map";
    e.tick = 7;
    REQUIRE(FormatRedrawLog(e) == "DSMod redraw full reason=new-page rects=1 area=100.0% "
                                  "box=0,0,100,50 draw_ms=12.50 page=map tick=7 via=tick");
    e.worker = true;
    e.generation = 31;
    e.merged = 2;
    e.published = false;
    REQUIRE(FormatRedrawLog(e) ==
            "DSMod redraw full reason=new-page rects=1 area=100.0% box=0,0,100,50 "
            "draw_ms=12.50 page=map tick=7 via=worker gen=31 merged=2 stale=1");
}

TEST_CASE("DSMod redraw log: an empty box list and a zero canvas are safe",
          "[dsmod][runtime26][redraw_log]") {
    RedrawLogEntry e;
    e.reason = "x";
    REQUIRE(FormatRedrawLog(e) == "DSMod redraw full reason=x rects=0 area=0.0% box=- "
                                  "draw_ms=0.00 page= tick=0 via=tick");
    REQUIRE(RedrawAreaPercent(10, 0) == 0.0);
    REQUIRE(RedrawAreaPercent(50, 200) == 25.0);
}

TEST_CASE("DSMod redraw log: the 5 s summary", "[dsmod][runtime26][redraw_log]") {
    RedrawLogSummary s;
    REQUIRE(FormatRedrawSummary(s, 5.0) ==
            "DSMod redraw summary 5s: frames=0 partial=0.0% full=0.0% draw_ms avg=0.00 max=0.00 "
            "area avg=0.0% max=0.0%");
    RedrawLogEntry a = PartialEntry(); // 10%, 1.234 ms
    RedrawLogEntry b = a;
    b.partial = false;
    b.area_px = b.canvas_px; // 100%
    b.draw_ms = 3.0;
    s.Add(a);
    s.Add(b);
    REQUIRE(s.frames == 2);
    REQUIRE(s.partial_frames == 1);
    REQUIRE(FormatRedrawSummary(s, 5.2) ==
            "DSMod redraw summary 5s: frames=2 partial=50.0% full=50.0% draw_ms avg=2.12 max=3.00 "
            "area avg=55.0% max=100.0%");
    s.Reset();
    REQUIRE(s.frames == 0);
    REQUIRE(s.draw_ms_max == 0.0);
}

TEST_CASE("DSMod redraw log: the level-2 widget line", "[dsmod][runtime26][redraw_log]") {
    REQUIRE(FormatRedrawWidgetLog("home", 3, "hp", WidgetType::Bar, {1, 2, 3, 4}, "hash", 99) ==
            "DSMod redraw widget hp type=bar rect=1,2,3,4 dep=hash page=home tick=99");
    REQUIRE(FormatRedrawWidgetLog("home", 3, "", WidgetType::Label, {0, 0, 0, 0}, "repeat-row 2",
                                  5) ==
            "DSMod redraw widget home#3 type=label rect=0,0,0,0 dep=repeat-row 2 page=home "
            "tick=5");
    REQUIRE(std::string{RedrawWidgetTypeName(WidgetType::Map)} == "map");
}
