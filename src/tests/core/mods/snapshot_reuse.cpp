// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// The reused tick snapshot (SnapshotMap) and the derived expressions kept between ticks
// (DerivedExprCache): both must read exactly like rebuilding everything every tick, which is what
// the randomised cases compare against. "[.bench]" times both on a real package:
//   EDEN_DSMOD_GOLDEN_PACKAGE_ROOTS=<packages> tests "[dsmod][.bench]"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/mods/mod_derived_exprs.h"
#include "core/mods/mod_expr.h"
#include "core/mods/mod_types.h"
#include "tests/core/mods/golden_common.h"

using namespace Core::Mods;

namespace {
DerivedPoint Expr(std::string name, const std::string& source, bool floor = false,
                  bool round = false) {
    DerivedPoint d;
    d.name = std::move(name);
    d.expr = source;
    d.expr_program = CompileExpr(source);
    d.floor = floor;
    d.round = round;
    REQUIRE(d.expr_program->Ok());
    return d;
}

using Reference = std::pair<std::map<std::string, s64>, std::map<std::string, f64>>;

/// What the runtime did before DerivedExprCache: every expression, by name, every tick.
void EvaluateAll(const std::vector<DerivedPoint>& list, Reference& r) {
    for (const auto& d : list) {
        const ExprLookup lookup = [&](const std::string& key) -> std::optional<f64> {
            if (const auto f = r.second.find(key); f != r.second.end()) {
                return f->second;
            }
            if (const auto i = r.first.find(key); i != r.first.end()) {
                return static_cast<f64>(i->second);
            }
            return std::nullopt;
        };
        if (auto v = EvaluateExpr(*d.expr_program, lookup)) {
            *v = d.floor ? std::floor(*v) : d.round ? std::round(*v) : *v;
            r.second[d.name] = *v;
            r.first[d.name] = static_cast<s64>(std::clamp(*v, -9.2e18, 9.2e18));
        }
    }
}

void RequireSame(const StateSnapshot& s, const Reference& r) {
    REQUIRE(s.ints.size() == r.first.size());
    REQUIRE(s.floats.size() == r.second.size());
    size_t seen = 0;
    for (const auto& [k, v] : s.ints) {
        REQUIRE(r.first.at(k) == v);
        ++seen;
    }
    REQUIRE(seen == r.first.size());
    for (const auto& [k, v] : s.floats) {
        REQUIRE(r.second.at(k) == v);
    }
    for (const auto& [k, v] : r.first) {
        REQUIRE(s.ints.find(k) != s.ints.end());
    }
}
} // namespace

TEST_CASE("SnapshotMap: clear makes names absent and resets their values", "[dsmod]") {
    SnapshotMap<s64> m;
    m["a"] = 5;
    m["b"] = 7;
    REQUIRE(m.size() == 2);
    const u64 layout = m.LayoutId();
    const u32 a = m.SlotOf("a");
    m.clear();
    REQUIRE(m.empty());
    REQUIRE(m.find("a") == m.end());
    REQUIRE_FALSE(m.contains("b"));
    REQUIRE(m.begin() == m.end());
    REQUIRE(m.Get(a) == nullptr);
    REQUIRE(m["a"] == 0); // not the 5 of the previous tick
    REQUIRE(m.size() == 1);
    REQUIRE(m.LayoutId() == layout);
    REQUIRE(m.SlotOf("a") == a);
    m.At(a) = 9;
    REQUIRE(m.find("a")->second == 9);

    SnapshotMap<std::string> t;
    t["x"] = "a text long enough to live on the heap";
    t.clear();
    REQUIRE(t["x"].empty());
}

