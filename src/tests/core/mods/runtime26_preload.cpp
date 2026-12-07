// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 26 (preload): an Image widget's "preload": true asks for its picture while the widget
// is hidden (hide_bind, need_bind, a closed anim group) without drawing it (RenderPage's
// hidden-widget skip, mod_ui.cpp), and a landed module picture repaints only the visible Image
// widgets that draw it (AttributeLandedImages, mod_redraw.cpp).

#include <array>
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
          "[dsmod][runtime26][preload]") {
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

TEST_CASE("DSMod preload: a landed picture is attributed to the visible Image widgets drawing it",
          "[dsmod][runtime26][preload]") {
    Page page;
    page.id = "p";
    Widget shown = PreloadImage("module:shown");
    shown.preload = false;
    shown.hide_bind.clear();
    page.widgets.push_back(shown);
    page.widgets.push_back(PreloadImage("module:later")); // hidden: "show" is 0
    StateSnapshot snapshot;
    snapshot.ints["show"] = 0;
    const auto widgets = ExpandWidgets(page, snapshot);
    std::vector<const Widget*> refs;
    for (const auto& w : widgets) {
        refs.push_back(&w);
    }
    const auto attribute = [&](const std::vector<std::string>& keys,
                               const RenderExtras* extras = nullptr) {
        return AttributeLandedImages(refs, snapshot, Manifest{}, keys, 200, 100, nullptr, extras);
    };

    SECTION("a key a visible widget draws: that widget's rect") {
        const auto r = attribute({"module:shown"});
        REQUIRE(r.attributed);
        REQUIRE(r.rects == std::vector<std::array<s32, 4>>{{10, 10, 40, 40}});
    }
    SECTION("a key only a hidden preload widget names: nothing to repaint") {
        const auto r = attribute({"module:later"});
        REQUIRE(r.attributed);
        REQUIRE(r.rects.empty());
    }
    SECTION("a key no Image widget names: unattributed (whole page)") {
        const auto r = attribute({"module:shown", "module:font_page"});
        REQUIRE_FALSE(r.attributed);
        REQUIRE(r.rects.empty());
    }
    SECTION("empty_src counts as drawing the key") {
        page.widgets[0].empty_src = "module:under";
        const auto expanded = ExpandWidgets(page, snapshot);
        std::vector<const Widget*> under_refs;
        for (const auto& w : expanded) {
            under_refs.push_back(&w);
        }
        const auto r = AttributeLandedImages(under_refs, snapshot, Manifest{}, {"module:under"}, 200,
                                             100, nullptr, nullptr);
        REQUIRE(r.attributed);
        REQUIRE(r.rects.size() == 1);
    }
    SECTION("a widget of a sliding group: its rect at this frame's offset") {
        auto anim = std::make_shared<WidgetAnim>();
        anim->key = "g";
        page.widgets[0].anim = anim;
        const auto moved = ExpandWidgets(page, snapshot);
        std::vector<const Widget*> moved_refs;
        for (const auto& w : moved) {
            moved_refs.push_back(&w);
        }
        RenderExtras extras;
        extras.groups.push_back({.key = "g", .dx = 30, .dy = -5, .shown = true, .moving = true});
        const auto r = AttributeLandedImages(moved_refs, snapshot, Manifest{}, {"module:shown"},
                                             200, 100, nullptr, &extras);
        REQUIRE(r.attributed);
        REQUIRE(r.rects == std::vector<std::array<s32, 4>>{{40, 5, 40, 40}});
    }
}

TEST_CASE("DSMod preload: expanded repeats attribute each element by its own {i} source",
          "[dsmod][runtime26][preload]") {
    Page page;
    page.id = "p";
    Widget slot;
    slot.type = WidgetType::Image;
    slot.rect = {0, 0, 20, 20};
    slot.repeat = 3;
    slot.repeat_dx = 30;
    slot.src_bind = "slot{i}";
    page.widgets.push_back(slot);
    StateSnapshot snapshot;
    snapshot.texts["slot0"] = "module:a";
    snapshot.texts["slot1"] = "module:b";
    snapshot.texts["slot2"] = "module:a";
    const auto widgets = ExpandWidgets(page, snapshot);
    REQUIRE(widgets.size() == 3);
    std::vector<const Widget*> refs;
    for (const auto& w : widgets) {
        refs.push_back(&w);
    }
    const auto b = AttributeLandedImages(refs, snapshot, Manifest{}, {"module:b"}, 200, 100,
                                         nullptr, nullptr);
    REQUIRE(b.attributed);
    REQUIRE(b.rects == std::vector<std::array<s32, 4>>{{30, 0, 20, 20}});
    const auto a = AttributeLandedImages(refs, snapshot, Manifest{}, {"module:a"}, 200, 100,
                                         nullptr, nullptr);
    REQUIRE(a.rects == std::vector<std::array<s32, 4>>{{0, 0, 20, 20}, {60, 0, 20, 20}});
}
