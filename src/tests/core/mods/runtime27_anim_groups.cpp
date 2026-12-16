// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27 page "anim_groups" (one entry hands its anim to every widget inside its box) and the
// anim "dist" key (a slide that travels a set distance with a fade; its box grows by dist).
#include <array>
#include <string>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_runtime.h"
#include "core/mods/mod_ui.h"

using namespace Core::Mods;
using Catch::Approx;

namespace {
constexpr u32 Bg = 0xFF000000u;
constexpr u32 Fill = 0xFF00FF00u;

u32 PixelAt(const Canvas& canvas, u32 x, u32 y) {
    return canvas.Pixels()[y * canvas.Width() + x];
}

Manifest Parse(const char* text) {
    Manifest m;
    REQUIRE(ParseDualScreenManifest(nlohmann::json::parse(text), m));
    REQUIRE(m.pages.size() == 1);
    return m;
}

WidgetAnim Slide(WidgetAnim::From from, u32 dist) {
    WidgetAnim a;
    a.from = from;
    a.dist = dist;
    return a;
}

RenderAnimGroup Pose(const WidgetAnim& a, const std::array<s32, 4>& box, float e) {
    RenderAnimGroup rg;
    AnimGroupPose(a, box, {0, 0, 0, 0}, e, rg);
    return rg;
}
} // namespace

TEST_CASE("DSMod runtime 27: anim_groups entries parse, a box without size is dropped",
          "[dsmod][runtime27][anim_groups]") {
    const Manifest m = Parse(R"({"format":1,"pages":[{"id":"p","widgets":[],
        "anim_groups":[
          {"group":"card","bind":"mo.c","from":"bottom","ms":267,"easing":"ease_in_out",
           "box":[20,125,1200,665],"dist":10},
          {"bind":"mo.d","from":"fade","box":[0,0,10,10]},
          {"group":"nobox","bind":"mo.c"},
          {"group":"flat","bind":"mo.c","box":[0,0,0,10]},
          {"group":"nobind","box":[0,0,10,10]}]}]})");
    const Page& page = m.pages[0];
    REQUIRE(page.anim_groups.size() == 2);
    const WidgetAnim& a = *page.anim_groups[0];
    REQUIRE(a.key == "card");
    REQUIRE(a.from == WidgetAnim::From::Bottom);
    REQUIRE(a.ms == 267);
    REQUIRE(a.easing == Easing::EaseInOut);
    REQUIRE(a.has_box);
    REQUIRE(a.box == std::array<s32, 4>{20, 125, 1200, 665});
    REQUIRE(a.dist == 10);
    // Without "group" the key is the bind, as for a widget's own anim.
    REQUIRE(page.anim_groups[1]->key == "mo.d");
    REQUIRE(page.anim_groups[1]->dist == 0);
}

TEST_CASE("DSMod runtime 27: an anim_groups box picks the widgets inside it",
          "[dsmod][runtime27][anim_groups]") {
    const Manifest m = Parse(R"({"format":1,"pages":[{"id":"p",
        "widgets":[
          {"type":"rect","rect":[10,10,20,20]},
          {"type":"rect","rect":[90,90,20,20]},
          {"type":"rect","rect":[0,0,100,100]},
          {"type":"label","rect":[50,50,0,0],"text":"x"},
          {"type":"rect","rect":[0,0,0,0]},
          {"type":"image","rect":[0,0,0,0]},
          {"type":"rect","rect":[300,300,10,10]}],
        "anim_groups":[
          {"group":"a","bind":"g","from":"fade","box":[0,0,100,100]},
          {"group":"b","bind":"g","from":"right","box":[0,0,200,200]}]}]})");
    const Page& page = m.pages[0];
    REQUIRE(page.widgets.size() == 7);
    const WidgetAnim* const a = page.anim_groups[0].get();
    const WidgetAnim* const b = page.anim_groups[1].get();
    // Inside the first box: shares the entry itself, not a copy.
    REQUIRE(page.widgets[0].anim.get() == a);
    // Outside the first box but inside the second: joins the second.
    REQUIRE(page.widgets[1].anim.get() == b);
    // Exactly the box: inside (the edges count).
    REQUIRE(page.widgets[2].anim.get() == a);
    // An unsized label joins by its anchor point.
    REQUIRE(page.widgets[3].anim.get() == a);
    // An unsized rect / image spans the canvas: no group.
    REQUIRE(page.widgets[4].anim == nullptr);
    REQUIRE(page.widgets[5].anim == nullptr);
    // Outside every box.
    REQUIRE(page.widgets[6].anim == nullptr);
    // The group box is the entry's box.
    REQUIRE(AnimGroupBox(page.widgets, "a") == std::array<s32, 4>{0, 0, 100, 100});
    REQUIRE(AnimGroupBox(page.widgets, "b") == std::array<s32, 4>{0, 0, 200, 200});
}

