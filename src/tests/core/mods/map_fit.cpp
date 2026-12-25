// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_runtime.h"
#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
constexpr u32 Red = 0xFFFF0000u, Blue = 0xFF0000FFu, Black = 0xFF000000u;

std::shared_ptr<const Image> Solid(u32 argb, u32 w = 8, u32 h = 8) {
    auto img = std::make_shared<Image>();
    img->w = w;
    img->h = h;
    img->pixels.assign(static_cast<size_t>(w) * h, argb);
    return img;
}

/// Area "c": world (0,0)-(100,100) with a red picture; widget "m" 100x100 at the origin, fitted
/// (canvas x = world x, canvas y = 100 - world y). Two 10 px blue pins at "pin{i}.x/y".
struct FitMap {
    Manifest manifest;
    Page page;
    std::map<std::string, std::shared_ptr<const Image>> pics{{"img.red", Solid(Red)},
                                                             {"img.blue", Solid(Blue)}};
    FitMap() {
        manifest.background = Black;
        MapArea area;
        area.min_x = 0.0f;
        area.max_x = 100.0f;
        area.min_y = 0.0f;
        area.max_y = 100.0f;
        area.image = "img.red";
        DynamicMarkerDef dm;
        dm.group = "pins";
        dm.count = 2;
        dm.x = "pin{i}.x";
        dm.y = "pin{i}.y";
        dm.icon_src_bind = "pin{i}.img";
        dm.size = 10;
        area.dynamic_markers.push_back(dm);
        manifest.map_areas.emplace("c", area);
        Widget w;
        w.type = WidgetType::Map;
        w.id = "m";
        w.area = "c";
        w.rect = {0, 0, 100, 100};
        w.area_label = false;
        w.map_extras = std::make_shared<MapWidgetExtras>();
        page.id = "p";
        page.widgets.push_back(w);
    }
    Widget& widget() {
        return page.widgets[0];
    }
    void SetExtras(const std::function<void(MapWidgetExtras&)>& edit) {
        auto extras = std::make_shared<MapWidgetExtras>(*widget().map_extras);
        edit(*extras);
        widget().map_extras = extras;
    }
    ImageProvider Images() const {
        return [this](const std::string& key) -> std::shared_ptr<const Image> {
            const auto it = pics.find(key);
            return it != pics.end() ? it->second : nullptr;
        };
    }
    Canvas Draw(const StateSnapshot& s, MapDrawRecords* records = nullptr,
                const ViewState& views = {}) const {
        Canvas canvas;
        canvas.Resize(100, 100);
        canvas.Clear(Black);
        RenderPage(canvas, manifest, page, s, Images(), views, nullptr, {}, {}, nullptr, nullptr,
                   {}, records);
        return canvas;
    }
};

u32 Px(const Canvas& c, s32 x, s32 y) {
    return c.Pixels()[static_cast<size_t>(y) * c.Width() + static_cast<size_t>(x)];
}

StateSnapshot EdgePins() {
    StateSnapshot s;
    s.ints["pin0.x"] = 2;
    s.ints["pin0.y"] = 50;
    s.texts["pin0.img"] = "img.blue";
    s.ints["pin1.x"] = -20;
    s.ints["pin1.y"] = 30;
    s.texts["pin1.img"] = "img.blue";
    return s;
}
}

TEST_CASE("DSMod map marker_inset: optional key", "[dsmod][map][map-fit]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[
      {"type":"map","rect":[0,0,100,100],"marker_inset":6},
      {"type":"map","rect":[0,0,100,100],"marker_hit_px":40},
      {"type":"map","rect":[0,0,100,100],"marker_inset":-3}]}]})");
    Manifest manifest;
    REQUIRE(ParseDualScreenManifest(json, manifest));
    const auto& widgets = manifest.pages[0].widgets;
    REQUIRE(widgets[0].map_extras != nullptr);
    REQUIRE(widgets[0].map_extras->marker_inset == 6);
    REQUIRE(widgets[1].map_extras->marker_inset == 0);
    REQUIRE(widgets[2].map_extras->marker_inset == 0);
}

