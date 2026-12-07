// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

// Animation timing curves, shared by group / page / cross-fade animations (mod_types_page.h,
// mod_pages.cpp, mod_ui.cpp) and the runtime 26 derived ease / pulse values (mod_ease.h).
#pragma once

#include <algorithm>

#include "common/common_types.h"

namespace Core::Mods {

/// Animation timing curves (cubic). Runtime 26 adds BackOut (overshoots 1 once, settles on 1).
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
        // Runtime 26: the usual "back out" curve, c1 = 1.70158 (about 10% overshoot).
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