TEST_CASE("SnapshotMap: erase, reserved slots and copies", "[dsmod]") {
    SnapshotMap<s64> m;
    m["a"] = 1;
    m["b"] = 2;
    m["c"] = 3;
    REQUIRE(m.erase("b") == 1);
    REQUIRE(m.erase("b") == 0);
    REQUIRE(m.erase("none") == 0);
    REQUIRE(m.size() == 2);
    const u32 reserved = m.SlotOf("later");
    REQUIRE(m.size() == 2);
    REQUIRE_FALSE(m.contains("later"));
    REQUIRE(m.Get(reserved) == nullptr);
    std::set<std::string> keys;
    for (const auto& [k, v] : m) {
        keys.insert(k);
    }
    REQUIRE(keys == std::set<std::string>{"a", "c"});

    SnapshotMap<s64> copy = m;
    REQUIRE(copy.LayoutId() != m.LayoutId());
    m.clear();
    REQUIRE(copy.find("a")->second == 1);
    copy["b"] = 20;
    REQUIRE_FALSE(m.contains("b"));
    const u64 before = copy.LayoutId();
    copy = m;
    REQUIRE(copy.empty());
    REQUIRE(copy.LayoutId() != before);
    SnapshotMap<s64> moved = std::move(copy);
    moved["z"] = 1;
    REQUIRE(moved.size() == 1);
}

TEST_CASE("SnapshotMap: names that stop being written are dropped in the end", "[dsmod]") {
    SnapshotMap<s64> m;
    for (int i = 0; i < 20000; ++i) {
        m["once" + std::to_string(i)] = i;
    }
    const u64 layout = m.LayoutId();
    for (int tick = 0; tick < 700; ++tick) {
        m.clear();
        m["kept"] = tick;
    }
    REQUIRE(m.LayoutId() != layout);
    REQUIRE(m.find("kept")->second == 699);
    REQUIRE(m.size() == 1);
}

TEST_CASE("DerivedExprCache publishes what evaluating every tick publishes", "[dsmod]") {
    const std::vector<DerivedPoint> list{
        Expr("sum", "a + b * 2"),
        Expr("gate", "a == 1 && b > 0"),
        Expr("pick", "gate ? c : missing"),
        Expr("chain", "pick / 3 + sum", true),
        Expr("near", "c / 7", false, true),
        Expr("self", "a > 2 ? 1 : self"),
        Expr("a", "a"), // shadows a source, in both forms
        Expr("flag", "@flag:x || !b"),
        Expr("const", "4"),
    };
    StateSnapshot s;
    DerivedExprCache cache;
    std::mt19937 rng{20261220};
    std::map<std::string, std::optional<f64>> inputs;
    for (int tick = 0; tick < 5000; ++tick) {
        for (const char* const name : {"a", "b", "c", "missing", "@flag:x"}) {
            if (rng() % 8 == 0) {
                inputs[name] = rng() % 5 == 0 ? std::nullopt
                                              : std::optional<f64>(static_cast<f64>(rng() % 9) / 2);
            }
        }
        Reference want;
        s.ints.clear();
        s.floats.clear();
        for (const auto& [name, v] : inputs) {
            if (!v) {
                continue;
            }
            if (std::trunc(*v) == *v) { // whole values arrive as ints only
                s.ints[name] = want.first[name] = static_cast<s64>(*v);
            } else {
                s.floats[name] = want.second[name] = *v;
            }
        }
        for (int pass = 0; pass < 2; ++pass) { // the second as after a tap
            cache.Bind(list, s);
            for (size_t i = 0; i < list.size(); ++i) {
                cache.Update(i, list[i], s);
            }
            EvaluateAll(list, want);
            RequireSame(s, want);
        }
        if (tick % 1000 == 999) {
            cache.Reset(); // a reload
        }
    }
}

TEST_CASE("DerivedExprCache does not evaluate what did not change", "[dsmod]") {
    const std::vector<DerivedPoint> list{Expr("x", "a + 1"), Expr("y", "x * b"), Expr("z", "c")};
    StateSnapshot s;
    DerivedExprCache cache;
    const auto tick = [&](s64 a, s64 c) {
        s.ints.clear();
        s.floats.clear();
        s.ints["a"] = a;
        s.ints["b"] = 2;
        s.ints["c"] = c;
        cache.Bind(list, s);
        const u64 before = cache.Evaluations();
        for (size_t i = 0; i < list.size(); ++i) {
            cache.Update(i, list[i], s);
        }
        return cache.Evaluations() - before;
    };
    REQUIRE(tick(1, 5) == 3);
    REQUIRE(tick(1, 5) == 0);
    REQUIRE(s.GetInt("y") == 4);
    REQUIRE(tick(1, 6) == 1);
    REQUIRE(tick(2, 6) == 2);
    REQUIRE(s.GetInt("y") == 6);
}

