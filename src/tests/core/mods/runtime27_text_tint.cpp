// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27: text colour bind and map tint. Label / Value / Button "tint", "tint_bind" and
// "tint_colors" replace `color` as the text colour (colour markup spans still win), "tint_blend"
// blends a fractional bound value between neighbouring tint_colors per channel (alpha included),
// and a Map's tint multiplies only its base picture (markers, labels, pins, overlays stay as
// drawn). No tint keys: every draw is byte-identical to runtime 25.
#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <string>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_runtime.h"
#include "core/mods/mod_ui.h"

using namespace Core::Mods;
using GpuQuad = VideoCore::DSMod::AuxRouting::Quad;

namespace {
constexpr u32 Red = 0xFFFF0000u, Green = 0xFF00FF00u, Blue = 0xFF0000FFu, White = 0xFFFFFFFFu;
constexpr u32 Black = 0xFF000000u;

u32 Px(const Canvas& c, s32 x, s32 y) {
    return c.Pixels()[static_cast<size_t>(y) * c.Width() + static_cast<size_t>(x)];
}

/// Every distinct pixel colour on the canvas.
std::set<u32> Colours(const Canvas& c) {
    return {c.Pixels().begin(), c.Pixels().end()};
}

Canvas Render(const Widget& widget, const StateSnapshot& snapshot = {}) {
    Canvas canvas;
    canvas.Resize(120, 40);
    Manifest manifest;
    manifest.background = Black;
    Page page;
    page.id = "p";
    page.widgets.push_back(widget);
    REQUIRE(RenderPage(canvas, manifest, page, snapshot));
    return canvas;
}

Widget TextWidget(WidgetType type) {
    Widget w;
    w.type = type;
    w.rect = {2, 2, 0, 0};
    w.text = type == WidgetType::Value ? "" : "88";
    w.text_scale = 2;
    w.color = White;
    w.align = 0;
    if (type == WidgetType::Button) {
        w.rect = {2, 2, 60, 30};
        w.bg = Black;
        w.border = 1;
        w.align = 1;
        w.text = "88";
    }
    return w;
}

std::shared_ptr<const Image> Solid(u32 argb) {
    auto img = std::make_shared<Image>();
    img->w = 8;
    img->h = 8;
    img->pixels.assign(64, argb);
    return img;
}

/// Area "a": world (0,0)-(100,100), a white picture; widget "m" 100x100 at the origin (canvas
/// y = 100 - world y). One white pin (a dynamic marker) at world (20,50) = canvas (20,50).
struct TintMap {
    Manifest manifest;
    Page page;
    std::shared_ptr<const Image> white = Solid(White);
    TintMap() {
        manifest.background = Black;
        MapArea area;
        area.min_x = 0.0f;
        area.max_x = 100.0f;
        area.min_y = 0.0f;
        area.max_y = 100.0f;
        area.image = "img.white";
        DynamicMarkerDef dm;
        dm.group = "pins";
        dm.count = 1;
        dm.x = "pin{i}.x";
        dm.y = "pin{i}.y";
        dm.icon_src_bind = "pin{i}.img";
        dm.size = 10;
        area.dynamic_markers.push_back(dm);
        manifest.map_areas.emplace("a", area);
        Widget w;
        w.type = WidgetType::Map;
        w.id = "m";
        w.area = "a";
        w.rect = {0, 0, 100, 100};
        w.area_label = false;
        w.map_extras = std::make_shared<MapWidgetExtras>();
        page.id = "p";
        page.widgets.push_back(w);
    }
    Canvas Draw(const StateSnapshot& base) const {
        StateSnapshot s = base;
        s.ints["pin0.x"] = 20;
        s.ints["pin0.y"] = 50;
        s.texts["pin0.img"] = "img.white";
        Canvas canvas;
        canvas.Resize(100, 100);
        canvas.Clear(Black);
        ViewState views;
        views["m"].zoom = 1.0f;
        const auto pic = white;
        const ImageProvider images = [pic](const std::string&) { return pic; };
        REQUIRE(RenderPage(canvas, manifest, page, s, images, views));
        return canvas;
    }
    /// The same draw on the GPU path: the base picture's slot-0 quad.
    GpuQuad DrawGpu(const StateSnapshot& base) const {
        StateSnapshot s = base;
        s.ints["pin0.x"] = 20;
        s.ints["pin0.y"] = 50;
        s.texts["pin0.img"] = "img.white";
        Canvas canvas;
        canvas.Resize(100, 100);
        canvas.Clear(Black);
        ViewState views;
        views["m"].zoom = 1.0f;
        const auto pic = white;
        const ImageProvider images = [pic](const std::string&) { return pic; };
        AuxDrawList draw_list;
        REQUIRE(RenderPage(canvas, manifest, page, s, images, views, nullptr, {}, {}, &draw_list));
        REQUIRE(draw_list.active);
        const auto quad = std::ranges::find_if(
            draw_list.quads, [](const auto& q) { return !q.solid && q.slot == 0; });
        REQUIRE(quad != draw_list.quads.end());
        REQUIRE(quad->map_fade);
        return *quad;
    }
};

/// The colour a quad's vertex tint multiplies a white texel to (as vulkan_dsmod_quad.frag and
/// vulkan_dsmod_map_fade.frag do: rgb *= tint, a *= alpha).
u32 QuadTint(const GpuQuad& q) {
    const auto ch = [](float v) { return static_cast<u32>(std::lround(v * 255.0f)); };
    return (ch(q.a) << 24) | (ch(q.r) << 16) | (ch(q.g) << 8) | ch(q.b);
}
} // namespace

