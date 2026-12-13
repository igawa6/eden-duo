// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <chrono>
#include <cstdlib>
#include <limits>

#include <nlohmann/json.hpp>

#include "common/atomic_ops.h"
#include "common/fs/path_util.h"
#include "common/dsmod_dev_tools.h"
#include "common/logging.h"
#include "common/uuid.h"
#include "core/core.h"
#include "core/file_sys/fs_save_data_types.h"
#include "core/file_sys/vfs/vfs.h"
#include "core/hle/service/acc/profile_manager.h"
#include "core/hle/service/filesystem/filesystem.h"
#include "core/hle/service/filesystem/save_data_controller.h"
#include "core/memory.h"
#include "core/mods/mod_image_budget.h"
#include "core/mods/mod_runtime.h"
#include "video_core/textures/astc.h"

namespace Core::Mods {
namespace {
template <typename T>
T* MailboxPointer(const EdenDsmodHostExtensions& extension, const EdenDsmodHostApi& host,
                  u32 offset) {
    if (extension.mailbox_address == 0 || offset % alignof(T) != 0 ||
        offset > extension.mailbox_size || sizeof(T) > extension.mailbox_size - offset ||
        extension.mailbox_address > std::numeric_limits<u64>::max() - offset ||
        !host.get_read_pointer)
        return nullptr;
    const auto* bytes =
        host.get_read_pointer(host.userdata, extension.mailbox_address + offset, sizeof(T));
    if (!bytes || reinterpret_cast<uintptr_t>(bytes) % alignof(T) != 0)
        return nullptr;
    return reinterpret_cast<T*>(const_cast<u8*>(bytes));
}
constexpr size_t ImageBudget = 64 * 1024 * 1024;
/// EDEN_DSMOD_IMAGE_TIMING=1: log when each module image lands (queue -> decoded -> drained).
bool ImageTimingEnabled() {
    static const bool on = [] {
        const char* v = Common::DSMod::DevEnvironment("EDEN_DSMOD_IMAGE_TIMING");
        return v != nullptr && std::strcmp(v, "0") != 0;
    }();
    return on;
}
constexpr size_t MaxImageBytes = 16 * 1024 * 1024;

template <typename T>
T AtomicMailboxLoad(T* pointer) {
    // atomic_ref is absent from the Android NDK libc++ used by Eden. The project's CAS helpers
    // are sequentially consistent on supported targets, which is stronger than this ABI's
    // acquire/release contract and operates directly on the aligned guest backing storage.
    T actual{};
    (void)Common::AtomicCompareAndSwap(pointer, T{}, T{}, actual);
    return actual;
}

template <typename T>
void AtomicMailboxStore(T* pointer, T value) {
    T expected = AtomicMailboxLoad(pointer);
    while (!Common::AtomicCompareAndSwap(pointer, value, expected, expected)) {
    }
}

constexpr size_t MaxSaveRead = 64 * 1024 * 1024;
constexpr size_t MaxSavePath = 256;

// Rejects anything that could escape the resolved save directory: absolute paths, empty
// components (implies a leading/trailing/doubled '/'), and "." or ".." components. Deliberately
// stricter than Common::FS::SplitPathComponents needs to be -- this is the only thing standing
// between a module and the rest of the host filesystem.
bool SafeRelativeSavePath(const char* path) {
    if (!path)
        return false;
    size_t length = 0;
    while (path[length] != '\0') {
        if (++length > MaxSavePath)
            return false;
    }
    if (length == 0 || path[0] == '/')
        return false;
    std::string_view view{path, length};
    size_t start = 0;
    while (start <= view.size()) {
        const auto next = view.find('/', start);
        const auto component = view.substr(
            start, next == std::string_view::npos ? std::string_view::npos : next - start);
        if (component.empty() || component == "." || component == "..") {
            return false;
        }
        if (next == std::string_view::npos)
            break;
        start = next + 1;
    }
    return true;
}

// Resolves the exact same on-disk location the running title's own save-data HLE calls resolve
// for its primary (Account-type, User-space, current profile) save -- read-only, never created.
FileSys::VirtualDir ResolveTitleSaveDirectory(Core::System& system, u64 title_id) {
    if (title_id == 0)
        return nullptr;
    try {
        const auto save_controller = system.GetFileSystemController().OpenSaveDataController();
        if (!save_controller)
            return nullptr;
        const auto user_id = system.GetProfileManager().GetLastOpenedUser().AsU128();
        const auto attribute = FileSys::SaveDataAttribute::Make(
            title_id, FileSys::SaveDataType::Account, user_id, FileSys::InvalidSystemSaveDataId);
        FileSys::VirtualDir dir;
        const auto result =
            save_controller->OpenSaveData(&dir, FileSys::SaveDataSpaceId::User, attribute);
        // Debug-only: the account UUID folder component is derived from Eden's *global* account
        // profile store (Service::Account::ProfileManager), not from this title's own isolated
        // nand_directory -- account identity is OS-level on real hardware, and this fork keeps
        // that scope here too, so the save path can differ from what a per-title profile alone
        // would suggest.
        LOG_DEBUG(Core, "DSMod save-read: title={:016X} user={:016X}{:016X} result={:08X} dir={}",
                  title_id, user_id[1], user_id[0], result.raw, dir ? "present" : "null");
        if (result.IsError() || !dir)
            return nullptr;
        return dir;
    } catch (...) {
        return nullptr;
    }
}
} // namespace

void ModRuntime::InitializeModuleExtensions() {
    module_extensions = {};
    if (!game_module || !game_module->Extensions())
        return;
    module_extensions.version = EDEN_DSMOD_EXT_VERSION;
    module_extensions.struct_size = sizeof(module_extensions);
    module_extensions.abi_hash = EDEN_DSMOD_EXT_HASH;
    module_extensions.userdata = this;
    const auto [address, size] = system.GetDualScreenGuestMailbox();
    module_extensions.mailbox_address = address;
    module_extensions.mailbox_size = size;
    module_extensions.load_u32 = [](void* p, u32 offset, u32* value) -> EdenDsmodBool {
        auto& rt = *static_cast<ModRuntime*>(p);
        auto* ptr = MailboxPointer<u32>(rt.module_extensions, rt.module_host, offset);
        if (!ptr || !value)
            return false;
        *value = AtomicMailboxLoad(ptr);
        return true;
    };
    module_extensions.load_u64 = [](void* p, u32 offset, u64* value) -> EdenDsmodBool {
        auto& rt = *static_cast<ModRuntime*>(p);
        auto* ptr = MailboxPointer<u64>(rt.module_extensions, rt.module_host, offset);
        if (!ptr || !value)
            return false;
        *value = AtomicMailboxLoad(ptr);
        return true;
    };
    module_extensions.store_u32 = [](void* p, u32 offset, u32 value) -> EdenDsmodBool {
        auto& rt = *static_cast<ModRuntime*>(p);
        auto* ptr = MailboxPointer<u32>(rt.module_extensions, rt.module_host, offset);
        if (!ptr)
            return false;
        AtomicMailboxStore(ptr, value);
        return true;
    };
    module_extensions.store_u64 = [](void* p, u32 offset, u64 value) -> EdenDsmodBool {
        auto& rt = *static_cast<ModRuntime*>(p);
        auto* ptr = MailboxPointer<u64>(rt.module_extensions, rt.module_host, offset);
        if (!ptr)
            return false;
        AtomicMailboxStore(ptr, value);
        return true;
    };
    module_extensions.decode_astc = [](void*, u32 width, u32 height, u32 bw, u32 bh,
                                       const u8* input, size_t input_size, u8* output,
                                       size_t output_size) -> EdenDsmodBool {
        constexpr std::array<std::pair<u32, u32>, 14> blocks{{{4, 4},
                                                              {5, 4},
                                                              {5, 5},
                                                              {6, 5},
                                                              {6, 6},
                                                              {8, 5},
                                                              {8, 6},
                                                              {8, 8},
                                                              {10, 5},
                                                              {10, 6},
                                                              {10, 8},
                                                              {10, 10},
                                                              {12, 10},
                                                              {12, 12}}};
        if (!input || !output || !width || !height || width > 2048 || height > 2048 ||
            std::find(blocks.begin(), blocks.end(), std::pair{bw, bh}) == blocks.end())
            return false;
        if (input_size != u64{(width + bw - 1) / bw} * ((height + bh - 1) / bh) * 16 ||
            output_size != u64{width} * height * 4)
            return false;
        Tegra::Texture::ASTC::Decompress({input, input_size}, width, height, 1, bw, bh,
                                         {output, output_size});
        return true;
    };
    game_module->Extensions()->configure(game_module_instance, &module_extensions);
}

void ModRuntime::InitializeModuleSaveExtensions() {
    module_save_api = {};
    if (!game_module || !game_module->SaveExtensions())
        return;
    {
        std::scoped_lock lock{module_save_mutex};
        module_save_dir = nullptr; // re-resolved lazily, on this title's first read
    }
    module_save_api.version = EDEN_DSMOD_SAVE_EXT_VERSION;
    module_save_api.struct_size = sizeof(module_save_api);
    module_save_api.abi_hash = EDEN_DSMOD_SAVE_EXT_HASH;
    module_save_api.userdata = this;
    module_save_api.read_save_file = [](void* p, const char* relative_path, u64 offset,
                                        void* output, size_t size) -> size_t {
        if (!SafeRelativeSavePath(relative_path) || size > MaxSaveRead)
            return 0;
        auto& rt = *static_cast<ModRuntime*>(p);
        std::scoped_lock lock{rt.module_save_mutex};
        if (!rt.module_save_dir) {
            rt.module_save_dir = ResolveTitleSaveDirectory(rt.system, rt.manifest.title_id);
            if (!rt.module_save_dir)
                return 0;
        }
        const auto file = rt.module_save_dir->GetFileRelative(relative_path);
        if (!file)
            return 0;
        const auto file_size = file->GetSize();
        if (!output)
            return file_size;
        if (offset >= file_size)
            return 0;
        const size_t count = std::min(size, file_size - static_cast<size_t>(offset));
        return file->Read(static_cast<u8*>(output), count, offset);
    };
    game_module->SaveExtensions()->configure(game_module_instance, &module_save_api);
}

void ModRuntime::InitializeModuleWriteExtensions() {
    module_write_api = {};
    if (!game_module || !game_module->WriteExtensions())
        return;
    module_write_api.version = EDEN_DSMOD_WRITE_EXT_VERSION;
    module_write_api.struct_size = sizeof(module_write_api);
    module_write_api.abi_hash = EDEN_DSMOD_WRITE_EXT_HASH;
    module_write_api.userdata = this;
    // One unit of guest writes: validated in full first, then checked against `expect` and stored
    // while no guest thread runs. Called from sample/tick (a CoreTiming callback): multi-core
    // suspends the application's threads without pausing core timing (which this very thread
    // drives); single-core already runs callbacks between guest time slices.
    module_write_api.write_batch = [](void* p, const EdenDsmodWriteOp* ops,
                                      u32 count) -> EdenDsmodBool {
        auto& rt = *static_cast<ModRuntime*>(p);
        if (!ops || count == 0)
            return EDEN_DSMOD_FALSE;
        if (count > EDEN_DSMOD_WRITE_BATCH_MAX_OPS) {
            // Never applied, however often the module retries: say so once per process.
            static std::atomic<bool> warned{false};
            if (!warned.exchange(true, std::memory_order_relaxed)) {
                LOG_WARNING(Core, "DSMod: write batch of {} ops rejected (max {})", count,
                            EDEN_DSMOD_WRITE_BATCH_MAX_OPS);
            }
            return EDEN_DSMOD_FALSE;
        }
        for (u32 i = 0; i < count; ++i) {
            const auto& op = ops[i];
            if (!op.value || op.reserved != 0 || op.size == 0 ||
                op.size > EDEN_DSMOD_WRITE_BATCH_MAX_BYTES ||
                !rt.module_host.is_mapped(p, op.address, op.size)) {
                return EDEN_DSMOD_FALSE;
            }
        }
        auto& memory = rt.OwnerMemory();
        bool applied = false;
        const auto apply = [&] {
            std::array<u8, EDEN_DSMOD_WRITE_BATCH_MAX_BYTES> now{};
            for (u32 i = 0; i < count; ++i) {
                const auto& op = ops[i];
                if (op.expect && (!memory.ReadBlock(op.address, now.data(), op.size) ||
                                  std::memcmp(now.data(), op.expect, op.size) != 0)) {
                    return; // the guest changed underneath: write nothing
                }
            }
            for (u32 i = 0; i < count; ++i) {
                if (!memory.WriteBlock(ops[i].address, ops[i].value, ops[i].size))
                    return;
            }
            applied = true;
        };
        if (!rt.RunWithGuestStopped(apply)) {
            return EDEN_DSMOD_FALSE; // pause/resume in progress: the module retries later
        }
        return applied ? EDEN_DSMOD_TRUE : EDEN_DSMOD_FALSE;
    };
    game_module->WriteExtensions()->configure(game_module_instance, &module_write_api);
}

void ModRuntime::InitializeModuleTextureExtensions() {
    texture_readback.reset();
    module_texture_api = {};
    if (!game_module || !game_module->TextureExtensions()) {
        return;
    }
    // Opt-in twice: the module exports the extension and the package declares it.
    if (!game_module->TextureReadbackDeclared()) {
        LOG_WARNING(Core, "DSMod: the module offers texture readback but the manifest does not "
                          "declare \"module\": {{\"texture_readback\": true}}; not configured");
        return;
    }
    if ((module_host.capabilities & EDEN_DSMOD_CAP_TEXTURE_READBACK) == 0) {
        LOG_INFO(Core, "DSMod: texture readback unavailable here (needs Vulkan and asynchronous "
                       "GPU emulation); the module keeps its fallback");
        return;
    }
    texture_readback =
        std::make_unique<TextureReadbackBroker>(MakeGpuTextureReadbackBackend(system.GPU()));
    module_texture_api.version = EDEN_DSMOD_TEXTURE_EXT_VERSION;
    module_texture_api.struct_size = sizeof(module_texture_api);
    module_texture_api.abi_hash = EDEN_DSMOD_TEXTURE_EXT_HASH;
    module_texture_api.userdata = this;
    module_texture_api.request = [](void* p, const EdenDsmodTextureRequest* request,
                                    s32* status) -> u64 {
        auto& rt = *static_cast<ModRuntime*>(p);
        if (!rt.texture_readback) {
            if (status) {
                *status = EDEN_DSMOD_TEXTURE_UNSUPPORTED;
            }
            return 0;
        }
        return rt.texture_readback->Request(request, status, std::chrono::steady_clock::now());
    };
    module_texture_api.poll = [](void* p, u64 ticket, void* output, size_t output_size,
                                 EdenDsmodTextureInfo* info) -> s32 {
        auto& rt = *static_cast<ModRuntime*>(p);
        if (!rt.texture_readback) {
            return EDEN_DSMOD_TEXTURE_UNKNOWN_TICKET;
        }
        return rt.texture_readback->Poll(ticket, output, output_size, info,
                                         std::chrono::steady_clock::now());
    };
    module_texture_api.cancel = [](void* p, u64 ticket) {
        auto& rt = *static_cast<ModRuntime*>(p);
        if (rt.texture_readback) {
            rt.texture_readback->Cancel(ticket);
        }
    };
    game_module->TextureExtensions()->configure(game_module_instance, &module_texture_api);
    LOG_INFO(Core, "DSMod: texture readback offered to the module (runtime 24)");
}

ModuleActionOutcome ModRuntime::RunModuleAction(const std::string& name, s64 argument) {
    if (!IsOwnerContext()) {
        return ModuleActionOutcome::Declined;
    }
    if (!game_module || !game_module_instance) {
        return ModuleActionOutcome::NotRun;
    }
    return CallModuleAction(game_module->Extensions(), game_module_instance, name, argument);
}

void ModRuntime::StartModuleAssetWorker() {
    if (!game_module || !game_module->Extensions() || !game_module->Extensions()->load_image)
        return;
    const auto loader = game_module->Extensions()->load_image;
    const auto host = module_worker_host; // off the tick thread: see InitializeGameModule
    module_asset_worker = std::jthread([this, loader, host](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::string key;
            u64 generation{};
            {
                std::unique_lock lock{module_asset_mutex};
                module_asset_cv.wait(lock, stop, [&] {
                    return !module_asset_queue.empty() && module_asset_completed.size() < 4;
                });
                if (stop.stop_requested())
                    break;
                key = std::move(module_asset_queue.front());
                module_asset_queue.pop_front();
                generation = module_asset_generation;
            }
            Image result;
            try {
                std::scoped_lock loader_lock{module_loader_mutex};
                loader(game_module_instance, &host, key.c_str(), &result,
                       [](void* receiver, u32 width, u32 height, const u8* rgba, size_t size) {
                           const u64 bytes = u64{width} * height * 4;
                           if (!rgba || width == 0 || height == 0 || width > 4096 ||
                               height > 4096 || bytes > MaxImageBytes || size != bytes) {
                               LOG_WARNING(Core,
                                           "DSMod: module image refused: {}x{}, {} bytes (limits: "
                                           "4096 px a side, {} bytes, size = w*h*4)",
                                           width, height, size, MaxImageBytes);
                               return;
                           }
                           auto& image = *static_cast<Image*>(receiver);
                           image.w = width;
                           image.h = height;
                           image.pixels.resize(size / 4);
                           for (size_t i = 0; i < image.pixels.size(); ++i) {
                               const auto* p = rgba + i * 4;
                               image.pixels[i] =
                                   (u32{p[3]} << 24) | (u32{p[0]} << 16) | (u32{p[1]} << 8) | p[2];
                           }
                       });
            } catch (...) {
                LOG_ERROR(Core, "DSMod: image decoder failed for '{}'", key);
            }
            std::scoped_lock lock{module_asset_mutex};
            if (generation != module_asset_generation) {
                module_asset_pending.erase(key);
                module_asset_times.erase(key);
                continue; // the next request decodes against the new font
            }
            if (result.Valid()) {
                if (ImageTimingEnabled()) {
                    module_asset_times[key].second = std::chrono::steady_clock::now();
                }
                module_asset_completed.insert_or_assign(key, std::move(result));
                module_asset_failed.erase(key);
            } else {
                module_asset_pending.erase(key);
                auto& failure = module_asset_failed[key];
                failure.at = std::chrono::steady_clock::now();
                ++failure.attempts;
                module_asset_times.erase(key); // no "landed" line for a failed image
            }
        }
    });
}

