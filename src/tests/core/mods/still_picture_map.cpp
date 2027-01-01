// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// Which Map widgets are still pictures (IsStillPictureMap): those are redrawn when a value changes,
// every other map at ~15 Hz.

#include <memory>

#include <catch2/catch_test_macros.hpp>

#include "core/mods/mod_ui.h"

using namespace Core::Mods;

namespace {
Widget MapWithImageBind() {
    auto extras = std::make_shared<MapWidgetExtras>();
    extras->image_bind = "map.image";
    Widget w;
    w.type = WidgetType::Map;
    w.map_extras = extras;
    return w;
}
} // namespace

TEST_CASE("DSMod still picture map: the picture is the area's or the image_bind's",
          "[dsmod][map][redraw]") {
    Widget plain;
    plain.type = WidgetType::Map;
    MapArea area;
    StateSnapshot snapshot;

    REQUIRE_FALSE(IsStillPictureMap(plain, area, snapshot)); // a geometry map
    area.image = "map.png";
    REQUIRE(IsStillPictureMap(plain, area, snapshot));
    area.image.clear();

    const Widget bound = MapWithImageBind();
    REQUIRE_FALSE(IsStillPictureMap(bound, area, snapshot)); // not published yet
    snapshot.texts["map.image"] = "";
    REQUIRE_FALSE(IsStillPictureMap(bound, area, snapshot)); // published empty
    snapshot.texts["map.image"] = "module:map";
    REQUIRE(IsStillPictureMap(bound, area, snapshot));
}

TEST_CASE("DSMod still picture map: anything clocked on it keeps it animating",
          "[dsmod][map][redraw]") {
    Widget widget = MapWithImageBind();
    MapArea area;
    StateSnapshot snapshot;
    snapshot.texts["map.image"] = "module:map";
    REQUIRE(IsStillPictureMap(widget, area, snapshot));

    SECTION("a static marker (uncollected items blink)") {
        area.markers.emplace_back();
        REQUIRE_FALSE(IsStillPictureMap(widget, area, snapshot));
    }
    SECTION("the atlas player icon (it blinks)") {
        widget.marker_icon = "player";
        REQUIRE_FALSE(IsStillPictureMap(widget, area, snapshot));
    }
    SECTION("a roaming actor (it breathes), only when it has both a position and an icon") {
        widget.actor_icon = "actor";
        REQUIRE(IsStillPictureMap(widget, area, snapshot));
        widget.actor_x_bind = "actor.x";
        REQUIRE_FALSE(IsStillPictureMap(widget, area, snapshot));
    }
    SECTION("a dynamic marker, only when it pulses") {
        area.dynamic_markers.emplace_back();
        REQUIRE(IsStillPictureMap(widget, area, snapshot));
        area.dynamic_markers.back().pulse.period_ms = 1000;
        REQUIRE_FALSE(IsStillPictureMap(widget, area, snapshot));
    }
}