TEST_CASE("DSMod runtime 27: version", "[dsmod][runtime27][text-tint]") {
    REQUIRE(DualScreenRuntimeVersion >= 27);
}

TEST_CASE("DSMod runtime 27: tint keys parse on Label, Value, Button and Map",
          "[dsmod][runtime27][text-tint]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[
        {"type":"label","text":"a","rect":[0,0,10,10],"tint":"#FFFF0000","tint_bind":"t",
         "tint_colors":["#FF00FF00","#FF0000FF"],"tint_blend":true},
        {"type":"value","bind":"v","rect":[0,0,10,10],"tint_bind":"t","tint_colors":["#FF00FF00"]},
        {"type":"button","text":"b","rect":[0,0,10,10],"tint":"#FF0000FF"},
        {"type":"map","rect":[0,0,10,10],"tint_bind":"t","tint_colors":["#FFFF0000"],
         "tint_blend":true},
        {"type":"label","text":"plain","rect":[0,0,10,10]}]}]})");
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    const auto& w = m.pages[0].widgets;
    REQUIRE(w[0].has_tint);
    REQUIRE(w[0].tint == Red);
    REQUIRE(w[0].tint_bind == "t");
    REQUIRE(w[0].tint_colors == std::vector<u32>{Green, Blue});
    REQUIRE(w[0].tint_blend);
    REQUIRE(w[1].tint_colors.size() == 1);
    REQUIRE_FALSE(w[1].tint_blend);
    REQUIRE(w[2].has_tint);
    REQUIRE(w[2].tint == Blue);
    REQUIRE(w[3].tint_bind == "t");
    REQUIRE(w[3].tint_blend);
    REQUIRE_FALSE(w[4].has_tint);
    REQUIRE(w[4].tint_colors.empty());
    REQUIRE_FALSE(w[4].tint_blend);
}

TEST_CASE("DSMod runtime 27: no tint keys draws the widget's own colour, as before",
          "[dsmod][runtime27][text-tint]") {
    // A label with no tint keys is the plain DrawTextAligned in `color` (runtime 25).
    Widget label = TextWidget(WidgetType::Label);
    label.color = Red;
    Canvas expected;
    expected.Resize(120, 40);
    expected.Clear(Black);
    expected.DrawTextAligned(2, 2, label.text, label.text_scale, Red, 0);
    const Canvas drawn = Render(label);
    REQUIRE(drawn.Pixels() == expected.Pixels());
    REQUIRE(Colours(drawn) == std::set<u32>{Black, Red});

    // tint_colors without a tint_bind, and a tint_bind without tint_colors, change nothing.
    Widget only_colors = label;
    only_colors.tint_colors = {Green, Blue};
    REQUIRE(Render(only_colors).Pixels() == expected.Pixels());
    Widget only_bind = label;
    only_bind.tint_bind = "t";
    StateSnapshot s;
    s.ints["t"] = 1;
    REQUIRE(Render(only_bind, s).Pixels() == expected.Pixels());
}

