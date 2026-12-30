// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// The per-tick value maps of StateSnapshot. The tick rebuilds the same few thousand names 60 times
// a second, so clear() only starts a new generation: an entry written in an older one reads as
// absent everywhere (find, contains, size, iteration), but its key, the key's hash and the value's
// storage stay for the next write. A rebuilt tick therefore allocates, frees and rehashes nothing,
// and a name keeps one slot index for as long as LayoutId() does not change, which lets the
// derived values be read and published without naming them at all (DerivedExprCache).
//
// Same interface and value semantics as the map it replaces, with two differences: erase() and
// clear() keep the storage, and iteration is in first-ever-insertion order. A const map is only
// read (any number of threads); a copy is independent of its source and has a LayoutId of its own.

#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <ankerl/unordered_dense.h>

#include "common/common_types.h"

namespace Core::Mods {

struct SnapshotKeyHash {
    using is_transparent = void;
    using is_avalanching = void;
    [[nodiscard]] u64 operator()(std::string_view key) const noexcept {
        return ankerl::unordered_dense::hash<std::string_view>{}(key);
    }
};

template <typename T>
class SnapshotMap {
public:
    using key_type = std::string;
    using mapped_type = T;
    using value_type = std::pair<std::string, T>;

    static constexpr u32 NoSlot = ~u32{0};

private:
    using Index = ankerl::unordered_dense::map<std::string, T, SnapshotKeyHash, std::equal_to<>>;
    struct Meta {
        u64 generation; ///< the generation this slot was last written in (0 = never)
        u64 hash;       ///< SnapshotKeyHash of its key
    };

    template <bool Const>
    class Iter {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = SnapshotMap::value_type;
        using difference_type = std::ptrdiff_t;
        using reference = std::conditional_t<Const, const value_type&, value_type&>;
        using pointer = std::conditional_t<Const, const value_type*, value_type*>;
        using Owner = std::conditional_t<Const, const SnapshotMap, SnapshotMap>;

        Iter() = default;
        Iter(Owner* owner_, u32 slot_) : owner{owner_}, slot{slot_} {}
        operator Iter<true>() const
            requires(!Const)
        {
            return {owner, slot};
        }
        reference operator*() const {
            return *(owner->index.begin() + slot);
        }
        pointer operator->() const {
            return &**this;
        }
        Iter& operator++() {
            slot = owner->NextLive(slot + 1);
            return *this;
        }
        Iter operator++(int) {
            Iter old = *this;
            ++*this;
            return old;
        }
        // The end is NoSlot, not a position, so it stays the end when an insertion follows.
        friend bool operator==(const Iter& a, const Iter& b) {
            return a.slot == b.slot;
        }

    private:
        Owner* owner{};
        u32 slot{NoSlot};
    };

public:
    using iterator = Iter<false>;
    using const_iterator = Iter<true>;

    SnapshotMap() = default;
    SnapshotMap(const SnapshotMap& o)
        : index{o.index}, meta{o.meta}, generation{o.generation},
          trimmed_at{o.trimmed_at}, live{o.live} {}
    SnapshotMap(SnapshotMap&& o) noexcept {
        Swap(o);
    }
    SnapshotMap& operator=(const SnapshotMap& o) {
        if (this != &o) { // member by member: a reused copy keeps its storage
            index = o.index;
            meta = o.meta;
            generation = o.generation;
            trimmed_at = o.trimmed_at;
            layout_id = NextLayoutId();
            live = o.live;
            cursor = 0;
        }
        return *this;
    }
    SnapshotMap& operator=(SnapshotMap&& o) noexcept {
        if (this != &o) {
            SnapshotMap taken{std::move(o)};
            Swap(taken);
        }
        return *this;
    }
    ~SnapshotMap() = default;

    [[nodiscard]] iterator begin() {
        return {this, NextLive(0)};
    }
    [[nodiscard]] iterator end() {
        return {this, NoSlot};
    }
    [[nodiscard]] const_iterator begin() const {
        return {this, NextLive(0)};
    }
    [[nodiscard]] const_iterator end() const {
        return {this, NoSlot};
    }
    [[nodiscard]] size_t size() const {
        return live;
    }
    [[nodiscard]] bool empty() const {
        return live == 0;
    }