TEST_CASE("DSMod runtime 27: a widget's own anim wins over an anim_groups box",
          "[dsmod][runtime27][anim_groups]") {
    const Manifest m = Parse(R"({"format":1,"pages":[{"id":"p",
        "widgets":[
          {"type":"rect","rect":[10,10,20,20],"anim":{"bind":"cover","from":"fade"}},
          {"type":"rect","rect":[40,10,20,20]}],
        "anim_groups":[{"group":"card","bind":"g","from":"bottom","dist":10,
                        "box":[0,0,100,100]}]}]})");
    const Page& page = m.pages[0];
    REQUIRE(page.widgets[0].anim != nullptr);
    REQUIRE(page.widgets[0].anim->key == "cover");
    REQUIRE(page.widgets[0].anim->from == WidgetAnim::From::Fade);
    REQUIRE(page.widgets[1].anim.get() == page.anim_groups[0].get());
}

TEST_CASE("DSMod runtime 27: a page without anim_groups is unchanged",
          "[dsmod][runtime27][anim_groups]") {
    const Manifest m = Parse(R"({"format":1,"pages":[{"id":"p",
        "widgets":[{"type":"rect","rect":[10,10,20,20]},
                   {"type":"rect","rect":[40,10,20,20],"anim":{"bind":"g","dist":-5}},
                   {"type":"rect","rect":[70,10,20,20],"anim":{"bind":"h","dist":99999}}]}]})");
    const Page& page = m.pages[0];
    REQUIRE(page.anim_groups.empty());
    REQUIRE(page.widgets[0].anim == nullptr);
    // dist is also a widget anim key, clamped to 0..4096.
    REQUIRE(page.widgets[1].anim->dist == 0);
    REQUIRE(page.widgets[2].anim->dist == 4096);
}

TEST_CASE("DSMod runtime 27: a dist slide travels dist px and fades",
          "[dsmod][runtime27][anim_groups][dist]") {
    const std::array<s32, 4> box{0, 0, 40, 30};
    const WidgetAnim rise = Slide(WidgetAnim::From::Bottom, 10);
    REQUIRE(Pose(rise, box, 0.0f).dy == 10);
    REQUIRE(Pose(rise, box, 0.0f).alpha == Approx(0.0f));
    REQUIRE(Pose(rise, box, 0.5f).dy == 5);
    REQUIRE(Pose(rise, box, 0.5f).alpha == Approx(0.5f));
    REQUIRE(Pose(rise, box, 1.0f).dy == 0);
    REQUIRE(Pose(rise, box, 1.0f).alpha == Approx(1.0f));
    REQUIRE(Pose(rise, box, 0.5f).dx == 0);
    REQUIRE(Pose(Slide(WidgetAnim::From::Top, 10), box, 0.5f).dy == -5);
    REQUIRE(Pose(Slide(WidgetAnim::From::Right, 10), box, 0.5f).dx == 5);
    REQUIRE(Pose(Slide(WidgetAnim::From::Left, 10), box, 0.5f).dx == -5);
    // Without dist: the whole box, no fade (as before runtime 27).
    const WidgetAnim full = Slide(WidgetAnim::From::Bottom, 0);
    REQUIRE(Pose(full, box, 0.5f).dy == 15);
    REQUIRE(Pose(full, box, 0.5f).alpha == Approx(1.0f));
    REQUIRE(Pose(Slide(WidgetAnim::From::Right, 0), box, 0.5f).dx == 20);
    // A fade ignores dist: alpha only, no travel.
    const RenderAnimGroup fade = Pose(Slide(WidgetAnim::From::Fade, 10), box, 0.25f);
    REQUIRE(fade.dx == 0);
    REQUIRE(fade.dy == 0);
    REQUIRE(fade.alpha == Approx(0.25f));
}

