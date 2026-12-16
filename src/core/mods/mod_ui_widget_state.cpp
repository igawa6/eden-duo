// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// Per-widget answers shared by drawing, the dirty scan (mod_redraw.cpp) and input (mod_input.cpp):
//   - Values and gates: SnapshotNumber, GateOpen, WidgetHidden, WidgetHiddenHolding (a group
//     sliding out keeps its gated widgets drawn).
//   - Paint bounds: WidgetDrawOverhang (spin / shake), WidgetTextBounds (text past an unsized rect,
//     from the font's real extents), WidgetPaintBounds (text, or a run of pips).
//   - Animation groups: AnimGroupBox, WidgetRectById.
// Pure functions of their arguments (FontBounds keeps a per-thread cache of one font's maxima).

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

#include "core/mods/mod_ui.h"
#include "core/mods/mod_ui_internal.h"

namespace Core::Mods {

std::optional<f64> SnapshotNumber(const StateSnapshot& snapshot, const std::string& key) {
    if (const auto i = snapshot.ints.find(key); i != snapshot.ints.end()) {
        return static_cast<f64>(i->second);
    }
    if (const auto f = snapshot.floats.find(key); f != snapshot.floats.end()) {
        return f->second;
    }
    return std::nullopt;
}

bool GateOpen(const PointGate& gate, const StateSnapshot& snapshot) {
    const auto v = SnapshotNumber(snapshot, gate.point);
    const bool nonzero = v.has_value() && *v != 0.0;
    return gate.negate ? !nonzero : nonzero;
}

ImageTransform WidgetImageTransform(const Widget& widget, s32 rw, s32 rh,
                                    const StateSnapshot* snapshot) {
    ImageTransform t;
    if (widget.type != WidgetType::Image) {
        return t;
    }
    t.active = widget.rotate != 0.0f || !widget.rotate_bind.empty() || !widget.scale_bind.empty();
    if (!t.active) {
        return t;
    }
    t.degrees = widget.rotate;
    t.pivot_x = widget.has_pivot ? widget.pivot[0] : static_cast<float>(rw) * 0.5f;
    t.pivot_y = widget.has_pivot ? widget.pivot[1] : static_cast<float>(rh) * 0.5f;
    if (snapshot != nullptr) {
        if (const auto deg = SnapshotNumber(*snapshot, widget.rotate_bind);
            deg.has_value() && std::isfinite(*deg)) {
            t.degrees += static_cast<float>(std::fmod(*deg, 360.0));
        }
        if (const auto milli = SnapshotNumber(*snapshot, widget.scale_bind);
            milli.has_value() && std::isfinite(*milli)) {
            t.scale = static_cast<float>(std::clamp(*milli / 1000.0, 0.0, 16.0));
        }
    }
    return t;
}

float WidgetTextZoom(const Widget& widget, const StateSnapshot* snapshot) {
    // Runtime 27: scale_bind (x1000, clamped 0..16x) on a text widget's caption.
    if ((widget.type != WidgetType::Label && widget.type != WidgetType::Value &&
         widget.type != WidgetType::Button) ||
        widget.scale_bind.empty() || snapshot == nullptr) {
        return 1.0f;
    }
    if (const auto milli = SnapshotNumber(*snapshot, widget.scale_bind);
        milli.has_value() && std::isfinite(*milli)) {
        return static_cast<float>(std::clamp(*milli / 1000.0, 0.0, 16.0));
    }
    return 1.0f;
}

std::array<s32, 4> TransformedImageBounds(s32 x, s32 y, s32 rw, s32 rh, float degrees, float scale,
                                          float pivot_x, float pivot_y) {
    const float ax = static_cast<float>(x) + pivot_x, ay = static_cast<float>(y) + pivot_y;
    const float rad = degrees * 3.14159265f / 180.0f;
    const float c = std::cos(rad), s = std::sin(rad);
    float lo_x = std::numeric_limits<float>::max(), lo_y = lo_x;
    float hi_x = std::numeric_limits<float>::lowest(), hi_y = hi_x;
    for (const auto& [cx, cy] : {std::pair{x, y}, std::pair{x + rw, y}, std::pair{x, y + rh},
                                 std::pair{x + rw, y + rh}}) {
        const float dx = (static_cast<float>(cx) - ax) * scale;
        const float dy = (static_cast<float>(cy) - ay) * scale;
        const float px = ax + dx * c - dy * s, py = ay + dx * s + dy * c;
        lo_x = std::min(lo_x, px);
        hi_x = std::max(hi_x, px);
        lo_y = std::min(lo_y, py);
        hi_y = std::max(hi_y, py);
    }
    const auto lo = [](float v) {
        return static_cast<s32>(std::clamp(std::floor(v) - 1.0f, -65536.0f, 65536.0f));
    };
    const auto hi = [](float v) {
        return static_cast<s32>(std::clamp(std::ceil(v) + 1.0f, -65536.0f, 65536.0f));
    };
    return {lo(lo_x), lo(lo_y), hi(hi_x), hi(hi_y)};
}

u32 WidgetTint(const Widget& widget, const StateSnapshot& snapshot, u32 fallback) {
    if (!widget.tint_bind.empty() && !widget.tint_colors.empty()) {
        // Runtime 27: with tint_blend the float form of the bound value is read first (an int
        // point of the same name is the fallback), since SnapshotNumber would take the int form
        // and lose the fraction; without it the lookup is exactly as before.
        std::optional<f64> v;
        if (widget.tint_blend) {
            if (const auto f = snapshot.floats.find(widget.tint_bind); f != snapshot.floats.end()) {
                v = f->second;
            }
        }
        if (!v.has_value()) {
            v = SnapshotNumber(snapshot, widget.tint_bind);
        }
        // An eased bind (back_out) overshoots its ends a little: with tint_blend an index up to 1
        // beyond either end is clamped to the end colour; further out is a wrong bind, so it
        // keeps the fallback. Without tint_blend nothing changes (integer index, else fallback).
        const f64 last = static_cast<f64>(widget.tint_colors.size() - 1);
        if (widget.tint_blend && v.has_value() && *v >= -1.0 && *v <= last + 1.0) {
            v = std::clamp(*v, 0.0, last);
        }
        if (v.has_value() && *v >= 0.0 && *v < static_cast<f64>(widget.tint_colors.size())) {
            const size_t lo = static_cast<size_t>(*v);
            if (!widget.tint_blend) {
                return widget.tint_colors[lo];
            }
            // Runtime 27: index 2.25 = 75% colours[2] + 25% colours[3], per channel incl. alpha.
            const size_t hi = std::min(lo + 1, widget.tint_colors.size() - 1);
            const f64 frac = *v - static_cast<f64>(lo);
            const u32 a = widget.tint_colors[lo], b = widget.tint_colors[hi];
            if (a == b || frac <= 0.0) {
                return a;
            }
            u32 out = 0;
            for (u32 shift = 0; shift < 32; shift += 8) {
                const f64 ca = static_cast<f64>((a >> shift) & 0xFFu);
                const f64 cb = static_cast<f64>((b >> shift) & 0xFFu);
                const s64 c = std::clamp<s64>(std::llround(ca + (cb - ca) * frac), 0, 255);
                out |= static_cast<u32>(c) << shift;
            }
            return out;
        }
    }
    return widget.has_tint ? widget.tint : fallback;
}

s32 WidgetDrawOverhang(const Widget& widget, s32 rw, s32 rh, const StateSnapshot* snapshot) {
    if (widget.type != WidgetType::Image) {
        return 0;
    }
    s32 pad = 0;
    if (const ImageTransform t = WidgetImageTransform(widget, rw, rh, snapshot); t.active) {
        // Runtime 16: the transformed rect's box; a spin (or a bound angle read without a
        // snapshot) can take any angle, so then the circle the rect sweeps about the pivot.
        std::array<s32, 4> box{};
        if (widget.spin != 0.0f || (snapshot == nullptr && !widget.rotate_bind.empty())) {
            float radius = 0.0f;
            for (const auto& [cx, cy] : {std::pair{0.0f, 0.0f}, std::pair{1.0f, 0.0f},
                                         std::pair{0.0f, 1.0f}, std::pair{1.0f, 1.0f}}) {
                const float dx = cx * static_cast<float>(rw) - t.pivot_x;
                const float dy = cy * static_cast<float>(rh) - t.pivot_y;
                radius = std::max(radius, std::sqrt(dx * dx + dy * dy));
            }
            radius = radius * t.scale + 2.0f;
            box = {static_cast<s32>(std::floor(t.pivot_x - radius)),
                   static_cast<s32>(std::floor(t.pivot_y - radius)),
                   static_cast<s32>(std::ceil(t.pivot_x + radius)),
                   static_cast<s32>(std::ceil(t.pivot_y + radius))};
        } else {
            box = TransformedImageBounds(0, 0, rw, rh, t.degrees, t.scale, t.pivot_x, t.pivot_y);
        }
        pad = std::max({0, -box[0], -box[1], box[2] - rw, box[3] - rh});
    } else if (widget.spin != 0.0f && rw > 0 && rh > 0) {
        // DrawImageRegionRotated covers the rect's bounding circle (radius + 1) around its centre.
        const float hw = static_cast<float>(rw) * 0.5f, hh = static_cast<float>(rh) * 0.5f;
        const float radius = std::sqrt(hw * hw + hh * hh) + 1.0f;
        pad = static_cast<s32>(std::ceil(radius - std::min(hw, hh))) + 1;
    }
    if (widget.shake != 0.0f) {
        const s32 span = std::max(1, static_cast<s32>(std::lround(widget.shake)) * 2 + 1);
        pad += span / 2;
    }
    return pad;
}

namespace {
/// Per-font maxima over every glyph (advance, ascent above the baseline, descent below it, ink
/// past the pen), cached by font identity.
struct FontBounds {
    f32 advance{}, ascent{}, descent{}, overhang{};
};
FontBounds BoundsOf(const FontMetrics& font) {
    struct Cached {
        const FontMetrics* font{};
        size_t glyphs{}, extra{};
        u32 line_height{};
        FontBounds bounds;
    };
    static thread_local Cached cache;
    if (cache.font == &font && cache.glyphs == font.glyphs.size() &&
        cache.extra == font.extra.size() && cache.line_height == font.line_height) {
        return cache.bounds;
    }
    FontBounds b;
    const auto add = [&b](const FontGlyph& g) {
        b.advance = std::max(b.advance, static_cast<f32>(g.advance));
        b.ascent = std::max(b.ascent, static_cast<f32>(g.bearing_y));
        b.descent = std::max(b.descent, static_cast<f32>(g.h) - static_cast<f32>(g.bearing_y));
        b.overhang = std::max({b.overhang, static_cast<f32>(g.bearing_x) + g.w - g.advance,
                               -static_cast<f32>(g.bearing_x)});
    };
    for (const auto& g : font.glyphs) {
        add(g);
    }
    for (const auto& [c, g] : font.extra) {
        add(g);
    }
    cache = {&font, font.glyphs.size(), font.extra.size(), font.line_height, b};
    return b;
}
} // namespace

std::array<s32, 4> WidgetTextBounds(const Widget& widget, s32 x, s32 y, s32 rw, s32 rh,
                                    const StateSnapshot& snapshot, const Manifest& manifest,
                                    const FontMetrics* font, s32 canvas_w, s32 canvas_h) {
    // Runtime 17 auto_w: a label measured into its box (auto_box) draws its text at the box's
    // anchor; one still on its declared rect (no measuring scope) may grow a box around the
    // text: widen by everything that box can add.
    const std::array<s32, 4> auto_rect{x, y, rw, rh};
    const s32 rect_x = x, rect_y = y; // the rect's own origin (an explicit text pivot is from it)
    if (widget.auto_box && widget.type == WidgetType::Label) {
        const auto anchor = AutoBoxTextAnchor(widget, x, y, rw);
        x = anchor[0];
        y = anchor[1];
    }
    const auto with_auto_box = [&](std::array<s32, 4> b) {
        if (!widget.auto_w || (widget.type != WidgetType::Label &&
                               widget.type != WidgetType::Button)) {
            return b;
        }
        std::array<s32, 4> box = auto_rect;
        if (!widget.auto_box) {
            // The text's box widened by the padding (and a button's inset and border), and the
            // declared w as a minimum width on either side of the anchor.
            const s32 pad = std::max(0, widget.pad);
            const s32 grow_x =
                pad + std::max(0, widget.text_inset) + std::max(0, widget.border) + 2;
            const s32 grow_y = pad + std::max(0, widget.border) + 1;
            if (b[2] > 0 && b[3] > 0) {
                b = {b[0] - grow_x, b[1] - grow_y, b[2] + 2 * grow_x, b[3] + 2 * grow_y};
            }
            const s32 w = std::max(0, auto_rect[2]);
            box = {auto_rect[0] - w - grow_x, auto_rect[1] - grow_y, 2 * (w + grow_x),
                   std::max(0, auto_rect[3]) + 2 * grow_y};
        }
        if (b[2] <= 0 || b[3] <= 0) {
            return box;
        }
        const s32 x0 = std::min(b[0], box[0]), y0 = std::min(b[1], box[1]);
        const s32 x1 = std::max(b[0] + b[2], box[0] + box[2]);
        const s32 y1 = std::max(b[1] + b[3], box[1] + box[3]);
        return std::array<s32, 4>{x0, y0, x1 - x0, y1 - y0};
    };
    // The text the draw would show (its byte length bounds its glyph count); nullopt = unknown.
    std::optional<size_t> bytes;
    bool block = false;
    if (widget.type == WidgetType::Label) {
        const auto known = [](const std::string& ref) -> std::optional<size_t> {
            if (ref.starts_with("msbt:")) {
                return std::nullopt; // resolved off-thread by the text provider: size unknown
            }
            return ref.size();
        };
        const std::string* literal = nullptr;
        if (!widget.text_bind.empty()) {
            const auto bound = snapshot.ints.find(widget.text_bind);
            bytes = 0; // nothing shown unless a mapped entry exists
            if (bound != snapshot.ints.end() && bound->second != -1 && widget.text_map) {
                if (const auto m = widget.text_map->find(bound->second);
                    m != widget.text_map->end()) {
                    bytes = known(m->second);
                    literal = &m->second;
                }
            }
        } else if (!widget.text_src.empty()) {
            bytes = known(widget.text_src);
            literal = &widget.text_src;
        } else if (!widget.bind_text.empty()) {
            const auto text = snapshot.texts.find(widget.bind_text);
            bytes = text == snapshot.texts.end() ? size_t{1} : text->second.size();
            if (text != snapshot.texts.end()) {
                literal = &text->second;
            }
        } else {
            bytes = widget.text.size();
            literal = &widget.text;
        }
        if (widget.color_markup && bytes.has_value() && literal != nullptr) {
            *bytes -= TextMarkupBytes(*literal); // colour tags draw nothing
        }
        block =
            widget.wrap_width > 0 || literal == nullptr || literal->find('\n') != std::string::npos;
    } else if (widget.type == WidgetType::Button) {
        // The caption (a literal), at the anchor the Button case draws it from.
        if (widget.text.empty()) {
            return with_auto_box({0, 0, 0, 0});
        }
        bytes = widget.text.size();
        if (widget.align == 1) {
            x = x + rw / 2;
            y = y + (rh - widget.text_scale * 5) / 2;
        } else {
            x = x + widget.text_inset;
            y = y + widget.text_inset;
        }
    } else if (widget.type == WidgetType::Value) {
        size_t label = 20; // a formatted s64 (with sign) or a padded one
        if (!widget.table.empty()) {
            label = 0;
            if (const auto known = manifest.table_max_len.find(widget.table);
                known != manifest.table_max_len.end()) {
                label = known->second;
            } else if (const auto tbl = manifest.tables.find(widget.table);
                       tbl != manifest.tables.end()) {
                for (const auto& name : tbl->second) {
                    label = std::max(label, name.size());
                }
            }
        } else if (!widget.names.empty()) {
            label = 0;
            for (const auto& name : widget.names) {
                label = std::max(label, name.size());
            }
            label = std::max<size_t>(label, 20);
        }
        label = std::max<size_t>(label, static_cast<size_t>(std::max(0, widget.pad)));
        // Runtime 17 "group": one separator per three digits of the value (an s64, or zero-padded
        // to at most 40 characters, FormatGroupedNumber) and at most six in the maximum.
        const size_t value_digits = static_cast<size_t>(std::clamp(widget.pad, 19, 40));
        const size_t separators =
            widget.group ? ((value_digits - 1) / 3 + 6) * widget.group_sep.size() : 0;
        bytes = std::min<size_t>(127, widget.text.size() + label + widget.max_sep.size() + 20 +
                                          separators) +
                widget.suffix.size();
        if (widget.color_markup) {
            *bytes -=
                std::min(*bytes, TextMarkupBytes(widget.text) + TextMarkupBytes(widget.suffix));
        }
    } else {
        return {0, 0, 0, 0};
    }
    const s32 scale = std::max<s32>(1, widget.text_scale);
    const f32 wanted = static_cast<f32>(scale) * 5.0f;
    // Per-glyph advance and vertical ink, the larger of the game font and the built-in one.
    f32 adv = 4.0f * static_cast<f32>(scale);
    f32 above = 1.0f; // built-in glyphs: rows y .. y + 5 * scale
    f32 below = wanted + 1.0f;
    f32 slack = wanted;
    if (font != nullptr && font->line_height > 0) {
        const FontBounds b = BoundsOf(*font);
        const f32 ratio = wanted / static_cast<f32>(font->line_height);
        adv = std::max(adv, b.advance * ratio);
        above = std::max(above, b.ascent * ratio - wanted + 2.0f);
        below = std::max(below, wanted + b.descent * ratio + 2.0f);
        slack = std::max(slack, b.overhang * ratio + 2.0f);
    }
    // Inline icons: sized to the font's ascent, never wider than one em and a half per glyph.
    adv = std::max(adv, wanted * 1.5f);
    const s32 pitch = scale * 5 + (widget.line_gap >= 0 ? widget.line_gap : scale * 3);
    s32 width = 0;
    s32 lines = 1;
    if (!bytes.has_value()) {
        width = canvas_w;
        lines =
            widget.max_lines > 0 ? widget.max_lines : std::max(1, canvas_h / std::max(1, pitch));
    } else if (block) {
        width = widget.wrap_width > 0 ? widget.wrap_width
                                      : static_cast<s32>(std::ceil(adv * static_cast<f32>(*bytes)));
        lines = widget.max_lines > 0 ? widget.max_lines
                                     : static_cast<s32>(std::min<size_t>(*bytes + 1, 4096));
    } else {
        width = static_cast<s32>(std::ceil(adv * static_cast<f32>(*bytes)));
    }
    width = std::min(width, 4 * std::max(canvas_w, 1));
    const s32 pad = static_cast<s32>(std::ceil(slack));
    s32 x0 = x;
    if (widget.type == WidgetType::Button) {
        if (widget.align == 1) {
            x0 = x - width / 2 - 1;
        }
    } else if (widget.align == 1) {
        x0 = x - width / 2 - 1;
    } else if (widget.align == 2) {
        x0 = x - width - 1;
    }
    // Centered multiline text may extend above its anchor when the box is shorter than
    // the text. Include that ink in partial redraws as well as the space below the anchor.
    const s64 height = static_cast<s64>(lines - 1) * pitch + scale * 5;
    const s64 centered_above =
        widget.text_center_h > 0 ? std::max<s64>(0, (height - widget.text_center_h) / 2) : 0;
    const s32 top = static_cast<s32>(
        std::max<s64>(std::numeric_limits<s32>::min(),
                      static_cast<s64>(y) - static_cast<s64>(std::ceil(above)) - centered_above));
    const s64 bottom = static_cast<s64>(y) +
                       std::max<s64>(widget.text_center_h, static_cast<s64>(lines - 1) * pitch) +
                       static_cast<s64>(std::ceil(below));
    const s32 bottom_c = static_cast<s32>(std::min<s64>(bottom, static_cast<s64>(canvas_h) + 1));
    std::array<s32, 4> bound{x0 - pad, top, width + 2 * pad + 2, std::max(1, bottom_c - top)};
    // Runtime 27: text scaled up (scale_bind) paints the bound scaled about the pivot, so the
    // dirty box grows with it; a zoom of 1 or less leaves the box as it was.
    if (const float zoom = WidgetTextZoom(widget, &snapshot); zoom > 1.0f) {
        // The outline ring and the rising digits sit outside the text bound and scale with it.
        const s32 ring = std::max(0, widget.text_outline_px) + 1;
        const s32 lift = static_cast<s32>(std::ceil(std::fabs(widget.text_rise) * 32.0f));
        const double fx0 = static_cast<double>(bound[0]) - ring;
        const double fx1 = static_cast<double>(bound[0]) + bound[2] + ring;
        const double fy0 = static_cast<double>(bound[1]) - ring - lift;
        const double fy1 = static_cast<double>(bound[1]) + bound[3] + ring;
        const double s = zoom;
        double nx0, nx1, ny0, ny1;
        if (widget.has_pivot) {
            const double px = static_cast<double>(rect_x) + widget.pivot[0];
            const double py = static_cast<double>(rect_y) + widget.pivot[1];
            nx0 = px + (fx0 - px) * s;
            nx1 = px + (fx1 - px) * s;
            ny0 = py + (fy0 - py) * s;
            ny1 = py + (fy1 - py) * s;
        } else {
            // The default pivot is the middle of the measured text, somewhere inside the bound
            // (the text is no wider than it): any pivot in it moves each side out by at most
            // (s - 1) * half the width. A single unfitted line has its vertical middle known.
            const double ex = (s - 1.0) * (fx1 - fx0) * 0.5;
            nx0 = fx0 - ex;
            nx1 = fx1 + ex;
            if (!block && bytes.has_value() && !widget.fit_text) {
                const double py =
                    static_cast<double>(y) +
                    (widget.type == WidgetType::Label || widget.type == WidgetType::Value
                         ? (widget.text_center_h > 0 ? widget.text_center_h / 2.0 : wanted / 2.0)
                         : wanted / 2.0);
                ny0 = py + (fy0 - py) * s;
                ny1 = py + (fy1 - py) * s;
                ny0 = std::min(ny0, fy0);
                ny1 = std::max(ny1, fy1);
            } else {
                const double ey = (s - 1.0) * (fy1 - fy0);
                ny0 = fy0 - ey;
                ny1 = fy1 + ey;
            }
        }
        // Keep the 1x box too (a pivot outside it), and two pixels for rounding.
        nx0 = std::min(nx0, fx0) - 2.0;
        ny0 = std::min(ny0, fy0) - 2.0;
        nx1 = std::max(nx1, fx1) + 2.0;
        ny1 = std::max(ny1, fy1) + 2.0;
        constexpr double lim = 1.0e9;
        const s32 bx0 = static_cast<s32>(std::clamp(std::floor(nx0), -lim, lim));
        const s32 by0 = static_cast<s32>(std::clamp(std::floor(ny0), -lim, lim));
        const s32 bx1 = static_cast<s32>(std::clamp(std::ceil(nx1), -lim, lim));
        const s32 by1 = static_cast<s32>(std::clamp(std::ceil(ny1), -lim, lim));
        bound = {bx0, by0, bx1 - bx0, by1 - by0};
    }
    return with_auto_box(bound);
}

std::array<s32, 4> WidgetPaintBounds(const Widget& widget, s32 x, s32 y, s32 rw, s32 rh,
                                     const StateSnapshot& snapshot, const Manifest& manifest,
                                     const FontMetrics* font, s32 canvas_w, s32 canvas_h) {
    if (widget.type == WidgetType::Pips) {
        // A run of pips starts at the rect and continues right, one per point of the maximum
        // (clamped exactly as the Pips case clamps it): far past a rect sized for one pip.
        const s64 value = widget.bind.empty() ? 0 : snapshot.GetInt(widget.bind);
        const s64 maximum = widget.max_bind.empty()
                                ? widget.max_const
                                : snapshot.GetInt(widget.max_bind, widget.max_const);
        const s64 total = std::clamp<s64>(maximum > 0 ? maximum : value, 0, MaxPips);
        if (total <= 0) {
            return {0, 0, 0, 0};
        }
        // Sprite pips: rect-sized sprites every rect width + gap (8) px.
        const s32 sw = std::max(0, widget.rect[2]), sh = std::max(0, widget.rect[3]);
        const s32 sprite_w =
            static_cast<s32>(total - 1) * (sw + (widget.gap >= 0 ? widget.gap : 8)) + sw;
        // Drawn pips: squares of max(4, rh), every pip + gap (pip / 3) px (from the resolved
        // rect).
        const s32 pip = std::max(4, rh);
        const s32 box_w =
            static_cast<s32>(total) * (pip + (widget.gap >= 0 ? widget.gap : pip / 3));
        const s32 x0 = std::min(x, widget.rect[0]);
        const s32 y0 = std::min(y, widget.rect[1]);
        const s32 x1 = std::max(x + box_w, widget.rect[0] + sprite_w);
        const s32 y1 = std::max(y + pip, widget.rect[1] + sh);
        return {x0, y0, x1 - x0, y1 - y0};
    }
    return WidgetTextBounds(widget, x, y, rw, rh, snapshot, manifest, font, canvas_w, canvas_h);
}

namespace {
bool NeedBindHidden(const std::string& bind, const StateSnapshot& snapshot,
                    const std::string& held_point = {}) {
    if (bind.empty())
        return false;
    const bool negated = bind.front() == '!';
    const std::string negated_key = negated ? bind.substr(1) : std::string{};
    const std::string& key = negated ? negated_key : bind;
    if (!held_point.empty() && key == held_point)
        return false;
    const auto value = SnapshotNumber(snapshot, key);
    const bool nonzero = value.has_value() && *value != 0.0;
    return negated ? nonzero : !nonzero;
}
} // namespace

/// Widgets hidden by their hide_bind gate are neither drawn nor tappable; one answer for both.
bool WidgetHidden(const Widget& widget, const StateSnapshot& snapshot) {
    if (widget.anim && !GateOpen(widget.anim->gate, snapshot)) {
        return true;
    }
    if (NeedBindHidden(widget.need_bind, snapshot))
        return true;
    if (widget.hide_bind.empty()) {
        return false;
    }
    const s64 hv = snapshot.GetInt(widget.hide_bind);
    return hv < widget.keep_min || hv > widget.keep_max ||
           (widget.hide_eq_on && hv == widget.hide_eq);
}

bool WidgetHiddenHolding(const Widget& widget, const StateSnapshot& snapshot,
                         const std::string& held_point) {
    // The held point reads as it did while the group was open: a need gate on it passes, a hide
    // gate on it does not hide (the group only closes because that point changed).
    if (NeedBindHidden(widget.need_bind, snapshot, held_point))
        return true;
    if (widget.hide_bind.empty() || widget.hide_bind == held_point) {
        return false;
    }
    const s64 hv = snapshot.GetInt(widget.hide_bind);
    return hv < widget.keep_min || hv > widget.keep_max ||
           (widget.hide_eq_on && hv == widget.hide_eq);
}

std::array<s32, 4> AnimGroupBox(const std::vector<Widget>& widgets, const std::string& key,
                                bool canvas_alt) {
    s32 x0 = std::numeric_limits<s32>::max(), y0 = x0;
    s32 x1 = std::numeric_limits<s32>::min(), y1 = x1;
    const auto add = [&](const std::array<s32, 4>& r) {
        x0 = std::min(x0, r[0]);
        y0 = std::min(y0, r[1]);
        x1 = std::max(x1, r[0] + r[2]);
        y1 = std::max(y1, r[1] + r[3]);
    };
    const std::array<s32, 4>* fixed = nullptr;
    for (const auto& w : widgets) {
        if (!w.anim || w.anim->key != key) {
            continue;
        }
        if (canvas_alt && w.anim->box_alt) {
            return *w.anim->box_alt;
        }
        if (w.anim->has_box && !fixed) {
            if (!canvas_alt) {
                return w.anim->box;
            }
            fixed = &w.anim->box;
        }
        if (w.rect[2] <= 0 || w.rect[3] <= 0) {
            continue;
        }
        add(w.rect);
    }
    if (fixed) {
        add(*fixed);
    }
    if (x1 <= x0 || y1 <= y0) {
        return {0, 0, 0, 0};
    }
    return {x0, y0, x1 - x0, y1 - y0};
}

bool AnimGroupHolds(const std::array<s32, 4>& box, const Widget& widget) {
    const auto& r = widget.rect;
    const bool sized = r[2] > 0 && r[3] > 0;
    if (!sized && (widget.type == WidgetType::Rect || widget.type == WidgetType::Image)) {
        return false; // spans the canvas (RenderPage's unsized background / title icon)
    }
    const s32 w = std::max(0, r[2]), h = std::max(0, r[3]);
    return r[0] >= box[0] && r[1] >= box[1] && r[0] + w <= box[0] + box[2] &&
           r[1] + h <= box[1] + box[3];
}

std::array<s32, 4> AnimGroupDrawBox(const WidgetAnim& anim, const std::array<s32, 4>& box) {
    const s32 d = static_cast<s32>(anim.dist);
    if (d <= 0 || box[2] <= 0 || box[3] <= 0) {
        return box;
    }
    switch (anim.from) {
    case WidgetAnim::From::Right:
        return {box[0], box[1], box[2] + d, box[3]};
    case WidgetAnim::From::Left:
        return {box[0] - d, box[1], box[2] + d, box[3]};
    case WidgetAnim::From::Top:
        return {box[0], box[1] - d, box[2], box[3] + d};
    case WidgetAnim::From::Bottom:
        return {box[0], box[1], box[2], box[3] + d};
    case WidgetAnim::From::Fade:
    case WidgetAnim::From::Widget:
    default:
        return box;
    }
}

void AnimGroupPose(const WidgetAnim& anim, const std::array<s32, 4>& box,
                   const std::array<s32, 4>& origin_box, float e, RenderAnimGroup& rg) {
    const float hidden_part = 1.0f - e;
    // A dist slide travels dist px and fades as it goes (its widgets would otherwise pop in dist
    // px away); without dist it travels the whole box, sliding in from the box edge.
    const bool short_slide = anim.dist > 0;
    const auto travel = [&](s32 box_side) {
        const float span =
            short_slide ? static_cast<float>(anim.dist) : static_cast<float>(box_side);
        return static_cast<s32>(std::lround(span * hidden_part));
    };
    switch (anim.from) {
    case WidgetAnim::From::Right:
        rg.dx = travel(box[2]);
        break;
    case WidgetAnim::From::Left:
        rg.dx = -travel(box[2]);
        break;
    case WidgetAnim::From::Top:
        rg.dy = -travel(box[3]);
        break;
    case WidgetAnim::From::Bottom:
        rg.dy = travel(box[3]);
        break;
    case WidgetAnim::From::Fade:
        rg.alpha = e;
        break;
    case WidgetAnim::From::Widget: {
        // Grows out of / shrinks into origin_box: the widgets keep their real (final)
        // rect and only the clip box lerps from the origin to the group's own box, so the
        // group appears to expand from the origin widget rather than a straight edge --
        // at zero extra per-frame cost over the box-redraw every other style already pays
        // (no pixel scaling: it is the same "redraw the box, clipped" draw as the other
        // styles, just clipped to a smaller, moving rect while e < 1).
        const auto& o = origin_box;
        // The clip never leaves the group box: an overshooting easing (back_out) is clamped.
        const auto lerp = [t = std::clamp(e, 0.0f, 1.0f)](s32 a, s32 b) {
            return static_cast<s32>(
                std::lround(static_cast<float>(a) + static_cast<float>(b - a) * t));
        };
        rg.box = {lerp(o[0], box[0]), lerp(o[1], box[1]), lerp(o[2], box[2]), lerp(o[3], box[3])};
        return;
    }
    }
    if (short_slide && anim.from != WidgetAnim::From::Fade) {
        rg.alpha = e;
    }
}

std::optional<std::array<s32, 4>> WidgetRectById(const std::vector<Widget>& widgets,
                                                 const std::string& id) {
    if (id.empty()) {
        return std::nullopt;
    }
    for (const auto& w : widgets) {
        if (w.id == id) {
            return w.rect;
        }
    }
    return std::nullopt;
}

} // namespace Core::Mods
