// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Runtime 27: the pure parts of the "restart_module" action (ActionKind::RestartModule). The
// action only sets a flag; ModRuntime::PollModuleRestart (mod_module_host.cpp) asks these helpers
// on the next tick what to do. No ModRuntime, no Core::System: the helpers also run in tests.

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace Core::Mods::ModuleRestart {

/// Ticks that must pass between two restarts. A restart that fails again at once leaves the
/// error up; a second request inside this gap waits instead of reloading the module every tick.
inline constexpr std::uint64_t MinGapTicks = 60;

inline constexpr std::size_t NoPage = static_cast<std::size_t>(-1);

struct State {
    bool pending{false};  ///< a "restart_module" action ran since the last poll
    bool ran_once{false}; ///< a restart has run (last_tick is meaningful)
    std::uint64_t last_tick{0};
    /// The page the "module_error" page bind switched away from (NoPage = never seen one).
    std::size_t return_page{NoPage};
};

enum class Decision {
    Idle,   ///< nothing was requested
    Ignore, ///< requested, but the module has no error to clear: dropped
    Wait,   ///< requested too soon after the last restart: stays pending
    Run,    ///< shut down, clear the error, initialise again
};

/// The action handler: a flag and nothing else. Two presses in one tick are one request.
inline void Request(State& s) {
    s.pending = true;
}

/// `has_error`: module_error is set and no module instance is running (the state the error page
/// is shown in). A healthy module, or a package without a module, has no error: never restarted.
[[nodiscard]] inline Decision Poll(State& s, std::uint64_t tick, bool has_error) {
    if (!s.pending) {
        return Decision::Idle;
    }
    if (!has_error) {
        s.pending = false;
        return Decision::Ignore;
    }
    if (s.ran_once && tick - s.last_tick < MinGapTicks) {
        return Decision::Wait;
    }
    s.pending = false;
    s.ran_once = true;
    s.last_tick = tick;
    return Decision::Run;
}

/// Remember the page an error bind left (only when it really switched pages).
inline void NoteErrorBind(State& s, std::size_t from_page, std::size_t to_page) {
    if (from_page != to_page) {
        s.return_page = from_page;
    }
}

/// Where the restart leaves the error page: the page the error bind came from when it is known
/// and still exists, else the package's start page (index 0).
[[nodiscard]] inline std::size_t LeavePage(const State& s, std::size_t page_count) {
    return s.return_page != NoPage && s.return_page < page_count ? s.return_page : 0;
}

/// Re-arm one page bind on "module_error" after a restart: armed, as if the module were healthy
/// (point 0), no edge queued. `when_equal` fires again on the next 0 -> equals change, including
/// a restart that fails at once (the user lands on the error page again).
template <class BindState>
void RearmBind(BindState& st, double equals) {
    st.armed = true;
    st.last_equal = std::fabs(0.0 - equals) < 0.5;
    st.pending = false;
}

} // namespace Core::Mods::ModuleRestart
