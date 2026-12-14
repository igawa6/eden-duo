// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

// Animation timing curves, shared by group / page / cross-fade animations (mod_types_page.h,
// mod_pages.cpp, mod_ui.cpp) and the runtime 27 derived ease / pulse values (mod_ease.h).
#pragma once

#include <algorithm>

#include "common/common_types.h"

namespace Core::Mods {

/// Animation timing curves (cubic). Runtime 27 adds BackOut (overshoots 1 once, about 10% at 58%
/// of the time, settles on 1). Every "easing" key takes it, and the overshoot shows only where the
/// curve drives a position:
///   - derived "ease" / "pulse": the value passes its target and comes back (a Bar clamps its fill
///     to the bar).
///   - widget "anim" slides (right / left / top / bottom): the group moves past its rest by up to
///     about 10% of its box and comes back; it is still clipped to the group box, so the leading
///     edge is cut there and the trailing edge uncovers a strip of the box for those frames.
///   - widget "anim" "widget:<id>": the clip rect grows past the group box by the same share (the
///     group's own redraw still covers the group box only).
///   - widget "anim" "fade", page transitions (slide / grow / shrink / fade, from an action or a
///     page bind): clamped to 0..1, so they reach the end at about 37% of the time and hold there.
enum class Easing : u8 { Linear, EaseIn, EaseOut, EaseInOut, BackOut };
[[nodiscard]] inline float ApplyEasing(Easing easing, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    switch (easing) {
    case Easing::EaseIn:
        return t * t * t;
    case Easing::EaseOut: {
        const float u = 1.0f - t;
        return 1.0f - u * u * u;
    }
    case Easing::EaseInOut:
        return t < 0.5f
                   ? 4.0f * t * t * t
                   : 1.0f - (-2.0f * t + 2.0f) * (-2.0f * t + 2.0f) * (-2.0f * t + 2.0f) / 2.0f;
    case Easing::BackOut: {
        // Runtime 27: the usual "back out" curve, c1 = 1.70158 (about 10% overshoot).
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        const float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    case Easing::Linear:
    default:
        return t;
    }
}

} // namespace Core::Mods