void ModRuntime::DrainModuleImages() {
    std::unordered_map<std::string, Image> ready;
    // Whether every landed key was asked for only by Image widgets (draw or preload), so the next
    // redraw can repaint just the widgets drawing them instead of the whole page; and which landed
    // only for a preload (they may evict nothing an on-screen draw uses).
    bool attributable = true;
    std::unordered_set<std::string> preload_only;
    {
        std::scoped_lock lock{module_asset_mutex};
        ready.swap(module_asset_completed);
        for (const auto& [key, image] : ready) {
            module_asset_pending.erase(key);
            if (module_asset_other_asks.erase(key) > 0) {
                attributable = false;
            }
            if (module_asset_preload_only.erase(key) > 0) {
                preload_only.insert(key);
            }
        }
        if (module_asset_other_overflow) {
            attributable = false;
            if (module_asset_pending.empty()) {
                module_asset_other_overflow = false; // nothing unrecorded can still land
            }
        }
        if (ImageTimingEnabled()) {
            const auto now = std::chrono::steady_clock::now();
            const auto ms = [](auto d) {
                return std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
            };
            for (const auto& [key, image] : ready) {
                if (const auto t = module_asset_times.find(key); t != module_asset_times.end()) {
                    LOG_INFO(Core,
                             "DSMod: module image '{}' landed: queue->decoded {} ms, "
                             "decoded->drained {} ms (queue {} left)",
                             key, ms(t->second.second - t->second.first),
                             ms(now - t->second.second), module_asset_queue.size());
                    module_asset_times.erase(t);
                }
            }
        }
    }
    if (ready.empty())
        return;
    // image_cache writer -- see CacheFindImage/CachePutImage's own comments.
    // Locked for this whole loop (an LRU sweep plus insert per landed asset -- cheap, uncontended
    // today, matches every other image_cache mutation's own grain).
    std::vector<std::string> refused; // runtime 27: preload-only pictures that did not fit
    // Runtime 27: preloaded pictures evicted before any draw used them. They are refused like the
    // ones that did not fit, so a hidden widget does not ask for them again on the next frame: with
    // more preloads than the budget holds, each would otherwise land, push another out and be
    // asked for again, decoding the same pictures over and over (thousands of decodes per page
    // visit on the Thor with an ACNH page full of preload widgets).
    std::vector<std::string> evicted_preloads;
    {
        std::scoped_lock lock{asset_cache_mutex};
        for (auto& [key, image] : ready) {
            const size_t bytes = image.pixels.size() * sizeof(u32);
            if (const auto old = image_cache.find(key);
                old != image_cache.end() && module_asset_used.contains(key)) {
                module_asset_bytes -=
                    std::min(module_asset_bytes,
                             (old->second ? old->second->pixels.size() : 0) * sizeof(u32));
                module_asset_used.erase(key);
                module_asset_preloaded.erase(key);
            }
            if (preload_only.contains(key)) {
                // Runtime 27: a picture only a hidden "preload" widget asked for makes room by
                // evicting pictures that are not on screen (drawn before the last full draw: a
                // hidden tab group's, the previous page's), least recently used first, then other
                // unused preloads (oldest first); never a picture drawn in or since the last full
                // draw. When that is not enough it is dropped (refused below) and the budget
                // holds. Not-on-screen pictures go first so a preload that just landed is not the
                // next one evicted by the following preload.
                std::vector<StaleEviction> stale;
                const u64 full_draw_tick = module_full_draw_tick.load(std::memory_order_relaxed);
                MakeRoomForPreload(module_asset_used, module_asset_preloaded, image_cache,
                                   module_asset_bytes, ImageBudget, bytes, full_draw_tick, stale);
                while (module_asset_bytes + bytes > ImageBudget &&
                       !module_asset_preloaded.empty()) {
                    const auto victim = std::min_element(
                        module_asset_preloaded.begin(), module_asset_preloaded.end(),
                        [this](const std::string& a, const std::string& b) {
                            const auto ua = module_asset_used.find(a);
                            const auto ub = module_asset_used.find(b);
                            return (ua == module_asset_used.end() ? 0 : ua->second) <
                                   (ub == module_asset_used.end() ? 0 : ub->second);
                        });
                    if (const auto cached = image_cache.find(*victim);
                        cached != image_cache.end() && module_asset_used.contains(*victim)) {
                        module_asset_bytes -= std::min(
                            module_asset_bytes,
                            (cached->second ? cached->second->pixels.size() : 0) * sizeof(u32));
                        image_cache.erase(cached);
                    }
                    module_asset_used.erase(*victim);
                    evicted_preloads.push_back(*victim);
                    module_asset_preloaded.erase(victim);
                }
                // Runtime 27: the preloads evicted above may have freed what the pictures not on
                // screen could not alone: try those again with them gone.
                if (module_asset_bytes + bytes > ImageBudget) {
                    MakeRoomForPreload(module_asset_used, module_asset_preloaded, image_cache,
                                       module_asset_bytes, ImageBudget, bytes, full_draw_tick,
                                       stale);
                }
                if (module_asset_bytes + bytes > ImageBudget) {
                    refused.push_back(key);
                    continue;
                }
                module_asset_preloaded.insert(key);
            }
            while (module_asset_bytes + bytes > ImageBudget && !module_asset_used.empty()) {
                const auto oldest = std::min_element(
                    module_asset_used.begin(), module_asset_used.end(),
                    [](const auto& a, const auto& b) { return a.second < b.second; });
                if (const auto cached = image_cache.find(oldest->first);
                    cached != image_cache.end()) {
                    module_asset_bytes -=
                        (cached->second ? cached->second->pixels.size() : 0) * sizeof(u32);
                    image_cache.erase(cached);
                }
                if (module_asset_preloaded.erase(oldest->first) > 0) {
                    evicted_preloads.push_back(oldest->first);
                }
                module_asset_used.erase(oldest);
            }
            module_asset_bytes += bytes;
            module_asset_used[key] = tick_count;
            image_cache.insert_or_assign(key, std::make_shared<const Image>(std::move(image)));
        }
    }
    {
        std::scoped_lock lock{module_asset_mutex};
        for (const auto& key : refused) {
            ready.erase(key); // not cached: nothing new to draw
            if (module_asset_preload_refused.size() < PreloadRefusedMax) {
                module_asset_preload_refused.insert(key);
            }
        }
        for (const auto& key : evicted_preloads) {
            ready.erase(key); // no longer cached: nothing new to draw
            if (module_asset_preload_refused.size() < PreloadRefusedMax) {
                module_asset_preload_refused.insert(key);
            }
        }
        // A non-Image draw (map, bar, font, ...) on the redraw worker can ask for a key after the
        // swap above erased it from pending / other_asks but before the cache insert: it missed,
        // drew without the picture and queued it again. Its ask is recorded again, so look once
        // more now that the picture is cached; the entry stays for the re-queued decode.
        if (attributable) {
            attributable = !module_asset_other_overflow &&
                           std::none_of(ready.begin(), ready.end(), [this](const auto& entry) {
                               return module_asset_other_asks.contains(entry.first);
                           });
        }
    }
    if (ready.empty()) {
        module_asset_cv.notify_all();
        return;
    }
    if (attributable && module_landed_keys.size() + ready.size() > 256) {
        // No publish has taken the earlier landings for a while; repaint everything.
        attributable = false;
        module_landed_keys.clear();
        module_landed_bumps = 0;
    }
    if (attributable) {
        // Only Image widgets asked for these. The next BuildRenderExtras repaints the visible ones
        // drawing them (a preload-only key repaints nothing), or the whole page when it cannot
        // attribute a key.
        for (const auto& [key, image] : ready) {
            module_landed_keys.push_back(key);
        }
        ++asset_epoch; // as PumpNxAssets: a page transition in flight repaints once the image lands
        ++module_landed_bumps;
        module_asset_cv.notify_all();
        return;
    }
    ui_signature_valid = false;
    ++asset_epoch; // as PumpNxAssets: a page transition in flight repaints once the image lands
    module_images_landed = true;
    module_asset_cv.notify_all();
}

