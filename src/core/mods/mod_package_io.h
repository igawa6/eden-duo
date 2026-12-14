// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <optional>
#include <vector>

#include <nlohmann/json.hpp>

#include "common/logging.h"
#include "core/file_sys/vfs/vfs.h"

namespace Core::Mods {

inline constexpr size_t MaxPackageMetadataBytes = 8 * 1024 * 1024;
inline constexpr size_t MaxLoadPlanBytes = 1024 * 1024;
inline constexpr size_t MaxNativeModuleBytes = 64 * 1024 * 1024;
inline constexpr size_t MaxPackageMetadataBytesBefore27 = 4 * 1024 * 1024;
inline constexpr u32 LargePackageMetadataMinRuntime = 27;

[[nodiscard]] inline size_t PackageMetadataLimit(u32 min_runtime) noexcept {
    return min_runtime >= LargePackageMetadataMinRuntime ? MaxPackageMetadataBytes
                                                         : MaxPackageMetadataBytesBefore27;
}

[[nodiscard]] inline bool PackageMetadataFits(const FileSys::VirtualFile& file, u32 min_runtime) {
    if (!file) {
        return true;
    }
    const auto size = file->GetSize();
    const auto limit = PackageMetadataLimit(min_runtime);
    if (size <= limit) {
        return true;
    }
    if (min_runtime >= LargePackageMetadataMinRuntime) {
        LOG_WARNING(Core, "DSMod: {} is {} bytes, over the {} byte limit; the package is not loaded",
                    file->GetName(), size, limit);
    } else {
        LOG_WARNING(Core,
                    "DSMod: {} is {} bytes, over the {} byte limit for a package with min_runtime "
                    "{}; a package over 4 MiB must declare \"min_runtime\": {} or higher. The "
                    "package is not loaded",
                    file->GetName(), size, limit, min_runtime, LargePackageMetadataMinRuntime);
    }
    return false;
}

inline std::optional<std::vector<u8>> ReadPackageBytes(const FileSys::VirtualFile& file,
                                                       size_t limit) {
    if (!file) {
        return std::nullopt;
    }
    const auto size = file->GetSize();
    if (size == 0) {
        return std::nullopt;
    }
    if (size > limit) {
        // A package whose metadata is over the cap was dropped without a word: the game simply
        // showed "no dual-screen package". Say which file and by how much.
        LOG_WARNING(Core, "DSMod: {} is {} bytes, over the {} byte limit; the package is not loaded",
                    file->GetName(), size, limit);
        return std::nullopt;
    }
    std::vector<u8> bytes(size);
    if (file->Read(bytes.data(), size, 0) != size) {
        return std::nullopt;
    }
    return bytes;
}

inline std::optional<nlohmann::json> ReadPackageJson(const FileSys::VirtualFile& file,
                                                     size_t limit = MaxPackageMetadataBytes) {
    const auto bytes = ReadPackageBytes(file, limit);
    if (!bytes) {
        return std::nullopt;
    }
    auto json = nlohmann::json::parse(bytes->begin(), bytes->end(), nullptr, false);
    if (json.is_discarded()) {
        LOG_WARNING(Core, "DSMod: {} is not valid JSON; the package is not loaded", file->GetName());
        return std::nullopt;
    }
    return json;
}

} // namespace Core::Mods
