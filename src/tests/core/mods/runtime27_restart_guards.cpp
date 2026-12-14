// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/file_sys/vfs/vfs_vector.h"
#include "core/mods/mod_module.h"
#include "core/mods/mod_module_swap.h"
#include "core/mods/mod_restart.h"

using namespace Core::Mods;

namespace {
constexpr u64 TitleId = 0x0100000000000001ULL;

/// A package that requires a native reader and ships none: GameModule::Load fails every time.
FileSys::VirtualDir FailingPackage() {
    const std::string manifest =
        R"({"format":1,"title_id":"0100000000000001","requires_module":true})";
    const auto file = std::make_shared<FileSys::VectorVfsFile>(
        std::vector<u8>{manifest.begin(), manifest.end()}, "manifest.json");
    return std::make_shared<FileSys::VectorVfsDirectory>(
        std::vector<FileSys::VirtualFile>{file}, std::vector<FileSys::VirtualDir>{}, "dualscreen");
}

/// ModRuntime::PollModuleRestart's state and its two callbacks, around a module that fails.
struct FailingHost {
    FileSys::VirtualDir assets = FailingPackage();
    std::string module_error;
    std::unique_ptr<GameModule> module;
    ModuleRestart::State restart;
    ModuleSwap::Hold hold{ModuleSwap::Hold::None};
    bool guest_stops{true};
    int shutdowns{0};
    int starts{0};

    void Start() {
        ++starts;
        module_error.clear();
        module = GameModule::Load(assets, TitleId, "AAAAAAAAAAAAAAAA", module_error);
    }

    ModuleRestart::Decision Tick(std::uint64_t tick) {
        const bool has_error = !module_error.empty() && !module;
        return ModuleRestart::Step(
            restart, tick, has_error, hold,
            [this] {
                if (!guest_stops) {
                    return false;
                }
                ++shutdowns;
                module.reset();
                return true;
            },
            [this] { Start(); });
    }
};
} // namespace

TEST_CASE("DSMod runtime 27: the swap guards", "[dsmod][runtime27][restart_module]") {
    using ModuleSwap::Check;
    using ModuleSwap::Hold;
    REQUIRE(Check(false, true, false) == Hold::None);
    REQUIRE(Check(true, true, false) == Hold::HooksInstalled);
    REQUIRE(Check(true, false, true) == Hold::HooksInstalled);
    REQUIRE(Check(false, false, false) == Hold::BridgeBusy);
    REQUIRE(Check(false, true, true) == Hold::BridgeBusy);
}

TEST_CASE("DSMod runtime 27: a module that fails to start is retried", "[dsmod][runtime27][restart_module]") {
    using ModuleRestart::Decision;
    FailingHost host;
    host.Start();
    REQUIRE_FALSE(host.module);
    REQUIRE(host.module_error.find("required reader") != std::string::npos);
    const std::string first_error = host.module_error;

    ModuleRestart::Request(host.restart);
    REQUIRE(host.Tick(100) == Decision::Run);
    REQUIRE(host.shutdowns == 1);
    REQUIRE(host.starts == 2);
    REQUIRE_FALSE(host.module);
    REQUIRE(host.module_error == first_error);
    REQUIRE_FALSE(ModuleRestart::Succeeded(host.module_error.empty(), host.module != nullptr));

    ModuleRestart::Request(host.restart);
    REQUIRE(host.Tick(101) == Decision::Wait);
    REQUIRE(host.starts == 2);
    REQUIRE(host.Tick(100 + ModuleRestart::MinGapTicks) == Decision::Run);
    REQUIRE(host.starts == 3);
    REQUIRE(host.Tick(100 + ModuleRestart::MinGapTicks + 1) == Decision::Idle);
    REQUIRE(host.starts == 3);
}

TEST_CASE("DSMod runtime 27: a busy guest bridge holds the restart", "[dsmod][runtime27][restart_module]") {
    using ModuleRestart::Decision;
    FailingHost host;
    host.Start();
    host.hold = ModuleSwap::Hold::BridgeBusy;
    ModuleRestart::Request(host.restart);
    REQUIRE(host.Tick(10) == Decision::Held);
    REQUIRE(host.Tick(11) == Decision::Held);
    REQUIRE(host.restart.pending);
    REQUIRE_FALSE(host.restart.ran_once);
    REQUIRE(host.shutdowns == 0);
    REQUIRE(host.starts == 1);

    host.hold = ModuleSwap::Hold::None;
    REQUIRE(host.Tick(12) == Decision::Run);
    REQUIRE(host.shutdowns == 1);
    REQUIRE(host.starts == 2);
}

TEST_CASE("DSMod runtime 27: installed guest hooks refuse the restart", "[dsmod][runtime27][restart_module]") {
    using ModuleRestart::Decision;
    FailingHost host;
    host.Start();
    host.hold = ModuleSwap::Hold::HooksInstalled;
    ModuleRestart::Request(host.restart);
    REQUIRE(host.Tick(10) == Decision::Refuse);
    REQUIRE_FALSE(host.restart.pending);
    REQUIRE(host.Tick(11) == Decision::Idle);
    REQUIRE(host.shutdowns == 0);
    REQUIRE(host.starts == 1);
    REQUIRE_FALSE(host.module_error.empty());
}

TEST_CASE("DSMod runtime 27: a busy guest suspension defers the restart", "[dsmod][runtime27][restart_module]") {
    using ModuleRestart::Decision;
    FailingHost host;
    host.Start();
    host.guest_stops = false;
    ModuleRestart::Request(host.restart);
    REQUIRE(host.Tick(10) == Decision::Deferred);
    REQUIRE(host.restart.pending);
    REQUIRE_FALSE(host.restart.ran_once);
    REQUIRE(host.starts == 1);
    REQUIRE_FALSE(host.module_error.empty());

    host.guest_stops = true;
    REQUIRE(host.Tick(11) == Decision::Run);
    REQUIRE(host.shutdowns == 1);
    REQUIRE(host.starts == 2);
}