bool ModRuntime::LoadModuleImageSync(const std::string& key, Image& out) {
    if (!IsOwnerContext()) {
        return false;
    }
    if (!ModuleImageKeyOk(key)) // runtime 16: 4096 (was 256)
        return false;
    std::scoped_lock loader_lock{module_loader_mutex};
    if (!game_module || !game_module_instance || !game_module->Extensions() ||
        !game_module->Extensions()->load_image)
        return false;
    const auto host = module_worker_host; // off the tick thread: see InitializeGameModule
    Image result;
    try {
        game_module->Extensions()->load_image(
            game_module_instance, &host, key.c_str(), &result,
            [](void* receiver, u32 width, u32 height, const u8* rgba, size_t size) {
                const u64 bytes = u64{width} * height * 4;
                if (!rgba || width == 0 || height == 0 || width > 4096 || height > 4096 ||
                    bytes > MaxImageBytes || size != bytes) {
                    LOG_WARNING(Core,
                                "DSMod: module image refused: {}x{}, {} bytes (limits: 4096 px a "
                                "side, {} bytes, size = w*h*4)",
                                width, height, size, MaxImageBytes);
                    return;
                }
                auto& image = *static_cast<Image*>(receiver);
                image.w = width;
                image.h = height;
                image.pixels.resize(size / 4);
                for (size_t i = 0; i < image.pixels.size(); ++i) {
                    const auto* p = rgba + i * 4;
                    image.pixels[i] =
                        (u32{p[3]} << 24) | (u32{p[0]} << 16) | (u32{p[1]} << 8) | p[2];
                }
            });
    } catch (...) {
        LOG_ERROR(Core, "DSMod: module image '{}' threw", key);
        return false;
    }
    if (!result.Valid())
        return false;
    out = std::move(result);
    return true;
}