TEST_CASE("DSMod runtime 27: a dist slide's box grows by dist on the side it comes from",
          "[dsmod][runtime27][anim_groups][dist]") {
    const std::array<s32, 4> box{20, 125, 1200, 665};
    using F = WidgetAnim::From;
    REQUIRE(AnimGroupDrawBox(Slide(F::Bottom, 10), box) == std::array<s32, 4>{20, 125, 1200, 675});
    REQUIRE(AnimGroupDrawBox(Slide(F::Top, 10), box) == std::array<s32, 4>{20, 115, 1200, 675});
    REQUIRE(AnimGroupDrawBox(Slide(F::Right, 10), box) == std::array<s32, 4>{20, 125, 1210, 665});
    REQUIRE(AnimGroupDrawBox(Slide(F::Left, 10), box) == std::array<s32, 4>{10, 125, 1210, 665});
    // No dist, a fade or a widget: grow: the box as it is.
    REQUIRE(AnimGroupDrawBox(Slide(F::Bottom, 0), box) == box);
    REQUIRE(AnimGroupDrawBox(Slide(F::Fade, 10), box) == box);
    REQUIRE(AnimGroupDrawBox(Slide(F::Widget, 10), box) == box);
    // A group with no box stays without one (the runtime then skips its motion).
    REQUIRE(AnimGroupDrawBox(Slide(F::Bottom, 10), {0, 0, 0, 0}) == std::array<s32, 4>{0, 0, 0, 0});
}

TEST_CASE("DSMod runtime 27: a rising group draws below its box, inside the grown box",
          "[dsmod][runtime27][anim_groups][dist]") {
    Canvas canvas;
    canvas.Resize(40, 40);
    Manifest manifest;
    manifest.background = Bg;
    const Manifest parsed = Parse(R"({"format":1,"pages":[{"id":"p",
        "widgets":[{"type":"rect","rect":[10,20,10,10],"bg":"#FF00FF00","color":"#00000000",
                    "frame":0}],
        "anim_groups":[{"group":"card","bind":"g","from":"bottom","dist":10,
                        "box":[0,0,40,30]}]}]})");
    const Page& page = parsed.pages[0];
    REQUIRE(page.widgets[0].anim != nullptr);
    StateSnapshot snapshot;
    snapshot.ints["g"] = 1;
    const WidgetAnim& anim = *page.widgets[0].anim;
    const auto draw_box = AnimGroupDrawBox(anim, AnimGroupBox(page.widgets, "card"));
    REQUIRE(draw_box == std::array<s32, 4>{0, 0, 40, 40});

    RenderExtras extras;
    RenderAnimGroup rg;
    rg.key = "card";
    rg.box = draw_box;
    rg.moving = true;
    rg.shown = true;
    AnimGroupPose(anim, draw_box, {0, 0, 0, 0}, 0.5f, rg);
    REQUIRE(rg.dy == 5);
    rg.alpha = 1.0f; // exact texels; the fade itself is covered above
    extras.groups.push_back(rg);
    REQUIRE(RenderPage(canvas, manifest, page, snapshot, {}, {}, nullptr, {}, {}, nullptr, nullptr,
                       {}, nullptr, &extras));
    // The rect sits 5 px low (rows 25..34): its last rows lie below the 30 px box, and the box
    // grown by dist keeps them.
    REQUIRE(PixelAt(canvas, 15, 22) == Bg);
    REQUIRE(PixelAt(canvas, 15, 25) == Fill);
    REQUIRE(PixelAt(canvas, 15, 33) == Fill);
    REQUIRE(PixelAt(canvas, 15, 35) == Bg);

    // Clipped to the box without the growth, the rows below 30 would be cut.
    extras.groups[0].box = {0, 0, 40, 30};
    REQUIRE(RenderPage(canvas, manifest, page, snapshot, {}, {}, nullptr, {}, {}, nullptr, nullptr,
                       {}, nullptr, &extras));
    REQUIRE(PixelAt(canvas, 15, 28) == Fill);
    REQUIRE(PixelAt(canvas, 15, 33) == Bg);
}

TEST_CASE("DSMod runtime 27: anim box_alt parses; absent, malformed or unsized leaves it unset",
          "[dsmod][runtime27][anim_groups][canvas_alt]") {
    const Manifest m = Parse(R"({"format":1,"pages":[{"id":"p","widgets":[],
        "anim_groups":[
          {"group":"a","bind":"g","box":[0,0,40,30],"box_alt":[0,30,30,30]},
          {"group":"b","bind":"g","box":[0,0,40,30]},
          {"group":"c","bind":"g","box":[0,0,40,30],"box_alt":[0,30,30]},
          {"group":"d","bind":"g","box":[0,0,40,30],"box_alt":[0,30,0,30]}]}]})");
    const Page& page = m.pages[0];
    REQUIRE(page.anim_groups.size() == 4);
    REQUIRE(page.anim_groups[0]->box_alt == std::array<s32, 4>{0, 30, 30, 30});
    REQUIRE_FALSE(page.anim_groups[1]->box_alt.has_value());
    REQUIRE_FALSE(page.anim_groups[2]->box_alt.has_value());
    REQUIRE_FALSE(page.anim_groups[3]->box_alt.has_value());
}