TEST_CASE("DSMod map marker_inset: an edge marker is drawn and hit inside the widget",
          "[dsmod][map][map-fit]") {
    FitMap map;
    const StateSnapshot s = EdgePins();
    {
        MapDrawRecords records;
        const auto c = map.Draw(s, &records);
        REQUIRE(Px(c, 0, 50) == Blue);
        REQUIRE(Px(c, 6, 50) == Blue);
        REQUIRE(Px(c, 8, 50) == Red);
        REQUIRE(records.size() == 1);
        REQUIRE(records[0].hits.size() == 1);
        REQUIRE(records[0].hits[0].sx == Catch::Approx(2.0f).margin(0.01));
    }
    map.SetExtras([](MapWidgetExtras& e) { e.marker_inset = 4; });
    MapDrawRecords records;
    const auto c = map.Draw(s, &records);
    REQUIRE(Px(c, 3, 50) == Red);
    REQUIRE(Px(c, 4, 50) == Blue);
    REQUIRE(Px(c, 13, 50) == Blue);
    REQUIRE(Px(c, 14, 50) == Red);
    REQUIRE(Px(c, 4, 70) == Red);
    REQUIRE(records.size() == 1);
    REQUIRE(records[0].hits.size() == 1);
    REQUIRE(records[0].hits[0].sx == Catch::Approx(9.0f).margin(0.01));
    REQUIRE(records[0].hits[0].sy == Catch::Approx(50.0f).margin(0.01));
}

TEST_CASE("DSMod map view_top_inset: optional key", "[dsmod][map][map-fit]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[
      {"type":"map","rect":[0,0,100,100],"view_top_inset":40},
      {"type":"map","rect":[0,0,100,100],"marker_inset":2}]}]})");
    Manifest manifest;
    REQUIRE(ParseDualScreenManifest(json, manifest));
    const auto& widgets = manifest.pages[0].widgets;
    REQUIRE(widgets[0].map_extras != nullptr);
    REQUIRE(widgets[0].map_extras->view_top_inset == 40);
    REQUIRE(widgets[1].map_extras->view_top_inset == 0);
}

TEST_CASE("DSMod map view_top_inset: a clamped zoomed view can bring the top edge below a band",
          "[dsmod][map][map-fit]") {
    FitMap map;
    map.manifest.map_areas.at("c").clamp_view = true;
    auto& w = map.widget();
    w.pan_zoom = true;
    w.max_zoom = 8.0f;
    StateSnapshot s;
    ViewState views;
    views["m"].zoom = 2.0f;
    views["m"].pan_y = -1000.0f;
    {
        const auto c = map.Draw(s, nullptr, views);
        REQUIRE(Px(c, 50, 0) == Red);
        REQUIRE(Px(c, 50, 99) == Red);
    }
    map.SetExtras([](MapWidgetExtras& e) { e.view_top_inset = 20; });
    auto c = map.Draw(s, nullptr, views);
    REQUIRE(Px(c, 50, 19) != Red);
    REQUIRE(Px(c, 50, 20) == Red);
    REQUIRE(Px(c, 50, 99) == Red);
    views["m"].pan_y = 1000.0f;
    c = map.Draw(s, nullptr, views);
    REQUIRE(Px(c, 50, 0) == Red);
    REQUIRE(Px(c, 50, 99) == Red);
    map.SetExtras([](MapWidgetExtras& e) { e.view_top_inset = 1000; });
    views["m"].pan_y = -1000.0f;
    c = map.Draw(s, nullptr, views);
    REQUIRE(Px(c, 50, 49) != Red);
    REQUIRE(Px(c, 50, 50) == Red);
    map.SetExtras([](MapWidgetExtras& e) { e.view_top_inset = 20; });
    views["m"].zoom = 1.0f;
    views["m"].pan_y = 0.0f;
    c = map.Draw(s, nullptr, views);
    REQUIRE(Px(c, 50, 0) == Red);
    views["m"].pan_y = -1000.0f;
    c = map.Draw(s, nullptr, views);
    REQUIRE(Px(c, 50, 19) != Red);
    REQUIRE(Px(c, 50, 20) == Red);
}