std::shared_ptr<const Image> ModRuntime::GetModuleImage(const std::string& key) {
    if (!ModuleImageKeyOk(key)) // runtime 16: 4096 (was 256)
        return nullptr;
    if (const auto found = CacheFindImage(key)) {
        // GetImage runs on the redraw worker too, while DrainModuleImages (tick thread) inserts and
        // evicts module_asset_used under asset_cache_mutex: an unguarded operator[] here raced that
        // (UB; an insert rehashing under the worker's lookup). Touch only an entry that exists, so
        // a key the eviction sweep just dropped is not re-added as a stale, image-less entry.
        // Runtime 27: a preload ask (a hidden widget) does not count as use, so it never keeps a
        // picture ahead of on-screen ones in the LRU; a draw or any other use does, and makes a
        // preloaded picture an ordinary one.
        if (CurrentImageAsk() != ImageAsk::Preload) {
            std::scoped_lock lock{asset_cache_mutex};
            if (const auto used = module_asset_used.find(key); used != module_asset_used.end()) {
                used->second = tick_count;
            }
            module_asset_preloaded.erase(key);
        }
        return found;
    }
    if (!module_asset_worker.joinable())
        return nullptr;
    std::scoped_lock lock{module_asset_mutex};
    // Who is waiting for this key decides what its landing repaints (DrainModuleImages).
    if (const ImageAsk ask = CurrentImageAsk(); ask == ImageAsk::Preload) {
        if (module_asset_preload_refused.contains(key)) {
            return nullptr; // dropped for the budget before: only a draw asks again
        }
        if (!module_asset_pending.contains(key)) {
            module_asset_preload_only.insert(key);
        }
    } else {
        module_asset_preload_only.erase(key);
        module_asset_preload_refused.erase(key);
        // Any ask that is not an Image widget's own draw or preload is remembered, and its
        // landing repaints the page.
        if (ask == ImageAsk::Other && !module_asset_other_asks.contains(key)) {
            if (module_asset_other_asks.size() >= 256) {
                std::erase_if(module_asset_other_asks, [this](const std::string& k) {
                    return !module_asset_pending.contains(k) &&
                           !module_asset_completed.contains(k);
                });
            }
            if (module_asset_other_asks.size() < 256) {
                module_asset_other_asks.insert(key);
            } else {
                module_asset_other_overflow = true;
            }
        }
    }
    if (const auto failed = module_asset_failed.find(key); failed != module_asset_failed.end()) {
        // Retry a failed key after 2 s, 4 s, 6 s, 8 s; give up after 5 attempts.
        constexpr u32 MaxAttempts = 5;
        const auto wait = std::chrono::seconds{2 * failed->second.attempts};
        if (failed->second.attempts >= MaxAttempts ||
            std::chrono::steady_clock::now() - failed->second.at < wait)
            return nullptr;
    }
    if (module_asset_pending.size() >= 128 || module_asset_failed.size() >= 2048 ||
        !module_asset_pending.insert(key).second)
        return nullptr;
    module_asset_queue.push_back(key);
    if (ImageTimingEnabled()) {
        module_asset_times[key].first = std::chrono::steady_clock::now();
    }
    module_asset_cv.notify_one();
    return nullptr;
}

