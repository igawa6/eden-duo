// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// The redraw log, a developer tool (EDEN_DSMOD_REDRAW_LOG=1|2 in a dev-tools build; a release build
// compiles every hook out and RedrawLogLevel() is the constant 0). This header is the pure part: the
// level, the decision struct one published frame is described by, the text formatting of its log
// line, the 5 s summary accumulator and the level-2 per-widget line. No logging, no clock, no
// threads: ModRuntime (mod_redraw.cpp, mod_pages.cpp) fills a RedrawLogEntry, measures draw_ms where
// the draw actually ran (the redraw worker for a dispatched job, the tick thread for the synchronous
// path and page transitions) and calls LOG_INFO with what these functions return.
//   EDEN_DSMOD_REDRAW_LOG=1  one "DSMod redraw <partial|full> reason=..." line per published frame
//                            (page transitions included) and a summary every 5 s.
//   EDEN_DSMOD_REDRAW_LOG=2  also one "DSMod redraw widget ..." line per dirty widget.
// Any other value (or no variable) leaves the log off. Read once, like the other EDEN_DSMOD_* tools.

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

#include "common/common_types.h"
#include "common/dsmod_dev_tools.h"
#include "core/mods/mod_types_page.h"

namespace Core::Mods {

/// Largest level (1 = one line per published frame + a 5 s summary, 2 = also one line per dirty
/// widget).
constexpr u32 RedrawLogMaxLevel = 2;

/// The EDEN_DSMOD_REDRAW_LOG value as a level: exactly "1" or "2", anything else (null, empty,
/// "0", "3", "12") is 0 = off.
inline u32 ParseRedrawLogLevel(const char* env_value) {
    if (env_value != nullptr && env_value[0] != '\0' && env_value[1] == '\0') {
        if (env_value[0] == '1') {
            return 1;
        }
        if (env_value[0] == '2') {
            return 2;
        }
    }
    return 0;
}

#if EDEN_DSMOD_BUILD_DEV_TOOLS
/// Test hook: a value >= 0 replaces the environment's level (clamped to RedrawLogMaxLevel), -1
/// goes back to the environment. Nothing in the runtime sets it.
inline std::atomic<int>& RedrawLogLevelOverride() {
    static std::atomic<int> level{-1};
    return level;
}

/// The effective level: the override if set, else EDEN_DSMOD_REDRAW_LOG, read once. Called from the
/// tick thread, the redraw worker and page transitions.
inline u32 RedrawLogLevel() {
    const int forced = RedrawLogLevelOverride().load(std::memory_order_relaxed);
    if (forced >= 0) {
        return std::min<u32>(static_cast<u32>(forced), RedrawLogMaxLevel);
    }
    static const u32 env_level =
        ParseRedrawLogLevel(Common::DSMod::DevEnvironment("EDEN_DSMOD_REDRAW_LOG"));
    return env_level;
}
#else
/// A release build: the log does not exist (the hooks are compiled out; this keeps callers honest).
constexpr u32 RedrawLogLevel() {
    return 0;
}
#endif

/// One published frame, as decided on the tick thread (and, for a dispatched job, completed by the
/// redraw worker with the real draw time).
struct RedrawLogEntry {
    bool enabled{false};   ///< a log level was on when the job was built; false = skip everything
    bool partial{false};   ///< a dirty-rect redraw (else a full one)
    std::string reason;    ///< why: see ModRuntime::PublishUi for the full list
    /// The rects repainted ({x, y, w, h}): the dirty rects of a partial frame, the whole canvas of
    /// a full one (except "area-cutover", which keeps the dirty rects that crossed the limit).
    std::vector<std::array<s32, 4>> boxes;
    s64 area_px{0};        ///< total area of `boxes`
    s64 canvas_px{0};      ///< canvas w * h
    double draw_ms{0.0};   ///< real render time (+ publish) of the frame
    std::string page;      ///< page id
    u64 tick{0};           ///< StateSnapshot::tick the frame was built from
    u64 generation{0};     ///< dispatch generation (0 = not a dispatched job)
    u32 merged{0};         ///< earlier pending jobs the mailbox folded into this one
    bool worker{false};    ///< drawn by the redraw worker (else on the tick thread)
    bool published{true};  ///< false: the worker drew it but a newer authority made it stale
};

/// "7.5" style percent of the canvas the frame repainted (0 for an empty canvas).
inline double RedrawAreaPercent(s64 area_px, s64 canvas_px) {
    return canvas_px > 0 ? 100.0 * static_cast<double>(area_px) / static_cast<double>(canvas_px)
                         : 0.0;
}

/// `DSMod redraw <partial|full> reason=<...> rects=<n> area=<pct>% box=<x,y,w,h;...>
/// draw_ms=<ms> page=<id> tick=<n>`, then ` via=worker|tick gen=<n>` (a dispatched job),
/// ` merged=<n>` (jobs folded into this one) and ` stale=1` (drawn but not published).
inline std::string FormatRedrawLog(const RedrawLogEntry& e) {
    std::string boxes;
    for (const auto& b : e.boxes) {
        if (!boxes.empty()) {
            boxes += ';';
        }
        boxes += std::format("{},{},{},{}", b[0], b[1], b[2], b[3]);
    }
    if (boxes.empty()) {
        boxes = "-";
    }
    std::string line =
        std::format("DSMod redraw {} reason={} rects={} area={:.1f}% box={} draw_ms={:.2f} "
                    "page={} tick={}",
                    e.partial ? "partial" : "full", e.reason, e.boxes.size(),
                    RedrawAreaPercent(e.area_px, e.canvas_px), boxes, e.draw_ms, e.page, e.tick);
    line += std::format(" via={}", e.worker ? "worker" : "tick");
    if (e.generation != 0) {
        line += std::format(" gen={}", e.generation);
    }
    if (e.merged != 0) {
        line += std::format(" merged={}", e.merged);
    }
    if (!e.published) {
        line += " stale=1";
    }
    return line;
}

/// The 5 s window of frames: counts, draw time and area, reduced to one summary line.
struct RedrawLogSummary {
    u64 frames{0};
    u64 partial_frames{0};
    double draw_ms_sum{0.0};
    double draw_ms_max{0.0};
    double area_sum{0.0}; ///< percent of the canvas, summed
    double area_max{0.0};

