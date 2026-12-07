// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
// Runtime 27: the "restart_module" action (ActionKind::RestartModule, mod_actions.cpp): the
// manifest parser accepts the kind, an unknown kind is still dropped (what an older runtime does
// with it, so a package declares min_runtime 27), and the pure pieces of the restart
// (mod_restart.h): the pending flag, the repeat guard, the page the error bind left, and the
// re-arm of the "module_error" bind. No ModRuntime: these also run in the Peanuts harness.

#include <cstddef>
#include <cstdint>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_restart.h"
#include "core/mods/mod_runtime.h"

using namespace Core::Mods;

namespace {
/// Same fields as ModRuntime::PageBindState (private there); RearmBind is a template on them.
struct FakeBindState {
    bool armed{false};
    bool last_equal{false};
    bool pending{false};
    bool pending_equal{false};
};
} // namespace

TEST_CASE("DSMod runtime 27: version", "[dsmod][runtime27][restart_module]") {
    REQUIRE(DualScreenRuntimeVersion >= 27);
}

TEST_CASE("DSMod runtime 27: restart_module manifest key", "[dsmod][runtime27][restart_module]") {
    const auto json = nlohmann::json::parse(R"({"format":1,"min_runtime":27,
        "pages":[{"id":"p","widgets":[]},{"id":"err","widgets":[]}],
        "actions":{"retry":{"kind":"restart_module"},
                   "bogus":{"kind":"restart_module_next_year"}}})");
    Manifest m;
    REQUIRE(ParseDualScreenManifest(json, m));
    REQUIRE(m.actions.count("retry") == 1);
    REQUIRE(m.actions.at("retry").kind == ActionKind::RestartModule);
    // An unknown kind is dropped without an error: this is what a runtime before 27 does with
    // "restart_module", which is why the package must say min_runtime 27.
    REQUIRE(m.actions.count("bogus") == 0);
    REQUIRE(PackageMinRuntime(&json, nullptr) == 27);
}

TEST_CASE("DSMod runtime 27: pending flag and the repeat guard", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    State s;
    REQUIRE(Poll(s, 10, true) == Decision::Idle); // nothing requested
    Request(s);
    Request(s); // two presses in one tick are one request
    REQUIRE(Poll(s, 10, true) == Decision::Run);
    REQUIRE(Poll(s, 11, true) == Decision::Idle); // consumed: exactly one restart
    // The restart failed again at once and the user presses again: it waits out the gap.
    Request(s);
    REQUIRE(Poll(s, 11, true) == Decision::Wait);
    REQUIRE(s.pending);
    REQUIRE(Poll(s, 10 + MinGapTicks - 1, true) == Decision::Wait);
    REQUIRE(Poll(s, 10 + MinGapTicks, true) == Decision::Run);
    REQUIRE_FALSE(s.pending);
    REQUIRE(Poll(s, 10 + MinGapTicks + 1, true) == Decision::Idle); // never loops by itself
}

TEST_CASE("DSMod runtime 27: no failed module means nothing happens", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    State s;
    Request(s);
    REQUIRE(Poll(s, 5, false) == Decision::Ignore); // healthy module, or a package with none
    REQUIRE_FALSE(s.pending);
    REQUIRE_FALSE(s.ran_once); // an ignored request does not start the repeat gap
    Request(s);
    REQUIRE(Poll(s, 6, true) == Decision::Run);
}

TEST_CASE("DSMod runtime 27: the page the error bind left", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    State s;
    REQUIRE(LeavePage(s, 4) == 0); // unknown: the start page
    NoteErrorBind(s, 2, 2, true);  // the bind did not change page: nothing remembered
    REQUIRE(LeavePage(s, 4) == 0);
    NoteErrorBind(s, 2, 3, true);
    REQUIRE(LeavePage(s, 4) == 2);
    REQUIRE(LeavePage(s, 2) == 0); // the manifest shrank: back to the start page
}

TEST_CASE("DSMod runtime 27: the module_error bind re-arms", "[dsmod][runtime27][restart_module]") {
    FakeBindState st{.armed = false, .last_equal = true, .pending = true, .pending_equal = true};
    ModuleRestart::RearmBind(st, 1.0); // bind: module_error == 1
    REQUIRE(st.armed);
    REQUIRE_FALSE(st.last_equal); // healthy now: a new 0 -> 1 change fires when_equal again
    REQUIRE_FALSE(st.pending);
    FakeBindState inverse;
    ModuleRestart::RearmBind(inverse, 0.0); // bind: module_error == 0
    REQUIRE(inverse.last_equal);
}

TEST_CASE("DSMod runtime 27: the healthy-side bind firing is not remembered", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    State s;
    NoteErrorBind(s, 2, 3, true); // into the error page from page 2
    NoteErrorBind(s, 3, 0, false); // module_error back to 0: the other branch, error page -> 0
    REQUIRE(LeavePage(s, 4) == 2); // still page 2, not the error page
    State fresh;
    NoteErrorBind(fresh, 3, 0, false);
    REQUIRE(fresh.return_page == NoPage);
}

TEST_CASE("DSMod runtime 27: a failed restart stays on the error page", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    REQUIRE(Succeeded(true, true));
    REQUIRE_FALSE(Succeeded(false, false)); // failed again: error set, no instance
    REQUIRE_FALSE(Succeeded(false, true));
    REQUIRE_FALSE(Succeeded(true, false)); // no error text but nothing running
}

namespace {
struct FakeFont {
    bool font_ready{true};
    std::uint32_t font_module_attempts{7};
    std::uint64_t font_retry_tick{99};
    bool font_redecode{true};
};
} // namespace

TEST_CASE("DSMod runtime 27: the font is reset only after a good restart", "[dsmod][runtime27][restart_module]") {
    using namespace ModuleRestart;
    REQUIRE_FALSE(FontNeedsReset(false, false)); // failed restart: untouched
    REQUIRE_FALSE(FontNeedsReset(true, true));   // a decoded font keeps drawing
    REQUIRE(FontNeedsReset(true, false));        // never decoded: ask again
    FakeFont f;
    ResetFontState(f.font_ready, f.font_module_attempts, f.font_retry_tick, f.font_redecode);
    REQUIRE_FALSE(f.font_ready);
    REQUIRE(f.font_module_attempts == 0);
    REQUIRE(f.font_retry_tick == 0);
    REQUIRE_FALSE(f.font_redecode);
}