TEST_CASE("Idle tick cost on a real package", "[dsmod][.bench]") {
    const auto root = DsmodGolden::FindPackage("LuminescentPlatinum");
    if (!root) {
        SKIP("LuminescentPlatinum is not here");
    }
    std::ifstream file{*root / "dualscreen" / "manifest.json"};
    const auto manifest = nlohmann::json::parse(file);
    std::vector<DerivedPoint> list;
    std::set<std::string> sources;
    for (const auto& j : manifest.at("derived")) {
        list.push_back(Expr(j.at("name"), j.at("expr")));
        for (const auto& ref : list.back().expr_program->refs) {
            sources.insert(ref);
        }
    }
    for (const auto& d : list) {
        sources.erase(d.name);
    }
    constexpr int Ticks = 2000;
    const auto time = [&](auto&& tick) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < Ticks; ++i) {
            tick();
        }
        return std::chrono::duration<f64, std::micro>(std::chrono::steady_clock::now() - start)
                   .count() /
               Ticks;
    };

    ankerl::unordered_dense::map<std::string, s64> old_ints;
    ankerl::unordered_dense::map<std::string, f64> old_floats;
    const f64 before = time([&] {
        old_ints.clear();
        old_floats.clear();
        for (const auto& name : sources) {
            old_ints[std::string{name.c_str()}] = 1;
        }
        const ExprLookup lookup = [&](const std::string& key) -> std::optional<f64> {
            if (const auto f = old_floats.find(key); f != old_floats.end()) {
                return f->second;
            }
            if (const auto i = old_ints.find(key); i != old_ints.end()) {
                return static_cast<f64>(i->second);
            }
            return std::nullopt;
        };
        for (int pass = 0; pass < 2; ++pass) {
            for (const auto& d : list) {
                if (const auto v = EvaluateExpr(*d.expr_program, lookup)) {
                    old_floats[d.name] = *v;
                    old_ints[d.name] = static_cast<s64>(*v);
                }
            }
        }
    });

    StateSnapshot s;
    DerivedExprCache cache;
    const f64 after = time([&] {
        s.ints.clear();
        s.floats.clear();
        for (const auto& name : sources) {
            s.ints[name.c_str()] = 1;
        }
        for (int pass = 0; pass < 2; ++pass) {
            cache.Bind(list, s);
            for (size_t i = 0; i < list.size(); ++i) {
                cache.Update(i, list[i], s);
            }
        }
    });
    for (const auto& [k, v] : old_ints) {
        REQUIRE(s.GetInt(k, -1) == v);
    }

    const std::hash<std::string> hs;
    u64 sink = 0;
    const f64 sig_before = time([&] {
        for (const auto& [k, v] : old_ints)
            sink ^= hs(k) * static_cast<u64>(v + 3);
        for (const auto& [k, v] : old_floats)
            sink ^= hs(k) * static_cast<u64>(v + 3);
    });
    const f64 sig_after = time([&] {
        s.ints.ForEachHashed(
            [&](u64 h, const std::string&, s64 v) { sink ^= h * static_cast<u64>(v + 3); });
        s.floats.ForEachHashed(
            [&](u64 h, const std::string&, f64 v) { sink ^= h * static_cast<u64>(v + 3); });
    });
    WARN(list.size() << " expressions, " << sources.size() << " sources; publish + derive (two passes): "
                     << before << " us -> " << after << " us; signature: " << sig_before
                     << " us -> " << sig_after << " us" << (sink == 1 ? "." : ""));
}