std::vector<u8> ModRuntime::LoadModuleData(const std::string& key) {
    if (!IsOwnerContext()) {
        return {};
    }
    // Runtime 12 "module:" byte source. Serialized with module shutdown (module_data_mutex); the
    // module may block here while it generates the data.
    constexpr size_t MaxModuleData = size_t{64} << 20;
    if (key.size() > 256) {
        return {};
    }
    std::scoped_lock data_lock{module_data_mutex};
    if (!game_module || !game_module_instance || !game_module->DataExtensions() ||
        !game_module->DataExtensions()->load_data) {
        return {};
    }
    const auto host = module_worker_host; // off the tick thread: see InitializeGameModule
    std::vector<u8> result;
    try {
        const bool ok = game_module->DataExtensions()->load_data(
            game_module_instance, &host, key.c_str(), &result,
            [](void* receiver, const u8* bytes, size_t size) {
                if ((bytes == nullptr && size != 0) || size > MaxModuleData) {
                    return;
                }
                auto& out = *static_cast<std::vector<u8>*>(receiver);
                out.assign(bytes, bytes + size);
            });
        if (!ok) {
            result.clear();
        }
    } catch (...) {
        LOG_ERROR(Core, "DSMod: module data '{}' threw", key);
        result.clear();
    }
    return result;
}

