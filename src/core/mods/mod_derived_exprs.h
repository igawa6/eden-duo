// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// The derived "expr" values of a manifest, evaluated only when something they read has changed.
// A package can have many hundreds of them, nearly all standing still on any one tick. Every name
// an expression reads or publishes is resolved once to its slots in the tick's snapshot
// (SnapshotMap), and an expression keeps the inputs it was last evaluated with: while those read
// the same, its result is the one it already has. An expression has no side effects and no other
// inputs (mod_expr.h), so this publishes exactly what evaluating it every tick would.

#pragma once

#include <optional>
#include <span>
#include <vector>

#include "common/common_types.h"
#include "core/mods/mod_expr.h"
#include "core/mods/mod_types.h"

namespace Core::Mods {

class DerivedExprCache {
public:
    /// Prepares for evaluating `list` (its entries with an expr_program) against `snapshot`:
    /// free unless the list was Reset or the snapshot's slots were laid out anew.
    void Bind(std::span<const DerivedPoint> list, StateSnapshot& snapshot);
    /// Evaluates entry `i` of the bound list and publishes it (nothing when its result is missing).
    void Update(size_t i, const DerivedPoint& d, StateSnapshot& snapshot);
    /// The list changed (a reload can reuse its address).
    void Reset() {
        entries.clear();
        ints_layout = floats_layout = 0;
    }
    /// How many evaluations Update could not answer from the kept result.
    [[nodiscard]] u64 Evaluations() const {
        return evaluations;
    }

private:
    struct Input {
        u32 int_slot{};
        u32 float_slot{};
    };
    struct Entry {
        u32 first_input{};
        u32 int_slot{};
        u32 float_slot{};
        bool known{false}; ///< `values` / `float_result` / `int_result` are of a past evaluation
        bool present{false};
        f64 float_result{};
        s64 int_result{};
    };
    std::vector<Entry> entries;
    std::vector<Input> inputs;
    std::vector<std::optional<f64>> values; ///< by input: what it read at the last evaluation
    u64 ints_layout{0};
    u64 floats_layout{0};
    u64 evaluations{0};
};

} // namespace Core::Mods
