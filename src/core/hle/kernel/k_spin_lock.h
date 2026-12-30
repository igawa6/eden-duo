// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

// SPDX-FileCopyrightText: Copyright 2021 yuzu Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <atomic>
#include <mutex>
#include <thread>

#include "common/common_funcs.h"
#include "common/common_types.h"
#include "core/hle/kernel/k_scoped_lock.h"

namespace Kernel {

class KSpinLock : Common::NonCopyable, Common::NonMoveable {
public:
    explicit KSpinLock() = default;

    void Lock();
    void Unlock();
    bool TryLock();

private:
    std::mutex m_lock;
};

/// Guards a thread's saved context while it is running on a core. Unlike a mutex it may be released
/// from another host thread, and a core waiting for it sleeps until something changes.
class KContextGuard : Common::NonCopyable, Common::NonMoveable {
public:
    [[nodiscard]] bool try_lock() noexcept {
        u32 expected = 0;
        return m_locked.compare_exchange_strong(expected, 1, std::memory_order_acquire,
                                                std::memory_order_relaxed);
    }

    void unlock() noexcept {
        m_locked.store(0, std::memory_order_release);
    }

    /// Returns once the guard may have been released, WakeWaiters was called, or spuriously.
    /// `spins` counts the calls of one wait.
    void WaitHint(u32& spins) const noexcept {
        if ((++spins % 16) == 0) {
            // The core that must release it may need this host CPU.
            std::this_thread::yield();
            return;
        }
#if defined(__aarch64__) && !defined(_MSC_VER)
        // The store that releases the guard clears the monitor armed here, which ends the wfe.
        // The event register keeps a sev that arrives first, so no wake is lost.
        u32 value;
        asm volatile("ldaxr %w0, [%1]\n"
                     "cbz   %w0, 1f\n"
                     "wfe\n"
                     "1:\n"
                     : "=&r"(value)
                     : "r"(&m_locked)
                     : "cc", "memory");
#endif
    }

    /// Ends every WaitHint in progress, for waiters that also watch some other variable.
    static void WakeWaiters() noexcept {
#if defined(__aarch64__) && !defined(_MSC_VER)
        asm volatile("dsb ishst\n"
                     "sev\n"
                     :
                     :
                     : "memory");
#endif
    }

private:
    std::atomic<u32> m_locked{};
};

// TODO(bunnei): Alias for now, in case we want to implement these accurately in the future.
using KAlignedSpinLock = KSpinLock;
using KNotAlignedSpinLock = KSpinLock;

using KScopedSpinLock = KScopedLock<KSpinLock>;
using KScopedAlignedSpinLock = KScopedLock<KAlignedSpinLock>;
using KScopedNotAlignedSpinLock = KScopedLock<KNotAlignedSpinLock>;

} // namespace Kernel
