// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// An Image widget whose picture is entirely opaque hides the widgets under it: RenderPage skips
// them (ImageRegionOpaque, static_occluders). A skipped Image never asks for its picture, which is
// what these cases look at, next to the pixels. The lower widget is under 64 px high: too small to
// be an occluder itself, so only its own draw can ask for its picture.

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
constexpr u32 Red = 0xFFFF0000u;
constexpr u32 Blue = 0xFF0000FFu;
constexpr s32 CanvasSize = 300;

std::shared_ptr<Image> Solid(u32 color) {
    auto image = std::make_shared<Image>();
    image->w = 8;
    image->h = 8;
    image->pixels.assign(64, color);
    return image;
}

Widget Picture(const std::string& src, std::array<s32, 4> rect) {
    Widget w;
    w.type = WidgetType::Image;
    w.src = src;
    w.rect = rect;
    w.color = 0xFFFFFFFFu; // an Image's colour tints it: keep the picture exact
    return w;
}

struct Drawn {
    Canvas canvas;
    std::vector<std::string> keys;
    std::vector<ImageAsk> asks;

    bool Asked(const std::string& key) const {
        return std::ranges::find(keys, key) != keys.end();
    }
    u32 At(s32 x, s32 y) const {
        return canvas.Pixels()[static_cast<size_t>(y) * CanvasSize + static_cast<size_t>(x)];
    }
};

void Draw(Drawn& out, const Page& page,
          const std::map<std::string, std::shared_ptr<const Image>>& pictures,
          const StateSnapshot& snapshot = {}) {
    out.canvas.Resize(CanvasSize, CanvasSize);
    const ImageProvider provider = [&](const std::string& key) -> std::shared_ptr<const Image> {
        out.keys.push_back(key);
        out.asks.push_back(CurrentImageAsk());
        const auto it = pictures.find(key);
        return it != pictures.end() ? it->second : nullptr;
    };
    REQUIRE(RenderPage(out.canvas, Manifest{}, page, snapshot, provider));
}
} // namespace

TEST_CASE("DSMod image occlusion: a region is opaque when every texel of it is",
          "[dsmod][occlusion]") {
    const auto image = Solid(Red);
    image->pixels[3 * 8 + 5] = 0xFEFF0000u; // one texel at (5, 3), barely translucent

    REQUIRE_FALSE(ImageRegionOpaque(image, 0, 0, 8, 8));
    REQUIRE_FALSE(ImageRegionOpaque(image, 5, 3, 1, 1));
    REQUIRE(ImageRegionOpaque(image, 0, 0, 5, 8));
    REQUIRE(ImageRegionOpaque(image, 0, 4, 8, 4));
    REQUIRE(ImageRegionOpaque(image, 0, 4, 8, 4)); // the cached answer

    // Empty, or reaching outside the image.
    REQUIRE_FALSE(ImageRegionOpaque(image, 0, 0, 0, 8));
    REQUIRE_FALSE(ImageRegionOpaque(image, -1, 4, 4, 4));
    REQUIRE_FALSE(ImageRegionOpaque(image, 4, 4, 5, 4));

    // Another picture is another answer.
    REQUIRE(ImageRegionOpaque(Solid(Blue), 0, 0, 8, 8));
}

