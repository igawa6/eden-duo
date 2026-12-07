// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27 text scale: a Label, Value or Button caption takes "scale_bind" (x1000, clamped
// 0..16x) and "pivot" (px from the rect's top-left). Zoom 1 is today's draw; any other zoom scales
// the glyph rects about the pivot (default: the middle of the drawn text) and the dirty box with it.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_runtime.h"
#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
constexpr u32 Black = 0xFF000000u;
constexpr u32 White = 0xFFFFFFFFu;
constexpr s32 CanvasW = 240;
constexpr s32 CanvasH = 120;

Canvas Draw(const Widget& widget, const StateSnapshot& snapshot) {
    Canvas canvas;
    canvas.Resize(CanvasW, CanvasH);
    Manifest manifest;
    manifest.background = Black;
    Page page;
    page.widgets.push_back(widget);
    REQUIRE(RenderPage(canvas, manifest, page, snapshot));
    return canvas;
}

Canvas Blank() {
    Canvas canvas;
    canvas.Resize(CanvasW, CanvasH);
    Manifest manifest;
    manifest.background = Black;
    REQUIRE(RenderPage(canvas, manifest, Page{}, StateSnapshot{}));
    return canvas;
}

/// Bounding box {x0, y0, x1, y1} (x1/y1 exclusive) of every pixel that differs from the blank page.
std::array<s32, 4> Ink(const Canvas& canvas) {
    const Canvas blank = Blank();
    std::array<s32, 4> box{CanvasW, CanvasH, 0, 0};
    for (s32 y = 0; y < CanvasH; ++y) {
        for (s32 x = 0; x < CanvasW; ++x) {
            const size_t i = static_cast<size_t>(y) * CanvasW + static_cast<size_t>(x);
            if (canvas.Pixels()[i] != blank.Pixels()[i]) {
                box = {std::min(box[0], x), std::min(box[1], y), std::max(box[2], x + 1),
                       std::max(box[3], y + 1)};
            }
        }
    }
    return box;
}

Widget LabelWidget() {
    Widget w;
    w.type = WidgetType::Label;
    w.rect = {90, 50, 0, 0};
    w.text = "8888";
    w.text_scale = 3;
    w.color = White;
    w.scale_bind = "zoom";
    return w;
}

Widget ValueWidget() {
    Widget w;
    w.type = WidgetType::Value;
    w.rect = {90, 50, 0, 0};
    w.bind = "num";
    w.suffix = "%";
    w.text_scale = 3;
    w.color = White;
    w.scale_bind = "zoom";
    return w;
}

Widget ButtonWidget() {
    Widget w;
    w.type = WidgetType::Button;
    w.rect = {80, 40, 80, 30};
    w.text = "OK";
    w.text_scale = 3;
    w.color = White;
    w.scale_bind = "zoom";
    return w;
}

StateSnapshot Snap(s64 zoom_milli) {
    StateSnapshot s;
    s.ints["zoom"] = zoom_milli;
    s.ints["num"] = 4567;
    return s;
}

double Mid(s32 a, s32 b) {
    return (static_cast<double>(a) + b) / 2.0;
}

float Zoom(const Widget& w, s64 milli) {
    const StateSnapshot s = Snap(milli);
    return WidgetTextZoom(w, &s);
}
} // namespace

TEST_CASE("DSMod runtime 27: text scale keys parse on label, value and button",
          "[dsmod][runtime27][textscale]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"pages":[{"id":"p","widgets":[
        {"type":"label","text":"A","rect":[0,0,40,10],"scale_bind":"z","pivot":[4,5]},
        {"type":"value","bind":"v","rect":[0,0,40,10],"scale_bind":"z"},
        {"type":"button","text":"B","rect":[0,0,40,10],"scale_bind":"z_{i}","pivot":[1,2],
         "repeat":2},
        {"type":"label","text":"C","rect":[0,0,40,10]}]}]})");
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    const auto& ws = m.pages[0].widgets;
    REQUIRE(ws.size() == 4);
    REQUIRE(ws[0].scale_bind == "z");
    REQUIRE(ws[0].has_pivot);
    REQUIRE(ws[0].pivot == std::array<float, 2>{4.0f, 5.0f});
    REQUIRE(ws[1].scale_bind == "z");
    REQUIRE_FALSE(ws[1].has_pivot);
    REQUIRE(ws[2].scale_bind == "z_{i}");
    REQUIRE(ws[2].has_pivot);
    REQUIRE(ws[3].scale_bind.empty());
    REQUIRE(DualScreenRuntimeVersion >= 27);
}