TEST_CASE("DSMod runtime 27: tint_bind selects the text colour on Label, Value and Button",
          "[dsmod][runtime27][text-tint]") {
    for (const WidgetType type : {WidgetType::Label, WidgetType::Value, WidgetType::Button}) {
        Widget w = TextWidget(type);
        w.tint_bind = "t";
        w.tint_colors = {Green, Blue};
        for (const s64 index : {0, 1}) {
            StateSnapshot s;
            s.ints["t"] = index;
            const u32 want = index == 0 ? Green : Blue;
            const u32 other = index == 0 ? Blue : Green;
            const auto colours = Colours(Render(w, s));
            INFO("type " << static_cast<int>(type) << " index " << index);
            REQUIRE(colours.count(want) == 1);
            REQUIRE(colours.count(other) == 0);
            REQUIRE(colours.count(White) == (type == WidgetType::Button ? 1u : 0u));
        }
        // The same glyphs as a widget whose plain `color` is that colour.
        Widget plain = TextWidget(type);
        plain.color = Blue;
        if (type != WidgetType::Button) {
            StateSnapshot s;
            s.ints["t"] = 1;
            REQUIRE(Render(w, s).Pixels() == Render(plain, s).Pixels());
        }
    }
}

TEST_CASE("DSMod runtime 27: a Button's border keeps `color`, only the caption is tinted",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Button);
    w.color = White;
    w.tint = Red;
    w.has_tint = true;
    const Canvas c = Render(w);
    REQUIRE(Px(c, 2, 2) == White); // the frame's corner
    REQUIRE(Colours(c).count(Red) == 1);
}

TEST_CASE("DSMod runtime 27: an unresolved or out-of-range tint_bind falls back to tint, then color",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Label);
    w.color = White;
    w.tint_bind = "t";
    w.tint_colors = {Green, Blue};
    StateSnapshot s;
    // No value at all.
    REQUIRE(WidgetTint(w, s, w.color) == White);
    s.ints["t"] = 2; // past the end
    REQUIRE(WidgetTint(w, s, w.color) == White);
    s.ints["t"] = -1;
    REQUIRE(WidgetTint(w, s, w.color) == White);
    REQUIRE(Colours(Render(w, s)) == std::set<u32>{Black, White});
    // With a plain `tint`, that is the fallback instead.
    w.tint = Red;
    w.has_tint = true;
    s.ints["t"] = 7;
    REQUIRE(WidgetTint(w, s, w.color) == Red);
    REQUIRE(Colours(Render(w, s)) == std::set<u32>{Black, Red});
    // In range wins over `tint`.
    s.ints["t"] = 0;
    REQUIRE(WidgetTint(w, s, w.color) == Green);
}

