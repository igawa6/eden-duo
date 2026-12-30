// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/mods/mod_derived_exprs.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Core::Mods {

void DerivedExprCache::Bind(std::span<const DerivedPoint> list, StateSnapshot& snapshot) {
    if (entries.size() == list.size() && ints_layout == snapshot.ints.LayoutId() &&
        floats_layout == snapshot.floats.LayoutId()) {
        return;
    }
    entries.assign(list.size(), Entry{});
    inputs.clear();
    for (size_t i = 0; i < list.size(); ++i) {
        const DerivedPoint& d = list[i];
        if (!d.expr_program) {
            continue;
        }
        Entry& e = entries[i];
        e.first_input = static_cast<u32>(inputs.size());
        e.int_slot = snapshot.ints.SlotOf(d.name);
        e.float_slot = snapshot.floats.SlotOf(d.name);
        for (const auto& ref : d.expr_program->refs) {
            inputs.push_back({.int_slot = snapshot.ints.SlotOf(ref),
                              .float_slot = snapshot.floats.SlotOf(ref)});
        }
    }
    values.assign(inputs.size(), std::nullopt);
    ints_layout = snapshot.ints.LayoutId();
    floats_layout = snapshot.floats.LayoutId();
}

void DerivedExprCache::Update(size_t i, const DerivedPoint& d, StateSnapshot& snapshot) {
    Entry& e = entries[i];
    const size_t count = d.expr_program->refs.size();
    bool changed = !e.known;
    for (size_t k = e.first_input; k < e.first_input + count; ++k) {
        // The float form first: the same order every other reader of a published value uses.
        std::optional<f64> now;
        if (const f64* const f = snapshot.floats.Get(inputs[k].float_slot)) {
            now = *f;
        } else if (const s64* const n = snapshot.ints.Get(inputs[k].int_slot)) {
            now = static_cast<f64>(*n);
        }
        std::optional<f64>& last = values[k];
        // By bits: a NaN equals itself here, and -0 is not 0.
        if (now.has_value() != last.has_value() ||
            (now && std::bit_cast<u64>(*now) != std::bit_cast<u64>(*last))) {
            last = now;
            changed = true;
        }
    }
    if (changed) {
        ++evaluations;
        e.known = true;
        auto v = EvaluateExprValues(
            *d.expr_program,
            std::span<const std::optional<f64>>{values}.subspan(e.first_input, count));
        if (v && d.floor) {
            *v = std::floor(*v);
        } else if (v && d.round) {
            *v = std::round(*v);
        }
        e.present = v.has_value();
        if (v) {
            e.float_result = *v;
            e.int_result = static_cast<s64>(std::clamp(*v, -9.2e18, 9.2e18));
        }
    }
    if (e.present) {
        snapshot.floats.At(e.float_slot) = e.float_result;
        snapshot.ints.At(e.int_slot) = e.int_result;
    }
}

} // namespace Core::Mods
