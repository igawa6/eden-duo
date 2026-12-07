// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// A landed module picture repaints only the visible Image widgets that draw it
// (AttributeLandedImages, mod_redraw.cpp); an Image widget's own draw asks the image provider
// as ImageAsk::Drawn (DrawImage, mod_ui.cpp) so the runtime can tell it from every other consumer.

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
constexpr u32 Red = 0xFFFF0000u;

/// A fake ImageProvider: records every key and the kind of ask, and hands back one solid picture.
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

Widget PlainImage(const std::string& src) {
    Widget w;
    w.type = WidgetType::Image;
    w.src = src;
    w.rect = {10, 10, 40, 40};
    w.color = 0xFFFFFFFFu; // an Image's colour tints it (default 0xFFE6ECF2): keep the red exact
    return w;
}

std::vector<const Widget*> Refs(const std::vector<Widget>& widgets) {
    std::vector<const Widget*> refs;
    for (const auto& w : widgets) {
        refs.push_back(&w);
    }
    return refs;
}
} // namespace

TEST_CASE("DSMod landing repaint: an Image widget's draw asks as Drawn, and the provider's own "
          "calls stay Other",
          "[dsmod][landing_repaint]") {
    Page page;
    page.id = "p";
    page.widgets.push_back(PlainImage("module:pic"));
    StateSnapshot snapshot;

    FakeImages fake;
    Canvas canvas;
    canvas.Resize(100, 100);
    REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, fake.Provider()));
    REQUIRE(fake.keys == std::vector<std::string>{"module:pic"});
    REQUIRE(fake.asks == std::vector<ImageAsk>{ImageAsk::Drawn});
    REQUIRE(canvas.Pixels()[30 * 100 + 30] == Red);
    // The scope ended with the draw: any other consumer on this thread is not an Image's.
    REQUIRE(CurrentImageAsk() == ImageAsk::Other);

    SECTION("empty_src is asked the same way") {
        page.widgets[0].empty_src = "module:under";
        FakeImages under;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, under.Provider()));
        REQUIRE(under.keys == std::vector<std::string>{"module:under", "module:pic"});
        REQUIRE(under.asks == std::vector<ImageAsk>{ImageAsk::Drawn, ImageAsk::Drawn});
    }
    SECTION("a hidden Image asks for nothing") {
        page.widgets[0].hide_bind = "show";
        page.widgets[0].keep_min = 1; // hidden while "show" < 1
        snapshot.ints["show"] = 0;
        FakeImages hidden;
        REQUIRE(RenderPage(canvas, Manifest{}, page, snapshot, hidden.Provider()));
        REQUIRE(hidden.keys.empty());
    }
}

TEST_CASE("DSMod landing repaint: a landed picture is attributed to the visible Image widgets "
          "drawing it",
          "[dsmod][landing_repaint]") {
    Page page;
    page.id = "p";
    page.widgets.push_back(PlainImage("module:shown"));
    Widget later = PlainImage("module:later");
    later.hide_bind = "show";
    later.keep_min = 1; // hidden while "show" < 1
    page.widgets.push_back(later);
    StateSnapshot snapshot;
    snapshot.ints["show"] = 0;
    const auto widgets = ExpandWidgets(page, snapshot);
    const auto refs = Refs(widgets);
    const auto attribute = [&](const std::vector<std::string>& keys,
                               const RenderExtras* extras = nullptr) {
        return AttributeLandedImages(refs, snapshot, Manifest{}, keys, 200, 100, nullptr, extras);
    };

    SECTION("a key a visible widget draws: that widget's rect") {
        const auto r = attribute({"module:shown"});
        REQUIRE(r.attributed);
        REQUIRE(r.rects == std::vector<std::array<s32, 4>>{{10, 10, 40, 40}});
    }
    SECTION("a key only a hidden widget names: nothing to repaint") {
        const auto r = attribute({"module:later"});
        REQUIRE(r.attributed);
        REQUIRE(r.rects.empty());
    }
    SECTION("a key no Image widget names: unattributed (whole page)") {
        const auto r = attribute({"module:shown", "module:font_page"});
        REQUIRE_FALSE(r.attributed);
        REQUIRE(r.rects.empty());
    }
    SECTION("a src_bind holding a raw module: key attributes that key") {
        page.widgets[0].src.clear();
        page.widgets[0].src_bind = "name";
        snapshot.texts["name"] = "module:bound";
        const auto bound = ExpandWidgets(page, snapshot);
        const auto r = AttributeLandedImages(Refs(bound), snapshot, Manifest{}, {"module:bound"},
                                             200, 100, nullptr, nullptr);
        REQUIRE(r.attributed);
        REQUIRE(r.rects == std::vector<std::array<s32, 4>>{{10, 10, 40, 40}});
    }
    SECTION("empty_src counts as drawing the key") {
        page.widgets[0].empty_src = "module:under";
        const auto expanded = ExpandWidgets(page, snapshot);
        const auto r = AttributeLandedImages(Refs(expanded), snapshot, Manifest{},
                                             {"module:under"}, 200, 100, nullptr, nullptr);
        REQUIRE(r.attributed);
        REQUIRE(r.rects.size() == 1);
    }
    SECTION("a widget of a closed anim group is hidden: nothing to repaint") {
        snapshot.ints["show"] = 1;
        auto anim = std::make_shared<WidgetAnim>();
        anim->key = "g";
        page.widgets[0].anim = anim;
        const auto grouped = ExpandWidgets(page, snapshot);
        RenderExtras extras;
        extras.groups.push_back({.key = "g", .shown = false});
        const auto r = AttributeLandedImages(Refs(grouped), snapshot, Manifest{}, {"module:shown"},
                                             200, 100, nullptr, &extras);
        REQUIRE(r.attributed);
        REQUIRE(r.rects.empty());
    }
    SECTION("a widget of a sliding group: its rect at this frame's offset") {
        auto anim = std::make_shared<WidgetAnim>();
        anim->key = "g";
        page.widgets[0].anim = anim;
        const auto moved = ExpandWidgets(page, snapshot);
        RenderExtras extras;
        extras.groups.push_back({.key = "g", .dx = 30, .dy = -5, .shown = true, .moving = true});
        const auto r = AttributeLandedImages(Refs(moved), snapshot, Manifest{}, {"module:shown"},
                                             200, 100, nullptr, &extras);
        REQUIRE(r.attributed);
        REQUIRE(r.rects == std::vector<std::array<s32, 4>>{{40, 5, 40, 40}});
    }
}

TEST_CASE("DSMod landing repaint: expanded repeats attribute each element by its own {i} source",
          "[dsmod][landing_repaint]") {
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
    const auto refs = Refs(widgets);
    const auto b = AttributeLandedImages(refs, snapshot, Manifest{}, {"module:b"}, 200, 100,
                                         nullptr, nullptr);
    REQUIRE(b.attributed);
    REQUIRE(b.rects == std::vector<std::array<s32, 4>>{{30, 0, 20, 20}});
    const auto a = AttributeLandedImages(refs, snapshot, Manifest{}, {"module:a"}, 200, 100,
                                         nullptr, nullptr);
    REQUIRE(a.rects == std::vector<std::array<s32, 4>>{{0, 0, 20, 20}, {60, 0, 20, 20}});
}