void ModRuntime::StartModuleAreas() {
    module_areas_ready.store(false, std::memory_order_release);
    if (manifest.map_areas_src.empty()) {
        return;
    }
    if (!game_module || !game_module->DataExtensions()) {
        LOG_ERROR(Core, "DSMod: map.areas_src '{}' needs a module data extension; the map keeps "
                        "its template areas",
                  manifest.map_areas_src);
        return;
    }
    const std::string src = manifest.map_areas_src;
    module_areas_thread = std::jthread([this, src](std::stop_token stop) {
        const auto t0 = std::chrono::steady_clock::now();
        const std::vector<u8> bytes = LoadModuleData(src);
        const auto t1 = std::chrono::steady_clock::now();
        if (stop.stop_requested()) {
            return;
        }
        std::unordered_map<std::string, MapArea> areas;
        bool ok = !bytes.empty();
        if (ok) {
            const auto json = nlohmann::json::parse(bytes.begin(), bytes.end(), nullptr, false);
            ok = !json.is_discarded() && ParseMapAreasJson(json, areas) && !areas.empty();
        }
        const auto t2 = std::chrono::steady_clock::now();
        const auto ms = [](auto a, auto b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };
        if (!ok) {
            LOG_ERROR(Core,
                      "DSMod: module map areas '{}' unavailable ({} bytes); the map keeps its "
                      "template areas",
                      src, bytes.size());
            return;
        }
        LOG_INFO(Core,
                 "DSMod: module map areas '{}': {} areas, {} bytes (module {:.1f} ms, parse {:.1f} "
                 "ms, worker thread)",
                 src, areas.size(), bytes.size(), ms(t0, t1), ms(t1, t2));
        std::scoped_lock lock{module_areas_mutex};
        module_areas_result = std::move(areas);
        module_areas_ready.store(true, std::memory_order_release);
    });
}