TEST_CASE("DSMod runtime 27: tint_blend mixes neighbouring colours per channel, alpha too",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Label);
    w.tint_bind = "t";
    w.tint_colors = {0x00102030u, 0xFE305070u, 0xFF000000u};
    w.tint_blend = true;
    StateSnapshot s;

    s.floats["t"] = 0.0;
    REQUIRE(WidgetTint(w, s, White) == 0x00102030u);
    s.floats["t"] = 0.5;
    // alpha 0x00 -> 0xFE = 0x7F; red 0x10 -> 0x30 = 0x20; green 0x20 -> 0x50 = 0x38; blue
    // 0x30 -> 0x70 = 0x50.
    REQUIRE(WidgetTint(w, s, White) == 0x7F203850u);
    s.floats["t"] = 1.0;
    REQUIRE(WidgetTint(w, s, White) == 0xFE305070u);
    // The last colour has no neighbour above it: held, not blended past the end.
    s.floats["t"] = 2.0;
    REQUIRE(WidgetTint(w, s, White) == 0xFF000000u);
    s.floats["t"] = 2.5;
    REQUIRE(WidgetTint(w, s, White) == 0xFF000000u);
    // An overshoot of up to 1 beyond either end (an eased bind) clamps to the end colour.
    s.floats["t"] = -0.1;
    REQUIRE(WidgetTint(w, s, White) == 0x00102030u);
    s.floats["t"] = -1.0;
    REQUIRE(WidgetTint(w, s, White) == 0x00102030u);
    s.floats["t"] = 2.1;
    REQUIRE(WidgetTint(w, s, White) == 0xFF000000u);
    s.floats["t"] = 3.0;
    REQUIRE(WidgetTint(w, s, White) == 0xFF000000u);
    // More than 1 beyond either end: the fallback.
    s.floats["t"] = 3.1;
    REQUIRE(WidgetTint(w, s, White) == White);
    s.floats["t"] = -1.1;
    REQUIRE(WidgetTint(w, s, White) == White);
    // Without tint_blend the same overshoot still falls back.
    w.tint_blend = false;
    s.floats["t"] = -0.1;
    REQUIRE(WidgetTint(w, s, White) == White);
    s.floats["t"] = 2.1;
    REQUIRE(WidgetTint(w, s, White) == 0xFF000000u);
    s.floats["t"] = 3.0;
    REQUIRE(WidgetTint(w, s, White) == White);
    w.tint_blend = true;

    // The float form is read before an integer of the same name (a whole-number int alone
    // still selects its colour).
    s.floats.clear();
    s.ints["t"] = 1;
    REQUIRE(WidgetTint(w, s, White) == 0xFE305070u);
    s.floats["t"] = 0.5;
    REQUIRE(WidgetTint(w, s, White) == 0x7F203850u);

    // Drawn: the opaque mid colour of the two bound colours.
    Widget d = TextWidget(WidgetType::Value);
    d.tint_bind = "t";
    d.tint_colors = {0xFF000000u, 0xFF804020u};
    d.tint_blend = true;
    StateSnapshot ds;
    ds.floats["t"] = 0.5;
    const auto colours = Colours(Render(d, ds));
    REQUIRE(colours.count(0xFF402010u) == 1);
    REQUIRE(colours.count(White) == 0);
}

TEST_CASE("DSMod runtime 27: without tint_blend a fractional value picks the truncated index",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Label);
    w.tint_bind = "t";
    w.tint_colors = {Red, Green, Blue};
    StateSnapshot s;
    s.floats["t"] = 1.7;
    REQUIRE(WidgetTint(w, s, White) == Green);
    REQUIRE(Colours(Render(w, s)) == std::set<u32>{Black, Green});
    s.floats["t"] = 0.99;
    REQUIRE(WidgetTint(w, s, White) == Red);
    // With the flag the same value blends instead.
    w.tint_blend = true;
    s.floats["t"] = 1.7;
    REQUIRE(WidgetTint(w, s, White) != Green);
}

TEST_CASE("DSMod runtime 27: colour markup spans override the tint",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Label);
    w.text = "8{c:#FF0000FF}8{/c}";
    w.color_markup = true;
    w.tint = Green;
    w.has_tint = true;
    const Canvas tinted = Render(w);
    Widget plain = w;
    plain.has_tint = false;
    plain.color = Green;
    // Same picture as colouring the text green by `color`: the span still wins, the rest is tinted.
    REQUIRE(tinted.Pixels() == Render(plain).Pixels());
    REQUIRE(Colours(tinted) == std::set<u32>{Black, Green, Blue});
}

TEST_CASE("DSMod runtime 27: an outline_copy widget that declares a tint draws in the tint",
          "[dsmod][runtime27][text-tint]") {
    Widget w = TextWidget(WidgetType::Label);
    w.outline_copy = true;
    w.color = Blue;
    Widget tinted = w;
    tinted.tint = Red;
    tinted.has_tint = true;
    Widget as_color = w;
    as_color.color = Red;
    REQUIRE(Render(tinted).Pixels() == Render(as_color).Pixels());
    // No tint keys: its own colour, untouched.
    REQUIRE(Colours(Render(w)).count(Blue) == 1);
}