    [[nodiscard]] iterator find(std::string_view key) {
        return {this, LiveSlot(key)};
    }
    [[nodiscard]] const_iterator find(std::string_view key) const {
        return {this, LiveSlot(key)};
    }
    /// Throws std::out_of_range while `key` is absent.
    [[nodiscard]] const T& at(std::string_view key) const {
        const u32 slot = LiveSlot(key);
        if (slot == NoSlot) {
            throw std::out_of_range{"SnapshotMap::at"};
        }
        return (index.begin() + slot)->second;
    }
    [[nodiscard]] bool contains(std::string_view key) const {
        return LiveSlot(key) != NoSlot;
    }

    T& operator[](std::string_view key) {
        // Names are mostly written in the order they were written in last tick: the slot after the
        // previous one is tried first, which a hit answers with one comparison and no hash.
        u32 slot = cursor;
        if (slot >= meta.size() || (index.begin() + slot)->first != key) {
            slot = SlotOf(key);
        }
        cursor = slot + 1;
        return At(slot);
    }

    size_t erase(std::string_view key) {
        const u32 slot = LiveSlot(key);
        if (slot == NoSlot) {
            return 0;
        }
        meta[slot].generation = 0;
        --live;
        return 1;
    }

    /// Every name becomes absent; storage and slots stay. Names that stopped being written are
    /// dropped for good (a new LayoutId) once they are the great majority, so a package that keeps
    /// inventing names cannot grow the map without bound.
    void clear() {
        if (meta.size() > TrimSlots && live < meta.size() / 8 && generation - trimmed_at > 600) {
            index.clear();
            meta.clear();
            layout_id = NextLayoutId();
            trimmed_at = generation;
        }
        ++generation;
        live = 0;
        cursor = 0;
    }

    // --- Slots: a name's position, valid while LayoutId() is unchanged. -------------------------

    [[nodiscard]] u64 LayoutId() const {
        return layout_id;
    }
    /// The slot of `key`, reserved when it has none yet. Reserving does not make the name present.
    u32 SlotOf(std::string_view key) {
        const auto [it, inserted] = index.try_emplace(key);
        const u32 slot = static_cast<u32>(it - index.begin());
        if (inserted) {
            meta.push_back({.generation = 0, .hash = SnapshotKeyHash{}(key)});
        }
        return slot;
    }
    /// The value in `slot`, or nullptr while its name is absent.
    [[nodiscard]] const T* Get(u32 slot) const {
        return meta[slot].generation == generation ? &(index.begin() + slot)->second : nullptr;
    }
    /// The value in `slot`, made present (value-initialised) when it was not: operator[] by slot.
    T& At(u32 slot) {
        T& value = (index.begin() + slot)->second;
        if (meta[slot].generation != generation) {
            meta[slot].generation = generation;
            ++live;
            if constexpr (requires { value.clear(); }) {
                value.clear(); // keeps the capacity
            } else {
                value = T{};
            }
        }
        return value;
    }
    /// fn(key hash, key, value) for every present name, without hashing any.
    template <typename F>
    void ForEachHashed(F&& fn) const {
        const auto entries = index.begin();
        for (size_t i = 0; i < meta.size(); ++i) {
            if (meta[i].generation == generation) {
                const auto& [key, value] = *(entries + static_cast<std::ptrdiff_t>(i));
                fn(meta[i].hash, key, value);
            }
        }
    }

private:
    static constexpr size_t TrimSlots = 8192;

    Index index;
    std::vector<Meta> meta; ///< by position in `index`, which never moves (nothing is erased)
    u64 generation{1};
    u64 trimmed_at{0};
    u64 layout_id{NextLayoutId()};
    size_t live{0};
    u32 cursor{0};

    static u64 NextLayoutId() {
        static std::atomic<u64> next{1};
        return next.fetch_add(1, std::memory_order_relaxed);
    }
    [[nodiscard]] u32 NextLive(u32 slot) const {
        for (; slot < meta.size(); ++slot) {
            if (meta[slot].generation == generation) {
                return slot;
            }
        }
        return NoSlot;
    }
    [[nodiscard]] u32 LiveSlot(std::string_view key) const {
        const auto it = index.find(key);
        if (it == index.end()) {
            return NoSlot;
        }
        const u32 slot = static_cast<u32>(it - index.begin());
        return meta[slot].generation == generation ? slot : NoSlot;
    }
    void Swap(SnapshotMap& o) noexcept {
        std::swap(index, o.index);
        std::swap(meta, o.meta);
        std::swap(generation, o.generation);
        std::swap(trimmed_at, o.trimmed_at);
        std::swap(layout_id, o.layout_id);
        std::swap(live, o.live);
        std::swap(cursor, o.cursor);
    }
};

} // namespace Core::Mods