    void Add(const RedrawLogEntry& e) {
        ++frames;
        partial_frames += e.partial ? 1 : 0;
        draw_ms_sum += e.draw_ms;
        draw_ms_max = std::max(draw_ms_max, e.draw_ms);
        const double area = RedrawAreaPercent(e.area_px, e.canvas_px);
        area_sum += area;
        area_max = std::max(area_max, area);
    }
    void Reset() {
        *this = RedrawLogSummary{};
    }
};

/// `DSMod redraw summary 5s: frames=<n> partial=<pct>% full=<pct>% draw_ms avg=<a> max=<m>
/// area avg=<a>% max=<m>%` (the window length is the caller's: it passes the seconds).
inline std::string FormatRedrawSummary(const RedrawLogSummary& s, double window_seconds) {
    const double frames = static_cast<double>(std::max<u64>(1, s.frames));
    const double partial_pct = s.frames == 0 ? 0.0 : 100.0 * static_cast<double>(s.partial_frames) / frames;
    const double full_pct = s.frames == 0 ? 0.0 : 100.0 - partial_pct;
    return std::format("DSMod redraw summary {:.0f}s: frames={} partial={:.1f}% full={:.1f}% "
                       "draw_ms avg={:.2f} max={:.2f} area avg={:.1f}% max={:.1f}%",
                       window_seconds, s.frames, partial_pct, full_pct, s.draw_ms_sum / frames,
                       s.draw_ms_max, s.area_sum / frames, s.area_max);
}

/// The name of a widget type as the manifest spells it.
inline const char* RedrawWidgetTypeName(WidgetType type) {
    switch (type) {
    case WidgetType::Rect:
        return "rect";
    case WidgetType::Label:
        return "label";
    case WidgetType::Value:
        return "value";
    case WidgetType::Bar:
        return "bar";
    case WidgetType::Button:
        return "button";
    case WidgetType::Pips:
        return "pips";
    case WidgetType::Image:
        return "image";
    case WidgetType::Map:
        return "map";
    case WidgetType::Chart:
        return "chart";
    }
    return "?";
}

/// Level 2: `DSMod redraw widget <id|page#index> type=<t> rect=<x,y,w,h> dep=<what> page=<id>
/// tick=<n>`. `id` empty = the widget has none, named "<page id>#<index>". `dep` is what is
/// known of the change: "hash" (a bound value, text, colour ... the widget's dependency hash
/// moved), "repeat-row N" (one row of a repeat template) or "marker-candidate" (a map the worker
/// may repaint marker-only). A page change or an invalidation re-reads every widget and logs no
/// widget lines (the frame line's reason says so).
inline std::string FormatRedrawWidgetLog(const std::string& page_id, size_t index,
                                         const std::string& widget_id, WidgetType type,
                                         const std::array<s32, 4>& rect, const std::string& dep,
                                         u64 tick) {
    const std::string name = widget_id.empty() ? std::format("{}#{}", page_id, index) : widget_id;
    return std::format("DSMod redraw widget {} type={} rect={},{},{},{} dep={} page={} tick={}",
                       name, RedrawWidgetTypeName(type), rect[0], rect[1], rect[2], rect[3], dep,
                       page_id, tick);
}

} // namespace Core::Mods