TEST_CASE("DSMod runtime 27: a Map's tint multiplies the base picture, not the markers",
          "[dsmod][runtime27][text-tint][map]") {
    TintMap map;
    // No tint: the white picture, the white pin on it.
    {
        const Canvas c = map.Draw({});
        REQUIRE(Px(c, 80, 80) == White);
        REQUIRE(Px(c, 20, 50) == White);
    }
    // A plain tint: the picture turns red, the pin (white) keeps its own colour.
    map.page.widgets[0].tint = Red;
    map.page.widgets[0].has_tint = true;
    {
        const Canvas c = map.Draw({});
        REQUIRE(Px(c, 80, 80) == Red);
        REQUIRE(Px(c, 5, 5) == Red);
        REQUIRE(Px(c, 20, 50) == White);
        REQUIRE(Px(c, 22, 52) == White);
    }
    // A bound tint selects by value.
    map.page.widgets[0].has_tint = false;
    map.page.widgets[0].tint_bind = "t";
    map.page.widgets[0].tint_colors = {Green, Blue};
    for (const s64 index : {0, 1}) {
        StateSnapshot s;
        s.ints["t"] = index;
        const Canvas c = map.Draw(s);
        REQUIRE(Px(c, 80, 80) == (index == 0 ? Green : Blue));
        REQUIRE(Px(c, 20, 50) == White);
    }
    // An unresolved bind leaves the picture untinted.
    REQUIRE(Px(map.Draw({}), 80, 80) == White);
    // tint_blend on a map blends the base colour.
    map.page.widgets[0].tint_colors = {0xFF000000u, 0xFF804020u};
    map.page.widgets[0].tint_blend = true;
    StateSnapshot s;
    s.floats["t"] = 0.5;
    const Canvas c = map.Draw(s);
    REQUIRE(Px(c, 80, 80) == 0xFF402010u);
    REQUIRE(Px(c, 20, 50) == White);
}

TEST_CASE("DSMod runtime 27: a Map's tint reaches the GPU path's vertex colour, as on the CPU",
          "[dsmod][runtime27][text-tint][map][gpu]") {
    TintMap map;
    // No tint: the map quad keeps its opaque white vertex colour.
    {
        const GpuQuad q = map.DrawGpu({});
        REQUIRE(q.a == 1.0f);
        REQUIRE(q.r == 1.0f);
        REQUIRE(q.g == 1.0f);
        REQUIRE(q.b == 1.0f);
    }
    // A plain tint: the quad's colour is the tint, the CPU paints the same colour.
    map.page.widgets[0].tint = Red;
    map.page.widgets[0].has_tint = true;
    {
        const GpuQuad q = map.DrawGpu({});
        REQUIRE(q.a == 1.0f);
        REQUIRE(q.r == 1.0f);
        REQUIRE(q.g == 0.0f);
        REQUIRE(q.b == 0.0f);
        REQUIRE(QuadTint(q) == Px(map.Draw({}), 80, 80));
    }
    // A translucent tint carries its alpha into the quad's alpha.
    map.page.widgets[0].tint = 0x80FFFFFFu;
    REQUIRE(QuadTint(map.DrawGpu({})) == 0x80FFFFFFu);
    // A bound tint selects by value on both paths.
    map.page.widgets[0].has_tint = false;
    map.page.widgets[0].tint_bind = "t";
    map.page.widgets[0].tint_colors = {Green, Blue};
    for (const s64 index : {0, 1}) {
        StateSnapshot s;
        s.ints["t"] = index;
        REQUIRE(QuadTint(map.DrawGpu(s)) == (index == 0 ? Green : Blue));
        REQUIRE(QuadTint(map.DrawGpu(s)) == Px(map.Draw(s), 80, 80));
    }
    // tint_blend: the blended colour on both paths.
    map.page.widgets[0].tint_colors = {0xFF000000u, 0xFF804020u};
    map.page.widgets[0].tint_blend = true;
    StateSnapshot s;
    s.floats["t"] = 0.5;
    REQUIRE(QuadTint(map.DrawGpu(s)) == 0xFF402010u);
    REQUIRE(QuadTint(map.DrawGpu(s)) == Px(map.Draw(s), 80, 80));
    // The package's map opacity scales the tinted quad's alpha and leaves its colour.
    map.manifest.map_style.opacity = 0.5f;
    const GpuQuad q = map.DrawGpu(s);
    REQUIRE(q.a == 0.5f);
    REQUIRE(QuadTint(q) == 0x80402010u);
}
