// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// The guards shared by every path that shuts a game module down and loads one again: the console
/// "reload" (ReloadManifest) and the "restart_module" action (runtime 27, PollModuleRestart).
/// ModRuntime::ModuleSwapHold reads the runtime's state under guest_bridge_mutex and asks Check;
/// the shutdown then runs inside RunWithGuestStopped. Check needs no ModRuntime (tests call it).
namespace Core::Mods::ModuleSwap {

enum class Hold {
    None,           ///< nothing in the way: the module may be shut down and loaded again
    HooksInstalled, ///< guest hooks are installed through the mailbox: only a game restart swaps
    BridgeBusy,     ///< a guest call is in flight or a spy is armed: retry once it completes
};

/// `mailbox_installed`: System::GetDualScreenGuestMailbox() has a non-zero size. `call_idle`:
/// call_state is CallState::Idle. `spies_armed`: spy_armed is not empty.
[[nodiscard]] inline Hold Check(bool mailbox_installed, bool call_idle, bool spies_armed) {
    if (mailbox_installed) {
        return Hold::HooksInstalled;
    }
    if (!call_idle || spies_armed) {
        return Hold::BridgeBusy;
    }
    return Hold::None;
}

} // namespace Core::Mods::ModuleSwap
