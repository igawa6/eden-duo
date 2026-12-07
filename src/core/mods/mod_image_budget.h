// SPDX-FileCopyrightText: Copyright 2026 igawa6
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Runtime 27: the picture budget rule a hidden "preload" Image's picture follows when the budget
// is full (ModRuntime::DrainModuleImages, mod_module_services.cpp). Kept free of ModRuntime so it
// can be unit tested (src/tests/core/mods/runtime27_preload.cpp).

#include <algorithm>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "common/common_types.h"
#include "core/mods/mod_ui.h"

namespace Core::Mods {

/// One picture MakeRoomForPreload evicted.
struct StaleEviction {
    std::string key;
    size_t bytes{};
};

/// A preload-only picture of `incoming` bytes needs room and the budget is full of pictures draws
/// used. It may evict the ones the current page has not drawn since it was shown (their last use
/// in `used`, a tick, is older than `page_shown_tick`), least recently used first; one drawn since
/// the page was shown (use tick >= page_shown_tick) is never evicted. Evicts nothing and returns
/// false when every such picture together would still not make room (the preload is dropped and
/// the budget holds); returns true when it fits, evicting only as many as needed. Evicted keys are
/// removed from `used`, `preloaded` and `cache`, `held` shrinks by their bytes and they are
/// appended to `evicted`. A drawn picture is not refused afterwards: its page asks for it again.
inline bool MakeRoomForPreload(
    std::unordered_map<std::string, u64>& used, std::unordered_set<std::string>& preloaded,
    std::unordered_map<std::string, std::shared_ptr<const Image>>& cache, size_t& held,
    size_t budget, size_t incoming, u64 page_shown_tick, std::vector<StaleEviction>& evicted) {
    if (held + incoming <= budget) {
        return true;
    }
    struct Candidate {
        u64 used_at;
        std::string key;
        size_t bytes;
    };
    std::vector<Candidate> stale;
    size_t reclaimable = 0;
    for (const auto& [key, used_at] : used) {
        if (used_at >= page_shown_tick) {
            continue; // drawn since the page was shown
        }
        const auto cached = cache.find(key);
        const size_t bytes =
            cached != cache.end() && cached->second ? cached->second->pixels.size() * sizeof(u32) : 0;
        stale.push_back({used_at, key, bytes});
        reclaimable += bytes;
    }
    if (held - std::min(held, reclaimable) + incoming > budget) {
        return false; // not enough even then: evict nothing
    }
    std::sort(stale.begin(), stale.end(), [](const Candidate& a, const Candidate& b) {
        return a.used_at != b.used_at ? a.used_at < b.used_at : a.key < b.key;
    });
    for (const Candidate& victim : stale) {
        if (held + incoming <= budget) {
            break;
        }
        cache.erase(victim.key);
        held -= std::min(held, victim.bytes);
        used.erase(victim.key);
        preloaded.erase(victim.key);
        evicted.push_back({victim.key, victim.bytes});
    }
    return held + incoming <= budget;
}

} // namespace Core::Mods