TEST_CASE("DSMod image occlusion: an opaque panel hides what is under it", "[dsmod][occlusion]") {
    Page page;
    page.id = "p";
    page.widgets.push_back(Picture("module:shadow", {60, 100, 180, 50}));
    page.widgets.push_back(Picture("module:panel", {50, 50, 200, 200}));
    Drawn drawn;

    SECTION("under an opaque panel: never asked for") {
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}});
        REQUIRE_FALSE(drawn.Asked("module:shadow"));
        REQUIRE(drawn.At(150, 120) == Red);
        // The opacity check asks as the panel's own draw does: when the picture lands late, the
        // panel is repainted, not the whole page.
        REQUIRE(drawn.Asked("module:panel"));
        REQUIRE(std::ranges::all_of(drawn.asks,
                                    [](ImageAsk ask) { return ask == ImageAsk::Drawn; }));
    }
    SECTION("under a panel with one translucent texel: drawn") {
        const auto panel = Solid(Red);
        panel->pixels[0] = 0x80FF0000u;
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}, {"module:panel", panel}});
        REQUIRE(drawn.Asked("module:shadow"));
    }
    SECTION("under a panel whose picture has not landed: drawn") {
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}});
        REQUIRE(drawn.Asked("module:shadow"));
        REQUIRE(drawn.At(150, 120) == Blue);
    }
    SECTION("under a translucent tint: drawn") {
        page.widgets[1].color = 0x80FFFFFFu;
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}});
        REQUIRE(drawn.Asked("module:shadow"));
    }
    SECTION("above the panel: drawn") {
        std::swap(page.widgets[0], page.widgets[1]);
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}});
        REQUIRE(drawn.At(150, 120) == Blue);
    }
    SECTION("sticking out of the panel: the visible strip is drawn") {
        page.widgets[0].rect = {60, 210, 180, 50}; // 10 px below the panel's bottom edge (250)
        Draw(drawn, page, {{"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}});
        REQUIRE(drawn.At(150, 255) == Blue);
        REQUIRE(drawn.At(150, 245) == Red);
    }
}

TEST_CASE("DSMod image occlusion: a bound tint hides only while it is opaque",
          "[dsmod][occlusion]") {
    Page page;
    page.id = "p";
    page.widgets.push_back(Picture("module:shadow", {60, 100, 180, 50}));
    page.widgets.push_back(Picture("module:panel", {50, 50, 200, 200}));
    Widget& panel = page.widgets[1]; // its own colour stays opaque: only the bound tint changes
    panel.tint_bind = "state";
    panel.tint_colors = {0xFFFFFFFFu, 0x80FFFFFFu};
    const std::map<std::string, std::shared_ptr<const Image>> pictures{
        {"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}};
    StateSnapshot snapshot;
    Drawn drawn;

    const auto hidden = [&] {
        Draw(drawn, page, pictures, snapshot);
        REQUIRE_FALSE(drawn.Asked("module:shadow"));
        REQUIRE(drawn.At(150, 120) == Red);
    };
    // The panel is blended over the widget under it, so both colours show.
    const auto seen_through = [&] {
        Draw(drawn, page, pictures, snapshot);
        REQUIRE(drawn.Asked("module:shadow"));
        REQUIRE(((drawn.At(150, 120) >> 16) & 0xFFu) > 0x20u);
        REQUIRE((drawn.At(150, 120) & 0xFFu) > 0x20u);
    };

    SECTION("tint_bind on an opaque colour: hidden") {
        snapshot.ints["state"] = 0;
        hidden();
    }
    SECTION("tint_bind on a translucent colour: drawn") {
        snapshot.ints["state"] = 1;
        seen_through();
    }
    SECTION("tint_blend resting on an opaque colour: hidden") {
        panel.tint_blend = true;
        snapshot.floats["state"] = 0.0;
        hidden();
    }
    SECTION("tint_blend on its way to a translucent colour: drawn") {
        panel.tint_blend = true;
        snapshot.floats["state"] = 0.5;
        seen_through();
    }
}

TEST_CASE("DSMod image occlusion: the panel hides what its active rect covers",
          "[dsmod][occlusion]") {
    constexpr std::array<s32, 4> over{50, 50, 200, 200};
    constexpr std::array<s32, 4> aside{0, 160, 300, 140}; // clear of the shadow below
    Page page;
    page.id = "p";
    page.widgets.push_back(Picture("module:shadow", {60, 100, 180, 50}));
    page.widgets.push_back(Picture("module:panel", over));
    Widget& panel = page.widgets[1];
    const std::map<std::string, std::shared_ptr<const Image>> pictures{
        {"module:shadow", Solid(Blue)}, {"module:panel", Solid(Red)}};
    // What ModRuntime::ApplyCanvasVariant does to each widget when the canvas switches.
    const auto switch_canvas = [&] { std::swap(panel.rect, *panel.rect_alt); };

    SECTION("rect_alt moves the panel off the widget") {
        panel.rect_alt = aside;
        Drawn normal;
        Draw(normal, page, pictures);
        REQUIRE_FALSE(normal.Asked("module:shadow"));
        REQUIRE(normal.At(150, 120) == Red);

        switch_canvas();
        Drawn alternate;
        Draw(alternate, page, pictures);
        REQUIRE(alternate.Asked("module:shadow"));
        REQUIRE(alternate.At(150, 120) == Blue);
    }
    SECTION("rect_alt moves the panel over the widget") {
        panel.rect = aside;
        panel.rect_alt = over;
        Drawn normal;
        Draw(normal, page, pictures);
        REQUIRE(normal.Asked("module:shadow"));
        REQUIRE(normal.At(150, 120) == Blue);

        switch_canvas();
        Drawn alternate;
        Draw(alternate, page, pictures);
        REQUIRE_FALSE(alternate.Asked("module:shadow"));
        REQUIRE(alternate.At(150, 120) == Red);
    }
}
