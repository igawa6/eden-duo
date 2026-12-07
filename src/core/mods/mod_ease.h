// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

// Runtime 27 eased values: the pure math of the derived "ease" and "pulse" forms. No ModRuntime,
// no clock reads (the caller passes `now`), so tests drive time directly. ModRuntime::
// EvaluateDerived (mod_state.cpp) keeps one EaseState per entry, steps it with the steady clock,
// and publishes the result like any derived value.
//
//   ease:  follows its source. A changed source moves the shown value from where it is now to the
//          new one over `ms` with the entry's easing; a change mid-move restarts from the shown
//          value. First sight of the source (or its return after missing) is a jump.
//   pulse: rests at `from`; a changed source (not first sight) plays from -> peak over the first
//          `peak_at` of `ms` (the entry's easing) and peak -> from over the rest (ease_in_out).

#pragma once

#include <chrono>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "common/common_types.h"
#include "core/mods/mod_easing.h"
#include "core/mods/mod_types_points.h"

namespace Core::Mods {

struct EaseState {
    using Clock = std::chrono::steady_clock;
    bool seen{false};   ///< the source has been read since it was last missing
    bool active{false}; ///< a move / pulse is in progress
    /// What the page should treat as "still moving": active, or finished on this very step (so
    /// the settled frame is published once before the page goes idle).
    bool moving{false};
    f64 target{0.0}; ///< the last source value
    f64 from{0.0};   ///< ease: the value shown when the current move started
    f64 shown{0.0};  ///< the unrounded value of the last step
    Clock::time_point start{};
};

namespace EaseDetail {
[[nodiscard]] inline f64 Finish(const DerivedPoint& d, f64 v) {
    if (d.floor) {
        return std::floor(v);
    }
    if (d.round) {
        return std::round(v);
    }
    return v;
}
[[nodiscard]] inline f64 ElapsedMs(const EaseState& st, EaseState::Clock::time_point now) {
    return std::max(0.0, std::chrono::duration<f64, std::milli>(now - st.start).count());
}
} // namespace EaseDetail

/// The pulse curve at `t` = elapsed / ms (0..1): from at 0, peak at peak_at, from again at 1.
[[nodiscard]] inline f64 PulseCurve(const DerivedPoint& d, f64 t) {
    const f64 peak_at = std::clamp(d.pulse_peak_at, 0.0, 1.0);
    const f64 span = d.pulse_peak - d.pulse_from;
    t = std::clamp(t, 0.0, 1.0);
    if (t < peak_at) {
        return d.pulse_from +
               span * static_cast<f64>(ApplyEasing(d.motion_easing, static_cast<float>(t / peak_at)));
    }
    if (t >= 1.0 || peak_at >= 1.0) {
        return d.pulse_from;
    }
    const f64 u = (t - peak_at) / (1.0 - peak_at);
    return d.pulse_from +
           span * (1.0 - static_cast<f64>(ApplyEasing(Easing::EaseInOut, static_cast<float>(u))));
}

/// One step of an ease entry. `source` is the source's current value (nullopt = missing, which
/// publishes nothing and forgets the state). Returns the value to publish (floor / round applied);
/// `st.moving` tells whether the value is still changing.
[[nodiscard]] inline std::optional<f64> EaseStep(EaseState& st, std::optional<f64> source,
                                                 EaseState::Clock::time_point now,
                                                 const DerivedPoint& d) {
    if (!source || !std::isfinite(*source)) {
        st = EaseState{};
        return std::nullopt;
    }
    const f64 src = *source;
    if (!st.seen) {
        st = EaseState{};
        st.seen = true;
        st.target = st.from = st.shown = src;
        return EaseDetail::Finish(d, src);
    }
    f64 cur = st.shown;
    bool settled = false;
    if (st.active) {
        const f64 ms = static_cast<f64>(d.motion_ms);
        const f64 elapsed = EaseDetail::ElapsedMs(st, now);
        if (elapsed >= ms) {
            cur = st.target;
            st.active = false;
            settled = true;
        } else {
            const f64 e = static_cast<f64>(
                ApplyEasing(d.motion_easing, static_cast<float>(elapsed / ms)));
            cur = st.from + (st.target - st.from) * e;
        }
    }
    if (src != st.target) {
        // A new target: start from what is on screen now (also when it arrives mid-move).
        st.from = cur;
        st.target = src;
        st.start = now;
        st.active = d.motion_ms > 0;
        settled = false;
        cur = st.active ? cur : src;
    }
    st.shown = cur;
    st.moving = st.active || settled;
    return EaseDetail::Finish(d, cur);
}

/// One step of a pulse entry. A missing source publishes `from` (and the next sight is a first
/// sight again, so no pulse).
[[nodiscard]] inline std::optional<f64> PulseStep(EaseState& st, std::optional<f64> source,
                                                  EaseState::Clock::time_point now,
                                                  const DerivedPoint& d) {
    if (!source || !std::isfinite(*source)) {
        st = EaseState{};
        return EaseDetail::Finish(d, d.pulse_from);
    }
    const f64 src = *source;
    if (!st.seen) {
        st = EaseState{};
        st.seen = true;
        st.target = src;
        st.shown = d.pulse_from;
        return EaseDetail::Finish(d, d.pulse_from);
    }
    if (src != st.target) {
        // A change during a pulse replays it from rest.
        st.target = src;
        st.start = now;
        st.active = d.motion_ms > 0;
    }
    f64 cur = d.pulse_from;
    bool settled = false;
    if (st.active) {
        const f64 ms = static_cast<f64>(d.motion_ms);
        const f64 elapsed = EaseDetail::ElapsedMs(st, now);
        if (elapsed >= ms) {
            st.active = false;
            settled = true;
        } else {
            cur = PulseCurve(d, elapsed / ms);
        }
    }
    st.shown = cur;
    st.moving = st.active || settled;
    return EaseDetail::Finish(d, cur);
}

/// True when `name` is published by an ease / pulse entry of `list`.
[[nodiscard]] inline bool IsMotionDerived(const std::vector<DerivedPoint>& list,
                                          const std::string& name) {
    for (const auto& d : list) {
        if (d.IsMotion() && d.name == name) {
            return true;
        }
    }
    return false;
}

} // namespace Core::Mods