TEST_CASE("DSMod runtime 27: the zoom is x1000, clamped 0..16, 1 when absent",
          "[dsmod][runtime27][textscale]") {
    const Widget w = LabelWidget();
    REQUIRE(Zoom(w, 1500) == 1.5f);
    REQUIRE(Zoom(w, 1000) == 1.0f);
    REQUIRE(Zoom(w, 99000) == 16.0f);
    REQUIRE(Zoom(w, -300) == 0.0f);
    REQUIRE(Zoom(w, 0) == 0.0f);
    const StateSnapshot empty;
    REQUIRE(WidgetTextZoom(w, &empty) == 1.0f); // not published
    REQUIRE(WidgetTextZoom(w, nullptr) == 1.0f);
    Widget plain = w;
    plain.scale_bind.clear();
    REQUIRE(Zoom(plain, 1500) == 1.0f);
    // An image's scale_bind is its own (WidgetImageTransform), not a text zoom.
    Widget image;
    image.type = WidgetType::Image;
    image.scale_bind = "zoom";
    REQUIRE(Zoom(image, 1500) == 1.0f);
}

TEST_CASE("DSMod runtime 27: zoom 1 renders exactly like no scale_bind",
          "[dsmod][runtime27][textscale]") {
    for (const Widget& base : {LabelWidget(), ValueWidget(), ButtonWidget()}) {
        Widget plain = base;
        plain.scale_bind.clear();
        const Canvas expected = Draw(plain, Snap(1500));
        REQUIRE(Ink(expected)[2] > 0); // it did draw something
        REQUIRE(Draw(base, Snap(1000)).Pixels() == expected.Pixels());
        // Not published: also the plain draw.
        REQUIRE(Draw(base, StateSnapshot{}).Pixels() == Draw(plain, StateSnapshot{}).Pixels());
    }
    // Outline at zoom 1 is untouched too.
    Widget outlined = LabelWidget();
    outlined.text_outline_px = 1;
    Widget outlined_plain = outlined;
    outlined_plain.scale_bind.clear();
    REQUIRE(Draw(outlined, Snap(1000)).Pixels() == Draw(outlined_plain, Snap(1000)).Pixels());
}

TEST_CASE("DSMod runtime 27: zoom 0 draws no text", "[dsmod][runtime27][textscale]") {
    for (const Widget& w : {LabelWidget(), ValueWidget()}) {
        const Canvas c = Draw(w, Snap(0));
        REQUIRE(Ink(c)[2] == 0);
    }
    // A Button keeps its frame; only the caption goes.
    Widget frame_only = ButtonWidget();
    frame_only.text.clear();
    REQUIRE(Draw(ButtonWidget(), Snap(0)).Pixels() == Draw(frame_only, Snap(1000)).Pixels());
}

TEST_CASE("DSMod runtime 27: 1500 grows the ink 1.5x about the default pivot",
          "[dsmod][runtime27][textscale]") {
    for (const Widget& w : {LabelWidget(), ValueWidget()}) {
        const auto one = Ink(Draw(w, Snap(1000)));
        const auto big = Ink(Draw(w, Snap(1500)));
        const double w1 = one[2] - one[0], h1 = one[3] - one[1];
        const double w2 = big[2] - big[0], h2 = big[3] - big[1];
        REQUIRE(w2 / w1 > 1.4);
        REQUIRE(w2 / w1 < 1.6);
        REQUIRE(h2 / h1 > 1.4);
        REQUIRE(h2 / h1 < 1.6);
        // Centred on the same point (the text's middle) to within a pixel or two.
        REQUIRE(std::abs(Mid(big[0], big[2]) - Mid(one[0], one[2])) <= 2.5);
        REQUIRE(std::abs(Mid(big[1], big[3]) - Mid(one[1], one[3])) <= 2.5);
    }
}