TEST_CASE("DSMod runtime 27: on the alternate canvas a group's members are not clipped",
          "[dsmod][runtime27][anim_groups][canvas_alt]") {
    Manifest manifest;
    manifest.background = Bg;
    const Manifest parsed = Parse(R"({"format":1,"canvas_w":40,"canvas_h":40,
        "canvas_alt":{"w":30,"h":60,"when":"portrait"},
        "pages":[{"id":"p",
        "widgets":[{"type":"rect","rect":[10,10,10,10],"rect_alt":[5,40,10,10],
                    "bg":"#FF00FF00","color":"#00000000","frame":0},
                   {"type":"rect","rect":[60,10,10,10],"rect_alt":[5,40,10,10]}],
        "anim_groups":[{"group":"card","bind":"g","from":"bottom","dist":4,"box":[0,0,40,30]},
                       {"group":"side","bind":"g","from":"fade","box":[50,0,30,30],
                        "box_alt":[0,30,30,30]}]}]})");
    REQUIRE(parsed.canvas_alt_w == 30);
    Page page = parsed.pages[0];
    REQUIRE(page.widgets[0].anim.get() == page.anim_groups[0].get());
    REQUIRE(page.widgets[1].anim.get() == page.anim_groups[1].get());
    REQUIRE(AnimGroupBox(page.widgets, "card") == std::array<s32, 4>{0, 0, 40, 30});
    REQUIRE(AnimGroupBox(page.widgets, "side") == std::array<s32, 4>{50, 0, 30, 30});

    for (Widget& widget : page.widgets) {
        if (widget.rect_alt) {
            std::swap(widget.rect, *widget.rect_alt);
        }
    }
    REQUIRE(page.widgets[0].rect == std::array<s32, 4>{5, 40, 10, 10});
    REQUIRE_FALSE(AnimGroupHolds(page.anim_groups[0]->box, page.widgets[0]));
    const auto card = AnimGroupBox(page.widgets, "card", true);
    REQUIRE(card == std::array<s32, 4>{0, 0, 40, 50});
    REQUIRE(AnimGroupHolds(card, page.widgets[0]));
    REQUIRE(AnimGroupBox(page.widgets, "side", true) == std::array<s32, 4>{0, 30, 30, 30});

    Canvas canvas;
    canvas.Resize(30, 60);
    StateSnapshot snapshot;
    snapshot.ints["g"] = 1;
    const WidgetAnim& anim = *page.widgets[0].anim;
    const auto draw_box = AnimGroupDrawBox(anim, card);
    REQUIRE(draw_box == std::array<s32, 4>{0, 0, 40, 54});
    RenderExtras extras;
    RenderAnimGroup rg;
    rg.key = "card";
    rg.box = draw_box;
    rg.moving = true;
    rg.shown = true;
    AnimGroupPose(anim, draw_box, {0, 0, 0, 0}, 0.5f, rg);
    REQUIRE(rg.dy == 2);
    rg.alpha = 1.0f;
    extras.groups.push_back(rg);
    Page drawn = page;
    drawn.widgets.resize(1);
    REQUIRE(RenderPage(canvas, manifest, drawn, snapshot, {}, {}, nullptr, {}, {}, nullptr, nullptr,
                       {}, nullptr, &extras));
    REQUIRE(PixelAt(canvas, 10, 41) == Bg);
    REQUIRE(PixelAt(canvas, 10, 42) == Fill);
    REQUIRE(PixelAt(canvas, 10, 51) == Fill);
    REQUIRE(PixelAt(canvas, 10, 52) == Bg);

    extras.groups[0].box = AnimGroupDrawBox(anim, page.anim_groups[0]->box);
    REQUIRE(RenderPage(canvas, manifest, drawn, snapshot, {}, {}, nullptr, {}, {}, nullptr, nullptr,
                       {}, nullptr, &extras));
    REQUIRE(PixelAt(canvas, 10, 45) == Bg);
}