void ModRuntime::InstallModuleAreas() {
    // Tick thread, once. The redraw worker is the only other reader of manifest.map_areas (map
    // rasters, map widget draws); it is joined here and restarts lazily on the next dispatch, so
    // the swap below has no concurrent reader. The Nx and module image workers never touch areas.
    // Only the tick thread dispatches redraw jobs, so a worker found with no job running or queued
    // stays idle until this returns: joining it then costs nothing. While it is busy the install
    // waits for a later tick rather than for the job (bounded: after 60 busy ticks it joins).
    {
        std::scoped_lock lock{redraw_job_mutex};
        if ((redraw_job_running || redraw_pending_job) && ++module_areas_busy_ticks < 60) {
            return;
        }
    }
    std::optional<std::unordered_map<std::string, MapArea>> areas;
    {
        std::scoped_lock lock{module_areas_mutex};
        areas.swap(module_areas_result);
        module_areas_ready.store(false, std::memory_order_release);
    }
    if (!areas) {
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    StopRedrawWorker();
    {
        std::scoped_lock mlk{map_state_mutex};
        manifest.map_areas = std::move(*areas);
        // Geometry-derived caches only. What the module published (visibility, walls, doors,
        // items, water, zone flags) is keyed by area name and does not depend on the geometry.
        // The publication generations are left alone: every image built from the template is
        // dropped below, and a generation of 0 keeps meaning "nothing published yet".
        map_geometry.clear();
        map_category.clear();
        map_border.clear();
    }
    map_water_solid.clear();
    map_water_pixels.clear();
    {
        std::scoped_lock ilk{asset_cache_mutex};
        std::erase_if(image_cache, [](const auto& entry) {
            const std::string& key = entry.first;
            for (const char* prefix : {"map:", "mapbase:", "prefog:", "watermask:", "magnet:",
                                       "pulse:", "overview:"}) {
                if (key.starts_with(prefix)) {
                    return true;
                }
            }
            return false;
        });
    }
    image_failed.clear();
    {
        std::scoped_lock composite_lock{gpu_composite_mutex};
        map_pub_current.reset();
        map_pub_previous.reset();
        map_pub_epoch = 0;
        last_map_key.clear();
        last_pulse_key.clear();
        last_pulse_present = false;
        last_map_fade_epoch = std::numeric_limits<u64>::max();
    }
    ui_signature_valid = false;
    widget_sig_page = ~size_t{0};
    interact_groups_ready = false;
    map_groups_ready = false;
    map_draw_records.clear();
    {
        std::scoped_lock rlk{map_records_mutex};
        map_draw_records_published.clear();
        map_records_page = ~size_t{0};
    }
    LOG_INFO(Core, "DSMod: installed {} module map areas in {:.2f} ms (tick thread, after {} busy "
                   "tick(s))",
             manifest.map_areas.size(),
             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
                 .count(),
             module_areas_busy_ticks);
}

} // namespace Core::Mods