TEST_CASE("DSMod runtime 27: 1500 grows the ink 1.5x about an explicit pivot",
          "[dsmod][runtime27][textscale]") {
    for (Widget w : {LabelWidget(), ValueWidget()}) {
        w.has_pivot = true;
        w.pivot = {0.0f, 0.0f}; // the rect's top-left corner: (90, 50)
        const double px = w.rect[0], py = w.rect[1];
        const auto one = Ink(Draw(w, Snap(1000)));
        const auto big = Ink(Draw(w, Snap(1500)));
        REQUIRE(std::abs(big[0] - (px + (one[0] - px) * 1.5)) <= 2.5);
        REQUIRE(std::abs(big[1] - (py + (one[1] - py) * 1.5)) <= 2.5);
        REQUIRE(std::abs(big[2] - (px + (one[2] - px) * 1.5)) <= 2.5);
        REQUIRE(std::abs(big[3] - (py + (one[3] - py) * 1.5)) <= 2.5);
        // A pivot inside the text keeps that point fixed: the text's middle stays put.
        w.pivot = {static_cast<float>(Mid(one[0], one[2]) - w.rect[0]),
                   static_cast<float>(Mid(one[1], one[3]) - w.rect[1])};
        const auto mid = Ink(Draw(w, Snap(1500)));
        REQUIRE(std::abs(Mid(mid[0], mid[2]) - Mid(one[0], one[2])) <= 2.5);
        REQUIRE(std::abs(Mid(mid[1], mid[3]) - Mid(one[1], one[3])) <= 2.5);
    }
}

TEST_CASE("DSMod runtime 27: the dirty bound at 1500 holds every changed pixel",
          "[dsmod][runtime27][textscale]") {
    Widget pivoted = LabelWidget();
    pivoted.has_pivot = true;
    pivoted.pivot = {-12.0f, 7.0f};
    Widget outlined = LabelWidget();
    outlined.text_outline_px = 2;
    Widget aligned = ValueWidget();
    aligned.align = 2;
    aligned.rect = {170, 50, 0, 0};
    Widget centred = LabelWidget();
    centred.align = 1;
    centred.rect = {120, 50, 0, 0};
    const Manifest manifest;
    for (const Widget& w :
         {LabelWidget(), ValueWidget(), ButtonWidget(), pivoted, outlined, aligned, centred}) {
        for (const s64 milli : {1500, 2500, 4000}) {
            const StateSnapshot snapshot = Snap(milli);
            const auto ink = Ink(Draw(w, snapshot));
            REQUIRE(ink[2] > ink[0]);
            auto bound = WidgetPaintBounds(w, w.rect[0], w.rect[1], w.rect[2], w.rect[3],
                                                 snapshot, manifest, nullptr, CanvasW, CanvasH);
            REQUIRE(bound[2] > 0);
            // The redraw's box is the widget's own rect joined with this bound
            // (WidgetEffectiveRect): a Button's frame lies in its rect, outside the text bound.
            if (w.rect[2] > 0 && w.rect[3] > 0) {
                const s32 x0 = std::min(bound[0], w.rect[0]), y0 = std::min(bound[1], w.rect[1]);
                const s32 x1 = std::max(bound[0] + bound[2], w.rect[0] + w.rect[2]);
                const s32 y1 = std::max(bound[1] + bound[3], w.rect[1] + w.rect[3]);
                bound = {x0, y0, x1 - x0, y1 - y0};
            }
            REQUIRE(ink[0] >= std::max(0, bound[0]));
            REQUIRE(ink[1] >= std::max(0, bound[1]));
            REQUIRE(ink[2] <= std::min(CanvasW, bound[0] + bound[2]));
            REQUIRE(ink[3] <= std::min(CanvasH, bound[1] + bound[3]));
        }
    }
    // Zoom 1 and below leave the bound as it was.
    const Widget w = LabelWidget();
    Widget plain = w;
    plain.scale_bind.clear();
    const StateSnapshot one = Snap(1000);
    const auto base = WidgetPaintBounds(plain, 90, 50, 0, 0, one, manifest, nullptr, CanvasW, CanvasH);
    REQUIRE(WidgetPaintBounds(w, 90, 50, 0, 0, one, manifest, nullptr, CanvasW, CanvasH) == base);
    const StateSnapshot half = Snap(500);
    REQUIRE(WidgetPaintBounds(w, 90, 50, 0, 0, half, manifest, nullptr, CanvasW, CanvasH) == base);
}

TEST_CASE("DSMod runtime 27: zoom never rewrites the widget rect (taps keep it)",
          "[dsmod][runtime27][textscale]") {
    const Widget w = ButtonWidget();
    Page page;
    page.widgets.push_back(w);
    const auto expanded = ExpandWidgets(page, Snap(3000));
    REQUIRE(expanded.size() == 1);
    REQUIRE(expanded[0].rect == w.rect);
}
