// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27 (preload): an Image widget's "preload": true asks for its picture while the widget
// is hidden (hide_bind, need_bind, a closed anim group) without drawing it (RenderPage's
// hidden-widget skip, mod_ui.cpp).

#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
constexpr u32 Red = 0xFFFF0000u;

/// A fake ImageProvider: counts the calls per kind of ask and hands back one solid picture.
struct FakeImages {
    std::shared_ptr<const Image> picture = [] {
        auto image = std::make_shared<Image>();
        image->w = 4;
        image->h = 4;
        image->pixels.assign(16, Red);
        return image;
    }();
    std::vector<std::string> keys;
    std::vector<ImageAsk> asks;
    ImageProvider Provider() {
        return [this](const std::string& key) -> std::shared_ptr<const Image> {
            keys.push_back(key);
            asks.push_back(CurrentImageAsk());
            return picture;
        };
    }
};

Widget PreloadImage(const std::string& src) {
    Widget w;
    w.type = WidgetType::Image;
    w.src = src;
    w.rect = {10, 10, 40, 40};
    w.color = 0xFFFFFFFFu; // an Image's colour tints it (default 0xFFE6ECF2): keep the red exact
    w.hide_bind = "show";
    w.keep_min = 1; // hidden while "show" < 1
    w.preload = true;
    return w;
}
} // namespace

TEST_CASE("DSMod preload: a hidden preload Image asks for its picture and draws nothing",
          "[dsmod][runtime27][preload]") {
    Page page;
    page.id = "p";
    page.widgets.push_back(PreloadImage("module:pic"));
    StateSnapshot snapshot;
    snapshot.ints["show"] = 0; // hide_bind hides it

    FakeImages fake;
    Canvas canvas;
    canvas.Resize(100, 100);
    REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, fake.Provider()));
    REQUIRE(fake.keys == std::vector<std::string>{"module:pic"});
    REQUIRE(fake.asks == std::vector<ImageAsk>{ImageAsk::Preload});
    const auto pixels = canvas.Pixels();
    REQUIRE(pixels[30 * 100 + 30] == pixels[0]); // background: nothing drawn
    REQUIRE(pixels[30 * 100 + 30] != Red);

    SECTION("without the key a hidden Image asks for nothing (runtime 25)") {
        page.widgets[0].preload = false;
        FakeImages plain;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, plain.Provider()));
        REQUIRE(plain.keys.empty());
    }
    SECTION("the resolved src_bind source is what it asks for") {
        page.widgets[0].src_bind = "name";
        snapshot.texts["name"] = "module:bound";
        FakeImages bound;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, bound.Provider()));
        REQUIRE(bound.keys == std::vector<std::string>{"module:bound"});
    }
    SECTION("a closed anim group hides it the same way") {
        snapshot.ints["show"] = 1;
        auto anim = std::make_shared<WidgetAnim>();
        anim->key = "g";
        page.widgets[0].anim = anim;
        RenderExtras extras;
        extras.groups.push_back({.key = "g", .shown = false});
        FakeImages closed;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, closed.Provider(), {}, nullptr, {},
                           {}, nullptr, nullptr, {}, nullptr, &extras));
        REQUIRE(closed.asks == std::vector<ImageAsk>{ImageAsk::Preload});
        REQUIRE(canvas.Pixels()[30 * 100 + 30] != Red);
    }
    SECTION("shown, it is drawn by an ordinary draw ask") {
        snapshot.ints["show"] = 1;
        FakeImages shown;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, shown.Provider()));
        REQUIRE(shown.asks == std::vector<ImageAsk>{ImageAsk::Drawn});
        REQUIRE(canvas.Pixels()[30 * 100 + 30] == Red);
    }
}
