// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "vise_host.hpp"
#include <cwchar>

namespace vf::win {
// VISE runs watched ASIs from a temporary subdirectory. Native package
// plugins live in a read-only tree. Neither owns the shared packs or save map.
inline fs::path dataPlugins(fs::path dir) {
    if (!_wcsicmp(dir.filename().c_str(), L".vise-hot")) return dir.parent_path();
    const auto packages = dir.parent_path().parent_path();
    if (!_wcsicmp(dir.filename().c_str(), L"plugins") && !_wcsicmp(packages.filename().c_str(), L"packages"))
        return packages.parent_path() / "plugins";
    return dir;
}

// Only VISE's <stem>.<generation>.<current pid>.asi naming convention counts.
// Ignore stale files, backups and similarly named plugins.
inline bool watchedGeneration(std::wstring_view value, std::wstring_view pidSuffix) {
    if (!value.ends_with(pidSuffix)) return false;
    value.remove_suffix(pidSuffix.size());
    return !value.empty() && value.size() <= 20 && value.front() != L'0' &&
           value.find_first_not_of(L"0123456789") == value.npos;
}

// Read one already loaded module's data export. Never load a provider from
// a pack, call a provider export or keep a pointer across ticks. An in-place
// ASI and its watched copy must not both own the same name.
inline bool readProvider(const fs::path& plugins, const std::string& module, vf_provider_table_v1& table) {
    if (!safeName(module)) return false;
    const std::wstring name(module.begin(), module.end());
    bool found = false;
    const auto probe = [&](const fs::path& file) {
        HMODULE loaded = nullptr;
        if (!GetModuleHandleExW(0, file.c_str(), &loaded)) return true;
        const auto address = reinterpret_cast<P>(GetProcAddress(loaded, "vf_garments_v1"));
        MEMORY_BASIC_INFORMATION region{};
        const bool ok =
            !found && address &&
            VirtualQuery(reinterpret_cast<const void*>(address), &region, sizeof region) == sizeof region &&
            region.AllocationBase == loaded && region.Type == MEM_IMAGE &&
            bytes(address, &table, sizeof table) && validTable(table);
        FreeLibrary(loaded);
        found = true;
        return ok;
    };
    if (!probe(name + L".asi")) return false;
    const auto hot = plugins / ".vise-hot";
    if (!plainDir(hot)) return found;
    const auto suffix = L"." + std::to_wstring(GetCurrentProcessId());
    for (const auto& entry : fs::directory_iterator(hot)) {
        const auto& file = entry.path();
        if (_wcsicmp(file.extension().c_str(), L".asi")) continue;
        const auto stem = file.stem().wstring();
        const auto dot = stem.find(L'.');
        if (dot == stem.npos || _wcsicmp(stem.substr(0, dot).c_str(), name.c_str()) ||
            !watchedGeneration(std::wstring_view(stem).substr(dot + 1), suffix))
            continue;
        if (!probe(file)) return false;
    }
    return found;
}

inline Dependencies loadedCompanions(const fs::path& plugins) {
    Dependencies result{GetModuleHandleW(L"ShopStock.asi") != nullptr,
                        GetModuleHandleW(L"SarongMaxi.asi") != nullptr,
                        GetModuleHandleW(L"modmee.asi") != nullptr};
    result.provider = readProvider;
    const auto hot = plugins / ".vise-hot";
    if (!plainDir(hot)) return result;
    const auto suffix = L"." + std::to_wstring(GetCurrentProcessId());
    for (const auto& entry : fs::directory_iterator(hot)) {
        if (result.waitForStock && result.standaloneSwimwear && result.modmee) break;
        const auto& file = entry.path();
        if (_wcsicmp(file.extension().c_str(), L".asi")) continue;
        const auto name = file.stem().wstring();
        const auto dot = name.find(L'.');
        if (dot == name.npos || !watchedGeneration(std::wstring_view(name).substr(dot + 1), suffix)) continue;
        const auto stem = name.substr(0, dot);
        bool* flag = nullptr;
        if (!_wcsicmp(stem.c_str(), L"ShopStock")) flag = &result.waitForStock;
        if (!_wcsicmp(stem.c_str(), L"SarongMaxi")) flag = &result.standaloneSwimwear;
        if (!_wcsicmp(stem.c_str(), L"modmee")) flag = &result.modmee;
        // Check the exact file already loaded in this process. Never load a candidate.
        if (flag && !*flag && GetModuleHandleW(file.c_str())) *flag = true;
    }
    return result;
}
} // namespace vf::win
