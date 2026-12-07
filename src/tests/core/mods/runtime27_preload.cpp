// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27 (preload): an Image widget's "preload": true asks for its picture while the widget
// is hidden (hide_bind, need_bind, a closed anim group) without drawing it (RenderPage's
// hidden-widget skip, mod_ui.cpp).

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/mods/mod_image_budget.h"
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

// The picture budget rule (mod_image_budget.h): a preload-only picture may evict pictures used
// before the last complete (non-partial) draw started (not on screen), least recently used first,
// never one used in or after it, never an unused preload.
namespace {
constexpr size_t Budget = 1000; // bytes; a 5x5 picture is 100 bytes, 10 fill it

struct Budgeted {
    std::unordered_map<std::string, u64> used;
    std::unordered_set<std::string> preloaded;
    std::unordered_map<std::string, std::shared_ptr<const Image>> cache;
    size_t held{};
    std::vector<StaleEviction> evicted;

    void Add(const std::string& key, u64 tick) {
        auto image = std::make_shared<Image>();
        image->w = 5;
        image->h = 5;
        image->pixels.assign(25, Red);
        cache[key] = image;
        used[key] = tick;
        held += 100;
    }
    bool Preload(u64 last_full_draw_tick, size_t incoming = 100) {
        return MakeRoomForPreload(used, preloaded, cache, held, Budget, incoming,
                                  last_full_draw_tick, evicted);
    }
    std::vector<std::string> Evicted() const {
        std::vector<std::string> keys;
        for (const auto& e : evicted) {
            keys.push_back(e.key);
        }
        return keys;
    }
};
} // namespace

TEST_CASE("DSMod preload: a full budget of another page's pictures makes room, oldest first",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 10; ++i) {
        b.Add("old" + std::to_string(i), 10 + (9 - i)); // old9 is the least recently used
    }
    REQUIRE(b.held == Budget);
    REQUIRE(b.Preload(/*last_full_draw_tick=*/100)); // every one was used before the last full draw
    REQUIRE(b.Evicted() == std::vector<std::string>{"old9"});
    REQUIRE(b.held == 900);
    REQUIRE_FALSE(b.cache.contains("old9"));
    REQUIRE_FALSE(b.used.contains("old9"));

    SECTION("a bigger preload evicts as many as it needs, in LRU order") {
        REQUIRE(b.Preload(100, 250));
        REQUIRE(b.Evicted() == std::vector<std::string>{"old9", "old8", "old7"});
        REQUIRE(b.held == 700);
    }
}

TEST_CASE("DSMod preload: a full budget of pictures drawn on the current page refuses as before",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 10; ++i) {
        b.Add("cur" + std::to_string(i), 100 + i); // used in or after the last full draw (100)
    }
    REQUIRE_FALSE(b.Preload(100));
    REQUIRE(b.evicted.empty());
    REQUIRE(b.held == Budget);
    REQUIRE(b.cache.size() == 10);
}

TEST_CASE("DSMod preload: a picture drawn in the last full draw is never evicted",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 5; ++i) {
        b.Add("old" + std::to_string(i), i);
    }
    for (int i = 0; i < 5; ++i) {
        b.Add("cur" + std::to_string(i), 100); // used on the tick the full draw started
    }
    REQUIRE(b.Preload(100, 300));
    REQUIRE(b.Evicted() == std::vector<std::string>{"old0", "old1", "old2"});
    for (int i = 0; i < 5; ++i) {
        REQUIRE(b.cache.contains("cur" + std::to_string(i)));
        REQUIRE(b.used.contains("cur" + std::to_string(i)));
    }

    SECTION("not enough old ones: nothing is evicted and the preload is refused") {
        REQUIRE_FALSE(b.Preload(100, 600)); // 2 old left (200): 700 - 200 + 600 still over 1000
        REQUIRE(b.Evicted() == std::vector<std::string>{"old0", "old1", "old2"}); // unchanged
        REQUIRE(b.cache.contains("old3"));
        REQUIRE(b.cache.contains("old4"));
        REQUIRE(b.held == 700);
    }
}

TEST_CASE("DSMod preload: a hidden anim group's pictures are evictable, shown ones are not",
          "[dsmod][runtime27][preload]") {
    // One page, tab groups Today / Pockets / Map. Pockets and Map were drawn while shown (ticks
    // 10-19), then Today was shown; its full draw started at 50. A partial draw at 60 repainted
    // the Today box only (its pictures are used at 60).
    Budgeted b;
    for (int i = 0; i < 4; ++i) {
        b.Add("pockets" + std::to_string(i), 10 + i); // hidden since
    }
    for (int i = 0; i < 3; ++i) {
        b.Add("map" + std::to_string(i), 15 + i); // hidden since
    }
    for (int i = 0; i < 2; ++i) {
        b.Add("today" + std::to_string(i), 50); // drawn by the last full draw
    }
    b.Add("todayBox", 60); // drawn by a partial draw after it
    REQUIRE(b.held == Budget);
    REQUIRE(b.Preload(/*last_full_draw_tick=*/50, 600));
    REQUIRE(b.Evicted() ==
            std::vector<std::string>{"pockets0", "pockets1", "pockets2", "pockets3", "map0",
                                     "map1"});
    REQUIRE(b.held == 400);
    for (const char* shown : {"today0", "today1", "todayBox", "map2"}) {
        REQUIRE(b.cache.contains(shown));
    }

    SECTION("a group shown again by a partial draw is protected") {
        b.used["map2"] = 70; // the Map tab was opened: a partial draw painted its pictures
        REQUIRE_FALSE(b.Preload(50, 700)); // only 0 left to evict: 400 + 700 over 1000
        REQUIRE(b.cache.contains("map2"));
        REQUIRE(b.held == 400);
    }
}

TEST_CASE("DSMod preload: an unused preload is not a candidate (the caller evicts and refuses it)",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 9; ++i) {
        b.Add("cur" + std::to_string(i), 100);
    }
    b.Add("waiting", 5); // landed for a preload before the last full draw, never drawn
    b.preloaded.insert("waiting");
    REQUIRE_FALSE(b.Preload(100));
    REQUIRE(b.evicted.empty());
    REQUIRE(b.cache.contains("waiting"));
}

TEST_CASE("DSMod preload: before any full draw nothing is evictable",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 10; ++i) {
        b.Add("p" + std::to_string(i), i);
    }
    REQUIRE_FALSE(b.Preload(/*last_full_draw_tick=*/0));
    REQUIRE(b.evicted.empty());
}

TEST_CASE("DSMod preload: a draw since the last full draw protects an old picture",
          "[dsmod][runtime27][preload]") {
    Budgeted b;
    for (int i = 0; i < 10; ++i) {
        b.Add("p" + std::to_string(i), i);
    }
    b.used["p0"] = 150; // a partial draw after the full one (100) drew the least recently used one
    REQUIRE(b.Preload(100));
    REQUIRE(b.Evicted() == std::vector<std::string>{"p1"});
    REQUIRE(b.cache.contains("p0"));
}
